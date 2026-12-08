// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_PostureBreak.generated.h"

class UAnimMontage;

/**
 * Triggered by Event.Posture.Broken. Staggers the owner (State.PostureBroken for the whole ability), resets posture
 * to 0 when the stagger ends. Granted automatically by AAntataCharacterBase (PostureBreakAbility).
 * While a deathblow has claimed the owner, the stagger is held open (up to MaxClaimExtension) so the victim cannot
 * stand up mid-execution.
 */
UCLASS()
class ANTATA_API UGa_PostureBreak : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_PostureBreak();
	
	UPROPERTY(EditDefaultsOnly, Category= "Posture") float BreakDuration = 3.f;
	UPROPERTY(EditDefaultsOnly, Category= "Posture") TObjectPtr<UAnimMontage> BreakMontage;
	
	//Hard Cap set on how long a deathblow clam may extend the stagger
	UPROPERTY(EditDefaultsOnly, Category= "Posture") float MaxClaimExtension = 6.f;
	
protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	
private:
	bool StartBreakTimer(float Duration);
	UFUNCTION() void OnBreakFinished();
	
	static constexpr float ClaimPollInterval = 0.1f;
	float ClaimExtensionElapsed = 0.f;
};
