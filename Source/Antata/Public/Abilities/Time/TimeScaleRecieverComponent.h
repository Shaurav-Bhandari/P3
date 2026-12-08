// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/Time/TimeDilationUtils.h"
#include "Abilities/Time/TimeScalable.h"
#include "Components/ActorComponent.h"
#include "TimeScaleRecieverComponent.generated.h"

class UPrimitiveComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnReceiverTimeScaleChanged, float /*OldScale*/, float /*NewScale*/);

/**
 * Time-scaling for actors WITHOUT an ability system component (projectiles, props).
 * Implements ITimeScalable: it keeps one contribution per FieldID, multiplies them, clamps the product and drives
 * its owner's CustomTimeDilation. Only the owner and the actors attached to it are touched (see bPropagateToAttached), never unrelated actors.
 *
 * Time Stop arrives as a 0 contribution, so the product is 0 and the clamp holds the owner at the floor.
 *
 * Projectile movement, rotating movement, animation and anything else that ticks with the owner's delta time
 * follows CustomTimeDilation by itself. Simulated physics bodies do not, which is what bMirrorPhysics is for.
 */
UCLASS(ClassGroup = (Time), meta = (BlueprintSpawnableComponent))
class ANTATA_API UTimeScaleReceiverComponent : public UActorComponent, public ITimeScalable
{
	GENERATED_BODY()

public:
	UTimeScaleReceiverComponent();

	// ITimeScalable
	virtual void RegisterTimeField(const FGuid& FieldID, float Scale) override;
	virtual void UnregisterTimeField(const FGuid& FieldID) override;

	float GetEffectiveScale() const { return EffectiveScale; }
	int32 GetContributionCount() const { return Contributions.Num(); }

	/** Fires after the effective scale changes. */
	FOnReceiverTimeScaleChanged OnTimeScaleChanged;

	/**
	 * Also dilate actors attached to the owner (held weapons, mounted gear), which do not inherit CustomTimeDilation.
	 * Actors with their own time authority (an ASC or ITimeScalable) are skipped. See FAttachedTimeDilation.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time")
	bool bPropagateToAttached = true;

	/** Re-applies the current scale to the owner's attached actors. Call after attaching something while scaled. */
	UFUNCTION(BlueprintCallable, Category = "Time")
	void RefreshAttachedActors();

	/**
	 * EXPERIMENTAL, off by default. For an owner whose root is a simulating physics primitive:
	 *  - on a scale change, rescales linear/angular velocity by new/old;
	 *  - below PhysicsFreezeThreshold, stores the natural velocity and stops simulating, then restores it on resume
	 *    (avoids multiplying by 1/0.0001 when leaving a stop);
	 *  - while scaled, adds an acceleration so gravity behaves as g * scale^2.
	 * Collision response, damping and constraints are not mirrored.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time|Physics")
	bool bMirrorPhysics = false;

	/** At or below this scale a mirrored physics body is frozen instead of rescaled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time|Physics", meta = (ClampMin = "0.0001", ClampMax = "0.1"))
	float PhysicsFreezeThreshold = 0.01f;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Recompute();
	void ApplyToOwner();
	void ApplyPhysics(float OldScale, float NewScale);
	UPrimitiveComponent* GetPhysicsPrimitive() const;

	/** FieldID -> that field's factor. */
	TMap<FGuid, float> Contributions;

	float EffectiveScale = 1.f;

	FAttachedTimeDilation AttachedDilation;

	bool bPhysicsFrozen = false;
	FVector FrozenLinearVelocity = FVector::ZeroVector;
	FVector FrozenAngularVelocity = FVector::ZeroVector;
};