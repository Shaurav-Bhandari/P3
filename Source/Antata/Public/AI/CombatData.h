#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Misc/EnumRange.h"
#include "GameplayEffectTypes.h"
#include "CombatData.generated.h"

class UCombatMovesetData;

// =====================================================================================
// Shared enums
// =====================================================================================

/**
 * Opponent playstyle traits (0..1, 0.5 = unknown). Patterns/plans DECLARE which traits they counter;
 * only adaptive brains (e.g. the enemy brain in Enemy/) measure and interpret them. Plain NPC brains ignore them.
 */
UENUM(BlueprintType)
enum class EOpponentTrait : uint8
{
	Dodger,       // fraction of attack pulses the opponent dodges
	Parrier,      // ... parries
	Blocker,      // ... blocks
	Aggressor,    // share of combat time spent attacking
	Kiter,        // share of combat time spent far away
	Punisher,     // attacks back inside the recovery window after our whiffs
	EarlyDodger,  // starts dodges well before the hit frame (beat with delayed/feint patterns)
	Healer,       // heals per minute
	Provokable    // takes the bait after a bait-taunt
};
ENUM_RANGE_BY_FIRST_AND_LAST(EOpponentTrait, EOpponentTrait::Dodger, EOpponentTrait::Provokable);

UENUM(BlueprintType)
enum class EPulseOutcome : uint8 { Hit, Blocked, Dodged, Parried, Whiff };

// =====================================================================================
// Pattern: a selectable INTENT into the moveset's combo graph.
// Range, timing, posture, tracking and movement live in the ENTRY node's FCombatMoveSpec.
// =====================================================================================

UCLASS(BlueprintType)
class ANTATA_API UCombatPattern : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	// ---- Execution ----
	/** Loose tags on the owner ONLY during activation. Match them in FAttackNode::EntryRequirements to pick the entry node. */
	UPROPERTY(EditAnywhere, Category = "Execution") FGameplayTagContainer EntryTags;
	/** Loose tags held for the whole chain. Match them in FComboLinks::Requirements to steer branches. */
	UPROPERTY(EditAnywhere, Category = "Execution") FGameplayTagContainer BranchTags;
	/** Nodes to chain (rolled per use, scaled by plan aggression). 1 = single hit. */
	UPROPERTY(EditAnywhere, Category = "Execution", meta = (ClampMin = 1)) int32 MinSteps = 1;
	UPROPERTY(EditAnywhere, Category = "Execution", meta = (ClampMin = 1)) int32 MaxSteps = 3;
	/** Random hold (s) before activation. Non-zero = delayed/bait variant. */
	UPROPERTY(EditAnywhere, Category = "Execution") FVector2D StartDelay = FVector2D::ZeroVector;

	// ---- Gating (range comes from the entry move spec) ----
	UPROPERTY(EditAnywhere, Category = "Gating") float Cooldown = 4.f;
	/** Owner tag requirements (phases, enrage, stance...). Empty = always legal. */
	UPROPERTY(EditAnywhere, Category = "Gating") FGameplayTagRequirements OwnerRequirements;

	// ---- Scoring ----
	UPROPERTY(EditAnywhere, Category = "Scoring") float BaseWeight = 1.f;
	/** Adaptive brains only: positive = good against that trait, negative = bad. Range -1..1. */
	UPROPERTY(EditAnywhere, Category = "Scoring") TMap<EOpponentTrait, float> Counters;
	/** Adaptive brains only: -1 sweeps opponent's left, +1 right. Dotted with its learned dodge side. */
	UPROPERTY(EditAnywhere, Category = "Scoring", meta = (ClampMin = -1, ClampMax = 1)) float CoverSide = 0.f;
	/** Free tags: plans reference them via FavoredTags. Use Pattern.Counter / Pattern.Punish for reaction moves. */
	UPROPERTY(EditAnywhere, Category = "Scoring") FGameplayTagContainer PatternTags;
};

// =====================================================================================
// Plan: a strategy / stance the brain runs under (aggressive, defensive, escort, guard...).
// =====================================================================================

UCLASS(BlueprintType)
class ANTATA_API UCombatPlan : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category = "Plan") FText DisplayName;
	UPROPERTY(EditAnywhere, Category = "Plan") float Weight = 1.f;
	/** Adaptive brains only: traits this plan exploits. Drives plan selection. */
	UPROPERTY(EditAnywhere, Category = "Plan") TMap<EOpponentTrait, float> ExploitedTraits;

	/** Scales chain length. */
	UPROPERTY(EditAnywhere, Category = "Behaviour") float AggressionMult = 1.f;
	/** <1 = shorter recovery between attacks. */
	UPROPERTY(EditAnywhere, Category = "Behaviour") float TempoMult = 1.f;
	/** 0 = derive from the moveset (weighted PreferredRange of the patterns' entry moves). */
	UPROPERTY(EditAnywhere, Category = "Behaviour") float PreferredRange = 0.f;

	UPROPERTY(EditAnywhere, Category = "Patterns") TMap<TObjectPtr<UCombatPattern>, float> PatternBias;
	UPROPERTY(EditAnywhere, Category = "Patterns") FGameplayTagContainer FavoredTags;
	UPROPERTY(EditAnywhere, Category = "Patterns") float FavoredTagBonus = 1.6f;
	/** First attacks of the engagement, in order. Skipped silently if out of range. */
	UPROPERTY(EditAnywhere, Category = "Patterns") TArray<TObjectPtr<UCombatPattern>> OpeningScript;

	/** Loose tags held on the owner while this plan is active (stance/phase flags). */
	UPROPERTY(EditAnywhere, Category = "Behaviour") FGameplayTagContainer GrantedTags;
};

// =====================================================================================
// Profile: per-NPC combat configuration (generic). Enemy/ extends it with learning + taunts.
// =====================================================================================

UCLASS(BlueprintType)
class ANTATA_API UCombatProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	/** Default kit (archetype/weapon). Swap at runtime with UCombatBrain::SetMoveset(). Owns the patterns. */
	UPROPERTY(EditAnywhere, Category = "Content") TObjectPtr<UCombatMovesetData> Moveset;
	UPROPERTY(EditAnywhere, Category = "Content") TArray<TObjectPtr<UCombatPlan>> Plans;

	/** Fallback spacing when neither plan nor moveset provides a preferred range. */
	UPROPERTY(EditAnywhere, Category = "Movement") float DefaultRange = 250.f;
	/** Random breathing room (s) added to the last move's Recovery, then scaled by plan TempoMult. */
	UPROPERTY(EditAnywhere, Category = "Movement") FVector2D RecoveryTime = FVector2D(0.0, 0.4);

	// ---- Selection dials (all brains) ----
	/** Epsilon for uniform random picks; adaptive brains scale it down by confidence. */
	UPROPERTY(EditAnywhere, Category = "Selection", meta = (ClampMin = 0, ClampMax = 1)) float ExplorationRate = 0.15f;
	/** Weighted-pick temperature at full confidence (lower = greedier). Starts at 1. */
	UPROPERTY(EditAnywhere, Category = "Selection", meta = (ClampMin = 0.1, ClampMax = 1)) float MinTemperature = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Selection") int32 MaxConsecutiveSamePattern = 2;
};
