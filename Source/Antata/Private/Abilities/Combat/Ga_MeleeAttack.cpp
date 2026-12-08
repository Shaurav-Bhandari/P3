// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/Ga_MeleeAttack.h"

#include "Abilities/Combat/CoreCombatTags.h"

UGa_MeleeAttack::UGa_MeleeAttack()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_Attack_Light);
	SetAssetTags(AssetTags); 
	// Light pressed inside a heavy/air combo window takes over from it.
	CancelOnEntry.AddTag(TAG_Ability_Attack_Heavy);
	CancelOnEntry.AddTag(TAG_Ability_Attack_Air);

}
