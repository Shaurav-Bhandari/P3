#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EnemyAISettings.generated.h"

/**
 * Project Settings > Game > Antata Enemy AI.
 * Learning constants for UPlayerProfileSubsystem / UEnemyBrain. Tag mapping lives in UCombatAISettings.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Antata Enemy AI"))
class ANTATA_API UEnemyAISettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UEnemyAISettings() { CategoryName = TEXT("Game"); }
	static const UEnemyAISettings* Get() { return GetDefault<UEnemyAISettings>(); }

	// ---- Learning ----
	/** EMA rate after warm-up. Higher = reacts faster, noisier. */
	UPROPERTY(Config, EditAnywhere, Category = "Learning", meta = (ClampMin = 0.01, ClampMax = 1)) float TraitAlpha = 0.2f;
	/** Samples before a trait/pattern stat is fully trusted. */
	UPROPERTY(Config, EditAnywhere, Category = "Learning", meta = (ClampMin = 1)) int32 FullConfidenceSamples = 10;
	/** Dodge started this long before the hit frame = "early dodger" sample. */
	UPROPERTY(Config, EditAnywhere, Category = "Learning") float EarlyDodgeSeconds = 0.45f;
	UPROPERTY(Config, EditAnywhere, Category = "Learning") float KiterDistance = 700.f;
	/** Fraction of combat time spent attacking that maps to Aggressor = 0.5. */
	UPROPERTY(Config, EditAnywhere, Category = "Learning") float AggressorBaseline = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Learning") int32 MaxAttemptHistory = 8;
	UPROPERTY(Config, EditAnywhere, Category = "Learning") FString SaveSlot = TEXT("AntataPlayerProfile");

	// ---- Per-pulse reward (what the enemy "feels" about a pattern) ----
	UPROPERTY(Config, EditAnywhere, Category = "Reward") float RewardHit = 1.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Reward") float RewardBlocked = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Reward") float RewardWhiff = 0.1f;
	UPROPERTY(Config, EditAnywhere, Category = "Reward") float RewardDodged = 0.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Reward") float RewardParried = -0.5f;
};
