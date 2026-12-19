#pragma once

#include "CoreMinimal.h"
#include "AI/CombatAIController.h"
#include "EnemyAIController.generated.h"

/**
 * Hostile NPC controller: the generic ACombatAIController, hostile to the human player, on the enemy team.
 * Allies use ACombatAIController directly (bHostileToPlayer = false, different TeamId).
 */
UCLASS()
class ANTATA_API AEnemyAIController : public ACombatAIController
{
	GENERATED_BODY()
public:
	AEnemyAIController()
	{
		bHostileToPlayer = true;
		TeamId = 1;
	}
};
