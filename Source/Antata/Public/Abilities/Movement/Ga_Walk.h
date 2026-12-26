#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Walk.generated.h"

/** Walk toggle: holds State.Movement.Walking while active. */
UCLASS()
class ANTATA_API UGa_Walk : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_Walk();
	virtual bool IsToggleInput() const override { return true; }
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
};
