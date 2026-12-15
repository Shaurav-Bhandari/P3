// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatProfileComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Abilities/Combat/CoreCombatMeterTags.h"
#include "Abilities/Combat/CoreCombatStateTags.h"
#include "Abilities/Combat/CoreProfileTags.h"
#include "Abilities/Time/CoreVerbTags.h"

#include "Logs.h"

namespace
{
	/** How many finished chains are remembered for the average. */
	constexpr int32 MaxCompletedChains = 6;

	/** Hard cap on remembered strikes, whatever the history window. */
	constexpr int32 MaxStrikeSamples = 32;
}

UCombatProfileComponent::UCombatProfileComponent()
{
	// Event driven: no Tick, no timers.
	PrimaryComponentTick.bCanEverTick = false;
}

double UCombatProfileComponent::GetNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

// ---------------------------------------------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------------------------------------------

void UCombatProfileComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	UAbilitySystemComponent* ASC = OwnerASC.Get();
	if (!ASC)
	{
		UE_LOG(LogAntataGAS, Warning, TEXT("CombatProfileComponent on %s: needs an ASC on its owner. It will record nothing."), *GetNameSafe(GetOwner()));
		return;
	}

	// Exactly the events this component turns into a profile.
	ListenTags.Reset();
	ListenTags.AddTag(CoreVerbTags::Event_AbilityActivated.GetTag());
	ListenTags.AddTag(CoreCombatMeterTags::Event_NodeStarted.GetTag());
	ListenTags.AddTag(CoreCombatMeterTags::Event_BoostStarted.GetTag());
	ListenTags.AddTag(CoreCombatMeterTags::Event_BoostEnded.GetTag());
	ListenTags.AddTag(CoreCombatMeterTags::Event_MeterChanged.GetTag());
	ListenTags.AddTag(CoreCombatStateTags::Event_VaultSuccess.GetTag());

	EventHandle = ASC->AddGameplayEventTagContainerDelegate(
		ListenTags, FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &UCombatProfileComponent::OnProfileEvent));
}

void UCombatProfileComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAbilitySystemComponent* ASC = OwnerASC.Get())
	{
		if (EventHandle.IsValid())
		{
			ASC->RemoveGameplayEventTagContainerDelegate(ListenTags, EventHandle);
		}
		if (bPredictable)
		{
			ASC->RemoveLooseGameplayTag(CoreProfileTags::State_Predictable.GetTag());
			bPredictable = false;
		}
	}
	EventHandle.Reset();
	OwnerASC.Reset();

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Incoming events
// ---------------------------------------------------------------------------------------------------------------

void UCombatProfileComponent::OnProfileEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
	if (!Payload) return;
	const double Now = GetNow();

	if (EventTag.MatchesTagExact(CoreVerbTags::Event_AbilityActivated.GetTag()))
	{
		HandleVerb(*Payload, Now);
	}
	else if (EventTag.MatchesTagExact(CoreCombatMeterTags::Event_NodeStarted.GetTag()))
	{
		HandleStrike(*Payload, Now);
	}
	else if (EventTag.MatchesTagExact(CoreCombatMeterTags::Event_BoostStarted.GetTag()))
	{
		bBoosted = true;
		UpdatePredictable();  // the scaling changes straight away
	}
	else if (EventTag.MatchesTagExact(CoreCombatMeterTags::Event_BoostEnded.GetTag()))
	{
		bBoosted = false;
		UpdatePredictable();
	}
	else if (EventTag.MatchesTagExact(CoreCombatMeterTags::Event_MeterChanged.GetTag()))
	{
		MeterValue = Payload->EventMagnitude;
	}
	else if (EventTag.MatchesTagExact(CoreCombatStateTags::Event_VaultSuccess.GetTag()))
	{
		VaultTimes.Add(Now);
		PruneOld(Now);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Verbs
// ---------------------------------------------------------------------------------------------------------------

void UCombatProfileComponent::HandleVerb(const FGameplayEventData& Payload, double Now)
{
	// The verb is named by the Ability.Time.* tag the ability puts in the event.
	if (Payload.InstigatorTags.IsEmpty()) return;
	const FGameplayTag Verb = Payload.InstigatorTags.First();
	if (!Verb.IsValid()) return;

	FVerbUse Use;
	Use.Verb = Verb;
	Use.Time = Now;
	VerbUses.Add(Use);
	PruneOld(Now);

	RefreshOveruse(Verb);
}

int32 UCombatProfileComponent::GetRecentVerbUses(const FGameplayTag& Verb, float WithinSeconds) const
{
	const double Cutoff = GetNow() - WithinSeconds;

	int32 Count = 0;
	for (const FVerbUse& Use : VerbUses)
	{
		if (Use.Time >= Cutoff && Use.Verb.MatchesTagExact(Verb))
		{
			++Count;
		}
	}
	return Count;
}

void UCombatProfileComponent::RefreshOveruse(const FGameplayTag& JustUsed)
{
	// A verb that has cooled off can be flagged again later.
	for (auto It = OverusedVerbs.CreateIterator(); It; ++It)
	{
		if (GetRecentVerbUses(*It, OveruseWindowSeconds) < OveruseCount)
		{
			It.RemoveCurrent();
		}
	}

	// Flag the verb just used the moment it reaches the limit: one event per crossing.
	if (!OverusedVerbs.Contains(JustUsed))
	{
		const int32 Count = GetRecentVerbUses(JustUsed, OveruseWindowSeconds);
		if (Count >= OveruseCount)
		{
			OverusedVerbs.Add(JustUsed);
			SendProfileEvent(CoreProfileTags::Event_VerbOveruse.GetTag(), static_cast<float>(Count), JustUsed);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Strikes: rhythm, variety, chains
// ---------------------------------------------------------------------------------------------------------------

void UCombatProfileComponent::HandleStrike(const FGameplayEventData& Payload, double Now)
{
	FStrikeSample Sample;
	Sample.AttackSet = Payload.OptionalObject.Get();
	Sample.Node = FMath::RoundToInt(Payload.EventMagnitude);
	Sample.Time = Now;
	Strikes.Add(Sample);

	// Chains: strikes close together belong to one chain.
	if (CurrentChainLength > 0 && (Now - LastStrikeTime) <= ChainGapSeconds)
	{
		++CurrentChainLength;
	}
	else
	{
		if (CurrentChainLength > 0)
		{
			CompletedChains.Add(CurrentChainLength);
			while (CompletedChains.Num() > MaxCompletedChains)
			{
				CompletedChains.RemoveAt(0);
			}
		}
		CurrentChainLength = 1;
	}
	LastStrikeTime = Now;

	PruneOld(Now);
	UpdatePredictable();
}

float UCombatProfileComponent::GetAverageChainLength() const
{
	int32 Total = CurrentChainLength;
	int32 Chains = CurrentChainLength > 0 ? 1 : 0;
	for (const int32 Length : CompletedChains)
	{
		Total += Length;
		++Chains;
	}
	return Chains > 0 ? static_cast<float>(Total) / static_cast<float>(Chains) : 0.f;
}

float UCombatProfileComponent::ComputeRawPredictability() const
{
	const double Cutoff = GetNow() - HistorySeconds;

	// The strikes still inside the history window.
	TArray<const FStrikeSample*> Recent;
	for (const FStrikeSample& Sample : Strikes)
	{
		if (Sample.Time >= Cutoff)
		{
			Recent.Add(&Sample);
		}
	}

	const int32 Count = Recent.Num();
	if (Count < MinStrikeSamples || Count < 2) return 0.f;

	// Regularity: how even the gaps between strikes are (coefficient of variation of the intervals).
	double Sum = 0.0;
	double SumSquares = 0.0;
	for (int32 Index = 1; Index < Count; ++Index)
	{
		const double Interval = Recent[Index]->Time - Recent[Index - 1]->Time;
		Sum += Interval;
		SumSquares += Interval * Interval;
	}
	const double Gaps = static_cast<double>(Count - 1);
	const double Mean = Sum / Gaps;
	const double Variance = FMath::Max(0.0, SumSquares / Gaps - Mean * Mean);
	const double CoefficientOfVariation = Mean > 1.0e-4 ? FMath::Sqrt(Variance) / Mean : 0.0;
	const float Regularity = 1.f - FMath::Clamp(static_cast<float>(CoefficientOfVariation) / RegularityCvLimit, 0.f, 1.f);

	// Repetition: 0 when every strike is a different action, 1 when they are all the same one.
	int32 Distinct = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		bool bSeenBefore = false;
		for (int32 Earlier = 0; Earlier < Index; ++Earlier)
		{
			if (Recent[Earlier]->Node == Recent[Index]->Node && Recent[Earlier]->AttackSet == Recent[Index]->AttackSet)
			{
				bSeenBefore = true;
				break;
			}
		}
		if (!bSeenBefore) ++Distinct;
	}
	const float Repetition = 1.f - static_cast<float>(Distinct - 1) / static_cast<float>(Count - 1);

	return 0.5f * (Regularity + Repetition);
}

float UCombatProfileComponent::GetPredictability() const
{
	const float Raw = ComputeRawPredictability();
	return bBoosted ? Raw * BoostProfileScale : Raw;
}

void UCombatProfileComponent::UpdatePredictable()
{
	UAbilitySystemComponent* ASC = OwnerASC.Get();
	if (!ASC) return;

	const float Value = GetPredictability();

	// Hysteresis: it takes a higher value to become predictable than to stop being so, so the state does not flicker.
	if (!bPredictable && Value >= PredictableEnter)
	{
		bPredictable = true;
		ASC->AddLooseGameplayTag(CoreProfileTags::State_Predictable.GetTag());
		SendProfileEvent(CoreProfileTags::Event_RhythmPredictable.GetTag(), Value);
	}
	else if (bPredictable && Value <= PredictableExit)
	{
		bPredictable = false;
		ASC->RemoveLooseGameplayTag(CoreProfileTags::State_Predictable.GetTag());
		SendProfileEvent(CoreProfileTags::Event_RhythmUnpredictable.GetTag(), Value);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Vaults, housekeeping, reset, outgoing events
// ---------------------------------------------------------------------------------------------------------------

int32 UCombatProfileComponent::GetRecentVaults(float WithinSeconds) const
{
	const double Cutoff = GetNow() - WithinSeconds;

	int32 Count = 0;
	for (const double Time : VaultTimes)
	{
		if (Time >= Cutoff) ++Count;
	}
	return Count;
}

void UCombatProfileComponent::PruneOld(double Now)
{
	const double Cutoff = Now - HistorySeconds;

	VerbUses.RemoveAll([Cutoff](const FVerbUse& Use) { return Use.Time < Cutoff; });
	Strikes.RemoveAll([Cutoff](const FStrikeSample& Sample) { return Sample.Time < Cutoff; });
	VaultTimes.RemoveAll([Cutoff](const double Time) { return Time < Cutoff; });

	while (Strikes.Num() > MaxStrikeSamples)
	{
		Strikes.RemoveAt(0);
	}
}

void UCombatProfileComponent::ClearProfile()
{
	VerbUses.Reset();
	Strikes.Reset();
	VaultTimes.Reset();
	CompletedChains.Reset();
	OverusedVerbs.Reset();
	CurrentChainLength = 0;
	LastStrikeTime = -1000.0;

	if (bPredictable)
	{
		bPredictable = false;
		if (UAbilitySystemComponent* ASC = OwnerASC.Get())
		{
			ASC->RemoveLooseGameplayTag(CoreProfileTags::State_Predictable.GetTag());
		}
	}
}

void UCombatProfileComponent::SendProfileEvent(const FGameplayTag& EventTag, float Magnitude, const FGameplayTag& Verb) const
{
	UAbilitySystemComponent* ASC = OwnerASC.Get();
	if (!ASC) return;

	FGameplayEventData Data;
	Data.EventTag = EventTag;
	Data.Instigator = GetOwner();
	Data.EventMagnitude = Magnitude;
	if (Verb.IsValid())
	{
		Data.InstigatorTags.AddTag(Verb);
	}
	ASC->HandleGameplayEvent(EventTag, &Data);
}
