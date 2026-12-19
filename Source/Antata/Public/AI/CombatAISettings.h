#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "CombatAISettings.generated.h"

/**
 * Project Settings > Game > Antata Combat AI.
 * Maps YOUR existing state tags once; every NPC brain (enemy, ally, neutral) reads them.
 * "Target" tags are read from whatever actor the brain is currently fighting (player or NPC).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Antata Combat AI"))
class ANTATA_API UCombatAISettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UCombatAISettings() { CategoryName = TEXT("Game"); }
	static const UCombatAISettings* Get() { return GetDefault<UCombatAISettings>(); }

	// ---- Tags on the TARGET (the opponent) ----
	/** Held during dodge i-frames. */
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Target") FGameplayTag TargetDodging;
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Target") FGameplayTag TargetParrying;
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Target") FGameplayTag TargetBlocking;
	/** e.g. your State.Attacking (TAG_State_Attacking). */
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Target") FGameplayTag TargetAttacking;
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Target") FGameplayTag TargetHealing;
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Target") FGameplayTag TargetDead;

	// ---- Tags on the NPC itself ----
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Owner") FGameplayTag OwnerStaggered;
	UPROPERTY(Config, EditAnywhere, Category = "Tags|Owner") FGameplayTag OwnerDead;

	// ---- Observation ----
	/** After a non-hit pulse, did the target attack within this window? (feeds OnPunishSample) */
	UPROPERTY(Config, EditAnywhere, Category = "Observation") float PunishWindow = 1.0f;

	// ---- Director ----
	/** Simultaneous attackers PER TARGET. */
	UPROPERTY(Config, EditAnywhere, Category = "Director", meta = (ClampMin = 1)) int32 MaxSimultaneousAttackers = 1;
	/** Safety: token auto-expires if the holder stalls. Refreshed every tick while attacking. */
	UPROPERTY(Config, EditAnywhere, Category = "Director") float TokenLease = 4.f;
};
