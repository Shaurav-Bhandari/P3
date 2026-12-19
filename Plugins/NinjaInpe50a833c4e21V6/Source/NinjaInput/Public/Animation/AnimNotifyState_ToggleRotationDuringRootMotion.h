// Ninja Bear Studio Inc., all rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AnimNotifyState_ToggleRotationDuringRootMotion.generated.h"

class UCharacterMovementComponent;

/**
 * Allows (or blocks) input/control rotation during Root Motion.
 * 
 * This is done by changing the value for bAllowPhysicsRotationDuringAnimRootMotion, from the
 * owning character's Movement Component. The property will match "bAllowRotationDuringState".
 */
UCLASS(EditInlineNew , HideCategories = Object, CollapseCategories, meta = (DisplayName = "Toggle Rotation During Root Motion"))
class NINJAINPUT_API UAnimNotifyState_ToggleRotationDuringRootMotion : public UAnimNotifyState
{
	
	GENERATED_BODY()

public:

	UAnimNotifyState_ToggleRotationDuringRootMotion();
	
	// -- Begin Anim Notify State implementation
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;
	// -- End Anim Notify State implementation
	
protected:
	
	/** Defines if rotation is meant to be allowed or blocked while the state is active. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Toggle Rotation")
	bool bAllowRotationDuringState;
	
private:

	struct FRotationOverrideState
	{
		bool bOriginalValue = false;
		int32 ActiveCount = 0;
	};

	/** Rotation overrides currently active for each movement component using this notify. */
	TMap<TWeakObjectPtr<UCharacterMovementComponent>, FRotationOverrideState> ActiveOverrides;
	
};

/**
 * Blocks input/control rotation during Root Motion.
 * 
 * This is a convenience notify that extends "Toggle Rotation During Root Motion", 
 * setting the state to block rotation during root motion.
 */
UCLASS(EditInlineNew , HideCategories = Object, CollapseCategories, meta = (DisplayName = "Block Rotation During Root Motion"))
class NINJAINPUT_API UAnimNotifyState_BlockRotationDuringRootMotion : public UAnimNotifyState_ToggleRotationDuringRootMotion
{
	
	GENERATED_BODY()
	
public:
	
	UAnimNotifyState_BlockRotationDuringRootMotion();
	
	// -- Begin Anim Notify State implementation
	virtual FString GetNotifyName_Implementation() const override;
	// -- End Anim Notify State implementation	
	
};
