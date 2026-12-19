#include "AI/CombatMovesetData.h"
#include "Abilities/Combat/AttackSetData.h" // your combo graph
#include "AI/CombatData.h"
#include "AI/Ga_CombatCombo.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
	const FCombatMoveSpec& DefaultMove()
	{
		static const FCombatMoveSpec Default;
		return Default;
	}
}

const FCombatMoveSpec* UCombatMovesetData::FindMove(FName NodeLabel) const
{
	if (NodeLabel.IsNone()) return nullptr;
	return Moves.FindByPredicate([NodeLabel](const FCombatMoveSpec& M) { return M.NodeLabel == NodeLabel; });
}

const FCombatMoveSpec& UCombatMovesetData::GetMove(FName NodeLabel) const
{
	const FCombatMoveSpec* M = FindMove(NodeLabel);
	return M ? *M : DefaultMove();
}

const FCombatMoveSpec& UCombatMovesetData::GetMoveForNode(int32 NodeIndex) const
{
	if (AttackSet && AttackSet->Nodes.IsValidIndex(NodeIndex)) return GetMove(AttackSet->Nodes[NodeIndex].Label);
	return DefaultMove();
}

int32 UCombatMovesetData::ResolveEntry(const UCombatPattern* Pattern, const FGameplayTagContainer& OwnerTags) const
{
	if (!AttackSet) return INDEX_NONE;
	FGameplayTagContainer Tags = OwnerTags;
	if (Pattern) Tags.AppendTags(Pattern->EntryTags);   // same tags the brain adds to the owner at activation
	return AttackSet->FindEntry(Tags);
}

#if WITH_EDITOR
EDataValidationResult UCombatMovesetData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Msg) { Context.AddError(FText::FromString(Msg)); Result = EDataValidationResult::Invalid; };
	auto Warn = [&](const FString& Msg) { Context.AddWarning(FText::FromString(Msg)); };

	if (!AttackSet) { Fail(TEXT("AttackSet is not set.")); return Result; }
	if (!AbilityClass) Fail(TEXT("AbilityClass is not set."));

	// Node labels are the join key: must be unique to be usable.
	TMap<FName, int32> LabelToNode;
	for (int32 i = 0; i < AttackSet->Nodes.Num(); ++i)
	{
		const FName L = AttackSet->Nodes[i].Label;
		if (L.IsNone()) continue;
		if (LabelToNode.Contains(L)) Warn(FString::Printf(TEXT("AttackSet has duplicate node label '%s'; metadata binds to the first."), *L.ToString()));
		else LabelToNode.Add(L, i);
	}

	TSet<FName> Seen;
	for (const FCombatMoveSpec& M : Moves)
	{
		const FString Name = M.NodeLabel.ToString();
		if (M.NodeLabel.IsNone()) { Fail(TEXT("A move has no NodeLabel.")); continue; }
		if (Seen.Contains(M.NodeLabel)) Fail(FString::Printf(TEXT("Duplicate move for '%s'."), *Name));
		Seen.Add(M.NodeLabel);

		const int32* NodeIdx = LabelToNode.Find(M.NodeLabel);
		if (!NodeIdx) { Fail(FString::Printf(TEXT("Move '%s' matches no node label in the AttackSet."), *Name)); continue; }

		if (M.MinRange > M.MaxRange) Fail(FString::Printf(TEXT("'%s': MinRange > MaxRange."), *Name));
		if (M.PreferredRange < M.MinRange || M.PreferredRange > M.MaxRange) Warn(FString::Printf(TEXT("'%s': PreferredRange is outside [MinRange, MaxRange]."), *Name));
		if (M.Tracking.End >= 0.f && M.Tracking.End < M.Tracking.Start) Warn(FString::Printf(TEXT("'%s': Tracking End < Start."), *Name));
		if (M.PostureDamage > 0.f && !PostureEffect) Warn(FString::Printf(TEXT("'%s': PostureDamage set but moveset has no PostureEffect."), *Name));

		// Cross-check AI range against the node's real hit reach (existing FAttackTrace).
		const FAttackNode& N = AttackSet->Nodes[*NodeIdx];
		float Reach = N.Trace.Distance + N.Trace.Radius + FMath::Max(0.f, N.Trace.Offset.X);
		if (M.Movement.Kind == ECombatMoveKind::TowardTarget) Reach += M.Movement.Distance;
		if (M.MaxRange > Reach + 50.f)
		{
			Warn(FString::Printf(TEXT("'%s': MaxRange %.0f exceeds node hit reach ~%.0f (Trace + movement). The AI would start attacks that cannot connect."), *Name, M.MaxRange, Reach));
		}
	}

	for (const FAttackNode& N : AttackSet->Nodes)
	{
		if (!N.Label.IsNone() && !Seen.Contains(N.Label)) Warn(FString::Printf(TEXT("Node '%s' has no move spec (defaults used)."), *N.Label.ToString()));
	}

	for (const UCombatPattern* P : Patterns)
	{
		if (!P) { Fail(TEXT("Patterns contains an empty entry.")); continue; }
		if (ResolveEntry(P, FGameplayTagContainer()) == INDEX_NONE)
		{
			Warn(FString::Printf(TEXT("Pattern '%s': no entry node resolves from its EntryTags (check FAttackNode::EntryRequirements / EntryNodes)."), *P->GetName()));
		}
	}
	return Result;
}
#endif
