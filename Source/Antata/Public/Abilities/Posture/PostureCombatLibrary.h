#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Abilities/Combat/AttackClassification.h"
#include "PostureCombatLibrary.generated.h"

class UAbilitySystemComponent;
class UPostureAttributeSet;

UENUM(BlueprintType)
enum class EPostureHitOutcome : uint8
{
	Hit,        // clean hit
	Blocked,    // guarded: chip damage, big posture cost
	Deflected,  // perfect guard: no damage, attacker loses posture
	Countered   // a timed special-attack counter (e.g. thrust): no damage, heavy attacker posture, follow-up Opening
};

USTRUCT(BlueprintType)
struct ANTATA_API FPostureRules
{
	GENERATED_BODY()

	/** Guard only works against attackers inside this half-angle in front of the defender (clamped to 0..180). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float GuardHalfAngle = 100.f;

	/** Multiplier on node PostureDamage when the hit lands clean. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float HitPostureScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BlockPostureScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BlockHealthScale = 0.1f;

	/** Defender's posture cost when deflecting (small). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DeflectDefenderPostureScale = 0.1f;
	/** Attacker's posture cost when deflected (big). Set to 0 to disable the attacker penalty entirely. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DeflectAttackerPostureScale = 1.f;
	/** Floor for the attacker penalty so a deflect always costs something, even on a node with ~0 PostureDamage.
	 *  Ignored when DeflectAttackerPostureScale is 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MinDeflectAttackerPosture = 10.f;
};

USTRUCT(BlueprintType)
struct ANTATA_API FPostureHitResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EPostureHitOutcome Outcome = EPostureHitOutcome::Hit;
	/** Health damage to actually apply after guard reduction. */
	UPROPERTY(BlueprintReadOnly) float HealthDamage = 0.f;
	/** False when blocked/deflected: skip stun, bleed, knockback etc. */
	UPROPERTY(BlueprintReadOnly) bool bApplyOnHitEffects = true;
};

UCLASS()
class ANTATA_API UPostureCombatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** Resolves counter / deflect / block once, applies posture damage to the right fighter(s),
	 *  fires events. The outcome is a snapshot: later state changes this frame (e.g. the defender breaking) do not alter it.
	 *  AttackClass comes from the attack node's data. Order: staggered target -> counter (if the class has an active counter)
	 *  -> deflect -> block -> clean hit. A failed counter simply falls through to the normal outcome. */
	static FPostureHitResult ProcessHit(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target,
		float HealthDamage, float PostureDamage, const FPostureRules& Rules,
		EAttackClass AttackClass = EAttackClass::Normal);

	/** Posture is opt-in per character. Returns the character's posture set, creating and registering it on the ASC if it is
	 *  missing (idempotent). The posture abilities call this when granted, so listing one in StartupAbilities is what enables posture. */
	static const UPostureAttributeSet* EnsurePostureSet(UAbilitySystemComponent* ASC);

	/** The single definition of "recovery": not attacking, or attacking with the combo window (State.Attack.Cancelable) open.
	 *  Used by Block and by counters so guard-cancel and counter-cancel can never drift apart. */
	static bool CanInterruptAttackRecovery(const UAbilitySystemComponent* ASC);

	/** Adds posture to the target via IncomingPosture. Silently skips targets without a posture set. */
	static void ApplyPostureDamage(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Amount);
};