#include "NPC/NpcBrain.h"
#include "NPC/NpcSimulationSubsystem.h"
#include "AI/CombatBrain.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Perception/AIPerceptionComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogNpcBrain, Log, All);

UNpcBrain::UNpcBrain()
{
	// The simulation subsystem schedules every NPC brain; the component itself never ticks.
	PrimaryComponentTick.bCanEverTick = false;
}

// =============================================================================================
// Lifecycle
// =============================================================================================

void UNpcBrain::BeginPlay()
{
	Super::BeginPlay();

	UWorld* W = GetWorld();
	Sim = W ? W->GetSubsystem<UNpcSimulationSubsystem>() : nullptr;
	if (!Sim.IsValid())
	{
		UE_LOG(LogNpcBrain, Warning, TEXT("%s: no UNpcSimulationSubsystem (not a game world?). Brain inactive."), *GetNameSafe(GetOwner()));
		return;
	}

	VirtualLocation = GetOwner()->GetActorLocation();
	LastStepTime = W->GetTimeSeconds();
	Lod = ENpcLod::Full;
	bPawnActive = true;
	Sim->Register(this);   // first LOD assignment happens on the subsystem's next tick
}

void UNpcBrain::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Sim.IsValid()) Sim->Unregister(this);
	Super::EndPlay(Reason);
}

const UNpcLodProfile* UNpcBrain::GetProfile() const
{
	return LodProfile ? LodProfile.Get() : GetDefault<UNpcLodProfile>();
}

// =============================================================================================
// Combat link (optional)
// =============================================================================================

UCombatBrain* UNpcBrain::GetCombatBrain() const
{
	if (!CombatCache.IsValid() && GetOwner()) CombatCache = GetOwner()->FindComponentByClass<UCombatBrain>();
	return CombatCache.Get();
}

bool UNpcBrain::IsInCombat() const
{
	const UCombatBrain* C = GetCombatBrain();
	return C && C->HasTarget() && !C->IsTargetDead();
}

// =============================================================================================
// Routine
// =============================================================================================

const FNpcRoutineEntry* UNpcBrain::GetCurrentActivity() const
{
	return (Routine && Routine->Entries.IsValidIndex(ActivityIndex)) ? &Routine->Entries[ActivityIndex] : nullptr;
}

bool UNpcBrain::GetActivityDestination(FVector& OutLocation, float& OutAcceptRadius) const
{
	const FNpcRoutineEntry* E = GetCurrentActivity();
	if (!E) return false;
	OutLocation = E->ResolveLocation();
	OutAcceptRadius = E->AcceptRadius;
	return true;
}

void UNpcBrain::UpdateActivity()
{
	const int32 NewIndex = (Routine && Sim.IsValid()) ? Routine->FindActive(Sim->GetGameHour()) : INDEX_NONE;
	if (NewIndex == ActivityIndex) return;

	const FNpcRoutineEntry* Old = GetCurrentActivity();
	ActivityIndex = NewIndex;
	const FNpcRoutineEntry* New = GetCurrentActivity();

	OnActivityChanged(Old, New);
	OnActivityChangedEvent.Broadcast(New ? New->Id : NAME_None);
}

// =============================================================================================
// Stepping (called by the subsystem)
// =============================================================================================

void UNpcBrain::StepBrain(float Dt)
{
	const UWorld* W = GetWorld();
	LastStepTime = W ? W->GetTimeSeconds() : LastStepTime;

	if (bPawnActive && GetOwner()) VirtualLocation = GetOwner()->GetActorLocation();   // real pawn is the truth
	UpdateActivity();

	switch (Lod)
	{
	case ENpcLod::Full:     TickFull(Dt); break;
	case ENpcLod::Reduced:  TickReduced(Dt); break;
	case ENpcLod::Abstract: SimulateAbstract(Dt); break;
	case ENpcLod::Dormant:  break;
	}
}

void UNpcBrain::SimulateAbstract(float Dt)
{
	FVector Dest;
	float Radius = 0.f;
	if (!GetActivityDestination(Dest, Radius)) return;

	FVector To = Dest - VirtualLocation;
	To.Z = 0.f;
	const float Dist = To.Size();
	if (Dist <= Radius) return;                       // already there

	const float Step = AbstractWalkSpeed * Dt;
	if (Step >= Dist - Radius)
	{
		VirtualLocation = Dest;                       // arrived
	}
	else
	{
		VirtualLocation += (To / Dist) * Step;        // keeps Z; nav projection fixes it on placement
	}
}

// =============================================================================================
// LOD application
// =============================================================================================

void UNpcBrain::SetLod(ENpcLod NewLod)
{
	if (NewLod == Lod) return;
	const ENpcLod Old = Lod;

	// Waking from Dormant: fast-forward the data simulation so the pawn is placed correctly.
	if (Old == ENpcLod::Dormant)
	{
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : LastStepTime;
		UpdateActivity();
		SimulateAbstract(static_cast<float>(Now - LastStepTime));
		LastStepTime = Now;
	}

	Lod = NewLod;
	ApplyLodToActor(Old, NewLod);
	OnLodChanged(Old, NewLod);
	OnLodChangedEvent.Broadcast(Old, NewLod);
}

void UNpcBrain::PlaceAtVirtualLocation()
{
	AActor* A = GetOwner();
	if (!A) return;

	FVector Loc = VirtualLocation;
	if (const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation Projected;
		if (Nav->ProjectPointToNavigation(Loc, Projected, FVector(150.f, 150.f, 500.f)))
		{
			Loc = Projected.Location;
			if (const ACharacter* C = Cast<ACharacter>(A)) Loc.Z += C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
	}
	A->TeleportTo(Loc, A->GetActorRotation(), /*bIsATest*/ false, /*bNoCheck*/ true);
}

void UNpcBrain::ApplyLodToActor(ENpcLod /*OldLod*/, ENpcLod NewLod)
{
	AActor* A = GetOwner();
	if (!A) return;
	const FNpcLodTier& T = GetProfile()->GetTier(NewLod);

	// Coming back from hidden: put the pawn where the simulation says BEFORE it becomes visible.
	if (T.bPawnActive && !bPawnActive) PlaceAtVirtualLocation();
	bPawnActive = T.bPawnActive;

	A->SetActorHiddenInGame(!T.bPawnActive);
	A->SetActorEnableCollision(T.bPawnActive);
	A->SetActorTickEnabled(T.bPawnActive);
	A->SetActorTickInterval(T.PawnTickInterval);

	if (ACharacter* C = Cast<ACharacter>(A))
	{
		if (UCharacterMovementComponent* Move = C->GetCharacterMovement())
		{
			Move->SetComponentTickEnabled(T.bPawnActive);
			Move->SetComponentTickInterval(T.PawnTickInterval);
		}
		if (USkeletalMeshComponent* Mesh = C->GetMesh())
		{
			Mesh->SetComponentTickEnabled(T.bPawnActive);
			Mesh->SetComponentTickInterval(T.PawnTickInterval);
		}
	}

	if (UCombatBrain* Combat = GetCombatBrain()) Combat->SetComponentTickEnabled(T.bPawnActive);

	const APawn* Pawn = Cast<APawn>(A);
	AController* Ctrl = Pawn ? Pawn->GetController() : nullptr;
	if (!Ctrl) return;

	if (UStateTreeAIComponent* ST = Ctrl->FindComponentByClass<UStateTreeAIComponent>())
	{
		if (T.bStateTree && !ST->IsRunning()) ST->StartLogic();
		else if (!T.bStateTree && ST->IsRunning()) ST->StopLogic(TEXT("NpcLod"));
		ST->SetComponentTickInterval(T.StateTreeTickInterval);   // best effort: StateTree may schedule its own ticks
	}
	if (UAIPerceptionComponent* Perception = Ctrl->FindComponentByClass<UAIPerceptionComponent>())
	{
		Perception->SetComponentTickEnabled(T.bPerception);
	}
	if (!T.bStateTree) Ctrl->StopMovement();
}
