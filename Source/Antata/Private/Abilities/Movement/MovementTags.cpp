#include "Abilities/Movement/MovementTags.h"

namespace MovementTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_Sprint, "Ability.Movement.Sprint", "Identity tag of the sprint ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_Crouch, "Ability.Movement.Crouch", "Identity tag of the crouch ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_Parkour, "Ability.Movement.Parkour", "Identity tag of the parkour ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_Walk, "Ability.Movement.Walk", "Identity tag of the walk-toggle ability.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Movement_Sprinting, "State.Movement.Sprinting", "Owner is sprinting.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Movement_Crouching, "State.Movement.Crouching", "Owner is crouched through the GAS movement ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Movement_Parkour, "State.Movement.Parkour", "Owner is vaulting or mantling.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Movement_Walking, "State.Movement.Walking", "Walk toggle is active.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_MoveSpeedMultiplier, "Data.Movement.SpeedMultiplier", "SetByCaller: MoveSpeed multiplier.");
}
