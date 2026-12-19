// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeter/CoreCombatStateTags.h"

namespace CoreCombatStateTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodging,      "State.Combat.Dodging",      "Owner is dodging (held for the whole dodge ability).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Ducking,      "State.Combat.Ducking",      "Owner is ducking (held for the whole duck ability). Damage marked Damage.High is ignored.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Combat.Invulnerable", "Owner ignores all incoming damage for a short timed window.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Vaulting,     "State.Combat.Vaulting",     "A dodge has passed through at least one enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Echo,         "State.Combat.Echo",         "Marks the player's temporal echo so it is never treated as an enemy.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_VaultSuccess, "Event.Combat.VaultSuccess", "A dodge passed through an enemy. Target = that enemy.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_High,        "Damage.High",               "Asset tag for damage effects that come from a high attack.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_InvulnerableSeconds, "Data.Combat.InvulnerableSeconds", "SetByCaller: seconds of invulnerability.");
}
