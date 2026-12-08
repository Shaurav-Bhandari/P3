// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"
 
namespace CoreTimeTags
{
	// States (granted by the TimeScale GEs while active)
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Slowed);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Stopped);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Hasted);
 
	// SetByCaller key for the field's raw time scale
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Scale);
}
 
