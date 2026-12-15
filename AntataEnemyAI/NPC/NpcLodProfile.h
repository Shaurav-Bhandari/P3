#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NpcLodProfile.generated.h"

/** Simulation fidelity of one NPC. Assigned by UNpcSimulationSubsystem from distance + population caps. */
UENUM(BlueprintType)
enum class ENpcLod : uint8
{
	Full,       // real pawn, StateTree, perception, per-frame brain
	Reduced,    // real pawn at a lower tick rate, no perception, slower brain
	Abstract,   // no pawn cost: hidden, routine simulated as data in batches
	Dormant     // frozen; fast-forwarded when it wakes
};

/** What a tier costs/keeps. Intervals in seconds, 0 = every frame. */
USTRUCT(BlueprintType)
struct ANTATA_API FNpcLodTier
{
	GENERATED_BODY()
	/** Seconds between UNpcBrain::StepBrain calls. 0 = every frame, < 0 = never (frozen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BrainInterval = 0.f;
	/** Actor + CharacterMovement + mesh tick interval. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float PawnTickInterval = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float StateTreeTickInterval = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bStateTree = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bPerception = true;
	/** false = hidden, no collision, no tick (the NPC exists only as simulated data). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bPawnActive = true;
};

/** Per-archetype LOD config. One asset can serve many NPCs (villager, guard, merchant...). */
UCLASS(BlueprintType)
class ANTATA_API UNpcLodProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UNpcLodProfile()
	{
		Reduced.BrainInterval = 0.2f;
		Reduced.PawnTickInterval = 0.1f;
		Reduced.StateTreeTickInterval = 0.25f;
		Reduced.bPerception = false;

		Abstract.BrainInterval = 2.f;
		Abstract.bStateTree = false;
		Abstract.bPerception = false;
		Abstract.bPawnActive = false;

		Dormant.BrainInterval = -1.f;
		Dormant.bStateTree = false;
		Dormant.bPerception = false;
		Dormant.bPawnActive = false;
	}

	/** Distance (uu) to the nearest viewer at which the NPC drops out of each tier. */
	UPROPERTY(EditAnywhere, Category = "Distance") float FullDistance = 2500.f;
	UPROPERTY(EditAnywhere, Category = "Distance") float ReducedDistance = 6000.f;
	UPROPERTY(EditAnywhere, Category = "Distance") float AbstractDistance = 20000.f;

	UPROPERTY(EditAnywhere, Category = "Tiers") FNpcLodTier Full;
	UPROPERTY(EditAnywhere, Category = "Tiers") FNpcLodTier Reduced;
	UPROPERTY(EditAnywhere, Category = "Tiers") FNpcLodTier Abstract;
	UPROPERTY(EditAnywhere, Category = "Tiers") FNpcLodTier Dormant;

	const FNpcLodTier& GetTier(ENpcLod Lod) const
	{
		switch (Lod)
		{
		case ENpcLod::Full:     return Full;
		case ENpcLod::Reduced:  return Reduced;
		case ENpcLod::Abstract: return Abstract;
		default:                return Dormant;
		}
	}

	/** Raw tier for a distance. Scale widens every threshold (hysteresis). */
	ENpcLod TierForDistance(float Distance, float Scale = 1.f) const
	{
		if (Distance < FullDistance * Scale) return ENpcLod::Full;
		if (Distance < ReducedDistance * Scale) return ENpcLod::Reduced;
		if (Distance < AbstractDistance * Scale) return ENpcLod::Abstract;
		return ENpcLod::Dormant;
	}
};
