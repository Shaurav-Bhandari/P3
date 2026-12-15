// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "TimerManager.h"
#include "StateHistoryComponent.generated.h"

class UAbilitySystemComponent;

/**
 * One recorded moment of a character. Only what a self-rewind restores, plus Health (read, never restored).
 * Plain struct, not reflected.
 */
struct FStateSnapshot
{
	double Time = 0.0;                         // world seconds when it was taken
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	FVector Velocity = FVector::ZeroVector;
	TEnumAsByte<EMovementMode> MovementMode = MOVE_Walking;
	uint8 CustomMovementMode = 0;
	float Health = 0.f;
};

/** The mark a rewind leaves behind: where it started and where it landed. Enemy AI reads it. */
struct FChronalScar
{
	FVector Origin = FVector::ZeroVector;       // where the character was when it rewound
	FVector Destination = FVector::ZeroVector;  // where it ended up
	double Time = -1000.0;                      // world seconds when it was made

	bool IsValid() const { return Time >= 0.0; }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnChronalScarCreated, const FChronalScar&);

/**
 * MODULE: state history component (the recorder behind Redaction)
 *
 * Remembers the last few seconds of ONE character, so an ability can ask "where was I, and how was I moving, 3 seconds ago?".
 * The project had no recorder, so this is the minimal one: it keeps only what a self-rewind needs and it does not
 * rewind anything itself. Add it to the player Blueprint.
 *
 *  - Recording : a repeating world-clock timer takes a snapshot every SampleInterval. The world clock is not the
 *                character's own time (TimeScale), so "3 seconds ago" is always 3 real seconds. No Tick.
 *  - Reading   : GetSnapshotSecondsAgo interpolates between the two nearest snapshots. It fails when the history does
 *                not reach back that far (just spawned, or just cleared).
 *  - Dead      : nothing is recorded while Health is 0 or below.
 *  - Scar      : after a rewind the ability records a scar (origin and destination) here, for the enemy AI to read.
 *
 * Design-document names: the rewind is Redaction, the mark it leaves is the chronal scar.
 */
UCLASS(ClassGroup = (Time), meta = (BlueprintSpawnableComponent))
class ANTATA_API UStateHistoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStateHistoryComponent();

	/** Seconds between snapshots. */
	UPROPERTY(EditAnywhere, Category = "History", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float SampleInterval = 0.05f;

	/** How far back the history reaches. Must be longer than the longest rewind asked for. */
	UPROPERTY(EditAnywhere, Category = "History", meta = (ClampMin = "0.5"))
	float HistorySeconds = 4.f;

	/** The state SecondsAgo seconds ago. False if the history does not reach back that far. */
	bool GetSnapshotSecondsAgo(float SecondsAgo, FStateSnapshot& Out) const;

	/** How much history exists right now, in seconds. */
	float GetRecordedSeconds() const;

	/** Forgets everything. Call after a rewind: the old snapshots no longer describe the path the character took. */
	void ClearHistory();

	/** Records the scar of a rewind and tells listeners. */
	void RecordScar(const FVector& Origin, const FVector& Destination);
	const FChronalScar& GetLastScar() const { return LastScar; }
	FOnChronalScarCreated OnScarCreated;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Sample();

	TWeakObjectPtr<UAbilitySystemComponent> OwnerASC;
	TArray<FStateSnapshot> Samples;  // oldest first
	FChronalScar LastScar;
	FTimerHandle SampleTimer;
};
