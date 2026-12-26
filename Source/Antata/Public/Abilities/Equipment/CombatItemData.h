#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Abilities/Equipment/CombatEquipmentTypes.h"
#include "CombatItemData.generated.h"

class USkeletalMesh;

/**
 * One reusable equipment definition (a weapon or a shield). Pure data: nothing about a specific item is hard-coded anywhere.
 * Examples: DA_Weapon_Scimitar, DA_Shield_Antata. See Docs/EQUIPMENT_SYSTEM.md for the configuration walkthrough.
 */
UCLASS(BlueprintType)
class ANTATA_API UCombatItemData : public UDataAsset
{
	GENERATED_BODY()
public:
	/* ---- identity ---- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName ItemId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") ECombatItemCategory Category = ECombatItemCategory::Weapon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FGameplayTagContainer ItemTags;

	/* ---- hands ---- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands") bool bCanEquipMainHand = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands") bool bCanEquipOffHand = false;
	/** Shields do NOT support two-handed use unless you tick this and configure the TwoHanded grip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands") bool bSupportsTwoHanded = false;

	/* ---- visuals and sockets (names on the CHARACTER skeleton) ---- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals") TSoftObjectPtr<USkeletalMesh> Mesh;
	/** Socket used while held in the main hand (one-handed). Required if bCanEquipMainHand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets") FName MainHandSocket;
	/** Socket used while held in the offhand (one-handed). Required if bCanEquipOffHand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets") FName OffHandSocket;
	/** Socket used while held with both hands. Optional: empty falls back to the hand's normal socket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets") FName TwoHandedSocket;
	/** Where the item rests while stowed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets") FName StowedSocket;
	/** Optional different resting place when stowed FROM the offhand (empty = StowedSocket). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets") FName StowedSocketOffHand;

	/* ---- configurations ---- */
	/** Item used one-handed. For a shield this is its defensive configuration. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Configs") FCombatGripConfig OneHanded;
	/** Optional: main-hand weapon while an offhand shield is held (its own attacks and stance). Falls back to OneHanded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Configs") bool bHasWithShieldVariant = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Configs", meta = (EditCondition = "bHasWithShieldVariant")) FCombatGripConfig OneHandedWithShield;
	/** Used when the item is held with both hands. Only meaningful when bSupportsTwoHanded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Configs", meta = (EditCondition = "bSupportsTwoHanded")) FCombatGripConfig TwoHanded;

	bool IsShield() const { return Category == ECombatItemCategory::Shield; }
	bool CanEquipIn(ECombatHandSlot Hand) const { return Hand == ECombatHandSlot::MainHand ? bCanEquipMainHand : bCanEquipOffHand; }
	FName GetHeldSocket(ECombatHandSlot Hand, bool bTwoHanded) const;
	FName GetStowSocket(ECombatHandSlot FromHand) const;
	/** bWithShield only matters for one-handed use (an offhand shield is held). */
	const FCombatGripConfig& GetGripConfig(bool bTwoHanded, bool bWithShield) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
