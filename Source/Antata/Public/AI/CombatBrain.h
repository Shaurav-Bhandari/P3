#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayTagContainer.h"
#include "AI/CombatData.h"
#include "CombatBrain.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class UGa_CombatCombo;
class UCombatMovesetData;
class UCombatDirectorSubsystem;
struct FGameplayEventData;

DECLARE_LOG_CATEGORY_EXTERN(LogCombatBrain, Log, All);

UENUM(BlueprintType)
enum class EBrainRun : uint8 { Running, Succeeded, Failed };

enum class EPatternRunState : uint8 { Idle, Delay, Running };

USTRUCT(BlueprintType)
struct ANTATA_API FPatternChoice
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) TObjectPtr<UCombatPattern> Pattern = nullptr;
	UPROPERTY(BlueprintReadOnly) int32 Steps = 1;
	UPROPERTY(BlueprintReadOnly) float StartDelay = 0.f;
	UPROPERTY(BlueprintReadOnly) float Score = 0.f;
	bool IsValid() const { return Pattern != nullptr; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatPatternChosen, FName, PatternId);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCombatDied, UCombatBrain*);

/**
 * SHARED COMBAT CORE. One per fighting pawn. StateTree decides WHEN; this decides WHAT and HOW:
 * pattern scoring, driving the combo GA chain, classifying outcomes, chain discipline.
 * It targets any actor with an ASC (player or NPC) and knows nothing about learning, attempts,
 * taunts, routines or LOD.
 *
 * Two separate brain systems sit on top of it:
 *   - NPC/   UNpcBrain (life, routines, LOD) optionally owns/uses a plain UCombatBrain for allies/guards.
 *   - Enemy/ UEnemyBrain is a UCombatBrain subclass (learning, attempts, taunts).
 * Specialise by overriding the protected hooks. Defaults make a plain, non-adaptive fighter.
 */
UCLASS(ClassGroup = (Antata), meta = (BlueprintSpawnableComponent))
class ANTATA_API UCombatBrain : public UActorComponent
{
	GENERATED_BODY()
public:
	UCombatBrain();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI") TObjectPtr<UCombatProfile> Profile;
	UPROPERTY(BlueprintAssignable) FOnCombatPatternChosen OnPatternChosen;
	FOnCombatDied OnDied;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn) override;

	// ---- Target / context ----
	UFUNCTION(BlueprintCallable, Category = "Combat AI") void SetTarget(AActor* NewTarget);
	AActor* GetTarget() const { return Target.Get(); }
	bool HasTarget() const { return Target.IsValid(); }
	bool IsTargetDead() const;
	bool IsDead() const { return bDead; }
	float GetDistanceToTarget() const;
	bool IsTargetThreatening() const;   // target attacking and close
	bool IsTargetVulnerable() const;    // healing / recovering from its own swing / forced counter window
	bool HasToken() const;
	bool ReadyToAttack() const;
	/** Any non-punish (or punish if bPunish) pattern legal at the current distance/cooldown. */
	bool HasAttackablePattern(bool bPunish) const;
	float GetPreferredRange() const;
	float GetEngageRange() const { return GetPreferredRange() + 60.f; }
	float GetStrafeSign() const { return StrafeSign; }
	UCombatPlan* GetActivePlan() const { return ActivePlan; }
	/** Seconds since the target last STARTED an attack (baseline = engagement start). */
	float GetTimeSinceTargetAttackStart() const { return Clock - TargetAttackStart; }

	// ---- Moveset (archetype / weapon kit) ----
	/** Swaps combo graph + metadata + patterns (e.g. weapon change). Aborts any running pattern. */
	UFUNCTION(BlueprintCallable, Category = "Combat AI") void SetMoveset(UCombatMovesetData* NewMoveset);
	UCombatMovesetData* GetMoveset() const { return Moveset; }

	// ---- Engagement (one fight under one plan) ----
	/** Ends the current engagement (plan, recent history). A new one starts automatically while a live target exists. */
	UFUNCTION(BlueprintCallable, Category = "Combat AI") void ResetEngagement();
	bool IsEngaged() const { return bEngaged; }

	// ---- Pattern pipeline (called by StateTree tasks) ----
	bool ChoosePattern(bool bPunishContext);
	const FPatternChoice& GetPendingChoice() const { return PendingChoice; }
	void BeginPatternRun();
	EBrainRun TickPattern(float Dt);
	void AbortPattern();
	float RollRecoveryTime() const;
	void SetAttackCooldown(float Seconds);

	/** Called by UGa_CombatCombo::OnHitTarget (same frame as the hit pulse). */
	void NotifyHitLanded(float Damage);

	virtual FString BuildDebugText() const;

protected:
	// ---------------- Extension hooks (defaults = plain NPC) ----------------
	/** Pick the plan for a new engagement. Default: weighted random by UCombatPlan::Weight. */
	virtual UCombatPlan* SelectPlan() const;
	virtual void OnEngagementBegun() {}
	virtual void OnEngagementEnded() {}
	virtual void OnTargetChanged(AActor* NewTarget, AActor* OldTarget) {}
	/** Runs every tick after core updates, while alive. */
	virtual void OnBrainTick(float Dt) {}
	virtual void OnDeath() {}
	/** True while a non-combat action (taunt, emote...) owns the NPC; blocks attacking. */
	virtual bool IsBusy() const { return false; }

	/** Extra score multiplier (counters, learned effectiveness...). Append a short note to Log. Default 1. */
	virtual float AdaptPatternScore(const UCombatPattern* P, float Dist, int32 EntryNode, FString& Log) const { return 1.f; }
	/** 0..1. Scales exploration down and selection sharpness up. */
	virtual float GetAdaptConfidence() const { return 0.f; }
	/** -1..1: bias for orbit direction. */
	virtual float GetStrafeBias() const { return 0.f; }
	virtual float AdjustPreferredRange(float Range) const { return Range; }
	/** Seconds since the target's dodge began, or < 0 if unknown. Sampled at each hit pulse. */
	virtual float GetTargetDodgeLead() const { return -1.f; }

	virtual void OnPatternStarted(FName PatternId) {}
	virtual void OnPulseResolved(FName PatternId, EPulseOutcome Outcome, float Damage, float DodgeLead) {}
	/** After a non-hit pulse: did the target attack within the punish window? */
	virtual void OnPunishSample(bool bTargetPunished) {}

	// ---------------- Helpers for subclasses ----------------
	float GetClock() const { return Clock; }
	UAbilitySystemComponent* GetASC() const { return ASC.Get(); }
	UCombatDirectorSubsystem* GetDirector() const { return Director.Get(); }
	UAbilitySystemComponent* GetTargetASC() const;
	bool HasOwnerTag(const FGameplayTag& Tag) const;
	void GrantAbilityIfMissing(TSubclassOf<UGameplayAbility> Class);
	bool IsPatternRunning() const { return RunState != EPatternRunState::Idle; }
	bool IsTargetAttacking() const { return bTargetAttacking; }
	bool IsTargetHealing() const { return bTargetHealing; }
	/** Opens the counter window: Pattern.Counter x3, punish context, IsTargetVulnerable(). */
	void SetForcedCounter(float Seconds) { ForcedCounterUntil = FMath::Max(ForcedCounterUntil, Clock + Seconds); }
	void MarkAction() { LastActionClock = Clock; }
	float GetTimeSinceAction() const { return Clock - LastActionClock; }
	EPulseOutcome GetLastOutcome() const { return LastOutcome; }
	const TArray<FString>& GetScoreLog() const { return LastScoreLog; }

private:
	struct FPulseSnapshot { float Time = 0.f; bool bParry = false, bBlock = false, bDodge = false; float DodgeLead = -1.f; FName Pattern; };
	struct FPunishWatch { float StartClock = 0.f; float Age = 0.f; };

	// setup / lifecycle
	void GrantAbilities();
	void BindMoveset();
	void BeginEngagement();
	void CheckDeath();
	void UpdateTargetObservation();
	const TArray<TObjectPtr<UCombatPattern>>& GetPatterns() const;

	// scoring
	bool PassesGates(UCombatPattern* P, float Dist, bool bPunishContext, const FGameplayTagContainer& Owned, int32* OutEntry = nullptr) const;
	float ScorePattern(UCombatPattern* P, bool bPunishContext, float Dist, int32 EntryNode, FString& Log) const;
	void FillChoice(UCombatPattern* P, float Score);
	bool StartPattern();
	void FinishRun();
	void ClearBranchTags();

	// observation
	void HandleHitPulseEvent(const FGameplayEventData* Payload);
	void ResolvePulses();
	void ResolvePulse(const FPulseSnapshot& S);
	void UpdatePunishWatches(float Dt);

	// refs
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	TWeakObjectPtr<UCombatDirectorSubsystem> Director;
	TWeakObjectPtr<AActor> Target;
	mutable TWeakObjectPtr<UAbilitySystemComponent> TargetASCCache;
	FDelegateHandle HitEventHandle;

	// clock (accumulated component delta => respects actor time dilation)
	float Clock = 0.f;
	bool bDead = false;
	bool bEngaged = false;

	// moveset
	UPROPERTY(Transient) TObjectPtr<UCombatMovesetData> Moveset;
	float CachedPreferredRange = 0.f;
	int32 LastNode = INDEX_NONE;     // last combo node seen while running
	float LastRecovery = 0.f;        // FCombatMoveSpec::Recovery of the last node of the previous run

	// plan / history
	UPROPERTY(Transient) TObjectPtr<UCombatPlan> ActivePlan;
	FGameplayTagContainer AppliedPlanTags;
	int32 OpeningIndex = 0;
	TArray<FName> Recent;
	TMap<FName, float> CooldownUntil;
	float NextAttackAllowedAt = 0.f;
	float ForcedCounterUntil = 0.f;
	float LastActionClock = 0.f;

	// pattern run
	FPatternChoice PendingChoice;
	FPatternChoice ActiveChoice;
	EPatternRunState RunState = EPatternRunState::Idle;
	float DelayLeft = 0.f;
	int32 StepsLeft = 0;
	FGameplayAbilitySpecHandle ActiveSpec;
	TWeakObjectPtr<UGa_CombatCombo> ActiveCombo;
	FGameplayTagContainer AppliedBranchTags;
	float AdvanceLockout = 0.f;
	float TimeSinceAdvance = 0.f;
	int32 LastAdvancedFromNode = INDEX_NONE;
	EPulseOutcome LastOutcome = EPulseOutcome::Whiff;

	// observation
	TArray<FPulseSnapshot> PendingPulses;
	TArray<FPunishWatch> PunishWatches;
	float LastLandedClock = -1.f;
	float LastLandedDamage = 0.f;
	bool bTargetAttacking = false;
	bool bTargetHealing = false;
	float TargetAttackStart = 0.f;
	float TargetAttackEnd = -1.f;

	// movement hints
	float StrafeSign = 1.f;
	float StrafeFlipAt = 2.f;

	// debug
	TArray<FString> LastScoreLog;
};
