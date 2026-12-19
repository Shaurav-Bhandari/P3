#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "StateTreeEvaluatorBase.h"
#include "StateTreeExecutionContext.h"
#include "EnemyStateTreeTasks.generated.h"

/*
 * Enemy-only StateTree nodes (taunts). Everything else (select/execute pattern, spacing, recover,
 * combat evaluator) is generic and lives in AI/CombatStateTreeTasks.h.
 */

USTRUCT()
struct ANTATA_API FEnemyTauntEvalData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;
	/** A queued taunt is selected and it is a safe moment (use in the Taunt / Victory state enter conditions). */
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bTauntReady = false;
};

USTRUCT(meta = (DisplayName = "Enemy: Taunt State", Category = "Antata|Enemy"))
struct ANTATA_API FEnemyEval_Taunt : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FEnemyTauntEvalData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void TreeStart(FStateTreeExecutionContext& Context) const override;
	virtual void Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct ANTATA_API FEnemyTauntTaskData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;
};

USTRUCT(meta = (DisplayName = "Enemy: Taunt", Category = "Antata|Enemy"))
struct ANTATA_API FEnemyTask_Taunt : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FEnemyTauntTaskData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
