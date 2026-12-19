#pragma once

#include "CoreMinimal.h"
#include "AI/CombatAIController.h"
#include "NpcAIController.generated.h"

/**
 * Controller for non-hostile NPCs: the shared StateTree + perception host, friendly to the player, on the
 * NPC team (2). UNpcBrain finds the StateTree/perception components on whatever controller the pawn has,
 * so using this class is a convenience, not a requirement.
 */
UCLASS()
class ANTATA_API ANpcAIController : public ACombatAIController
{
	GENERATED_BODY()
public:
	ANpcAIController()
	{
		bHostileToPlayer = false;
		TeamId = 2;
	}
};
