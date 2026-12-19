#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "CombatAIController.generated.h"

class UStateTreeAIComponent;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;
class UCombatBrain;

/**
 * Generic NPC controller: StateTree host + perception + hostility-based target selection.
 * Use directly for allies/neutrals or subclass (AEnemyAIController). Create a BP subclass and assign
 * the StateTree asset on the StateTreeAI component (schema: StateTreeAIComponentSchema).
 *
 * Who is a valid target?
 *   - actors the team solver rates Hostile (give enemy and ally controllers different TeamIds), or
 *   - the human-controlled pawn, if bHostileToPlayer (players have no team by default).
 * The current target is kept while it is perceived, hostile and alive; otherwise the nearest valid one is picked.
 */
UCLASS()
class ANTATA_API ACombatAIController : public AAIController
{
	GENERATED_BODY()
public:
	ACombatAIController();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI") TObjectPtr<UStateTreeAIComponent> StateTreeAI;

	/** 255 = no team. Enemies and allies need different ids so they rate each other Hostile. */
	UPROPERTY(EditAnywhere, Category = "AI|Team") uint8 TeamId = 255;
	/** Treat the human-controlled pawn as hostile (enemy controllers set this). */
	UPROPERTY(EditAnywhere, Category = "AI|Team") bool bHostileToPlayer = false;
	/** Seconds after nothing valid is perceived before the brain drops its target. */
	UPROPERTY(EditAnywhere, Category = "AI") float LoseTargetDelay = 3.f;
	/** How often the target is re-evaluated (also reacts instantly to perception events). */
	UPROPERTY(EditAnywhere, Category = "AI") float TargetRefreshInterval = 0.5f;

	/** Override for custom rules (factions, quest flags, disguises...). */
	virtual bool IsValidTarget(const AActor* Other) const;

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:
	UFUNCTION() void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);
	void RefreshTarget();

	UPROPERTY() TObjectPtr<UAISenseConfig_Sight> SightConfig;
	UPROPERTY() TObjectPtr<UAISenseConfig_Hearing> HearingConfig;
	TWeakObjectPtr<UCombatBrain> Brain;
	FTimerHandle LoseTargetTimer;
	FTimerHandle RefreshTimer;
};
