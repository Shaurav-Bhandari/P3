#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "NpcRoutineData.generated.h"

/** One scheduled activity. Hours are game hours 0..24; End < Start wraps past midnight. */
USTRUCT(BlueprintType)
struct ANTATA_API FNpcRoutineEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	/** What the NPC does there (Activity.Sleep, Activity.Work...). StateTrees/anim react to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag ActivityTag;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 24)) float StartHour = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 24)) float EndHour = 24.f;
	/** Used when Anchor is unset or not loaded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Location = FVector::ZeroVector;
	/** Preferred: an actor placed in the level (bed, stall, post). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<AActor> Anchor;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 10)) float AcceptRadius = 100.f;

	FVector ResolveLocation() const;
};

/** Daily schedule. Data only: UNpcBrain reads it in Full/Reduced (real movement) and Abstract (simulated). */
UCLASS(BlueprintType)
class ANTATA_API UNpcRoutineData : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FNpcRoutineEntry> Entries;

	/** Index of the first entry active at Hour, or INDEX_NONE. */
	int32 FindActive(float Hour) const;
};
