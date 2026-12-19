// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class AActor;
class UAbilitySystemComponent;

/**
 * MODULE: verb cues (the one place the abilities trigger presentation)
 *
 * Thin wrappers over the ability system's gameplay cue calls, so every verb builds its cue parameters the same way and
 * never touches cue code directly. Every function is safe with a null ASC or an invalid tag (it does nothing).
 * The tags and what each cue receives are in CoreVerbCueTags.h.
 *
 *  - Execute : a one-shot at a place.
 *  - Add     : a persistent cue on an ASC. Pair every Add with ONE Remove when the thing it shows ends.
 *  - Remove  : ends a persistent cue.
 */
namespace VerbCues
{
	/** One-shot at Location. Instigator is whoever caused it (the caster, or the echo). */
	ANTATA_API void Execute(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag, const FVector& Location, float Magnitude = 0.f, AActor* Instigator = nullptr);

	/** One-shot at an actor's current location, with that actor as the instigator. */
	ANTATA_API void Execute(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag, AActor* Subject, float Magnitude = 0.f);

	/** Starts a persistent cue on ASC, located at Subject (also its instigator). */
	ANTATA_API void Add(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag, AActor* Subject, float Magnitude = 0.f);

	/** Ends a persistent cue started with Add. */
	ANTATA_API void Remove(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag);
}
