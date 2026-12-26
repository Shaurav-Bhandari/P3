// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AttackSetData.h"
#include "GameplayAbilitySpec.h"
#include "GameplayAbilitySpecHandle.h"
#include "Globals/AntataAbilitySystemGlobals.h"
#include "Abilities/Stamina/Ga_Stamina.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Abilities/Posture/PostureCombatLibrary.h"
#include "Ga_ComboBase.generated.h"


struct FGameplayEventData;
class UAbilityTask_PlayMontageAndWait;
class UAnimMontage;
class UGameplayEffect;
class UAbilitySystemComponent;

/**
 * Data-driven attack sequence. One activation = one chain.
 * - Plays nodes from a UAttackSetData; the same attack input chains to the next node.
 * - Order-dependence: nodes grant context tags; other attack GAs pick their entry node from those tags.
 * - Subclass only sets tags / defaults (see GA_MeleeAttack). Heavy, air, etc. reuse this with their own data asset.
 */

UCLASS(Abstract)
class ANTATA_API UGa_ComboBase : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_ComboBase();
	
	bool IsStaleWindowEvent(const FGameplayEventData& Payload) const;
	
	UPROPERTY(EditDefaultsOnly, Category= "Combo" ) TObjectPtr<UAttackSetData> AttackSet;
	
	// Input buffer till the attack combo chain is valid.
	UPROPERTY(EditDefaultsOnly, Category= " Combo") float InputBufferTime = 0.4f;
	
	// abilities that will be cancelled when this ability entry is triggered. Done using tags. Done after entry selection so their context tags are still readable
	UPROPERTY(EditDefaultsOnly, Category= "Combo") FGameplayTagContainer CancelOnEntry;
	
	/** Needs a SetByCaller magnitude on Data.Damage. Per-node DamageEffectOverride wins. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat") TSubclassOf<UGameplayEffect> DamageEffectClass;
 
	/** Attribute drained by node StaminaCost. Leave unset for free attacks. */
	//UPROPERTY(EditDefaultsOnly, Category = "Combat") FGameplayAttribute CostAttribute;
 
	UPROPERTY(EditDefaultsOnly, Category = "Combat") TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Pawn;

	protected:
	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, 
		const FGameplayTagContainer* TargetTags = nullptr, 
		FGameplayTagContainer* OptionalRelevantTags = nullptr
	) const override;
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle, 
		const FGameplayAbilityActorInfo* ActorInfo, 
		const FGameplayAbilityActivationInfo ActivationInfo, 
		const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility, bool bWasCancelled) override;
 
	// ---- Extension points ----
	virtual bool CanAffordNode(const FAttackNode& Node, const UAbilitySystemComponent* ASC) const;
	virtual void PayNodeCost(const FAttackNode& Node);
	virtual void OnNodeStarted(int32 NodeIndex, const FAttackNode& Node) {}
	/** Server only. Default: applies damage GE (SetByCaller Data.Damage) + node OnHitEffects. */
	virtual void OnHitTarget(const FAttackNode& Node, UAbilitySystemComponent* TargetASC, const FHitResult& Hit, float Scale);
	virtual UAttackSetData* ResolveAttackSet(const FGameplayAbilityActorInfo* ActorInfo) const;

	int32 GetCurrentNode() const { return CurrentNode; }

	/** AI-facing wrapper that advances the same combo graph without duplicating its input logic. */
	UFUNCTION(BlueprintCallable, Category = "Combo") void RequestAdvance();
 
private:
	void StartNode(int32 NodeIndex);
	bool PlayNodeMontage(const FAttackNode& Node);
	bool TryAdvance();
	void ClearNodeState();
	void ListenForInput();
	bool IsCurrentMontageActive() const;
	void ListenForEvent(const FGameplayTag& Tag, bool bHit, bool bOpen);
 
	UFUNCTION() void OnInputPressed(float TimeWaited);
	UFUNCTION() void OnHitEvent(FGameplayEventData Payload);
	UFUNCTION() void OnWindowOpen(FGameplayEventData Payload);
	UFUNCTION() void OnWindowClose(FGameplayEventData Payload);
	UFUNCTION() 
	void OnMontageFinished();
	UFUNCTION() 
	void OnMontageInterrupted();
 
	int32 CurrentNode = INDEX_NONE;
	bool bWindowOpen = false;
	bool bInputBuffered = false;
	double BufferedTime = 0.0;
	FGameplayTagContainer AppliedNodeTags;
 
	UPROPERTY() TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;
	UPROPERTY() TObjectPtr<UAnimMontage> Current_Montage;

	UPROPERTY(EditDefaultsOnly, Category = "Combo|Equipment") bool bUseLoadoutAttackSet = false;
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Posture") FPostureRules PostureRules;
	UPROPERTY(Transient) TObjectPtr<UAttackSetData> ActiveAttackSet;
};
