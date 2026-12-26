#include "Abilities/Posture/PostureCombatLibrary.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Posture/PostureAttributeSet.h"
//#include "Abilities/Counter/CounterTags.h"
//#include "Abilities/Counter/Ga_AttackCounterBase.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Globals/AntataAbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "Abilities/Counter/CounterTags.h"
#include "Abilities/Counter/Ga_AttackCounter.h"
#include "Abilities/Equipment/CombatLoadoutComponent.h"

namespace
{
	/** The shared runtime posture-damage GE lives on UAntataAbilitySystemGlobals (owned and GC-safe, no rooted static). */
	UGameplayEffect* ResolvePostureDamageEffect()
	{
		UAntataAbilitySystemGlobals* Globals = UAntataAbilitySystemGlobals::TryGet();
		if (!ensureMsgf(Globals, TEXT("UAntataAbilitySystemGlobals is not the active globals class. Set AbilitySystemGlobalsClassName in Config/DefaultGame.ini under [/Script/GameplayAbilities.AbilitySystemGlobals]. Posture damage is disabled until then.")))
		{
			return nullptr;
		}
		return Globals->GetPostureDamageEffect();
	}

	/** Is the attacker inside the defender's guard cone? Horizontal plane only. */
	bool IsInGuardArc(const UAbilitySystemComponent* Source, const UAbilitySystemComponent* Target, float HalfAngleDeg)
	{
		const AActor* Attacker = Source->GetAvatarActor();
		const AActor* Defender = Target->GetAvatarActor();
		if (!Attacker || !Defender) { return false; }

		const float HalfAngle = FMath::Clamp(HalfAngleDeg, 0.f, 180.f);
		if (HalfAngle >= 180.f) { return true; }

		FVector ToAttacker = Attacker->GetActorLocation() - Defender->GetActorLocation();
		FVector Facing = Defender->GetActorForwardVector();
		ToAttacker.Z = 0.0;
		Facing.Z = 0.0;

		// Degenerate input (attacker directly above/below, or defender facing straight up/down):
		// there is no meaningful direction, so don't punish the guard for it.
		if (!ToAttacker.Normalize() || !Facing.Normalize()) { return true; }

		return FVector::DotProduct(Facing, ToAttacker) >= FMath::Cos(FMath::DegreesToRadians(HalfAngle));
	}

	/** The active counter on this ASC that answers the given class, if any. Read-only scan; resolves nothing. */
	UGa_AttackCounter* FindActiveCounter(const UAbilitySystemComponent* ASC, EAttackClass AttackClass)
	{
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (!Spec.IsActive()) { continue; }
			UGa_AttackCounter* Counter = Cast<UGa_AttackCounter>(Spec.GetPrimaryInstance());
			if (Counter && Counter->IsActive() && Counter->GetCounteredClass() == AttackClass)
			{
				return Counter;
			}
		}
		return nullptr;
	}

	void SendPostureEvent(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, const FGameplayTag& Tag)
	{
		FGameplayEventData Payload;
		Payload.EventTag = Tag;
		Payload.Instigator = Source->GetAvatarActor();
		Payload.Target = Target->GetAvatarActor();
		Target->HandleGameplayEvent(Tag, &Payload);
		Source->HandleGameplayEvent(Tag, &Payload);
	}

	UCombatLoadoutComponent* FindLoadout(const UAbilitySystemComponent* ASC)
	{
		AActor* Avatar = ASC ? ASC->GetAvatarActor() : nullptr;
		return Avatar ? Avatar->FindComponentByClass<UCombatLoadoutComponent>() : nullptr;
	}
}

void UPostureCombatLibrary::ApplyPostureDamage(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Amount)
{
	if (!Target || Amount <= 0.f) { return; }
	if (!Target->GetSet<UPostureAttributeSet>())
	{
		UE_LOG(LogPosture, Verbose, TEXT("%s has no posture set: %.1f posture damage dropped."), *GetNameSafe(Target->GetOwnerActor()), Amount);
		return;
	}

	UGameplayEffect* PostureDamageGE = ResolvePostureDamageEffect();
	if (!PostureDamageGE) { return; }

	UAbilitySystemComponent* Ctx = Source ? Source : Target;
	FGameplayEffectSpec Spec(PostureDamageGE, Ctx->MakeEffectContext(), 1.f);
	Spec.SetSetByCallerMagnitude(TAG_Data_PostureDamage, Amount);
	Target->ApplyGameplayEffectSpecToSelf(Spec);
}

const UPostureAttributeSet* UPostureCombatLibrary::EnsurePostureSet(UAbilitySystemComponent* ASC)
{
	if (!ASC) { return nullptr; }
	if (const UPostureAttributeSet* Existing = ASC->GetSet<UPostureAttributeSet>()) { return Existing; }
	return ASC->AddSet<UPostureAttributeSet>(); // get-or-create, registered on the ASC
}

bool UPostureCombatLibrary::CanInterruptAttackRecovery(const UAbilitySystemComponent* ASC)
{
	if (!ASC) { return false; }
	return !ASC->HasMatchingGameplayTag(TAG_State_Attacking) || ASC->HasMatchingGameplayTag(TAG_State_Attack_Cancelable);
}

FPostureHitResult UPostureCombatLibrary::ProcessHit(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target,
	float HealthDamage, float PostureDamage, const FPostureRules& Rules, EAttackClass AttackClass)
{
	FPostureHitResult Result;
	Result.HealthDamage = HealthDamage;
	if (!Source || !Target || Source == Target) { return Result; }

	// Staggered targets take full damage and no more posture (a deathblow is the payoff).
	if (Target->HasMatchingGameplayTag(TAG_State_PostureBroken)) { return Result; }

	// A special attack class may be answered by a timed counter. The counter ability validates timing and geometry itself;
	// if it declines, we fall through and the hit resolves as an ordinary deflect / block / clean hit (or never connected at all).
	if (AttackClass != EAttackClass::Normal)
	{
		if (UGa_AttackCounter* Counter = FindActiveCounter(Target, AttackClass))
		{
			FCounterResolution Resolution;
			if (Counter->TryResolveCounter(Source, PostureDamage, Resolution))
			{
				Result.Outcome = EPostureHitOutcome::Countered;
				Result.HealthDamage = 0.f;
				Result.bApplyOnHitEffects = false;

				// Attacker penalty first (same ordering rule as a deflect), then events, then the interrupt.
				ApplyPostureDamage(Target, Source, Resolution.AttackerPostureDamage);
				SendPostureEvent(Source, Target, TAG_Event_Counter_Success);
				if (Resolution.bInterruptAttacker)
				{
					FGameplayTagContainer AttackTags;
					AttackTags.AddTag(TAG_Ability_Attack);
					Source->CancelAbilities(&AttackTags); // callers re-check IsActive() inside their sweep loop
				}
				return Result;
			}
		}
	}

	FPostureRules DefenseRules = Rules;
	UCombatLoadoutComponent* DefenderLoadout = FindLoadout(Target);
	if (DefenderLoadout)
	{
		const FCombatDefenseSource& DefenseSource = DefenderLoadout->GetActiveDefenseSource();
		if (DefenseSource.IsValid())
		{
			DefenseSource.Config->Tuning.ApplyTo(DefenseRules);
		}
	}

	// Decide the outcome ONCE, before any posture is applied.
	const bool bDeflecting = Target->HasMatchingGameplayTag(TAG_State_Deflecting);
	const bool bBlocking = bDeflecting || Target->HasMatchingGameplayTag(TAG_State_Blocking);
	const bool bGuarded = bBlocking && IsInGuardArc(Source, Target, DefenseRules.GuardHalfAngle);

	if (bGuarded && bDeflecting)
	{
		Result.Outcome = EPostureHitOutcome::Deflected;
		Result.HealthDamage = 0.f;
		Result.bApplyOnHitEffects = false;

		if (DefenseRules.DeflectAttackerPostureScale > 0.f)
		{
			const float AttackerPenalty = FMath::Max(PostureDamage * DefenseRules.DeflectAttackerPostureScale, DefenseRules.MinDeflectAttackerPosture);
			ApplyPostureDamage(Target, Source, AttackerPenalty);
		}
		ApplyPostureDamage(Source, Target, PostureDamage * DefenseRules.DeflectDefenderPostureScale);
		SendPostureEvent(Source, Target, TAG_Event_Posture_Deflected);
		if (DefenderLoadout) DefenderLoadout->NotifyDefenseOutcome(Result.Outcome, Source->GetAvatarActor());
	}
	else if (bGuarded)
	{
		Result.Outcome = EPostureHitOutcome::Blocked;
		Result.HealthDamage = HealthDamage * DefenseRules.BlockHealthScale;
		Result.bApplyOnHitEffects = false;
		ApplyPostureDamage(Source, Target, PostureDamage * DefenseRules.BlockPostureScale);
		SendPostureEvent(Source, Target, TAG_Event_Posture_Blocked);
		if (DefenderLoadout) DefenderLoadout->NotifyDefenseOutcome(Result.Outcome, Source->GetAvatarActor());
	}
	else
	{
		ApplyPostureDamage(Source, Target, PostureDamage * Rules.HitPostureScale);
	}
	return Result;
}