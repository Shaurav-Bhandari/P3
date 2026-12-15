// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CombatProfileComponent.generated.h"

class UAbilitySystemComponent;
struct FGameplayEventData;

/**
 * MODULE: combat profile component (the hooks an adaptive enemy AI reads; design name: the Erratum's telemetry)
 *
 * Watches what the player does and keeps a small profile of their habits. It BUILDS NO AI: it only turns events that
 * already exist into numbers, gameplay events and a tag that an enemy AI can use later. Add it to the player Blueprint.
 * No Tick, no timers.
 *
 * Listens to (all sent to the player's ability system component):
 *   Event.Time.AbilityActivated   a temporal verb started       -> verb usage and overuse
 *   Event.Combat.NodeStarted      an attack node started        -> strike rhythm, variety, chain length
 *   Event.Combat.BoostStarted/Ended                              -> the boost state (the player is hard to read while it lasts)
 *   Event.Combat.MeterChanged                                    -> the current combat meter value
 *   Event.Combat.VaultSuccess     a dodge passed through enemies -> environment/evasion activity
 *
 * Publishes:
 *   Event.Profile.VerbOveruse          one verb reached OveruseCount uses within OveruseWindowSeconds
 *   Event.Profile.RhythmPredictable    the strike rhythm became readable (and the State.Combat.Predictable tag is held)
 *   Event.Profile.RhythmUnpredictable  it stopped being readable
 *   plus the queries below, and the data other components already keep: the rewind scar on UStateHistoryComponent, and the
 *   echo or Hold field as the Target of Event.Time.AbilityActivated.
 *
 * Predictability (0 = unreadable, 1 = fully predictable) combines two things over the recent strikes:
 *   regularity : how even the time between strikes is;
 *   repetition : how often the same action is repeated (varying the attacks lowers it).
 * While the boost state lasts it is scaled down (BoostProfileScale), so a player in the boost state is hard to profile.
 *
 * Not included on purpose: Attestation (a separate session), occlusion, memory that survives death or duels, and anything
 * about approach aggression (that needs the lunge, which is deferred).
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class ANTATA_API UCombatProfileComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatProfileComponent();

	/** How far back strikes, verb uses and vaults are remembered. */
	UPROPERTY(EditAnywhere, Category = "Profile", meta = (ClampMin = "5.0")) float HistorySeconds = 30.f;

	// VERB OVERUSE

	/** A verb is "overused" when it was used OveruseCount times within this many seconds. */
	UPROPERTY(EditAnywhere, Category = "Profile|Verbs", meta = (ClampMin = "1.0")) float OveruseWindowSeconds = 20.f;
	UPROPERTY(EditAnywhere, Category = "Profile|Verbs", meta = (ClampMin = "2")) int32 OveruseCount = 3;

	// RHYTHM

	/** Strikes closer together than this belong to the same chain. */
	UPROPERTY(EditAnywhere, Category = "Profile|Rhythm", meta = (ClampMin = "0.1")) float ChainGapSeconds = 1.f;

	/** Fewer recent strikes than this and the rhythm is simply unreadable (predictability 0). */
	UPROPERTY(EditAnywhere, Category = "Profile|Rhythm", meta = (ClampMin = "2")) int32 MinStrikeSamples = 4;

	/** Timing variation (standard deviation / mean interval) at or above this counts as fully irregular. */
	UPROPERTY(EditAnywhere, Category = "Profile|Rhythm", meta = (ClampMin = "0.05")) float RegularityCvLimit = 0.5f;

	/** The rhythm becomes "predictable" at or above this value... */
	UPROPERTY(EditAnywhere, Category = "Profile|Rhythm", meta = (ClampMin = "0.0", ClampMax = "1.0")) float PredictableEnter = 0.7f;

	/** ...and stops being predictable at or below this one (lower than Enter, so it does not flicker). */
	UPROPERTY(EditAnywhere, Category = "Profile|Rhythm", meta = (ClampMin = "0.0", ClampMax = "1.0")) float PredictableExit = 0.5f;

	/** Predictability is multiplied by this while the boost state lasts. */
	UPROPERTY(EditAnywhere, Category = "Profile|Rhythm", meta = (ClampMin = "0.0", ClampMax = "1.0")) float BoostProfileScale = 0.25f;

	// QUERIES (read by the enemy side)

	/** How many times Verb (an Ability.Time.* tag) was used in the last WithinSeconds. */
	int32 GetRecentVerbUses(const FGameplayTag& Verb, float WithinSeconds) const;

	/** 0..1, see the class comment. Already scaled down while the boost state lasts. */
	float GetPredictability() const;

	/** Average number of strikes per chain, counting the chain in progress. 0 if there were none. */
	float GetAverageChainLength() const;

	/** Vaults (dodges through enemies) in the last WithinSeconds. */
	int32 GetRecentVaults(float WithinSeconds) const;

	float GetMeterValue() const { return MeterValue; }
	bool IsBoosted() const { return bBoosted; }
	bool IsPredictable() const { return bPredictable; }

	/** Forgets everything (and ends the predictable state). A future reset of the enemy's knowledge would call this. */
	void ClearProfile();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FVerbUse
	{
		FGameplayTag Verb;
		double Time = 0.0;
	};

	struct FStrikeSample
	{
		TWeakObjectPtr<const UObject> AttackSet;
		int32 Node = INDEX_NONE;
		double Time = 0.0;
	};

	void OnProfileEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

	void HandleVerb(const FGameplayEventData& Payload, double Now);
	void HandleStrike(const FGameplayEventData& Payload, double Now);
	void RefreshOveruse(const FGameplayTag& JustUsed);
	void UpdatePredictable();

	/** Predictability before the boost scaling. */
	float ComputeRawPredictability() const;

	void PruneOld(double Now);
	void SendProfileEvent(const FGameplayTag& EventTag, float Magnitude, const FGameplayTag& Verb = FGameplayTag()) const;
	double GetNow() const;

	TWeakObjectPtr<UAbilitySystemComponent> OwnerASC;
	FGameplayTagContainer ListenTags;
	FDelegateHandle EventHandle;

	TArray<FVerbUse> VerbUses;
	TArray<FStrikeSample> Strikes;
	TArray<double> VaultTimes;
	TArray<int32> CompletedChains;  // lengths of the last few finished chains
	TSet<FGameplayTag> OverusedVerbs;

	int32 CurrentChainLength = 0;
	double LastStrikeTime = -1000.0;

	float MeterValue = 0.f;
	bool bBoosted = false;
	bool bPredictable = false;
};
