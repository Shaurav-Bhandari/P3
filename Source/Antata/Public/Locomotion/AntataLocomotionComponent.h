#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "AntataLocomotionComponent.generated.h"

class ACharacter;
class UAbilitySystemComponent;
class UCharacterMovementComponent;

UENUM(BlueprintType)
enum class EAntataGait : uint8 { Walk, Run, Sprint };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnimTagsChanged, const FGameplayTagContainer&, AnimTags);

/** Gait-aware CharacterMovement driver; GAS tags select gait, MoveSpeed scales movement speed. */
UCLASS(ClassGroup = (Antata), meta = (BlueprintSpawnableComponent))
class ANTATA_API UAntataLocomotionComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAntataLocomotionComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn) override;

	UFUNCTION(BlueprintPure, Category = "Locomotion") EAntataGait GetGait() const { return Gait; }
	UFUNCTION(BlueprintPure, Category = "Locomotion") const FGameplayTagContainer& GetAnimTags() const { return AnimTags; }
	UFUNCTION(BlueprintPure, Category = "Locomotion") bool HasAnimTag(FGameplayTag Tag) const { return AnimTags.HasTag(Tag); }
	UFUNCTION(BlueprintPure, Category = "Locomotion") bool IsStrafing() const;
	UFUNCTION(BlueprintCallable, Category = "Locomotion") void SetStrafing(bool bNewStrafing) { bWantsStrafe = bNewStrafing; }
	UFUNCTION(BlueprintCallable, Category = "Locomotion") void SetDefaultGait(EAntataGait NewGait)
	{
		DefaultGait = NewGait == EAntataGait::Sprint ? EAntataGait::Run : NewGait;
	}
	void SetGaitOverride(const UObject* Owner, EAntataGait NewGait)
	{
		GaitOwner = Owner;
		GaitOverride = NewGait == EAntataGait::Sprint ? EAntataGait::Run : NewGait;
	}
	void ClearGaitOverride(const UObject* Owner) { if (GaitOwner == Owner) GaitOwner.Reset(); }
	bool HasStandingRoom() const;
	UFUNCTION(BlueprintCallable, Category = "Locomotion") void SetAnimSet(FGameplayTag NewSet) { AnimSet = NewSet; }
	void SetActionTag(const UObject* Owner, FGameplayTag NewAction) { ActionOwner = Owner; ActionTag = NewAction; }
	void ClearActionTag(const UObject* Owner) { if (ActionOwner == Owner) { ActionTag = FGameplayTag(); ActionOwner.Reset(); } }

	UPROPERTY(BlueprintAssignable, Category = "Locomotion") FOnAnimTagsChanged OnAnimTagsChanged;

protected:
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector WalkSpeeds = FVector(200.0, 180.0, 150.0);
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector RunSpeeds = FVector(500.0, 350.0, 300.0);
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector SprintSpeeds = FVector(700.0, 700.0, 700.0);
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector CrouchSpeeds = FVector(225.0, 200.0, 180.0);
	UPROPERTY(EditAnywhere, Category = "Tuning") float MaxAcceleration = 800.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float SprintAcceleration = 300.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float GroundFriction = 5.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float SprintFriction = 3.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float BrakingWithInput = 500.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float BrakingNoInput = 2000.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float RotationRateYaw = 540.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float JumpZVelocity = 500.f;
	UPROPERTY(EditAnywhere, Category = "Tuning") float AirControl = 0.25f;

private:
	bool HasOwnerTag(const FGameplayTag& Tag) const;
	void UpdateMovement();
	void UpdateAnimTags();
	UPROPERTY(Transient) TObjectPtr<ACharacter> Character;
	UPROPERTY(Transient) TObjectPtr<UCharacterMovementComponent> Movement;
	UPROPERTY(Transient) TObjectPtr<UAbilitySystemComponent> ASC;
	EAntataGait DefaultGait = EAntataGait::Run;
	EAntataGait Gait = EAntataGait::Run;
	bool bWantsStrafe = false;
	FGameplayTag AnimSet;
	FGameplayTag ActionTag;
	TWeakObjectPtr<const UObject> ActionOwner;
	TWeakObjectPtr<const UObject> GaitOwner;
	EAntataGait GaitOverride = EAntataGait::Walk;
	FGameplayTagContainer AnimTags;
};
