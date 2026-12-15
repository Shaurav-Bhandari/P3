#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPC/NpcLodProfile.h"
#include "NPC/NpcRoutineData.h"
#include "NpcBrain.generated.h"

class UCombatBrain;
class UNpcSimulationSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNpcLodChanged, ENpcLod, OldLod, ENpcLod, NewLod);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNpcActivityChanged, FName, ActivityId);

/**
 * THE NPC BRAIN (life, routines, LOD). One component per NPC, controlling exactly that NPC. Extend it
 * per archetype (UMerchantBrain, UGuardBrain...) by overriding the protected hooks.
 *
 * It does NOT tick itself. UNpcSimulationSubsystem is the single scheduler that steps every NPC brain
 * at the cadence of its current LOD tier, so one system simulates the whole population:
 *
 *   Full      real pawn + StateTree + perception, brain every frame        -> TickFull()
 *   Reduced   real pawn at low tick rate, brain a few times per second     -> TickReduced()
 *   Abstract  pawn hidden/inactive, routine simulated as data in batches   -> SimulateAbstract()
 *   Dormant   frozen; fast-forwarded when it wakes
 *
 * Combat is optional: if the pawn also has a plain UCombatBrain (allies, guards) a fight forces Full.
 * Enemies use the separate Enemy/ brain and are not part of this simulation.
 */
UCLASS(ClassGroup = (Antata), meta = (BlueprintSpawnableComponent))
class ANTATA_API UNpcBrain : public UActorComponent
{
	GENERATED_BODY()
public:
	UNpcBrain();

	/** Null = project defaults (UNpcLodProfile CDO). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC") TObjectPtr<UNpcLodProfile> LodProfile;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC") TObjectPtr<UNpcRoutineData> Routine;
	/** Quest givers, followers in dialogue, etc. Never leaves Full. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC") bool bAlwaysFull = false;
	/** Speed of the simulated walk while Abstract/Dormant (uu/s). Match the pawn's walk speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC", meta = (ClampMin = 0)) float AbstractWalkSpeed = 200.f;

	UPROPERTY(BlueprintAssignable) FOnNpcLodChanged OnLodChangedEvent;
	UPROPERTY(BlueprintAssignable) FOnNpcActivityChanged OnActivityChangedEvent;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// ---- State ----
	UFUNCTION(BlueprintPure, Category = "NPC") ENpcLod GetLod() const { return Lod; }
	UFUNCTION(BlueprintPure, Category = "NPC") FVector GetVirtualLocation() const { return VirtualLocation; }
	UFUNCTION(BlueprintPure, Category = "NPC") bool IsInCombat() const;
	/** Temporary override from game code (dialogue, cutscene). Same effect as bAlwaysFull while set. */
	UFUNCTION(BlueprintCallable, Category = "NPC") void SetForceFull(bool bForce) { bForceFull = bForce; }
	UCombatBrain* GetCombatBrain() const;

	// ---- Routine ----
	const FNpcRoutineEntry* GetCurrentActivity() const;
	/** World destination of the current activity. False when there is no routine / no active entry. */
	bool GetActivityDestination(FVector& OutLocation, float& OutAcceptRadius) const;

	// ---- Driven by UNpcSimulationSubsystem ----
	bool ShouldForceFull() const { return bAlwaysFull || bForceFull || IsInCombat(); }
	const UNpcLodProfile* GetProfile() const;
	float GetBrainInterval() const { return GetProfile()->GetTier(Lod).BrainInterval; }
	double GetLastStepTime() const { return LastStepTime; }
	void SetLod(ENpcLod NewLod);
	void StepBrain(float Dt);

protected:
	// ---------------- Extension hooks ----------------
	/** After a tier change (pawn already re-configured). */
	virtual void OnLodChanged(ENpcLod OldLod, ENpcLod NewLod) {}
	/** Full tier: runs every frame (the StateTree does the heavy lifting; put cheap per-frame logic here). */
	virtual void TickFull(float Dt) {}
	/** Reduced tier: runs at the tier's BrainInterval. */
	virtual void TickReduced(float Dt) {}
	/**
	 * Abstract tier (and catch-up when waking from Dormant): advance the NPC as DATA, no pawn.
	 * Default: walk VirtualLocation toward the current routine destination at AbstractWalkSpeed.
	 * Dt = seconds since this NPC was last stepped. Must be cheap and must not touch the pawn.
	 */
	virtual void SimulateAbstract(float Dt);
	virtual void OnActivityChanged(const FNpcRoutineEntry* Old, const FNpcRoutineEntry* New) {}
	/** Re-configure the pawn for a tier (ticks, visibility, StateTree, perception). Override to add archetype-specific parts. */
	virtual void ApplyLodToActor(ENpcLod OldLod, ENpcLod NewLod);
	/** Put the pawn where the simulation says it is (on nav if possible). Called when it becomes active again. */
	virtual void PlaceAtVirtualLocation();

private:
	void UpdateActivity();

	TWeakObjectPtr<UNpcSimulationSubsystem> Sim;
	mutable TWeakObjectPtr<UCombatBrain> CombatCache;

	ENpcLod Lod = ENpcLod::Full;
	bool bForceFull = false;
	bool bPawnActive = true;
	FVector VirtualLocation = FVector::ZeroVector;
	double LastStepTime = 0.0;
	int32 ActivityIndex = INDEX_NONE;
};
