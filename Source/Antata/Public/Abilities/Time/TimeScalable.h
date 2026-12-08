// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "UObject/Interface.h"
#include "TimeScalable.generated.h"

/**
 * Limits for an effective time scale. Same values UGlobalAttributeSet::PreAttributeChange applies to the TimeScale
 * attribute, so GAS and non-GAS actors are bounded identically.
 */
namespace TimeScaleLimits
{
	inline constexpr float Min = 0.0001f;
	inline constexpr float Max = 4.f;
}

UINTERFACE(MinimalAPI)
class UTimeScalable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Time-scaling fallback for actors WITHOUT an ability system component (projectiles, props).
 * Implemented by the actor itself or by one of its components.
 *
 * Reference implementation: UTimeScaleReceiverComponent. Anything else that implements this (e.g. an actor that
 * handles its own time scale) must follow the same rules:
 *  - Keep one contribution per FieldID. Effective scale = product of all contributions (1 when there are none).
 *  - RegisterTimeField with a FieldID that is already registered updates its scale (idempotent).
 *    A negative scale is treated as 0. A Time Stop registers 0.
 *  - UnregisterTimeField with an unknown FieldID is a no-op.
 *  - Clamp the product to [TimeScaleLimits::Min, TimeScaleLimits::Max] and drive this actor's CustomTimeDilation.
 *  - Do not keep references to the field; the FieldID is the only link.
 */
class ANTATA_API ITimeScalable
{
	GENERATED_BODY()

public:
	virtual void RegisterTimeField(const FGuid& FieldID, float Scale) = 0;
	virtual void UnregisterTimeField(const FGuid& FieldID) = 0;
};