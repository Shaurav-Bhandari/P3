// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/TimeDilationUtils.h"

#include "Abilities/Time/TimeFieldActor.h"
#include "Abilities/Time/TimeScalable.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Actor.h"

namespace
{
	/** True if something else is responsible for this actor's time, so the owner must not touch it. */
	bool HasOwnTimeAuthority(AActor* Actor)
	{
		return Actor->IsA<ATimeFieldActor>()
			|| UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor) != nullptr
			|| Actor->Implements<UTimeScalable>()
			|| Actor->FindComponentByInterface(UTimeScalable::StaticClass()) != nullptr;
	}
}

void FAttachedTimeDilation::Apply(const AActor* Root, float Scale)
{
	TArray<AActor*> Attached;
	if (Root)
	{
		Root->GetAttachedActors(Attached, /*bResetArray*/ true, /*bRecursivelyIncludeAttachedActors*/ true);
	}

	TArray<TWeakObjectPtr<AActor>> Now;
	TSet<const AActor*> CurrentActors;
	CurrentActors.Reserve(Attached.Num());
	for (AActor* Actor : Attached)
	{
		if (!IsValid(Actor) || HasOwnTimeAuthority(Actor)) continue;

		Actor->CustomTimeDilation = Scale;
		Now.Add(Actor);
		CurrentActors.Add(Actor);
	}

	// Detached since the last Apply: give them their normal time back.
	for (const TWeakObjectPtr<AActor>& Old : Dilated)
	{
		if (AActor* Actor = Old.Get(); Actor && !CurrentActors.Contains(Actor))
		{
			Actor->CustomTimeDilation = 1.f;
		}
	}

	Dilated = MoveTemp(Now);
}

void FAttachedTimeDilation::Release()
{
	for (const TWeakObjectPtr<AActor>& Old : Dilated)
	{
		if (AActor* Actor = Old.Get())
		{
			Actor->CustomTimeDilation = 1.f;
		}
	}
	Dilated.Reset();
}
