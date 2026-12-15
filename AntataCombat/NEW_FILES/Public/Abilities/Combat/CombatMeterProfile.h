// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "CombatMeterProfile.generated.h"

/*
 * MODULE: combat meter profile (tuning data only, no logic)
 *
 * Everything a designer can tune about the combat meter lives in one UCombatMeterProfile asset, which is assigned
 * to UCombatMeterComponent. Design-document name for the meter: Cadence. For the boost state: Flow State.
 */

/**
 * One way to fill the meter: a combat event, optionally narrowed by tags, worth a base amount.
 * Different actions are worth different amounts by listing the more specific entry first (for example the finisher
 * before the plain node start). First match wins, like FComboLinks in the attack set.
 */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatMeterEntry
{
	GENERATED_BODY()

	/** Event.Combat.NodeStarted, Event.Combat.HitConfirmed, or any other event sent to the owner's ASC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FGameplayTag EventTag;

	/** Checked against the event's InstigatorTags (for combat events, the attack node's GrantedTags). Empty = always match. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FGameplayTagRequirements Requirements;

	/** Meter points earned before the repeat penalty and the boost multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0")) float Gain = 5.f;

	/** Minimum real seconds between two gains from this entry. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0")) float CooldownSeconds = 0.f;
};

/** All combat meter tuning in one place. Assigned to UCombatMeterComponent. */
UCLASS(BlueprintType)
class ANTATA_API UCombatMeterProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Reaching this value starts the boost state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meter", meta = (ClampMin = "1.0")) float MaxMeter = 100.f;

	/** Ways to fill the meter. The first matching entry wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meter") TArray<FCombatMeterEntry> Entries;

	// VARIETY: repeating the same action in a short span is worth less each time.

	/** How many recent actions are remembered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "1")) int32 RepeatWindow = 6;

	/** Remembered actions older than this many seconds are forgotten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "0.1")) float HistoryLifetime = 8.f;

	/** Gain is multiplied by this once per matching action still remembered. 0.5 = halved for the first repeat, quartered for the second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "0.0", ClampMax = "1.0")) float RepeatPenalty = 0.5f;

	// DECAY: the meter falls when the player stops earning.

	/** Seconds after the last gain before the meter starts to fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decay", meta = (ClampMin = "0.0")) float DecayDelay = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decay", meta = (ClampMin = "0.0")) float DecayPerSecond = 8.f;

	// BOOST: while the boost state lasts the meter fills more slowly, so it cannot be farmed.

	/** Meter gain is multiplied by this while boosted (the design halves it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.0", ClampMax = "1.0")) float BoostGainMultiplier = 0.5f;

	/** Index of the first entry matching the event and tags, or INDEX_NONE. */
	int32 FindEntry(const FGameplayTag& EventTag, const FGameplayTagContainer& Tags) const
	{
		for (int32 Index = 0; Index < Entries.Num(); ++Index)
		{
			if (Entries[Index].EventTag.MatchesTagExact(EventTag) && Entries[Index].Requirements.RequirementsMet(Tags))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}
};
