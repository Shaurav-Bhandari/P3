#include "AI/CombatAIController.h"
#include "AI/CombatBrain.h"
#include "AI/CombatAISettings.h"
#include "Components/StateTreeAIComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

ACombatAIController::ACombatAIController()
{
	StateTreeAI = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeAI"));
	SetPerceptionComponent(*CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception")));

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 2200.f;
	SightConfig->LoseSightRadius = 2600.f;
	SightConfig->PeripheralVisionAngleDegrees = 100.f;
	SightConfig->SetMaxAge(3.f);
	// Detect everyone; IsValidTarget() does the filtering (the player has no team, so "neutral" must pass).
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;

	HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));
	HearingConfig->HearingRange = 1200.f;
	HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
	HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
	HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;

	GetPerceptionComponent()->ConfigureSense(*SightConfig);
	GetPerceptionComponent()->ConfigureSense(*HearingConfig);
	GetPerceptionComponent()->SetDominantSense(SightConfig->GetSenseImplementation());
}

void ACombatAIController::BeginPlay()
{
	Super::BeginPlay();
	SetGenericTeamId(FGenericTeamId(TeamId));
	GetPerceptionComponent()->OnTargetPerceptionUpdated.AddDynamic(this, &ACombatAIController::OnTargetPerceptionUpdated);
}

void ACombatAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	Brain = InPawn ? InPawn->FindComponentByClass<UCombatBrain>() : nullptr;
	GetWorldTimerManager().SetTimer(RefreshTimer, this, &ACombatAIController::RefreshTarget, TargetRefreshInterval, true);
	// UStateTreeAIComponent starts its logic automatically on possess (bStartLogicAutomatically).
}

void ACombatAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(LoseTargetTimer);
	GetWorldTimerManager().ClearTimer(RefreshTimer);
	if (Brain.IsValid()) Brain->SetTarget(nullptr);
	Brain.Reset();
	Super::OnUnPossess();
}

bool ACombatAIController::IsValidTarget(const AActor* Other) const
{
	if (!Other || Other == GetPawn()) return false;

	// Dead targets are never valid.
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Other);
	const FGameplayTag DeadTag = UCombatAISettings::Get()->TargetDead;
	if (ASC && DeadTag.IsValid() && ASC->HasMatchingGameplayTag(DeadTag)) return false;

	if (GetTeamAttitudeTowards(*Other) == ETeamAttitude::Hostile) return true;

	const APawn* OtherPawn = Cast<APawn>(Other);
	return bHostileToPlayer && OtherPawn && OtherPawn->IsPlayerControlled();
}

void ACombatAIController::OnTargetPerceptionUpdated(AActor* /*Actor*/, FAIStimulus /*Stimulus*/)
{
	RefreshTarget();
}

void ACombatAIController::RefreshTarget()
{
	if (!Brain.IsValid() || !GetPawn()) return;

	TArray<AActor*> Perceived;
	GetPerceptionComponent()->GetCurrentlyPerceivedActors(nullptr, Perceived);

	// Keep the current target while it is still perceived and valid (no flip-flopping).
	AActor* Current = Brain->GetTarget();
	AActor* Best = (Current && Perceived.Contains(Current) && IsValidTarget(Current)) ? Current : nullptr;

	if (!Best)
	{
		float BestDist = TNumericLimits<float>::Max();
		for (AActor* A : Perceived)
		{
			if (!IsValidTarget(A)) continue;
			const float D = FVector::DistSquared(A->GetActorLocation(), GetPawn()->GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = A; }
		}
	}

	if (Best)
	{
		GetWorldTimerManager().ClearTimer(LoseTargetTimer);
		Brain->SetTarget(Best);
	}
	else if (Brain->HasTarget() && !GetWorldTimerManager().IsTimerActive(LoseTargetTimer))
	{
		GetWorldTimerManager().SetTimer(LoseTargetTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (Brain.IsValid()) Brain->SetTarget(nullptr);
		}), LoseTargetDelay, false);
	}
}
