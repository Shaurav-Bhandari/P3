// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/CoreTimeTags.h"

namespace CoreTimeTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Slowed,  "State.Time.Slowed",  "Owner's TimeScale is being reduced by a slow or stop effect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Stopped, "State.Time.Stopped", "Owner is time-stopped (TimeScale effectively 0)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Hasted,  "State.Time.Hasted",  "Owner's TimeScale is being raised by a haste effect");
 
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Scale,    "Data.Time.Scale",    "SetByCaller: raw time scale of the source (<1 slow, 0 stop, >1 haste). Target TimeSense resists slows.");
}
 
