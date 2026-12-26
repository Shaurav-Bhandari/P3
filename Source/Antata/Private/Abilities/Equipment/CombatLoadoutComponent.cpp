#include "Abilities/Equipment/CombatLoadoutComponent.h"
#include "Abilities/Equipment/CombatItemData.h"
#include "Abilities/Equipment/CombatLoadoutLogic.h"
#include "Abilities/Equipment/EquipmentTags.h"
#include "Abilities/Combat/AttackSetData.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace CL = CombatLogic;

// The Unreal enums and the UE-independent logic enums must stay numerically identical (they are cast to each other).
static_assert(static_cast<uint8>(ECombatHandSlot::MainHand) == static_cast<uint8>(CL::Hand::MainHand), "hand enum mismatch");
static_assert(static_cast<uint8>(ECombatHandSlot::OffHand) == static_cast<uint8>(CL::Hand::OffHand), "hand enum mismatch");
static_assert(static_cast<uint8>(ECombatGripMode::Standard) == static_cast<uint8>(CL::GripMode::Standard), "grip enum mismatch");
static_assert(static_cast<uint8>(ECombatGripMode::TwoHandMainHand) == static_cast<uint8>(CL::GripMode::TwoHandMainHand), "grip enum mismatch");
static_assert(static_cast<uint8>(ECombatGripMode::TwoHandOffHand) == static_cast<uint8>(CL::GripMode::TwoHandOffHand), "grip enum mismatch");
static_assert(static_cast<uint8>(ECombatDefenseKind::None) == static_cast<uint8>(CL::DefenseKind::NoDefense), "defense enum mismatch");
static_assert(static_cast<uint8>(ECombatDefenseKind::WeaponParry) == static_cast<uint8>(CL::DefenseKind::WeaponParry), "defense enum mismatch");
static_assert(static_cast<uint8>(ECombatDefenseKind::TwoHandParry) == static_cast<uint8>(CL::DefenseKind::TwoHandParry), "defense enum mismatch");
static_assert(static_cast<uint8>(ECombatDefenseKind::Shield) == static_cast<uint8>(CL::DefenseKind::Shield), "defense enum mismatch");

namespace
{
	CL::Hand ToHand(ECombatHandSlot Slot) { return static_cast<CL::Hand>(Slot); }
	ECombatHandSlot ToSlot(CL::Hand Hand) { return static_cast<ECombatHandSlot>(Hand); }

	CL::State ToLogic(const FCombatLoadoutState& S)
	{
		CL::State R;
		R.MainIndex = S.MainIndex;
		R.OffIndex = S.OffIndex;
		R.Mode = static_cast<CL::GripMode>(S.Grip);
		return R;
	}

	CL::ItemTraits MakeTraits(const UCombatItemData* Item)
	{
		CL::ItemTraits T;               // default: the empty hand
		if (!Item) { return T; }
		T.bPresent = true;
		T.bShield = Item->IsShield();
		T.bMainOk = Item->bCanEquipMainHand;
		T.bOffOk = Item->bCanEquipOffHand;
		T.bTwoHandOk = Item->bSupportsTwoHanded;
		T.bDefenseOneHanded = Item->OneHanded.Defense.bEnabled;
		T.bDefenseTwoHanded = Item->bSupportsTwoHanded && Item->TwoHanded.Defense.bEnabled;
		return T;
	}

	struct FListGetter
	{
		const UCombatLoadoutComponent* Comp;
		CL::ItemTraits operator()(CL::Hand Hand, int Index) const
		{
			return MakeTraits(Comp->GetCycleListItem(ToSlot(Hand), Index));
		}
	};
}

UCombatLoadoutComponent::UCombatLoadoutComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCombatLoadoutComponent::BeginPlay()
{
	Super::BeginPlay();
	BuildCycleLists();

	State = FCombatLoadoutState();
	State.MainIndex = FMath::Clamp(StartMainIndex, 0, MainList.Num() - 1);
	State.OffIndex = FMath::Clamp(StartOffIndex, 0, OffList.Num() - 1);

	RefreshPresentation();
}

void UCombatLoadoutComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleasePresentation();
	Super::EndPlay(EndPlayReason);
}

void UCombatLoadoutComponent::BuildCycleLists()
{
	auto Build = [this](const TArray<TObjectPtr<UCombatItemData>>& Options, ECombatHandSlot Hand, bool bAllowEmpty, TArray<TObjectPtr<UCombatItemData>>& Out, const TCHAR* Name)
	{
		Out.Reset();
		for (const TObjectPtr<UCombatItemData>& Item : Options)
		{
			if (!Item)
			{
				UE_LOG(LogCombatLoadout, Warning, TEXT("%s: empty entry in %s options skipped."), *GetNameSafe(GetOwner()), Name);
				continue;
			}
			if (!Item->CanEquipIn(Hand))
			{
				UE_LOG(LogCombatLoadout, Warning, TEXT("%s: %s cannot be equipped in the %s and was skipped."), *GetNameSafe(GetOwner()), *Item->GetName(), Name);
				continue;
			}
			Out.Add(Item);
		}
		if (bAllowEmpty || Out.IsEmpty())
		{
			// A list is never empty: an empty hand is the safe fallback, so indices are always valid.
			Out.Add(nullptr);
		}
	};
	Build(MainHandOptions, ECombatHandSlot::MainHand, bAllowEmptyMainHand, MainList, TEXT("main hand"));
	Build(OffHandOptions, ECombatHandSlot::OffHand, bAllowEmptyOffHand, OffList, TEXT("offhand"));
}

/* ------------------------------------------------------------------------------------------------------------------ */
/* Queries                                                                                                            */
/* ------------------------------------------------------------------------------------------------------------------ */

int32 UCombatLoadoutComponent::GetCycleCount(ECombatHandSlot Hand) const
{
	return Hand == ECombatHandSlot::MainHand ? MainList.Num() : OffList.Num();
}

UCombatItemData* UCombatLoadoutComponent::GetCycleListItem(ECombatHandSlot Hand, int32 Index) const
{
	const TArray<TObjectPtr<UCombatItemData>>& List = Hand == ECombatHandSlot::MainHand ? MainList : OffList;
	return List.IsValidIndex(Index) ? List[Index].Get() : nullptr;
}

UCombatItemData* UCombatLoadoutComponent::GetItem(ECombatHandSlot Hand) const
{
	return GetCycleListItem(Hand, Hand == ECombatHandSlot::MainHand ? State.MainIndex : State.OffIndex);
}

UCombatItemData* UCombatLoadoutComponent::GetStowedItem(ECombatHandSlot Hand) const
{
	UCombatItemData* Item = GetItem(Hand);
	if (!Item) { return nullptr; }
	const CL::Placement P = CL::PlacementFor(ToLogic(State), ToHand(Hand), MakeTraits(Item));
	return P == CL::Placement::Stowed ? Item : nullptr;
}

UAttackSetData* UCombatLoadoutComponent::GetActiveAttackSet() const
{
	const auto L = CL::MakeLists(MainList.Num(), OffList.Num(), FListGetter{this});
	const CL::Selection Sel = CL::ResolveActiveConfig(L, ToLogic(State));
	if (!Sel.bValid) { return nullptr; }
	const UCombatItemData* Item = GetItem(ToSlot(Sel.Owner));
	if (!Item) { return nullptr; }
	const FCombatGripConfig& Config = Item->GetGripConfig(Sel.Variant == CL::ConfigVariant::TwoHanded, Sel.Variant == CL::ConfigVariant::OneHandedWithShield);
	return Config.AttackSet;
}

bool UCombatLoadoutComponent::CanCycle(ECombatHandSlot Hand) const
{
	const auto L = CL::MakeLists(MainList.Num(), OffList.Num(), FListGetter{this});
	return CL::NextCycleIndex(L, ToLogic(State), ToHand(Hand)) >= 0;
}

bool UCombatLoadoutComponent::CanToggleGrip(ECombatGripMode Target) const
{
	const auto L = CL::MakeLists(MainList.Num(), OffList.Num(), FListGetter{this});
	return CL::CanToggleGrip(L, ToLogic(State), static_cast<CL::GripMode>(Target));
}

UAnimMontage* UCombatLoadoutComponent::GetSwitchMontage(ECombatSwitchOp Op) const
{
	const auto L = CL::MakeLists(MainList.Num(), OffList.Num(), FListGetter{this});
	const CL::State Current = ToLogic(State);

	switch (Op)
	{
	case ECombatSwitchOp::CycleMainHand:
	case ECombatSwitchOp::CycleOffHand:
	{
		const ECombatHandSlot Hand = Op == ECombatSwitchOp::CycleMainHand ? ECombatHandSlot::MainHand : ECombatHandSlot::OffHand;
		const int32 Next = CL::NextCycleIndex(L, Current, ToHand(Hand));
		if (Next < 0) { return nullptr; }

		CL::State Target = Current;
		(Hand == ECombatHandSlot::MainHand ? Target.MainIndex : Target.OffIndex) = Next;

		if (const UCombatItemData* Incoming = GetCycleListItem(Hand, Next))
		{
			const bool bTwoHanded = Target.Mode != CL::GripMode::Standard && CL::HandOfGrip(Target.Mode) == ToHand(Hand);
			const CL::ItemTraits Off = L.At(CL::Hand::OffHand, Target.OffIndex);
			const bool bWithShield = Hand == ECombatHandSlot::MainHand && Off.bPresent && Off.bShield;
			return Incoming->GetGripConfig(bTwoHanded, bWithShield).Presentation.EnterMontage;
		}
		// Swapping to an empty hand: play the outgoing item's exit montage.
		if (const UCombatItemData* Outgoing = GetItem(Hand))
		{
			return Outgoing->GetGripConfig(false, false).Presentation.ExitMontage;
		}
		return nullptr;
	}
	case ECombatSwitchOp::ToggleTwoHandMain:
	case ECombatSwitchOp::ToggleTwoHandOff:
	{
		const ECombatGripMode Target = Op == ECombatSwitchOp::ToggleTwoHandMain ? ECombatGripMode::TwoHandMainHand : ECombatGripMode::TwoHandOffHand;
		if (!CanToggleGrip(Target)) { return nullptr; }
		const ECombatHandSlot Hand = Op == ECombatSwitchOp::ToggleTwoHandMain ? ECombatHandSlot::MainHand : ECombatHandSlot::OffHand;
		const UCombatItemData* Item = GetItem(Hand);
		if (!Item) { return nullptr; }
		const FCombatGripPresentation& P = Item->TwoHanded.Presentation;
		return State.Grip == Target ? P.ExitMontage.Get() : P.EnterMontage.Get();   // leaving vs entering
	}
	}
	return nullptr;
}

/* ------------------------------------------------------------------------------------------------------------------ */
/* Transition lifecycle                                                                                               */
/* ------------------------------------------------------------------------------------------------------------------ */

bool UCombatLoadoutComponent::BeginTransition()
{
	if (bTransitionActive) { return false; }
	bTransitionActive = true;
	return true;
}

void UCombatLoadoutComponent::EndTransition()
{
	bTransitionActive = false;
}

bool UCombatLoadoutComponent::CommitCycle(ECombatHandSlot Hand)
{
	if (!bTransitionActive)
	{
		UE_LOG(LogCombatLoadout, Warning, TEXT("%s: CommitCycle outside a transition was ignored."), *GetNameSafe(GetOwner()));
		return false;
	}
	const auto L = CL::MakeLists(MainList.Num(), OffList.Num(), FListGetter{this});
	const int32 Next = CL::NextCycleIndex(L, ToLogic(State), ToHand(Hand)); // validated again at the commit point
	if (Next < 0) { return false; }

	FCombatLoadoutState NewState = State;
	(Hand == ECombatHandSlot::MainHand ? NewState.MainIndex : NewState.OffIndex) = Next;
	ApplyState(NewState);
	return true;
}

bool UCombatLoadoutComponent::CommitToggleGrip(ECombatGripMode Target)
{
	if (!bTransitionActive)
	{
		UE_LOG(LogCombatLoadout, Warning, TEXT("%s: CommitToggleGrip outside a transition was ignored."), *GetNameSafe(GetOwner()));
		return false;
	}
	if (!CanToggleGrip(Target)) { return false; }

	FCombatLoadoutState NewState = State;
	NewState.Grip = static_cast<ECombatGripMode>(CL::ApplyToggle(ToLogic(State), static_cast<CL::GripMode>(Target)).Mode);
	ApplyState(NewState);
	return true;
}

void UCombatLoadoutComponent::ApplyState(const FCombatLoadoutState& NewState)
{
	State = NewState;
	RefreshPresentation(); // meshes, anim layer, defense source, tags: all from State, in one step
}

/* ------------------------------------------------------------------------------------------------------------------ */
/* Presentation (always derived from State)                                                                           */
/* ------------------------------------------------------------------------------------------------------------------ */

void UCombatLoadoutComponent::RefreshPresentation()
{
	const auto L = CL::MakeLists(MainList.Num(), OffList.Num(), FListGetter{this});
	const CL::State LogicState = ToLogic(State);

	// 1) meshes and attachments
	UpdateEquipmentMesh(ECombatHandSlot::MainHand);
	UpdateEquipmentMesh(ECombatHandSlot::OffHand);

	// 2) anim layer of the active configuration
	TSubclassOf<UAnimInstance> DesiredLayer;
	const CL::Selection Sel = CL::ResolveActiveConfig(L, LogicState);
	if (Sel.bValid)
	{
		if (const UCombatItemData* Item = GetItem(ToSlot(Sel.Owner)))
		{
			DesiredLayer = Item->GetGripConfig(Sel.Variant == CL::ConfigVariant::TwoHanded, Sel.Variant == CL::ConfigVariant::OneHandedWithShield).Presentation.AnimLayer;
		}
	}
	ApplyAnimLayer(DesiredLayer);

	// 3) the defensive source: the single resolution point
	CachedDefense = FCombatDefenseSource();
	const CL::DefenseResult Defense = CL::ResolveDefense(L, LogicState);
	if (Defense.Kind != CL::DefenseKind::NoDefense)
	{
		if (const UCombatItemData* Item = GetItem(ToSlot(Defense.Owner)))
		{
			CachedDefense.Kind = static_cast<ECombatDefenseKind>(Defense.Kind);
			CachedDefense.Item = Item;
			CachedDefense.Hand = ToSlot(Defense.Owner);
			CachedDefense.Config = &Item->GetGripConfig(Defense.Variant == CL::ConfigVariant::TwoHanded, false).Defense;
		}
	}

	// 4) gameplay tags (mirrors of the above)
	SyncTags();

	OnLoadoutChanged.Broadcast();
}

USkeletalMeshComponent* UCombatLoadoutComponent::GetOwnerMesh() const
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		return Character->GetMesh();
	}
	return nullptr;
}

void UCombatLoadoutComponent::UpdateEquipmentMesh(ECombatHandSlot Hand)
{
	const int32 Slot = static_cast<int32>(Hand);
	const UCombatItemData* Item = GetItem(Hand);
	const CL::Placement Place = CL::PlacementFor(ToLogic(State), ToHand(Hand), MakeTraits(Item));

	USkeletalMeshComponent* Comp = MeshComps[Slot].Get();
	if (Place == CL::Placement::Empty || !Item)
	{
		if (Comp) { Comp->SetVisibility(false); }
		MeshItems[Slot].Reset();
		return;
	}

	USkeletalMeshComponent* Parent = GetOwnerMesh();
	if (!Parent)
	{
		UE_LOG(LogCombatLoadout, Warning, TEXT("%s: no character mesh to attach equipment to."), *GetNameSafe(GetOwner()));
		return;
	}

	if (!Comp)
	{
		const TCHAR* CompName = Hand == ECombatHandSlot::MainHand ? TEXT("Equip_MainHand") : TEXT("Equip_OffHand");
		Comp = NewObject<USkeletalMeshComponent>(GetOwner(), USkeletalMeshComponent::StaticClass(), CompName);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->RegisterComponent();
		MeshComps[Slot] = Comp;
	}

	if (MeshItems[Slot].Get() != Item)
	{
		USkeletalMesh* Mesh = Item->Mesh.LoadSynchronous();
		if (!Mesh)
		{
			UE_LOG(LogCombatLoadout, Warning, TEXT("%s: %s has no loadable Mesh; it stays hidden."), *GetNameSafe(GetOwner()), *Item->GetName());
			Comp->SetVisibility(false);
			MeshItems[Slot].Reset();
			return;
		}
		Comp->SetSkeletalMesh(Mesh, true);
		MeshItems[Slot] = Item;
	}

	FName Socket = Place == CL::Placement::Stowed ? Item->GetStowSocket(Hand) : Item->GetHeldSocket(Hand, Place == CL::Placement::HeldTwoHanded);
	if (!Socket.IsNone() && !Parent->DoesSocketExist(Socket))
	{
		UE_LOG(LogCombatLoadout, Warning, TEXT("%s: socket '%s' (for %s) does not exist on the character mesh; attaching to the mesh root instead."),
			*GetNameSafe(GetOwner()), *Socket.ToString(), *Item->GetName());
		Socket = NAME_None;
	}
	Comp->AttachToComponent(Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	Comp->SetVisibility(true);
}

void UCombatLoadoutComponent::ApplyAnimLayer(TSubclassOf<UAnimInstance> Desired)
{
	if (LinkedLayer == Desired) { return; }
	USkeletalMeshComponent* Parent = GetOwnerMesh();
	if (!Parent) { return; }

	if (LinkedLayer) { Parent->UnlinkAnimClassLayers(LinkedLayer); }
	if (Desired) { Parent->LinkAnimClassLayers(Desired); }
	LinkedLayer = Desired;
}

UAbilitySystemComponent* UCombatLoadoutComponent::GetOwnerASC() const
{
	return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
}

void UCombatLoadoutComponent::SyncTags()
{
	FGameplayTagContainer Desired;
	if (State.Grip == ECombatGripMode::TwoHandMainHand) { Desired.AddTag(TAG_State_Grip_TwoHandMain); }
	if (State.Grip == ECombatGripMode::TwoHandOffHand) { Desired.AddTag(TAG_State_Grip_TwoHandOff); }
	switch (CachedDefense.Kind)
	{
	case ECombatDefenseKind::WeaponParry:  Desired.AddTag(TAG_State_CombatDefense_WeaponParry); break;
	case ECombatDefenseKind::TwoHandParry: Desired.AddTag(TAG_State_CombatDefense_TwoHandParry); break;
	case ECombatDefenseKind::Shield:       Desired.AddTag(TAG_State_CombatDefense_Shield); break;
	default: break;
	}

	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (!ASC)
	{
		if (!bWarnedNoASC)
		{
			bWarnedNoASC = true;
			UE_LOG(LogCombatLoadout, Warning, TEXT("%s: no ability system component; grip and defense tags are not applied."), *GetNameSafe(GetOwner()));
		}
		return;
	}

	// Remove exactly what this component applied last time, then apply the full desired set: obsolete tags cannot survive a transition.
	if (!AppliedTags.IsEmpty()) { ASC->RemoveLooseGameplayTags(AppliedTags); }
	AppliedTags = Desired;
	if (!AppliedTags.IsEmpty()) { ASC->AddLooseGameplayTags(AppliedTags); }
}

void UCombatLoadoutComponent::ReleasePresentation()
{
	if (UAbilitySystemComponent* ASC = GetOwnerASC())
	{
		if (!AppliedTags.IsEmpty()) { ASC->RemoveLooseGameplayTags(AppliedTags); }
	}
	AppliedTags.Reset();
	if (LinkedLayer)
	{
		if (USkeletalMeshComponent* Parent = GetOwnerMesh()) { Parent->UnlinkAnimClassLayers(LinkedLayer); }
		LinkedLayer = nullptr;
	}
}

void UCombatLoadoutComponent::NotifyDefenseOutcome(EPostureHitOutcome Outcome, AActor* Attacker)
{
	if ((Outcome != EPostureHitOutcome::Deflected && Outcome != EPostureHitOutcome::Blocked) || !CachedDefense.IsValid()) { return; }

	const FCombatDefenseConfig& Config = *CachedDefense.Config;
	if (USoundBase* Sound = (Outcome == EPostureHitOutcome::Deflected) ? Config.SuccessSound.Get() : Config.BlockSound.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetOwner()->GetActorLocation());
	}

	if (Outcome == EPostureHitOutcome::Deflected && Config.SuccessEventTag.IsValid())
	{
		FGameplayEventData Payload;
		Payload.EventTag = Config.SuccessEventTag;
		Payload.Instigator = Attacker;
		Payload.Target = GetOwner();
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwner(), Config.SuccessEventTag, Payload);
	}

	OnDefenseOutcome.Broadcast(CachedDefense.Kind, Outcome, Attacker);
}
