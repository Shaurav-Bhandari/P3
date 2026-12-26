// UE-independent rules for hands, grip and defense-source resolution. NO Unreal types, so it is compiled and fuzz-tested
// on its own (Tests/Equipment/test_combat_loadout_logic.cpp). UCombatLoadoutComponent adapts its data to this and
// applies the results. Equipment state is just {MainIndex, OffIndex, Mode}; stowing is a property of Mode, so the
// opposite hand's item is never removed and returning to Standard restores it exactly.
#pragma once

namespace CombatLogic
{
	enum class Hand : unsigned char { MainHand = 0, OffHand = 1 };
	enum class GripMode : unsigned char { Standard = 0, TwoHandMainHand = 1, TwoHandOffHand = 2 };
	enum class DefenseKind : unsigned char { NoDefense = 0, WeaponParry = 1, TwoHandParry = 2, Shield = 3 };
	enum class ConfigVariant : unsigned char { OneHanded = 0, OneHandedWithShield = 1, TwoHanded = 2 };
	enum class Placement : unsigned char { Empty = 0, Held = 1, HeldTwoHanded = 2, Stowed = 3 };

	/** What the rules need to know about one list entry. bPresent == false is the "empty hand" entry. */
	struct ItemTraits
	{
		bool bPresent = false;
		bool bShield = false;
		bool bMainOk = false;      // may be equipped in the main hand
		bool bOffOk = false;       // may be equipped in the offhand
		bool bTwoHandOk = false;   // supports two-handed use
		bool bDefenseOneHanded = false;  // its one-handed defense config is enabled
		bool bDefenseTwoHanded = false;  // its two-handed defense config is enabled
	};

	struct State
	{
		int MainIndex = 0;
		int OffIndex = 0;
		GripMode Mode = GripMode::Standard;
	};

	struct Selection
	{
		bool bValid = false;
		Hand Owner = Hand::MainHand;
		ConfigVariant Variant = ConfigVariant::OneHanded;
	};

	struct DefenseResult
	{
		DefenseKind Kind = DefenseKind::NoDefense;
		Hand Owner = Hand::MainHand;
		ConfigVariant Variant = ConfigVariant::OneHanded;
	};

	/** Read-only view of the two cycle lists. Fn is callable as ItemTraits(Hand, int index). */
	template <class Fn>
	struct Lists
	{
		int MainCount;
		int OffCount;
		Fn Get;

		int CountOf(Hand H) const { return H == Hand::MainHand ? MainCount : OffCount; }
		ItemTraits At(Hand H, int Index) const
		{
			return (Index >= 0 && Index < CountOf(H)) ? Get(H, Index) : ItemTraits();
		}
	};

	template <class Fn>
	Lists<Fn> MakeLists(int MainCount, int OffCount, Fn Getter)
	{
		return Lists<Fn>{MainCount, OffCount, Getter};
	}

	inline int IndexOf(const State& S, Hand H) { return H == Hand::MainHand ? S.MainIndex : S.OffIndex; }
	inline Hand HandOfGrip(GripMode M) { return M == GripMode::TwoHandOffHand ? Hand::OffHand : Hand::MainHand; }

	/** Empty entries fit anywhere (the caller decides whether a list contains one). */
	inline bool FitsHand(const ItemTraits& T, Hand H)
	{
		if (!T.bPresent) { return true; }
		return H == Hand::MainHand ? T.bMainOk : T.bOffOk;
	}

	/** Index cycling would select, or -1. In a two-handed grip only the gripping hand may cycle, and only to items that
	 *  support two-handed use; the stowed hand is locked. */
	template <class Fn>
	int NextCycleIndex(const Lists<Fn>& L, const State& S, Hand H)
	{
		const int Count = L.CountOf(H);
		if (Count < 2) { return -1; }

		if (S.Mode != GripMode::Standard && HandOfGrip(S.Mode) != H) { return -1; }

		const int Current = ((IndexOf(S, H) % Count) + Count) % Count;
		for (int Step = 1; Step < Count; ++Step)
		{
			const int Candidate = (Current + Step) % Count;
			const ItemTraits T = L.At(H, Candidate);
			if (!FitsHand(T, H)) { continue; }
			if (S.Mode != GripMode::Standard && !(T.bPresent && T.bTwoHandOk)) { continue; }
			return Candidate;
		}
		return -1;
	}

	/** Toggling the grip you are in always leaves it. Entering needs Standard mode (one two-handed grip at a time) and an
	 *  item in that hand that is present, fits the hand and supports two-handed use. */
	template <class Fn>
	bool CanToggleGrip(const Lists<Fn>& L, const State& S, GripMode Target)
	{
		if (Target == GripMode::Standard) { return false; }
		if (S.Mode == Target) { return true; }
		if (S.Mode != GripMode::Standard) { return false; }

		const Hand H = HandOfGrip(Target);
		const ItemTraits T = L.At(H, IndexOf(S, H));
		return T.bPresent && T.bTwoHandOk && FitsHand(T, H);
	}

	inline State ApplyToggle(State S, GripMode Target)
	{
		S.Mode = (S.Mode == Target) ? GripMode::Standard : Target;
		return S;
	}

	inline Placement PlacementFor(const State& S, Hand H, const ItemTraits& T)
	{
		if (!T.bPresent) { return Placement::Empty; }
		switch (S.Mode)
		{
		case GripMode::TwoHandMainHand: return H == Hand::MainHand ? Placement::HeldTwoHanded : Placement::Stowed;
		case GripMode::TwoHandOffHand:  return H == Hand::OffHand ? Placement::HeldTwoHanded : Placement::Stowed;
		default:                        return Placement::Held;
		}
	}

	/** Which item/variant drives attack set and animation layer. */
	template <class Fn>
	Selection ResolveActiveConfig(const Lists<Fn>& L, const State& S)
	{
		const ItemTraits Main = L.At(Hand::MainHand, S.MainIndex);
		const ItemTraits Off = L.At(Hand::OffHand, S.OffIndex);
		Selection R;
		switch (S.Mode)
		{
		case GripMode::TwoHandMainHand:
			if (Main.bPresent) { R = {true, Hand::MainHand, ConfigVariant::TwoHanded}; }
			return R;
		case GripMode::TwoHandOffHand:
			if (Off.bPresent) { R = {true, Hand::OffHand, ConfigVariant::TwoHanded}; }
			return R;
		default:
			if (Main.bPresent)
			{
				R = {true, Hand::MainHand, (Off.bPresent && Off.bShield) ? ConfigVariant::OneHandedWithShield : ConfigVariant::OneHanded};
			}
			else if (Off.bPresent)
			{
				R = {true, Hand::OffHand, ConfigVariant::OneHanded};
			}
			return R;
		}
	}

	inline DefenseResult MakeDefense(Hand Owner, const ItemTraits& T, bool bTwoHanded)
	{
		DefenseResult R;
		if (!T.bPresent || !(bTwoHanded ? T.bDefenseTwoHanded : T.bDefenseOneHanded)) { return R; }
		R.Owner = Owner;
		R.Variant = bTwoHanded ? ConfigVariant::TwoHanded : ConfigVariant::OneHanded;
		R.Kind = T.bShield ? DefenseKind::Shield : (bTwoHanded ? DefenseKind::TwoHandParry : DefenseKind::WeaponParry);
		return R;
	}

	/** The single place the defensive source is decided.
	 *  Standard: an offhand shield wins; otherwise the main-hand weapon parries.
	 *  Two-handed grip: only the gripping hand's item defends; the stowed hand contributes nothing.
	 *  A source whose defense config is disabled is skipped, so a misconfigured shield falls back to the weapon. */
	template <class Fn>
	DefenseResult ResolveDefense(const Lists<Fn>& L, const State& S)
	{
		const ItemTraits Main = L.At(Hand::MainHand, S.MainIndex);
		const ItemTraits Off = L.At(Hand::OffHand, S.OffIndex);
		switch (S.Mode)
		{
		case GripMode::TwoHandMainHand: return MakeDefense(Hand::MainHand, Main, true);
		case GripMode::TwoHandOffHand:  return MakeDefense(Hand::OffHand, Off, true);
		default:
			if (Off.bPresent && Off.bShield)
			{
				const DefenseResult Shield = MakeDefense(Hand::OffHand, Off, false);
				if (Shield.Kind != DefenseKind::NoDefense) { return Shield; }
			}
			return MakeDefense(Hand::MainHand, Main, false);
		}
	}

	/** Invariants every committed state must satisfy. */
	template <class Fn>
	bool IsStateConsistent(const Lists<Fn>& L, const State& S)
	{
		if (S.MainIndex < 0 || S.MainIndex >= L.MainCount) { return false; }
		if (S.OffIndex < 0 || S.OffIndex >= L.OffCount) { return false; }
		const ItemTraits Main = L.At(Hand::MainHand, S.MainIndex);
		const ItemTraits Off = L.At(Hand::OffHand, S.OffIndex);
		if (!FitsHand(Main, Hand::MainHand) || !FitsHand(Off, Hand::OffHand)) { return false; }
		if (S.Mode == GripMode::TwoHandMainHand && !(Main.bPresent && Main.bTwoHandOk)) { return false; }
		if (S.Mode == GripMode::TwoHandOffHand && !(Off.bPresent && Off.bTwoHandOk)) { return false; }
		return true;
	}
}
