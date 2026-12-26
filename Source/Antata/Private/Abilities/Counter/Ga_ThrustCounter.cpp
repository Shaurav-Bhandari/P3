#include "Abilities/Counter/Ga_ThrustCounter.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Counter/CounterTags.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UGa_ThrustCounter::UGa_ThrustCounter()
{
	CounteredClass = EAttackClass::Thrust;

	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_Counter_Thrust);
	SetAssetTags(AssetTags);
}

FVector UGa_ThrustCounter::ComputeStepDirection() const
{
	FVector Direction = FVector::ZeroVector;
	if (const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Direction = Movement->GetCurrentAcceleration();
		}
	}
	Direction.Z = 0.f;
	return Direction.SizeSquared() > 1.f ? Direction.GetSafeNormal() : Super::ComputeStepDirection();
}

bool UGa_ThrustCounter::ValidateCounter(const UAbilitySystemComponent* Attacker) const
{
	const AActor* Defender = GetAvatarActorFromActorInfo();
	const AActor* AttackerActor = Attacker ? Attacker->GetAvatarActor() : nullptr;
	if (!Defender || !AttackerActor) return false;

	FVector ToAttacker = AttackerActor->GetActorLocation() - StepStartLocation;
	FVector Facing = Defender->GetActorForwardVector();
	ToAttacker.Z = 0.f;
	Facing.Z = 0.f;
	if (!ToAttacker.Normalize() || !Facing.Normalize()) return false;

	const float FrontCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(FrontArcHalfAngle, 0.f, 180.f)));
	if (FVector::DotProduct(Facing, ToAttacker) < FrontCos) return false;

	FVector Moved = Defender->GetActorLocation() - StepStartLocation;
	Moved.Z = 0.f;
	const double Distance = Moved.Size();
	if (Distance < FMath::Max(MinStepDistance, 1.f)) return false;
	Moved /= Distance;

	const float StepCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(MaxStepAngle, 0.f, 180.f)));
	return FVector::DotProduct(Moved, ToAttacker) >= StepCos;
}
