#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatDirectorSubsystem.generated.h"

class UCombatBrain;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCombatBrainDied, UCombatBrain*);

/**
 * Per-world coordinator for every NPC brain (enemies, allies, neutrals).
 *  - Attack tokens are handed out PER TARGET: at most N attackers on the same target at once (FIFO queue).
 *    Two allies on one boss share a pool; an ally and an enemy on different targets do not block each other.
 *  - Broadcasts brain deaths; layers above (Enemy/) decide what that means (e.g. encounter won).
 */
UCLASS()
class ANTATA_API UCombatDirectorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	void Register(UCombatBrain* Brain);
	void Unregister(UCombatBrain* Brain);

	/** Call every tick while wanting to attack; also refreshes the lease while holding. */
	bool TryAcquireToken(UCombatBrain* Brain);
	void ReleaseToken(UCombatBrain* Brain);
	bool HasToken(const UCombatBrain* Brain) const;

	void NotifyBrainDied(UCombatBrain* Brain);
	FOnCombatBrainDied OnBrainDied;

	/** First live brain of Class (or subclass) that has a target. */
	UCombatBrain* GetFirstActive(const UClass* BrainClass) const;
	int32 CountAlive(const UClass* BrainClass) const;

private:
	struct FToken { TWeakObjectPtr<UCombatBrain> Brain; double Expire = 0.0; };
	struct FWaiter { TWeakObjectPtr<UCombatBrain> Brain; double LastAsk = 0.0; };

	void Purge();
	double Now() const;
	static bool SameTarget(const UCombatBrain* A, const UCombatBrain* B);

	TArray<TWeakObjectPtr<UCombatBrain>> Brains;
	TArray<FToken> Tokens;
	TArray<FWaiter> Queue;
};
