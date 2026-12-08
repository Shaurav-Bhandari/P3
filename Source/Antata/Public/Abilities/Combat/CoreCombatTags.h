// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"


UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Attack);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Attack_Light);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Attack_Heavy);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Attack_Air);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Attacking);          // held for the whole attack GA
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Attack_Cancelable);  // held while a ComboWindow notify state is open
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Attack_Hit);         // AnimNotify -> GA: run a hit pulse
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Attack_WindowOpen);  // NotifyState begin -> GA
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Attack_WindowClose); // NotifyState end -> GA
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Data_Damage);  