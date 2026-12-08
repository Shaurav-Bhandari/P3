// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Stamina/CoreStaminaTags.h"


namespace CoreStaminaTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Low,             "State.Stamina.Low",             "Stamina below the low threshold (hysteresis: exits at a higher threshold)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Exhausted,    "State.Stamina.Exhausted",    "Stamina reached 0; recovers once stamina passes the recover threshold");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_RegenBlocked, "State.Stamina.RegenBlocked", "Stamina regen paused after spending");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_RegenSuppressed, "State.Stamina.RegenSuppressed", "Stamina regen paused by regen mode or state gating");
 
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Cost,          "Data.Stamina.Cost",          "SetByCaller: instant stamina change (negative to spend)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_DrainPerSecond, "Data.Stamina.DrainPerSecond", "SetByCaller: stamina change per second (negative). UGeMMC_StaminaDrain turns it into a per-tick amount scaled by TimeScale.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_RegenDelay,    "Data.Stamina.RegenDelay",    "SetByCaller: regen delay duration in seconds");

}