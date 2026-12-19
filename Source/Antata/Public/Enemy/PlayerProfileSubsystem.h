#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "GameplayTagContainer.h"
#include "AI/CombatData.h"
#include "PlayerProfileSubsystem.generated.h"

class UAbilitySystemComponent;

// -------------------------------------------------------------------------------------
// Persisted model
// -------------------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct ANTATA_API FTraitStat
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) float Value = 0.5f;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Samples = 0;
};

/** Per (enemy profile, pattern) results against THIS player. */
USTRUCT(BlueprintType)
struct ANTATA_API FPatternStat
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Uses = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Samples = 0;   // pulses
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Landed = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Blocked = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Dodged = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Parried = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Whiffed = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) float Reward = 0.f;  // EMA, roughly -0.5..1
	UPROPERTY(SaveGame, BlueprintReadOnly) float Damage = 0.f;
};

UENUM(BlueprintType)
enum class EAttemptResult : uint8 { InProgress, Lost, Won, Abandoned };

USTRUCT(BlueprintType)
struct ANTATA_API FAttemptRecord
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Index = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) FName PlanId;
	/** First patterns used, in order (variety check across attempts). */
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FName> Opening;
	UPROPERTY(SaveGame, BlueprintReadOnly) TMap<FName, int32> PatternUses;
	UPROPERTY(SaveGame, BlueprintReadOnly) EAttemptResult Result = EAttemptResult::InProgress;
	UPROPERTY(SaveGame, BlueprintReadOnly) float Duration = 0.f;
	UPROPERTY(SaveGame, BlueprintReadOnly) float DamageToPlayer = 0.f;
};

USTRUCT(BlueprintType)
struct ANTATA_API FEncounterHistory
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FAttemptRecord> Finished;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Total = 0;
};

USTRUCT(BlueprintType)
struct ANTATA_API FPlayerProfile
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) TMap<EOpponentTrait, FTraitStat> Traits;
	/** -1 = dodges to its left, +1 = right (relative to the enemy->player axis). */
	UPROPERTY(SaveGame, BlueprintReadOnly) float DodgeSideBias = 0.f;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 DodgeSideSamples = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) float DodgeBackRate = 0.f;
	UPROPERTY(SaveGame, BlueprintReadOnly) TMap<FName, FPatternStat> PatternStats;
	UPROPERTY(SaveGame, BlueprintReadOnly) TMap<FName, FEncounterHistory> Encounters;
};

UCLASS()
class ANTATA_API UAntataPlayerProfileSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY(SaveGame) FPlayerProfile Profile;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAttemptEnded, EAttemptResult);

// -------------------------------------------------------------------------------------
// Subsystem
// -------------------------------------------------------------------------------------

/**
 * Enemy-side memory of the HUMAN player. Lives for the whole game session (survives player death / level reload). Observes the player's ASC
 * and receives per-pulse outcomes from enemy brains. Everything is EMA-based and saved to disk.
 */
UCLASS()
class ANTATA_API UPlayerProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ---- Attempts ----
	UFUNCTION(BlueprintCallable, Category = "Enemy AI") void BeginAttempt(FName EncounterId, FName PlanId);
	UFUNCTION(BlueprintCallable, Category = "Enemy AI") void EndAttempt(EAttemptResult Result);
	UFUNCTION(BlueprintPure, Category = "Enemy AI") bool IsAttemptActive() const { return bAttemptActive; }
	UFUNCTION(BlueprintPure, Category = "Enemy AI") int32 GetAttemptIndex(FName EncounterId) const;
	UFUNCTION(BlueprintCallable, Category = "Enemy AI") void ResetProfile();

	const FAttemptRecord* GetPreviousAttempt(FName EncounterId) const;
	TArray<FName> GetRecentPlanIds(FName EncounterId, int32 Num) const;
	int32 GetPrevAttemptUses(FName EncounterId, FName PatternId) const;

	FOnAttemptEnded OnAttemptEnded;

	// ---- Observation ----
	void AttachToPlayer(AActor* PlayerActor);
	void SetReferenceEnemy(AActor* Enemy) { ReferenceEnemy = Enemy; }
	void RecordPatternChosen(FName ProfileId, FName PatternId);
	void RecordPulse(FName ProfileId, FName PatternId, EPulseOutcome Outcome, float Damage, float DodgeLead);
	void RecordPunishSample(bool bPlayerPunished);
	void RecordBaitSample(bool bTookBait);
	/** Fed by the sampler brain every tick while an attempt is active. */
	void SampleContinuous(float Dt, float DistanceToPlayer);

	// ---- Queries ----
	float GetTrait(EOpponentTrait Trait, float* OutConfidence = nullptr) const;
	float GetOverallConfidence() const;
	float GetDodgeSideBias(float* OutConfidence = nullptr) const;
	const FPatternStat* FindPatternStat(FName Key) const { return Profile.PatternStats.Find(Key); }
	static FName MakeKey(FName ProfileId, FName PatternId);

	double GetNow() const;
	double GetLastPlayerAttackStart() const { return LastAttackStart; }
	double GetTimeSincePlayerAttackStart() const { return GetNow() - LastAttackStart; }
	/** Seconds since player stopped attacking; large if currently attacking or never. */
	float GetTimeSincePlayerAttackEnd() const;
	bool IsPlayerAttacking() const { return bPlayerAttacking; }
	bool IsPlayerHealing() const { return bPlayerHealing; }
	/** Seconds the current/last dodge started before now, or -1 if none within the last 1.2s. */
	float GetDodgeLead() const;
	/** -1 / 0 / +1 for the last dodge's lateral direction. */
	int32 GetLastDodgeSign() const { return LastDodgeSign; }

	const FPlayerProfile& GetProfile() const { return Profile; }

	void Save();
	void Load();

private:
	void DetachFromPlayer();
	void OnPlayerTagChanged(const FGameplayTag Tag, int32 NewCount);
	void OnDodgeStarted();
	void SampleTrait(EOpponentTrait Trait, float Value, float AlphaMul = 1.f);

	FPlayerProfile Profile;

	TWeakObjectPtr<UAbilitySystemComponent> PlayerASC;
	TMap<FGameplayTag, FDelegateHandle> TagHandles;
	TWeakObjectPtr<AActor> ReferenceEnemy;

	bool bAttemptActive = false;
	FAttemptRecord Current;
	FName CurrentEncounter;
	double AttemptStart = 0.0;
	int32 HealsThisAttempt = 0;

	bool bPlayerAttacking = false;
	bool bPlayerHealing = false;
	double LastAttackStart = 0.0;
	double LastAttackEnd = -1.0;
	double LastDodgeStart = -100.0;
	int32 LastDodgeSign = 0;
	float SampleAccum = 0.f;
};
