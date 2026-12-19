// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/StrikeLogComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Algo/Reverse.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Abilities/Combat/AttackSetData.h"
#include "Abilities/Combat/CombatMeter/CoreCombatMeterTags.h"

#include "Logs.h"

UStrikeLogComponent::UStrikeLogComponent()
{
	// Event driven: no Tick, no timers.
	PrimaryComponentTick.bCanEverTick = false;
}

// ---------------------------------------------------------------------------------------------------------------
// Lifecycle: subscribe to the combo ability's node-started event, and unsubscribe when the component goes away.
// ---------------------------------------------------------------------------------------------------------------

void UStrikeLogComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	UAbilitySystemComponent* ASC = OwnerASC.Get();
	if (!ASC)
	{
		UE_LOG(LogAntataGAS, Warning, TEXT("StrikeLogComponent on %s: needs an ASC on its owner. It will record nothing."), *GetNameSafe(GetOwner()));
		return;
	}

	ListenTags.Reset();
	ListenTags.AddTag(CoreCombatMeterTags::Event_NodeStarted.GetTag());
	EventHandle = ASC->AddGameplayEventTagContainerDelegate(
		ListenTags, FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &UStrikeLogComponent::OnCombatEvent));
}

void UStrikeLogComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAbilitySystemComponent* ASC = OwnerASC.Get())
	{
		if (EventHandle.IsValid())
		{
			ASC->RemoveGameplayEventTagContainerDelegate(ListenTags, EventHandle);
		}
	}
	EventHandle.Reset();
	OwnerASC.Reset();
	Strikes.Reset();

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Recording
// ---------------------------------------------------------------------------------------------------------------

void UStrikeLogComponent::OnCombatEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
	const UWorld* World = GetWorld();
	if (!World || !Payload) return;

	// The payload names the attack set and the node (see the combo ability's node-started event).
	const UAttackSetData* AttackSet = Cast<UAttackSetData>(Payload->OptionalObject.Get());
	const int32 NodeIndex = FMath::RoundToInt(Payload->EventMagnitude);
	if (!AttackSet || !AttackSet->Nodes.IsValidIndex(NodeIndex)) return;

	FRecordedStrike Strike;
	Strike.AttackSet = AttackSet;
	Strike.NodeIndex = NodeIndex;
	Strike.Time = World->GetTimeSeconds();
	Strikes.Add(Strike);

	// Forget what is too old or beyond the limit.
	const double Cutoff = Strike.Time - LifetimeSeconds;
	Strikes.RemoveAll([Cutoff](const FRecordedStrike& Old) { return Old.Time < Cutoff; });
	while (Strikes.Num() > MaxStrikes)
	{
		Strikes.RemoveAt(0);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Reading
// ---------------------------------------------------------------------------------------------------------------

void UStrikeLogComponent::GetRecentStrikes(float WithinSeconds, int32 MaxCount, TArray<FRecordedStrike>& Out) const
{
	Out.Reset();

	const UWorld* World = GetWorld();
	if (!World || MaxCount <= 0) return;

	const double Cutoff = World->GetTimeSeconds() - WithinSeconds;

	// Walk from the newest backwards, then reverse so the result is oldest first.
	for (int32 Index = Strikes.Num() - 1; Index >= 0 && Out.Num() < MaxCount; --Index)
	{
		if (Strikes[Index].Time < Cutoff) break;
		if (!Strikes[Index].AttackSet.IsValid()) continue;
		Out.Add(Strikes[Index]);
	}
	Algo::Reverse(Out);
}

bool UStrikeLogComponent::HasRecentStrike(float WithinSeconds) const
{
	TArray<FRecordedStrike> Recent;
	GetRecentStrikes(WithinSeconds, 1, Recent);
	return !Recent.IsEmpty();
}
