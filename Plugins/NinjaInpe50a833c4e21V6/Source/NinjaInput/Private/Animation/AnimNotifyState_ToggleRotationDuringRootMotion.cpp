// Ninja Bear Studio Inc., all rights reserved.
#include "Animation/AnimNotifyState_ToggleRotationDuringRootMotion.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

// ------------------------------------------------------------------
// UAnimNotifyState_ToggleRotationDuringRootMotion

UAnimNotifyState_ToggleRotationDuringRootMotion::UAnimNotifyState_ToggleRotationDuringRootMotion()
{
#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(211, 221, 197);
#endif
	
	bAllowRotationDuringState = true;
}

void UAnimNotifyState_ToggleRotationDuringRootMotion::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	const ACharacter* Owner = Cast<ACharacter>(MeshComp->GetOwner());
	if (!IsValid(Owner))
	{
		return;
	}

	UCharacterMovementComponent* Movement = Owner->GetCharacterMovement();
	if (!IsValid(Movement))
	{
		return;
	}

	const TWeakObjectPtr<UCharacterMovementComponent> MovementPtr = Movement;
	FRotationOverrideState* ExistingState = ActiveOverrides.Find(MovementPtr);
	if (ExistingState)
	{
		++ExistingState->ActiveCount;
		Movement->bAllowPhysicsRotationDuringAnimRootMotion = bAllowRotationDuringState;
		return;
	}

	if (Movement->bAllowPhysicsRotationDuringAnimRootMotion == bAllowRotationDuringState)
	{
		return;
	}

	FRotationOverrideState& NewState = ActiveOverrides.Add(MovementPtr);
	NewState.bOriginalValue = Movement->bAllowPhysicsRotationDuringAnimRootMotion;
	NewState.ActiveCount = 1;
	Movement->bAllowPhysicsRotationDuringAnimRootMotion = bAllowRotationDuringState;
}

void UAnimNotifyState_ToggleRotationDuringRootMotion::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	const ACharacter* Owner = Cast<ACharacter>(MeshComp->GetOwner());
	if (!IsValid(Owner))
	{
		return;
	}

	UCharacterMovementComponent* Movement = Owner->GetCharacterMovement();
	const TWeakObjectPtr<UCharacterMovementComponent> MovementPtr = Movement;
	FRotationOverrideState* State = IsValid(Movement) ? ActiveOverrides.Find(MovementPtr) : nullptr;
	if (!State)
	{
		return;
	}

	--State->ActiveCount;
	if (State->ActiveCount <= 0)
	{
		Movement->bAllowPhysicsRotationDuringAnimRootMotion = State->bOriginalValue;
		ActiveOverrides.Remove(MovementPtr);
	}
}

FString UAnimNotifyState_ToggleRotationDuringRootMotion::GetNotifyName_Implementation() const
{
	return "Toggle Rotation During Root Motion";
}

// ------------------------------------------------------------------
// UAnimNotifyState_BlockRotationDuringRootMotion

UAnimNotifyState_BlockRotationDuringRootMotion::UAnimNotifyState_BlockRotationDuringRootMotion()
{
	bAllowRotationDuringState = false;
}

FString UAnimNotifyState_BlockRotationDuringRootMotion::GetNotifyName_Implementation() const
{
	return "Block Rotation During Root Motion";
}
