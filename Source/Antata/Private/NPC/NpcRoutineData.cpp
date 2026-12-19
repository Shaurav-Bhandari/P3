#include "NPC/NpcRoutineData.h"
#include "GameFramework/Actor.h"

FVector FNpcRoutineEntry::ResolveLocation() const
{
	if (const AActor* A = Anchor.Get()) return A->GetActorLocation();
	return Location;
}

int32 UNpcRoutineData::FindActive(float Hour) const
{
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		const FNpcRoutineEntry& E = Entries[i];
		const bool bActive = (E.StartHour <= E.EndHour)
			? (Hour >= E.StartHour && Hour < E.EndHour)
			: (Hour >= E.StartHour || Hour < E.EndHour);   // wraps midnight
		if (bActive) return i;
	}
	return INDEX_NONE;
}
