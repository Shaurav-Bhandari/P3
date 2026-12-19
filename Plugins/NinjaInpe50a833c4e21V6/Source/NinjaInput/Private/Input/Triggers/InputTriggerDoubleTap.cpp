// Ninja Bear Studio Inc., all rights reserved.
#include "Input/Triggers/InputTriggerDoubleTap.h"

#include "EnhancedPlayerInput.h"
#include "InputTriggers.h"

UInputTriggerDoubleTap::UInputTriggerDoubleTap(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bAffectedByTimeDilation = false;
	TapReleaseTimeThreshold = 0.2f;
	TapIntervalThreshold = 0.5f;
	HeldDuration = 0.0f;
}

ETriggerEventsSupported UInputTriggerDoubleTap::GetSupportedTriggerEvents() const
{
	return ETriggerEventsSupported::Ongoing;
}

ETriggerState UInputTriggerDoubleTap::UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput,
	const FInputActionValue ModifiedValue, const float DeltaTime)
{
	ETriggerState State = ETriggerState::None;
	const bool bWasActuated = IsActuated(LastValue);
	const bool bIsActuated = IsActuated(ModifiedValue);
	const bool bPressedThisFrame = bIsActuated && !bWasActuated;
	const bool bReleasedThisFrame = !bIsActuated && bWasActuated;

	if (Taps == 1)
	{
		LastTapTime += DeltaTime;
		if (LastTapTime > TapIntervalThreshold)
		{
			Taps = 0;
			LastTapTime = 0.f;
		}
	}

	if (bPressedThisFrame && Taps == 1)
	{
		if (LastTapTime <= TapIntervalThreshold)
		{
			State = ETriggerState::Triggered;
			Taps = 0;
			LastTapTime = 0.f;
			HeldDuration = 0.f;
			return State;
		}
	}

	if (bIsActuated)
	{
		if (bPressedThisFrame)
		{
			HeldDuration = 0.f;
		}

		HeldDuration = CalculateHeldDuration(PlayerInput, DeltaTime);
		if (Taps == 0 && HeldDuration <= TapReleaseTimeThreshold)
		{
			State = ETriggerState::Ongoing;
		}
	}
	else if (bReleasedThisFrame)
	{
		if (Taps == 0 && HeldDuration <= TapReleaseTimeThreshold)
		{
			Taps = 1;
			LastTapTime = 0.f;
			State = ETriggerState::Ongoing;
		}

		HeldDuration = 0.f;
	}

	if (Taps == 1 && !bIsActuated)
	{
		State = ETriggerState::Ongoing;
	}

	return State;
}

float UInputTriggerDoubleTap::CalculateHeldDuration(const UEnhancedPlayerInput* const PlayerInput, const float DeltaTime) const
{
	// We may not have a PlayerInput object during automation tests, so default to 1.0f if we don't have one.
	// This will mean that TimeDilation has no effect.
	const float TimeDilation = PlayerInput ? PlayerInput->GetEffectiveTimeDilation() : 1.0f;
	
	// Calculates the new held duration, applying time dilation if desired
	return HeldDuration + (!bAffectedByTimeDilation ? DeltaTime : DeltaTime * TimeDilation);	
}

FString UInputTriggerDoubleTap::GetDebugState() const
{
	if (Taps > 0 || HeldDuration > 0.f)
	{
		return FString::Printf(TEXT("Taps: %d, Held: %.2f, SinceLastTap: %.2f"), Taps, HeldDuration, LastTapTime);
	}

	return FString();
}
