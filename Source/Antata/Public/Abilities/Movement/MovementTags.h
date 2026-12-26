#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace MovementTags
{
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Movement_Sprint);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Movement_Crouch);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Movement_Parkour);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Movement_Walk);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Movement_Sprinting);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Movement_Crouching);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Movement_Parkour);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Movement_Walking);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_MoveSpeedMultiplier);
}
