// Fill out your copyright notice in the Description page of Project Settings.


#include "Globals/AntataCharacterBase.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Globals/GlobalAttributeSet.h"

AAntataCharacterBase::AAntataCharacterBase()
{
	// Default Sub Objects: ASC and Attr set
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	
	Attributes = CreateDefaultSubobject<UGlobalAttributeSet>(TEXT("Attributes"));
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
	}
}

void AAntataCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
		InitializeAbilities();
		BindMovementAttributes();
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
		if (AbilityClass)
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

void AAntataCharacterBase::BindMovementAttributes()
{
	if (bMovementAttributesBound || !AbilitySystemComponent) return;

	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UGlobalAttributeSet::GetMoveSpeedAttribute())
		.AddUObject(this, &AAntataCharacterBase::OnMoveSpeedChanged);
	bMovementAttributesBound = true;
	ApplyMoveSpeed(AbilitySystemComponent->GetNumericAttribute(UGlobalAttributeSet::GetMoveSpeedAttribute()));
}

void AAntataCharacterBase::OnMoveSpeedChanged(const FOnAttributeChangeData& Data)
{
	ApplyMoveSpeed(Data.NewValue);
}

void AAntataCharacterBase::ApplyMoveSpeed(float NewSpeed)
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = NewSpeed;
		Movement->MaxWalkSpeedCrouched = NewSpeed * CrouchSpeedRatio;
	}
}
