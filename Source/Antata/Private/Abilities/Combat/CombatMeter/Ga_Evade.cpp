// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeter/Ga_Evade.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Combat/CombatMeter/CoreCombatStateTags.h"
#include "Abilities/Combat/CombatMeter/Ge_EvadeEffects.h"
#include "Abilities/Combat/CombatMeter/NS_CombatTargeting.h"
#include "Abilities/Stamina/Ga_Stamina.h"

// ---------------------------------------------------------------------------------------------------------------
// Shared base
// ---------------------------------------------------------------------------------------------------------------

UGa_EvadeBase::UGa_EvadeBase()
{
	// Single player game only, same as Ga_Stamina and the time abilities.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;

	// An evade takes over from a running attack. Matched against the attack abilities' ability tags.
	CancelOnStart.AddTag(TAG_Ability_Attack);
}

bool UGa_EvadeBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const APawn* Pawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!ASC || !Pawn || !Montage)
	{
		return false;
	}

	// The input gate is what separates dodge from duck on the shared Shift input.
	const bool bHasMovementInput = Pawn->GetLastMovementInputVector().SizeSquared2D() > FMath::Square(MovementInputThreshold);
	if (!PassesInputGate(bHasMovementInput))
	{
		return false;
	}

	return UGa_Stamina::CanSpendStamina(ASC, FGameStaminaSpendParams(StaminaCost, /*bDefensive*/ true));
}

void UGa_EvadeBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Cooldown (and cost, if one was set on the asset anyway).
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC || !Montage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Take over from a running attack.
	if (!CancelOnStart.IsEmpty())
	{
		ASC->CancelAbilities(&CancelOnStart, nullptr, this);
	}

	// Stamina is spent exactly once, here, through the stamina API.
	if (StaminaCost > 0.f && !UGa_Stamina::SpendStamina(ASC, FGameStaminaSpendParams(StaminaCost, /*bDefensive*/ true)))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	StartInvulnerability(ASC);
	OnEvadeStarted();

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, PlayRate, StartSection);
	if (!MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask->OnCompleted.AddDynamic(this, &UGa_EvadeBase::OnMontageFinished);
	MontageTask->OnBlendOut.AddDynamic(this, &UGa_EvadeBase::OnMontageFinished);
	MontageTask->OnInterrupted.AddDynamic(this, &UGa_EvadeBase::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &UGa_EvadeBase::OnMontageInterrupted);
	MontageTask->ReadyForActivation();
}

void UGa_EvadeBase::StartInvulnerability(UAbilitySystemComponent* ASC)
{
	if (!ASC || InvulnerableSeconds <= 0.f) return;

	const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(UGe_Invulnerability::StaticClass(), 1.f, ASC->MakeEffectContext());
	if (!SpecHandle.IsValid()) return;

	SpecHandle.Data->SetSetByCallerMagnitude(CoreCombatStateTags::Data_InvulnerableSeconds.GetTag(), InvulnerableSeconds);
	InvulnerableHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void UGa_EvadeBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Everything this ability started is undone here, however it ends.
	if (InvulnerableHandle.IsValid())
	{
		if (UAbilitySystemComponent* OwningASC = InvulnerableHandle.GetOwningAbilitySystemComponent())
		{
			OwningASC->RemoveActiveGameplayEffect(InvulnerableHandle);
		}
	}
	InvulnerableHandle = FActiveGameplayEffectHandle();

	OnEvadeEnded();
	MontageTask = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGa_EvadeBase::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_EvadeBase::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

// ---------------------------------------------------------------------------------------------------------------
// Dodge: input direction, pass through pawns, vault on enemies
// ---------------------------------------------------------------------------------------------------------------

UGa_Dodge::UGa_Dodge()
{
	ActivationOwnedTags.AddTag(CoreCombatStateTags::State_Dodging.GetTag());
}

void UGa_Dodge::OnEvadeStarted()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character) return;

	// Face the way the player is steering, so the montage's root motion carries the character that way.
	const FVector Input = Character->GetLastMovementInputVector().GetSafeNormal2D();
	if (!Input.IsNearlyZero())
	{
		Character->SetActorRotation(FRotator(0.f, Input.Rotation().Yaw, 0.f));
	}

	// Pass through other pawns for the whole dodge. The overlap callback is bound FIRST, so overlaps that already
	// exist when the response changes are reported too.
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	if (!Capsule) return;

	Capsule->OnComponentBeginOverlap.AddDynamic(this, &UGa_Dodge::OnDodgeOverlap);
	BoundCapsule = Capsule;

	SavedPawnResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	bPassThroughActive = true;
}

void UGa_Dodge::OnDodgeOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bPassThroughActive) return;

	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!CombatTargeting::IsValidEnemyTarget(Avatar, OtherActor)) return;

	// One vault per enemy per dodge.
	const TWeakObjectPtr<AActor> Key(OtherActor);
	if (VaultedActors.Contains(Key)) return;
	VaultedActors.Add(Key);

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC) return;

	// Vaulting lasts for the rest of this dodge (removed in OnEvadeEnded).
	if (!bVaulting)
	{
		bVaulting = true;
		ASC->AddLooseGameplayTag(CoreCombatStateTags::State_Vaulting.GetTag());
	}

	FGameplayEventData Data;
	Data.EventTag = CoreCombatStateTags::Event_VaultSuccess.GetTag();
	Data.Instigator = Avatar;
	Data.Target = OtherActor;
	Data.EventMagnitude = 1.f;
	ASC->HandleGameplayEvent(Data.EventTag, &Data);
}

void UGa_Dodge::OnEvadeEnded()
{
	// Give the capsule its normal collision back, whatever ended the dodge.
	if (UCapsuleComponent* Capsule = BoundCapsule.Get())
	{
		Capsule->OnComponentBeginOverlap.RemoveDynamic(this, &UGa_Dodge::OnDodgeOverlap);
		if (bPassThroughActive)
		{
			Capsule->SetCollisionResponseToChannel(ECC_Pawn, SavedPawnResponse);
		}
	}
	BoundCapsule.Reset();
	bPassThroughActive = false;

	if (bVaulting)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(CoreCombatStateTags::State_Vaulting.GetTag());
		}
		bVaulting = false;
	}
	VaultedActors.Reset();
}

// ---------------------------------------------------------------------------------------------------------------
// Duck: no movement input, a tap, high attacks ignored
// ---------------------------------------------------------------------------------------------------------------

UGa_Duck::UGa_Duck()
{
	ActivationOwnedTags.AddTag(CoreCombatStateTags::State_Ducking.GetTag());

	// Leans towards high attacks: the Ducking tag covers them for the whole duck, while the full-invulnerability
	// window that covers every other attack is much shorter than the dodge's.
	StaminaCost = 10.f;
	InvulnerableSeconds = 0.1f;
}
