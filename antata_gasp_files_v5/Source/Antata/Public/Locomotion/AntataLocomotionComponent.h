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

/**
 * GASP-style CMC driver shared by player, enemies and NPCs.
 * GAS stays in charge: ability tags pick the gait, the MoveSpeed attribute scales it.
 * Every speed is (X = forward, Y = strafe, Z = backward).
 */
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
	/** Gait used when no ability asks for another (Walk or Run). Sprint is refused: it must go through the ability, which pays stamina. */
	UFUNCTION(BlueprintCallable, Category = "Locomotion") void SetDefaultGait(EAntataGait NewGait)
	{
		DefaultGait = NewGait == EAntataGait::Sprint ? EAntataGait::Run : NewGait;
	}
	/** Temporary gait for one system (Walk or Run). The latest setter owns it; only the owner removes it, revealing the default. */
	void SetGaitOverride(const UObject* Owner, EAntataGait NewGait)
	{
		GaitOwner = Owner;
		GaitOverride = NewGait == EAntataGait::Sprint ? EAntataGait::Run : NewGait;
	}
	void ClearGaitOverride(const UObject* Owner) { if (GaitOwner == Owner) GaitOwner.Reset(); }
	/** True when the standing capsule fits where the character is now. */
	bool HasStandingRoom() const;
	/** Swap the whole animation set (weapon drawn, etc). */
	UFUNCTION(BlueprintCallable, Category = "Locomotion") void SetAnimSet(FGameplayTag NewSet) { AnimSet = NewSet; }
	/** One-off action such as vault or mantle. The latest setter owns the slot, and only the owner can clear it. */
	void SetActionTag(const UObject* Owner, FGameplayTag NewAction) { ActionOwner = Owner; ActionTag = NewAction; }
	void ClearActionTag(const UObject* Owner) { if (ActionOwner == Owner) { ActionTag = FGameplayTag(); ActionOwner.Reset(); } }

	UPROPERTY(BlueprintAssignable, Category = "Locomotion") FOnAnimTagsChanged OnAnimTagsChanged;

protected:
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector WalkSpeeds = FVector(200.0, 180.0, 150.0);
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector RunSpeeds = FVector(500.0, 350.0, 300.0);
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector SprintSpeeds = FVector(700.0, 700.0, 700.0);
	UPROPERTY(EditAnywhere, Category = "Speeds") FVector CrouchSpeeds = FVector(225.0, 200.0, 180.0);

	UPROPERTY(EditAnywhere, Category = "Tuning") float MaxAcceleration = 800.f;
	/** Acceleration reached at top sprint speed. */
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
