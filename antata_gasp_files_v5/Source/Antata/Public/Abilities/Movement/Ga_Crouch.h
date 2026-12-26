#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Crouch.generated.h"

class ACharacter;

/** GAS crouch toggle/hold using CharacterMovement's actual crouch collision and overhead checks. */
UCLASS()
class ANTATA_API UGa_Crouch : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	virtual bool IsHoldInput() const override { return !bToggle; }
	virtual bool IsToggleInput() const override { return bToggle; }
	UGa_Crouch();
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Crouch") bool bToggle = true;

private:
	void RequestStand();
	void CancelStandRequest();
	void PollStand();
	ACharacter* GetCharacter() const;
	FTimerHandle StandPollHandle;
	bool bStandRequested = false;
	static constexpr float StandPollInterval = 0.05f;
};
