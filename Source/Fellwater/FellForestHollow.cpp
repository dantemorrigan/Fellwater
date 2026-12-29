#include "FellForestHollow.h"

#include "FellForest.h"
#include "FellCubeMotion.h"
#include "Animation/Skeleton.h"
#include "BoneContainer.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Actor.h"

namespace
{
	constexpr const TCHAR* HollowMesh = TEXT("/Game/Dale/Hollow/SK_Hollow.SK_Hollow");
	constexpr const TCHAR* HollowIdle = TEXT("/Game/Dale/Hollow/Animations/A_Hollow_Idle.A_Hollow_Idle");
	constexpr const TCHAR* HollowStalk = TEXT("/Game/Dale/Hollow/Animations/A_Hollow_Stalk.A_Hollow_Stalk");
}

TSharedPtr<FStreamableHandle> FFellForest::PreloadVisitor()
{
	return UAssetManager::GetStreamableManager().RequestAsyncLoad(TArray<FSoftObjectPath>{
		FSoftObjectPath(HollowMesh),FSoftObjectPath(HollowIdle),FSoftObjectPath(HollowStalk)});
}

bool FFellForestHollow::Create(AActor& Owner, FVector Entry)
{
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
	// Derive the palm normal from the inward curl of the actual fingertips.
	// Turn the hand across the frame so the open palm faces the camera.
	const FVector Fingers = Bind[Knuckle].GetLocation()-Bind[Hand].GetLocation();
	const FVector Curl = Bind[Tips].GetLocation()-Bind[Knuckle].GetLocation();
	const FQuat Closed = FRotationMatrix::MakeFromXZ(Fingers,Curl).ToQuat();
	const FQuat Open = FRotator(-4.,-47.,0.).Quaternion();
	OpenHand = Open * Closed.Inverse() * Bind[Hand].GetRotation();
	KnuckleAxis = Bind[Hand].GetRotation().UnrotateVector(Closed.GetAxisY());
	TipsAxis = Bind[Knuckle].GetRotation().UnrotateVector(Closed.GetAxisY());
	ThumbAxis = Bind[Hand].GetRotation().UnrotateVector(Closed.GetAxisX());
	PalmOffset = Bind[Hand].GetRotation().UnrotateVector(17.4*Closed.GetAxisX());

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
	Base = FTransform(Entry);
	Pose(Entry,Owner.GetActorLocation(),0.f,0.f,0.f);
	UE_LOG(LogTemp,Display,TEXT("Blackwater: SK_Hollow ready, %d joints, stalk %.2fs, idle %.2fs"),
		Bind.Num(),Stalk->GetPlayLength(),Idle->GetPlayLength());
	return true;
}

void FFellForestHollow::Pose(FVector Feet, FVector Eye, float Clock, float Weight, float Offer, float Take)
{
	auto* Body = Mesh.Get();
	if (!Body) { return; }
	Distance += FVector::Dist2D(Feet,Base.GetLocation());
	Base = FTransform((Eye-Feet).GetSafeNormal2D().Rotation(),Feet);
	Body->SetWorldTransform(Base);
	// In Stalk a planted knuckle travels 56.9 cm in 36 of 72 frames.
	// Drive all four supports by distance through the bend.
	const double Phase = FMath::Frac(Cycle());
	const FAnimExtractContext IdleTime(FMath::Fmod(double(Clock),double(Idle->GetPlayLength())));
	const FAnimExtractContext StalkTime(Phase*Stalk->GetPlayLength());
	const FReferenceSkeleton& Rig = Body->GetSkinnedAsset()->GetRefSkeleton();
	auto& Local = Body->BoneSpaceTransforms;
	for (int32 I=0; I<Local.Num(); ++I)
	{
		const FSkeletonPoseBoneIndex Bone(I);
		FTransform Still = Rig.GetRefBonePose()[I], Step = Still;
		if (Weight < 1.f) { Idle->GetBoneTransform(Still,Bone,IdleTime,false); }
		if (Weight > 0.f) { Stalk->GetBoneTransform(Step,Bone,StalkTime,false); }
		Local[I].Blend(Still,Step,Weight);
		const int32 Parent = Rig.GetParentIndex(I);
		Joints[I] = Parent < 0 ? Local[I] : Local[I]*Joints[Parent];
	}
	if (Offer > 0.f)
	{
		RaiseHand(Offer,Eye.Z-Feet.Z,Take);
		for (int32 I : { Arm, Elbow, Hand })
		{
			Local[I] = Joints[I].GetRelativeTransform(Joints[Rig.GetParentIndex(I)]);
		}
		// The idle and stalk clips both have a closed fist. Uncurl the
		// two finger segments and spread the thumb ahead of the exchange.
		const double Spread = FMath::SmoothStep(.08f,.61f,Offer);
		const double Free = FMath::SmoothStep(.12f,.48f,Take);
		auto Open = [&](int32 Bone, FVector Axis, double Angle)
		{
			const FQuat Turn(Axis,FMath::DegreesToRadians(Angle));
			const FQuat Rest = Rig.GetRefBonePose()[Bone].GetRotation();
			Local[Bone].SetRotation(FQuat::Slerp(Local[Bone].GetRotation(),Turn*Rest,Spread));
		};
		Open(Knuckle,KnuckleAxis,8.+8.*Free);
		Open(Tips,TipsAxis,86.+10.*Free);
		Open(Thumb,ThumbAxis,-8.-24.*Free);
	}
	Body->RefreshBoneTransforms();
}

void FFellForestHollow::RaiseHand(double Lift, double EyeHeight, float Take)
{
	// Leave three supports on the ground. The free knuckle lifts first,
	// then the wrist turns over and extends towards the player's hand.
	const FVector Shoulder = Joints[Arm].GetLocation();
	const FVector Upper = Joints[Elbow].GetLocation()-Shoulder;
	const FVector Lower = Joints[Hand].GetLocation()-Joints[Elbow].GetLocation();
	const FVector Start = Joints[Hand].GetLocation();
	const double Reach = FMath::SmoothStep(.22,1.,Lift);
	const double Height = FMath::Clamp(EyeHeight-45.,103.,137.);
	const FVector Gather = FMath::Lerp(Start,FVector(65.,54.,Height),FMath::SmoothStep(0.,.78,Lift));
	// Slide clear of the player's fingers across the underside of the
	// cube. Lower the wrist only after the player supports its weight.
	const double Release = FMath::SmoothStep(.7f,1.16f,Take);
	const FVector Gift = FVector(111.-13.*Release,18.,Height-8.*Release) - ExchangeSlide(Take);
	const FVector Goal = FMath::Lerp(Gather,Gift,Reach)-Shoulder;
	const FVector Axis = Goal.GetSafeNormal();
	const double A = Upper.Size(), B = Lower.Size();
	const double Span = FMath::Clamp(Goal.Size(),FMath::Abs(A-B)+.01,A+B-.01);
	const double Along = (A*A - B*B + Span*Span)/(2.*Span);
	const FVector Pole = FMath::Lerp(Upper.GetSafeNormal(),FVector(-.38,.88,-.97),FMath::SmoothStep(0.,.55,Lift));
	const FVector Bend = FVector::VectorPlaneProject(Pole,Axis).GetSafeNormal();
	const FVector Pivot = Shoulder + Axis*Along + Bend*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
	const FVector Wrist = Shoulder + Axis*Span;
	Joints[Arm].SetRotation(FQuat::FindBetweenVectors(Upper,Pivot-Shoulder)*Joints[Arm].GetRotation());
	Joints[Elbow].SetRotation(FQuat::FindBetweenVectors(Lower,Wrist-Pivot)*Joints[Elbow].GetRotation());
	Joints[Elbow].SetLocation(Pivot);
	Joints[Hand].SetLocation(Wrist);
	Joints[Hand].SetRotation(FQuat::Slerp(Joints[Hand].GetRotation(),OpenHand,FMath::SmoothStep(.03,.63,Lift)));
}

FVector FFellForestHollow::ExchangeSlide(float Take)
{
	// Move perpendicular to the extended fingers, clearing the thumb.
	return FVector(.73135,.682,0.)*(23.*FMath::SmoothStep(.44f,.66f,Take));
}

FVector FFellForestHollow::OnPalm() const
{
	// SK_Hollow's opened palm, pitched down four degrees, has its highest
	// pad 4.49 cm above the hand axis at this seating point.
	return Base.TransformPosition(Joints[Hand].TransformPosition(PalmOffset))
		+ FVector(0.,0.,4.49+.5*FellCubeMotion::SideCm);
}

FVector FFellForestHollow::Foot(FName Joint) const
{
	return Mesh.IsValid() ? Mesh->GetBoneLocation(Joint) : Base.GetLocation();
}
