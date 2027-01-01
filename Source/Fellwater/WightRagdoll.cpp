#include "WightRagdoll.h"

#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "WightFX.h"
#include "WightMotion.h"

FBoxSphereBounds UWightMesh::CalcBounds(const FTransform& LocalToWorld) const
{
	return LocalPoseBounds.IsValid ? FBoxSphereBounds(LocalPoseBounds).TransformBy(LocalToWorld)
		: Super::CalcBounds(LocalToWorld);
}

UWightRagdoll::UWightRagdoll()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UWightRagdoll::Bind(UWightMesh& Body)
{
	if (Skin) { return; }
	Skin = &Body;
	Links.SetNum(Body.BoneSpaceTransforms.Num());
	const FReferenceSkeleton& Rig = Body.GetSkinnedAsset()->GetRefSkeleton();
	const FQuat MeshToFeet = GetOwner()->GetActorQuat().Inverse() * Body.GetComponentQuat();
	for (int32 I = 0; I < Links.Num(); ++I)
	{
		const int32 P = Rig.GetParentIndex(I);
		Links[I].BindRotation = (P == INDEX_NONE ? MeshToFeet : Links[P].BindRotation)
			* Rig.GetRefBonePose()[I].GetRotation();
	}
	ThighL = Body.GetBoneIndex(TEXT("ThighL"));
	ThighR = Body.GetBoneIndex(TEXT("ThighR"));
	ClothL = Body.GetBoneIndex(TEXT("TatterL"));
	ClothR = Body.GetBoneIndex(TEXT("TatterR"));
	Apron = Body.GetBoneIndex(TEXT("TatterMid"));
	SetComponentTickEnabled(true);
}

UCapsuleComponent* UWightRagdoll::Segment(FName Bone, FVector End, float Radius, float Kg, FVector Limits, double Flex)
{
	const int32 Index = Skin->GetBoneIndex(Bone);
	FLink& Link = Links[Index];
	const FTransform Start = Skin->GetBoneTransform(Index);
	const FVector Pivot = Start.GetLocation();
	const FVector Axis = (End - Pivot).GetSafeNormal();
	auto* Shape = NewObject<UCapsuleComponent>(GetOwner());
	Shape->InitCapsuleSize(Radius, FMath::Max(Radius, float(FVector::Distance(Pivot, End)*.5)));
	Shape->SetWorldLocationAndRotation((Pivot + End)*.5, FRotationMatrix::MakeFromZ(Axis).ToQuat());
	Shape->SetCanEverAffectNavigation(false);
	Shape->SetGenerateOverlapEvents(false);
	Shape->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Shape->SetCollisionObjectType(ECC_PhysicsBody);
	Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
	Shape->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Shape->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	// The dropped guard already overlaps the fingers when the weapon opens.
	if (Bone != TEXT("Blade")) { Shape->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block); }
	Shape->SetLinearDamping(.29f);
	Shape->SetAngularDamping(3.4f);
	if (FBodyInstance* Physics = Shape->GetBodyInstance())
	{
		Physics->SetOverrideIterationCounts(true);
		Physics->SetPositionSolverIterationCount(12);
		Physics->SetVelocitySolverIterationCount(4);
		Physics->SetMaxDepenetrationVelocity(125.f);
	}
	Shape->RegisterComponent();
	Shape->SetMassOverrideInKg(NAME_None, Kg);
	Shape->SetSimulatePhysics(true);
	Shape->SetPhysicsMaxAngularVelocityInRadians(10.f);
	Shape->SetUseCCD(Radius < 5);
	Link.Shape = Shape;
	Link.Socket = Start.GetRelativeTransform(Shape->GetComponentTransform());
	Link.bFree = Limits.IsZero();
	if (Link.bFree) { return Shape; }

	const int32 Parent = Skin->GetSkinnedAsset()->GetRefSkeleton().GetParentIndex(Index);
	UCapsuleComponent* Proximal = Links[Parent].Shape;
	// Measure both sides from the same bind axes. A flexed knee at release
	// must use up its travel, never become the centre of a fresh swing arc.
	const FQuat ChildPose = Start.GetRotation() * Link.BindRotation.Inverse();
	const FQuat ParentPose = Skin->GetBoneTransform(Parent).GetRotation() * Links[Parent].BindRotation.Inverse();
	const FVector Hinge = Bone == TEXT("ShinL") ? FVector(.26,1,0).GetSafeNormal() :
		Bone == TEXT("ShinR") ? FVector(-.20,1,0).GetSafeNormal() : FVector::RightVector;
	const FQuat Basis = FRotationMatrix::MakeFromZX(Hinge, -FVector::UpVector).ToQuat();
	const FQuat Frame = ChildPose * Basis;
	FQuat Centre = ParentPose * FQuat(Hinge, -FMath::DegreesToRadians(Flex)) * Basis;
	// The sword hand opens in a pronated position. Preserve its existing
	// axial roll so dropping the sword cannot wrench the forearm around.
	if (Bone == TEXT("HandL") || Bone == TEXT("HandR") || Bone == TEXT("Blade")) { Centre = Frame; }
	auto* Joint = NewObject<UPhysicsConstraintComponent>(GetOwner());
	Link.Joint = Joint;
	Joint->SetWorldLocationAndRotation(Pivot, Frame);
	Joint->SetDisableCollision(true);
	Joint->SetLinearXLimit(LCM_Locked, 0);
	Joint->SetLinearYLimit(LCM_Locked, 0);
	Joint->SetLinearZLimit(LCM_Locked, 0);
	Joint->SetAngularSwing1Limit(ACM_Limited, Limits.X);
	Joint->SetAngularSwing2Limit(ACM_Limited, Limits.Y);
	Joint->SetAngularTwistLimit(ACM_Limited, Limits.Z);
	Joint->SetProjectionEnabled(true);
	Joint->SetProjectionParams(.42f, .13f, 5.f, 48.f);
	Joint->SetAngularDriveMode(EAngularDriveMode::SLERP);
	Joint->SetAngularVelocityDriveSLERP(true);
	Joint->SetAngularDriveAccelerationMode(true);
	Joint->SetAngularDriveParams(0.f, 4.f, 0.f);
	Joint->RegisterComponent();
	Joint->SetConstrainedComponents(Shape, NAME_None, Proximal, NAME_None);
	const FQuat Reference = Proximal->GetComponentQuat().Inverse() * Centre;
	Joint->SetConstraintReferenceOrientation(EConstraintFrame::Frame2, Reference.GetAxisX(), Reference.GetAxisY());
	return Shape;
}

void UWightRagdoll::LowerLeg(const FWightMotion& Motion, bool bDetached)
{
	auto* Shin = Segment(TEXT("ShinR"), Motion.Point(TEXT("FootR")), 7, 5.2f,
		bDetached ? FVector::ZeroVector : FVector(60, 10, 10), -54.);
	auto* Boot = Segment(TEXT("FootR"), Motion.Tip(TEXT("FootR"), {19,0,-8}), 7, 2, {29,16,16});
	if (bDetached)
	{
		const FVector Sweep = GetOwner()->GetActorRightVector()*154. + GetOwner()->GetActorForwardVector()*37.;
		Shin->AddImpulseAtLocation(Sweep*7., Motion.Point(TEXT("ShinR")));
		Boot->SetPhysicsLinearVelocity(Sweep*.28);
	}
}

void UWightRagdoll::Sever(UWightMesh& Body, const FWightMotion& Motion)
{
	Bind(Body);
	LowerLeg(Motion, true);
	UE_LOG(LogTemp, Display, TEXT("Wight: right shin and boot released at the knee"));
}

UCapsuleComponent* UWightRagdoll::FindSegment(FName Bone) const
{
	int32 Index = Skin->GetBoneIndex(Bone);
	while (Index != INDEX_NONE && !Links[Index].Shape)
	{
		Index = Skin->GetSkinnedAsset()->GetRefSkeleton().GetParentIndex(Index);
	}
	return Index != INDEX_NONE ? Links[Index].Shape : nullptr;
}

void UWightRagdoll::Strike(FName Bone, FVector Point, FVector Momentum)
{
	if (!bReleased) { return; }
	UCapsuleComponent* Part = FindSegment(Bone);
	if (!Part) { return; }

	// Only a fraction of the edge momentum transfers through a cut. Limit
	// both the total impulse (kg cm/s) and the speed change of small limbs.
	const double Limit = FMath::Min(360., 55. * Part->GetMass());
	FVector Impulse = (Momentum * .12).GetClampedToMaxSize(Limit);
	Impulse.Z = FMath::Min(Impulse.Z, .25 * Limit);
	const FVector Centre = Part->GetComponentLocation();
	const FVector Lever = (Point - Centre).GetClampedToMaxSize(Part->GetScaledCapsuleRadius());
	Part->AddImpulseAtLocation(Impulse, Centre + Lever);
#if !UE_BUILD_SHIPPING
	// The dropped sword shares the skin, but striking it does not move the corpse.
	if (Part != FindSegment(TEXT("Blade")) && Part->IsSimulatingPhysics() && !Impulse.IsNearlyZero())
	{
		++BodyStrikes;
	}
#endif
	UE_LOG(LogTemp, Verbose, TEXT("Wight Chaos: %s corpse impulse %.1f kg cm/s"), *Bone.ToString(), Impulse.Size());
}

void UWightRagdoll::Release(UWightMesh& Body, const FWightMotion& Motion,
	FVector Push, FName StruckBone, FVector Point, bool bKeepGrip)
{
	if (bReleased) { return; }
	const bool bSevered = Skin != nullptr;
	Bind(Body);
	bReleased = true;
	const auto At = [&](FName Name) { return Motion.Point(Name); };
	auto* Pelvis = Segment(TEXT("Pelvis"), At(TEXT("Waist")), 13, 14, {});
	Segment(TEXT("Waist"), At(TEXT("Chest")), 9, 7, {19,12,12}, -3);
	auto* Chest = Segment(TEXT("Chest"), At(TEXT("Neck1")), 14, 17, {14,10,11});
	Segment(TEXT("Neck1"), At(TEXT("Neck2")), 5, 2.4f, {13,12,8});
	Segment(TEXT("Neck2"), At(TEXT("Neck3")), 5, 2.3f, {12,10,8});
	Segment(TEXT("Neck3"), At(TEXT("Neck4")), 4, 2, {14,11,9});
	Segment(TEXT("Neck4"), At(TEXT("Head")), 5, 2.4f, {17,12,9});
	auto* Helm = Segment(TEXT("Head"), Motion.Tip(TEXT("Head"), {1,0,5}), 13, 6.5, {22,17,22});

	Segment(TEXT("ArmL"), At(TEXT("ElbowL")), 6, 3.6f, {56,47,35}, 13);
	Segment(TEXT("ElbowL"), At(TEXT("WristL")), 6, 3, {53,17,15}, 41);
	Segment(TEXT("WristL"), At(TEXT("HandL")), 5, 2, {16,13,22});
	Segment(TEXT("HandL"), At(TEXT("Blade")), 5, 1.5, {25,18,17});
	Segment(TEXT("ArmR"), At(TEXT("ElbowR")), 6, 3.6f, {56,47,35}, 13);
	Segment(TEXT("ElbowR"), At(TEXT("WristR")), 6, 3, {53,17,15}, 41);
	Segment(TEXT("WristR"), At(TEXT("HandR")), 6, 2, {16,13,22});
	Segment(TEXT("HandR"), Motion.Tip(TEXT("HandR"), {3,0,-17}), 5, 1.5, {25,18,17});

	Segment(TEXT("ThighL"), At(TEXT("ShinL")), 8.5, 9, {42,28,23}, 24);
	Segment(TEXT("ShinL"), At(TEXT("FootL")), 7, 5.2f, {60,10,10}, -54);
	Segment(TEXT("FootL"), Motion.Tip(TEXT("FootL"), {19,0,-10}), 7, 2, {29,16,16});
	Segment(TEXT("ThighR"), At(TEXT("Stump")), 8.5, 9, {42,28,23}, 24);
	if (!bSevered) { LowerLeg(Motion, false); }
	auto* Blade = Segment(TEXT("Blade"), Motion.BladeTip(), 2.1f, 2.25,
		bKeepGrip ? FVector(10, 9, 9) : FVector::ZeroVector);
	if (!bKeepGrip) { Blade->SetPhysicsLinearVelocity(-GetOwner()->GetActorRightVector()*76.); }

	// An impulse at the source of contact lets the long neck, hands and
	// armour lag behind. Leave the severed leg where it landed.
	Chest->AddImpulse(Push * (bSevered ? 1.43 : 1.12));
	Pelvis->AddImpulse(Push * .44);
	if (bSevered) { Helm->AddImpulse(Push * .36); }
	else if (UCapsuleComponent* Struck = FindSegment(StruckBone))
	{
		Struck->AddImpulseAtLocation(Push * .44, Point);
	}
	int32 Simulated = 0;
	for (const FLink& Link : Links) { Simulated += Link.Shape && Link.Shape->IsSimulatingPhysics(); }
	UE_LOG(LogTemp, Display, TEXT("Wight Chaos: %d bodies, severed=%d, chest=%s, impulse=%s"),
		Simulated, int32(bSevered), *Chest->GetComponentLocation().ToString(), *Push.ToString());
}

void UWightRagdoll::DropBlade()
{
	FLink& Weapon = Links[Skin->GetBoneIndex(TEXT("Blade"))];
	if (!Weapon.Joint) { return; }
	Weapon.Joint->DestroyComponent();
	Weapon.Joint = nullptr;
	Weapon.bFree = true;
}

bool UWightRagdoll::FindRiseBase(const AActor& Player, FTransform& Base) const
{
	if (!bReleased || Age < 1.25f) { return false; }
	// A shoulder can rest on a rock above the landing sound's short trace.
	// Don't leave a survivor stuck there waiting for that cue.
	if (Age < 2.4f && (!bLanded || FindSegment(TEXT("Pelvis"))->GetPhysicsLinearVelocity().SizeSquared() > 75.*75.))
	{
		return false;
	}
	const FVector Hip = Skin->GetSocketLocation(TEXT("Pelvis"));
	const FVector Feet = .5 * (Skin->GetSocketLocation(TEXT("FootL")) + Skin->GetSocketLocation(TEXT("FootR")));
	const FVector Forward = (Feet - Hip).GetSafeNormal2D(UE_SMALL_NUMBER, GetOwner()->GetActorForwardVector());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(WightRise), false, GetOwner());
	Query.AddIgnoredActor(&Player);
	// The folded key carries the hips 70 cm behind the standing mark.
	// On a crowded bank shorten this reach before changing direction.
	const FVector Side = FVector::UpVector.Cross(Forward);
	for (const FVector Offset : {Forward * 70., Forward * 42., Forward * 19., FVector::ZeroVector,
		Forward * 40. + Side * 54., Forward * 40. - Side * 54., Side * 70., Side * -70., Forward * -70.})
	{
		const FVector Probe = Hip + Offset;
		if (FVector::DistSquared2D(Probe, Player.GetActorLocation()) < 66.*66.) { continue; }
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, Probe + FVector(0,0,25), Probe - FVector(0,0,155),
			ECC_Visibility, Query) || Floor.ImpactNormal.Z < .72) { continue; }
		const FVector Centre = Floor.ImpactPoint + FVector(0,0,117);
		if (GetWorld()->LineTraceTestByChannel(Hip + FVector(0,0,25), Centre, ECC_Visibility, Query) ||
			GetWorld()->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Visibility,
				FCollisionShape::MakeCapsule(27.f, 92.f), Query)) { continue; }
		Base = FTransform(Forward.Rotation(), Floor.ImpactPoint);
		return true;
	}
	return false;
}

void UWightRagdoll::Recover()
{
	SetComponentTickEnabled(false);
	for (FLink& Link : Links)
	{
		if (Link.Joint) { Link.Joint->DestroyComponent(); }
	}
	for (FLink& Link : Links)
	{
		if (Link.Shape) { Link.Shape->DestroyComponent(); }
	}
	Links.Reset();
	Skin = nullptr;
	bReleased = bLanded = false;
	Age = 0.f;
}

void UWightRagdoll::Drape(float Dt)
{
	// All three skirt strips are siblings of the thighs. Transfer their
	// swing in pelvis space, without twisting the fabric with the greaves.
	auto& Pose = Skin->BoneSpaceTransforms;
	const auto& Rest = Skin->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
	const int32 Hip = Skin->GetSkinnedAsset()->GetRefSkeleton().GetParentIndex(ThighL);
	const FVector Axis = Links[Hip].BindRotation.UnrotateVector(-FVector::UpVector);
	const auto Swing = [&](int32 Index)
	{
		const FQuat Bend = Pose[Index].GetRotation() * Rest[Index].GetRotation().Inverse();
		return FQuat::FindBetweenNormals(Axis, Bend.RotateVector(Axis));
	};
	const FQuat Left = Swing(ThighL);
	const FQuat Right = Swing(ThighR);
	const auto Follow = [&](int32 Index, FQuat Direction)
	{
		const FQuat Target = Direction * Rest[Index].GetRotation();
		Pose[Index].SetRotation(FQuat::Slerp(Pose[Index].GetRotation(), Target, 1.-FMath::Exp(-14.*Dt)));
	};
	Follow(ClothL, Left);
	Follow(ClothR, Right);
	Follow(Apron, FQuat::Slerp(Left, Right, .5));
}

void UWightRagdoll::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (!Skin) { return; }
	const FReferenceSkeleton& Skeleton = Skin->GetSkinnedAsset()->GetRefSkeleton();
	TArray<FTransform, TInlineAllocator<40>> World;
	World.SetNumUninitialized(Links.Num());
	FBox PoseBounds(ForceInit);
	for (int32 I = 0; I < Links.Num(); ++I)
	{
		const int32 P = Skeleton.GetParentIndex(I);
		const FTransform& Parent = P == INDEX_NONE ? Skin->GetComponentTransform() : World[P];
		FTransform& Local = Skin->BoneSpaceTransforms[I];
		const FLink& Link = Links[I];
		if (Link.Shape)
		{
			const FTransform Driven = Link.Socket * Link.Shape->GetComponentTransform();
			PoseBounds += Link.Shape->Bounds.GetBox();
			// Never stretch connected bones to compensate for solver error.
			Local.SetRotation(Parent.GetRotation().Inverse() * Driven.GetRotation());
			if (Link.bFree) { Local.SetLocation(Parent.InverseTransformPosition(Driven.GetLocation())); }
		}
		World[I] = Local * Parent;
		if (P != INDEX_NONE) { PoseBounds += World[I].GetLocation(); }
	}
	if (bReleased)
	{
		Drape(DeltaTime);
		// Include the skin, armour and hanging cloth beyond the physics shapes.
		Skin->LocalPoseBounds = PoseBounds.ExpandBy(36.).TransformBy(Skin->GetComponentTransform().Inverse());
	}
	Skin->RefreshBoneTransforms();
	if (!bReleased) { return; }
	Age += DeltaTime;
#if !UE_BUILD_SHIPPING
	if (Age >= 1.25f && Age - DeltaTime < 1.25f)
	{
		const auto Bend = [&](FName Bone)
		{
			const int32 I = Skin->GetBoneIndex(Bone);
			return FMath::RadiansToDegrees(Skin->BoneSpaceTransforms[I].GetRotation().AngularDistance(
				Skeleton.GetRefBonePose()[I].GetRotation()));
		};
		UE_LOG(LogTemp, Display, TEXT("Wight Chaos: degrees from bind, waist %.1f chest %.1f neck %.1f/%.1f/%.1f/%.1f head %.1f left thigh %.1f knee %.1f"),
			Bend(TEXT("Waist")), Bend(TEXT("Chest")), Bend(TEXT("Neck1")), Bend(TEXT("Neck2")), Bend(TEXT("Neck3")),
			Bend(TEXT("Neck4")), Bend(TEXT("Head")), Bend(TEXT("ThighL")), Bend(TEXT("ShinL")));
	}
#endif
	if (bLanded) { return; }
	UCapsuleComponent* Chest = Links[Skin->GetBoneIndex(TEXT("Chest"))].Shape;
	const FVector Centre = Chest->GetComponentLocation();
	FHitResult Floor;
	if (Age > .12f && GetWorld()->LineTraceSingleByObjectType(Floor, Centre, Centre - FVector(0,0,24),
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(WightLanding), false, GetOwner())))
	{
		bLanded = true;
		FWightFX::Emit(GetWorld(), EWightCue::Fall, Floor.ImpactPoint, Floor.ImpactNormal);
		UE_LOG(LogTemp, Display, TEXT("Wight Chaos: chest reached ground in %.2f s at %s"), Age, *Centre.ToString());
	}
}
