// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpec.h"
#include "Globals/AntataAbilitySystemGlobals.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Stamina.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;

UENUM(BlueprintType)
enum class EGameStaminaRegenMode : uint8
{
	Continuous UMETA(DisplayName = "Continuous"), // Always ticks, no post-loss delay
	Delayed    UMETA(DisplayName = "Delayed"),    // Pauses for RegenDelay after any loss
	Disabled   UMETA(DisplayName = "Disabled")    // Never regenerates
};

//How an action will spend stamina
USTRUCT(BlueprintType)
struct ANTATA_API FGameStaminaSpendParams
{
	GENERATED_BODY()
	
	FGameStaminaSpendParams() = default;
	explicit FGameStaminaSpendParams(
		float InAmount,
		bool bInDefensive = false,
		bool bInAllowFinalPoint = false
	) : Amount(InAmount), bDefensive(bInDefensive), bAllowFinalPoint(bInAllowFinalPoint) {}
	
	//Positive Cost
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category= "Stamina") float Amount = 0.f;
	
	//DefensiveActions
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category= "Stamina") bool bDefensive = false;
	
	// If stamina < amount still allow and succeed in an action
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category= "Stamina") bool bAllowFinalPoint = false;
};


/**
 * Passive, always-on ability that runs the stamina loop for one character.
 * Auto-activates when granted. Add to StartupAbilities on AAntataCharacterBase.
 *
 *  Regen        : applies the regen GE (rate * multiplier * TimeScale), gated by mode and state tags
 *  Low state    : State.Stamina.Low with enter/exit hysteresis
 *  Exhaustion   : State.Stamina.Exhausted with separate enter/recover thresholds
 *  Reserve      : optional floor that only defensive actions may spend
 *
 * Other abilities use the static API below (spend / drain / query).
 */
UCLASS()
class ANTATA_API UGa_Stamina : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
	
public:
	UGa_Stamina();
	
	//Low Stamina State
	// the tag of stamina.low is applied at/below this point onwards
	UPROPERTY(EditDefaultsOnly, Category = "Stamina|Low", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowEnterFraction = 0.25f;

	//State.Stamina.Low is removed at or above this. Kept above LowEnterFraction at runtime.
	UPROPERTY(EditDefaultsOnly, Category = "Stamina", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowExitFraction = 0.40f;
	
	//Exhaustion state
	//Exhaustion Debuff is applied at/below this point. o is only when empty
	UPROPERTY(EditDefaultsOnly, Category = "Stamina|Exhaustion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExhaustEnterFraction = 0.0f;
	
	//Removal of debuff above this fraction
	UPROPERTY(EditDefaultsOnly, Category = "Stamina|Exhaustion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExhaustRecoverFraction = 0.25f;
	
	//abilities disabled when exhaustion is active:
	UPROPERTY(EditDefaultsOnly, Category = "Stamina|Exhaustion")
	FGameplayTagContainer CancelOnExhaustTags;
	
	//allow defensive action and stamina spends when on
	UPROPERTY(EditDefaultsOnly, Category="Stamina|Exhaustion")
	bool bDefensiveWorksWhileExhausted = false;
	
	//Regeneration
	UPROPERTY(EditDefaultsOnly, Category= "Stamina|Regen")
	EGameStaminaRegenMode RegenMode = EGameStaminaRegenMode::Delayed;
	
	//Delayed mode causes stamina regeneration to pause briefly after any loss.
	//Measured in character time: the real-clock delay is stretched by 1/TimeScale (floored by Stamina::MinDelayTimeScale)
	UPROPERTY(EditDefaultsOnly, Category= "Stamina|Regen", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RegenDelay = 1.0f;
	// if in delayed mode and is exhausted, increase
	UPROPERTY(EditDefaultsOnly, Category= "Stamina|Regen", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExhaustedRegenDelay = 2.0f;
	
	/** Regen is paused while the character has ANY of these tags (e.g. State.Combat). Empty = never blocked. */
	UPROPERTY(EditDefaultsOnly, Category = "Stamina|Regen")
	FGameplayTagContainer RegenBlockedStates;

	// Pause regen in these tags
	UPROPERTY(EditDefaultsOnly, Category= "Stamina|Regen")
	FGameplayTagContainer RegenOnlyInStates;
	
	//Reserve
	//Fraction Of MaxStamina only defensive actions can spend
	UPROPERTY(EditDefaultsOnly, Category= "Stamina|Reserve", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReserveFraction = 0.0f;
	
	//Abilities with these tags are cancelled when the stamina decreases below the reserve fraction
	UPROPERTY(EditDefaultsOnly, Category= "Stamina|Reserve")
	FGameplayTagContainer CancelAtReserveTags;
	
	//RunTime Controls
	/** Switch regen mode on this instance (e.g. from a rest state or a cutscene). */
	void SetRegenMode(EGameStaminaRegenMode NewMode);
 
	/** Finds the manager on this ASC and switches its regen mode. No-op if there is none. */
	static void SetRegenMode(UAbilitySystemComponent* ASC, EGameStaminaRegenMode NewMode);
 

	// Static API for other abilities
	// 
	//Raw check of stamina which ignores reserve and exhaustions
	static bool HasStamina(const UAbilitySystemComponent* AbilitySystemComponent, float Amount);
	
	static bool IsExhausted(const UAbilitySystemComponent* AbilitySystemComponent);
	static bool IsLow(const UAbilitySystemComponent* AbilitySystemComponent);
	
	//Stamina that an aciton can only use, i.e: stamina - reserved stamina
	static float GetSpendableStamina(const UAbilitySystemComponent* AbilitySystemComponent, bool bDefensive);
	
	//would stamina expenditure succeed? for activation checks
	static bool CanSpendStamina(const UAbilitySystemComponent* AbilitySystemComponent, const FGameStaminaSpendParams& Params);
	
	//Stant spend of stamina considering all exhaustion reserve and final-point rules. Nothing spent upon failure./
	static bool SpendStamina(UAbilitySystemComponent* AbilitySystemComponent, const FGameStaminaSpendParams& Params);
	
	//shorthand
	static bool SpendStamina(UAbilitySystemComponent* AbilitySystemComponent, float Amount);
	
	
	//continuous stamina drain per character-second (positive). The drain GE scales it by the owner's TimeScale every tick
	static FActiveGameplayEffectHandle StartDrain(UAbilitySystemComponent* AbilitySystemComponent, float PerSecond);
	
	//stops stamina drain. safe on invalid handles
	static void StopDrain(UAbilitySystemComponent* AbilitySystemComponent, FActiveGameplayEffectHandle& DrainHandle);
	
protected:
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	
private:
	//Event handlers
	void OnStaminaChanged(const FOnAttributeChangeData& Data);
	void OnMaxStaminaChanged(const FOnAttributeChangeData& Data);
	void OnGateTagChanged(const FGameplayTag Tag, int32 NewCount);
	
	//StateEvaluation
	void Reevaluate(UAbilitySystemComponent& AbilitySystemComponent, float Stamina);
	void UpdateLow(UAbilitySystemComponent& AbilitySystemComponent, float Stamina, float MaxStamina);
	void UpdateExhaustion(UAbilitySystemComponent& AbilitySystemComponent, float Stamina, float MaxStamina);
	void UpdateRegenState(UAbilitySystemComponent& AbilitySystemComponent);
	bool ShouldSuppressRegen(UAbilitySystemComponent& AbilitySystemComponent) const;
	void ApplyRegenDelay(UAbilitySystemComponent& AbilitySystemComponent, float Seconds);
	
	void RegisterGateTags(UAbilitySystemComponent& AbilitySystemComponent);
	void UnRegisterGateTags(UAbilitySystemComponent& AbilitySystemComponent);
	
	static UGa_Stamina* FindManager(const UAbilitySystemComponent* AbilitySystemComponent);
	static const UGa_Stamina* GetConfig(const UAbilitySystemComponent* AbilitySystemComponent);
	
	FActiveGameplayEffectHandle RegenHandle;
	FActiveGameplayEffectHandle RegenDelayHandle;
	FActiveGameplayEffectHandle RegenSuppressHandle;
	FActiveGameplayEffectHandle LowHandle;
	FActiveGameplayEffectHandle ExhaustedHandle;
	
	FDelegateHandle StaminaChangedHandle;
	FDelegateHandle MaxStaminaChangedHandle;
	TArray<TPair<FGameplayTag, FDelegateHandle>> GateTagHandles;
};