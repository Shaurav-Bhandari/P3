// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Posture/PostureTags.h"

DEFINE_LOG_CATEGORY(LogPosture);

UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Block,            "Ability.Block");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_PostureBreak,     "Ability.PostureBreak");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Deathblow,        "Ability.Deathblow");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_StaggerBlow,     "Ability.StaggerBlow");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Blocking,           "State.Blocking");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Deflecting,         "State.Deflecting");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_PostureBroken,      "State.PostureBroken");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Posture_Broken,     "Event.Posture.Broken");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Posture_Deflected,  "Event.Posture.Deflected");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Posture_Blocked,    "Event.Posture.Blocked");
UE_DEFINE_GAMEPLAY_TAG(TAG_Data_PostureDamage,       "Data.PostureDamage");
