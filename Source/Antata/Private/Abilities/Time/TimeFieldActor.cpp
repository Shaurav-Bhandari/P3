// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/TimeFieldActor.h"

#include "Abilities/Time/NS_TimeEffects.h"
#include "Abilities/Time/TimeScalable.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

#include "Logs.h"


ATimeFieldActor::ATimeFieldActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
	SetRootComponent(Sphere);
	Sphere->InitSphereRadius(Radius);
	Sphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Sphere->SetGenerateOverlapEvents(true);
	Sphere->SetCanEverAffectNavigation(false);
}

void ATimeFieldActor::InitField(AActor* InSource, ETimeFieldMode InMode, float InScale, float InRadius, float InDuration)
{
	SourceActor = InSource;
	Mode = InMode;
	Scale = FMath::Clamp(InScale, 0.01f, 0.99f);
	Radius = FMath::Max(1.f, InRadius);
	Duration = FMath::Max(0.f, InDuration);
	Sphere->SetSphereRadius(Radius, /*bUpdateOverlaps*/ false);
}

//Lifecycle

void ATimeFieldActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Assigned once, here, so every instance (placed or spawned) is unique. Never changes afterwards.
	if (!FieldID.IsValid())
	{
		FieldID = FGuid::NewGuid();
	}

	// Pick up per-instance edits made in the level.
	Scale = FMath::Clamp(Scale, 0.01f, 0.99f);
	Sphere->SetSphereRadius(Radius, /*bUpdateOverlaps*/ false);
}

void ATimeFieldActor::BeginPlay()
{
	Super::BeginPlay();

	if (!SourceActor.IsValid())
	{
		SourceActor = GetInstigator();
	}

	bActive = true;

	Sphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &ATimeFieldActor::OnSphereBeginOverlap);
	Sphere->OnComponentEndOverlap.AddUniqueDynamic(this, &ATimeFieldActor::OnSphereEndOverlap);

	// Overlaps that already exist when the field begins play may not generate BeginOverlap, so process them explicitly.
	UpdateOverlaps();

	if (Duration > 0.f)
	{
		GetWorldTimerManager().SetTimer(ExpireTimer, this, &ATimeFieldActor::Expire, Duration, /*bLoop*/ false);
	}
}

void ATimeFieldActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Shutdown();
	Super::EndPlay(EndPlayReason);
}

void ATimeFieldActor::Expire()
{
	if (!bActive) return;

	Shutdown();
	Destroy();
}

void ATimeFieldActor::Shutdown()
{
	bActive = false;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ExpireTimer);
	}

	// Release everything we hold; the records are rebuilt from scratch if the field ever starts again.
	for (TPair<TWeakObjectPtr<AActor>, FTimeFieldTarget>& Pair : Targets)
	{
		if (AActor* Actor = Pair.Value.Target.Get())
		{
			Actor->OnEndPlay.RemoveAll(this);
		}
		Release(Pair.Value);
	}
	Targets.Empty();
}

//Detect

void ATimeFieldActor::OnSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ProcessTarget(OtherActor, /*bRetryInert*/ false);
}

void ATimeFieldActor::OnSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor) return;

	// An actor can have several components inside the sphere. Only untrack once none of them is left.
	if (Sphere->IsOverlappingActor(OtherActor)) return;

	UntrackTarget(OtherActor);
}

void ATimeFieldActor::HandleTargetEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason)
{
	UntrackTarget(Actor);
}

void ATimeFieldActor::SetRadius(float NewRadius)
{
	Radius = FMath::Max(1.f, NewRadius);
	Sphere->SetSphereRadius(Radius, /*bUpdateOverlaps*/ true);
	UpdateOverlaps();
}

void ATimeFieldActor::UpdateOverlaps()
{
	if (!bActive) return;

	TSet<AActor*> Overlapping;
	Sphere->GetOverlappingActors(Overlapping);

	// Leavers (and anything already destroyed).
	TArray<TWeakObjectPtr<AActor>> Leavers;
	for (const TPair<TWeakObjectPtr<AActor>, FTimeFieldTarget>& Pair : Targets)
	{
		AActor* Actor = Pair.Value.Target.Get();
		if (!Actor || !Overlapping.Contains(Actor))
		{
			Leavers.Add(Pair.Key);
		}
	}
	for (const TWeakObjectPtr<AActor>& Key : Leavers)
	{
		UntrackTarget(Key);
	}

	// Everything inside. Already-applied targets are skipped; inert ones are retried (their TimeSense may have changed).
	for (AActor* Actor : Overlapping)
	{
		ProcessTarget(Actor, /*bRetryInert*/ true);
	}
}

//Apply / register + track

void ATimeFieldActor::ProcessTarget(AActor* Actor, bool bRetryInert)
{
	if (!bActive || !IsValid(Actor) || Actor == this || Actor == SourceActor.Get()) return;

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
	UObject* Receiver = TargetASC ? nullptr : FindReceiver(Actor);

	// Neither a GAS actor nor a time-scalable one: this field cannot affect it, so it is not tracked at all.
	if (!TargetASC && !Receiver) return;

	const TWeakObjectPtr<AActor> Key(Actor);
	FTimeFieldTarget* Record = Targets.Find(Key);
	if (Record)
	{
		// Already tracked: repeated overlap events never re-apply. Only an explicit re-evaluation retries an inert record.
		if (Record->IsApplied() || !bRetryInert) return;
	}
	else
	{
		FTimeFieldTarget NewRecord;
		NewRecord.Target = Key;
		Record = &Targets.Add(Key, MoveTemp(NewRecord));
		Actor->OnEndPlay.AddUniqueDynamic(this, &ATimeFieldActor::HandleTargetEndPlay);
	}

	if (TargetASC)
	{
		Record->GameplayEffectHandle = ApplyEffect(TargetASC);
	}
	else if (ITimeScalable* Scalable = Cast<ITimeScalable>(Receiver))
	{
		Scalable->RegisterTimeField(FieldID, GetFallbackScale());
		Record->FieldRegistration = Receiver;
	}
}

FActiveGameplayEffectHandle ATimeFieldActor::ApplyEffect(UAbilitySystemComponent* TargetASC)
{
	UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SourceActor.Get());
	if (!SourceASC)
	{
		if (!bWarnedNoSourceASC)
		{
			bWarnedNoSourceASC = true;
			UE_LOG(LogAntataGAS, Warning, TEXT("TimeField %s: no source ASC (instigator missing or has none); GAS targets are skipped."), *GetName());
		}
		return FActiveGameplayEffectHandle();
	}

	// TimeEffects checks eligibility (source != target, TimeSense / stop threshold) and returns an invalid handle if rejected.
	switch (Mode)
	{
	case ETimeFieldMode::WorldSlow:
		return TimeEffects::ApplyWorldSlow(SourceASC, TargetASC, Scale);
	case ETimeFieldMode::TimeStop:
		return TimeEffects::ApplyTimeStop(SourceASC, TargetASC);
	}
	return FActiveGameplayEffectHandle();
}

UObject* ATimeFieldActor::FindReceiver(AActor* Actor)
{
	if (Actor->Implements<UTimeScalable>())
	{
		return Actor;
	}
	return Actor->FindComponentByInterface(UTimeScalable::StaticClass());
}

//Remove

void ATimeFieldActor::UntrackTarget(const TWeakObjectPtr<AActor>& Key)
{
	FTimeFieldTarget Record;
	if (!Targets.RemoveAndCopyValue(Key, Record)) return;

	if (AActor* Actor = Record.Target.Get())
	{
		Actor->OnEndPlay.RemoveAll(this);
	}
	Release(Record);
}

void ATimeFieldActor::Release(FTimeFieldTarget& Record)
{
	// GAS: safe if the target's ASC is already gone.
	TimeEffects::Remove(Record.GameplayEffectHandle);

	// Non-GAS: drop only this field's contribution; other fields' contributions stay in the receiver.
	if (UObject* Receiver = Record.FieldRegistration.Get())
	{
		if (ITimeScalable* Scalable = Cast<ITimeScalable>(Receiver))
		{
			Scalable->UnregisterTimeField(FieldID);
		}
	}
	Record.FieldRegistration.Reset();
}