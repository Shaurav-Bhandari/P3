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
struct FOnAttributeChangeData;

UCLASS()
class ANTATA_API AAntataCharacterBase : public ACharacter, public IAbilitySystemInterface

{
	GENERATED_BODY()
private:
	bool bAbilitiesInitialized = false;
	void AbilityPressed(int32 InputID);
	void AbilityReleased(int32 InputID);
	bool bMovementAttributesBound = false;
	void BindMovementAttributes();
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);
	void ApplyMoveSpeed(float NewSpeed);


public:
	// Sets default values for this character's properties
	AAntataCharacterBase();
	
	// IAbilitySystemInterface

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override
	{
		return AbilitySystemComponent;
	};
	virtual void PossessedBy(AController* NewController) override;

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
	// Called when the game starts or when spawned
	//virtual void BeginPlay() override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS") TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
	UPROPERTY() TObjectPtr<UGlobalAttributeSet> Attributes;

	/** Crouched walk speed as a fraction of the MoveSpeed attribute. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float CrouchSpeedRatio = 0.5f;
	
	//Grant Abilities using this function
	void InitializeAbilities();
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
