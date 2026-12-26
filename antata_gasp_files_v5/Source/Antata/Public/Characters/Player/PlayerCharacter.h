// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "GameFramework/SpringArmComponent.h"
#include "Globals/AntataCharacterBase.h"
#include "PlayerCharacter.generated.h"

/**
 * 
 */

struct FInputActionValue;
struct FGameplayEventData;
class UCameraComponent;
class URewindGainTable;



UENUM(BlueprintType)
enum class EPlayerLocomotionState : uint8 {
	Idle,
	Move,
	Crouch,
	Jump,
	Fall
};

USTRUCT(BlueprintType)
struct FPlayerGameplayAbilityInputBinding
{
	GENERATED_BODY()
 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Action = nullptr;
 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	FGameplayTag InputTag;
};

/**
 * How one ability input behaves when the character may be busy. Abilities are found by their own InputTag (as before), so a
 * rule only describes priority and buffering. An input with NO rule keeps the original direct behavior.
 */
USTRUCT(BlueprintType)
struct FPlayerInputRule
{
	GENERATED_BODY()
	/** Matches UAntataGameplayAbilityBase::InputTag and the tag used in GameplayAbilityInputBindings. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	FGameplayTag InputTag;
 
	/** Higher wins. An exclusive press can start over a running exclusive action only if its priority is strictly higher. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Priority", meta = (ClampMin = "0"))
	int32 Priority = 0;
 
	/** Seconds a press that cannot run yet is remembered. 0 = never buffered (dropped if it cannot run now). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Priority", meta = (ClampMin = "0.0"))
	float BufferTime = 0.2f;
 
	/** Exclusive = one "action" slot (attack, dodge, parry). Non-exclusive = runs alongside everything (buffs such as Self Haste). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Priority")
	bool bExclusive = true;
 
	/** Exclusive only: when this starts over a running action, cancel that action. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Priority", meta = (EditCondition = "bExclusive"))
	bool bCancelsRunning = true;
 
	/** Exclusive only: may a higher-priority input take over while THIS one is running? */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Priority", meta = (EditCondition = "bExclusive"))
	bool bInterruptible = true;
 
	/** Exclusive only: owner-tag conditions for being interrupted (e.g. require State.Attack.Cancelable). Empty = always. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Priority", meta = (EditCondition = "bExclusive"))
	FGameplayTagRequirements InterruptibleWhen;
 
	/** Owner-tag conditions for this rule to apply at all. Empty = always. Several rules may share one InputTag; the first that applies is used. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	FGameplayTagRequirements ActivateWhen;
 
	/** Pressing the same input while this action runs goes straight to the running ability (combo chaining). Off = buffer it as a new activation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	bool bForwardRepeatPress = true;
	
};



UCLASS()
class ANTATA_API APlayerCharacter : public AAntataCharacterBase
{
	GENERATED_BODY()
public:
	APlayerCharacter();
	
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaTime) override;
	virtual void UnPossessed() override;
	
	UFUNCTION(BlueprintPure, Category = "Movement") bool IsStrafing() const;
	UFUNCTION(BlueprintPure) EPlayerLocomotionState GetLocomotionState() const { return CurrentState; };
	
	// Drop all inputs that was entered in the buffer. use of this function is viable in cases where the playuer dies or is in a cutscene
	UFUNCTION(BlueprintCallable, Category="Input") void ClearInputBuffer();
protected:
	//virtual void BeginPlay() override;
	//virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//Camera
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera") TObjectPtr<USpringArmComponent> CameraBoom;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera") TObjectPtr<UCameraComponent> FollowCamera;
	
	
	//Inputs
	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputMappingContext> InputMappingContext;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> StrafeAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category= "Input|Abilities") TArray<FPlayerGameplayAbilityInputBinding> GameplayAbilityInputBindings; 
	
	/**
	 * RewindFP awards per success event (parry success, aggressive actions...). Event-driven only: with no table, or no
	 * entry for an event, nothing is awarded. See RewindFP.h for the rules.
	 */
//	UPROPERTY(EditDefaultsOnly, Category = "Rewind") TObjectPtr<URewindGainTable> RewindGainTable;
 
	/** Priority and buffering per ability input. Inputs without a rule behave exactly as before. */
	UPROPERTY(EditDefaultsOnly, Category = "Input|Priority") TArray<FPlayerInputRule> InputRules;
 
	/** Most presses remembered at once; the oldest is dropped first. */
	UPROPERTY(EditDefaultsOnly, Category = "Input|Priority", meta = (ClampMin = "1", ClampMax = "16")) int32 MaxBufferedInputs = 4;
 
	/** Seconds between retries of the best buffered press, so one blocked by cost/cooldown is not retried every frame. */
	UPROPERTY(EditDefaultsOnly, Category = "Input|Priority", meta = (ClampMin = "0.0")) float InputRetryInterval = 0.04f;
	
	
	// Handler Functions:
	void Move(const FInputActionValue& Value);
	void DoLook(const FInputActionValue& Value);
	//void SprintStarted();
	//void SprintCompleted();
	void Strafe	();
	
	void AbilityTagPressed(FGameplayTag InputTag);
	void AbilityTagReleased(FGameplayTag InputTag);


private:
	bool bIsSprinting = false;
	//bool bIsCrouching = false;
	
	EPlayerLocomotionState EvaluateState() const;
	EPlayerLocomotionState CurrentState = EPlayerLocomotionState::Idle;
	bool bLastLoggedStrafing = false;
	
	// --- Rewind FP ---
	void OnRewindEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);
	FDelegateHandle RewindEventHandle;
	FGameplayTagContainer RewindEventTags;
	TMap<int32, double> RewindEntryLastGain; // table entry index -> world time of its last award
 
	// --- Input priority ---
	struct FBufferedInput
	{
		int32 RuleIndex = INDEX_NONE;
		double Time = 0.0;
		bool bReleased = false; // key came up while waiting
	};
 
	bool HasInputRule(const FGameplayTag& InputTag) const;
	int32 FindInputRule(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnedTags) const;
	bool ActivateByInput(const FGameplayTag& InputTag, FGameplayAbilitySpecHandle* OutStarted = nullptr, bool bForwardToActive = true, bool bFirstOnly = false);
	void ForwardPressToActive(const FGameplayTag& InputTag);
	bool TryRunRule(int32 RuleIndex);
	void EnqueueInput(int32 RuleIndex);
	void RefreshActiveInput();
	void ProcessInputBuffer();
	bool IsBufferedFor(const FBufferedInput& Pending, const FGameplayTag& InputTag) const;
	void DiscardBuffered(const FGameplayTag& InputTag);
	bool IsToggleInput(const FGameplayTag& InputTag) const;
 
	/** The exclusive action started through a rule and still running. */
	struct FActiveAction
	{
		int32 RuleIndex = INDEX_NONE;
		FGameplayAbilitySpecHandle Handle;
	};
	/** Running exclusive abilities, oldest first. The last one owns the action slot. */
	TArray<FActiveAction> ActiveActions;
	TArray<FBufferedInput> InputBuffer;
	double NextInputRetryTime = 0.0;
};
