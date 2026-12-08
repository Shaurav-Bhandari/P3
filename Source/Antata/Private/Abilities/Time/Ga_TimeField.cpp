// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ga_TimeField.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Time/TimeFieldActor.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"


UGa_TimeField::UGa_TimeField()
{
	// Single player game only, same as Ga_Stamina and the combo GAs.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

void UGa_TimeField::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UWorld* World = GetWorld();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!World || !Avatar)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FTransform SpawnTransform(Avatar->GetActorLocation());
	const TSubclassOf<ATimeFieldActor> ClassToSpawn = FieldClass ? FieldClass : TSubclassOf<ATimeFieldActor>(ATimeFieldActor::StaticClass());

	ATimeFieldActor* NewField = World->SpawnActorDeferred<ATimeFieldActor>(
		ClassToSpawn, SpawnTransform, Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!NewField)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The ability owns the lifetime (so the field's own Duration stays 0): ending the ability removes the field.
	NewField->InitField(Avatar, FieldMode, Scale, Radius, /*Duration*/ 0.f);
	NewField->FinishSpawning(SpawnTransform);
	NewField->AttachToActor(Avatar, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Field = NewField;

	if (Duration > 0.f)
	{
		// World-timer delay: real time.
		if (UAbilityTask_WaitDelay* Delay = UAbilityTask_WaitDelay::WaitDelay(this, Duration))
		{
			Delay->OnFinish.AddDynamic(this, &UGa_TimeField::OnDurationElapsed);
			Delay->ReadyForActivation();
		}
	}
}

void UGa_TimeField::OnDurationElapsed()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_TimeField::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Releases every effect/registration the field holds, then destroys it.
	if (ATimeFieldActor* ActiveField = Field.Get())
	{
		ActiveField->Expire();
	}
	Field.Reset();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

//Concrete abilities

UGa_WorldSlow::UGa_WorldSlow()
{
	FieldMode = ETimeFieldMode::WorldSlow;
	Scale = 0.4f;
	Radius = 600.f;
	Duration = 6.f;
}

UGa_TimeStop::UGa_TimeStop()
{
	FieldMode = ETimeFieldMode::TimeStop;
	Radius = 500.f;
	Duration = 3.f;
}