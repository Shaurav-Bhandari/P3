#include "NPC/NpcStateTreeTasks.h"
#include "NPC/NpcBrain.h"
#include "Locomotion/AntataLocomotionComponent.h"
#include "AIController.h"
#include "GameFramework/Pawn.h"

namespace
{
	UNpcBrain* NpcBrainOf(AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<UNpcBrain>() : nullptr;
	}

	AAIController* NpcControllerOf(AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	}

	void Refresh(FNpcLifeEvalData& D)
	{
		const UNpcBrain* Brain = NpcBrainOf(D.Actor);
		if (!Brain)
		{
			AActor* Keep = D.Actor;
			D = FNpcLifeEvalData();
			D.Actor = Keep;
			return;
		}

		D.Lod = Brain->GetLod();
		D.bInCombat = Brain->IsInCombat();

		FVector Dest = FVector::ZeroVector;
		float Radius = 0.f;
		D.bHasActivity = Brain->GetActivityDestination(Dest, Radius);
		if (const FNpcRoutineEntry* Entry = Brain->GetCurrentActivity()) D.ActivityTag = Entry->ActivityTag;
		else D.ActivityTag = FGameplayTag();

		D.ActivityLocation = Dest;
		D.DistanceToActivity = D.bHasActivity ? FVector::Dist2D(D.Actor->GetActorLocation(), Dest) : 0.f;
		D.bAtActivity = D.bHasActivity && D.DistanceToActivity <= Radius;
	}
}

// ---- Evaluator ----

void FNpcEval_Life::TreeStart(FStateTreeExecutionContext& Context) const
{
	Refresh(Context.GetInstanceData(*this));
}

void FNpcEval_Life::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	Refresh(Context.GetInstanceData(*this));
}

// ---- Go To Activity ----

EStateTreeRunStatus FNpcTask_GoToActivity::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	const UNpcBrain* Brain = NpcBrainOf(D.Actor);
	FVector Dest; float Radius;
	if (!Brain || !NpcControllerOf(D.Actor) || !Brain->GetActivityDestination(Dest, Radius)) return EStateTreeRunStatus::Failed;
	D.Timer = 0.f;   // repath immediately
	// Routine travel walks, so a visible NPC keeps pace with the off-screen simulation.
	if (UAntataLocomotionComponent* Locomotion = D.Actor->FindComponentByClass<UAntataLocomotionComponent>())
	{
		Locomotion->SetGaitOverride(Brain, EAntataGait::Walk);
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FNpcTask_GoToActivity::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	const UNpcBrain* Brain = NpcBrainOf(D.Actor);
	AAIController* AIC = NpcControllerOf(D.Actor);
	FVector Dest; float Radius;
	if (!Brain || !AIC || !Brain->GetActivityDestination(Dest, Radius)) return EStateTreeRunStatus::Failed;

	if (FVector::Dist2D(D.Actor->GetActorLocation(), Dest) <= Radius)
	{
		AIC->StopMovement();
		return EStateTreeRunStatus::Succeeded;
	}

	D.Timer -= DeltaTime;
	if (D.Timer <= 0.f)
	{
		D.Timer = D.RepathInterval;
		AIC->MoveToLocation(Dest, Radius * 0.8f, /*bStopOnOverlap*/ true, /*bUsePathfinding*/ true,
			/*bProjectDestinationToNavigation*/ true, /*bCanStrafe*/ false);
	}
	return EStateTreeRunStatus::Running;
}

void FNpcTask_GoToActivity::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	const FInstanceDataType& D = Context.GetInstanceData(*this);
	if (AAIController* AIC = NpcControllerOf(D.Actor)) AIC->StopMovement();
	if (UAntataLocomotionComponent* Locomotion = D.Actor ? D.Actor->FindComponentByClass<UAntataLocomotionComponent>() : nullptr)
	{
		Locomotion->ClearGaitOverride(NpcBrainOf(D.Actor));
	}
}
