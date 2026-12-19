#include "AI/CombatDirectorSubsystem.h"
#include "AI/CombatBrain.h"
#include "AI/CombatAISettings.h"
#include "Engine/World.h"

double UCombatDirectorSubsystem::Now() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

bool UCombatDirectorSubsystem::SameTarget(const UCombatBrain* A, const UCombatBrain* B)
{
	return A && B && A->GetTarget() == B->GetTarget();
}

void UCombatDirectorSubsystem::Register(UCombatBrain* Brain)
{
	Brains.AddUnique(Brain);
}

void UCombatDirectorSubsystem::Unregister(UCombatBrain* Brain)
{
	Brains.Remove(Brain);
	ReleaseToken(Brain);
	Queue.RemoveAll([Brain](const FWaiter& W) { return W.Brain.Get() == Brain; });
}

void UCombatDirectorSubsystem::Purge()
{
	const double T = Now();
	Tokens.RemoveAll([T](const FToken& K) { return !K.Brain.IsValid() || K.Expire < T; });
	Queue.RemoveAll([T](const FWaiter& W) { return !W.Brain.IsValid() || W.LastAsk < T - 1.0; });
}

bool UCombatDirectorSubsystem::TryAcquireToken(UCombatBrain* Brain)
{
	if (!Brain || !Brain->HasTarget()) return false;
	Purge();
	const double T = Now();
	const UCombatAISettings* S = UCombatAISettings::Get();

	for (FToken& K : Tokens)
	{
		if (K.Brain.Get() == Brain) { K.Expire = T + S->TokenLease; return true; }   // already holding: refresh
	}

	// Pool is per target.
	int32 HeldOnTarget = 0;
	for (const FToken& K : Tokens)
	{
		if (SameTarget(K.Brain.Get(), Brain)) ++HeldOnTarget;
	}

	// FIFO among waiters on the same target.
	const FWaiter* Head = Queue.FindByPredicate([Brain](const FWaiter& W) { return SameTarget(W.Brain.Get(), Brain); });
	const bool bHeadOfQueue = !Head || Head->Brain.Get() == Brain;

	if (HeldOnTarget < S->MaxSimultaneousAttackers && bHeadOfQueue)
	{
		Queue.RemoveAll([Brain](const FWaiter& W) { return W.Brain.Get() == Brain; });
		Tokens.Add({ Brain, T + S->TokenLease });
		return true;
	}

	if (FWaiter* Me = Queue.FindByPredicate([Brain](const FWaiter& W) { return W.Brain.Get() == Brain; })) Me->LastAsk = T;
	else Queue.Add({ Brain, T });
	return false;
}

void UCombatDirectorSubsystem::ReleaseToken(UCombatBrain* Brain)
{
	Tokens.RemoveAll([Brain](const FToken& K) { return K.Brain.Get() == Brain; });
}

bool UCombatDirectorSubsystem::HasToken(const UCombatBrain* Brain) const
{
	const double T = Now();
	for (const FToken& K : Tokens)
	{
		if (K.Brain.Get() == Brain && K.Expire >= T) return true;
	}
	return false;
}

UCombatBrain* UCombatDirectorSubsystem::GetFirstActive(const UClass* BrainClass) const
{
	for (const TWeakObjectPtr<UCombatBrain>& B : Brains)
	{
		UCombatBrain* P = B.Get();
		if (P && P->IsA(BrainClass) && !P->IsDead() && P->HasTarget()) return P;
	}
	return nullptr;
}

int32 UCombatDirectorSubsystem::CountAlive(const UClass* BrainClass) const
{
	int32 N = 0;
	for (const TWeakObjectPtr<UCombatBrain>& B : Brains)
	{
		const UCombatBrain* P = B.Get();
		if (P && P->IsA(BrainClass) && !P->IsDead()) ++N;
	}
	return N;
}

void UCombatDirectorSubsystem::NotifyBrainDied(UCombatBrain* Brain)
{
	ReleaseToken(Brain);
	OnBrainDied.Broadcast(Brain);
}
