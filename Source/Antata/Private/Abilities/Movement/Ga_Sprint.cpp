#include "Abilities/Movement/Ga_Sprint.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Movement/Ge_Movement.h"
#include "Abilities/Movement/MovementTags.h"
#include "Abilities/Stamina/Ga_Stamina.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Globals/GlobalAttributeSet.h"
#include "TimerManager.h"

UGa_Sprint::UGa_Sprint()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(MovementTags::Ability_Movement_Sprint);
	SetAssetTags(AssetTags);

	ActivationOwnedTags.AddTag(MovementTags::State_Movement_Sprinting);
	CancelAbilitiesWithTag.AddTag(MovementTags::Ability_Movement_Crouch);
	SpeedEffect = UGe_MoveSpeedMultiplier::StaticClass();
}

bool UGa_Sprint::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) return false;

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return ASC && Cast<ACharacter>(ActorInfo->AvatarActor.Get())
		&& ASC->GetNumericAttribute(UGlobalAttributeSet::GetStaminaAttribute()) >= MinStaminaToStart;
}

void UGa_Sprint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FGameplayEffectSpecHandle SpeedSpec = MakeOutgoingGameplayEffectSpec(SpeedEffect, GetAbilityLevel());
	if (!SpeedSpec.IsValid())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	SpeedSpec.Data->SetSetByCallerMagnitude(MovementTags::Data_MoveSpeedMultiplier, SpeedMultiplier);
	SpeedEffectHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpeedSpec);
	if (!SpeedEffectHandle.IsValid())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	IdleTime = 0.f;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(TickHandle, this, &UGa_Sprint::TickSprint, TickInterval, true);
	}
	else
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	}
}

void UGa_Sprint::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(TickHandle);
	if (SpeedEffectHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
		{
			ASC->RemoveActiveGameplayEffect(SpeedEffectHandle);
		}
		SpeedEffectHandle.Invalidate();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGa_Sprint::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);
	if (!bHoldToSprint) EndSprint();
}

void UGa_Sprint::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);
	if (bHoldToSprint) EndSprint();
}

void UGa_Sprint::TickSprint()
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	UAbilitySystemComponent* ASC = Info ? Info->AbilitySystemComponent.Get() : nullptr;
	ACharacter* Character = Info ? Cast<ACharacter>(Info->AvatarActor.Get()) : nullptr;
	if (!ASC || !Character)
	{
		EndSprint();
		return;
	}

	const bool bMoving = Character->GetVelocity().SizeSquared2D() > FMath::Square(MovingSpeedThreshold);
	if (bMoving)
	{
		IdleTime = 0.f;
		const float TimeFactor = bDrainFollowsTimeScale ? Character->CustomTimeDilation : 1.f;
		const float Spend = StaminaPerSecond * TickInterval * FMath::Max(0.f, TimeFactor);
		if (Spend > 0.f && !UGa_Stamina::SpendStamina(ASC, Spend))
		{
			EndSprint();
			return;
		}
	}
	else if (bEndWhenIdle)
	{
		IdleTime += TickInterval;
		if (IdleTime >= IdleGraceTime)
		{
			EndSprint();
			return;
		}
	}

	if (ASC->GetNumericAttribute(UGlobalAttributeSet::GetStaminaAttribute()) <= UE_KINDA_SMALL_NUMBER) EndSprint();
}

void UGa_Sprint::EndSprint()
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}
