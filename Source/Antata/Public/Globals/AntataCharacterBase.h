// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "AntataCharacterBase.generated.h"


class UAbilitySystemComponent;
class UGlobalAttributeSet;
class UGameplayAbility;
class UInputAction;
class UInputMappingContext;
class UGameplayEffect;
class UAntataLocomotionComponent;

UCLASS()
class ANTATA_API AAntataCharacterBase : public ACharacter, public IAbilitySystemInterface

{
	GENERATED_BODY()
private:
	bool bAbilitiesInitialized = false;
	void AbilityPressed(int32 InputID);
	void AbilityReleased(int32 InputID);


public:
	// Sets default values for this character's properties
	AAntataCharacterBase();
	
	// IAbilitySystemInterface

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override
	{
		return AbilitySystemComponent;
	};
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;

	//Startup config
	// Ability(es) granted to player during startup
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|Startup")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;
	
	//Effect(s) granted during startup
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|Startup")
	TArray<TSubclassOf<UGameplayEffect>> StartupEffects;
	
	/**
	 * Posture abilities every combatant needs. Granted automatically in InitializeAbilities (after StartupAbilities) unless
	 * StartupAbilities already contains this class or a child of it. Set a Blueprint subclass to tune montage/durations,
	 * or clear the slot to opt a character out.
	 */
	
	
protected:
	/** Initializes ASC actor info and startup abilities/effects for pawns before or after possession. */
	virtual void BeginPlay() override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS") TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
	UPROPERTY() TObjectPtr<UGlobalAttributeSet> Attributes;
	/** Drives CharacterMovement from gait/state tags and publishes Anim.* tags for animation/chooser consumers. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Movement") TObjectPtr<UAntataLocomotionComponent> Locomotion;
	
	//Grant Abilities using this function
	void InitializeAbilities();
	void InitializeAbilitySystem();
	/*
	//Input Mappings
	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputMappingContext> InputMappingContext;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> DodgeAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> RollAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> ParryAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> StrafeAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> MoveAction;
*/

public:
	// Called every frame
	//virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	//virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
};
