#include "Enemy/EnemyBrain.h"
#include "Enemy/EnemyAISettings.h"
#include "Enemy/EnemyAITags.h"
#include "AI/CombatAISettings.h"
#include "AI/CombatDirectorSubsystem.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Enemy/Ga_EnemyTaunt.h"

// =============================================================================================
// Lifecycle
// =============================================================================================

void UEnemyBrain::BeginPlay()
{
	Super::BeginPlay();
	if (!IsComponentTickEnabled()) return;   // base disabled itself (missing ASC / profile / director)

	EnemyProfile = Cast<UEnemyAIProfile>(Profile);
	if (!EnemyProfile)
	{
		UE_LOG(LogCombatBrain, Warning, TEXT("%s: UEnemyBrain needs a UEnemyAIProfile; learning and taunts are off."), *GetNameSafe(GetOwner()));
		return;
	}

	UWorld* W = GetWorld();
	ProfileSub = (W && W->GetGameInstance()) ? W->GetGameInstance()->GetSubsystem<UPlayerProfileSubsystem>() : nullptr;
	if (EnemyProfile->Taunts) GrantAbilityIfMissing(EnemyProfile->Taunts->AbilityClass);

	if (ProfileSub.IsValid()) ProfileSub->OnAttemptEnded.AddUObject(this, &UEnemyBrain::HandleAttemptEnded);
	if (GetDirector()) GetDirector()->OnBrainDied.AddUObject(this, &UEnemyBrain::HandleBrainDied);
}

void UEnemyBrain::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ProfileSub.IsValid()) ProfileSub->OnAttemptEnded.RemoveAll(this);
	if (GetDirector()) GetDirector()->OnBrainDied.RemoveAll(this);
	Super::EndPlay(Reason);
}

bool UEnemyBrain::IsPlayerTarget() const
{
	const APawn* P = Cast<APawn>(GetTarget());
	return P && P->IsPlayerControlled();
}

bool UEnemyBrain::IsAdapting() const
{
	return EnemyProfile && EnemyProfile->bAdaptsToPlayer && ProfileSub.IsValid() && IsPlayerTarget();
}

void UEnemyBrain::OnTargetChanged(AActor* NewTarget, AActor* /*OldTarget*/)
{
	if (NewTarget && ProfileSub.IsValid() && IsPlayerTarget()) ProfileSub->AttachToPlayer(NewTarget);
}

void UEnemyBrain::OnDeath()
{
	AbortTaunt();
}

// =============================================================================================
// Attempts + plan selection
// =============================================================================================

UCombatPlan* UEnemyBrain::SelectPlan() const
{
	if (!IsAdapting() || Profile->Plans.Num() == 0) return Super::SelectPlan();

	const FName Encounter = EnemyProfile->EncounterId;
	const FAttemptRecord* Prev = ProfileSub->GetPreviousAttempt(Encounter);
	const TArray<FName> Recents = ProfileSub->GetRecentPlanIds(Encounter, 3);
	const float Adapt = EnemyProfile->AdaptationStrength;

	TArray<TPair<UCombatPlan*, float>> Opts;
	float Total = 0.f;
	for (UCombatPlan* P : Profile->Plans)
	{
		if (!P) continue;
		// Hard rule: never repeat last attempt's plan (when there is a choice).
		if (Prev && Prev->PlanId == P->GetFName() && Profile->Plans.Num() > 1) continue;

		float Fit = 0.f;
		for (const TPair<EOpponentTrait, float>& E : P->ExploitedTraits)
		{
			float Conf = 0.f;
			const float V = ProfileSub->GetTrait(E.Key, &Conf);
			Fit += E.Value * (V - 0.5f) * 2.f * Conf;
		}
		float S = P->Weight * FMath::Clamp(1.f + Adapt * Fit, 0.25f, 3.f);

		int32 N = 0;
		for (const FName& R : Recents) { if (R == P->GetFName()) ++N; }
		S *= FMath::Pow(0.6f, static_cast<float>(N));   // soft recency penalty on top of the hard rule

		Opts.Add({ P, S });
		Total += S;
	}
	if (Opts.Num() == 0) return Profile->Plans[0];

	float Roll = FMath::FRand() * Total;
	for (const TPair<UCombatPlan*, float>& O : Opts)
	{
		Roll -= O.Value;
		if (Roll <= 0.f) return O.Key;
	}
	return Opts.Last().Key;
}

void UEnemyBrain::OnEngagementBegun()
{
	if (!EnemyProfile) return;

	int32 AttemptIdx = 1;
	if (IsAdapting())
	{
		// First brain in the encounter opens the attempt; others join it.
		if (!ProfileSub->IsAttemptActive())
		{
			ProfileSub->BeginAttempt(EnemyProfile->EncounterId, GetActivePlan() ? GetActivePlan()->GetFName() : NAME_None);
		}
		AttemptIdx = ProfileSub->GetAttemptIndex(EnemyProfile->EncounterId);
		UE_LOG(LogCombatBrain, Log, TEXT("%s: attempt #%d"), *GetNameSafe(GetOwner()), AttemptIdx);
	}
	ReportTauntTrigger(AttemptIdx > 1 ? ETauntReason::AttemptRetry : ETauntReason::EncounterIntro, 1.5f);
}

void UEnemyBrain::HandleAttemptEnded(EAttemptResult Result)
{
	if (!IsAdapting()) return;
	ResetEngagement();
	if (Result == EAttemptResult::Lost) ReportTauntTrigger(ETauntReason::PlayerDied, 2.f);
}

void UEnemyBrain::HandleBrainDied(UCombatBrain* Brain)
{
	// Encounter is won when the last ENEMY brain dies (allies/neutrals don't count).
	if (!Brain || !Brain->IsA(UEnemyBrain::StaticClass()) || !IsAdapting()) return;
	if (GetDirector()->CountAlive(UEnemyBrain::StaticClass()) > 0) return;
	if (ProfileSub->IsAttemptActive()) ProfileSub->EndAttempt(EAttemptResult::Won);
}

// =============================================================================================
// Learning hooks
// =============================================================================================

float UEnemyBrain::AdaptPatternScore(const UCombatPattern* P, float Dist, int32 EntryNode, FString& Log) const
{
	if (!IsAdapting()) return 1.f;
	const UPlayerProfileSubsystem* Sub = ProfileSub.Get();
	const float Adapt = EnemyProfile->AdaptationStrength;
	const FName Id = P->GetFName();

	// Playstyle counter fit
	float Fit = 0.f;
	for (const TPair<EOpponentTrait, float>& C : P->Counters)
	{
		float Conf = 0.f;
		const float V = Sub->GetTrait(C.Key, &Conf);
		Fit += C.Value * (V - 0.5f) * 2.f * Conf;
	}
	const float CounterF = FMath::Clamp(1.f + Adapt * Fit, 0.25f, 3.f);

	// Dodge-side coverage (bias is already confidence-scaled)
	const float SideF = FMath::Max(0.25f, 1.f + 0.5f * Adapt * P->CoverSide * Sub->GetDodgeSideBias());

	// Learned effectiveness of this exact pattern vs this player
	float EffF = 1.f;
	if (const FPatternStat* St = Sub->FindPatternStat(UPlayerProfileSubsystem::MakeKey(Profile->GetFName(), Id)))
	{
		const float C = FMath::Clamp(St->Samples / 6.f, 0.f, 1.f);
		EffF = FMath::Lerp(1.f, FMath::Clamp(0.4f + 1.2f * St->Reward, 0.15f, 1.8f), C * Adapt);
	}

	// Variety across attempts: patterns heavily used last attempt are discounted
	const float PrevF = 1.f / (1.f + EnemyProfile->LastAttemptPenalty * Sub->GetPrevAttemptUses(EnemyProfile->EncounterId, Id));

	Log = FString::Printf(TEXT(" | ctr %.2f side %.2f eff %.2f prev %.2f"), CounterF, SideF, EffF, PrevF);
	return CounterF * SideF * EffF * PrevF;
}

float UEnemyBrain::GetAdaptConfidence() const
{
	return IsAdapting() ? ProfileSub->GetOverallConfidence() : 0.f;
}

float UEnemyBrain::GetStrafeBias() const
{
	return IsAdapting() ? ProfileSub->GetDodgeSideBias() : 0.f;   // already confidence-scaled
}

float UEnemyBrain::AdjustPreferredRange(float Range) const
{
	if (!IsAdapting()) return Range;
	float Conf = 0.f;
	const float Kiter = ProfileSub->GetTrait(EOpponentTrait::Kiter, &Conf);
	return Range * FMath::Lerp(1.f, 0.8f, Kiter * Conf);   // vs kiters: crowd them
}

float UEnemyBrain::GetTargetDodgeLead() const
{
	return IsAdapting() ? ProfileSub->GetDodgeLead() : -1.f;
}

void UEnemyBrain::OnPatternStarted(FName PatternId)
{
	if (IsAdapting()) ProfileSub->RecordPatternChosen(Profile->GetFName(), PatternId);
}

void UEnemyBrain::OnPulseResolved(FName PatternId, EPulseOutcome Outcome, float Damage, float DodgeLead)
{
	if (IsAdapting()) ProfileSub->RecordPulse(Profile->GetFName(), PatternId, Outcome, Damage, DodgeLead);

	// Combo streak -> taunt
	if (Outcome == EPulseOutcome::Hit)
	{
		if (++HitStreak >= 3) { ReportTauntTrigger(ETauntReason::LandedCombo); HitStreak = 0; }
	}
	else HitStreak = 0;

	// Predictable dodge side -> taunt
	if (Outcome == EPulseOutcome::Dodged && IsAdapting())
	{
		const int32 Side = ProfileSub->GetLastDodgeSign();
		if (Side != 0 && Side == LastDodgeSide) ++SameSideStreak; else SameSideStreak = 1;
		LastDodgeSide = Side;
		if (SameSideStreak >= 3) { ReportTauntTrigger(ETauntReason::PlayerPredictable); SameSideStreak = 0; }
	}
}

void UEnemyBrain::OnPunishSample(bool bTargetPunished)
{
	if (IsAdapting()) ProfileSub->RecordPunishSample(bTargetPunished);
}

void UEnemyBrain::OnBrainTick(float Dt)
{
	if (!EnemyProfile) return;

	PendingTaunts.RemoveAll([this](const FPendingTaunt& T) { return T.ExpireAt < GetClock(); });
	UpdateAutoTauntTriggers();
	TauntCandidateTimer -= Dt;
	if (TauntCandidateTimer <= 0.f) { TauntCandidateTimer = 0.2f; UpdateTauntCandidate(); }
	UpdateBait(Dt);

	// Only one enemy brain feeds continuous player sampling.
	if (IsAdapting() && HasTarget() && GetDirector() && GetDirector()->GetFirstActive(UEnemyBrain::StaticClass()) == this)
	{
		ProfileSub->SetReferenceEnemy(GetOwner());
		ProfileSub->SampleContinuous(Dt, GetDistanceToTarget());
	}
}

// =============================================================================================
// Taunt system
// =============================================================================================

void UEnemyBrain::ReportTauntTrigger(ETauntReason Reason, float Intensity)
{
	const UEnemyTauntSet* Set = EnemyProfile ? EnemyProfile->Taunts : nullptr;
	if (!Set || IsDead()) return;

	const float Clock = GetClock();
	for (FPendingTaunt& P : PendingTaunts)
	{
		if (P.Reason == Reason)    // already queued: refresh only (no re-roll)
		{
			P.ExpireAt = Clock + Set->TriggerLifetime;
			P.Intensity = FMath::Max(P.Intensity, Intensity);
			return;
		}
	}
	if (Clock < ReasonNextAllowed.FindRef(Reason)) return;
	const float* Chance = Set->ReasonChance.Find(Reason);
	if (Chance && FMath::FRand() > *Chance) { ReasonNextAllowed.Add(Reason, Clock + 5.f); return; }

	PendingTaunts.Add({ Reason, Intensity, Clock + Set->TriggerLifetime });
}

void UEnemyBrain::UpdateAutoTauntTriggers()
{
	if (!HasTarget() || IsTargetDead()) return;

	const bool bHeal = IsTargetHealing();
	if (bHeal && !bWasTargetHealing) ReportTauntTrigger(ETauntReason::PlayerHealing, 1.5f);
	bWasTargetHealing = bHeal;

	if (GetTimeSinceTargetAttackStart() > EnemyProfile->PassiveSeconds) ReportTauntTrigger(ETauntReason::PlayerPassive);
	if (GetTimeSinceAction() > EnemyProfile->StalemateSeconds) ReportTauntTrigger(ETauntReason::Stalemate);
}

void UEnemyBrain::UpdateTauntCandidate()
{
	bTauntReady = false;
	TauntCandidate = INDEX_NONE;

	const UEnemyTauntSet* Set = EnemyProfile ? EnemyProfile->Taunts : nullptr;
	if (!Set || Set->Entries.Num() == 0 || PendingTaunts.Num() == 0) return;

	const float Clock = GetClock();
	if (Clock < TauntGlobalCooldownUntil || bTauntRunning || IsPatternRunning()) return;
	if (HasOwnerTag(UCombatAISettings::Get()->OwnerStaggered) || HasOwnerTag(TAG_State_Taunting)) return;

	TauntTimes.RemoveAll([Clock](float T) { return Clock - T > 60.f; });
	if (TauntTimes.Num() >= Set->MaxPerMinute) return;
	if (IsTargetThreatening()) return;

	const float Dist = HasTarget() ? GetDistanceToTarget() : TNumericLimits<float>::Max();
	float Provokable = 0.5f, ProvokeConf = 0.f;
	if (IsAdapting()) Provokable = ProfileSub->GetTrait(EOpponentTrait::Provokable, &ProvokeConf);

	struct FOpt { int32 Idx; float W; ETauntReason R; };
	TArray<FOpt> Opts;
	float Total = 0.f;
	for (int32 i = 0; i < Set->Entries.Num(); ++i)
	{
		const FTauntEntry& E = Set->Entries[i];
		if (Clock < TauntCooldownUntil.FindRef(E.Id)) continue;
		if (Dist < E.MinPlayerDistance) continue;

		float BestIntensity = 0.f;
		ETauntReason BestReason = ETauntReason::Stalemate;
		for (const FPendingTaunt& P : PendingTaunts)
		{
			if (E.Reasons.Contains(P.Reason) && P.Intensity > BestIntensity) { BestIntensity = P.Intensity; BestReason = P.Reason; }
		}
		if (BestIntensity <= 0.f) continue;

		float W = E.Weight * BestIntensity;
		if (E.bBait) W *= FMath::Lerp(1.f, FMath::Lerp(0.5f, 1.5f, Provokable), ProvokeConf);   // bait works better on provokable players
		if (E.Id == LastTauntId) W *= 0.3f;
		Opts.Add({ i, W, BestReason });
		Total += W;
	}
	if (Opts.Num() == 0 || Total <= 0.f) return;

	float Roll = FMath::FRand() * Total;
	for (const FOpt& O : Opts)
	{
		Roll -= O.W;
		if (Roll <= 0.f || &O == &Opts.Last())
		{
			TauntCandidate = O.Idx;
			TauntCandidateReason = O.R;
			bTauntReady = true;
			return;
		}
	}
}

bool UEnemyBrain::StartTaunt()
{
	const UEnemyTauntSet* Set = EnemyProfile ? EnemyProfile->Taunts : nullptr;
	UAbilitySystemComponent* ASC = GetASC();
	if (!Set || !ASC || !bTauntReady || !Set->Entries.IsValidIndex(TauntCandidate) || !Set->AbilityClass) return false;

	FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromClass(Set->AbilityClass);
	if (!Spec) return false;
	const FGameplayAbilitySpecHandle Handle = Spec->Handle;

	ActiveTaunt = Set->Entries[TauntCandidate];     // GA reads this via GetActiveTaunt()
	ActiveTauntReason = TauntCandidateReason;
	bHasActiveTaunt = true;

	if (!ASC->TryActivateAbility(Handle))
	{
		bHasActiveTaunt = false;
		return false;
	}

	const float Clock = GetClock();
	TauntSpec = Handle;
	bTauntRunning = true;
	bTauntReady = false;
	LastTauntId = ActiveTaunt.Id;
	MarkAction();
	TauntCooldownUntil.Add(ActiveTaunt.Id, Clock + ActiveTaunt.Cooldown);
	TauntGlobalCooldownUntil = Clock + Set->GlobalCooldown;
	TauntTimes.Add(Clock);
	ReasonNextAllowed.Add(ActiveTauntReason, Clock + 20.f);
	PendingTaunts.RemoveAll([this](const FPendingTaunt& P) { return P.Reason == ActiveTauntReason; });

	OnTaunt.Broadcast(ActiveTaunt.Id, ActiveTaunt.Line, ActiveTauntReason);
	return true;
}

EBrainRun UEnemyBrain::TickTaunt(float /*Dt*/)
{
	if (!bTauntRunning) return EBrainRun::Failed;

	if (HasOwnerTag(UCombatAISettings::Get()->OwnerStaggered))
	{
		AbortTaunt();
		return EBrainRun::Failed;
	}

	const FGameplayAbilitySpec* Spec = GetASC()->FindAbilitySpecFromHandle(TauntSpec);
	if (!Spec || !Spec->IsActive())
	{
		OnTauntEnded();
		return EBrainRun::Succeeded;
	}
	return EBrainRun::Running;
}

void UEnemyBrain::AbortTaunt()
{
	if (!bTauntRunning) return;
	if (GetASC() && TauntSpec.IsValid()) GetASC()->CancelAbilityHandle(TauntSpec);
	bTauntRunning = false;
	bHasActiveTaunt = false;
	TauntSpec = FGameplayAbilitySpecHandle();
}

void UEnemyBrain::OnTauntEnded()
{
	bTauntRunning = false;
	TauntSpec = FGameplayAbilitySpecHandle();

	if (bHasActiveTaunt && ActiveTaunt.bBait && HasTarget())
	{
		bBaitWatch = true;
		BaitLeft = ActiveTaunt.BaitWindow;
		BaitStartAttackStamp = GetClock() - GetTimeSinceTargetAttackStart();   // clock time of the target's last attack start
		BaitStartDist = GetDistanceToTarget();
	}
	bHasActiveTaunt = false;
	SetAttackCooldown(0.4f);
}

void UEnemyBrain::UpdateBait(float Dt)
{
	if (!bBaitWatch) return;
	BaitLeft -= Dt;

	const bool bAttacked = (GetClock() - GetTimeSinceTargetAttackStart()) > BaitStartAttackStamp;
	const bool bCharged = (BaitStartDist - GetDistanceToTarget()) > 250.f;
	if (bAttacked || bCharged)
	{
		if (IsAdapting()) ProfileSub->RecordBaitSample(true);
		SetForcedCounter(2.5f);   // Pattern.Counter x3, punish context open, IsTargetVulnerable() true
		bBaitWatch = false;
	}
	else if (BaitLeft <= 0.f)
	{
		if (IsAdapting()) ProfileSub->RecordBaitSample(false);
		bBaitWatch = false;
	}
}

// =============================================================================================
// Debug
// =============================================================================================

FString UEnemyBrain::BuildDebugText() const
{
	FString Out = Super::BuildDebugText();
	Out += FString::Printf(TEXT("adapting:%d taunt:%d pending:%d\n"), IsAdapting(), bTauntRunning, PendingTaunts.Num());
	if (IsAdapting())
	{
		for (EOpponentTrait T : TEnumRange<EOpponentTrait>())
		{
			float C = 0.f;
			const float V = ProfileSub->GetTrait(T, &C);
			Out += FString::Printf(TEXT("%s %.2f(%.0f%%)  "), *UEnum::GetValueAsString(T).RightChop(17), V, C * 100.f);
		}
		Out += TEXT("\n");
	}
	return Out;
}
