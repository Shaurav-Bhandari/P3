#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Parkour.generated.h"

class ACharacter;
class UAnimMontage;
class UPrimitiveComponent;

enum class EParkourAction : uint8
{
	None,
	Vault,
	LowMantle,
	HighMantle
};

struct FParkourPlan
{
	EParkourAction Action = EParkourAction::None;
	FVector EdgeLocation = FVector::ZeroVector;
	FVector LandLocation = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	float LedgeHeight = 0.f;
	TWeakObjectPtr<UPrimitiveComponent> Obstacle;
};

/** Vault and mantle ability using authored root-motion montages and Motion Warping. */
UCLASS()
class ANTATA_API UGa_Parkour : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_Parkour();
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Animation") TObjectPtr<UAnimMontage> VaultMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Animation") TObjectPtr<UAnimMontage> LowMantleMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Animation") TObjectPtr<UAnimMontage> HighMantleMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Animation") FName EdgeWarpTarget = TEXT("ParkourEdge");
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Animation") FName LandWarpTarget = TEXT("ParkourLand");
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0")) float ScanDistance = 70.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0")) float MinLedgeHeight = 50.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0")) float MaxVaultHeight = 120.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0")) float MaxLowMantleHeight = 130.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0")) float MaxLedgeHeight = 220.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0")) float MaxVaultDepth = 80.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0")) float MaxVaultDrop = 100.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection", meta = (ClampMin = "0.0", ClampMax = "90.0")) float MaxApproachAngle = 50.f;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection") bool bAllowWhileFalling = true;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Detection") TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;
	UPROPERTY(EditDefaultsOnly, Category = "Parkour|Debug") bool bDebugDraw = false;

private:
	bool FindTraversal(const ACharacter* Character, FParkourPlan& OutPlan) const;
	bool FindVaultLanding(const ACharacter* Character, const FVector& Edge, const FVector& Into, float FeetZ, FVector& OutLand) const;
	bool HasRoomForCapsule(const ACharacter* Character, const FVector& FeetLocation, bool bStandingHeight = true) const;
	/** If the traversal ends inside geometry, move the capsule to a tested clear spot, if there is one. */
	void ResolveEmbeddedCapsule(ACharacter* Character, bool bAborted) const;
	UAnimMontage* GetMontageFor(EParkourAction Action) const;
	void RestoreMovement(ACharacter* Character);
	UFUNCTION() void OnMontageFinished();
	UFUNCTION() void OnMontageAborted();

	FParkourPlan ActivePlan;
	bool bMovementOverridden = false;
	FVector StartFeet = FVector::ZeroVector;
};
