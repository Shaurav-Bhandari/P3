// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/Combat/AttackSetData.h"
#include "Abilities/Time/StrikeLogComponent.h"
#include "Globals/AntataCharacterBase.h"
#include "EchoCharacter.generated.h"

class UGameplayEffect;
struct FOnAttributeChangeData;

class AEchoCharacter;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnEchoDestroyed, AEchoCharacter*);

/**
 * MODULE: the temporal echo (design name: Marginalia's echo)
 *
 * A short-lived fighter on the player's side, spawned by UGa_Marginalia. It is NOT a copy of the player: it has no
 * abilities of its own, so it can never cast a verb and can never create another echo. It is a normal character with
 * an ability system component and the global attribute set, so it receives damage through the existing damage pipeline
 * and can be destroyed. Make a Blueprint child with the player's skeleton and a look of your choice.
 *
 * What it does (all driven from Tick, in its OWN time, so a Hold field slows it and a time stop freezes it):
 *  - Finding a target: the nearest valid enemy within AcquireRange (never the player, never another echo).
 *  - Moving: straight-line steering towards the target (or back towards the player when there is none). It has no
 *            pathfinding. Replace this with an AI controller and navmesh later if the arenas need it.
 *  - Striking: every StrikeInterval, if the target is in range, it replays the next recorded strike of the player: it
 *              plays that node's montage, and after HitDelay sweeps with that node's trace shape.
 *  - Damage:   each strike applies ONE fixed DamagePerStrike (default 4 per 0.5 s) through the same damage effect the
 *              player's attacks use. The recorded node's own damage number is ignored, so there is a single, predictable
 *              damage source.
 *  - Dying:    when its Health reaches 0 it tells its owner (OnEchoDestroyed). The ability decides what that means.
 *
 * It sends no combat events, so its strikes never fill the combat meter or the strike log.
 * State.Combat.Echo is held on it, so enemy targeting and Hold-style effects can tell it apart.
 * Its TimeSense is raised (EchoTimeSense), so time effects from other sources affect it less than other characters.
 */
UCLASS()
class ANTATA_API AEchoCharacter : public AAntataCharacterBase
{
	GENERATED_BODY()

public:
	AEchoCharacter();

	/** Call between SpawnActorDeferred and FinishSpawning. The echo repeats InStrikes in order, then starts over. */
	void InitEcho(AActor* InPlayer, const TArray<FRecordedStrike>& InStrikes);

	/** Fires once if the echo's Health reaches 0 while it is active. */
	FOnEchoDestroyed OnEchoDestroyed;

	/**
	 * Takes the echo out of play: it stops, vanishes and is removed a moment later. The removal is deferred on purpose, so it
	 * is safe to call from inside the health-change callback or an ability's cleanup, where destroying the actor at once is not.
	 */
	void Dismiss();

	/** Health and max health of the echo. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo", meta = (ClampMin = "1.0")) float EchoHealth = 30.f;

	/** 0 = fully affected by time effects, 1 = immune. The player has 0, grunts are below 0.4. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo", meta = (ClampMin = "0.0", ClampMax = "1.0")) float EchoTimeSense = 0.5f;

	/** The fixed damage of every strike, whatever the recorded node does. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Strikes", meta = (ClampMin = "0.0")) float DamagePerStrike = 4.f;

	/** Seconds (in the echo's own time) between strikes. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Strikes", meta = (ClampMin = "0.1")) float StrikeInterval = 0.5f;

	/** Seconds after a strike starts before its hit lands. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Strikes", meta = (ClampMin = "0.0")) float HitDelay = 0.1f;

	/** It strikes when the target is closer than this (flat distance). */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Movement", meta = (ClampMin = "1.0")) float StrikeRange = 180.f;

	/** Enemies farther than this are ignored. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Movement", meta = (ClampMin = "1.0")) float AcquireRange = 800.f;

	/** How close it stays to the player when it has no target. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Movement", meta = (ClampMin = "1.0")) float FollowDistance = 250.f;

	/** How often it looks for a new target, in seconds. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Movement", meta = (ClampMin = "0.05")) float RetargetInterval = 0.25f;

	/** The damage effect it applies. Defaults to the same UGe_Damage the player's attacks use. */
	UPROPERTY(EditDefaultsOnly, Category = "Echo|Strikes") TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, Category = "Echo|Strikes") TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Pawn;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	bool IsValidFoe(const AActor* Actor) const;
	AActor* FindTarget() const;
	void StartStrike();
	void ResolveHit();
	void OnHealthChanged(const FOnAttributeChangeData& Data);

	TWeakObjectPtr<AActor> OwnerPlayer;
	TWeakObjectPtr<AActor> Target;
	TArray<FRecordedStrike> Strikes;
	int32 NextStrike = 0;

	// Countdowns run on the echo's own (dilated) delta time, so time effects slow the whole routine together.
	float RetargetTimeLeft = 0.f;
	float StrikeTimeLeft = 0.f;
	float HitTimeLeft = 0.f;
	bool bHitPending = false;
	FAttackTrace PendingTrace;

	FDelegateHandle HealthHandle;
	bool bActive = false;
	bool bCueApplied = false;
};
