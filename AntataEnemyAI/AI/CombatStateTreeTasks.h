#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "StateTreeEvaluatorBase.h"
#include "StateTreeExecutionContext.h"
#include "CombatStateTreeTasks.generated.h"

/*
 * Thin StateTree wrappers over UCombatBrain (works for any NPC: enemy, ally, neutral). All logic lives in the brain; the tree only decides
 * WHEN. Schema: StateTreeAIComponentSchema. Every instance-data struct exposes a "Context" Actor that
 * auto-binds to the schema's Actor (the possessed pawn).
 * Written against the UE 5.5+ StateTree API (const EnterState/Tick/ExitState, GetInstanceData(*this)).
 */

// =============================================================================================
// Evaluator: publishes brain state as bindable outputs for transitions/conditions
// =============================================================================================

USTRUCT()
struct ANTATA_API FCombatEvalInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Output") bool bHasTarget = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bTargetDead = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bHasToken = false;
	/** Token + cooldown ready + at least one legal pattern at current distance. */
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bCanAttack = false;
	/** Distance <= preferred range + slack. */
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bInEngageRange = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bTargetThreatening = false;
	/** Target healing / recovering from its own swing / counter window, AND a punish pattern is legal. */
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bCanPunish = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bStaggered = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bDead = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") float DistanceToTarget = 0.f;
};

USTRUCT(meta = (DisplayName = "Combat: State", Category = "Antata|Combat"))
struct ANTATA_API FCombatEval_State : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FCombatEvalInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual void TreeStart(FStateTreeExecutionContext& Context) const override;
	virtual void Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

// =============================================================================================
// Select pattern (instant). Succeeded = PendingChoice filled, Failed = nothing legal.
// =============================================================================================

USTRUCT()
struct ANTATA_API FCombatSelectPatternData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;
	/** True for the Punish state: opens punish-tagged patterns + x3 boost. */
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bPunishContext = false;
};

USTRUCT(meta = (DisplayName = "Combat: Select Pattern", Category = "Antata|Combat"))
struct ANTATA_API FCombatTask_SelectPattern : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FCombatSelectPatternData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

// =============================================================================================
// Execute pattern: runs the combo GA, chains steps, finishes when the GA ends.
// =============================================================================================

USTRUCT()
struct ANTATA_API FCombatExecuteData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;
};

USTRUCT(meta = (DisplayName = "Combat: Execute Pattern", Category = "Antata|Combat"))
struct ANTATA_API FCombatTask_ExecutePattern : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FCombatExecuteData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

// =============================================================================================
// Spacing / movement (never completes; leave via transitions)
// =============================================================================================

UENUM()
enum class ECombatSpacingMode : uint8
{
	Approach,  // close to ~85% of preferred range
	Circle,    // orbit the target at preferred range (direction from brain)
	Retreat,   // back off to 150% of preferred range
	Hold       // stand still, face target
};

USTRUCT()
struct ANTATA_API FCombatSpacingData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") ECombatSpacingMode Mode = ECombatSpacingMode::Circle;
	UPROPERTY(EditAnywhere, Category = "Parameter") float AcceptRadius = 60.f;
	UPROPERTY(EditAnywhere, Category = "Parameter") float OrbitStepDegrees = 30.f;
	UPROPERTY(EditAnywhere, Category = "Parameter") float RepathInterval = 0.3f;
	float Timer = 0.f;
};

USTRUCT(meta = (DisplayName = "Combat: Spacing", Category = "Antata|Combat"))
struct ANTATA_API FCombatTask_Spacing : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FCombatSpacingData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

// =============================================================================================
// Recover: stand still after a pattern (gives the player a punish window). Plan TempoMult applies.
// =============================================================================================

USTRUCT()
struct ANTATA_API FCombatRecoverData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;
	float TimeLeft = 0.f;
};

USTRUCT(meta = (DisplayName = "Combat: Recover", Category = "Antata|Combat"))
struct ANTATA_API FCombatTask_Recover : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FCombatRecoverData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
