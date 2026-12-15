#include "AI/AbilityTask_TrackTarget.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

UAbilityTask_TrackTarget::UAbilityTask_TrackTarget()
{
	bTickingTask = true;
}

UAbilityTask_TrackTarget* UAbilityTask_TrackTarget::TrackTarget(UGameplayAbility* OwningAbility, AActor* InTarget, float TurnRateDegPerSec, float InStart, float InEnd)
{
	UAbilityTask_TrackTarget* Task = NewAbilityTask<UAbilityTask_TrackTarget>(OwningAbility);
	Task->Target = InTarget;
	Task->TurnRate = TurnRateDegPerSec;
	Task->Start = InStart;
	Task->End = InEnd;
	return Task;
}

void UAbilityTask_TrackTarget::TickTask(float DeltaTime)
{
	Super::TickTask(DeltaTime);

	Elapsed += DeltaTime;
	if (Elapsed >= End) { EndTask(); return; }
	if (Elapsed < Start) return;

	AActor* Avatar = GetAvatarActor();
	const AActor* T = Target.Get();
	if (!Avatar || !T) { EndTask(); return; }

	const FVector To = T->GetActorLocation() - Avatar->GetActorLocation();
	if (To.SizeSquared2D() < KINDA_SMALL_NUMBER) return;

	const float NewYaw = FMath::FixedTurn(Avatar->GetActorRotation().Yaw, To.Rotation().Yaw, TurnRate * DeltaTime);
	const FRotator Rot(0.f, NewYaw, 0.f);
	Avatar->SetActorRotation(Rot);

	// Keep the controller in sync so CharacterMovement's desired-rotation doesn't fight us.
	if (const APawn* Pawn = Cast<APawn>(Avatar))
	{
		if (AController* C = Pawn->GetController()) C->SetControlRotation(Rot);
	}
}
