// Ninja Bear Studio Inc., all rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "FInputGameplayEventRequest.generated.h"

USTRUCT(BlueprintType)
struct NINJAINPUT_API FInputGameplayEventRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	FGameplayTag EventTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	float Magnitude = 0.0f;

	/** The input action is sent as the first optional object. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	TObjectPtr<const UInputAction> InputAction = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	TObjectPtr<const UObject> OptionalObject2 = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	FGameplayTagContainer InstigatorTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	FGameplayTagContainer TargetTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	bool bSendLocally = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay Event")
	bool bSendToServer = true;

	bool IsValid() const
	{
		return EventTag.IsValid();
	}
};