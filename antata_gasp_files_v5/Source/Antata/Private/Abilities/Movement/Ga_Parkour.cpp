#include "Abilities/Movement/Ga_Parkour.h"

#include "Abilities/Movement/MovementTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"
#include "Locomotion/AntataLocomotionComponent.h"
#include "Locomotion/LocomotionTags.h"
#include "MotionWarpingComponent.h"

namespace
{
	constexpr float WallProbeStep = 30.f;
	constexpr float ProbeRadius = 10.f;
	constexpr float MaxWallNormalZ = 0.5f;
	constexpr float TopInset = 12.f;
	constexpr float TopProbeDrop = 5.f;
	constexpr float MantleInset = 10.f;
	constexpr float LandingClearance = 15.f;
	constexpr float DebugTime = 2.f;
}

namespace
{
	// One definition of "inside something" for the whole recovery path.
	FCollisionShape RecoveryShape(const UCapsuleComponent* Capsule)
	{
		return FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() - 1.f, Capsule->GetScaledCapsuleHalfHeight() - 1.f);
	}

	bool IsClearSpot(const ACharacter* Character, const FVector& Center)
	{
		const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		return !Character->GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, Capsule->GetCollisionObjectType(),
			RecoveryShape(Capsule), FCollisionQueryParams(SCENE_QUERY_STAT(ParkourRecover), false, Character),
			FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
	}

	/**
	 * The only place traversal collision comes back: never while the capsule is inside the obstacle.
	 * Until then it retries every 0.1 s, and every 2 s tries to move to a spot that tests clear.
	 */
	void RestoreCollisionWhenClear(ACharacter* Character, TWeakObjectPtr<UPrimitiveComponent> Obstacle, FVector Fallback, int32 Attempt)
	{
		UPrimitiveComponent* Component = Obstacle.Get();
		if (!Character || !Component) return;
		UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

		// Another traversal owns the capsule. (Attempt 0 is the ending ability itself, whose tag is still set.)
		const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
		const bool bBusy = Attempt > 0 && ASC && ASC->HasMatchingGameplayTag(MovementTags::State_Movement_Parkour);
		if (!bBusy)
		{
			const auto IsEmbedded = [&]()
			{
				return Component->OverlapComponent(Character->GetActorLocation(), FQuat::Identity, RecoveryShape(Capsule));
			};
			if (Attempt > 0 && Attempt % 20 == 0 && IsEmbedded())
			{
				Capsule->IgnoreComponentWhenMoving(Component, false);
				FVector Spot = Character->GetActorLocation();
				const bool bNearby = Character->GetWorld()->FindTeleportSpot(Character, Spot, Character->GetActorRotation())
					&& IsClearSpot(Character, Spot);
				if (bNearby || IsClearSpot(Character, Fallback))
				{
					Character->SetActorLocation(bNearby ? Spot : Fallback, false, nullptr, ETeleportType::TeleportPhysics);
					Character->GetCharacterMovement()->StopMovementImmediately();
				}
			}
			const bool bEmbedded = IsEmbedded();
			Capsule->IgnoreComponentWhenMoving(Component, bEmbedded);
			if (!bEmbedded) return;
		}

		const int32 Next = bBusy ? Attempt : Attempt + 1;
		FTimerHandle Handle; // world timer, not tied to the ability: GAS clears those when it ends
		Character->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Character,
			[Character, Obstacle, Fallback, Next]() { RestoreCollisionWhenClear(Character, Obstacle, Fallback, Next); }), 0.1f, false);
	}
}

UGa_Parkour::UGa_Parkour()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(MovementTags::Ability_Movement_Parkour);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(MovementTags::State_Movement_Parkour);
	CancelAbilitiesWithTag.AddTag(MovementTags::Ability_Movement_Crouch);
	BlockAbilitiesWithTag.AddTag(MovementTags::Ability_Movement_Crouch);
}

bool UGa_Parkour::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) return false;
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || !Character->FindComponentByClass<UMotionWarpingComponent>()) return false;
	FParkourPlan Plan;
	return FindTraversal(Character, Plan);
}

void UGa_Parkour::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	UMotionWarpingComponent* Warping = Character ? Character->FindComponentByClass<UMotionWarpingComponent>() : nullptr;
	FParkourPlan Plan;
	UAnimMontage* Montage = Warping && FindTraversal(Character, Plan) ? GetMontageFor(Plan.Action) : nullptr;
	if (!Character || !Warping || !Montage || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ActivePlan = Plan;
	StartFeet = Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(EdgeWarpTarget, Plan.EdgeLocation, Plan.Facing);
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(LandWarpTarget, Plan.LandLocation, Plan.Facing);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	if (UPrimitiveComponent* Obstacle = Plan.Obstacle.Get()) Character->GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, true);
	bMovementOverridden = true;
	if (UAntataLocomotionComponent* Locomotion = Character->FindComponentByClass<UAntataLocomotionComponent>())
	{
		Locomotion->SetActionTag(this, Plan.Action == EParkourAction::Vault ? LocomotionTags::Anim_Action_Vault.GetTag()
			: Plan.Action == EParkourAction::LowMantle ? LocomotionTags::Anim_Action_MantleLow.GetTag()
			: LocomotionTags::Anim_Action_MantleHigh.GetTag());
	}

	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, Montage, 1.f, NAME_None, true,
		1.f, 0.f, /*bAllowInterruptAfterBlendOut*/ true);
	if (!Task)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Task->OnCompleted.AddDynamic(this, &UGa_Parkour::OnMontageFinished);
	Task->OnInterrupted.AddDynamic(this, &UGa_Parkour::OnMontageAborted);
	Task->OnCancelled.AddDynamic(this, &UGa_Parkour::OnMontageAborted);
	Task->ReadyForActivation();
}

void UGa_Parkour::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (bMovementOverridden && Character) ResolveEmbeddedCapsule(Character, bWasCancelled);
	RestoreMovement(Character);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGa_Parkour::OnMontageFinished()
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UGa_Parkour::OnMontageAborted()
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
}

void UGa_Parkour::ResolveEmbeddedCapsule(ACharacter* Character, bool bAborted) const
{
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	// The obstacle has to count again, both for the tests and for FindTeleportSpot.
	if (UPrimitiveComponent* Obstacle = ActivePlan.Obstacle.Get()) Capsule->IgnoreComponentWhenMoving(Obstacle, false);

	const FVector Up(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
	if (HasRoomForCapsule(Character, Character->GetActorLocation() - Up, false))
	{
		// That test sits 2 cm up, so finish there: a completed move can end a hair inside the ledge top.
		UPrimitiveComponent* Obstacle = ActivePlan.Obstacle.Get();
		if (Obstacle && Obstacle->OverlapComponent(Character->GetActorLocation(), FQuat::Identity, RecoveryShape(Capsule)))
		{
			Character->SetActorLocation(Character->GetActorLocation() + FVector(0.f, 0.f, 2.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		return;
	}

	// Aborted: back to the start, else the landing. Completed: the landing.
	const FVector Feet = bAborted && HasRoomForCapsule(Character, StartFeet, false) ? StartFeet : ActivePlan.LandLocation;
	FVector Spot = Feet + Up + FVector(0.f, 0.f, 2.f);
	bool bFound = HasRoomForCapsule(Character, Feet, false);
	if (!bFound)
	{
		bFound = Character->GetWorld()->FindTeleportSpot(Character, Spot, Character->GetActorRotation())
			&& HasRoomForCapsule(Character, Spot - Up, false);
	}
	if (!bFound)
	{
		UE_LOG(LogTemp, Warning, TEXT("Parkour: no clear spot for %s, leaving it in place"), *Character->GetName());
		return;
	}
	Character->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
	Character->GetCharacterMovement()->StopMovementImmediately();
}

void UGa_Parkour::RestoreMovement(ACharacter* Character)
{
	if (!bMovementOverridden) return;
	bMovementOverridden = false;
	if (Character)
	{
		const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		RestoreCollisionWhenClear(Character, ActivePlan.Obstacle, StartFeet + FVector(0.f, 0.f, HalfHeight + 2.f), 0);
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement(); Movement && Movement->MovementMode == MOVE_Flying)
		{
			// Walk only if there is floor underneath; an interrupted traversal can end mid-air.
			FFindFloorResult Floor;
			Movement->FindFloor(Character->GetCapsuleComponent()->GetComponentLocation(), Floor, false);
			Movement->SetMovementMode(Floor.IsWalkableFloor() ? MOVE_Walking : MOVE_Falling);
		}
		if (UAntataLocomotionComponent* Locomotion = Character->FindComponentByClass<UAntataLocomotionComponent>())
		{
			Locomotion->ClearActionTag(this);
		}
		if (UMotionWarpingComponent* Warping = Character->FindComponentByClass<UMotionWarpingComponent>())
		{
			Warping->RemoveWarpTarget(EdgeWarpTarget);
			Warping->RemoveWarpTarget(LandWarpTarget);
		}
	}
	ActivePlan = FParkourPlan();
}

UAnimMontage* UGa_Parkour::GetMontageFor(EParkourAction Action) const
{
	switch (Action)
	{
	case EParkourAction::Vault: return VaultMontage;
	case EParkourAction::LowMantle: return LowMantleMontage;
	case EParkourAction::HighMantle: return HighMantleMontage;
	default: return nullptr;
	}
}

bool UGa_Parkour::FindTraversal(const ACharacter* Character, FParkourPlan& OutPlan) const
{
	OutPlan = FParkourPlan();
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	const UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!Movement || !Capsule || !World) return false;
	if (!Movement->IsMovingOnGround() && !(Movement->IsFalling() && bAllowWhileFalling)) return false;

	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float FeetZ = Character->GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
	const FVector Center = Character->GetActorLocation();
	const FVector Forward = Character->GetActorForwardVector().GetSafeNormal2D();
	const float WalkableZ = Movement->GetWalkableFloorZ();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkourScan), false, Character);

	FHitResult WallHit;
	bool bFoundWall = false;
	for (float Height = MinLedgeHeight; Height < MaxLedgeHeight && !bFoundWall; Height += WallProbeStep)
	{
		const FVector Start(Center.X, Center.Y, FeetZ + Height);
		const FVector End = Start + Forward * (Radius + ScanDistance);
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, TraceChannel,
			FCollisionShape::MakeSphere(ProbeRadius), Params) && !Hit.bStartPenetrating && FMath::Abs(Hit.ImpactNormal.Z) <= MaxWallNormalZ)
		{
			WallHit = Hit;
			bFoundWall = true;
		}
	}
	if (!bFoundWall) return false;

	const FVector Into = -WallHit.ImpactNormal.GetSafeNormal2D();
	if (FVector::DotProduct(Forward, Into) < FMath::Cos(FMath::DegreesToRadians(MaxApproachAngle))) return false;
	const FVector WallPoint = WallHit.ImpactPoint;
	const FVector TopStart = FVector(WallPoint.X, WallPoint.Y, FeetZ + MaxLedgeHeight + ProbeRadius) + Into * TopInset;
	if (World->OverlapBlockingTestByChannel(TopStart, FQuat::Identity, TraceChannel, FCollisionShape::MakeSphere(ProbeRadius), Params)) return false;

	FHitResult TopHit;
	if (!World->LineTraceSingleByChannel(TopHit, TopStart, FVector(TopStart.X, TopStart.Y, FeetZ), TraceChannel, Params)) return false;
	const float LedgeHeight = TopHit.ImpactPoint.Z - FeetZ;
	if (LedgeHeight < MinLedgeHeight || LedgeHeight > MaxLedgeHeight) return false;

	OutPlan.Obstacle = WallHit.GetComponent();
	OutPlan.EdgeLocation = FVector(WallPoint.X, WallPoint.Y, TopHit.ImpactPoint.Z);
	OutPlan.Facing = Into.Rotation();
	OutPlan.LedgeHeight = LedgeHeight;

	// Headroom for the rise on the near side and for crossing the ledge, not just at the landing.
	const FVector Rise = OutPlan.EdgeLocation - Into * (Radius + 2.f);
	if (!HasRoomForCapsule(Character, Rise) || !HasRoomForCapsule(Character, OutPlan.EdgeLocation)) return false;

	if (VaultMontage && LedgeHeight <= MaxVaultHeight)
	{
		FVector Land;
		if (FindVaultLanding(Character, OutPlan.EdgeLocation, Into, FeetZ, Land))
		{
			OutPlan.Action = EParkourAction::Vault;
			OutPlan.LandLocation = Land;
		}
	}
	if (OutPlan.Action == EParkourAction::None && TopHit.ImpactNormal.Z >= WalkableZ)
	{
		const bool bLow = LedgeHeight <= MaxLowMantleHeight;
		if (bLow ? LowMantleMontage != nullptr : HighMantleMontage != nullptr)
		{
			const FVector StandProbe = OutPlan.EdgeLocation + Into * (Radius + MantleInset);
			FHitResult StandHit;
			if (World->LineTraceSingleByChannel(StandHit, StandProbe + FVector(0.f, 0.f, 20.f), StandProbe - FVector(0.f, 0.f, 20.f), TraceChannel, Params)
				&& StandHit.ImpactNormal.Z >= WalkableZ && HasRoomForCapsule(Character, StandHit.ImpactPoint))
			{
				OutPlan.Action = bLow ? EParkourAction::LowMantle : EParkourAction::HighMantle;
				OutPlan.LandLocation = StandHit.ImpactPoint;
			}
		}
	}
#if ENABLE_DRAW_DEBUG
	if (bDebugDraw)
	{
		const bool bSuccess = OutPlan.Action != EParkourAction::None;
		DrawDebugSphere(World, WallPoint, 6.f, 8, FColor::Red, false, DebugTime);
		DrawDebugSphere(World, OutPlan.EdgeLocation, 8.f, 8, bSuccess ? FColor::Yellow : FColor::Orange, false, DebugTime);
		if (bSuccess)
		{
			DrawDebugSphere(World, OutPlan.LandLocation, 10.f, 8, FColor::Green, false, DebugTime);
			DrawDebugLine(World, OutPlan.EdgeLocation, OutPlan.LandLocation, FColor::Green, false, DebugTime);
		}
	}
#endif
	return OutPlan.Action != EParkourAction::None;
}

bool UGa_Parkour::FindVaultLanding(const ACharacter* Character, const FVector& Edge, const FVector& Into, float FeetZ, FVector& OutLand) const
{
	const UWorld* World = Character->GetWorld();
	const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkourVault), false, Character);
	const FVector Down(0.f, 0.f, TopProbeDrop);
	const FVector BackStart = Edge + Into * (MaxVaultDepth + ProbeRadius) - Down;
	const FVector BackEnd = Edge + Into - Down;
	FHitResult BackHit;
	if (!World->LineTraceSingleByChannel(BackHit, BackStart, BackEnd, TraceChannel, Params) || BackHit.bStartPenetrating) return false;
	if (FVector::Dist2D(Edge, BackHit.ImpactPoint) > MaxVaultDepth) return false;

	const FVector Probe = BackHit.ImpactPoint + Into * (Radius + LandingClearance);
	FHitResult FloorHit;
	if (!World->LineTraceSingleByChannel(FloorHit, FVector(Probe.X, Probe.Y, Edge.Z), FVector(Probe.X, Probe.Y, FeetZ - MaxVaultDrop), TraceChannel, Params)
		|| FloorHit.bStartPenetrating || FloorHit.ImpactNormal.Z < Character->GetCharacterMovement()->GetWalkableFloorZ()
		|| !HasRoomForCapsule(Character, FloorHit.ImpactPoint)) return false;
	OutLand = FloorHit.ImpactPoint;
	return true;
}

bool UGa_Parkour::HasRoomForCapsule(const ACharacter* Character, const FVector& FeetLocation, bool bStandingHeight) const
{
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	// Test the standing height: a crouched character stands up again after the traversal.
	const ACharacter* Defaults = Character->GetClass()->GetDefaultObject<ACharacter>();
	const float HalfHeight = FMath::Max(Capsule->GetScaledCapsuleHalfHeight(),
		bStandingHeight ? Defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * Capsule->GetShapeScale() : 0.f);
	const FVector CapsuleCenter = FeetLocation + FVector(0.f, 0.f, HalfHeight + 2.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkourRoom), false, Character);
	FCollisionResponseParams Response;
	Capsule->InitSweepCollisionParams(Params, Response);
	return !Character->GetWorld()->OverlapBlockingTestByChannel(CapsuleCenter, FQuat::Identity, Capsule->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(Radius - 1.f, HalfHeight - 1.f), Params, Response);
}
