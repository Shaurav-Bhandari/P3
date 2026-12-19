#include "AI/CombatStateTreeTasks.h"
#include "AI/CombatBrain.h"
#include "AI/CombatAISettings.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AIController.h"
#include "GameFramework/Pawn.h"

namespace
{
	UCombatBrain* BrainOf(AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<UCombatBrain>() : nullptr;
	}

	AAIController* ControllerOf(AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	}

	EStateTreeRunStatus ToStatus(EBrainRun R)
	{
		switch (R)
		{
		case EBrainRun::Running:   return EStateTreeRunStatus::Running;
		case EBrainRun::Succeeded: return EStateTreeRunStatus::Succeeded;
		default:                   return EStateTreeRunStatus::Failed;
		}
	}
}

// =============================================================================================
// Evaluator
// =============================================================================================

static void RefreshEval(FCombatEvalInstanceData& D)
{
	const UCombatBrain* Brain = BrainOf(D.Actor);
	if (!Brain)
	{
		AActor* Keep = D.Actor;
		D = FCombatEvalInstanceData();
		D.Actor = Keep;
		return;
	}

	const UCombatAISettings* S = UCombatAISettings::Get();
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(D.Actor);

	D.bHasTarget = Brain->HasTarget();
	D.bTargetDead = Brain->HasTarget() && Brain->IsTargetDead();
	D.bHasToken = Brain->HasToken();
	D.DistanceToTarget = Brain->HasTarget() ? Brain->GetDistanceToTarget() : 0.f;
	D.bInEngageRange = Brain->HasTarget() && D.DistanceToTarget <= Brain->GetEngageRange();
	D.bTargetThreatening = Brain->IsTargetThreatening();
	D.bDead = Brain->IsDead();
	D.bStaggered = ASC && S->OwnerStaggered.IsValid() && ASC->HasMatchingGameplayTag(S->OwnerStaggered);

	const bool bArmed = D.bHasToken && !D.bTargetDead && Brain->ReadyToAttack();
	D.bCanAttack = bArmed && Brain->HasAttackablePattern(false);
	D.bCanPunish = bArmed && Brain->IsTargetVulnerable() && Brain->HasAttackablePattern(true);
}

void FCombatEval_State::TreeStart(FStateTreeExecutionContext& Context) const
{
	RefreshEval(Context.GetInstanceData(*this));
}

void FCombatEval_State::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	RefreshEval(Context.GetInstanceData(*this));
}

// =============================================================================================
// Select pattern
// =============================================================================================

EStateTreeRunStatus FCombatTask_SelectPattern::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	UCombatBrain* Brain = BrainOf(D.Actor);
	return (Brain && Brain->ChoosePattern(D.bPunishContext)) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

// =============================================================================================
// Execute pattern
// =============================================================================================

EStateTreeRunStatus FCombatTask_ExecutePattern::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	UCombatBrain* Brain = BrainOf(D.Actor);
	if (!Brain || !Brain->GetPendingChoice().IsValid()) return EStateTreeRunStatus::Failed;

	if (AAIController* AIC = ControllerOf(D.Actor)) AIC->StopMovement();
	Brain->BeginPatternRun();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FCombatTask_ExecutePattern::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	UCombatBrain* Brain = BrainOf(D.Actor);
	return Brain ? ToStatus(Brain->TickPattern(DeltaTime)) : EStateTreeRunStatus::Failed;
}

void FCombatTask_ExecutePattern::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	// Interrupted by a higher-priority transition (stagger, death...): cancel the GA and free the token.
	if (UCombatBrain* Brain = BrainOf(Context.GetInstanceData(*this).Actor)) Brain->AbortPattern();
}

// =============================================================================================
// Spacing
// =============================================================================================

EStateTreeRunStatus FCombatTask_Spacing::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	UCombatBrain* Brain = BrainOf(D.Actor);
	AAIController* AIC = ControllerOf(D.Actor);
	if (!Brain || !AIC || !Brain->GetTarget()) return EStateTreeRunStatus::Failed;

	D.Timer = 0.f;                       // repath immediately
	AIC->SetFocus(Brain->GetTarget());   // face the player while strafing
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FCombatTask_Spacing::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	UCombatBrain* Brain = BrainOf(D.Actor);
	AAIController* AIC = ControllerOf(D.Actor);
	AActor* Target = Brain ? Brain->GetTarget() : nullptr;
	if (!Brain || !AIC || !Target) return EStateTreeRunStatus::Failed;

	D.Timer -= DeltaTime;
	if (D.Timer > 0.f) return EStateTreeRunStatus::Running;
	D.Timer = D.RepathInterval;

	const FVector Self = D.Actor->GetActorLocation();
	const FVector Tgt = Target->GetActorLocation();
	const FVector Away = (Self - Tgt).GetSafeNormal2D();
	const float Range = Brain->GetPreferredRange();

	FVector Dest = Self;
	switch (D.Mode)
	{
	case ECombatSpacingMode::Approach:
		Dest = Tgt + Away * Range * 0.85f;
		break;
	case ECombatSpacingMode::Circle:
	{
		const float Angle = Brain->GetStrafeSign() * D.OrbitStepDegrees;
		Dest = Tgt + Away.RotateAngleAxis(Angle, FVector::UpVector) * Range;
		break;
	}
	case ECombatSpacingMode::Retreat:
		Dest = Tgt + Away * Range * 1.5f;
		break;
	case ECombatSpacingMode::Hold:
		AIC->StopMovement();
		return EStateTreeRunStatus::Running;
	}

	// bProjectDestinationToNavigation = true, bCanStrafe = true (needs bUseControllerDesiredRotation on the pawn).
	AIC->MoveToLocation(Dest, D.AcceptRadius, /*bStopOnOverlap*/ false, /*bUsePathfinding*/ true,
		/*bProjectDestinationToNavigation*/ true, /*bCanStrafe*/ true);
	return EStateTreeRunStatus::Running;
}

void FCombatTask_Spacing::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	if (AAIController* AIC = ControllerOf(Context.GetInstanceData(*this).Actor))
	{
		AIC->StopMovement();
		AIC->ClearFocus(EAIFocusPriority::Gameplay);
	}
}

// =============================================================================================
// Recover
// =============================================================================================

EStateTreeRunStatus FCombatTask_Recover::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	UCombatBrain* Brain = BrainOf(D.Actor);
	if (!Brain) return EStateTreeRunStatus::Failed;

	D.TimeLeft = Brain->RollRecoveryTime();
	Brain->SetAttackCooldown(D.TimeLeft);   // brain won't request a token until recovery is over
	if (AAIController* AIC = ControllerOf(D.Actor))
	{
		AIC->StopMovement();
		if (AActor* T = Brain->GetTarget()) AIC->SetFocus(T);
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FCombatTask_Recover::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	D.TimeLeft -= DeltaTime;
	return D.TimeLeft <= 0.f ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

void FCombatTask_Recover::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	if (AAIController* AIC = ControllerOf(Context.GetInstanceData(*this).Actor))
	{
		AIC->ClearFocus(EAIFocusPriority::Gameplay);
	}
}
