#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Sprint.generated.h"


/** Hold- or toggle-style sprint that sets State.Movement.Sprinting (read by the locomotion component) and spends stamina through UGa_Stamina. */
UCLASS()
class ANTATA_API UGa_Sprint : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	virtual bool IsHoldInput() const override { return bHoldToSprint; }
	virtual bool IsToggleInput() const override { return !bHoldToSprint; }
	UGa_Sprint();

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
	UPROPERTY(EditDefaultsOnly, Category = "Sprint") bool bHoldToSprint = true;
	UPROPERTY(EditDefaultsOnly, Category = "Sprint", meta = (ClampMin = "0.0")) float MovingSpeedThreshold = 50.f;
	UPROPERTY(EditDefaultsOnly, Category = "Sprint") bool bEndWhenIdle = false;
	UPROPERTY(EditDefaultsOnly, Category = "Sprint", meta = (EditCondition = "bEndWhenIdle", ClampMin = "0.0")) float IdleGraceTime = 0.35f;
	UPROPERTY(EditDefaultsOnly, Category = "Sprint|Stamina", meta = (ClampMin = "0.0")) float StaminaPerSecond = 20.f;
	UPROPERTY(EditDefaultsOnly, Category = "Sprint|Stamina", meta = (ClampMin = "0.0")) float MinStaminaToStart = 15.f;
	UPROPERTY(EditDefaultsOnly, Category = "Sprint|Stamina") bool bDrainFollowsTimeScale = true;

private:
	void TickSprint();
	void EndSprint();
	FTimerHandle TickHandle;
	float IdleTime = 0.f;
	static constexpr float TickInterval = 0.1f;
};
