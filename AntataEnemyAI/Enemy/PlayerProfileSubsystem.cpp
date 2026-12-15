#include "Enemy/PlayerProfileSubsystem.h"
#include "Enemy/EnemyAISettings.h"
#include "AI/CombatAISettings.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

// ---------------------------------------------------------------------------------------------
// Lifecycle / persistence
// ---------------------------------------------------------------------------------------------

void UPlayerProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Load();
}

void UPlayerProfileSubsystem::Deinitialize()
{
	DetachFromPlayer();
	Save();
	Super::Deinitialize();
}

double UPlayerProfileSubsystem::GetNow() const
{
	const UGameInstance* GI = GetGameInstance();
	const UWorld* W = GI ? GI->GetWorld() : nullptr;
	return W ? W->GetTimeSeconds() : 0.0;
}

void UPlayerProfileSubsystem::Save()
{
	UAntataPlayerProfileSave* Obj = Cast<UAntataPlayerProfileSave>(
		UGameplayStatics::CreateSaveGameObject(UAntataPlayerProfileSave::StaticClass()));
	if (!Obj) return;
	Obj->Profile = Profile;
	UGameplayStatics::SaveGameToSlot(Obj, UEnemyAISettings::Get()->SaveSlot, 0);
}

void UPlayerProfileSubsystem::Load()
{
	const FString& Slot = UEnemyAISettings::Get()->SaveSlot;
	if (!UGameplayStatics::DoesSaveGameExist(Slot, 0)) return;
	if (const UAntataPlayerProfileSave* Obj = Cast<UAntataPlayerProfileSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0)))
	{
		Profile = Obj->Profile;
	}
}

void UPlayerProfileSubsystem::ResetProfile()
{
	Profile = FPlayerProfile();
	bAttemptActive = false;
	Save();
}

// ---------------------------------------------------------------------------------------------
// Attempts
// ---------------------------------------------------------------------------------------------

void UPlayerProfileSubsystem::BeginAttempt(FName EncounterId, FName PlanId)
{
	if (bAttemptActive) EndAttempt(EAttemptResult::Abandoned);

	FEncounterHistory& H = Profile.Encounters.FindOrAdd(EncounterId);
	Current = FAttemptRecord();
	Current.Index = ++H.Total;
	Current.PlanId = PlanId;
	Current.Result = EAttemptResult::InProgress;
	CurrentEncounter = EncounterId;
	bAttemptActive = true;
	AttemptStart = GetNow();
	LastAttackStart = AttemptStart;   // passive-detection baseline
	HealsThisAttempt = 0;
	SampleAccum = 0.f;
}

void UPlayerProfileSubsystem::EndAttempt(EAttemptResult Result)
{
	if (!bAttemptActive) return;
	bAttemptActive = false;

	Current.Result = Result;
	Current.Duration = static_cast<float>(GetNow() - AttemptStart);

	if (Result != EAttemptResult::Abandoned && Current.Duration > 10.f)
	{
		const float HealsPerMin = HealsThisAttempt / (Current.Duration / 60.f);
		SampleTrait(EOpponentTrait::Healer, FMath::Clamp(HealsPerMin / 3.f, 0.f, 1.f), 1.5f);
	}

	FEncounterHistory& H = Profile.Encounters.FindOrAdd(CurrentEncounter);
	H.Finished.Add(Current);
	const int32 Max = UEnemyAISettings::Get()->MaxAttemptHistory;
	while (H.Finished.Num() > Max) H.Finished.RemoveAt(0);

	Save();
	OnAttemptEnded.Broadcast(Result);
}

int32 UPlayerProfileSubsystem::GetAttemptIndex(FName EncounterId) const
{
	if (bAttemptActive && CurrentEncounter == EncounterId) return Current.Index;
	const FEncounterHistory* H = Profile.Encounters.Find(EncounterId);
	return H ? H->Total + 1 : 1;
}

const FAttemptRecord* UPlayerProfileSubsystem::GetPreviousAttempt(FName EncounterId) const
{
	const FEncounterHistory* H = Profile.Encounters.Find(EncounterId);
	return (H && H->Finished.Num() > 0) ? &H->Finished.Last() : nullptr;
}

TArray<FName> UPlayerProfileSubsystem::GetRecentPlanIds(FName EncounterId, int32 Num) const
{
	TArray<FName> Out;
	if (const FEncounterHistory* H = Profile.Encounters.Find(EncounterId))
	{
		for (int32 i = H->Finished.Num() - 1; i >= 0 && Out.Num() < Num; --i)
		{
			Out.Add(H->Finished[i].PlanId);
		}
	}
	return Out;
}

int32 UPlayerProfileSubsystem::GetPrevAttemptUses(FName EncounterId, FName PatternId) const
{
	const FAttemptRecord* Prev = GetPreviousAttempt(EncounterId);
	return Prev ? Prev->PatternUses.FindRef(PatternId) : 0;
}

// ---------------------------------------------------------------------------------------------
// Player observation (tag events on the player's ASC)
// ---------------------------------------------------------------------------------------------

void UPlayerProfileSubsystem::AttachToPlayer(AActor* PlayerActor)
{
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerActor);
	if (!ASC || ASC == PlayerASC.Get()) return;

	DetachFromPlayer();
	PlayerASC = ASC;
	bPlayerAttacking = false;
	bPlayerHealing = false;
	LastDodgeStart = -100.0;

	const UCombatAISettings* S = UCombatAISettings::Get();
	const FGameplayTag Tags[] = { S->TargetDodging, S->TargetAttacking, S->TargetHealing, S->TargetDead };
	for (const FGameplayTag& T : Tags)
	{
		if (!T.IsValid() || TagHandles.Contains(T)) continue;
		TagHandles.Add(T, ASC->RegisterGameplayTagEvent(T, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UPlayerProfileSubsystem::OnPlayerTagChanged));
	}
}

void UPlayerProfileSubsystem::DetachFromPlayer()
{
	if (UAbilitySystemComponent* ASC = PlayerASC.Get())
	{
		for (const TPair<FGameplayTag, FDelegateHandle>& P : TagHandles)
		{
			ASC->RegisterGameplayTagEvent(P.Key, EGameplayTagEventType::NewOrRemoved).Remove(P.Value);
		}
	}
	TagHandles.Reset();
	PlayerASC.Reset();
}

void UPlayerProfileSubsystem::OnPlayerTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	const UCombatAISettings* S = UCombatAISettings::Get();
	const bool bOn = NewCount > 0;

	if (Tag == S->TargetDodging)
	{
		if (bOn) OnDodgeStarted();
	}
	else if (Tag == S->TargetAttacking)
	{
		bPlayerAttacking = bOn;
		if (bOn) LastAttackStart = GetNow(); else LastAttackEnd = GetNow();
	}
	else if (Tag == S->TargetHealing)
	{
		bPlayerHealing = bOn;
		if (bOn && bAttemptActive) ++HealsThisAttempt;
	}
	else if (Tag == S->TargetDead)
	{
		if (bOn && bAttemptActive) EndAttempt(EAttemptResult::Lost);
	}
}

void UPlayerProfileSubsystem::OnDodgeStarted()
{
	LastDodgeStart = GetNow();
	LastDodgeSign = 0;

	const AActor* Player = PlayerASC.IsValid() ? PlayerASC->GetAvatarActor() : nullptr;
	const AActor* Enemy = ReferenceEnemy.Get();
	if (!Player || !Enemy) return;

	const FVector Vel = Player->GetVelocity();
	if (Vel.SizeSquared2D() < FMath::Square(100.f)) return;

	const FVector Dir = Vel.GetSafeNormal2D();
	const FVector ToEnemy = (Enemy->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToEnemy);   // player's right while facing the enemy
	const float Lateral = FVector::DotProduct(Dir, Right);
	const float Back = FVector::DotProduct(Dir, -ToEnemy);

	++Profile.DodgeSideSamples;
	const float A = FMath::Max(UEnemyAISettings::Get()->TraitAlpha, 1.f / Profile.DodgeSideSamples);
	if (FMath::Abs(Lateral) > 0.3f)
	{
		LastDodgeSign = Lateral > 0.f ? 1 : -1;
		Profile.DodgeSideBias = FMath::Lerp(Profile.DodgeSideBias, static_cast<float>(LastDodgeSign), A);
	}
	Profile.DodgeBackRate = FMath::Lerp(Profile.DodgeBackRate, Back > 0.5f ? 1.f : 0.f, A);
}

float UPlayerProfileSubsystem::GetDodgeLead() const
{
	const double Lead = GetNow() - LastDodgeStart;
	return (Lead >= 0.0 && Lead < 1.2) ? static_cast<float>(Lead) : -1.f;
}

float UPlayerProfileSubsystem::GetTimeSincePlayerAttackEnd() const
{
	if (bPlayerAttacking || LastAttackEnd < 0.0) return 999.f;
	return static_cast<float>(GetNow() - LastAttackEnd);
}

// ---------------------------------------------------------------------------------------------
// Learning
// ---------------------------------------------------------------------------------------------

void UPlayerProfileSubsystem::SampleTrait(EOpponentTrait Trait, float Value, float AlphaMul)
{
	FTraitStat& S = Profile.Traits.FindOrAdd(Trait);
	++S.Samples;
	// Warm-up: plain running average until 1/N drops below the EMA rate.
	const float A = FMath::Clamp(FMath::Max(UEnemyAISettings::Get()->TraitAlpha * AlphaMul, 1.f / S.Samples), 0.f, 1.f);
	S.Value = FMath::Lerp(S.Value, Value, A);
}

FName UPlayerProfileSubsystem::MakeKey(FName ProfileId, FName PatternId)
{
	return FName(*FString::Printf(TEXT("%s.%s"), *ProfileId.ToString(), *PatternId.ToString()));
}

void UPlayerProfileSubsystem::RecordPatternChosen(FName ProfileId, FName PatternId)
{
	Profile.PatternStats.FindOrAdd(MakeKey(ProfileId, PatternId)).Uses++;
	if (bAttemptActive)
	{
		Current.PatternUses.FindOrAdd(PatternId)++;
		if (Current.Opening.Num() < 8) Current.Opening.Add(PatternId);
	}
}

void UPlayerProfileSubsystem::RecordPulse(FName ProfileId, FName PatternId, EPulseOutcome Outcome, float Damage, float DodgeLead)
{
	const UEnemyAISettings* S = UEnemyAISettings::Get();

	SampleTrait(EOpponentTrait::Dodger, Outcome == EPulseOutcome::Dodged ? 1.f : 0.f);
	SampleTrait(EOpponentTrait::Parrier, Outcome == EPulseOutcome::Parried ? 1.f : 0.f);
	SampleTrait(EOpponentTrait::Blocker, Outcome == EPulseOutcome::Blocked ? 1.f : 0.f);
	if (DodgeLead >= 0.f)
	{
		SampleTrait(EOpponentTrait::EarlyDodger, DodgeLead > S->EarlyDodgeSeconds ? 1.f : 0.f);
	}

	FPatternStat& P = Profile.PatternStats.FindOrAdd(MakeKey(ProfileId, PatternId));
	++P.Samples;
	float Reward = 0.f;
	switch (Outcome)
	{
	case EPulseOutcome::Hit:    ++P.Landed;  Reward = S->RewardHit;     break;
	case EPulseOutcome::Blocked:++P.Blocked; Reward = S->RewardBlocked; break;
	case EPulseOutcome::Dodged: ++P.Dodged;  Reward = S->RewardDodged;  break;
	case EPulseOutcome::Parried:++P.Parried; Reward = S->RewardParried; break;
	case EPulseOutcome::Whiff:  ++P.Whiffed; Reward = S->RewardWhiff;   break;
	}
	P.Reward = FMath::Lerp(P.Reward, Reward, FMath::Max(0.3f, 1.f / P.Samples));
	P.Damage += Damage;

	if (bAttemptActive) Current.DamageToPlayer += Damage;
}

void UPlayerProfileSubsystem::RecordPunishSample(bool bPlayerPunished)
{
	SampleTrait(EOpponentTrait::Punisher, bPlayerPunished ? 1.f : 0.f);
}

void UPlayerProfileSubsystem::RecordBaitSample(bool bTookBait)
{
	SampleTrait(EOpponentTrait::Provokable, bTookBait ? 1.f : 0.f, 1.5f);
}

void UPlayerProfileSubsystem::SampleContinuous(float Dt, float DistanceToPlayer)
{
	if (!bAttemptActive) return;
	SampleAccum += Dt;
	if (SampleAccum < 0.5f) return;
	SampleAccum = 0.f;

	const UEnemyAISettings* S = UEnemyAISettings::Get();
	SampleTrait(EOpponentTrait::Aggressor, bPlayerAttacking ? 1.f : 0.f, 0.5f);
	SampleTrait(EOpponentTrait::Kiter, DistanceToPlayer > S->KiterDistance ? 1.f : 0.f, 0.5f);
}

// ---------------------------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------------------------

float UPlayerProfileSubsystem::GetTrait(EOpponentTrait Trait, float* OutConfidence) const
{
	const FTraitStat* S = Profile.Traits.Find(Trait);
	float V = S ? S->Value : 0.5f;
	const float C = S ? FMath::Clamp(S->Samples / static_cast<float>(UEnemyAISettings::Get()->FullConfidenceSamples), 0.f, 1.f) : 0.f;
	if (OutConfidence) *OutConfidence = C;

	if (Trait == EOpponentTrait::Aggressor)
	{
		// raw = fraction of time attacking; baseline maps to 0.5
		V = FMath::Clamp(V / (2.f * UEnemyAISettings::Get()->AggressorBaseline), 0.f, 1.f);
	}
	return V;
}

float UPlayerProfileSubsystem::GetOverallConfidence() const
{
	float C1 = 0.f, C2 = 0.f, C3 = 0.f;
	GetTrait(EOpponentTrait::Dodger, &C1);
	GetTrait(EOpponentTrait::Parrier, &C2);
	GetTrait(EOpponentTrait::Blocker, &C3);
	return (C1 + C2 + C3) / 3.f;
}

float UPlayerProfileSubsystem::GetDodgeSideBias(float* OutConfidence) const
{
	const float C = FMath::Clamp(Profile.DodgeSideSamples / static_cast<float>(UEnemyAISettings::Get()->FullConfidenceSamples), 0.f, 1.f);
	if (OutConfidence) *OutConfidence = C;
	return Profile.DodgeSideBias * C;
}
