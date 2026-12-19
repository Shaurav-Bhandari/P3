#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "NPC/NpcLodProfile.h"
#include "NpcSimulationSubsystem.generated.h"

class UNpcBrain;

/**
 * THE MULTI-NPC BRAIN: one scheduler that simulates every registered NPC at once.
 *  1. Every LodEvalInterval it ranks NPCs by distance to the nearest viewer and assigns each a tier
 *     (Full / Reduced / Abstract / Dormant) using the per-archetype distances, hysteresis and the
 *     population caps in UNpcSimSettings. Forced-Full NPCs (combat, dialogue, bAlwaysFull) ignore the cap.
 *  2. Every frame it steps brains at their tier's interval: Full always, the rest round-robin under
 *     MaxStepsPerFrame, so 300 abstract NPCs cost a handful of updates per frame.
 *  3. It owns the game clock that drives routines.
 * Each NPC's own logic lives in its (extendable) UNpcBrain; this class only decides WHO runs and HOW OFTEN.
 */
UCLASS()
class ANTATA_API UNpcSimulationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void Register(UNpcBrain* Brain);
	void Unregister(UNpcBrain* Brain);

	// ---- Clock ----
	UFUNCTION(BlueprintPure, Category = "NPC Simulation") float GetGameHour() const { return GameHour; }
	UFUNCTION(BlueprintCallable, Category = "NPC Simulation") void SetGameHour(float Hour);
	/** Take over the clock (e.g. from your day/night system). Pass an empty function to go back to the built-in clock. */
	void SetClockOverride(TFunction<float()> Source) { ClockOverride = MoveTemp(Source); }

	// ---- Stats ----
	UFUNCTION(BlueprintPure, Category = "NPC Simulation") int32 GetCount(ENpcLod Lod) const { return TierCounts[static_cast<int32>(Lod)]; }
	UFUNCTION(BlueprintPure, Category = "NPC Simulation") int32 GetTotal() const { return Brains.Num(); }

	/** Re-assign tiers now (e.g. after teleporting the player). */
	UFUNCTION(BlueprintCallable, Category = "NPC Simulation") void RefreshLodNow() { LodAccum = 1e6f; }

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

private:
	void EvaluateLod();
	void StepBrains(float Dt);
	void GatherViewers(TArray<FVector>& Out) const;

	TArray<TWeakObjectPtr<UNpcBrain>> Brains;
	int32 Cursor = 0;
	float LodAccum = 1e6f;       // evaluate on the first tick
	float GameHour = 8.f;
	TFunction<float()> ClockOverride;
	int32 TierCounts[4] = { 0, 0, 0, 0 };
};
