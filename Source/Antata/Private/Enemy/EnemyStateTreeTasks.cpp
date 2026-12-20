#include "Enemy/EnemyStateTreeTasks.h"
#include "Enemy/EnemyBrain.h"
#include "AIController.h"
#include "GameFramework/Pawn.h"

namespace
{
	UEnemyBrain* EnemyBrainOf(AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<UEnemyBrain>() : nullptr;
	}

	EStateTreeRunStatus EnemyToStatus(EBrainRun R)
	{
		switch (R)
		{
		case EBrainRun::Running:   return EStateTreeRunStatus::Running;
		case EBrainRun::Succeeded: return EStateTreeRunStatus::Succeeded;
		default:                   return EStateTreeRunStatus::Failed;
		}
	}
}

// ---- Evaluator ----

void FEnemyEval_Taunt::TreeStart(FStateTreeExecutionContext& Context) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	const UEnemyBrain* Brain = EnemyBrainOf(D.Actor);
	D.bTauntReady = Brain && Brain->WantsToTaunt();
}

void FEnemyEval_Taunt::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	const UEnemyBrain* Brain = EnemyBrainOf(D.Actor);
	D.bTauntReady = Brain && Brain->WantsToTaunt();
}

// ---- Task ----

EStateTreeRunStatus FEnemyTask_Taunt::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	UEnemyBrain* Brain = EnemyBrainOf(D.Actor);
	if (!Brain) return EStateTreeRunStatus::Failed;

	if (const APawn* Pawn = Cast<APawn>(D.Actor))
	{
		if (AAIController* AIC = Cast<AAIController>(Pawn->GetController())) AIC->StopMovement();
	}
	return Brain->StartTaunt() ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FEnemyTask_Taunt::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	UEnemyBrain* Brain = EnemyBrainOf(Context.GetInstanceData(*this).Actor);
	return Brain ? EnemyToStatus(Brain->TickTaunt(DeltaTime)) : EStateTreeRunStatus::Failed;
}

void FEnemyTask_Taunt::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	if (UEnemyBrain* Brain = EnemyBrainOf(Context.GetInstanceData(*this).Actor)) Brain->AbortTaunt();
}
