// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * Carries an owner's time scale to the actors attached to it (held weapons, mounted gear), which do not inherit
 * CustomTimeDilation by themselves. Shared by the GAS path (UGlobalAttributeSet) and the non-GAS path
 * (UTimeScaleReceiverComponent) so both behave the same.
 *
 * Skipped on purpose, so nothing fights over the same actor or gets slowed by accident:
 *  - actors with their own time authority (an ability system component, or ITimeScalable);
 *  - ATimeFieldActor (a field attached to its caster is never dilated).
 *
 * Whatever was dilated and is no longer attached (dropped, detached) is released back to 1 on the next Apply.
 */
struct ANTATA_API FAttachedTimeDilation
{
	/** Sets Scale on everything currently attached to Root (recursively) and releases what is no longer attached. */
	void Apply(const AActor* Root, float Scale);

	/** Gives every actor this instance dilated its normal time back. */
	void Release();

private:
	TArray<TWeakObjectPtr<AActor>> Dilated;
};