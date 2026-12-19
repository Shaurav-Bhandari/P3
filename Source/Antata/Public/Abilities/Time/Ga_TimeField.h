// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "TimeFieldActor.h"
#include "Globals/AntataGameplayAbilityBase.h"
//#include "Test/TimeFieldActor.h"
#include "Ga_TimeField.generated.h"

/**
 * Spawns a ATimeFieldActor around the avatar and owns its lifetime: the field is removed when the ability ends.
 * The player is never affected by their own field (the field ignores its instigator).
 *
 * Independent of Self Haste: it only owns its field. Cost and cooldown come from the standard ability-asset GEs.
 * Derives from UAntataGameplayAbilityBase so subclasses can be bound to an input through InputTag.
 * The cost is committed only after the field exists, so a failed spawn costs nothing.
 * Pressing again while active is ignored; end it with CancelAbility(ies).
 */
UCLASS(Abstract)
class ANTATA_API UGa_TimeField : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()

public:
	UGa_TimeField();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Optional field subclass (e.g. a Blueprint with VFX). Defaults to ATimeFieldActor. */
	UPROPERTY(EditDefaultsOnly, Category = "Time")
	TSubclassOf<ATimeFieldActor> FieldClass;

	UPROPERTY(EditDefaultsOnly, Category = "Time")
	ETimeFieldMode FieldMode = ETimeFieldMode::WorldSlow;

	/** WorldSlow factor, in (0, 1). Ignored by TimeStop. */
	UPROPERTY(EditDefaultsOnly, Category = "Time", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float Scale = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Time", meta = (ClampMin = "1.0"))
	float Radius = 600.f;

	/** Real-time seconds the field lasts. 0 = until the ability is cancelled. */
	UPROPERTY(EditDefaultsOnly, Category = "Time", meta = (ClampMin = "0.0"))
	float Duration = 5.f;

	/** True: the field follows the avatar. False: the field stays where it was cast. The caster is never affected either way. */
	UPROPERTY(EditDefaultsOnly, Category = "Time")
	bool bAttachToAvatar = true;

	/** Runs once, right after the field exists and the cost has been committed. Subclasses use it to announce the cast. */
	virtual void OnFieldStarted(ATimeFieldActor* NewField) {}

private:
	UFUNCTION()
	void OnDurationElapsed();

	TWeakObjectPtr<ATimeFieldActor> Field;
};

/** World Slow: slows eligible enemies/NPCs around the player. Each target's own TimeSense sets resistance. */
UCLASS()
class ANTATA_API UGa_WorldSlow : public UGa_TimeField
{
	GENERATED_BODY()
public:
	UGa_WorldSlow();
};

/** Time Stop: freezes targets whose TimeSense is below the Time Stop threshold. */
UCLASS()
class ANTATA_API UGa_TimeStop : public UGa_TimeField
{
	GENERATED_BODY()
public:
	UGa_TimeStop();
};