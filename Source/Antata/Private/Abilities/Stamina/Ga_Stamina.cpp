// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Stamina/Ga_Stamina.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Stamina/CoreStaminaTags.h"
#include "Abilities/Stamina/Ge_StaminaEffects.h"
#include "Globals/GlobalAttributeSet.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"

namespace 
{
	FActiveGameplayEffectHandle ApplyStateEffect(UAbilitySystemComponent& AbilitySystemComponent, TSubclassOf<UGameplayEffect> EffectClass)
	{
		return AbilitySystemComponent.ApplyGameplayEffectToSelf(
			EffectClass->GetDefaultObject<UGameplayEffect>(),
			1.f,
			AbilitySystemComponent.MakeEffectContext()
			);
	}
	
	void RemoveStateEffect(UAbilitySystemComponent& AbilitySystemComponent, FActiveGameplayEffectHandle& Handle)
	{
		if (Handle.IsValid()) AbilitySystemComponent.RemoveActiveGameplayEffect(Handle);
		
		Handle = FActiveGameplayEffectHandle();
	}
	
	float ExitFraction(float Enter, float Exit)
	{
		return FMath::Min(1.f, FMath::Max(Exit, Enter + UE_KINDA_SMALL_NUMBER));
	}
	
	float GetStamina(const UAbilitySystemComponent& AbilitySystemComponent)
	{
		return AbilitySystemComponent.GetNumericAttribute(UGlobalAttributeSet::GetStaminaAttribute());
	}
	
	float GetMaxStamina(const UAbilitySystemComponent& AbilitySystemComponent)
	{
		return AbilitySystemComponent.GetNumericAttribute(UGlobalAttributeSet::GetMaxStaminaAttribute());
	}

	float GetTimeScale(const UAbilitySystemComponent& AbilitySystemComponent)
	{
		return AbilitySystemComponent.GetNumericAttribute(UGlobalAttributeSet::GetTimeScaleAttribute());
	}
		
}


UGa_Stamina::UGa_Stamina()
{
	//Single player game only so no need to setup network prediction
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
	// is already instanced per actor
}

//LifeCycle setup
void UGa_Stamina::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid() && !Spec.IsActive())
		ActorInfo->AbilitySystemComponent->TryActivateAbility(Spec.Handle);
}

void UGa_Stamina::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	UAbilitySystemComponent* AbilitySystemComponent = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!AbilitySystemComponent)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	//Regeneration must run for the entirety of the lifecycle
	RegenHandle = ApplyStateEffect(*AbilitySystemComponent, UGe_StaminaRegen::StaticClass());
	
	StaminaChangedHandle = AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
		UGlobalAttributeSet::GetStaminaAttribute())
	.AddUObject(this, &UGa_Stamina::OnStaminaChanged);
	
	MaxStaminaChangedHandle = AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
		UGlobalAttributeSet::GetMaxStaminaAttribute())
	.AddUObject(this, &UGa_Stamina::OnMaxStaminaChanged);
	
	RegisterGateTags(*AbilitySystemComponent);
	
	//Initial state to cover characters that spawn low, empty or in a gated state
	Reevaluate(*AbilitySystemComponent, GetStamina(*AbilitySystemComponent));
	
	//intentionally not ending this ability as this ability will remain active until the actor dies or despawns.
	
}

void UGa_Stamina::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UAbilitySystemComponent* AbilitySystemComponent = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		if (MaxStaminaChangedHandle.IsValid())
			AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UGlobalAttributeSet::GetMaxStaminaAttribute()).Remove(MaxStaminaChangedHandle);
		
		if (StaminaChangedHandle.IsValid())
			AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UGlobalAttributeSet::GetStaminaAttribute()).Remove(StaminaChangedHandle);
		
		UnRegisterGateTags(*AbilitySystemComponent);
		
		RemoveStateEffect(*AbilitySystemComponent, RegenHandle);
		RemoveStateEffect(*AbilitySystemComponent, RegenDelayHandle);
		RemoveStateEffect(*AbilitySystemComponent, RegenSuppressHandle);
		RemoveStateEffect(*AbilitySystemComponent, LowHandle);
		RemoveStateEffect(*AbilitySystemComponent, ExhaustedHandle);
	}
	
	StaminaChangedHandle.Reset();
	MaxStaminaChangedHandle.Reset();
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

//Event Handlers

void UGa_Stamina::OnStaminaChanged(const FOnAttributeChangeData& Data)
{
	UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo();
	if (!AbilitySystemComponent) return;
	
	// Delay Below should prick the right duration
	Reevaluate(*AbilitySystemComponent, Data.NewValue);

	if (Data.NewValue < Data.OldValue)
	{
		if (RegenMode == EGameStaminaRegenMode::Delayed)
			ApplyRegenDelay(*AbilitySystemComponent, ExhaustedHandle.IsValid() ? ExhaustedRegenDelay : RegenDelay);
		if (ReserveFraction > 0.f && !CancelAtReserveTags.IsEmpty())
		{
			const float ReserveFloor = GetMaxStamina(*AbilitySystemComponent) * ReserveFraction;
			if (Data.NewValue <= ReserveFloor && Data.OldValue > ReserveFloor)
				AbilitySystemComponent->CancelAbilities(&CancelAtReserveTags, nullptr, this);
		}
	}
}

void UGa_Stamina::OnMaxStaminaChanged(const FOnAttributeChangeData& Data)
{
	// Thresholds are fractions of max, so a new max can move us across them.
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		Reevaluate(*ASC, GetStamina(*ASC));
	}
}

void UGa_Stamina::Reevaluate(UAbilitySystemComponent& AbilitySystemComponent, float Stamina)
{
	const float MaxStamina = GetMaxStamina(AbilitySystemComponent);
	UpdateLow(AbilitySystemComponent, Stamina, MaxStamina);
	UpdateExhaustion(AbilitySystemComponent, Stamina, MaxStamina);
	UpdateRegenState(AbilitySystemComponent);
}

void UGa_Stamina::OnGateTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo())
	{
		UpdateRegenState(*AbilitySystemComponent);
	}

}

void UGa_Stamina::UpdateLow(UAbilitySystemComponent& AbilitySystemComponent, float Stamina, float MaxStamina)
{
	const float EnterAt = MaxStamina * LowEnterFraction + UE_KINDA_SMALL_NUMBER;
	const float ExitAt = MaxStamina * ExitFraction(LowEnterFraction, LowExitFraction);
	
	if (!LowHandle.IsValid())
	{
		if (Stamina <= EnterAt)
		{
			LowHandle = ApplyStateEffect(AbilitySystemComponent, UStaminaLow::StaticClass());
		}
	}
	else if (Stamina >= ExitAt)
	{
		RemoveStateEffect(AbilitySystemComponent, LowHandle);
	}
}

void UGa_Stamina::UpdateExhaustion(UAbilitySystemComponent& AbilitySystemComponent, float Stamina, float MaxStamina)
{
	const float EnterAt = MaxStamina * ExhaustEnterFraction + UE_KINDA_SMALL_NUMBER;
	const float RecoverAt = MaxStamina * ExitFraction(ExhaustEnterFraction, ExhaustRecoverFraction);
	if (!ExhaustedHandle.IsValid())
	{
		if (Stamina <=EnterAt)
		{
			ExhaustedHandle = ApplyStateEffect(AbilitySystemComponent, UExhausted::StaticClass());
			if (!CancelOnExhaustTags.IsEmpty()) 
				AbilitySystemComponent.CancelAbilities(&CancelOnExhaustTags, nullptr, this);
		}
	}
	else if (Stamina >= RecoverAt)
	{
		RemoveStateEffect(AbilitySystemComponent, ExhaustedHandle);
	}
}


bool UGa_Stamina::ShouldSuppressRegen(UAbilitySystemComponent& AbilitySystemComponent) const
{
	if (RegenMode == EGameStaminaRegenMode::Disabled) 
		return true;
	if (!RegenBlockedStates.IsEmpty() && AbilitySystemComponent.HasAnyMatchingGameplayTags(RegenBlockedStates))
		return true;
	if (!RegenOnlyInStates.IsEmpty() && !AbilitySystemComponent. HasAnyMatchingGameplayTags(RegenOnlyInStates))
		return true;
	
	return false;
}

void UGa_Stamina::UpdateRegenState(UAbilitySystemComponent& AbilitySystemComponent)
{
	const bool bSuppress = ShouldSuppressRegen(AbilitySystemComponent);
	if (bSuppress && !RegenSuppressHandle.IsValid())
		RegenSuppressHandle = ApplyStateEffect(AbilitySystemComponent, UStaminaRegenSuppressed::StaticClass());
	else if (!bSuppress && RegenSuppressHandle.IsValid())
		RemoveStateEffect(AbilitySystemComponent, RegenSuppressHandle);
	
	if (RegenMode != EGameStaminaRegenMode::Delayed)
		RemoveStateEffect(AbilitySystemComponent, RegenDelayHandle);
}

void UGa_Stamina::ApplyRegenDelay(UAbilitySystemComponent& AbilitySystemComponent, float Seconds)
{
	RemoveStateEffect(AbilitySystemComponent, RegenDelayHandle);
	
	if (Seconds <= 0.f) return;
	
	// The delay GE runs on the real clock. Convert from character-time so a slowed character waits as long, in its own
	// time, as a normal one. Fixed at application: it does not follow TimeScale changes during the delay.
	const float RealSeconds = Seconds / FMath::Max(GetTimeScale(AbilitySystemComponent), Stamina::MinDelayTimeScale);
	
	const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent.MakeOutgoingSpec(
		UGe_StaminaRegenDelay::StaticClass(),
		1.f,
		AbilitySystemComponent.MakeEffectContext());
	if (SpecHandle.IsValid())
	{
		FGameplayEffectSpec* Spec = SpecHandle.Data.Get();

		Spec->SetSetByCallerMagnitude(
			CoreStaminaTags::Data_RegenDelay.GetTag(),
			RealSeconds
		);
		RegenDelayHandle = AbilitySystemComponent.ApplyGameplayEffectSpecToSelf(
			*Spec	
		);
	}
}


void UGa_Stamina::RegisterGateTags(UAbilitySystemComponent& AbilitySystemComponent)
{
	auto Register = [this, &AbilitySystemComponent](const FGameplayTagContainer& Tags)
	{
		for (const FGameplayTag& Tag : Tags)
		{
			const FDelegateHandle Handle = AbilitySystemComponent.RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
				.AddUObject(this, &UGa_Stamina::OnGateTagChanged);
			
			GateTagHandles.Emplace(Tag, Handle);
		}
	};
	
	Register(RegenBlockedStates);
	Register(RegenOnlyInStates);
}

void UGa_Stamina::UnRegisterGateTags(UAbilitySystemComponent& AbilitySystemComponent)
{
	for (const TPair<FGameplayTag, FDelegateHandle>& Pair : GateTagHandles)
		AbilitySystemComponent.RegisterGameplayTagEvent(
			Pair.Key,
			EGameplayTagEventType::NewOrRemoved
		).Remove(Pair.Value);
	GateTagHandles.Reset();
}

//Runtime stamina control

void UGa_Stamina::SetRegenMode(EGameStaminaRegenMode NewMode)
{
	RegenMode = NewMode;
	if (UAbilitySystemComponent *AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo())
		UpdateRegenState(*AbilitySystemComponent);
}

void UGa_Stamina::SetRegenMode(UAbilitySystemComponent* ASC, EGameStaminaRegenMode NewMode)
{
	if (UGa_Stamina* Manager = FindManager(ASC)) Manager->SetRegenMode(NewMode);
}


//Statics
UGa_Stamina* UGa_Stamina::FindManager(const UAbilitySystemComponent* AbilitySystemComponent)
{
	if (AbilitySystemComponent)
		for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
			if (Spec.Ability && Spec.Ability->IsA<UGa_Stamina>())
				return Cast<UGa_Stamina>(Spec.GetPrimaryInstance());
	return nullptr;
}

const UGa_Stamina* UGa_Stamina::GetConfig(const UAbilitySystemComponent* AbilitySystemComponent)
{
	const UGa_Stamina* Manager = FindManager(AbilitySystemComponent);
	// Read the configured ability class defaults, including subclass overrides. If this ASC has no
	// stamina manager, use the base defaults so the static query/spend API remains safe to call.
	return Manager ? Manager->GetClass()->GetDefaultObject<UGa_Stamina>() : GetDefault<UGa_Stamina>();
}

bool UGa_Stamina::HasStamina(const UAbilitySystemComponent* AbilitySystemComponent, float Amount)
{
	return AbilitySystemComponent && GetStamina(*AbilitySystemComponent) >= Amount;
}

bool UGa_Stamina::IsExhausted(const UAbilitySystemComponent* AbilitySystemComponent)
{
	return AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(CoreStaminaTags::State_Exhausted.GetTag());
}

bool UGa_Stamina::IsLow(const UAbilitySystemComponent* AbilitySystemComponent)
{
	return AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(CoreStaminaTags::State_Low.GetTag());
}

float UGa_Stamina::GetSpendableStamina(const UAbilitySystemComponent* AbilitySystemComponent, bool bDefensive)
{
	if (!AbilitySystemComponent) return 0.0f;
	
	const float Reserve = bDefensive ? 0.f : GetMaxStamina(*AbilitySystemComponent) * GetConfig(AbilitySystemComponent)->ReserveFraction;
	return FMath::Max(0.f, GetStamina(*AbilitySystemComponent) - Reserve);
}

bool UGa_Stamina::CanSpendStamina(const UAbilitySystemComponent* AbilitySystemComponent, const FGameStaminaSpendParams& Params)
{
	if (!AbilitySystemComponent)
		return false;
	if (Params.Amount < 0.f)
		return false;
	if (FMath::IsNearlyZero(Params.Amount))
		return true;
	
	if (IsExhausted(AbilitySystemComponent) && !(Params.bDefensive && GetConfig(AbilitySystemComponent)->bDefensiveWorksWhileExhausted))
		return false;
	
	const float Spendable = GetSpendableStamina(AbilitySystemComponent, Params.bDefensive);
	return Spendable >= Params.Amount || (Params.bAllowFinalPoint && Spendable > UE_KINDA_SMALL_NUMBER );
}

bool UGa_Stamina::SpendStamina(UAbilitySystemComponent* AbilitySystemComponent, const FGameStaminaSpendParams& Params)
{
	if (!CanSpendStamina(AbilitySystemComponent, Params)) return false;
	if (Params.Amount < 0.f) return true;
	if (FMath::IsNearlyZero(Params.Amount)) return true;
	
	//Final point Stamina Spend. Designed to take whatever available to spend instead of full spend
	const float ToSpend = FMath::Min(
		Params.Amount,
		GetSpendableStamina(
			AbilitySystemComponent, 
			Params.bDefensive));
	const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
		UStaminaSpend::StaticClass(),
		1.f,
		AbilitySystemComponent->MakeEffectContext()	
	);
	if (!SpecHandle.IsValid()) return false;
	
	FGameplayEffectSpec* Spec = SpecHandle.Data.Get();

	Spec->SetSetByCallerMagnitude(
		CoreStaminaTags::Data_Cost.GetTag(),
		-ToSpend
	);
	AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec);
	return true;
}


bool UGa_Stamina::SpendStamina(UAbilitySystemComponent* AbilitySystemComponent, float Amount)
{
	return SpendStamina(AbilitySystemComponent, FGameStaminaSpendParams(Amount));
}

FActiveGameplayEffectHandle UGa_Stamina::StartDrain(UAbilitySystemComponent* AbilitySystemComponent, float PerSecond)
{
	if (!AbilitySystemComponent) return FActiveGameplayEffectHandle();
	
	const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
		UStaminaDrain::StaticClass(),
		1.f,
		AbilitySystemComponent->MakeEffectContext()
	);
	
	if (!SpecHandle.IsValid()) return FActiveGameplayEffectHandle();
	
	FGameplayEffectSpec* Spec = SpecHandle.Data.Get();
	Spec->SetSetByCallerMagnitude(
		CoreStaminaTags::Data_DrainPerSecond.GetTag(),
		-FMath::Abs(PerSecond)
	);
	return AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec);
}

void UGa_Stamina::StopDrain(UAbilitySystemComponent* AbilitySystemComponent, FActiveGameplayEffectHandle& DrainHandle)
{
	if (AbilitySystemComponent && DrainHandle.IsValid())
		AbilitySystemComponent->RemoveActiveGameplayEffect(DrainHandle);
	DrainHandle = FActiveGameplayEffectHandle();
}
