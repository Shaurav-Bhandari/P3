// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "StrikeLogComponent.generated.h"

class UAbilitySystemComponent;
class UAttackSetData;
struct FGameplayEventData;

/** One strike the owner performed: which attack set, which node in it, and when (world seconds). Plain struct. */
struct FRecordedStrike
{
	TWeakObjectPtr<const UAttackSetData> AttackSet;
	int32 NodeIndex = INDEX_NONE;
	double Time = 0.0;
};

/**
 * MODULE: strike log component (what the echo replays)
 *
 * Remembers which attack nodes the owner performed recently, so the temporal echo can repeat them. It stores references
 * to the attack data (attack set + node index), never damage numbers or animation state.
 *
 * It listens to Event.Combat.NodeStarted on the owner's ability system component, the same event the combat meter uses,
 * so it needs no change to the combo ability. Add it to the player Blueprint. No Tick.
 *
 * Only the PLAYER has one. The echo performs strikes without sending that event, so the echo's strikes are never logged:
 * an echo can never copy an echo.
 *
 * Design-document name for the echo ability: Marginalia.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class ANTATA_API UStrikeLogComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStrikeLogComponent();

	/** Most strikes kept. */
	UPROPERTY(EditAnywhere, Category = "Strike Log", meta = (ClampMin = "1")) int32 MaxStrikes = 8;

	/** Strikes older than this many seconds are forgotten. */
	UPROPERTY(EditAnywhere, Category = "Strike Log", meta = (ClampMin = "0.5")) float LifetimeSeconds = 8.f;

	/** The most recent strikes, oldest first: at most MaxCount, none older than WithinSeconds. */
	void GetRecentStrikes(float WithinSeconds, int32 MaxCount, TArray<FRecordedStrike>& Out) const;

	/** True if at least one strike happened within the last WithinSeconds. */
	bool HasRecentStrike(float WithinSeconds) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void OnCombatEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

	TWeakObjectPtr<UAbilitySystemComponent> OwnerASC;
	FGameplayTagContainer ListenTags;
	FDelegateHandle EventHandle;

	TArray<FRecordedStrike> Strikes;  // oldest first
};
