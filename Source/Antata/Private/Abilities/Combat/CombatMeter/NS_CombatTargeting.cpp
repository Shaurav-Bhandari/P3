// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeter/NS_CombatTargeting.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Abilities/Combat/CombatMeter/CoreCombatStateTags.h"
#include "Globals/GlobalAttributeSet.h"

namespace CombatTargeting
{
	bool IsValidEnemyTarget(const AActor* Source, const AActor* Target)
	{
		if (!IsValid(Source) || !IsValid(Target) || Source == Target) return false;

		const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
		if (!TargetASC) return false;

		// A dead target is not an enemy any more.
		if (TargetASC->GetNumericAttribute(UGlobalAttributeSet::GetHealthAttribute()) <= 0.f) return false;

		// The player's own echo fights on the player's side.
		if (TargetASC->HasMatchingGameplayTag(CoreCombatStateTags::State_Echo.GetTag())) return false;

		return true;
	}

	AActor* FindBestEnemyInCone(const AActor* Source, float MaxRange, float HalfAngleDegrees, ECollisionChannel Channel, TFunctionRef<bool(const AActor*)> Filter)
	{
		if (!IsValid(Source)) return nullptr;
		const UWorld* World = Source->GetWorld();
		if (!World) return nullptr;

		TArray<FOverlapResult> Overlaps;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(CombatTargetingCone), false, Source);
		World->OverlapMultiByChannel(Overlaps, Source->GetActorLocation(), FQuat::Identity, Channel, FCollisionShape::MakeSphere(MaxRange), Params);

		const FVector Forward = Source->GetActorForwardVector().GetSafeNormal2D();
		const float HalfAngle = FMath::Max(HalfAngleDegrees, 1.f);

		AActor* Best = nullptr;
		float BestScore = TNumericLimits<float>::Max();
		TSet<const AActor*> Seen;  // an actor can overlap through several components
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Candidate = Overlap.GetActor();
			if (!Candidate || Seen.Contains(Candidate)) continue;
			Seen.Add(Candidate);

			if (!IsValidEnemyTarget(Source, Candidate) || !Filter(Candidate)) continue;

			FVector ToCandidate = Candidate->GetActorLocation() - Source->GetActorLocation();
			ToCandidate.Z = 0.f;
			const float Distance = ToCandidate.Size();
			if (Distance > MaxRange) continue;

			const float Angle = Distance > UE_KINDA_SMALL_NUMBER
				? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, ToCandidate / Distance), -1.f, 1.f)))
				: 0.f;
			if (Angle > HalfAngle) continue;

			// Closer and more centered is better.
			const float Score = Distance * (1.f + Angle / HalfAngle);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = Candidate;
			}
		}
		return Best;
	}
}
