#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "CombatMovesetData.generated.h"

class UAttackSetData;
class UCombatPattern;
class UGa_CombatCombo;
class UGameplayEffect;

/*
 * COMBAT DATA LAYERS (data only - nothing here executes; used by every NPC, hostile or not)
 *
 *   UAttackSetData  (existing)      combo graph + per-node numbers: montage, Damage, StaminaCost, Trace, links
 *        ^ referenced by
 *   UCombatMovesetData  (this file)  one combatant kit / weapon: the graph + FCombatMoveSpec per node + patterns
 *        ^ contains
 *   UCombatPattern (CombatData.h)  selectable "intent": entry tags, chain length, weights, counters
 *
 * FCombatMoveSpec is a SIDECAR keyed by FAttackNode::Label. It holds only what the AI needs that the node does
 * not already have. Damage stays in FAttackNode::Damage; hit reach stays in FAttackNode::Trace.
 * Execution: UGa_CombatCombo (tracking, movement, posture) in GAS. Decisions: UCombatBrain (+ subclasses).
 */

UENUM(BlueprintType)
enum class ECombatMoveKind : uint8
{
	None,
	TowardTarget,   // lunge / gap close (clamped so it never passes StopDistance from the target)
	AwayFromTarget, // back-step / retreat
	Forward         // along the actor's facing at node start
};

/** Yaw tracking of the target. Times are seconds from node start at PlayRate 1. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatTrackingSpec
{
	GENERATED_BODY()
	/** Deg/s. 0 = no tracking (committed swing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0)) float TurnRate = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0)) float Start = 0.f;
	/** < 0 = stop at Startup (lock the aim when the hit frame approaches). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float End = -1.f;
};

/** Root-motion displacement during a node. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatMovementSpec
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) ECombatMoveKind Kind = ECombatMoveKind::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0)) float Distance = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0)) float Delay = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0.05)) float Duration = 0.35f;
	/** TowardTarget only: never end closer than this to the target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0)) float StopDistance = 90.f;
};

/** AI metadata for ONE node of the AttackSet. Missing spec = defaults. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatMoveSpec
{
	GENERATED_BODY()

	/** Must equal FAttackNode::Label of the node this describes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName NodeLabel;

	// ---- Spacing (distance to target when the node STARTS) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range", meta = (ClampMin = 0)) float MinRange = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range", meta = (ClampMin = 0)) float MaxRange = 250.f;
	/** Where the AI wants to stand to use this. Drives spacing and the range-fit term of pattern scoring. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range", meta = (ClampMin = 0)) float PreferredRange = 180.f;

	// ---- Timing (s at PlayRate 1) ----
	/** Telegraph: node start -> first hit frame. Tracking stops here by default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = 0)) float Startup = 0.5f;
	/** Standstill the AI holds after the chain ends (Recover state), on top of the profile's jitter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = 0)) float Recovery = 0.4f;

	// ---- Combat ----
	/** Applied via UCombatMovesetData::PostureEffect (SetByCaller Data.PostureDamage) when the node hits. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat", meta = (ClampMin = 0)) float PostureDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") FCombatTrackingSpec Tracking;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") FCombatMovementSpec Movement;

	/** Descriptors for selection/plans/UI (e.g. Move.Heavy, Move.Unblockable, Move.Ranged). Not applied to the owner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tags") FGameplayTagContainer MoveTags;

	float GetTrackingEnd() const { return Tracking.End >= 0.f ? Tracking.End : Startup; }
};

/**
 * One combatant kit (archetype and/or weapon: enemy, ally, guard...). Swap at runtime with UCombatBrain::SetMoveset().
 * Two movesets may share one AttackSet and differ only in metadata (e.g. a stronger posture variant).
 */
UCLASS(BlueprintType)
class ANTATA_API UCombatMovesetData : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	/** The existing combo graph. Single source of truth for montages, Damage, Trace and links. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moveset") TObjectPtr<UAttackSetData> AttackSet;

	/** Executor. Granted by the brain; receives AttackSet + this moveset via SetMoveset(). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moveset") TSubclassOf<UGa_CombatCombo> AbilityClass;

	/** Optional. GE with a SetByCaller magnitude on Data.PostureDamage. Without it PostureDamage is ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moveset") TSubclassOf<UGameplayEffect> PostureEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moves") TArray<FCombatMoveSpec> Moves;

	/** Selectable intents for this kit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Patterns") TArray<TObjectPtr<UCombatPattern>> Patterns;

	const FCombatMoveSpec* FindMove(FName NodeLabel) const;
	/** Never null-ish: defaults when the label/node has no spec. */
	const FCombatMoveSpec& GetMove(FName NodeLabel) const;
	const FCombatMoveSpec& GetMoveForNode(int32 NodeIndex) const;

	/** Which node the combo would enter for this pattern: AttackSet->FindEntry(OwnerTags + Pattern->EntryTags). */
	int32 ResolveEntry(const UCombatPattern* Pattern, const FGameplayTagContainer& OwnerTags) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
