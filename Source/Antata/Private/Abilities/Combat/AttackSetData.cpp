// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/AttackSetData.h"

#include "Misc/DataValidation.h"


int32 UAttackSetData::FindEntry(const FGameplayTagContainer& OwnerTags) const
{

	auto Check = [&](int32 i)
	{
		if (!Nodes.IsValidIndex(i)) { return false; }
		const auto& R = Nodes[i].EntryRequirements;
		const bool bOk = R.RequirementsMet(OwnerTags);
		return bOk;
	};

	if (EntryNodes.IsEmpty()) { return Check(0) ? 0 : INDEX_NONE; }
	for (const int32 Index : EntryNodes) { if (Check(Index)) return Index; }
	return INDEX_NONE;
}

int32 UAttackSetData::FindNext(int32 FromNode, const FGameplayTagContainer& OwnerTags) const
{
	if (!Nodes.IsValidIndex(FromNode)) return INDEX_NONE;
	for (const FComboLinks& Link : Nodes[FromNode].Links)
	{
		if (Nodes.IsValidIndex(Link.NextNode) && Link.Requirements.RequirementsMet(OwnerTags))
		{
			return Link.NextNode;
		}
	}
	return INDEX_NONE;
}

# if  WITH_EDITOR
EDataValidationResult UAttackSetData::IsDataValid(class FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (Nodes.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("No nodes to this attack Set")));
		Result = EDataValidationResult::Invalid;
	}
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		const FAttackNode& N = Nodes[i];
		if (!N.AnimMontage)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Node %d (%s): no Montage."), i, *N.Label.ToString())));
			Result = EDataValidationResult::Invalid;
		}
		for (const FComboLinks& L : N.Links)
		{
			if (!Nodes.IsValidIndex(L.NextNode))
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("Node %d (%s): link points to invalid node %d."), i, *N.Label.ToString(), L.NextNode)));
				Result = EDataValidationResult::Invalid;
			}
		}
	}
	for (const int32 E : EntryNodes)
	{
		if (!Nodes.IsValidIndex(E))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("EntryNodes contains invalid index %d."), E)));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;

}
#endif
