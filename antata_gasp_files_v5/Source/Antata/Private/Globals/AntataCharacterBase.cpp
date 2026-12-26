// Fill out your copyright notice in the Description page of Project Settings.


#include "Globals/AntataCharacterBase.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Globals/GlobalAttributeSet.h"
#include "Locomotion/AntataLocomotionComponent.h"

AAntataCharacterBase::AAntataCharacterBase()
{
	// Default Sub Objects: ASC and Attr set
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	
	Attributes = CreateDefaultSubobject<UGlobalAttributeSet>(TEXT("Attributes"));
	Locomotion = CreateDefaultSubobject<UAntataLocomotionComponent>(TEXT("Locomotion"));
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
	}
}

void AAntataCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	InitializeAbilitySystem();
}

void AAntataCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitializeAbilitySystem(); // again: the actor info has to pick up the new controller
}

void AAntataCharacterBase::UnPossessed()
{
	Super::UnPossessed();
	// Drop the old controller from the actor info. Skipped when the unpossess is part of destruction.
	if (AbilitySystemComponent && !IsActorBeingDestroyed()) AbilitySystemComponent->RefreshAbilityActorInfo();
}

void AAntataCharacterBase::InitializeAbilitySystem()
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
		InitializeAbilities();
	}
}

void AAntataCharacterBase::InitializeAbilities()
{
	if (bAbilitiesInitialized|| !AbilitySystemComponent)
	{
		return;
	}
	
	//Not sure if needed but still here.
	/*
	if (!HasAuthority())
	{
		return;
	}
	*/
	
	
	//Abilities on Startup
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : StartupAbilities)
	{
		// A component (CombatBrain) may have granted it already.
		if (AbilityClass && !AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass))
		{
			FGameplayAbilitySpec Spec(
				AbilityClass,
				1,
				INDEX_NONE,
				this
				);
			AbilitySystemComponent->GiveAbility(Spec);
		}
	}
	
	//Effects on Startup
	for (const TSubclassOf<UGameplayEffect>& EffectClass : StartupEffects)
	{
		if (EffectClass)
		{
			FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
			Context.AddSourceObject(this);
			
			FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(
				EffectClass,
				1.f,
				Context
				);
			if (Spec.IsValid())
			{
				AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(
					*Spec.Data.Get()
					);
			}
		}
	}
	bAbilitiesInitialized = true;
}
