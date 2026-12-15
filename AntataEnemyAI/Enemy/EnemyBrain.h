#pragma once

#include "CoreMinimal.h"
#include "AI/CombatBrain.h"
#include "Enemy/EnemyAIData.h"
#include "Enemy/PlayerProfileSubsystem.h"
#include "EnemyBrain.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnEnemyTaunt, FName, TauntId, FText, Line, ETauntReason, Reason);

/**
 * THE ENEMY BRAIN SYSTEM (separate from the NPC life/LOD brain in NPC/): UCombatBrain + three enemy-only
 * systems, all expressed through the base hooks:
 *   1. Learning the HUMAN player (UPlayerProfileSubsystem): counters, learned pattern effectiveness, side bias.
 *   2. Attempts: a different plan every attempt, variety vs the previous attempt, encounter won/lost.
 *   3. Taunts: trigger queue, safe-moment selection, bait loop.
 * Learning only applies while the target is the human-controlled pawn; against any other target
 * (e.g. an allied NPC) this behaves like the plain base brain (taunts still work).
 * Assign a UEnemyAIProfile (extends UCombatProfile).
 */
UCLASS(ClassGroup = (Antata), meta = (BlueprintSpawnableComponent))
class ANTATA_API UEnemyBrain : public UCombatBrain
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintAssignable) FOnEnemyTaunt OnTaunt;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// ---- Taunt pipeline (called by StateTree tasks / evaluator) ----
	/** External + internal triggers. Queued until a safe moment. */
	UFUNCTION(BlueprintCallable, Category = "Enemy AI") void ReportTauntTrigger(ETauntReason Reason, float Intensity = 1.f);
	bool WantsToTaunt() const { return bTauntReady; }
	bool StartTaunt();
	EBrainRun TickTaunt(float Dt);
	void AbortTaunt();
	const FTauntEntry* GetActiveTaunt() const { return bHasActiveTaunt ? &ActiveTaunt : nullptr; }

	virtual FString BuildDebugText() const override;

protected:
	// ---- Base hooks ----
	virtual UCombatPlan* SelectPlan() const override;
	virtual void OnEngagementBegun() override;
	virtual void OnTargetChanged(AActor* NewTarget, AActor* OldTarget) override;
	virtual void OnBrainTick(float Dt) override;
	virtual void OnDeath() override;
	virtual bool IsBusy() const override { return bTauntRunning; }

	virtual float AdaptPatternScore(const UCombatPattern* P, float Dist, int32 EntryNode, FString& Log) const override;
	virtual float GetAdaptConfidence() const override;
	virtual float GetStrafeBias() const override;
	virtual float AdjustPreferredRange(float Range) const override;
	virtual float GetTargetDodgeLead() const override;

	virtual void OnPatternStarted(FName PatternId) override;
	virtual void OnPulseResolved(FName PatternId, EPulseOutcome Outcome, float Damage, float DodgeLead) override;
	virtual void OnPunishSample(bool bTargetPunished) override;

private:
	struct FPendingTaunt { ETauntReason Reason; float Intensity; float ExpireAt; };

	bool IsPlayerTarget() const;
	/** Profile learning active: enemy profile, bAdaptsToPlayer, subsystem present, target is the human player. */
	bool IsAdapting() const;
	void HandleAttemptEnded(EAttemptResult Result);
	void HandleBrainDied(UCombatBrain* Brain);

	void UpdateAutoTauntTriggers();
	void UpdateTauntCandidate();
	void OnTauntEnded();
	void UpdateBait(float Dt);

	UPROPERTY(Transient) TObjectPtr<UEnemyAIProfile> EnemyProfile;
	TWeakObjectPtr<UPlayerProfileSubsystem> ProfileSub;

	// pulse-derived streaks
	int32 HitStreak = 0;
	int32 SameSideStreak = 0;
	int32 LastDodgeSide = 0;
	bool bWasTargetHealing = false;

	// taunt
	TArray<FPendingTaunt> PendingTaunts;
	TMap<FName, float> TauntCooldownUntil;
	TMap<ETauntReason, float> ReasonNextAllowed;
	TArray<float> TauntTimes;
	float TauntGlobalCooldownUntil = 0.f;
	float TauntCandidateTimer = 0.f;
	bool bTauntReady = false;
	int32 TauntCandidate = INDEX_NONE;
	ETauntReason TauntCandidateReason = ETauntReason::Stalemate;
	FTauntEntry ActiveTaunt;
	ETauntReason ActiveTauntReason = ETauntReason::Stalemate;
	bool bHasActiveTaunt = false;
	bool bTauntRunning = false;
	FGameplayAbilitySpecHandle TauntSpec;
	FName LastTauntId;

	bool bBaitWatch = false;
	float BaitLeft = 0.f;
	float BaitStartAttackStamp = 0.f;
	float BaitStartDist = 0.f;
};
