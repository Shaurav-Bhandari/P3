// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/StateHistoryComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Globals/GlobalAttributeSet.h"

#include "Logs.h"

UStateHistoryComponent::UStateHistoryComponent()
{
	// No Tick: snapshots come from a timer.
	PrimaryComponentTick.bCanEverTick = false;
}

// ---------------------------------------------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------------------------------------------

void UStateHistoryComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!Cast<ACharacter>(GetOwner()))
	{
		UE_LOG(LogAntataGAS, Warning, TEXT("StateHistoryComponent on %s: the owner must be a Character. It will record nothing."), *GetNameSafe(GetOwner()));
		return;
	}

	OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(SampleTimer, this, &UStateHistoryComponent::Sample, SampleInterval, /*bLoop*/ true);
	}
}

void UStateHistoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SampleTimer);
	}
	Samples.Reset();
	OwnerASC.Reset();

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Recording
// ---------------------------------------------------------------------------------------------------------------

void UStateHistoryComponent::Sample()
{
	const UWorld* World = GetWorld();
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!World || !Movement) return;

	float Health = 0.f;
	if (const UAbilitySystemComponent* ASC = OwnerASC.Get())
	{
		Health = ASC->GetNumericAttribute(UGlobalAttributeSet::GetHealthAttribute());
	}

	// A dead character has nothing worth restoring.
	if (Health <= 0.f) return;

	FStateSnapshot Snapshot;
	Snapshot.Time = World->GetTimeSeconds();
	Snapshot.Location = Character->GetActorLocation();
	Snapshot.Rotation = Character->GetActorRotation();
	Snapshot.Velocity = Character->GetVelocity();
	Snapshot.MovementMode = Movement->MovementMode;
	Snapshot.CustomMovementMode = Movement->CustomMovementMode;
	Snapshot.Health = Health;
	Samples.Add(Snapshot);

	// Forget what is older than the history window.
	const double Cutoff = Snapshot.Time - HistorySeconds;
	int32 Stale = 0;
	while (Stale < Samples.Num() && Samples[Stale].Time < Cutoff)
	{
		++Stale;
	}
	if (Stale > 0)
	{
		Samples.RemoveAt(0, Stale);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Reading
// ---------------------------------------------------------------------------------------------------------------

float UStateHistoryComponent::GetRecordedSeconds() const
{
	return Samples.IsEmpty() ? 0.f : static_cast<float>(Samples.Last().Time - Samples[0].Time);
}

bool UStateHistoryComponent::GetSnapshotSecondsAgo(float SecondsAgo, FStateSnapshot& Out) const
{
	const UWorld* World = GetWorld();
	if (!World || Samples.IsEmpty() || SecondsAgo < 0.f) return false;

	const double TargetTime = World->GetTimeSeconds() - SecondsAgo;

	// The history must reach back that far (one sample interval of slack, since snapshots are discrete).
	if (Samples[0].Time > TargetTime + SampleInterval) return false;

	// First snapshot at or after the target time.
	int32 After = INDEX_NONE;
	for (int32 Index = 0; Index < Samples.Num(); ++Index)
	{
		if (Samples[Index].Time >= TargetTime)
		{
			After = Index;
			break;
		}
	}

	// The target is newer than the newest snapshot, or at/before the oldest one: use that snapshot as it is.
	if (After == INDEX_NONE)
	{
		Out = Samples.Last();
		return true;
	}
	if (After == 0)
	{
		Out = Samples[0];
		return true;
	}

	const FStateSnapshot& Before = Samples[After - 1];
	const FStateSnapshot& Next = Samples[After];
	const double Span = Next.Time - Before.Time;
	const float Alpha = Span > 1.0e-6 ? static_cast<float>(FMath::Clamp((TargetTime - Before.Time) / Span, 0.0, 1.0)) : 0.f;

	// Movement mode, custom mode and health come from the snapshot at or just before the target time.
	Out = Before;
	Out.Time = TargetTime;
	Out.Location = FMath::Lerp(Before.Location, Next.Location, Alpha);
	Out.Rotation = FQuat::Slerp(Before.Rotation.Quaternion(), Next.Rotation.Quaternion(), Alpha).Rotator();
	Out.Velocity = FMath::Lerp(Before.Velocity, Next.Velocity, Alpha);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// After a rewind
// ---------------------------------------------------------------------------------------------------------------

void UStateHistoryComponent::ClearHistory()
{
	Samples.Reset();
}

void UStateHistoryComponent::RecordScar(const FVector& Origin, const FVector& Destination)
{
	const UWorld* World = GetWorld();
	LastScar.Origin = Origin;
	LastScar.Destination = Destination;
	LastScar.Time = World ? World->GetTimeSeconds() : 0.0;
	OnScarCreated.Broadcast(LastScar);
}
