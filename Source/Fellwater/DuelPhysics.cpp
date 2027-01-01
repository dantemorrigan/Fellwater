#include "FellDuelist.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/World.h"
#include "FellWight.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Fellwater.h"
#include "WightFX.h"
#include "WightRagdoll.h"

namespace
{
	// Interpolating a folded ragdoll and a kneeling pose can sweep a boot
	// through the floor. Bend the actual knee, keeping both bones at length.
	void SupportBoot(FTransform& Thigh, FTransform& Shin, FTransform& Foot, const FTransform& Target, float Time, bool bLeft)
	{
		const FVector Hip = Thigh.GetLocation();
		const FVector Knee = Shin.GetLocation();
		const FVector Ankle = Foot.GetLocation();
		// Plant the right boot before the hips come up. The trailing boot
		// clears the stone as it folds under the body, then accepts weight.
		const double Step = bLeft ? FMath::SmoothStep(.69,1.32,double(Time)) : FMath::SmoothStep(.32,.85,double(Time));
		const double Lift = (bLeft ? 9. : 5.)*FMath::Square(4.*Step*(1.-Step));
		FVector Goal = FMath::Lerp(Ankle,Target.GetLocation(),Step);
		Goal.Z = FMath::Lerp(Ankle.Z,FMath::Max(Ankle.Z,Target.GetLocation().Z+Lift),FMath::SmoothStep(.12f,.68f,Time));
		if (Ankle.Equals(Goal,.001)) { return; }
		const double A = FVector::Dist(Hip,Knee), B = FVector::Dist(Knee,Ankle);
		const FVector Axis = (Goal-Hip).GetSafeNormal();
		const double D = FMath::Clamp(FVector::Dist(Goal,Hip),FMath::Abs(A-B)+.1,A+B-.1);
		const double Along = (A*A+D*D-B*B)/(2.*D);
		FVector Bend = FVector::VectorPlaneProject(Knee-Hip,Axis);
		if (Axis.IsZero() || !Bend.Normalize()) { return; }
		const FVector Hinge = Hip + Axis*Along + Bend*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
		Goal = Hip + Axis*D;
		Thigh.SetRotation(FQuat::FindBetweenVectors(Knee-Hip,Hinge-Hip)*Thigh.GetRotation());
		Shin.SetRotation(FQuat::FindBetweenVectors(Ankle-Knee,Goal-Hinge)*Shin.GetRotation());
		Shin.SetLocation(Hinge);
		Foot.SetLocation(Goal);
	}

	UCapsuleComponent* Rigid(AActor& Owner, FVector From, FVector To, float Radius, float Mass)
	{
		auto* Shape = NewObject<UCapsuleComponent>(&Owner);
		Shape->InitCapsuleSize(Radius,FMath::Max(Radius,float(FVector::Dist(From,To)*.5)));
		Shape->SetWorldLocationAndRotation((From+To)*.5,FRotationMatrix::MakeFromZ(To-From).ToQuat());
		Shape->SetGenerateOverlapEvents(false);
		Shape->SetCanEverAffectNavigation(false);
		Shape->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		Shape->SetCollisionObjectType(ECC_PhysicsBody);
		Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
		Shape->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
		Shape->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
		Shape->SetLinearDamping(.58f);
		Shape->SetAngularDamping(3.6f);
		if (auto* Instance = Shape->GetBodyInstance())
		{
			Instance->SetOverrideIterationCounts(true);
			Instance->SetPositionSolverIterationCount(18);
			Instance->SetVelocitySolverIterationCount(8);
			Instance->SetMaxDepenetrationVelocity(105.f);
		}
		Shape->RegisterComponent();
		Shape->SetMassOverrideInKg(NAME_None,Mass);
		Shape->SetSimulatePhysics(true);
		Shape->SetPhysicsMaxAngularVelocityInRadians(Mass>6.f ? 9.f : 12.f);
		Shape->SetUseCCD(true);
		return Shape;
	}
}

void UFellDuelist::Link(FName Bone, FName Parent, FVector End, float Radius, float Kg, FVector Limits)
{
	const int32 Index = Body->GetBoneIndex(Bone);
	const FTransform Start = Body->GetBoneTransform(Index);
	const FVector Pivot = Start.GetLocation();
	auto* Shape = Rigid(*Foe,Pivot,End,Radius,Kg);
	Shape->SetPhysMaterialOverride(PlateContact);
	UPhysicsConstraintComponent* Constraint = nullptr;
	if (!Parent.IsNone())
	{
		const FLink* Proximal = Links.FindByPredicate([Parent](const FLink& L){return L.Bone == Parent;});
		check(Proximal);
		Constraint = NewObject<UPhysicsConstraintComponent>(Foe);
		Constraint->SetWorldLocationAndRotation(Pivot,FRotationMatrix::MakeFromZX(Foe->GetActorRightVector(),FVector::UpVector).ToQuat());
		Constraint->SetDisableCollision(true);
		Constraint->SetLinearXLimit(LCM_Locked,0);
		Constraint->SetLinearYLimit(LCM_Locked,0);
		Constraint->SetLinearZLimit(LCM_Locked,0);
		Constraint->SetAngularSwing1Limit(ACM_Limited,Limits.X);
		Constraint->SetAngularSwing2Limit(ACM_Limited,Limits.Y);
		Constraint->SetAngularTwistLimit(ACM_Limited,Limits.Z);
		Constraint->SetProjectionEnabled(true);
		// Use projection only as a safety limit. Projecting every frame adds
		// energy back to the shoulders when a heavy breastplate hits the floor.
		Constraint->SetProjectionParams(0.f,0.f,3.5f,35.f);
		const bool Cuirass = Zone(Bone)==1;
		const bool Knee = Bone==TEXT("RightLeg") || Bone==TEXT("LeftLeg");
		Constraint->SetAngularDriveMode(EAngularDriveMode::SLERP);
		Constraint->SetAngularDriveAccelerationMode(true);
		Constraint->SetAngularVelocityDriveSLERP(true);
		Constraint->SetOrientationDriveSLERP(Cuirass || Bone==TEXT("Head"));
		Constraint->SetAngularDriveParams(Cuirass ? 95.f : 24.f,Cuirass ? 18.f : Knee ? 10.f : 7.f,0.f);
		Constraint->RegisterComponent();
		Constraint->SetConstrainedComponents(Shape,NAME_None,Proximal->Shape,NAME_None);
		if (Knee)
		{
			// Bias flexion towards the back of the greave, away from hyperextension.
			const FQuat Centre = FQuat(Foe->GetActorRightVector(),FMath::DegreesToRadians(24.))*Constraint->GetComponentQuat();
			const FQuat Local = Proximal->Shape->GetComponentQuat().Inverse()*Centre;
			Constraint->SetConstraintReferenceOrientation(EConstraintFrame::Frame2,Local.GetAxisX(),Local.GetAxisY());
		}
	}
	Links.Add({Bone, Index, Shape, Constraint, Start.GetRelativeTransform(Shape->GetComponentTransform()), Parent.IsNone()});
}

void UFellDuelist::BuildSkeleton()
{
	PlateContact = NewObject<UPhysicalMaterial>(this);
	PlateContact->Friction = .93f;
	PlateContact->StaticFriction = 1.10f;
	PlateContact->Restitution = .015f;
	PlateContact->bOverrideRestitutionCombineMode = true;
	PlateContact->RestitutionCombineMode = EFrictionCombineMode::Min;
	const auto At = [this](FName Bone){ return Body->GetSocketLocation(Bone); };
	Link(TEXT("Hips"),NAME_None,At(TEXT("Spine02")),14,20,{});
	Link(TEXT("Spine02"),TEXT("Hips"),At(TEXT("Spine01")),11,9,{12,8,11});
	Link(TEXT("Spine01"),TEXT("Spine02"),At(TEXT("Spine")),13,12,{9,7,9});
	Link(TEXT("Spine"),TEXT("Spine01"),At(TEXT("Head")),16,17,{10,7,10});
	Link(TEXT("Head"),TEXT("Spine"),At(TEXT("Head"))+FVector(0,0,17),12,7,{27,19,29});
	for (const TCHAR* Side : {TEXT("Right"),TEXT("Left")})
	{
		const auto Name = [Side](const TCHAR* Part){ return FName(*(FString(Side)+Part)); };
		const FName Arm = Name(TEXT("Arm")), Elbow = Name(TEXT("ForeArm")), Hand = Name(TEXT("Hand"));
		const FName Thigh = Name(TEXT("UpLeg")), Knee = Name(TEXT("Leg")), Foot = Name(TEXT("Foot"));
		Link(Name(TEXT("Shoulder")),TEXT("Spine"),At(Arm),6,2.5f,{20,17,19});
		Link(Arm,Name(TEXT("Shoulder")),At(Elbow),7,5,{86,65,60});
		Link(Elbow,Arm,At(Hand),6,3.7f,{69,27,46});
		Link(Thigh,TEXT("Hips"),At(Knee),10,12,{63,28,29});
		Link(Knee,Thigh,At(Foot),7.5f,6.8f,{54,6,7});
		Link(Foot,Knee,At(Foot)+Foe->GetActorForwardVector()*18.-FVector(0,0,6),6,3,{25,13,14});
	}
	int32 Active = 0;
	for (const auto& L : Links) { Active += L.Shape->IsSimulatingPhysics(); }
	UE_LOG(LogTemp,Display,TEXT("Duel Chaos: %d/%d simulated bodies, %d joints"), Active,Links.Num(),Links.Num()-1);
}

bool UFellDuelist::Recover(float Dt)
{
	Fallen += Dt;
	if (RiseTime<0.f)
	{
		// Allow the body to come to rest. The actor follows the pelvis while
		// the roots of all simulated components remain in world space.
		const auto& Hips = Links[0];
		FVector Rest = (Hips.Socket*Hips.Shape->GetComponentTransform()).GetLocation();
		Rest.Z = 0.;
		const FVector Here = Foe->GetActorLocation();
		Foe->SetActorLocation(Here+(Rest-Here).GetClampedToMaxSize(235.*Dt));
		if (Fallen < .98f || (Fallen<1.55f && (!bLanded || Hips.Shape->GetPhysicsLinearVelocity().Size()>42.))) { return false; }
		for (auto& L : Links) { L.Resting = L.Shape->GetComponentTransform(); }
		const FVector Away = Rest-Foe->Target->GetActorLocation();
		const double Room = FMath::Max(0.,111.-Away.Size2D());
		RiseAnchor = (Rest+Away.GetSafeNormal2D()*Room).GetClampedToMaxSize2D(765.);
		RiseTime = 0.f;
	}
	RiseTime += Dt;
	const FVector Here = Foe->GetActorLocation();
	Foe->SetActorLocation(Here+(RiseAnchor-Here).GetClampedToMaxSize(92.*Dt));
	Foe->TurnTo(Foe->Target->GetActorLocation()-Here,Dt*105.f);
	Rig.RiseCrouch = 1.-FMath::SmoothStep(.93,1.71,double(RiseTime));
	if (RiseTime>=1.74f)
	{
		Fallen = RiseTime = -1.f;
		Foe->Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Balance = 75.f;
		Delay = .32f;
		Foe->Enter(EWightMove::Idle);
		UE_LOG(LogTemp,Display,TEXT("Duel Chaos: recovered at %s"),*Foe->GetActorLocation().ToCompactString());
	}
	return true;
}

// Motors only track pose targets while conscious. The joints retain the
// passive resistance of the armour under gravity, even after a knockout.
void UFellDuelist::Drive(float Dt)
{
	const bool Rising = RiseTime>=0.f;
	if (bReleased || (Fallen>=0.f && !Rising)) { return; }
	const double Wake = Rising ? FMath::SmoothStep(0.,.22,double(RiseTime)) : 1.;
	const double Gain = Wake*(1.-FMath::Exp(-42.*Dt));
	for (const FLink& L : Links)
	{
		if (L.bFree && L.Joint) { continue; }
		const bool Support = !L.Joint || Zone(L.Bone)==3;
		FTransform Goal = L.Socket.Inverse()*Body->GetBoneTransform(L.Index);
		if (Rising)
		{
			// Fold the trunk first, gather the legs, then press up from a
			// low stance. Crossfade in world space from each settled link.
			const double Phase = FMath::SmoothStep(Support ? .23 : 0.,Support ? 1.04 : .90,double(RiseTime));
			Goal.BlendWith(L.Resting,1.-Phase);
			const double Arc = 4.*Phase*(1.-Phase);
			Goal.AddToTranslation(FVector(0.,0.,Arc*(Support ? 3. : 11.)));
		}
		const FTransform Now = L.Shape->GetComponentTransform();
		FVector Desired = (Goal.GetLocation()-Now.GetLocation())*(Rising ? 17. : 24.) + Speed;
		Desired.Z -= GetWorld()->GetGravityZ()*Dt;
		const FVector Velocity = L.Shape->GetPhysicsLinearVelocity();
		const double GripStrength = Gain*(1.-Shock*(Support ? .12 : .58));
		L.Shape->AddImpulse((Desired.GetClampedToMaxSize(Rising ? 186. : 480.)-Velocity)*GripStrength,NAME_None,true);
		FQuat Error = Goal.GetRotation()*Now.GetRotation().Inverse();
		if (Error.W < 0.) { Error = Error * -1.; }
		const FVector Omega = (Error.ToRotationVector()*22.).GetClampedToMaxSize(Rising ? 5. : 11.);
		L.Shape->AddAngularImpulseInRadians((Omega-L.Shape->GetPhysicsAngularVelocityInRadians())*GripStrength,NAME_None,true);
	}
}

void UFellDuelist::Impulse(FName Bone, FVector At, FVector PushForce)
{
	if (Bone == TEXT("RightHand")) { Bone = TEXT("RightForeArm"); }
	if (Bone == TEXT("LeftHand")) { Bone = TEXT("LeftForeArm"); }
	const FLink* Part = Links.FindByPredicate([Bone](const FLink& L){ return L.Bone == Bone; });
	if (!Part) { Part = &Links[3]; }
	const FVector Centre = Part->Shape->GetComponentLocation();
	Part->Shape->AddImpulseAtLocation(PushForce,Centre+(At-Centre).GetClampedToMaxSize(16.));
	Links[0].Shape->AddImpulse(PushForce*.43);
}

void UFellDuelist::DropBlade()
{
	if (bDropped) { return; }
	bDropped = true;
	const FVector Base = Steel->GetComponentLocation();
	auto* Weapon = Rigid(*Foe,Base-Steel->GetUpVector()*18.,Base+Steel->GetUpVector()*107.,3.2f,2.15f);
	Steel->AttachToComponent(Weapon,FAttachmentTransformRules::KeepWorldTransform);
	Weapon->SetPhysicsLinearVelocity(Foe->GetActorRightVector()*116.+FVector(0,0,36));
	Weapon->SetPhysicsAngularVelocityInRadians(Foe->GetActorForwardVector()*5.);
}

void UFellDuelist::Sever(FName Bone)
{
	if (bSevered) { return; }
	bSevered = true;
	const FVector Cut = Body->GetSocketLocation(Bone);
	const FVector Across = Foe->GetActorRightVector();
	if (Bone == TEXT("Head"))
	{
		FLink& Head = Links[4];
		Head.Joint->BreakConstraint();
		Head.bFree = true;
		Head.Shape->AddImpulse((Across*255.+FVector(0,0,170))*7.);
		Head.Shape->SetPhysicsAngularVelocityInRadians(Foe->GetActorForwardVector()*9.);
	}
	else
	{
		bHandOff = true;
		const FVector Palm = Hands[0]->GetComponentLocation();
		auto* Wrist = Rigid(*Foe,Cut,Palm,6.f,1.8f);
		Hands[0]->AttachToComponent(Wrist,FAttachmentTransformRules::KeepWorldTransform);
		Wrist->SetPhysicsLinearVelocity(Across*198.+FVector(0,0,86));
		Wrist->SetPhysicsAngularVelocityInRadians(FVector(3,8,4));
	}
	DropBlade();
	FWightFX::Emit(GetWorld(),EWightCue::Sever,Cut,Across);
	FWightFX::Wound(*Body,Bone,Cut,FVector::UpVector,Across,105.f,false);
	UE_LOG(LogTemp,Display,TEXT("Duel: severed %s at %s"),*Bone.ToString(),*Cut.ToCompactString());
}

void UFellDuelist::Release(FVector Force, FName Bone, FVector At)
{
	bReleased = true;
	DropBlade();
	Foe->Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Impulse(Bone,At,Force);
	UE_LOG(LogTemp,Display,TEXT("Duel Chaos: full release, impulse %.0f"),Force.Size());
}

void UFellDuelist::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Dt,Type,Tick);
	if (Links.IsEmpty()) { return; }
	const FReferenceSkeleton& Skeleton = Body->GetSkinnedAsset()->GetRefSkeleton();
	auto& Local = Body->BoneSpaceTransforms;
	const bool Down = Fallen >= 0.f || bReleased;
	const float Loose = bReleased ? 1.f : Fallen < 0 ? 0.f : 1.f-FMath::SmoothStep(.68f,1.35f,RiseTime);
	TArray<FTransform,TInlineAllocator<96>> World;
	World.SetNumUninitialized(Local.Num());
	FBox Bounds(ForceInit);
	for (int32 I=0; I<Local.Num(); ++I)
	{
		const int32 ParentIndex = Skeleton.GetParentIndex(I);
		const FTransform& Parent = ParentIndex == INDEX_NONE ? Body->GetComponentTransform() : World[ParentIndex];
		const FLink* Part = Links.FindByPredicate([I](const FLink& L){ return L.Index==I; });
		if (Part)
		{
			const FTransform Driven = Part->Socket * Part->Shape->GetComponentTransform();
			// Preserve both sole anchors and their solved knee angles while
			// standing. Secondary motion belongs above the belt.
			const int32 Region = Zone(Part->Bone);
			// While gripping, both arms share the motion of the struck chest.
			// Independent arm rotation resumes as control passes to Chaos.
			const float Live = !Part->Joint || Region==3 || Region==2 ? 0.f : .045f+.42f*Shock;
			const float Amount = Part->bFree && Part->Joint ? 1.f : FMath::Lerp(Live,1.f,Loose);
			const FQuat Rotation = Parent.GetRotation().Inverse()*Driven.GetRotation();
			Local[I].SetRotation(FQuat::Slerp(Local[I].GetRotation(),Rotation,Amount).GetNormalized());
			if (Part->bFree)
			{
				Local[I].SetLocation(FMath::Lerp(Local[I].GetLocation(),Parent.InverseTransformPosition(Driven.GetLocation()),Amount));
			}
		}
		World[I] = Local[I]*Parent;
		if (!bReleased && RiseTime>.12f && Loose>0.f && Part &&
			(Part->Bone==TEXT("RightFoot") || Part->Bone==TEXT("LeftFoot")))
		{
			const int32 Thigh = Skeleton.GetParentIndex(ParentIndex);
			const int32 Pelvis = Skeleton.GetParentIndex(Thigh);
			SupportBoot(World[Thigh],World[ParentIndex],World[I],Body->GetBoneTransform(I),
				RiseTime,Part->Bone==TEXT("LeftFoot"));
			Local[Thigh] = World[Thigh].GetRelativeTransform(World[Pelvis]);
			Local[ParentIndex] = World[ParentIndex].GetRelativeTransform(World[Thigh]);
			Local[I] = World[I].GetRelativeTransform(World[ParentIndex]);
		}
		Bounds += World[I].GetLocation();
	}
	Body->LocalPoseBounds = Bounds.ExpandBy(42.).TransformBy(Body->GetComponentTransform().Inverse());
	Body->RefreshBoneTransforms();
	// Each cuff stays seated on its own forearm, including during recovery.
	// In free fall the supporting hand can let go of the sword.
	for (int32 I=0; I<2; ++I)
	{
		if (I==0 && bHandOff) { continue; }
		const FTransform Arm = Body->GetSocketTransform(I ? TEXT("LeftForeArm") : TEXT("RightForeArm"));
		Hands[I]->SetWorldTransform(HandToArm[I]*Arm);
	}
	if (!bDropped) { Steel->SetWorldTransform(SteelToFist*Hands[0]->GetComponentTransform()); }
	if (Down && !bLanded && Links[3].Shape->GetComponentLocation().Z < 27.)
	{
		bLanded = true;
		FWightFX::Emit(GetWorld(),EWightCue::Fall,Links[3].Shape->GetComponentLocation(),FVector::UpVector);
		UE_LOG(LogTemp,Display,TEXT("Duel Chaos: chest grounded, Z=%.1f"),Links[3].Shape->GetComponentLocation().Z);
	}
}
