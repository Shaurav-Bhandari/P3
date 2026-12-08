// Fill out your copyright notice in the Description page of Project Settings.


#include "Characters/Player/Player_controller.h"

#include "EnhancedInputSubsystems.h"


APlayer_controller::APlayer_controller()
{
	bShowMouseCursor = false;
}

void APlayer_controller::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalPlayerController()) return;
	
	//Mapping Contexts
	for (int32 i = 0; i < MappingContexts.Num(); ++i)
		if (MappingContexts[i]) AddMappingContext(MappingContexts[i], i);

	//Set Pitch limits
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = ViewPitchMin;
		PlayerCameraManager->ViewPitchMax = ViewPitchMax;
	}
	SetGameplayInputMode(true);
}

void APlayer_controller::AddMappingContext(const UInputMappingContext* Context, int32 Priority)
{
	if (!Context) return;
	
	if (ULocalPlayer* LP = GetLocalPlayer())
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			Subsystem->AddMappingContext(Context, Priority);
}

void APlayer_controller::RemoveMappingContext(const UInputMappingContext* Context)
{
	if (!Context) return;
 
	if (ULocalPlayer* LP = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->RemoveMappingContext(Context);
		}
	}
}

void APlayer_controller::SetGameplayInputMode(bool bGameplay)
{
	if (bGameplay)
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
	else
	{
		bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}

}
