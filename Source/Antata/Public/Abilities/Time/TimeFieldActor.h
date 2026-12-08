// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "Misc/Guid.h"
#include "TimeFieldActor.generated.h"

class USphereComponent;
class UAbilitySystemComponent;
class UPrimitiveComponent;

/** Which time effect the field applies to what is inside it. */
UENUM(BlueprintType)
enum class ETimeFieldMode : uint8
{
	/** Slows targets by Scale. Each target's own TimeSense resists it (see UGe_WorldSlow). */
	WorldSlow,
	/** Freezes targets whose TimeSense is below the Time Stop threshold (see UGe_TimeStop). */
	TimeStop
};

/**
 * One target inside the field. A target is held in exactly one of two ways, so both share one lifecycle:
 *  - GAS actor:     GameplayEffectHandle is the effect we applied.
 *  - non-GAS actor: FieldRegistration is the ITimeScalable receiver holding this field's FieldID contribution.
 * A record with neither is "inert": it was inside the field but rejected (e.g. immune). It is kept so repeated
 * overlap events do not re-attempt, and is retried only by UpdateOverlaps().
 */
struct FTimeFieldTarget
{
	TWeakObjectPtr<AActor> Target;
	FActiveGameplayEffectHandle GameplayEffectHandle;
	TWeakObjectPtr<UObject> FieldRegistration;

	bool IsApplied() const { return GameplayEffectHandle.IsValid() || FieldRegistration.IsValid(); }
};

/**
 * Sphere that applies a time effect to everything inside it.
 * Detect -> apply/register -> track -> remove. No gameplay logic lives here.
 *
 * Multiple fields compound without this class doing any math: GAS targets stack through MultiplyCompound on
 * TimeScale, non-GAS receivers multiply their per-FieldID contributions.
 */
UCLASS()
class ANTATA_API ATimeFieldActor : public AActor
{
	GENERATED_BODY()

public:
	ATimeFieldActor();

	/** For runtime spawning: call between SpawnActorDeferred and FinishSpawning. */
	void InitField(AActor* InSource, ETimeFieldMode InMode, float InScale, float InRadius, float InDuration);

	/** Resizes the sphere and re-evaluates who is inside. */
	UFUNCTION(BlueprintCallable, Category = "Time")
	void SetRadius(float NewRadius);

	/** Re-reads the sphere's overlaps: untracks what left, processes what is inside (retrying inert targets). */
	UFUNCTION(BlueprintCallable, Category = "Time")
	void UpdateOverlaps();

	/** Removes every effect/registration and destroys the field. Also what the Duration timer calls. */
	UFUNCTION(BlueprintCallable, Category = "Time")
	void Expire();

	const FGuid& GetFieldID() const { return FieldID; }
	int32 GetTrackedTargetCount() const { return Targets.Num(); }

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Time")
	TObjectPtr<USphereComponent> Sphere;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time")
	ETimeFieldMode Mode = ETimeFieldMode::WorldSlow;

	/** WorldSlow factor, in (0, 1). Ignored by TimeStop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "0.01", ClampMax = "0.99", EditCondition = "Mode == ETimeFieldMode::WorldSlow"))
	float Scale = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "1.0"))
	float Radius = 500.f;

	/** Seconds until the field expires. 0 = until destroyed. Runs in real time (the field is never dilated). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "0.0"))
	float Duration = 0.f;

private:
	// --- detect ---
	UFUNCTION()
	void OnSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	UFUNCTION()
	void HandleTargetEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason);

	// --- apply/register + track + remove (one path for initial overlaps and overlap events) ---
	void ProcessTarget(AActor* Actor, bool bRetryInert);
	void UntrackTarget(const TWeakObjectPtr<AActor>& Key);
	void Release(FTimeFieldTarget& Record);
	void Shutdown();

	FActiveGameplayEffectHandle ApplyEffect(UAbilitySystemComponent* TargetASC);
	float GetFallbackScale() const { return Mode == ETimeFieldMode::TimeStop ? 0.f : Scale; }
	static UObject* FindReceiver(AActor* Actor);

	/** Unique per field instance, assigned once. The only link a non-GAS receiver keeps to this field. */
	FGuid FieldID;

	TWeakObjectPtr<AActor> SourceActor;

	TMap<TWeakObjectPtr<AActor>, FTimeFieldTarget> Targets;

	FTimerHandle ExpireTimer;
	bool bActive = false;
	bool bWarnedNoSourceASC = false;
};