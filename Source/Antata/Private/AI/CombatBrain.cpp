#include "AI/CombatBrain.h"
#include "AI/CombatAISettings.h"
#include "AI/CombatAITags.h"
#include "AI/CombatDirectorSubsystem.h"
#include "AI/Ga_CombatCombo.h"
#include "AI/CombatMovesetData.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Combat/AttackSetData.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbility.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY(LogCombatBrain);

static TAutoConsoleVariable<int32> CVarCombatAIDebug(
	TEXT("ai.combat.debug"), 0, TEXT("1 = draw NPC brain debug text above NPCs."));

static bool ASCHasTag(const UAbilitySystemComponent* A, const FGameplayTag& T)
{
	return A && T.IsValid() && A->HasMatchingGameplayTag(T);
}

// =============================================================================================
// Lifecycle
// =============================================================================================

UCombatBrain::UCombatBrain()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCombatBrain::BeginPlay()
{
	Super::BeginPlay();

	UWorld* W = GetWorld();
	ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	Director = W ? W->GetSubsystem<UCombatDirectorSubsystem>() : nullptr;

	if (!ASC.IsValid() || !Profile || !Profile->Moveset || !Director.IsValid())
	{
		UE_LOG(LogCombatBrain, Warning, TEXT("%s: missing ASC / Profile / Moveset / director. Brain disabled."), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}

	Moveset = Profile->Moveset;
	GrantAbilities();
	BindMoveset();

	HitEventHandle = ASC->GenericGameplayEventCallbacks.FindOrAdd(TAG_Event_Attack_Hit)
		.AddUObject(this, &UCombatBrain::HandleHitPulseEvent);
	Director->Register(this);
}

void UCombatBrain::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ASC.IsValid())
	{
		if (FGameplayEventMulticastDelegate* D = ASC->GenericGameplayEventCallbacks.Find(TAG_Event_Attack_Hit))
		{
			D->Remove(HitEventHandle);
		}
		if (AppliedPlanTags.Num() > 0) ASC->RemoveLooseGameplayTags(AppliedPlanTags);
	}
	if (Director.IsValid()) Director->Unregister(this);
	Super::EndPlay(Reason);
}

void UCombatBrain::GrantAbilityIfMissing(TSubclassOf<UGameplayAbility> Class)
{
	if (!Class || !ASC.IsValid() || !GetOwner()->HasAuthority()) return;
	if (ASC->FindAbilitySpecFromClass(Class)) return;
	ASC->GiveAbility(FGameplayAbilitySpec(Class, 1, INDEX_NONE, GetOwner()));
}

void UCombatBrain::GrantAbilities()
{
	if (Moveset) GrantAbilityIfMissing(Moveset->AbilityClass);
}

const TArray<TObjectPtr<UCombatPattern>>& UCombatBrain::GetPatterns() const
{
	static const TArray<TObjectPtr<UCombatPattern>> Empty;
	return Moveset ? Moveset->Patterns : Empty;
}

void UCombatBrain::BindMoveset()
{
	CachedPreferredRange = 0.f;
	if (!Moveset || !ASC.IsValid()) return;

	// Push AttackSet + per-node metadata into the executor instance (single source of truth = the moveset).
	if (Moveset->AbilityClass)
	{
		FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromClass(Moveset->AbilityClass);
		UGa_CombatCombo* Combo = Spec ? Cast<UGa_CombatCombo>(Spec->GetPrimaryInstance()) : nullptr;
		if (Combo) Combo->SetMoveset(Moveset);
		else UE_LOG(LogCombatBrain, Warning, TEXT("%s: %s has no primary instance (must be InstancedPerActor, granted with authority)."),
			*GetNameSafe(GetOwner()), *GetNameSafe(Moveset->AbilityClass));
	}

	// Default spacing = weight-averaged PreferredRange of every pattern's entry move.
	const FGameplayTagContainer NoTags;
	float Sum = 0.f, Weight = 0.f;
	for (const UCombatPattern* P : Moveset->Patterns)
	{
		if (!P) continue;
		const int32 Entry = Moveset->ResolveEntry(P, NoTags);
		if (Entry == INDEX_NONE) continue;
		Sum += Moveset->GetMoveForNode(Entry).PreferredRange * P->BaseWeight;
		Weight += P->BaseWeight;
	}
	CachedPreferredRange = Weight > 0.f ? Sum / Weight : 0.f;
}

void UCombatBrain::SetMoveset(UCombatMovesetData* NewMoveset)
{
	if (!NewMoveset || NewMoveset == Moveset) return;
	AbortPattern();
	Moveset = NewMoveset;
	PendingChoice = FPatternChoice();
	CooldownUntil.Reset();
	Recent.Reset();
	OpeningIndex = 0;
	if (ASC.IsValid()) { GrantAbilities(); BindMoveset(); }   // before BeginPlay finishes, BeginPlay does this itself
}

bool UCombatBrain::HasOwnerTag(const FGameplayTag& Tag) const
{
	return ASCHasTag(ASC.Get(), Tag);
}

UAbilitySystemComponent* UCombatBrain::GetTargetASC() const
{
	if (!TargetASCCache.IsValid() && Target.IsValid())
	{
		TargetASCCache = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target.Get());
	}
	return TargetASCCache.Get();
}

// =============================================================================================
// Tick
// =============================================================================================

void UCombatBrain::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, TickType, Fn);
	if (!ASC.IsValid() || !Profile) return;

	Clock += Dt;

	CheckDeath();
	if (bDead) return;

	UpdateTargetObservation();
	if (!bEngaged && HasTarget() && !IsTargetDead()) BeginEngagement();

	ResolvePulses();
	UpdatePunishWatches(Dt);

	// Strafe direction: weighted by the adaptive bias (0 for plain NPCs = coin flip).
	if (Clock >= StrafeFlipAt)
	{
		StrafeSign = (FMath::FRand() < 0.5f + 0.35f * GetStrafeBias()) ? 1.f : -1.f;
		StrafeFlipAt = Clock + FMath::RandRange(2.f, 4.f);
	}

	// Attack token (per target; refreshes lease while attacking).
	if (HasTarget() && !IsTargetDead())
	{
		if (RunState != EPatternRunState::Idle || ReadyToAttack())
		{
			Director->TryAcquireToken(this);
		}
		else if (!IsBusy() && Director->HasToken(this))
		{
			Director->ReleaseToken(this);   // e.g. entered recovery without releasing
		}
	}

	OnBrainTick(Dt);

	if (CVarCombatAIDebug.GetValueOnGameThread() > 0 && GetWorld())
	{
		DrawDebugString(GetWorld(), GetOwner()->GetActorLocation() + FVector(0, 0, 180.f), BuildDebugText(), nullptr, FColor::White, 0.f, true);
	}
}

void UCombatBrain::CheckDeath()
{
	if (bDead || !HasOwnerTag(UCombatAISettings::Get()->OwnerDead)) return;
	bDead = true;
	AbortPattern();
	OnDeath();
	if (Director.IsValid()) Director->NotifyBrainDied(this);
	OnDied.Broadcast(this);
}

void UCombatBrain::UpdateTargetObservation()
{
	const UCombatAISettings* S = UCombatAISettings::Get();
	const UAbilitySystemComponent* T = GetTargetASC();

	const bool bAttacking = ASCHasTag(T, S->TargetAttacking);
	if (bAttacking && !bTargetAttacking) TargetAttackStart = Clock;
	if (!bAttacking && bTargetAttacking) TargetAttackEnd = Clock;
	bTargetAttacking = bAttacking;
	bTargetHealing = ASCHasTag(T, S->TargetHealing);
}

// =============================================================================================
// Target / engagement / plan
// =============================================================================================

void UCombatBrain::SetTarget(AActor* NewTarget)
{
	if (Target.Get() == NewTarget) return;
	AActor* Old = Target.Get();
	// Plan tags, pattern history, and the attack token belong to one engagement.
	// Tear them down before a different target can begin a fresh engagement.
	ResetEngagement();
	AbortPattern();
	if (Director.IsValid()) Director->ReleaseToken(this);
	Target = NewTarget;
	TargetASCCache.Reset();
	bTargetAttacking = false;
	bTargetHealing = false;
	TargetAttackEnd = -1.f;
	PendingPulses.Reset();
	PunishWatches.Reset();

	OnTargetChanged(NewTarget, Old);
	// BeginEngagement runs from Tick once a live target exists.
}

void UCombatBrain::BeginEngagement()
{
	bEngaged = true;

	if (AppliedPlanTags.Num() > 0) { ASC->RemoveLooseGameplayTags(AppliedPlanTags); AppliedPlanTags.Reset(); }
	ActivePlan = SelectPlan();
	OpeningIndex = 0;
	Recent.Reset();
	CooldownUntil.Reset();
	LastActionClock = Clock;
	TargetAttackStart = Clock;   // baseline for GetTimeSinceTargetAttackStart / punish checks
	TargetAttackEnd = -1.f;

	if (ActivePlan && !ActivePlan->GrantedTags.IsEmpty())
	{
		AppliedPlanTags = ActivePlan->GrantedTags;
		ASC->AddLooseGameplayTags(AppliedPlanTags);
	}

	UE_LOG(LogCombatBrain, Log, TEXT("%s: engagement begun, plan=%s"), *GetNameSafe(GetOwner()), *GetNameSafe(ActivePlan));
	OnEngagementBegun();
}

void UCombatBrain::ResetEngagement()
{
	if (!bEngaged) return;
	bEngaged = false;
	AbortPattern();
	PendingPulses.Reset();
	PunishWatches.Reset();
	if (AppliedPlanTags.Num() > 0 && ASC.IsValid()) ASC->RemoveLooseGameplayTags(AppliedPlanTags);
	AppliedPlanTags.Reset();
	ActivePlan = nullptr;
	OnEngagementEnded();
}

UCombatPlan* UCombatBrain::SelectPlan() const
{
	if (!Profile || Profile->Plans.Num() == 0) return nullptr;

	float Total = 0.f;
	for (const UCombatPlan* P : Profile->Plans) { if (P) Total += FMath::Max(P->Weight, 0.f); }

	UCombatPlan* Last = nullptr;
	float Roll = FMath::FRand() * Total;
	for (UCombatPlan* P : Profile->Plans)
	{
		if (!P) continue;
		Last = P;
		Roll -= FMath::Max(P->Weight, 0.f);
		if (Roll <= 0.f) return P;
	}
	return Last;
}

// =============================================================================================
// Context queries
// =============================================================================================

bool UCombatBrain::IsTargetDead() const
{
	return ASCHasTag(GetTargetASC(), UCombatAISettings::Get()->TargetDead);
}

float UCombatBrain::GetDistanceToTarget() const
{
	return Target.IsValid() ? FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetActorLocation()) : TNumericLimits<float>::Max();
}

bool UCombatBrain::IsTargetThreatening() const
{
	return bTargetAttacking && GetDistanceToTarget() < 450.f;
}

bool UCombatBrain::IsTargetVulnerable() const
{
	if (Clock < ForcedCounterUntil) return true;              // counter window (e.g. bait taken)
	if (bTargetHealing) return true;
	if (bTargetAttacking || TargetAttackEnd < 0.f) return false;
	const float SinceEnd = Clock - TargetAttackEnd;
	return SinceEnd >= 0.08f && SinceEnd <= 0.6f;             // recovering from its own swing
}

bool UCombatBrain::HasToken() const
{
	return Director.IsValid() && Director->HasToken(this);
}

bool UCombatBrain::ReadyToAttack() const
{
	const UCombatAISettings* S = UCombatAISettings::Get();
	return !bDead && RunState == EPatternRunState::Idle && !IsBusy()
		&& Clock >= NextAttackAllowedAt && !HasOwnerTag(S->OwnerStaggered);
}

bool UCombatBrain::HasAttackablePattern(bool bPunish) const
{
	if (!Profile || !Target.IsValid() || !ASC.IsValid()) return false;
	const float Dist = GetDistanceToTarget();
	FGameplayTagContainer Owned;
	ASC->GetOwnedGameplayTags(Owned);
	for (UCombatPattern* P : GetPatterns())
	{
		if (P && PassesGates(P, Dist, bPunish, Owned)) return true;
	}
	return false;
}

float UCombatBrain::GetPreferredRange() const
{
	const float R = (ActivePlan && ActivePlan->PreferredRange > 0.f) ? ActivePlan->PreferredRange
		: (CachedPreferredRange > 0.f ? CachedPreferredRange : (Profile ? Profile->DefaultRange : 250.f));
	return AdjustPreferredRange(R);
}

// =============================================================================================
// Pattern selection
// =============================================================================================

bool UCombatBrain::PassesGates(UCombatPattern* P, float Dist, bool bPunishContext, const FGameplayTagContainer& Owned, int32* OutEntry) const
{
	if (!Moveset) return false;
	if (Clock < CooldownUntil.FindRef(P->GetFName())) return false;

	// Range comes from the entry node's move spec (data), resolved exactly like the GA will resolve it.
	const int32 Entry = Moveset->ResolveEntry(P, Owned);
	if (Entry == INDEX_NONE) return false;
	const FCombatMoveSpec& Move = Moveset->GetMoveForNode(Entry);
	if (Dist < Move.MinRange || Dist > Move.MaxRange) return false;

	if (!P->OwnerRequirements.IsEmpty() && !P->OwnerRequirements.RequirementsMet(Owned)) return false;
	if (P->PatternTags.HasTag(TAG_Pattern_Punish) && !bPunishContext && Clock >= ForcedCounterUntil) return false;

	if (OutEntry) *OutEntry = Entry;
	return true;
}

float UCombatBrain::ScorePattern(UCombatPattern* P, bool bPunishContext, float Dist, int32 EntryNode, FString& Log) const
{
	const FName Id = P->GetFName();

	// Hard variety rule: no more than N in a row.
	int32 Streak = 0;
	for (int32 i = Recent.Num() - 1; i >= 0 && Recent[i] == Id; --i) ++Streak;
	if (Streak >= Profile->MaxConsecutiveSamePattern) { Log = TEXT("blocked: streak"); return 0.f; }

	// Plan bias
	float PlanF = 1.f;
	if (ActivePlan)
	{
		if (const float* B = ActivePlan->PatternBias.Find(P)) PlanF *= *B;
		if (!ActivePlan->FavoredTags.IsEmpty() && P->PatternTags.HasAny(ActivePlan->FavoredTags)) PlanF *= ActivePlan->FavoredTagBonus;
	}

	// Range fit: prefer moves whose authored PreferredRange matches the current distance.
	const FCombatMoveSpec& EntryMove = Moveset->GetMoveForNode(EntryNode);
	const float Span = FMath::Max(EntryMove.MaxRange - EntryMove.MinRange, 50.f);
	const float RangeF = FMath::Lerp(0.6f, 1.f, 1.f - FMath::Clamp(FMath::Abs(Dist - EntryMove.PreferredRange) / Span, 0.f, 1.f));

	// Variety within this engagement
	float NovF = 1.f;
	if (Streak > 0) NovF *= 0.3f;
	else if (Recent.Contains(Id)) NovF *= 0.7f;

	// Context boosts
	float CtxF = 1.f;
	if (Clock < ForcedCounterUntil && P->PatternTags.HasTag(TAG_Pattern_Counter)) CtxF *= 3.f;
	if (bPunishContext && P->PatternTags.HasTag(TAG_Pattern_Punish)) CtxF *= 3.f;

	// Subclass hook (learning, personality...)
	FString AdaptLog;
	const float AdaptF = AdaptPatternScore(P, Dist, EntryNode, AdaptLog);

	const float Score = P->BaseWeight * PlanF * RangeF * NovF * CtxF * AdaptF;
	Log = FString::Printf(TEXT("%-22s %.2f  [base %.1f plan %.2f rng %.2f nov %.2f ctx %.1f adapt %.2f%s]"),
		*Id.ToString(), Score, P->BaseWeight, PlanF, RangeF, NovF, CtxF, AdaptF, *AdaptLog);
	return Score;
}

void UCombatBrain::FillChoice(UCombatPattern* P, float Score)
{
	PendingChoice = FPatternChoice();
	PendingChoice.Pattern = P;
	PendingChoice.Score = Score;

	const int32 MinS = FMath::Max(1, P->MinSteps);
	const int32 MaxS = FMath::Max(MinS, P->MaxSteps);
	int32 Steps = FMath::RandRange(MinS, MaxS);
	if (ActivePlan) Steps = FMath::Clamp(FMath::RoundToInt(Steps * ActivePlan->AggressionMult), MinS, MaxS);
	PendingChoice.Steps = Steps;

	PendingChoice.StartDelay = P->StartDelay.Y > 0.0
		? FMath::RandRange(static_cast<float>(P->StartDelay.X), static_cast<float>(P->StartDelay.Y)) : 0.f;
}

bool UCombatBrain::ChoosePattern(bool bPunishContext)
{
	PendingChoice = FPatternChoice();
	LastScoreLog.Reset();
	if (!Profile || !Target.IsValid()) return false;

	const float Dist = GetDistanceToTarget();
	FGameplayTagContainer Owned;
	ASC->GetOwnedGameplayTags(Owned);

	// 1) Scripted opener of the current plan
	if (ActivePlan && ActivePlan->OpeningScript.IsValidIndex(OpeningIndex) && !bPunishContext)
	{
		UCombatPattern* P = ActivePlan->OpeningScript[OpeningIndex];
		if (P && PassesGates(P, Dist, false, Owned))
		{
			++OpeningIndex;
			FillChoice(P, 999.f);
			LastScoreLog.Add(FString::Printf(TEXT("OPENER %s"), *P->GetName()));
			return true;
		}
	}

	// 2) Utility scoring
	struct FCand { UCombatPattern* P; float Score; };
	TArray<FCand> Cands;
	for (UCombatPattern* P : GetPatterns())
	{
		int32 Entry = INDEX_NONE;
		if (!P || !PassesGates(P, Dist, bPunishContext, Owned, &Entry)) continue;
		FString Log;
		const float S = ScorePattern(P, bPunishContext, Dist, Entry, Log);
		LastScoreLog.Add(Log);
		if (S > 0.f) Cands.Add({ P, S });
	}
	if (Cands.Num() == 0) return false;

	const float Conf = FMath::Clamp(GetAdaptConfidence(), 0.f, 1.f);
	const float Eps = Profile->ExplorationRate * (1.f - Conf);

	if (FMath::FRand() < Eps)
	{
		// Exploration: uniform among legal candidates.
		const FCand& C = Cands[FMath::RandRange(0, Cands.Num() - 1)];
		FillChoice(C.P, C.Score);
		LastScoreLog.Add(TEXT("(explore)"));
		return true;
	}

	// Exploitation: weighted pick, sharper as confidence grows.
	const float Temp = FMath::Lerp(1.f, Profile->MinTemperature, Conf);
	TArray<float> W;
	float Total = 0.f;
for (const FCand& C : Cands)
	{
		const float w = FMath::Pow(C.Score, 1.f / FMath::Max(Temp, 0.1f));
		W.Add(w);
		Total += w;
	}
	float Roll = FMath::FRand() * Total;
	for (int32 i = 0; i < Cands.Num(); ++i)
	{
		Roll -= W[i];
		if (Roll <= 0.f || i == Cands.Num() - 1)
		{
			FillChoice(Cands[i].P, Cands[i].Score);
			return true;
		}
	}
	return false;
}

float UCombatBrain::RollRecoveryTime() const
{
	if (!Profile) return 1.f;
	// authored Recovery of the last node + profile jitter, scaled by plan tempo
	float T = LastRecovery + FMath::RandRange(static_cast<float>(Profile->RecoveryTime.X), static_cast<float>(Profile->RecoveryTime.Y));
	if (ActivePlan) T *= ActivePlan->TempoMult;
	return FMath::Max(0.f, T);
}

void UCombatBrain::SetAttackCooldown(float Seconds)
{
	NextAttackAllowedAt = FMath::Max(NextAttackAllowedAt, Clock + Seconds);
}

// =============================================================================================
// Pattern execution (drives the combo GA)
// =============================================================================================

void UCombatBrain::BeginPatternRun()
{
	ActiveChoice = PendingChoice;
	RunState = EPatternRunState::Delay;
	DelayLeft = ActiveChoice.StartDelay;
	PendingPulses.Reset();
}

bool UCombatBrain::StartPattern()
{
	UCombatPattern* P = ActiveChoice.Pattern;
	if (!P || !Moveset || !Moveset->AbilityClass) return false;

	FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromClass(Moveset->AbilityClass);
	if (!Spec) return false;
	const FGameplayAbilitySpecHandle Handle = Spec->Handle;   // spec ptr can dangle after activation

	if (P->EntryTags.Num() > 0) ASC->AddLooseGameplayTags(P->EntryTags);
	AppliedBranchTags = P->BranchTags;
	if (AppliedBranchTags.Num() > 0) ASC->AddLooseGameplayTags(AppliedBranchTags);

	const bool bOk = ASC->TryActivateAbility(Handle);
	if (P->EntryTags.Num() > 0) ASC->RemoveLooseGameplayTags(P->EntryTags);   // entry is chosen at activation only
	if (!bOk) { ClearBranchTags(); return false; }

	FGameplayAbilitySpec* Active = ASC->FindAbilitySpecFromHandle(Handle);
	ActiveCombo = Active ? Cast<UGa_CombatCombo>(Active->GetPrimaryInstance()) : nullptr;
	if (!ActiveCombo.IsValid())
	{
		UE_LOG(LogCombatBrain, Warning, TEXT("%s is not an InstancedPerActor UGa_CombatCombo."), *GetNameSafe(Moveset->AbilityClass));
		ASC->CancelAbilityHandle(Handle);
		ClearBranchTags();
		return false;
	}

	ActiveSpec = Handle;
	StepsLeft = ActiveChoice.Steps - 1;
	LastNode = ActiveCombo->GetNodeIndex();
	LastAdvancedFromNode = INDEX_NONE;
	AdvanceLockout = 0.f;
	TimeSinceAdvance = 0.f;
	RunState = EPatternRunState::Running;

	const FName Id = P->GetFName();
	Recent.Add(Id);
	if (Recent.Num() > 4) Recent.RemoveAt(0);
	CooldownUntil.Add(Id, Clock + P->Cooldown);
	OnPatternStarted(Id);
	OnPatternChosen.Broadcast(Id);
	return true;
}

EBrainRun UCombatBrain::TickPattern(float Dt)
{
	if (RunState == EPatternRunState::Idle) return EBrainRun::Failed;
	if (Director.IsValid()) Director->TryAcquireToken(this);   // lease refresh

	const UCombatAISettings* S = UCombatAISettings::Get();
	if (HasOwnerTag(S->OwnerStaggered) || bDead)
	{
		AbortPattern();
		return EBrainRun::Failed;
	}

	if (RunState == EPatternRunState::Delay)
	{
		DelayLeft -= Dt;
		if (DelayLeft > 0.f) return EBrainRun::Running;
		if (!StartPattern()) { FinishRun(); return EBrainRun::Failed; }
		return EBrainRun::Running;
	}

	// Running
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(ActiveSpec);
	if (!Spec || !Spec->IsActive())
	{
		FinishRun();
		return EBrainRun::Succeeded;
	}

	AdvanceLockout -= Dt;
	TimeSinceAdvance += Dt;
	if (ActiveCombo.IsValid()) LastNode = ActiveCombo->GetNodeIndex();

	if (StepsLeft > 0 && AdvanceLockout <= 0.f && ActiveCombo.IsValid() && ASC->HasMatchingGameplayTag(TAG_State_Attack_Cancelable))
	{
		const int32 Node = ActiveCombo->GetNodeIndex();
		// Window of the NEW node is open if the node changed since our last press (or we waited long enough).
		if (Node != LastAdvancedFromNode || TimeSinceAdvance > 0.8f)
		{
			// Chain discipline, driven by data: look at the node the graph WOULD enter next.
			FGameplayTagContainer Owned;
			ASC->GetOwnedGameplayTags(Owned);
			const int32 Next = Moveset->AttackSet ? Moveset->AttackSet->FindNext(Node, Owned) : INDEX_NONE;

			if (LastOutcome == EPulseOutcome::Parried)
			{
				StepsLeft = 0;   // don't keep swinging into a parry
			}
			else if (Next == INDEX_NONE)
			{
				StepsLeft = 0;   // graph ends here
			}
			else if (GetDistanceToTarget() > Moveset->GetMoveForNode(Next).MaxRange + 100.f)
			{
				StepsLeft = 0;   // target escaped the next node's reach
			}
			else
			{
				LastAdvancedFromNode = Node;
				ActiveCombo->AdvanceFromAI();
				--StepsLeft;
				AdvanceLockout = 0.15f;
				TimeSinceAdvance = 0.f;
			}
		}
	}
	return EBrainRun::Running;
}

void UCombatBrain::AbortPattern()
{
	if (RunState == EPatternRunState::Idle) return;
	if (ASC.IsValid() && ActiveSpec.IsValid()) ASC->CancelAbilityHandle(ActiveSpec);
	FinishRun();
}

void UCombatBrain::FinishRun()
{
	LastRecovery = (Moveset && LastNode != INDEX_NONE) ? Moveset->GetMoveForNode(LastNode).Recovery : 0.f;
	LastNode = INDEX_NONE;
	ClearBranchTags();
	RunState = EPatternRunState::Idle;
	ActiveCombo.Reset();
	ActiveSpec = FGameplayAbilitySpecHandle();
	NextAttackAllowedAt = FMath::Max(NextAttackAllowedAt, Clock + 0.25f);
	LastActionClock = Clock;
	if (Director.IsValid()) Director->ReleaseToken(this);
}

void UCombatBrain::ClearBranchTags()
{
	if (AppliedBranchTags.Num() > 0 && ASC.IsValid()) ASC->RemoveLooseGameplayTags(AppliedBranchTags);
	AppliedBranchTags.Reset();
}

// =============================================================================================
// Outcome observation
// =============================================================================================

void UCombatBrain::NotifyHitLanded(float Damage)
{
	if (FMath::Abs(LastLandedClock - Clock) < KINDA_SMALL_NUMBER) LastLandedDamage += Damage;
	else { LastLandedClock = Clock; LastLandedDamage = Damage; }
}

void UCombatBrain::HandleHitPulseEvent(const FGameplayEventData* /*Payload*/)
{
	if (RunState != EPatternRunState::Running) return;

	const UCombatAISettings* S = UCombatAISettings::Get();
	FPulseSnapshot Snap;
	Snap.Time = Clock;
	Snap.Pattern = ActiveChoice.Pattern ? ActiveChoice.Pattern->GetFName() : NAME_None;
	if (const UAbilitySystemComponent* T = GetTargetASC())
	{
		Snap.bParry = ASCHasTag(T, S->TargetParrying);
		Snap.bBlock = ASCHasTag(T, S->TargetBlocking);
		Snap.bDodge = ASCHasTag(T, S->TargetDodging);
	}
	Snap.DodgeLead = GetTargetDodgeLead();
	PendingPulses.Add(Snap);
}

void UCombatBrain::ResolvePulses()
{
	if (PendingPulses.Num() == 0) return;
	TArray<FPulseSnapshot> Ready;
	// Resolve one tick later so OnHitTarget (same frame, order not guaranteed) has been seen.
	PendingPulses.RemoveAll([this, &Ready](const FPulseSnapshot& P)
	{
		if (P.Time < Clock) { Ready.Add(P); return true; }
		return false;
	});
	for (const FPulseSnapshot& P : Ready) ResolvePulse(P);
}

void UCombatBrain::ResolvePulse(const FPulseSnapshot& S)
{
	const bool bLanded = FMath::Abs(LastLandedClock - S.Time) < 0.05f;

	EPulseOutcome O;
	if (S.bParry)       O = EPulseOutcome::Parried;
	else if (S.bBlock)  O = EPulseOutcome::Blocked;
	else if (bLanded)   O = EPulseOutcome::Hit;
	else if (S.bDodge)  O = EPulseOutcome::Dodged;
	else                O = EPulseOutcome::Whiff;

	const float Dmg = (bLanded && (O == EPulseOutcome::Hit || O == EPulseOutcome::Blocked)) ? LastLandedDamage : 0.f;
	LastOutcome = O;
	LastActionClock = Clock;

	// Did we whiff into a punish? Watch the target's response.
	if (O != EPulseOutcome::Hit && O != EPulseOutcome::Blocked) PunishWatches.Add({ Clock, 0.f });

	OnPulseResolved(S.Pattern, O, Dmg, S.DodgeLead);
}

void UCombatBrain::UpdatePunishWatches(float Dt)
{
	if (PunishWatches.Num() == 0) return;
	const float Window = UCombatAISettings::Get()->PunishWindow;
	for (int32 i = PunishWatches.Num() - 1; i >= 0; --i)
	{
		PunishWatches[i].Age += Dt;
		if (PunishWatches[i].Age < Window) continue;
		const bool bPunished = TargetAttackStart >= PunishWatches[i].StartClock;
		PunishWatches.RemoveAt(i);
		OnPunishSample(bPunished);
	}
}

// =============================================================================================
// Debug
// =============================================================================================

FString UCombatBrain::BuildDebugText() const
{
	FString Out = FString::Printf(TEXT("Plan: %s | token:%d run:%d busy:%d\n"),
		*GetNameSafe(ActivePlan), HasToken(), static_cast<int32>(RunState), IsBusy());
	for (int32 i = 0; i < LastScoreLog.Num() && i < 6; ++i) Out += LastScoreLog[i] + TEXT("\n");
	return Out;
}
