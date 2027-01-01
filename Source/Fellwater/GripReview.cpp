#include "GripReview.h"

#if !UE_BUILD_SHIPPING

#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "FellFire.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "SceneView.h"

namespace
{
	// Both hands use SK_Gauntlet. Find the extremes of each bone's patch in
	// bind space once, then skin just those vertices, without a GPU readback.
	void SelectGloveOutline(const FSkeletalMeshLODRenderData& LOD, const FSkinWeightVertexBuffer& Weights,
		TArray<int32>& Outline)
	{
		const auto& Positions = LOD.StaticVertexBuffers.PositionVertexBuffer;
		TArray<int32> Best;
		for (const auto& Section : LOD.RenderSections)
		{
			if (Section.bDisabled) { continue; }
			for (uint32 I = Section.BaseVertexIndex; I < Section.BaseVertexIndex + Section.NumVertices; ++I)
			{
				int32 Strongest = 0;
				for (int32 J = 1; J < Section.MaxBoneInfluences; ++J)
				{
					if (Weights.GetBoneWeight(I,J) > Weights.GetBoneWeight(I,Strongest)) { Strongest = J; }
				}
				const int32 Bone = Section.BoneMap[Weights.GetBoneIndex(I,Strongest)];
				while (Best.Num() < (Bone+1)*27) { Best.Add(INDEX_NONE); }
				const FVector3f P = Positions.VertexPosition(I);
				for (int32 D = 0; D < 27; ++D)
				{
					if (D == 13) { continue; }
					const FVector3f Axis(float(D%3-1), float(D/3%3-1), float(D/9-1));
					int32& Index = Best[Bone*27+D];
					if (Index == INDEX_NONE || P.Dot(Axis) > Positions.VertexPosition(Index).Dot(Axis)) { Index = I; }
				}
			}
		}
		for (int32 Index : Best) { if (Index != INDEX_NONE) { Outline.AddUnique(Index); } }
	}

	// Pixel clearance to the nearest edge. The skinned outline omits morph
	// deltas and occlusion, so review the image at a reported crossing.
	TOptional<double> GloveMargin(UPoseableMeshComponent& Hand, const FMatrix& ToClip, int32 Width,
		int32 Height, TArray<int32>& Outline)
	{
		const auto* Mesh = Hand.GetSkeletalMeshRenderData();
		if (!Mesh || Mesh->LODRenderData.IsEmpty()) { return {}; }
		const auto& LOD = Mesh->LODRenderData[0];
		auto* Weights = Hand.GetSkinWeightBuffer(0);
		if (!Weights || !Weights->GetNeedsCPUAccess() || !LOD.StaticVertexBuffers.PositionVertexBuffer.GetAllowCPUAccess()) { return {}; }
		if (Outline.IsEmpty()) { SelectGloveOutline(LOD,*Weights,Outline); }
		if (Outline.IsEmpty()) { return {}; }
		const FMatrix LocalToClip = Hand.GetComponentTransform().ToMatrixWithScale() * ToClip;
		double Margin = Height;
		for (int32 Index : Outline)
		{
			const FVector P(Hand.GetSkinnedVertexPosition(&Hand,Index,LOD,*Weights));
			const FVector4 Clip = LocalToClip.TransformPosition(P);
			if (Clip.W <= 0. || Clip.Z > Clip.W) { return -double(Height); }
			Margin = FMath::Min3(Margin, .5*Width*(1.-FMath::Abs(Clip.X/Clip.W)), .5*Height*(1.-FMath::Abs(Clip.Y/Clip.W)));
		}
		return Margin;
	}

	struct FGripLimb
	{
		FVector Elbow, Wrist, Palm;
		TArray<FVector,TInlineAllocator<24>> Knuckles;
	};

	// Interior capsules leave room for plates to touch.
	double ArmClearance(const FGripLimb& A, const FGripLimb& B)
	{
		constexpr double Sleeve = 3., Palm = 2.5, Knuckle = .65;
		FVector NearA, NearB;
		FMath::SegmentDistToSegmentSafe(A.Elbow,A.Wrist,B.Elbow,B.Wrist,NearA,NearB);
		double Gap = FVector::Distance(NearA,NearB) - 2.*Sleeve;
		FMath::SegmentDistToSegmentSafe(A.Wrist,A.Palm,B.Wrist,B.Palm,NearA,NearB);
		Gap = FMath::Min(Gap, FVector::Distance(NearA,NearB) - 2.*Palm);
		auto Opposite = [&Gap](const FGripLimb& Hand, const FGripLimb& Other)
		{
			FVector NearHand, NearArm;
			FMath::SegmentDistToSegmentSafe(Hand.Wrist,Hand.Palm,Other.Elbow,Other.Wrist,NearHand,NearArm);
			Gap = FMath::Min(Gap, FVector::Distance(NearHand,NearArm) - Palm - Sleeve);
			for (const FVector& P : Hand.Knuckles)
			{
				Gap = FMath::Min(Gap, FMath::PointDistToSegment(P,Other.Elbow,Other.Wrist) - Knuckle - Sleeve);
				Gap = FMath::Min(Gap, FMath::PointDistToSegment(P,Other.Wrist,Other.Palm) - Knuckle - Palm);
			}
		};
		Opposite(A,B);
		Opposite(B,A);
		for (const FVector& P : A.Knuckles)
		{
			for (const FVector& Q : B.Knuckles) { Gap = FMath::Min(Gap, FVector::Distance(P,Q) - 2.*Knuckle); }
		}
		return Gap;
	}
}

void FFellGripReview::Sample(const AFellwaterWalker& Walker, const APlayerController& Player, int32 Film, float Dt)
{
	// The pose on screen was advanced by the step of the previous call.
	const double Step = FMath::Max(PoseDt, .001);
	Clock += PoseDt;
	PoseDt = Dt;
	const UFellSword& Sword = *Walker.Sword;
	++Samples;
	// Character movement can already have carried all attached components
	// forward. Compare hands with their blade and undo that motion only for
	// the previous camera, chest and film frame.
	const FTransform& Blade = Sword.Blade->GetComponentTransform();
	const FTransform Grip(Blade.GetRotation(), Blade.TransformPosition(FVector(0,0,-14.1)));
	const FTransform ToLastPose = Grip.Inverse() * Sword.Grip;
	const FVector Hilt = Grip.GetUnitAxis(EAxis::Z);
	const bool bExecution = Sword.Executing();
	const bool bReset = Sword.bSnap && !bExecution;
	const FTransform Chest = bExecution ?
		FTransform(FRotator(0, Sword.Finish.Yaw, 0), Walker.GetActorLocation() + FVector(0,0,73)) :
		FTransform(FRotator(0, Sword.PreviousFrame.Rotator().Yaw, 0), Sword.PreviousFrame.GetLocation());
	const bool bCutting = Sword.Cut != UFellSword::ECut::None;
	const bool bHeld = Sword.Draw >= .9999 && Sword.Fire->Blend() <= 0. && !Sword.Executing() && !Sword.bSnap;
	const bool bGripped = bCutting && bHeld;
	const bool bCheckFrame = bHeld && (bCutting || FMath::Abs(Sword.PreviousFrame.Rotator().Pitch) < 30.);
	static const TCHAR* Cuts[] = {TEXT("Forehand"),TEXT("Backhand"),TEXT("Descending"),TEXT("HighCut"),TEXT("Rising"),TEXT("Riposte")};
	static const TCHAR* TrialCuts[] = {TEXT("Slice"),TEXT("Return"),TEXT("Drop"),TEXT("Chop"),TEXT("Thrust"),TEXT("Counter")};
	const TCHAR* Action = TEXT("Idle");
	if (bReset) { Action = TEXT("Reset"); }
	else if (bExecution) { Action = TEXT("Execution"); }
	else if (bCutting) { Action = (Sword.UsePack() ? TrialCuts : Cuts)[int32(Sword.Cut)]; }
	else if (Sword.Fire->Blend() > 0.) { Action = TEXT("Spell"); }
	else if (Sword.Draw <= 0.) { Action = TEXT("Sheathed"); }
	else if (Sword.Draw < 1.) { Action = Sword.bDrawn ? TEXT("Draw") : TEXT("Stow"); }
	else if (Sword.Guard > .01) { Action = TEXT("Guard"); }
	else if (Sword.Recoil > 0.) { Action = TEXT("Recoil"); }
	else if (Walker.Head.Gait > .05) { Action = Walker.Head.Gait > 1. ? TEXT("Run") : TEXT("Walk"); }
	auto Flag = [&](FName Reason, double Value)
	{
		if (bReset) { return; }
		FFinding& Issue = Findings.FindOrAdd(Reason);
		if (++Issue.Count == 1 || FMath::Abs(Value) > FMath::Abs(Issue.Value))
		{
			Issue.Sample = Samples;
			Issue.Film = Film;
			Issue.Action = Action;
			Issue.Value = Value;
			Issue.Time = Clock;
		}
	};
	int32 Width, Height;
	Player.GetViewportSize(Width, Height);
	FSceneViewProjectionData View;
	const ULocalPlayer* Local = Player.GetLocalPlayer();
	const bool bView = Local && Local->ViewportClient && Local->ViewportClient->Viewport &&
		Local->GetProjectionData(Local->ViewportClient->Viewport,View);
	const FMatrix ToClip = bView ? ToLastPose.ToMatrixWithScale() * View.ComputeViewProjectionMatrix() : FMatrix::Identity;
	CutFrames += int32(bCutting);
	const FVector Lever = Sword.Grip.GetUnitAxis(EAxis::Z) * 121.1;
	FGripLimb Limbs[2];
	double ElbowBend[2];
	FString Checks;

	Rows += FString::Printf(TEXT("%.4f,%d,%d,%.4f,%.3f,%.3f,%.3f,%.3f,%.1f"), Clock, Film, int32(Sword.Cut), Sword.Elapsed,
		Sword.Draw, Sword.Guard, Sword.Fire->Blend(), Sword.Recoil, (Sword.Travel + Sword.Spin.Cross(Lever)).Size());
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FSide& Arm = Sides[Side];
		const UStaticMeshComponent& Palm = Side ? *Sword.Left : *Sword.Right;
		const FTransform Sleeve = Walker.Armour->GetBoneTransform(FName(Side ? TEXT("LeftForeArm") : TEXT("RightForeArm")));
		FGripLimb& Limb = Limbs[Side];
		Limb.Wrist = Walker.Armour->GetBoneLocation(Side ? TEXT("LeftHand") : TEXT("RightHand"));
		Limb.Palm = Palm.GetComponentLocation();
		Limb.Elbow = Sleeve.GetLocation();
		const FVector& Wrist = Limb.Wrist;
		const FVector& Joint = Limb.Elbow;
		const FVector Forearm = (Wrist - Joint).GetSafeNormal();
		// The upper arm starts at the shoulder joint. A straight elbow reads zero.
		const FVector Shoulder = Walker.Armour->GetBoneLocation(Side ? TEXT("LeftArm") : TEXT("RightArm"));
		const FVector UpperArm = (Joint - Shoulder).GetSafeNormal();
		ElbowBend[Side] = FMath::RadiansToDegrees(FMath::Acos(UpperArm.Dot(Forearm)));
		const double Bend = FMath::RadiansToDegrees(FMath::Acos(Forearm.Dot((Limb.Palm - Wrist).GetSafeNormal())));
		// Measure the palm's roll relative to its own sleeve so a fast camera
		// turn or a swing of the whole arm won't look like a wrist flip.
		const FQuat Relative = Sleeve.GetRotation().Inverse() * Palm.GetComponentQuat();
		const FVector Axis = Sleeve.GetRotation().UnrotateVector(Forearm);
		const FQuat Delta = Continuous && !bReset ? Relative * Arm.PalmInSleeve.Inverse() : FQuat::Identity;
		const double RollStep = FMath::RadiansToDegrees(Delta.GetTwistAngle(Axis));
		const double Turn = FMath::RadiansToDegrees(Delta.AngularDistance(FQuat::Identity));
		Arm.PalmInSleeve = Relative;
		if (Bend > 50.) { Flag(Side ? TEXT("left bend deg") : TEXT("right bend deg"),Bend); }
		if (FMath::Abs(RollStep) > FMath::Max(15., 1200.*Step))
		{
			Flag(Side ? TEXT("left twist deg/frame") : TEXT("right twist deg/frame"),RollStep);
		}
		else if (Turn > FMath::Max(25., 1800.*Step))
		{
			Flag(Side ? TEXT("left wrist jump deg/frame") : TEXT("right wrist jump deg/frame"),Turn);
		}

		// Compare velocities, not distances. The duel can switch to a different
		// frame rate while a hand is moving at a constant speed.
		const FVector Elbow = Chest.InverseTransformPosition(ToLastPose.TransformPosition(Joint));
		if (Continuous >= 2 && !bReset)
		{
			const FVector Change = (Elbow - Arm.Elbow[0])/Step - (Arm.Elbow[0] - Arm.Elbow[1])/LastStep;
			const double Jolt = 2.*Change.Size()/((Step + LastStep)*3600.);
			if (Jolt > 6.) { Flag(Side ? TEXT("left elbow jolt cm/60Hz") : TEXT("right elbow jolt cm/60Hz"),Jolt); }
			if (bGripped) { Arm.Jolt = FMath::Max(Arm.Jolt,Jolt); }
		}
		Arm.Elbow[1] = Arm.Elbow[0];
		Arm.Elbow[0] = Elbow;

		const double Along = Grip.InverseTransformPosition(Limb.Palm).Z;
		const double Slide = bHeld && Arm.bHeld ? 10.*(Along - Arm.Along) : 0.;
		if (FMath::Abs(Slide) > FMath::Max(1., 110.*Step))
		{
			Flag(Side ? TEXT("left slide mm/frame") : TEXT("right slide mm/frame"),Slide);
		}
		if (bGripped && Arm.bHeld) { Arm.Creep = FMath::Max(Arm.Creep, FMath::Abs(Along - Arm.Along) / Step); }
		Arm.Along = Along;
		Arm.bHeld = bHeld;

		FFellDigits Gaps;
		auto* Glove = Sword.Scabbard.Hands[Side].Get();
		if (Glove && Glove->IsVisible())
		{
			Gaps = Sword.CastHand.GripContact.Clearance(*Glove, Grip.GetLocation(), Hilt, FFellGripContact::SwordRadius[Side]);
			// The thumb closes over the fingers. Keep its separate gap to
			// the wrap in the CSV, outside the four direct contacts.
			for (int32 I = 0; bGripped && I < 4; ++I)
			{
				if (Sword.Tension[Side][I] < .75) { continue; }
				Arm.Nearest = FMath::Min(Arm.Nearest, Gaps[I]);
				Arm.Farthest = FMath::Max(Arm.Farthest, Gaps[I]);
			}
		}
		else if (Side) { Glove = Sword.Glove.Get(); }
		TOptional<double> Margin;
		if (Glove && Glove->IsVisible())
		{
			for (const auto& Bone : Glove->GetComponentSpaceTransforms())
			{
				Limb.Knuckles.Add(Glove->GetComponentTransform().TransformPosition(Bone.GetLocation()));
			}
			if (bView) { Margin = GloveMargin(*Glove,ToClip,Width,Height,Outline); }
		}
		if (!Margin) { Flag(Side ? TEXT("left outline unavailable") : TEXT("right outline unavailable"),1.); }
		else if (bCheckFrame && *Margin < -2.) { Flag(Side ? TEXT("left crop px") : TEXT("right crop px"),*Margin); }
		Checks += FString::Printf(TEXT(",%.2f,%.3f,"),RollStep,Slide);
		if (Margin) { Checks += FString::Printf(TEXT("%.1f"),*Margin); }
		FVector2D Screen(-1., -1.);
		const bool bInFront = Player.ProjectWorldLocationToScreen(ToLastPose.TransformPosition(Limb.Palm), Screen);
		const bool bSeen = bInFront && Screen.X >= 0. && Screen.X < Width && Screen.Y >= 0. && Screen.Y < Height;
		Arm.Seen += int32(bCutting && bSeen);

		Rows += FString::Printf(TEXT(",%.2f,%.3f,%.3f,%.3f,%.3f,%.0f,%.0f"), Bend, Elbow.X, Elbow.Y, Elbow.Z, Along, Screen.X, Screen.Y);
		for (int32 I = 0; I < 5; ++I) { Rows += FString::Printf(TEXT(",%.3f,%.3f"), Sword.Tension[Side][I], Gaps[I]); }
	}
	Continuous = bReset ? 0 : Continuous+1;
	LastStep = Step;
	const double Gap = 10.*ArmClearance(Limbs[0], Limbs[1]);
	if (Gap < -2.) { Flag(TEXT("cross-arm gap mm"),Gap); }
	if (Sword.EdgeErrorDegrees > 30.1) { Flag(TEXT("edge deviation deg"),Sword.EdgeErrorDegrees); }
	Rows += FString::Printf(TEXT(",%s,%d%s,%.2f,%.2f"), Action, int32(bCheckFrame), *Checks, Gap, Sword.EdgeErrorDegrees);
	Rows += FString::Printf(TEXT(",%.2f,%.2f"), ElbowBend[0], ElbowBend[1]);
	// Retain off-screen coordinates. Leave both fields empty behind the near plane.
	for (double Offset : {-16.5, -20.})
	{
		const FVector4 Clip = ToClip.TransformPosition(Grip.GetLocation() + Hilt * Offset);
		if (!bView || Clip.W <= 0. || Clip.Z > Clip.W)
		{
			Rows += TEXT(",,");
			continue;
		}
		const FIntRect& Rect = View.GetConstrainedViewRect();
		const double X = Rect.Min.X + .5 * Rect.Width() * (1. + Clip.X / Clip.W);
		const double Y = Rect.Min.Y + .5 * Rect.Height() * (1. - Clip.Y / Clip.W);
		Rows += FString::Printf(TEXT(",%.1f,%.1f"), X, Y);
	}
	const FVector Centre = Chest.InverseTransformPosition(Sword.Grip.GetLocation());
	const FVector Point = Chest.InverseTransformPosition(Sword.Grip.TransformPosition(FVector(0,0,121.1)));
	Rows += FString::Printf(TEXT(",%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f"),Centre.X,Centre.Y,Centre.Z,
		Point.X,Point.Y,Point.Z,Sword.Twist);
	Rows += LINE_TERMINATOR;
}

void FFellGripReview::Report()
{
	FString Header = TEXT("time,film,cut,elapsed,draw,guard,cast,recoil,tip");
	for (const TCHAR* Side : {TEXT("r"), TEXT("l")})
	{
		for (const TCHAR* Name : {TEXT("wrist"), TEXT("elbow_x"), TEXT("elbow_y"), TEXT("elbow_z"), TEXT("palm"), TEXT("screen_x"), TEXT("screen_y")})
		{
			Header += FString::Printf(TEXT(",%s_%s"), Side, Name);
		}
		for (const TCHAR* Digit : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("little"), TEXT("thumb")})
		{
			Header += FString::Printf(TEXT(",%s_%s,%s_%s_gap"), Side, Digit, Side, Digit);
		}
	}
	Header += TEXT(",action,check_frame,r_twist_deg,r_slide_mm,r_margin_px,l_twist_deg,l_slide_mm,l_margin_px,arm_gap_mm,edge_deg");
	Header += TEXT(",r_elbow_deg,l_elbow_deg,pommel_x_px,pommel_y_px,pommel_end_x_px,pommel_end_y_px");
	Header += TEXT(",grip_x,grip_y,grip_z,tip_x,tip_y,tip_z,torso_deg");
	FString RunName;
	FParse::Value(FCommandLine::Get(),TEXT("GripRun="),RunName);
	RunName = FPaths::MakeValidFileName(RunName);
	if (RunName.IsEmpty()) { RunName = TEXT("GripReview"); }
	const FString Path = FPaths::ProjectLogDir() / (RunName + TEXT(".csv"));
	if (!FFileHelper::SaveStringToFile(Header + LINE_TERMINATOR + Rows, *Path))
	{
		UE_LOG(LogTemp, Error, TEXT("GripReview could not save %s"), *Path);
	}
	UE_LOG(LogTemp, Display, TEXT("GripReview %s samples=%d outline points=%d review flags=%d"), *RunName,Samples,Outline.Num(),Findings.Num());
	for (const auto& Pair : Findings)
	{
		const FFinding& Issue = Pair.Value;
		UE_LOG(LogTemp, Display, TEXT("GripReview inspect %s: %d samples, worst %.2f in %s at %.4f s (sample %d, film %d)"),
			*Pair.Key.ToString(), Issue.Count, Issue.Value, Issue.Action, Issue.Time, Issue.Sample, Issue.Film);
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSide& Arm = Sides[Side];
		if (Arm.Nearest > Arm.Farthest) { continue; } // No cutting samples in a stance-only review.
		UE_LOG(LogTemp, Display, TEXT("GripReview %s: index to little finger %.2f..%.2f mm off the hilt, palm creep up to %.1f cm/s, elbow jolt up to %.2f cm per 60 Hz frame, palm centre in view for %.0f%% of the cuts"),
			Side ? TEXT("left") : TEXT("right"), 10.*Arm.Nearest, 10.*Arm.Farthest, Arm.Creep, Arm.Jolt, 100.*Arm.Seen/FMath::Max(1,CutFrames));
	}
}

#endif
