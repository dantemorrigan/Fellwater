#include "RowanMotion.h"

#include "Components/PoseableMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

bool FRowanMotion::Initialize(UPoseableMeshComponent& Body, ERowanMove First)
{
	Mesh.Reset();
	if (!Body.GetSkinnedAsset()) { return false; }
	const FReferenceSkeleton& Skeleton = Body.GetSkinnedAsset()->GetRefSkeleton();
	const int32 Hips = Skeleton.FindBoneIndex(TEXT("Hips"));
	const int32 Left = Skeleton.FindBoneIndex(TEXT("LeftUpLeg"));
	const int32 Right = Skeleton.FindBoneIndex(TEXT("RightUpLeg"));
	Head = Skeleton.FindBoneIndex(TEXT("Head"));
	Jaw = Skeleton.FindBoneIndex(TEXT("Jaw"));
	if (Hips == INDEX_NONE || Left == INDEX_NONE || Right == INDEX_NONE || Head == INDEX_NONE) { return false; }

	TArray<FTransform> Rest = Skeleton.GetRefBonePose();
	for (int32 I = 0; I < Rest.Num(); ++I)
	{
		const int32 Parent = Skeleton.GetParentIndex(I);
		if (Parent != INDEX_NONE) { Rest[I] *= Rest[Parent]; }
	}
	// The thigh pivots share a depth in Blender. Use their horizontal span
	// to recover FBX units and yaw without tilting the soles off the ground.
	const FVector Across = Rest[Right].GetLocation() - Rest[Left].GetLocation();
	if (Across.Size2D() < UE_SMALL_NUMBER) { return false; }
	const FQuat Facing = FRotationMatrix::MakeFromZY(FVector::UpVector, Across).ToQuat().Inverse();
	const double Scale = 20.46 / Across.Size2D();
	const FVector Origin = FVector(-2.47, .03, 93.39) - Facing.RotateVector(Rest[Hips].GetLocation() * Scale);
	const FTransform MeshToFeet(Facing, Origin, FVector(Scale));
	for (FTransform& Joint : Rest) { Joint *= MeshToFeet; }
	EyeOffset = Rest[Head].InverseTransformVector(FVector(15.45, 0, 11.3));
	const bool Carrier = First == ERowanMove::Cradle;
	const bool Seated = First == ERowanMove::Vigil;
	if (!Seated && !ReadActions(Skeleton, Rest, MeshToFeet, false)) { return false; }
	if ((Seated || Carrier) && !ReadActions(Skeleton, Rest, MeshToFeet, true)) { return false; }
	if (Carrier)
	{
		// Extend the two sides of the existing grip equally over the stack.
		// The wrist correction keeps the bottom of the chest level.
		auto& Release = Clips[int32(ERowanMove::SetDown)];
		Release.Append(Clips[int32(ERowanMove::Cradle)].GetData(), Rest.Num());
		auto Pitch = [&](FName Joint, double Degrees)
		{
			const int32 I = Skeleton.FindBoneIndex(Joint);
			if (I == INDEX_NONE) { return; }
			const FQuat Bind = Rest[I].GetRotation();
			const FQuat Offset = Bind.Inverse() * FRotator(Degrees,0,0).Quaternion() * Bind;
			Release[I].SetRotation((Release[I].GetRotation() * Offset).GetNormalized());
		};
		Pitch(TEXT("Spine02"), -39.);
		Pitch(TEXT("neck"), 15.);
		Pitch(TEXT("LeftArm"), 63.);
		Pitch(TEXT("RightArm"), 63.);
		Pitch(TEXT("LeftForeArm"), -37.);
		Pitch(TEXT("RightForeArm"), -37.);
		Pitch(TEXT("LeftHand"), 13.);
		Pitch(TEXT("RightHand"), 13.);
	}
	Expressive = !Body.GetSkinnedAsset()->GetMorphTargets().IsEmpty();
	if (Expressive) { Face.Initialize(Body, Rest, Head); }

	Body.SetRelativeTransform(MeshToFeet * FTransform(Body.GetRelativeLocation()));
	Mesh = &Body;
	Playing = ERowanMove::Count;
	UE_LOG(LogTemp, Display, TEXT("Rowan: %d bones, %d Blender actions, scale %.4f, yaw %.1f"),
		Rest.Num(), Seated ? 3 : Carrier ? 11 : int32(ERowanMove::Vigil), Scale, Facing.Rotator().Yaw);
	return true;
}

bool FRowanMotion::ReadActions(const FReferenceSkeleton& Skeleton, const TArray<FTransform>& Rest,
	const FTransform& MeshToFeet, bool Work)
{
	TArray<uint8> Data;
	const TCHAR* File = Work ? TEXT("Forest/HearthFolk.bin") : TEXT("Forest/Rowan.bin");
	if (!FFileHelper::LoadFileToArray(Data, *(FPaths::ProjectContentDir() / File))) { return false; }
	FMemoryReader Reader(Data);
	ANSICHAR Magic[4] = {};
	Reader.Serialize(Magic, sizeof(Magic));
	int32 Tracks = 0;
	Reader << Tracks;
	if (FMemory::Memcmp(Magic, "ROW1", 4) || Tracks <= 0 || Tracks > Rest.Num()) { return false; }
	TArray<int32> Bones;
	for (int32 Track = 0; Track < Tracks; ++Track)
	{
		ANSICHAR Name[32] = {};
		Reader.Serialize(Name, sizeof(Name));
		if (Reader.IsError() || Name[31] != 0) { return false; }
		const int32 Bone = Skeleton.FindBoneIndex(FName(ANSI_TO_TCHAR(Name)));
		if (Bone == INDEX_NONE || Bones.Contains(Bone))
		{
			UE_LOG(LogTemp, Error, TEXT("Rowan: missing or duplicate track %s"), ANSI_TO_TCHAR(Name));
			return false;
		}
		Bones.Add(Bone);
	}

	// Bake the Blender bind-space deltas into FBX parent-local poses once.
	const int32 StartClip = Work ? int32(ERowanMove::Vigil) : 0;
	const int32 EndClip = Work ? int32(ERowanMove::SetDown) : int32(ERowanMove::Vigil);
	for (int32 C = StartClip; C < EndClip; ++C)
	{
		auto& Clip = Clips[C];
		int32 Frames = 0;
		Reader << Frames;
		if (Frames <= 0 || Frames > MAX_int32 / Rest.Num() ||
			int64(Frames) * Tracks * 28 > Reader.TotalSize() - Reader.Tell()) { return false; }
		Clip.Reset(Frames * Rest.Num());
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			const int32 Start = Clip.Num();
			Clip.Append(Skeleton.GetRefBonePose());
			for (const int32 I : Bones)
			{
				float Key[7];
				Reader.Serialize(Key, sizeof(Key));
				if (Reader.IsError()) { return false; }
				const FQuat Delta(Key[0], Key[1], Key[2], Key[3]);
				const FVector Travel(Key[4], Key[5], Key[6]);
				const FQuat Bind = Rest[I].GetRotation();
				const int32 P = Skeleton.GetParentIndex(I);
				const FTransform& Parent = P == INDEX_NONE ? MeshToFeet : Rest[P];
				FTransform& Local = Clip[Start + I];
				Local.SetRotation((Local.GetRotation() * Bind.Inverse() * Delta * Bind).GetNormalized());
				Local.AddToTranslation(Parent.InverseTransformVector(Travel));
			}
		}
	}
	return !Reader.IsError() && Reader.AtEnd();
}

void FRowanMotion::FitStandingBoots(double LeftHeight, double RightHeight)
{
	auto* Body = Mesh.Get();
	if (!Body) { return; }
	const auto& Skeleton = Body->GetSkinnedAsset()->GetRefSkeleton();
	// Fit this instance once, after its first standing pose. Split the
	// small verge height difference across the shin and thigh.
	auto Fit = [&](FName Joint, double Height)
	{
		const int32 Bone = Skeleton.FindBoneIndex(Joint);
		if (Bone == INDEX_NONE) { return; }
		const FTransform Parent = Body->GetBoneTransform(Skeleton.GetParentIndex(Bone));
		const FVector Offset = Parent.InverseTransformVector(FVector(0,0,Height * .5));
		for (auto Move : {ERowanMove::Idle, ERowanMove::Speak, ERowanMove::Wary, ERowanMove::Relieved})
		{
			auto& Keys = Clips[int32(Move)];
			for (int32 I = Bone; I < Keys.Num(); I += Skeleton.GetNum()) { Keys[I].AddToTranslation(Offset); }
		}
	};
	Fit(TEXT("LeftLeg"), LeftHeight);
	Fit(TEXT("LeftFoot"), LeftHeight);
	Fit(TEXT("RightLeg"), RightHeight);
	Fit(TEXT("RightFoot"), RightHeight);
}

void FRowanMotion::BeginLine(FName Line)
{
	Face.BeginLine(Line);
	// A reply can interrupt a gesture without changing the action.
	if (Playing == ERowanMove::Speak && Mesh.IsValid())
	{
		Transition = Mesh->BoneSpaceTransforms;
		BlendTime = 0.f;
	}
}

void FRowanMotion::Pose(ERowanMove Move, float Seconds, float Dt)
{
	UPoseableMeshComponent* Body = Mesh.Get();
	if (!Body || !Body->GetSkinnedAsset() || Move == ERowanMove::Count) { return; }
	auto& Local = Body->BoneSpaceTransforms;
	const int32 Bones = Local.Num();
	if (!Bones || Bones != Body->GetSkinnedAsset()->GetRefSkeleton().GetNum() || Clips[int32(Move)].IsEmpty()) { return; }
	if (Move != Playing)
	{
		Transition = Local;
		BlendTime = Playing == ERowanMove::Count ? 1.f : 0.f;
		Fade = Move == ERowanMove::SetDown ? .93f : Playing == ERowanMove::SetDown ? .67f :
			Move == ERowanMove::Flinch ? .06f : .16f;
		Playing = Move;
	}
	BlendTime = FMath::Min(1.f, BlendTime + Dt / Fade);
	const float Blend = FMath::SmoothStep(0.f, 1.f, BlendTime);
	const auto& Clip = Clips[int32(Move)];
	const int32 Last = Clip.Num() / Bones - 1;
	const bool Loop = Move == ERowanMove::Idle || Move == ERowanMove::Walk ||
		Move == ERowanMove::Run || Move == ERowanMove::Wary || Move == ERowanMove::Speak || Move >= ERowanMove::Vigil;
	const float Elapsed = FMath::Max(0.f, Seconds) * 24.f;
	float Frame = Loop && Last > 0 ? FMath::Fmod(Elapsed, float(Last)) : FMath::Min(Elapsed, float(Last));
	// The locomotion clips end on a distinct sample, unlike the duplicate
	// closing key on idle. Interpolate the last step back to frame zero.
	if ((Move == ERowanMove::Portage || Move == ERowanMove::Walk || Move == ERowanMove::Run) && Last > 0)
	{
		Frame *= float(Last + 1) / Last;
	}
	const int32 First = FMath::FloorToInt(Frame);
	const int32 Next = First == Last && Loop ? 0 : FMath::Min(First + 1, Last);
	for (int32 I = 0; I < Bones; ++I)
	{
		FTransform Target;
		Target.Blend(Clip[First * Bones + I], Clip[Next * Bones + I], Frame - First);
		Local[I].Blend(Transition[I], Target, Blend);
	}
	const float Opening = Expressive ? Face.Perform(*Body, Move, Seconds, Dt) : 0.f;
	if (Expressive && Jaw != INDEX_NONE && Move == ERowanMove::Speak)
	{
		// Keep the lip seal exact even while the shoulders blend between lines.
		Local[Jaw].Blend(Clip[Jaw], Clip[FMath::Min(22, Last) * Bones + Jaw], Opening);
	}
	Body->RefreshBoneTransforms();
}

FVector FRowanMotion::Eyes() const
{
	return Mesh.IsValid() ? Mesh->GetBoneTransform(Head).TransformPosition(EyeOffset) : FVector::ZeroVector;
}
