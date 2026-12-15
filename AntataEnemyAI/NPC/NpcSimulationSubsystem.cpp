#include "NPC/NpcSimulationSubsystem.h"
#include "NPC/NpcBrain.h"
#include "NPC/NpcSimSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Stats/Stats.h"

static TAutoConsoleVariable<int32> CVarNpcSimDebug(
	TEXT("ai.npc.sim.debug"), 0, TEXT("1 = on-screen NPC LOD counts."));

TStatId UNpcSimulationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcSimulationSubsystem, STATGROUP_Tickables);
}

void UNpcSimulationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GameHour = UNpcSimSettings::Get()->StartGameHour;
}

void UNpcSimulationSubsystem::SetGameHour(float Hour)
{
	GameHour = FMath::Fmod(FMath::Max(Hour, 0.f), 24.f);
}

void UNpcSimulationSubsystem::Register(UNpcBrain* Brain)
{
	Brains.AddUnique(Brain);
	LodAccum = 1e6f;   // assign a tier on the next tick
}

void UNpcSimulationSubsystem::Unregister(UNpcBrain* Brain)
{
	Brains.Remove(Brain);
}

// =============================================================================================
// Tick
// =============================================================================================

void UNpcSimulationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UNpcSimSettings* S = UNpcSimSettings::Get();

	// Clock
	if (ClockOverride) GameHour = FMath::Fmod(FMath::Max(ClockOverride(), 0.f), 24.f);
	else GameHour = FMath::Fmod(GameHour + DeltaTime * S->GameHoursPerRealMinute / 60.f, 24.f);

	LodAccum += DeltaTime;
	if (LodAccum >= S->LodEvalInterval)
	{
		LodAccum = 0.f;
		EvaluateLod();
	}

	StepBrains(DeltaTime);

	if (CVarNpcSimDebug.GetValueOnGameThread() > 0 && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(0x4E50430), 0.f, FColor::Cyan,
			FString::Printf(TEXT("NPC sim | hour %.1f | total %d | Full %d  Reduced %d  Abstract %d  Dormant %d"),
				GameHour, Brains.Num(), TierCounts[0], TierCounts[1], TierCounts[2], TierCounts[3]));
	}
}

// =============================================================================================
// LOD assignment
// =============================================================================================

void UNpcSimulationSubsystem::GatherViewers(TArray<FVector>& Out) const
{
	const UWorld* W = GetWorld();
	if (!W) return;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get())
		{
			FVector Loc; FRotator Rot;
			PC->GetPlayerViewPoint(Loc, Rot);
			Out.Add(Loc);
		}
	}
}

void UNpcSimulationSubsystem::EvaluateLod()
{
	Brains.RemoveAll([](const TWeakObjectPtr<UNpcBrain>& B) { return !B.IsValid(); });

	TArray<FVector> Viewers;
	GatherViewers(Viewers);
	if (Viewers.Num() == 0) return;   // no one to measure from: keep tiers and counts as they are
	for (int32& C : TierCounts) C = 0;

	const UNpcSimSettings* S = UNpcSimSettings::Get();

	struct FEntry { UNpcBrain* Brain; float Dist; bool bForced; ENpcLod Desired; };
	TArray<FEntry> Entries;
	Entries.Reserve(Brains.Num());

	for (const TWeakObjectPtr<UNpcBrain>& B : Brains)
	{
		UNpcBrain* Brain = B.Get();
		const FVector Pos = Brain->GetVirtualLocation();
		float Dist = TNumericLimits<float>::Max();
		for (const FVector& V : Viewers) Dist = FMath::Min(Dist, FVector::Dist(V, Pos));

		const UNpcLodProfile* P = Brain->GetProfile();
		const bool bForced = Brain->ShouldForceFull();
		const ENpcLod Current = Brain->GetLod();

		ENpcLod Desired;
		if (bForced)
		{
			Desired = ENpcLod::Full;
		}
		else
		{
			const ENpcLod Raw = P->TierForDistance(Dist, 1.f);
			if (static_cast<int32>(Raw) <= static_cast<int32>(Current)) Desired = Raw;   // nearer: immediate
			else
			{
				// farther: only once clearly past the border (hysteresis)
				const ENpcLod Padded = P->TierForDistance(Dist, 1.f + S->Hysteresis);
				Desired = static_cast<ENpcLod>(FMath::Max(static_cast<int32>(Current), static_cast<int32>(Padded)));
			}
		}
		Entries.Add({ Brain, Dist, bForced, Desired });
	}

	// Forced first, then nearest first: scarce Full/Reduced slots go to the NPCs that matter most.
	Entries.Sort([](const FEntry& A, const FEntry& B)
	{
		if (A.bForced != B.bForced) return A.bForced;
		return A.Dist < B.Dist;
	});

	const int32 Caps[3] = { S->MaxFull, S->MaxReduced, S->MaxAbstract };   // Dormant is uncapped
	for (FEntry& E : Entries)
	{
		int32 Tier = static_cast<int32>(E.Desired);
		if (!E.bForced)
		{
			while (Tier < 3 && TierCounts[Tier] >= Caps[Tier]) ++Tier;   // tier full: demote
		}
		++TierCounts[Tier];

		const ENpcLod NewLod = static_cast<ENpcLod>(Tier);
		if (E.Brain->GetLod() != NewLod) E.Brain->SetLod(NewLod);
	}
}

// =============================================================================================
// Batched stepping
// =============================================================================================

void UNpcSimulationSubsystem::StepBrains(float /*Dt*/)
{
	const UWorld* W = GetWorld();
	if (!W || Brains.Num() == 0) return;
	const double Now = W->GetTimeSeconds();
	const int32 MaxSteps = UNpcSimSettings::Get()->MaxStepsPerFrame;

	// Pass 1: Full brains always step (they are few and visible).
	for (const TWeakObjectPtr<UNpcBrain>& B : Brains)
	{
		UNpcBrain* Brain = B.Get();
		if (!Brain || Brain->GetLod() != ENpcLod::Full) continue;
		const float Interval = Brain->GetBrainInterval();
		if (Interval < 0.f) continue;
		const double Elapsed = Now - Brain->GetLastStepTime();
		if (Elapsed >= Interval) Brain->StepBrain(static_cast<float>(Elapsed));
	}

	// Pass 2: everyone else, round-robin under a per-frame budget.
	const int32 Num = Brains.Num();
	int32 Steps = 0;
	for (int32 i = 0; i < Num && Steps < MaxSteps; ++i)
	{
		UNpcBrain* Brain = Brains[(Cursor + i) % Num].Get();
		if (!Brain || Brain->GetLod() == ENpcLod::Full) continue;
		const float Interval = Brain->GetBrainInterval();
		if (Interval < 0.f) continue;                       // dormant: frozen
		const double Elapsed = Now - Brain->GetLastStepTime();
		if (Elapsed < Interval) continue;
		Brain->StepBrain(static_cast<float>(Elapsed));
		++Steps;
		Cursor = (Cursor + i + 1) % Num;                    // resume after the last stepped brain next frame
	}
}
