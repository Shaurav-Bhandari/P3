#include "Abilities/Movement/Ga_Parkour.h"

#include "Abilities/Movement/MovementTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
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
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(EdgeWarpTarget, Plan.EdgeLocation, Plan.Facing);
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(LandWarpTarget, Plan.LandLocation, Plan.Facing);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	if (UPrimitiveComponent* Obstacle = Plan.Obstacle.Get()) Character->GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, true);
	bMovementOverridden = true;

	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, Montage, 1.f, NAME_None, true);
	if (!Task)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Task->OnBlendOut.AddDynamic(this, &UGa_Parkour::OnMontageFinished);
	Task->OnCompleted.AddDynamic(this, &UGa_Parkour::OnMontageFinished);
	Task->OnInterrupted.AddDynamic(this, &UGa_Parkour::OnMontageAborted);
	Task->OnCancelled.AddDynamic(this, &UGa_Parkour::OnMontageAborted);
	Task->ReadyForActivation();
}

void UGa_Parkour::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	RestoreMovement(ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr);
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

void UGa_Parkour::RestoreMovement(ACharacter* Character)
{
	if (!bMovementOverridden) return;
	bMovementOverridden = false;
	if (Character)
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement(); Movement && Movement->MovementMode == MOVE_Flying)
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
		if (UPrimitiveComponent* Obstacle = ActivePlan.Obstacle.Get()) Character->GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, false);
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

bool UGa_Parkour::HasRoomForCapsule(const ACharacter* Character, const FVector& FeetLocation) const
{
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector CapsuleCenter = FeetLocation + FVector(0.f, 0.f, HalfHeight + 2.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkourRoom), false, Character);
	FCollisionResponseParams Response;
	Capsule->InitSweepCollisionParams(Params, Response);
	return !Character->GetWorld()->OverlapBlockingTestByChannel(CapsuleCenter, FQuat::Identity, Capsule->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(Radius - 1.f, HalfHeight - 1.f), Params, Response);
}
