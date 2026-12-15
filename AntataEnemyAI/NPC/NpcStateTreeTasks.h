#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StateTreeTaskBase.h"
#include "StateTreeEvaluatorBase.h"
#include "StateTreeExecutionContext.h"
#include "NPC/NpcLodProfile.h"
#include "NpcStateTreeTasks.generated.h"

/*
 * StateTree nodes for the NPC life brain. Combat nodes live in AI/CombatStateTreeTasks.h and can be
 * mixed into the same tree (allies). Written against the UE 5.5+ StateTree API.
 */

USTRUCT()
struct ANTATA_API FNpcLifeEvalData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Output") ENpcLod Lod = ENpcLod::Full;
	/** Owner has a UCombatBrain with a live target. Switch to the combat subtree. */
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bInCombat = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bHasActivity = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") FGameplayTag ActivityTag;
	UPROPERTY(VisibleAnywhere, Category = "Output") FVector ActivityLocation = FVector::ZeroVector;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool bAtActivity = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") float DistanceToActivity = 0.f;
};

USTRUCT(meta = (DisplayName = "NPC: Life State", Category = "Antata|NPC"))
struct ANTATA_API FNpcEval_Life : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FNpcLifeEvalData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void TreeStart(FStateTreeExecutionContext& Context) const override;
	virtual void Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct ANTATA_API FNpcGoToActivityData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AActor> Actor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") float RepathInterval = 0.5f;
	float Timer = 0.f;
};

/** Walks to the routine's current destination. Succeeds on arrival, fails if there is no active entry. */
USTRUCT(meta = (DisplayName = "NPC: Go To Activity", Category = "Antata|NPC"))
struct ANTATA_API FNpcTask_GoToActivity : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FNpcGoToActivityData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
