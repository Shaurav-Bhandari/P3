#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Abilities/Equipment/CombatEquipmentTypes.h"
#include "Abilities/Posture/PostureCombatLibrary.h"   // EPostureHitOutcome
#include "CombatLoadoutComponent.generated.h"

class UCombatItemData;
class UAttackSetData;
class UAnimMontage;
class UAnimInstance;
class USkeletalMeshComponent;
class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLoadoutChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnDefenseOutcome, ECombatDefenseKind, Kind, EPostureHitOutcome, Outcome, AActor*, Attacker);

/**
 * Owns the player's equipment STATE and keeps its presentation in agreement with it.
 *
 * Authoritative state is only FCombatLoadoutState {MainIndex, OffIndex, Grip}. Stowing is a property of Grip (the opposite
 * hand's item stays selected and is merely attached to its stow socket), so nothing is ever removed or lost, and returning to
 * Standard restores the arrangement exactly. Meshes, the anim layer, the gameplay tags and the defensive source are DERIVED from
 * the state in a single refresh, so they cannot disagree.
 *
 * The rules (cycling, grip validation, defense-source resolution) live in CombatLoadoutLogic.h, which is compiled and fuzz-tested
 * without Unreal.
 *
 * Deliberately NOT responsible for: damage, posture, hit resolution, combo execution, individual counter mechanics.
 * Single-player: nothing here is replicated.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class ANTATA_API UCombatLoadoutComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UCombatLoadoutComponent();

	/* ---- configuration (set on the component in your character Blueprint) ---- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Options") TArray<TObjectPtr<UCombatItemData>> MainHandOptions;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Options") TArray<TObjectPtr<UCombatItemData>> OffHandOptions;
	/** Adds an "empty hand" entry at the end of the main-hand cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Options") bool bAllowEmptyMainHand = false;
	/** Adds an "empty hand" entry at the end of the offhand cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Options") bool bAllowEmptyOffHand = true;
	/** Initial selection: index into the cycle list (your options in order, then the empty entry if allowed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Start", meta = (ClampMin = "0")) int32 StartMainIndex = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Start", meta = (ClampMin = "0")) int32 StartOffIndex = 0;

	/* ---- events (Blueprint) ---- */
	/** After every committed change of the equipment state (and once at start). */
	UPROPERTY(BlueprintAssignable, Category = "Loadout") FOnLoadoutChanged OnLoadoutChanged;
	/** A deflect or block resolved against the active defensive source. Spawn the source's SuccessFX here. */
	UPROPERTY(BlueprintAssignable, Category = "Loadout") FOnDefenseOutcome OnDefenseOutcome;

	/* ---- queries ---- */
	UFUNCTION(BlueprintPure, Category = "Loadout") FCombatLoadoutState GetState() const { return State; }
	UFUNCTION(BlueprintPure, Category = "Loadout") ECombatGripMode GetGripMode() const { return State.Grip; }
	UFUNCTION(BlueprintPure, Category = "Loadout") UCombatItemData* GetMainHandItem() const { return GetItem(ECombatHandSlot::MainHand); }
	UFUNCTION(BlueprintPure, Category = "Loadout") UCombatItemData* GetOffHandItem() const { return GetItem(ECombatHandSlot::OffHand); }
	UFUNCTION(BlueprintPure, Category = "Loadout") ECombatDefenseKind GetActiveDefenseKind() const { return CachedDefense.Kind; }
	UFUNCTION(BlueprintPure, Category = "Loadout") bool IsTransitionActive() const { return bTransitionActive; }

	UCombatItemData* GetItem(ECombatHandSlot Hand) const;
	/** The item in this hand if (and only if) it is currently stowed by a two-handed grip. */
	UCombatItemData* GetStowedItem(ECombatHandSlot Hand) const;
	int32 GetCycleCount(ECombatHandSlot Hand) const;
	/** Entry of the cycle list; nullptr is the empty-hand entry (or out of range). */
	UCombatItemData* GetCycleListItem(ECombatHandSlot Hand, int32 Index) const;

	/** The resolved defensive source (one place decides it). Invalid when the current configuration cannot defend. */
	const FCombatDefenseSource& GetActiveDefenseSource() const { return CachedDefense; }
	/** Attack set of the active configuration (one-handed, with shield, or two-handed), or null. */
	UAttackSetData* GetActiveAttackSet() const;

	bool CanCycle(ECombatHandSlot Hand) const;
	bool CanToggleGrip(ECombatGripMode Target) const;
	/** The transition montage the switching ability should play for this operation right now (may be null). */
	UAnimMontage* GetSwitchMontage(ECombatSwitchOp Op) const;

	/* ---- transition lifecycle: used by the switching abilities only ---- */
	/** false if a transition is already running. */
	bool BeginTransition();
	void EndTransition();
	/** Atomic: validates again, changes the state and refreshes meshes, anim layer, tags and defense source together.
	 *  Only valid inside a transition. On false the state is untouched. */
	bool CommitCycle(ECombatHandSlot Hand);
	bool CommitToggleGrip(ECombatGripMode Target);

	/** Called by the hit pipeline after a deflect/block was resolved against this component's owner. */
	void NotifyDefenseOutcome(EPostureHitOutcome Outcome, AActor* Attacker);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BuildCycleLists();
	void ApplyState(const FCombatLoadoutState& NewState);
	void RefreshPresentation();
	void UpdateEquipmentMesh(ECombatHandSlot Hand);
	void ApplyAnimLayer(TSubclassOf<UAnimInstance> Desired);
	void SyncTags();
	void ReleasePresentation();
	USkeletalMeshComponent* GetOwnerMesh() const;
	UAbilitySystemComponent* GetOwnerASC() const;

	/** Cycle lists: sanitized copies of the options, plus a nullptr entry for the empty hand. */
	UPROPERTY(Transient) TArray<TObjectPtr<UCombatItemData>> MainList;
	UPROPERTY(Transient) TArray<TObjectPtr<UCombatItemData>> OffList;

	UPROPERTY(VisibleAnywhere, Category = "Loadout|Debug") FCombatLoadoutState State;
	bool bTransitionActive = false;

	FCombatDefenseSource CachedDefense;
	FGameplayTagContainer AppliedTags;
	TSubclassOf<UAnimInstance> LinkedLayer;
	TWeakObjectPtr<USkeletalMeshComponent> MeshComps[2];
	TWeakObjectPtr<const UCombatItemData> MeshItems[2];
	bool bWarnedNoASC = false;
};
