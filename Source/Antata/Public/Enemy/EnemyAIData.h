#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "GameplayEffectTypes.h"
#include "AI/CombatData.h"
#include "EnemyAIData.generated.h"

class UAnimMontage;
class USoundBase;
class UGameplayEffect;
class UGa_EnemyTaunt;

// =====================================================================================
// Taunts (enemy-only)
// =====================================================================================

UENUM(BlueprintType)
enum class ETauntReason : uint8
{
	EncounterIntro,
	AttemptRetry,      // player came back after dying
	LandedCombo,       // N consecutive hits landed
	PlayerHealing,
	PlayerPredictable, // same dodge side 3x
	PlayerPassive,     // player hasn't attacked for a while
	Stalemate,         // nothing happened for a while
	PlayerLowHealth,   // external
	PlayerDied,        // auto on attempt Lost
	PhaseChange,       // external
	OwnerLowHealth     // external
};

USTRUCT(BlueprintType)
struct ANTATA_API FTauntEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	/** Triggers that may select this taunt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<ETauntReason> Reasons;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> Montage = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PlayRate = 1.f;
	/** Used when Montage is null. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FallbackDuration = 1.5f;
	/** Subtitle/UI line (OnTaunt delegate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Line;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> Bark = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Weight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Cooldown = 20.f;
	/** Only taunt when the player is at least this far (0 = anywhere). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinPlayerDistance = 350.f;
	/** After the taunt, watch whether the player charges in; if so, counter patterns get boosted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bBait = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bBait")) float BaitWindow = 2.5f;
	/** Optional self-buff (damage up, poise up...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSubclassOf<UGameplayEffect> BuffEffect;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bBuffEndsWithTaunt = true;
};

UCLASS(BlueprintType)
class ANTATA_API UEnemyTauntSet : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category = "Taunt") TSubclassOf<UGa_EnemyTaunt> AbilityClass;
	UPROPERTY(EditAnywhere, Category = "Taunt") TArray<FTauntEntry> Entries;
	UPROPERTY(EditAnywhere, Category = "Taunt") float GlobalCooldown = 12.f;
	UPROPERTY(EditAnywhere, Category = "Taunt") int32 MaxPerMinute = 4;
	/** How long a trigger stays queued waiting for a safe moment. */
	UPROPERTY(EditAnywhere, Category = "Taunt") float TriggerLifetime = 6.f;
	/** Probability (0..1) that a trigger is queued at all. Missing = 1. Per-enemy personality dial. */
	UPROPERTY(EditAnywhere, Category = "Taunt") TMap<ETauntReason, float> ReasonChance;
};

// =====================================================================================
// Enemy profile = generic UCombatProfile + player learning + taunts
// =====================================================================================

UCLASS(BlueprintType)
class ANTATA_API UEnemyAIProfile : public UCombatProfile
{
	GENERATED_BODY()
public:
	/** Attempts/history are tracked per EncounterId (shared by every enemy in the same fight). */
	UPROPERTY(EditAnywhere, Category = "Identity") FName EncounterId = TEXT("Encounter_Default");

	UPROPERTY(EditAnywhere, Category = "Content") TObjectPtr<UEnemyTauntSet> Taunts;

	// ---- Learning (only when the target is the human player) ----
	UPROPERTY(EditAnywhere, Category = "Learning") bool bAdaptsToPlayer = true;
	/** 0 = ignore profile, 1 = counter hard. Keep <1 so it stays fair. */
	UPROPERTY(EditAnywhere, Category = "Learning", meta = (ClampMin = 0, ClampMax = 1)) float AdaptationStrength = 0.7f;
	/** score /= (1 + penalty * uses in previous attempt). Forces variety across attempts. */
	UPROPERTY(EditAnywhere, Category = "Learning") float LastAttemptPenalty = 0.35f;

	// ---- Taunt auto-triggers ----
	UPROPERTY(EditAnywhere, Category = "Taunt") float StalemateSeconds = 8.f;
	UPROPERTY(EditAnywhere, Category = "Taunt") float PassiveSeconds = 12.f;
};
