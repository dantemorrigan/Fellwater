#include "FellForestHollow.h"

#include "FellForest.h"
#include "FellCubeMotion.h"
#include "Animation/Skeleton.h"
#include "BoneContainer.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Actor.h"

namespace
{
	constexpr const TCHAR* HollowMesh = TEXT("/Game/Dale/Hollow/SK_HollowOffer.SK_HollowOffer");
	constexpr const TCHAR* HollowIdle = TEXT("/Game/Dale/Hollow/Animations/A_Hollow_Idle.A_Hollow_Idle");
	constexpr const TCHAR* HollowStalk = TEXT("/Game/Dale/Hollow/Animations/A_Hollow_Stalk.A_Hollow_Stalk");
	constexpr double PalmYaw = -59.;
}

TSharedPtr<FStreamableHandle> FFellForest::PreloadVisitor()
{
	return UAssetManager::GetStreamableManager().RequestAsyncLoad(TArray<FSoftObjectPath>{
		FSoftObjectPath(HollowMesh),FSoftObjectPath(HollowIdle),FSoftObjectPath(HollowStalk)});
}

bool FFellForestHollow::Create(AActor& Owner, FVector Entry, FVector StartHeading, UStaticMeshComponent* Ground)
{
	Terrain = Ground;
	auto* Skin = LoadObject<USkeletalMesh>(nullptr,HollowMesh);
	Idle.Reset(LoadObject<UAnimSequence>(nullptr,HollowIdle));
	Stalk.Reset(LoadObject<UAnimSequence>(nullptr,HollowStalk));
	if (!Skin || !Idle.IsValid() || !Stalk.IsValid() || !Skin->GetSkeleton() ||
		Skin->GetSkeleton() != Idle->GetSkeleton() || Skin->GetSkeleton() != Stalk->GetSkeleton()) { return false; }
	const FReferenceSkeleton& Rig = Skin->GetRefSkeleton();
	Head = Rig.FindBoneIndex(TEXT("Head"));
	Arm = Rig.FindBoneIndex(TEXT("ArmR"));
	Elbow = Rig.FindBoneIndex(TEXT("ElbowR"));
	Hand = Rig.FindBoneIndex(TEXT("HandR"));
	Knuckle = Rig.FindBoneIndex(TEXT("KnuckleR"));
	Tips = Rig.FindBoneIndex(TEXT("TipsR"));
	Thumb = Rig.FindBoneIndex(TEXT("ThumbR"));
	if (Head < 0 || Arm < 0 || Elbow < 0 || Hand < 0 || Knuckle < 0 || Tips < 0 || Thumb < 0) { return false; }
	Bind = Rig.GetRefBonePose();
	const FReferenceSkeleton& Tracks = Skin->GetSkeleton()->GetReferenceSkeleton();
	if (Tracks.GetNum() != Bind.Num()) { return false; }
	for (int32 I=0; I<Bind.Num(); ++I)
	{
		if (Rig.GetBoneName(I) != Tracks.GetBoneName(I)) { return false; }
		const int32 Parent = Rig.GetParentIndex(I);
		if (Parent >= 0) { Bind[I] *= Bind[Parent]; }
	}
	Joints = Bind;
	// SK_Hollow's weight-bearing pads are behind the knuckles and ahead
	// of the toe pivots. Express the measured skin offsets in bone space.
	auto Support = [&](int32 Index, FName Pad, double Strike, FVector Offset)
	{
		auto& L = Legs[Index];
		L.Pad = Rig.FindBoneIndex(Pad);
		if (L.Pad < 0) { return false; }
		L.End = Rig.GetParentIndex(L.Pad);
		L.Hinge = Rig.GetParentIndex(L.End);
		L.Upper = Rig.GetParentIndex(L.Hinge);
		L.Strike = Strike;
		L.Sole = Bind[L.Pad].GetRotation().UnrotateVector(Offset);
		return true;
	};
	if (!Support(0,TEXT("KnuckleL"),0.,FVector(-2.5,3.5,-9.7)) ||
		!Support(1,TEXT("KnuckleR"),.5,FVector(-2.5,-3.5,-9.7)) ||
		!Support(2,TEXT("ToeL"),.75,FVector(10.3,.6,-4.4)) ||
		!Support(3,TEXT("ToeR"),.25,FVector(10.3,-.6,-4.4))) { return false; }
	// Derive the palm normal from the inward curl of the actual fingertips.
	// Turn the hand across the frame so the open palm faces the camera.
	const FVector Fingers = Bind[Knuckle].GetLocation()-Bind[Hand].GetLocation();
	const FVector Curl = Bind[Tips].GetLocation()-Bind[Knuckle].GetLocation();
	const FQuat Closed = FRotationMatrix::MakeFromXZ(Fingers,Curl).ToQuat();
	// The pad rises towards the fingers. Pitch the wrist to level its
	// bearing surface, then mark the centre between the heel and knuckles.
	const FQuat Open = FRotator(-5.5,PalmYaw,0.).Quaternion();
	OpenHand = Open * Closed.Inverse() * Bind[Hand].GetRotation();
	KnuckleAxis = Bind[Hand].GetRotation().UnrotateVector(Closed.GetAxisY());
	TipsAxis = Bind[Knuckle].GetRotation().UnrotateVector(Closed.GetAxisY());
	ThumbAxis = Bind[Hand].GetRotation().UnrotateVector(Closed.GetAxisX());
	const FVector Seat = FRotator(0.,PalmYaw,0.).RotateVector(FVector(18.5,0.,2.70));
	PalmOffset = OpenHand.UnrotateVector(Seat);

	auto* Body = NewObject<UPoseableMeshComponent>(&Owner);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->SetCastShadow(true);
	Body->SetCastContactShadow(true);
	Body->SetBoundsScale(1.65f);
	Body->SetSkinnedAssetAndUpdate(Skin);
	Body->SetWorldLocation(Entry);
	Body->RegisterComponent();
	if (Body->BoneSpaceTransforms.Num() != Bind.Num())
	{
		Body->DestroyComponent();
		return false;
	}
	Mesh = Body;
	Base = FTransform(StartHeading.Rotation(),Entry);
	Pose(Entry,Owner.GetActorLocation(),0.,0.f,0.f,0.f);
	UE_LOG(LogTemp,Display,TEXT("Blackwater: SK_Hollow ready, %d joints, stalk %.2fs, idle %.2fs"),
		Bind.Num(),Stalk->GetPlayLength(),Idle->GetPlayLength());
	return true;
}

void FFellForestHollow::SetWalkLength(double Length)
{
	// Stalk advances 1.58 cm per frame at 60 fps. Finish a whole number
	// of 72-frame cycles with the right fist free, as in Idle.
	const int32 Cycles = FMath::Max(1,FMath::RoundToInt32(Length/113.8));
	if (Length > 0.) { Stride = Length/Cycles; }
}

void FFellForestHollow::Pose(FVector Feet, FVector Eye, double PathDistance, float Clock, float Weight, float Offer, float Take)
{
	auto* Body = Mesh.Get();
	if (!Body) { return; }
	const float Dt = LastClock < 0.f ? 0.f : FMath::Max(0.f,Clock-LastClock);
	const FVector Travel = Feet-Base.GetLocation();
	// A frame can cross a corner of the path. Summing frame-to-frame
	// chords loses the last toe contact by a fraction of a cycle.
	Distance = PathDistance;
	// Enter facing along the concealed run. Turn with the shoulders,
	// including the last step into the stationary offering pose.
	const FVector Forward = Base.GetRotation().GetAxisX();
	const FVector Heading = Travel.SizeSquared2D() > .0001 ? Travel.GetSafeNormal2D() : Forward;
	const double FacePlayer = FMath::SmoothStep(275.,505.,Distance)*(1.-.86*Weight);
	const FVector Desired = FMath::Lerp(Heading,(Eye-Feet).GetSafeNormal2D(),FacePlayer);
	// Commit to the handoff before the player leans in. Camera movement
	// must not steer the outstretched arm or lift the supporting palm.
	const double Tracking = Offer > 0.f ? 0. : 1.-FMath::Exp(-14.*Dt);
	Base = FTransform(FMath::Lerp(Forward,Desired,Tracking).Rotation(),Feet);
	const double Phase = FMath::Frac(Cycle());
	const FAnimExtractContext IdleTime(FMath::Fmod(double(Clock),double(Idle->GetPlayLength())));
	const FAnimExtractContext StalkTime(Phase*Stalk->GetPlayLength());
	const FReferenceSkeleton& Rig = Body->GetSkinnedAsset()->GetRefSkeleton();
	auto& Local = Body->BoneSpaceTransforms;
	// Shift over KnuckleL while the right arm unloads. Solve the three
	// grounded pads against their original anchors after the weight shift.
	const FVector Brace = FVector(-1.,-3.5,-1.)*FMath::SmoothStep(0.f,.26f,Offer);
	for (int32 I=0; I<Local.Num(); ++I)
	{
		const FSkeletonPoseBoneIndex Bone(I);
		FTransform Still = Rig.GetRefBonePose()[I], Step = Still;
		if (Weight < 1.f) { Idle->GetBoneTransform(Still,Bone,IdleTime,false); }
		if (Weight > 0.f) { Stalk->GetBoneTransform(Step,Bone,StalkTime,false); }
		Local[I].Blend(Still,Step,Weight);
		const int32 Parent = Rig.GetParentIndex(I);
		if (Parent < 0) { Local[I].AddToTranslation(Brace); }
		Joints[I] = Parent < 0 ? Local[I] : Local[I]*Joints[Parent];
	}
	PlantFeet(Dt);
	LastClock = Clock;
	Body->SetWorldTransform(Base);
	for (const FSupport& L : Legs)
	{
		for (int32 I : { L.Upper, L.Hinge, L.End })
		{
			Local[I] = Joints[I].GetRelativeTransform(Joints[Rig.GetParentIndex(I)]);
		}
	}
	if (Offer > 0.f)
	{
		if (!PalmHeight.IsSet())
		{
			const double Floor = Base.GetLocation().Z;
			PalmHeight = FMath::Clamp(Eye.Z-45.,Floor+103.,Floor+137.);
		}
		const double Glance = FMath::SmoothStep(.23f,.63f,Offer)*(1.-FMath::SmoothStep(.82f,1.36f,Take));
		const FQuat Nod = FRotator(-9.*Glance,3.*Glance,-3.*Glance).Quaternion();
		Joints[Head].SetRotation(Nod*Joints[Head].GetRotation());
		RaiseHand(Offer,Take);
		for (int32 I : { Head, Arm, Elbow, Hand })
		{
			Local[I] = Joints[I].GetRelativeTransform(Joints[Rig.GetParentIndex(I)]);
		}
		// The idle and stalk clips both have a closed fist. Uncurl the
		// two finger segments and spread the thumb ahead of the exchange.
		const double Spread = FMath::SmoothStep(.17f,.60f,Offer);
		const double Free = FMath::SmoothStep(.025f,.37f,Take-ContactTime);
		auto Open = [&](int32 Bone, FVector Axis, double Angle)
		{
			const FQuat Turn(Axis,FMath::DegreesToRadians(Angle));
			const FQuat Rest = Rig.GetRefBonePose()[Bone].GetRotation();
			Local[Bone].SetRotation(FQuat::Slerp(Local[Bone].GetRotation(),Turn*Rest,Spread));
		};
		Open(Knuckle,KnuckleAxis,8.+8.*Free);
		Open(Tips,TipsAxis,80.+10.*Free);
		Open(Thumb,ThumbAxis,-13.-19.*Free);
	}
	Body->RefreshBoneTransforms();
	if (!bReported && Distance > 0. && Offer <= 0.f)
	{
		MeasureFooting();
		if (Weight <= 0.f && Distance > Stride)
		{
			bReported = true;
			UE_LOG(LogTemp,Display,TEXT("Blackwater: Hollow footing %.1f cm, stride %.2f cm, missed traces %d"),
				Distance,Stride,Misses);
			for (const FSupport& L : Legs)
			{
				UE_LOG(LogTemp,Display,TEXT("Blackwater: %s contacts %d samples %d max drift %.3f cm, pad error %.3f cm"),
					*Rig.GetBoneName(L.Pad).ToString(),L.Contacts,L.Samples,L.Drift,L.Error);
			}
		}
	}
}

void FFellForestHollow::PlantFeet(float DeltaTime)
{
	const FVector Root = Base.GetLocation();
	const FVector Up(0.,0.,240.);
	double Mean = 0., Ceiling = Root.Z + 35.;
	for (FSupport& L : Legs)
	{
		// Touchdown markers in A_Hollow_Stalk are staggered by 18 frames.
		// The planted portion remains level through frame 40 of each step.
		const double Frame = 72.*FMath::Frac(1.+Cycle()-L.Strike);
		const bool Loaded = Frame <= 40.;
		if (Frame >= 49.) { L.bAnchored = false; }
		const FVector Pad = Joints[L.Pad].TransformPosition(L.Sole);
		FVector Floor = Base.TransformPosition(FVector(Pad.X,Pad.Y,0.));
		FQuat Rotation = Base.GetRotation()*Joints[L.End].GetRotation();
		if (!Loaded || !L.bAnchored)
		{
			FHitResult Hit;
			if (Terrain.IsValid() && Terrain->LineTraceComponent(Hit,Floor+Up,Floor-Up,FCollisionQueryParams::DefaultQueryParam))
			{
				Floor = Hit.ImpactPoint;
				const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector,Hit.ImpactNormal);
				Rotation = FQuat::Slerp(FQuat::Identity,Tilt,1.-FMath::SmoothStep(0.,13.,Pad.Z))*Rotation;
			}
			else { ++Misses; }
			if (Loaded)
			{
				L.Anchor = Floor;
				L.PlantRotation = Rotation;
				L.bAnchored = true;
			}
		}
		if (L.bAnchored)
		{
			const double Unload = FMath::SmoothStep(40.,49.,Frame);
			Floor = FMath::Lerp(L.Anchor,Floor,Unload);
			Rotation = FQuat::Slerp(L.PlantRotation,Rotation,Unload);
		}
		if (Loaded && !L.bLoaded) { ++L.Contacts; }
		L.bLoaded = Loaded;
		Mean += .25*Floor.Z;
		// Preserve the recorded lift arc over the new ground contour. The
		// skin pad, not the ankle or wrist joint, stays pinned in world space.
		if (!Loaded) { Floor.Z += FMath::Max(0.,Pad.Z); }
		const FVector Lever = Joints[L.End].InverseTransformPosition(Pad);
		L.Goal = Floor - Rotation.RotateVector(Lever);
		L.Rotation = Base.GetRotation().Inverse()*Rotation;

		// Lower the body when a downhill support would otherwise exceed
		// the limb's reach. Reserve a little flex to avoid straight elbows.
		const FVector Socket = Joints[L.Upper].GetLocation();
		const FVector Joint = Joints[L.Hinge].GetLocation();
		const double Reach = FVector::Dist(Socket,Joint) + FVector::Dist(Joint,Joints[L.End].GetLocation()) - 1.5;
		const double SpanSq = FVector::DistSquared2D(Base.TransformPosition(Socket),L.Goal);
		Ceiling = FMath::Min(Ceiling,L.Goal.Z - Socket.Z + FMath::Sqrt(FMath::Max(0.,Reach*Reach-SpanSq)));
	}
	// Follow the four ground samples with the original shoulder and hip
	// compression intact. A single terrain triangle should not jerk the spine.
	const double Height = FMath::Min(FMath::Lerp(Root.Z,Mean,.72),Ceiling);
	RootHeight = LastClock < 0.f ? Height : FMath::Min(Ceiling,
		FMath::Lerp(RootHeight,Height,1.-FMath::Exp(-16.*DeltaTime)));
	Base.SetLocation(FVector(Root.X,Root.Y,RootHeight));
	for (const FSupport& L : Legs)
	{
		const FVector Pole = Joints[L.Hinge].GetLocation()-Joints[L.Upper].GetLocation();
		BendLimb(L.Upper,L.Hinge,L.End,Base.InverseTransformPosition(L.Goal),Pole);
		Joints[L.End].SetRotation(L.Rotation);
	}
}

void FFellForestHollow::MeasureFooting()
{
	// Read the evaluated mesh, independent of the solver's target positions.
	for (FSupport& L : Legs)
	{
		if (L.bLoaded)
		{
			const FVector World = Mesh->GetBoneTransform(L.Pad).TransformPosition(L.Sole);
			if (L.MeasuredContact != L.Contacts)
			{
				L.First = World;
				L.MeasuredContact = L.Contacts;
			}
			++L.Samples;
			L.Drift = FMath::Max(L.Drift,FVector::Dist2D(World,L.First));
			L.Error = FMath::Max(L.Error,FVector::Dist(World,L.Anchor));
		}
	}
}

void FFellForestHollow::BendLimb(int32 Start, int32 Mid, int32 End, FVector Target, FVector Pole)
{
	const FVector Socket = Joints[Start].GetLocation();
	const FVector Upper = Joints[Mid].GetLocation()-Socket;
	const FVector Lower = Joints[End].GetLocation()-Joints[Mid].GetLocation();
	const FVector Goal = Target-Socket;
	const FVector Axis = Goal.GetSafeNormal();
	const double A = Upper.Size(), B = Lower.Size();
	const double Span = FMath::Clamp(Goal.Size(),FMath::Abs(A-B)+.01,A+B-.01);
	const double Along = (A*A - B*B + Span*Span)/(2.*Span);
	const FVector Bend = FVector::VectorPlaneProject(Pole,Axis).GetSafeNormal();
	const FVector Pivot = Socket + Axis*Along + Bend*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
	const FVector Tip = Socket + Axis*Span;
	Joints[Start].SetRotation(FQuat::FindBetweenVectors(Upper,Pivot-Socket)*Joints[Start].GetRotation());
	Joints[Mid].SetRotation(FQuat::FindBetweenVectors(Lower,Tip-Pivot)*Joints[Mid].GetRotation());
	Joints[Mid].SetLocation(Pivot);
	Joints[End].SetLocation(Tip);
}

void FFellForestHollow::RaiseHand(double Lift, float Take)
{
	// Leave three supports on the ground. The free knuckle lifts first,
	// then the wrist turns over and extends towards the player's hand.
	const FVector Shoulder = Joints[Arm].GetLocation();
	const FVector Upper = Joints[Elbow].GetLocation()-Shoulder;
	const FVector Start = Joints[Hand].GetLocation();
	const double Reach = FMath::SmoothStep(.40,1.,Lift);
	// Unload vertically as the cube lifts. The elbow draws back only once
	// the fingertips have clearance, without sliding under the player's hand.
	const float SinceContact = Take-ContactTime;
	const double Lower = FMath::SmoothStep(.11f,.42f,SinceContact);
	const double Retract = FMath::SmoothStep(.28f,.83f,SinceContact);
	// A planted shoulder still breathes. Keep the offered palm at the
	// same world height until the grasp and return below the cube.
	const double Height = PalmHeight.GetValue()-Base.GetLocation().Z;
	const FVector Tuck(65.,54.,Height-26.*Retract);
	const FVector Gather = FMath::Lerp(Start,Tuck,FMath::SmoothStep(.045,.60,Lift));
	const FVector Gift(111.-23.*Retract,18.,Height-4.*Lower-5.*Retract);
	const FVector Pole = FMath::Lerp(Upper.GetSafeNormal(),FVector(-.38,.88,-.97),FMath::SmoothStep(0.,.55,Lift));
	BendLimb(Arm,Elbow,Hand,FMath::Lerp(Gather,Gift,Reach),Pole);
	Joints[Hand].SetRotation(FQuat::Slerp(Joints[Hand].GetRotation(),OpenHand,FMath::SmoothStep(.10,.59,Lift)));
}

FVector FFellForestHollow::OnPalm() const
{
	return Base.TransformPosition(Joints[Hand].TransformPosition(PalmOffset))
		+ FVector::UpVector*(.5*FellCubeMotion::SideCm);
}

FQuat FFellForestHollow::CubeOrientation() const
{
	// Keep the base horizontal with one edge parallel to the fingers.
	return Base.GetRotation()*FRotator(0.,PalmYaw-90.,0.).Quaternion();
}

FVector FFellForestHollow::Foot(FName Joint) const
{
	return Mesh.IsValid() ? Mesh->GetBoneLocation(Joint) : Base.GetLocation();
}
