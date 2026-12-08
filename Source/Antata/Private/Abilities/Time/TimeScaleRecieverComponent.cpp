// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/TimeScaleRecieverComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"


UTimeScaleReceiverComponent::UTimeScaleReceiverComponent()
{
	// Only ticks while physics mirroring needs the gravity compensation (see Recompute).
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

//ITimeScalable

void UTimeScaleReceiverComponent::RegisterTimeField(const FGuid& FieldID, float Scale)
{
	// Idempotent: the same FieldID updates its factor. A negative factor would flip the sign of the product.
	Contributions.Add(FieldID, FMath::Max(0.f, Scale));
	Recompute();
}

void UTimeScaleReceiverComponent::UnregisterTimeField(const FGuid& FieldID)
{
	if (Contributions.Remove(FieldID) > 0)
	{
		Recompute();
	}
}

//Evaluation

void UTimeScaleReceiverComponent::Recompute()
{
	float Product = 1.f;
	for (const TPair<FGuid, float>& Pair : Contributions)
	{
		Product *= Pair.Value;
	}

	const float NewScale = FMath::Clamp(Product, TimeScaleLimits::Min, TimeScaleLimits::Max);
	if (FMath::IsNearlyEqual(NewScale, EffectiveScale, UE_SMALL_NUMBER)) return;

	const float OldScale = EffectiveScale;
	EffectiveScale = NewScale;

	ApplyToOwner();
	ApplyPhysics(OldScale, NewScale);

	// The gravity compensation only has work to do while the scale differs from 1.
	SetComponentTickEnabled(bMirrorPhysics && !FMath::IsNearlyEqual(NewScale, 1.f));

	OnTimeScaleChanged.Broadcast(OldScale, NewScale);
}

void UTimeScaleReceiverComponent::ApplyToOwner()
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	Owner->CustomTimeDilation = EffectiveScale;

	// Attached actors do not inherit dilation. At scale 1 there is nothing to carry, so release what we hold.
	if (bPropagateToAttached && !FMath::IsNearlyEqual(EffectiveScale, 1.f))
	{
		AttachedDilation.Apply(Owner, EffectiveScale);
	}
	else
	{
		AttachedDilation.Release();
	}
}

void UTimeScaleReceiverComponent::RefreshAttachedActors()
{
	ApplyToOwner();
}

//Physics (experimental)

UPrimitiveComponent* UTimeScaleReceiverComponent::GetPhysicsPrimitive() const
{
	const AActor* Owner = GetOwner();
	return Owner ? Cast<UPrimitiveComponent>(Owner->GetRootComponent()) : nullptr;
}

void UTimeScaleReceiverComponent::ApplyPhysics(float OldScale, float NewScale)
{
	if (!bMirrorPhysics) return;

	UPrimitiveComponent* Prim = GetPhysicsPrimitive();
	if (!Prim) return;

	const bool bFreeze = NewScale <= PhysicsFreezeThreshold;

	if (bPhysicsFrozen)
	{
		if (!bFreeze)
		{
			// Resume: the stored value is the natural (scale 1) velocity.
			Prim->SetSimulatePhysics(true);
			Prim->SetPhysicsLinearVelocity(FrozenLinearVelocity * NewScale);
			Prim->SetPhysicsAngularVelocityInRadians(FrozenAngularVelocity * NewScale);
			bPhysicsFrozen = false;
		}
		return;
	}

	if (!Prim->IsSimulatingPhysics()) return;

	const float SafeOld = FMath::Max(OldScale, PhysicsFreezeThreshold);

	if (bFreeze)
	{
		FrozenLinearVelocity = Prim->GetPhysicsLinearVelocity() / SafeOld;
		FrozenAngularVelocity = Prim->GetPhysicsAngularVelocityInRadians() / SafeOld;
		Prim->SetSimulatePhysics(false);
		bPhysicsFrozen = true;
		return;
	}

	const float Ratio = NewScale / SafeOld;
	Prim->SetPhysicsLinearVelocity(Prim->GetPhysicsLinearVelocity() * Ratio);
	Prim->SetPhysicsAngularVelocityInRadians(Prim->GetPhysicsAngularVelocityInRadians() * Ratio);
}

void UTimeScaleReceiverComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bMirrorPhysics || bPhysicsFrozen) return;

	UPrimitiveComponent* Prim = GetPhysicsPrimitive();
	if (!Prim || !Prim->IsSimulatingPhysics() || !Prim->IsGravityEnabled()) return;

	// Under scale s the body should fall as if g were g * s^2; physics already applies g, so add the difference.
	const float GravityZ = GetWorld() ? GetWorld()->GetGravityZ() : 0.f;
	Prim->AddForce(FVector(0.f, 0.f, GravityZ * (EffectiveScale * EffectiveScale - 1.f)), NAME_None, /*bAccelChange*/ true);
}

//Lifecycle

void UTimeScaleReceiverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// If only the component goes away, give the owner its normal time back. A dying owner needs nothing.
	const AActor* Owner = GetOwner();
	if (Owner && !Owner->IsActorBeingDestroyed())
	{
		Contributions.Empty();
		Recompute();
	}

	Super::EndPlay(EndPlayReason);
}