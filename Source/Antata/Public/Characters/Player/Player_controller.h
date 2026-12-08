// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Player_controller.generated.h"

class UInputMappingContext;
/**
 * 
 */
UCLASS()
class ANTATA_API APlayer_controller : public APlayerController
{
	GENERATED_BODY()
public:
	APlayer_controller();
	
	//Mappping context for inputs during runtime
	UFUNCTION(BlueprintCallable, Category="Input") void AddMappingContext(const UInputMappingContext* Context, int32 Priority = 0);
	
	//remove mapping context during runtime
	UFUNCTION(BlueprintCallable, Category="Input") void RemoveMappingContext(const UInputMappingContext* Context);
	
	//Switch between gameplay and UI. Essentially used for pausing and unpausing the game and on the UI creens
	UFUNCTION(BlueprintCallable, Category="Input") void SetGameplayInputMode(bool bGameplay);
	
protected:
	virtual void BeginPlay() override;
	
	//Contexts Applied during Startups
	UPROPERTY(EditDefaultsOnly, Category="Input") TArray<TObjectPtr<UInputMappingContext>> MappingContexts;
	
	//camera pitch limits. Necessary to prevent UnConventional Camera Movements.
	UPROPERTY(EditDefaultsOnly, Category="Camera") float ViewPitchMin = -70.f ;
	UPROPERTY(EditDefaultsOnly, Category=Camera) float ViewPitchMax = 50.f ;
};
