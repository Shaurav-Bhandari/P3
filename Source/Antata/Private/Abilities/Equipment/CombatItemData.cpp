#include "Abilities/Equipment/CombatItemData.h"
#include "Misc/DataValidation.h"

FName UCombatItemData::GetHeldSocket(ECombatHandSlot Hand, bool bTwoHanded) const
{
	if (bTwoHanded && !TwoHandedSocket.IsNone()) { return TwoHandedSocket; }
	return Hand == ECombatHandSlot::MainHand ? MainHandSocket : OffHandSocket;
}

FName UCombatItemData::GetStowSocket(ECombatHandSlot FromHand) const
{
	if (FromHand == ECombatHandSlot::OffHand && !StowedSocketOffHand.IsNone()) { return StowedSocketOffHand; }
	return StowedSocket;
}

const FCombatGripConfig& UCombatItemData::GetGripConfig(bool bTwoHanded, bool bWithShield) const
{
	if (bTwoHanded) { return TwoHanded; }
	if (bWithShield && bHasWithShieldVariant) { return OneHandedWithShield; }
	return OneHanded;
}

#if WITH_EDITOR
EDataValidationResult UCombatItemData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	auto Error = [&](const TCHAR* Message)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), Message)));
		Result = EDataValidationResult::Invalid;
	};
	auto Warn = [&](const TCHAR* Message)
	{
		Context.AddWarning(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), Message)));
	};

	if (ItemId.IsNone()) { Error(TEXT("ItemId is not set.")); }
	if (Mesh.IsNull()) { Error(TEXT("No Mesh: the item would be invisible.")); }
	if (!bCanEquipMainHand && !bCanEquipOffHand) { Error(TEXT("Not equippable in any hand.")); }
	if (bCanEquipMainHand && MainHandSocket.IsNone()) { Error(TEXT("MainHandSocket is empty but the item can be equipped in the main hand.")); }
	if (bCanEquipOffHand && OffHandSocket.IsNone()) { Error(TEXT("OffHandSocket is empty but the item can be equipped in the offhand.")); }
	if (StowedSocket.IsNone()) { Warn(TEXT("StowedSocket is empty: a stowed item will sit at the mesh origin.")); }

	if (Category == ECombatItemCategory::Shield)
	{
		if (!OneHanded.Defense.bEnabled) { Error(TEXT("A shield needs OneHanded.Defense enabled.")); }
		if (bSupportsTwoHanded) { Warn(TEXT("Shield is set to support two-handed use. That is allowed but unusual.")); }
	}
	else
	{
		if (!OneHanded.AttackSet) { Warn(TEXT("OneHanded.AttackSet is empty: this weapon cannot attack one-handed.")); }
		if (!OneHanded.Defense.bEnabled) { Warn(TEXT("OneHanded.Defense is disabled: no weapon parry one-handed.")); }
	}

	if (bSupportsTwoHanded)
	{
		if (Category == ECombatItemCategory::Weapon && !TwoHanded.AttackSet) { Warn(TEXT("TwoHanded.AttackSet is empty: no attacks when two-handed.")); }
		if (!TwoHanded.Defense.bEnabled) { Warn(TEXT("TwoHanded.Defense is disabled: no defense when two-handed.")); }
	}
	if (bHasWithShieldVariant && Category == ECombatItemCategory::Shield) { Warn(TEXT("bHasWithShieldVariant has no effect on a shield.")); }

	return Result;
}
#endif
