// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ga_Fold.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Combat/CoreCombatStateTags.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Combat/NS_CombatTargeting.h"
#include "Abilities/Time/CoreVerbTags.h"
#include "Abilities/Time/CoreVerbCueTags.h"
#include "Abilities/Time/NS_VerbCues.h"
#include "Abilities/Time/Ge_FoldEffects.h"
// NOTE: use the folder you gave the Phase 1 resource files (they were delivered as Abilities/Temporal/).
#include "Abilities/Temporal/NS_TemporalResources.h"

UGa_Fold::UGa_Fold()
{
	// Single player game only, same as Ga_Stamina and the time abilities.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;

	// The caster cannot fold mid-dodge. Add more blocked states on the Blueprint child (for example a posture break).
	ActivationBlockedTags.AddTag(CoreCombatStateTags::State_Dodging.GetTag());

	// Enemies that are immune; and the enemy's attacks are interrupted by the swap.
	TargetBlockedTags.AddTag(CoreVerbTags::State_NoTranspose.GetTag());
	CancelTargetAbilityTags.AddTag(TAG_Ability_Attack);

	AllowedTargetMovementModes = { MOVE_Walking, MOVE_NavWalking, MOVE_Falling };
}

// ---------------------------------------------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------------------------------------------

FVector UGa_Fold::ComputeDestination(const ACharacter* Mover, const ACharacter* Other)
{
	// Feet to feet: the mover's capsule centre sits as high above Other's feet as the mover's own half height. This handles
	// capsules of different heights, which a plain "same position" swap would push into the floor or leave floating.
	const float MoverHalfHeight = Mover->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float OtherHalfHeight = Other->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	FVector Destination = Other->GetActorLocation();
	Destination.Z = Other->GetActorLocation().Z - OtherHalfHeight + MoverHalfHeight;
	return Destination;
}

bool UGa_Fold::IsDestinationFree(const ACharacter* Mover, const ACharacter* Other) const
{
	const UWorld* World = Mover->GetWorld();
	if (!World) return false;

	const UCapsuleComponent* Capsule = Mover->GetCapsuleComponent();

	// Both actors are ignored: they are trading places, so each one's current spot is about to be vacated.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FoldDestination), false);
	Params.AddIgnoredActor(Mover);
	Params.AddIgnoredActor(Other);

	return !World->OverlapBlockingTestByChannel(
		ComputeDestination(Mover, Other), FQuat::Identity, CollisionChannel,
		FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()), Params);
}

bool UGa_Fold::CanFoldWith(const ACharacter* Caster, const ACharacter* Foe) const
{
	if (!Caster || !Foe) return false;

	// Alive, has an ASC, is not the echo, is not the caster.
	if (!CombatTargeting::IsValidEnemyTarget(Caster, Foe)) return false;

	// Movement state of the target.
	const UCharacterMovementComponent* FoeMovement = Foe->GetCharacterMovement();
	if (!FoeMovement || !AllowedTargetMovementModes.Contains(FoeMovement->MovementMode)) return false;

	// Immunities.
	const UAbilitySystemComponent* FoeASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Foe);
	if (!FoeASC || FoeASC->HasAnyMatchingGameplayTags(TargetBlockedTags)) return false;

	// Distance (flat).
	const float Distance = FVector::Dist2D(Caster->GetActorLocation(), Foe->GetActorLocation());
	if (Distance < MinRange || Distance > MaxRange) return false;

	// Collision at both destinations.
	return IsDestinationFree(Caster, Foe) && IsDestinationFree(Foe, Caster);
}

AActor* UGa_Fold::ChooseTarget(const ACharacter* Caster) const
{
	if (!Caster) return nullptr;

	return CombatTargeting::FindBestEnemyInCone(Caster, MaxRange, ConeHalfAngle, CollisionChannel,
		[this, Caster](const AActor* Candidate) { return CanFoldWith(Caster, Cast<const ACharacter>(Candidate)); });
}

// ---------------------------------------------------------------------------------------------------------------
// Can it start? (Cost and cooldown are checked by the parent through the effects on the asset.)
// ---------------------------------------------------------------------------------------------------------------

bool UGa_Fold::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	// There has to be an enemy that can really be swapped right now.
	const ACharacter* Caster = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return ChooseTarget(Caster) != nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Activation, with the optional low-Coherence wait
// ---------------------------------------------------------------------------------------------------------------

void UGa_Fold::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const float Delay = TemporalResources::GetCastDelay(ASC, MaxLowCoherenceDelay);
	if (Delay <= UE_KINDA_SMALL_NUMBER)
	{
		PerformFold();
		return;
	}

	// Low Coherence: wait first. Nothing is spent and nothing is moved until the wait is over.
	ASC->AddLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
	bCastTagApplied = true;
	VerbCues::Add(ASC, CoreVerbCueTags::Casting.GetTag(), GetAvatarActorFromActorInfo());

	CastDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
	if (!CastDelayTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	CastDelayTask->OnFinish.AddDynamic(this, &UGa_Fold::OnCastDelayFinished);
	CastDelayTask->ReadyForActivation();
}

void UGa_Fold::OnCastDelayFinished()
{
	RemoveCastTag();
	PerformFold();
}

// ---------------------------------------------------------------------------------------------------------------
// The swap
// ---------------------------------------------------------------------------------------------------------------

void UGa_Fold::PerformFold()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ACharacter* Caster = Cast<ACharacter>(GetAvatarActorFromActorInfo());

	auto Fail = [this]()
	{
		// Tell the player it did not happen (presentation only).
		VerbCues::Execute(GetAbilitySystemComponentFromActorInfo(), CoreVerbCueTags::Denied.GetTag(), GetAvatarActorFromActorInfo());
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
	};

	if (!ASC || !Caster) { Fail(); return; }

	// Chosen NOW, after any wait: a target that moved, died or became immune during it is simply not chosen.
	ACharacter* Foe = Cast<ACharacter>(ChooseTarget(Caster));
	if (!Foe) { Fail(); return; }

	UAbilitySystemComponent* FoeASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Foe);
	if (!FoeASC) { Fail(); return; }

	// Everything is decided before anything moves or is spent.
	const FVector CasterOrigin = Caster->GetActorLocation();
	const FVector FoeOrigin = Foe->GetActorLocation();
	const FRotator CasterOriginRotation = Caster->GetActorRotation();
	const FVector CasterDestination = ComputeDestination(Caster, Foe);
	const FVector FoeDestination = ComputeDestination(Foe, Caster);

	FRotator CasterRotation = CasterOriginRotation;
	if (bFaceTargetAfterSwap)
	{
		// After the swap the enemy stands where the caster was: face that spot.
		const FVector ToFoe = CasterOrigin - CasterDestination;
		if (!ToFoe.IsNearlyZero())
		{
			CasterRotation = FRotator(0.f, ToFoe.Rotation().Yaw, 0.f);
		}
	}

	// Margin is spent here, once, together with the cooldown.
	if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo)) { Fail(); return; }

	// The destinations were verified free (ignoring both actors), so the swap skips the per-actor spot search, which would
	// otherwise see the other actor still standing there.
	if (!Caster->TeleportTo(CasterDestination, CasterRotation, /*bIsATest*/ false, /*bNoCheck*/ true)) { Fail(); return; }
	if (!Foe->TeleportTo(FoeDestination, Foe->GetActorRotation(), /*bIsATest*/ false, /*bNoCheck*/ true))
	{
		// Put the caster back so nobody is left half swapped.
		Caster->TeleportTo(CasterOrigin, CasterOriginRotation, /*bIsATest*/ false, /*bNoCheck*/ true);
		Fail();
		return;
	}

	// Nobody carries momentum through the swap.
	if (UCharacterMovementComponent* CasterMovement = Caster->GetCharacterMovement()) { CasterMovement->StopMovementImmediately(); }
	if (UCharacterMovementComponent* FoeMovement = Foe->GetCharacterMovement()) { FoeMovement->StopMovementImmediately(); }

	// The enemy's running attacks are interrupted...
	if (!CancelTargetAbilityTags.IsEmpty())
	{
		FoeASC->CancelAbilities(&CancelTargetAbilityTags);
	}

	// ...and it is disoriented for a moment: a tag with a timer. Enemy abilities and AI decide what that means.
	if (DisorientSeconds > 0.f)
	{
		const FGameplayEffectSpecHandle DisorientSpec = ASC->MakeOutgoingSpec(UGe_Disoriented::StaticClass(), 1.f, ASC->MakeEffectContext());
		if (DisorientSpec.IsValid())
		{
			DisorientSpec.Data->SetSetByCallerMagnitude(CoreVerbTags::Data_DisorientSeconds.GetTag(), DisorientSeconds);
			ASC->ApplyGameplayEffectSpecToTarget(*DisorientSpec.Data.Get(), FoeASC);
		}
	}

	// Presentation: a burst at each actor's old spot, and the enemy's dizziness.
	VerbCues::Execute(ASC, CoreVerbCueTags::Fold_Swap.GetTag(), CasterOrigin, 0.f, Caster);
	VerbCues::Execute(ASC, CoreVerbCueTags::Fold_Swap.GetTag(), FoeOrigin, 0.f, Foe);
	VerbCues::Execute(FoeASC, CoreVerbCueTags::Fold_Disoriented.GetTag(), Foe->GetActorLocation(), DisorientSeconds, Foe);

	// Announce it: which verb started, and that the swap happened (the swapped enemy is the event's Target).
	FGameplayEventData Activated;
	Activated.EventTag = CoreVerbTags::Event_AbilityActivated.GetTag();
	Activated.Instigator = Caster;
	Activated.Target = Foe;
	Activated.InstigatorTags.AddTag(CoreVerbTags::Ability_Fold.GetTag());
	Activated.EventMagnitude = 1.f;
	ASC->HandleGameplayEvent(Activated.EventTag, &Activated);

	FGameplayEventData Completed;
	Completed.EventTag = CoreVerbTags::Event_FoldCompleted.GetTag();
	Completed.Instigator = Caster;
	Completed.Target = Foe;
	Completed.InstigatorTags.AddTag(CoreVerbTags::Ability_Fold.GetTag());
	Completed.EventMagnitude = 1.f;
	ASC->HandleGameplayEvent(Completed.EventTag, &Completed);

	// A short window where the state is visible (effects, enemy reactions), then the ability ends.
	if (RecoverySeconds > UE_KINDA_SMALL_NUMBER)
	{
		ASC->AddLooseGameplayTag(CoreVerbTags::State_Folding.GetTag());
		bFoldingTagApplied = true;

		RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoverySeconds);
		if (RecoveryTask)
		{
			RecoveryTask->OnFinish.AddDynamic(this, &UGa_Fold::OnRecoveryFinished);
			RecoveryTask->ReadyForActivation();
			return;
		}
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_Fold::OnRecoveryFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ---------------------------------------------------------------------------------------------------------------
// Cleanup
// ---------------------------------------------------------------------------------------------------------------

void UGa_Fold::RemoveCastTag()
{
	if (!bCastTagApplied) return;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
		VerbCues::Remove(ASC, CoreVerbCueTags::Casting.GetTag());
	}
	bCastTagApplied = false;
}

void UGa_Fold::RemoveFoldingTag()
{
	if (!bFoldingTagApplied) return;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(CoreVerbTags::State_Folding.GetTag());
	}
	bFoldingTagApplied = false;
}

void UGa_Fold::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// However the ability ends (finished, failed, cancelled during a wait, death), none of its tags outlive it.
	// The disorientation belongs to the enemy and expires on its own timer.
	RemoveCastTag();
	RemoveFoldingTag();
	CastDelayTask = nullptr;
	RecoveryTask = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
