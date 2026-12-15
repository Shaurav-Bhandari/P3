// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeterComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Abilities/Combat/CombatMeterProfile.h"
#include "Abilities/Combat/CoreCombatMeterTags.h"
#include "Abilities/Combat/Ge_CombatEffects.h"

#include "Logs.h"

namespace
{
	/** How often decay is applied while the meter is above 0, in seconds. */
	constexpr float DecayPeriod = 0.25f;
}

UCombatMeterComponent::UCombatMeterComponent()
{
	// Event driven. The only recurring work is the decay timer, and it runs only while the meter is above 0.
	PrimaryComponentTick.bCanEverTick = false;
}

float UCombatMeterComponent::GetMaxMeterValue() const
{
	return Profile ? Profile->MaxMeter : 100.f;
}

// ---------------------------------------------------------------------------------------------------------------
// Lifecycle: subscribe to the events this component reacts to, and unsubscribe when it goes away.
// ---------------------------------------------------------------------------------------------------------------

void UCombatMeterComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	UAbilitySystemComponent* ASC = OwnerASC.Get();
	if (!ASC || !Profile)
	{
		UE_LOG(LogAntataGAS, Warning, TEXT("CombatMeterComponent on %s: needs an ASC on its owner and a Profile. It will do nothing."), *GetNameSafe(GetOwner()));
		return;
	}

	// Listen to exactly the events the profile can turn into meter points, plus the encounter end.
	ListenTags.Reset();
	ListenTags.AddTag(CoreCombatMeterTags::Event_EncounterEnded.GetTag());
	for (const FCombatMeterEntry& Entry : Profile->Entries)
	{
		if (Entry.EventTag.IsValid())
		{
			ListenTags.AddTag(Entry.EventTag);
		}
	}

	CombatEventHandle = ASC->AddGameplayEventTagContainerDelegate(
		ListenTags, FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &UCombatMeterComponent::OnCombatEvent));

	// The boost state is tracked through its tag, so expiry and early removal are handled the same way.
	BoostTagHandle = ASC->RegisterGameplayTagEvent(CoreCombatMeterTags::State_Boosted.GetTag(), EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &UCombatMeterComponent::OnBoostTagChanged);
}

void UCombatMeterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopDecayTimer();

	if (UAbilitySystemComponent* ASC = OwnerASC.Get())
	{
		if (CombatEventHandle.IsValid())
		{
			ASC->RemoveGameplayEventTagContainerDelegate(ListenTags, CombatEventHandle);
		}
		if (BoostTagHandle.IsValid())
		{
			ASC->RegisterGameplayTagEvent(CoreCombatMeterTags::State_Boosted.GetTag(), EGameplayTagEventType::NewOrRemoved).Remove(BoostTagHandle);
		}
	}
	CombatEventHandle.Reset();
	BoostTagHandle.Reset();
	OwnerASC.Reset();

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Gain: an incoming combat event becomes meter points, reduced when the same action keeps repeating.
// ---------------------------------------------------------------------------------------------------------------

void UCombatMeterComponent::OnCombatEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
	if (EventTag.MatchesTagExact(CoreCombatMeterTags::Event_EncounterEnded.GetTag()))
	{
		NotifyEncounterEnded();
		return;
	}

	UWorld* World = GetWorld();
	if (!Profile || !World || !Payload) return;

	const int32 EntryIndex = Profile->FindEntry(EventTag, Payload->InstigatorTags);
	if (EntryIndex == INDEX_NONE) return;

	const FCombatMeterEntry& Entry = Profile->Entries[EntryIndex];
	const double Now = World->GetTimeSeconds();

	// Optional per-entry cooldown, in real time.
	if (Entry.CooldownSeconds > 0.f)
	{
		const double* Last = LastGainTimeByEntry.Find(EntryIndex);
		if (Last && (Now - *Last) < Entry.CooldownSeconds) return;
		LastGainTimeByEntry.Add(EntryIndex, Now);
	}

	// Forget old actions, then count how often this exact action was done recently.
	History.RemoveAll([this, Now](const FRecentAction& Old) { return (Now - Old.Time) > Profile->HistoryLifetime; });

	const UObject* AttackSet = Payload->OptionalObject.Get();
	const int32 Node = FMath::RoundToInt(Payload->EventMagnitude);

	int32 Repeats = 0;
	for (const FRecentAction& Old : History)
	{
		if (Old.Node == Node && Old.AttackSet.Get() == AttackSet && Old.Event == EventTag)
		{
			++Repeats;
		}
	}

	FRecentAction Action;
	Action.AttackSet = AttackSet;
	Action.Node = Node;
	Action.Event = EventTag;
	Action.Time = Now;
	History.Add(Action);
	while (History.Num() > Profile->RepeatWindow)
	{
		History.RemoveAt(0);
	}

	// Repeating the same action is worth less each time, so spamming one attack cannot fill the meter.
	float Gain = Entry.Gain * FMath::Pow(Profile->RepeatPenalty, static_cast<float>(Repeats));
	if (bBoosted)
	{
		Gain *= Profile->BoostGainMultiplier;
	}

	AddMeter(Gain);
}

void UCombatMeterComponent::AddMeter(float Amount)
{
	UWorld* World = GetWorld();
	if (!World || !(Amount > 0.f)) return;

	LastGainTime = World->GetTimeSeconds();
	SetMeter(MeterValue + Amount);
	StartDecayTimer();

	// A full meter starts the boost. Outside the boost only: while it lasts the meter fills slowly and waits at the top.
	if (!bBoosted && MeterValue >= GetMaxMeterValue() - UE_KINDA_SMALL_NUMBER)
	{
		StartBoost();
	}
}

/** The one place the meter value changes: clamps it, then tells listeners. */
void UCombatMeterComponent::SetMeter(float NewValue)
{
	const float Clamped = FMath::Clamp(NewValue, 0.f, GetMaxMeterValue());
	if (FMath::IsNearlyEqual(Clamped, MeterValue)) return;

	const float Old = MeterValue;
	MeterValue = Clamped;

	OnMeterChanged.Broadcast(Old, MeterValue);
	SendEvent(CoreCombatMeterTags::Event_MeterChanged.GetTag(), MeterValue);
}

// ---------------------------------------------------------------------------------------------------------------
// Boost state: applied through a gameplay effect, observed through its tag.
// ---------------------------------------------------------------------------------------------------------------

void UCombatMeterComponent::StartBoost()
{
	UAbilitySystemComponent* ASC = OwnerASC.Get();
	if (!ASC || bBoosted) return;

	// bBoosted, the meter reset and the boost events all happen in OnBoostTagChanged when the effect's tag arrives.
	const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(UGe_CombatBoost::StaticClass(), 1.f, ASC->MakeEffectContext());
	if (SpecHandle.IsValid())
	{
		ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}
}

void UCombatMeterComponent::OnBoostTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	const bool bNowBoosted = NewCount > 0;
	if (bNowBoosted == bBoosted) return;

	bBoosted = bNowBoosted;
	if (bBoosted)
	{
		// The meter starts over, so the next boost has to be earned again (at the reduced fill speed while this one lasts).
		SetMeter(0.f);
		SendEvent(CoreCombatMeterTags::Event_BoostStarted.GetTag(), CombatBoost::Duration);
	}
	else
	{
		SendEvent(CoreCombatMeterTags::Event_BoostEnded.GetTag(), 0.f);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Decay: the meter falls after a quiet spell. The timer only runs while the meter is above 0.
// ---------------------------------------------------------------------------------------------------------------

void UCombatMeterComponent::StartDecayTimer()
{
	UWorld* World = GetWorld();
	if (!World || World->GetTimerManager().IsTimerActive(DecayTimer)) return;

	World->GetTimerManager().SetTimer(DecayTimer, this, &UCombatMeterComponent::DecayTick, DecayPeriod, /*bLoop*/ true);
}

void UCombatMeterComponent::StopDecayTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DecayTimer);
	}
}

void UCombatMeterComponent::DecayTick()
{
	UWorld* World = GetWorld();
	if (!World || !Profile)
	{
		StopDecayTimer();
		return;
	}

	if ((World->GetTimeSeconds() - LastGainTime) < Profile->DecayDelay) return;

	SetMeter(MeterValue - Profile->DecayPerSecond * DecayPeriod);
	if (MeterValue <= 0.f)
	{
		StopDecayTimer();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Encounter end and outgoing events
// ---------------------------------------------------------------------------------------------------------------

void UCombatMeterComponent::NotifyEncounterEnded()
{
	StopDecayTimer();
	History.Reset();
	LastGainTimeByEntry.Reset();
	SetMeter(0.f);
}

void UCombatMeterComponent::SendEvent(const FGameplayTag& Tag, float Magnitude) const
{
	UAbilitySystemComponent* ASC = OwnerASC.Get();
	if (!ASC) return;

	FGameplayEventData Data;
	Data.EventTag = Tag;
	Data.Instigator = GetOwner();
	Data.EventMagnitude = Magnitude;
	ASC->HandleGameplayEvent(Tag, &Data);
}
