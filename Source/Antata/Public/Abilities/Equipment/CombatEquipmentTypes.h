#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Abilities/Posture/PostureCombatLibrary.h"   // FPostureRules
#include "CombatEquipmentTypes.generated.h"

class UAnimMontage;
class UAnimInstance;
class UAttackSetData;
class USoundBase;
class UCombatItemData;

// NOTE: the numeric values of these enums are mirrored by CombatLogic::* in CombatLoadoutLogic.h (checked by static_assert
// in CombatLoadoutComponent.cpp). Do not reorder them.

UENUM(BlueprintType)
enum class ECombatHandSlot : uint8 { MainHand, OffHand };

UENUM(BlueprintType)
enum class ECombatItemCategory : uint8 { Weapon, Shield };

UENUM(BlueprintType)
enum class ECombatGripMode : uint8
{
	Standard,          // independent main hand and offhand
	TwoHandMainHand,   // main-hand item held in both hands, offhand item stowed
	TwoHandOffHand     // offhand item held in both hands, main-hand item stowed
};

/** Which defensive interaction the current configuration provides. Resolved in ONE place: UCombatLoadoutComponent. */
UENUM(BlueprintType)
enum class ECombatDefenseKind : uint8 { None, WeaponParry, TwoHandParry, Shield };

UENUM(BlueprintType)
enum class ECombatSwitchOp : uint8 { CycleMainHand, CycleOffHand, ToggleTwoHandMain, ToggleTwoHandOff };

/** Presentation of one configuration. All montages are optional; a missing one is handled safely. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatGripPresentation
{
	GENERATED_BODY()

	/** Linked anim layer class applied to the character mesh while this configuration is the active one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSubclassOf<UAnimInstance> AnimLayer;
	/** Played when this configuration is entered (item equipped, or two-handed grip entered). Needs an Equipment Commit notify. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> EnterMontage;
	/** Played when this configuration is left through a grip toggle (return to one-handed) or the item is swapped for an empty hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> ExitMontage;
};

/** Defender-side posture interaction of a defensive source. Replaces the matching fields of the attacker's FPostureRules. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatDefenseTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) float GuardHalfAngle = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BlockPostureScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BlockHealthScale = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DeflectDefenderPostureScale = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DeflectAttackerPostureScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MinDeflectAttackerPosture = 10.f;

	void ApplyTo(FPostureRules& Rules) const
	{
		Rules.GuardHalfAngle = GuardHalfAngle;
		Rules.BlockPostureScale = BlockPostureScale;
		Rules.BlockHealthScale = BlockHealthScale;
		Rules.DeflectDefenderPostureScale = DeflectDefenderPostureScale;
		Rules.DeflectAttackerPostureScale = DeflectAttackerPostureScale;
		Rules.MinDeflectAttackerPosture = MinDeflectAttackerPosture;
	}
};

/** Everything one defensive source provides. A configuration with bEnabled = false provides no defense. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatDefenseConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bEnabled = false;
	/** Defensive montage (parry swing or guard stance). Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> DefenseMontage;
	/** true: sustained guard until the input is released (shield). false: a single timed parry (weapon). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bHoldToBlock = false;
	/** Seconds from activation during which an incoming hit is DEFLECTED (parry / perfect block). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0")) float DeflectWindow = 0.2f;
	/** Tap parry only: committed time after the window closes (anti-mash; the player is exposed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0")) float RecoveryDuration = 0.4f;
	/** Follow-up window (State.Counter.Opening) granted by a successful deflect. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0")) float OpeningDuration = 1.0f;
	/** Posture interaction for hits resolved against this source. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FCombatDefenseTuning Tuning;
	/** Extra gameplay event sent to the defender on a successful deflect (optional). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag SuccessEventTag;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> SuccessSound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> BlockSound;
	/** Niagara or Cascade system. The component does not spawn it: bind OnDefenseOutcome in Blueprint and read this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AllowedClasses = "/Script/Niagara.NiagaraSystem,/Script/Engine.ParticleSystem"))
	TObjectPtr<UObject> SuccessFX;
};

/** One way an item can be used: its presentation, the attacks it offers and the defense it provides. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatGripConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FCombatGripPresentation Presentation;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAttackSetData> AttackSet;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FCombatDefenseConfig Defense;
};

/** The authoritative equipment state. Everything else (meshes, anim layer, tags, defense source) is derived from it. */
USTRUCT(BlueprintType)
struct ANTATA_API FCombatLoadoutState
{
	GENERATED_BODY()

	/** Index into the main-hand cycle list (items in order, then the empty entry when allowed). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 MainIndex = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 OffIndex = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) ECombatGripMode Grip = ECombatGripMode::Standard;
};

/** The resolved defensive source. Pointers stay valid while the item asset is loaded (the component references its items). */
struct FCombatDefenseSource
{
	ECombatDefenseKind Kind = ECombatDefenseKind::None;
	const UCombatItemData* Item = nullptr;
	ECombatHandSlot Hand = ECombatHandSlot::MainHand;
	const FCombatDefenseConfig* Config = nullptr;

	bool IsValid() const { return Kind != ECombatDefenseKind::None && Config != nullptr; }
};
