#include "AI/Ga_CombatCombo.h"
#include "AI/CombatAITags.h"
#include "AI/AbilityTask_TrackTarget.h"
#include "AI/CombatBrain.h"
#include "AI/CombatMovesetData.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameFramework/Character.h"
#include "GameFramework/RootMotionSource.h"
#include "GameplayEffect.h"
#include "Abilities/Posture/PostureTags.h"

UGa_CombatCombo::UGa_CombatCombo()
{
	// The brain reads the primary instance to press "attack" and query the node.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void UGa_CombatCombo::SetMoveset(UCombatMovesetData* InMoveset)
{
	Moveset = InMoveset;
	if (InMoveset && InMoveset->AttackSet) AttackSet = InMoveset->AttackSet;   // single source of truth
}

// ---------------------------------------------------------------------------------------------
// Per node: tracking + movement (metadata -> GAS tasks)
// ---------------------------------------------------------------------------------------------

void UGa_CombatCombo::EndNodeTasks()
{
	if (UAbilityTask* T = TrackTask.Get()) T->EndTask();
	if (UAbilityTask* T = MoveDelayTask.Get()) T->EndTask();
	if (UAbilityTask* T = MoveTask.Get()) T->EndTask();
	TrackTask.Reset(); MoveDelayTask.Reset(); MoveTask.Reset();
}

void UGa_CombatCombo::OnNodeStarted(int32 NodeIndex, const FAttackNode& Node)
{
	Super::OnNodeStarted(NodeIndex, Node);
	EndNodeTasks();   // previous node's helpers must not bleed into this one

	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Moveset || !Avatar) return;

	const FCombatMoveSpec& Move = Moveset->GetMove(Node.Label);
	const UCombatBrain* Brain = Avatar->FindComponentByClass<UCombatBrain>();
	AActor* Target = Brain ? Brain->GetTarget() : nullptr;
	const float Rate = FMath::Max(Node.PlayRate, 0.1f);   // montage speed scales every authored time

	// ---- Tracking ----
	if (Move.Tracking.TurnRate > 0.f && Target)
	{
		UAbilityTask_TrackTarget* T = UAbilityTask_TrackTarget::TrackTarget(
			this, Target, Move.Tracking.TurnRate, Move.Tracking.Start / Rate, Move.GetTrackingEnd() / Rate);
		TrackTask = T;
		T->ReadyForActivation();
	}

	// ---- Movement ----
	const FCombatMovementSpec& Mv = Move.Movement;
	if (Mv.Kind == ECombatMoveKind::None || Mv.Distance <= 0.f || Mv.Duration <= 0.f) return;
	if (!Cast<ACharacter>(Avatar)) return;   // root-motion sources need CharacterMovement

	FVector Dir = Avatar->GetActorForwardVector();
	float Dist = Mv.Distance;
	if (Target && Mv.Kind != ECombatMoveKind::Forward)
	{
		FVector To = Target->GetActorLocation() - Avatar->GetActorLocation();
		To.Z = 0.f;
		const float Gap = To.Size();
		if (!To.IsNearlyZero()) Dir = To / Gap;
		if (Mv.Kind == ECombatMoveKind::TowardTarget) Dist = FMath::Min(Dist, FMath::Max(0.f, Gap - Mv.StopDistance));
		else Dir = -Dir;
	}
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	if (Dist <= 1.f || Dir.IsNearlyZero()) return;

	PendingMoveDir = Dir;
	PendingMoveDuration = Mv.Duration / Rate;
	PendingMoveStrength = Dist / PendingMoveDuration;

	if (Mv.Delay > 0.f)
	{
		UAbilityTask_WaitDelay* Delay = UAbilityTask_WaitDelay::WaitDelay(this, Mv.Delay / Rate);
		Delay->OnFinish.AddDynamic(this, &UGa_CombatCombo::StartPendingMove);
		MoveDelayTask = Delay;
		Delay->ReadyForActivation();
	}
	else
	{
		StartPendingMove();
	}
}

void UGa_CombatCombo::StartPendingMove()
{
	if (PendingMoveStrength <= 0.f || PendingMoveDuration <= 0.f) return;

	UAbilityTask_ApplyRootMotionConstantForce* T = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, NAME_None, PendingMoveDir, PendingMoveStrength, PendingMoveDuration,
		/*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr,
		ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, /*ClampVelocityOnFinish*/ 0.f,
		/*bEnableGravity*/ true);
	MoveTask = T;
	T->ReadyForActivation();
}

// ---------------------------------------------------------------------------------------------
// Per hit: posture + brain report
// ---------------------------------------------------------------------------------------------

void UGa_CombatCombo::OnHitTarget(const FAttackNode& Node, UAbilitySystemComponent* TargetASC, const FHitResult& Hit, float Scale)
{
	Super::OnHitTarget(Node, TargetASC, Hit, Scale);   // your damage GE + node OnHitEffects, unchanged

	// Posture: same pattern as damage (SetByCaller), magnitude from the move spec.
	if (Moveset && Moveset->PostureEffect && TargetASC)
	{
		const float Posture = Moveset->GetMove(Node.Label).PostureDamage * Scale;
		if (Posture > 0.f)
		{
			const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(Moveset->PostureEffect, static_cast<float>(GetAbilityLevel()));
			if (Spec.IsValid())
			{
				Spec.Data->SetSetByCallerMagnitude(TAG_Data_PostureDamage, Posture);
				if (UAbilitySystemComponent* Source = GetAbilitySystemComponentFromActorInfo())
				{
					Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
				}
			}
		}
	}

	if (const AActor* Avatar = GetAvatarActorFromActorInfo())
	{
		if (UCombatBrain* Brain = Avatar->FindComponentByClass<UCombatBrain>())
		{
			Brain->NotifyHitLanded(Node.Damage * Scale);
		}
	}
}
