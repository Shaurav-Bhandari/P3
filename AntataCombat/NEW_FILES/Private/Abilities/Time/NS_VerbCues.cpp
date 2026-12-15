// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/NS_VerbCues.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	/** Every verb cue gets the same three facts: where, who caused it, and one number (what it means is in CoreVerbCueTags.h). */
	FGameplayCueParameters MakeParams(const FVector& Location, float Magnitude, AActor* Instigator)
	{
		FGameplayCueParameters Params;
		Params.Location = Location;
		Params.RawMagnitude = Magnitude;
		Params.Instigator = Instigator;
		Params.EffectCauser = Instigator;
		return Params;
	}
}

namespace VerbCues
{
	void Execute(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag, const FVector& Location, float Magnitude, AActor* Instigator)
	{
		if (!ASC || !CueTag.IsValid()) return;

		ASC->ExecuteGameplayCue(CueTag, MakeParams(Location, Magnitude, Instigator));
	}

	void Execute(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag, AActor* Subject, float Magnitude)
	{
		if (!Subject) return;

		Execute(ASC, CueTag, Subject->GetActorLocation(), Magnitude, Subject);
	}

	void Add(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag, AActor* Subject, float Magnitude)
	{
		if (!ASC || !CueTag.IsValid() || !Subject) return;

		ASC->AddGameplayCue(CueTag, MakeParams(Subject->GetActorLocation(), Magnitude, Subject));
	}

	void Remove(UAbilitySystemComponent* ASC, const FGameplayTag& CueTag)
	{
		if (!ASC || !CueTag.IsValid()) return;

		ASC->RemoveGameplayCue(CueTag);
	}
}
