# ANTATA: Resources and What Each Does

Status: Phase 1 files are written but **not yet compiled or tested**. Anything marked *(planned)* does not exist yet.
Single-player only: no attribute is replicated.

---

## 1. At a glance

| Resource | Attributes | Range | Spent by | Gained by | Status |
|---|---|---|---|---|
| Health | `Health`, `MaxHealth` | 0 to 100 | damage through `PendingDamage` | nothing yet | existing |
| Stamina | `Stamina`, `MaxStamina`, `StaminaRegenRate`, `StaminaRegenMultiplier` | 0 to 100, regen 15/s | combo attack nodes, sprint drain | regen managed by `Ga_Stamina` | existing |
| **Margin** | `Margin`, `MaxMargin`, `MarginRegenRate` | 0 to 100, regen 9/s | Hold, Redaction, Marginalia, Fold | passive regen, Marginalia refund | Phase 1 written |
| **Coherence** | `Coherence`, `MaxCoherence` | 0 to 100, no regen | Redaction (12 each) | reset when an encounter ends | Phase 1 written |
| RewindFP | `RewindFP`, `MaxRewindFP`, `RewindGainMultiplier` | 0 to 100 | nothing yet | nothing yet | **dormant** |
| Posture | `Posture`, `MaxPosture` | 0 to 100 | n/a | n/a | attributes only, **not built** |
| Combat meter (design name: Cadence) | held by `UCombatMeterComponent`, not an attribute | 0 to 100 | nothing (decays) | varied combat actions | Phase 2a written |

All attributes live on `UGlobalAttributeSet`. Every character built on `AAntataCharacterBase` has one, so enemies and the future echo carry these attributes too (unused unless something applies effects to them).

---

## 2. Margin: the verb currency

**What it does:** the single resource spent by all four temporal verbs. It is the only thing that gates how often you can use Hold, Redaction, Marginalia and Fold.

- **Maximum:** 100 (`MaxMargin`). Starts full.
- **Regeneration:** about 9 per second, from `MarginRegenRate`. It comes from `UGe_MarginRegen`, an infinite periodic effect that ticks every 0.1 s.
- **Clock:** regen runs on the real clock, not the owner's TimeScale. `UGeMMC_MarginRegen::bFollowOwnerTimeScale` switches this on later without other changes.
- **Spending:** each verb's own cost GE (see section 7). `CommitAbility` checks and spends it exactly once.
- **Refund:** `TemporalResources::RefundMargin`. Marginalia uses it to return its full 35 if the echo survives its whole duration.
- **Clamping:** the attribute set clamps both the current and the base value, so regen and refunds cannot bank Margin above the maximum.
- **Who gets it:** only the player. `UGe_MarginRegen` goes in the player's `StartupEffects`.
- **Separate from RewindFP.** Margin is never merged with or repurposed from RewindFP.

---

## 3. Coherence: the consistency of your own story

**What it does:** measures how intact the player's own history is. Only verbs that rewrite your own past (Redaction) lower it.

- **Maximum:** 100. Starts full. **No regeneration.**
- **Cost:** Redaction spends 12 per use.
- **Scope:** the loss is permanent for the duration of one combat encounter (a "duel") and is reset when that encounter ends, through `TemporalResources::ResetCoherence`.
- **Below 25** (`LowCoherenceThreshold`): temporal verbs take longer to activate. This is an increased activation (cast) time. It does not change the player's TimeScale. *(planned, Phase 3)*
- **At 0:** verbs that rewrite the player's own history cannot be used. `TemporalResources::IsCoherenceExhausted` is the check Redaction will use.
- **Encounter end:** the project has no encounter system yet. `Event.Combat.EncounterEnded` (Phase 2a) resets the combat meter. The Coherence reset listener arrives with Redaction in Phase 4, where Coherence is first spent.

---

## 4. How the verbs use the resources

| Verb | Margin | Coherence | Cooldown | Notes |
|---|---|---|---|---|
| Hold | 30 | none | 6 s | field: 28% nominal speed, radius 1500, 3.5 s |
| Redaction | 25 | 12 | 8 s | rewinds 3 s; heals at most min(15, RecordedHealth - CurrentHealth) |
| Marginalia | 35, full refund if the echo survives 4 s | none | 9 s | echo hits for 4 per 0.5 s |
| Fold | 30 | none | 7 s | swaps with an enemy, 0.5 s disorientation |

Notes on Hold: the 28% is the field's nominal factor. Each target's own TimeSense pulls it toward normal speed (`Lerp(Scale, 1, TimeSense)`), so a target with TimeSense 0.4 moves at roughly 57%.

---

## 5. Dormant and not-built resources

- **RewindFP:** a planned time-rewind cost and gated component, **kept in place**. The attributes exist and are clamped, and the gate (`PreGameplayEffectExecute`) is still in `GlobalAttributeSet`. Nothing raises or spends RewindFP yet, because the gain pipeline (`URewindGain`, `RewindFP::Gain`, `RewindGainTable`) is not implemented. The gate's `URewindGain` check is disabled with `#if 0` so the project compiles; switch it to `#if 1` once that class exists. It stays a separate, event-driven, combat-earned resource, never regenerating passively. Do not use it for Margin or Coherence.
- **Posture:** `Posture` and `MaxPosture` exist as attributes. No break logic or events are implemented. The header still declares `ClearPostureBreakLatch`, `TryEmitPostureBreak` (never defined) and `bPostureBreakLatched`; they are kept for later. The echo will not use Posture.

---

## 6. Health and the damage pipeline

- Damage works by writing `PendingDamage`. `PostGameplayEffectExecute` subtracts it from Health, clamped to 0 and `MaxHealth`.
- **`UGe_Damage`** *(Phase 2a written)*: an instant effect whose magnitude is SetByCaller `Data.Damage` times the source's `AttackPower`. Assign it to `DamageEffectClass`; until you do, combo hits deal nothing.
- **Boost state** (design name: Flow State) *(Phase 2a written)*: `UGe_CombatBoost` multiplies the owner's `AttackPower` by 1.5 for 5 seconds and grants `State.Combat.Boosted`.
- `Armor`, `DamageTakenMultiplier`, `CritRate` and `CritDamage` exist but are not applied by the damage code. This is unchanged.
- There is no death event yet (only a TODO). Redaction checks `Health > 0` itself, and the echo watches its own Health.

---

## 7. Rules that apply to every resource

1. **Spend only through a cost GE** on the ability asset (`CostGameplayEffectClass`). Never write the attributes directly.
2. **One cost GE per ability, one spend.** A GE can hold several modifiers. Redaction's carries Margin -25 and Coherence -12, so both are checked and spent together or not at all.
3. **Change values through the helpers** in `NS_TemporalResources.h`. Do not build specs by hand.
4. **No replication.** Do not add `ReplicatedUsing`, `OnRep_*` or `GetLifetimeReplicatedProps`.
5. **Clamping is automatic.** `PreAttributeChange` clamps the current value, and `PostGameplayEffectExecute` re-clamps the base.

### Editor recipes

- **Regen:** add `UGe_MarginRegen` to the player Blueprint's `StartupEffects`. Apply it once.
- **Cost GE (Hold example):** a Blueprint Gameplay Effect, Duration Policy Instant, one modifier on `Margin`, Additive, magnitude -30. Assign it to the ability's `CostGameplayEffectClass`.
- **Redaction cost GE:** same, with two modifiers: `Margin` -25 and `Coherence` -12.
- **Cooldown GE:** a duration effect granting a cooldown tag, assigned to `CooldownGameplayEffectClass`.
- **Changing a maximum or the regen rate:** edit the `Init...` values in the attribute set constructor, or apply an override effect at startup.

---

## 8. Phase 1 files

**New** (`Abilities/Temporal/`): `CoreResourceTags`, `Ge_TemporalResources`, `NS_TemporalResources` (each `.h` and `.cpp`).
**Modified**: `Globals/GlobalAttributeSet.h/.cpp`, and `Characters/Player/PlayerCharacter.cpp` (the Rewind FP section was removed because it is not implemented yet). This added the new attributes and removed replication. The RewindFP gate stays, with its `URewindGain` check disabled until that class exists.

`TemporalResources` helper functions:

| Function | Use |
|---|---|
| `RefundMargin(ASC, Amount)` | instant Margin refund, clamped to `MaxMargin` |
| `ResetCoherence(ASC)` | set Coherence to `MaxCoherence` |
| `IsCoherenceLow(ASC)` | Coherence strictly below 25 |
| `IsCoherenceExhausted(ASC)` | Coherence at 0 |

---

## 9. Open items

- **Hold:** its behavior should vary by key combination. Specifics still to be defined.
- **Coherence:** the exact activation-time curve below 25.
- **Compile blockers:** `PlayerCharacter.h` still declares the members of the removed Rewind FP section (`RewindGainTable`, `RewindEventTags`, `RewindEventHandle`, `RewindEntryLastGain`, `OnRewindEvent`) and any include of the missing table type. Delete them there. `CurrentMontage` in `Ga_ComboBase.h` stays commented out: `UGameplayAbility` already declares it and the .cpp uses that inherited member.

---

## 10. Combat meter and boost state (Phase 2a)

Code uses generic names. The design-document names are Cadence (the combat meter) and Flow State (the boost state).

| Part | What it does |
|---|---|
| `UCombatMeterComponent` | Owns the 0 to 100 meter on the player. Listens to events, applies gains, decay and the boost, and sends events out. It knows nothing about combos, Margin, Coherence or enemies. |
| `UCombatMeterProfile` (data asset) | All tuning: max value, the entries that turn events into gains, repeat penalty, history window, decay, boost gain multiplier. |
| `FCombatMeterEntry` | One way to fill the meter: event tag, optional tag requirements, gain, optional cooldown. First match wins, so list the finisher entry before the plain node entry. |
| `UGe_CombatBoost` | The 5 s effect: `AttackPower` x1.5 and the `State.Combat.Boosted` tag. |
| `UGe_Damage` / `UGeMMC_Damage` | A combo hit becomes `PendingDamage`: SetByCaller `Data.Damage` times the source's `AttackPower`. |
| `CoreCombatMeterTags` | The tags and event names below. |
| `Ga_ComboBase` (two additions) | Sends `Event.Combat.NodeStarted` and `Event.Combat.HitConfirmed` to the owner's ASC. |

**Behavior**
- **Gain:** a profile entry turns an event into meter points.
- **Variety:** the last few actions (attack set + node + event) are remembered for a short time. Each repeat multiplies the gain by `RepeatPenalty`, once per remembered repeat, so spamming one attack cannot fill the meter.
- **Decay:** after `DecayDelay` seconds without a gain the meter falls at `DecayPerSecond`. A world-clock timer runs only while the meter is above 0.
- **Boost:** a full meter applies `UGe_CombatBoost`. The meter resets to 0 when the boost starts and fills at `BoostGainMultiplier` (half) while it lasts. Boost start and end events come from the `State.Combat.Boosted` tag changing.
- **Encounter end:** `Event.Combat.EncounterEnded` clears the meter and the remembered actions. A running boost expires on its own.

**Events**
- In: `Event.Combat.NodeStarted`, `Event.Combat.HitConfirmed` (from `Ga_ComboBase`), `Event.Combat.EncounterEnded`.
- Out: `Event.Combat.MeterChanged`, `Event.Combat.BoostStarted`, `Event.Combat.BoostEnded`.
- Marker tag: `State.Combat.Finisher`, put in an attack node's `GrantedTags`.

**Not in 2a:** dodge, duck, Vault, deflect, a predictability output, and rewarding aggressive approaches.

---

## 11. Dodge, duck, vault and damage negation (Phase 2b)

| Part | What it does |
|---|---|
| `UGa_EvadeBase` | Shared by both: defensive stamina spend through the stamina API, cancels a running attack, applies the timed invulnerability effect, plays the montage, cleans everything up when it ends. |
| `UGa_Dodge` | Movement input + Shift. Turns toward the input, plays the montage, lets the capsule pass through pawns, vaults on valid enemies. |
| `UGa_Duck` | Shift alone, a tap. Holds `State.Combat.Ducking` for the whole montage; short invulnerability window (0.1 s). |
| `UGe_Invulnerability` | Timed effect granting `State.Combat.Invulnerable`; removed when the ability ends. |
| `CombatTargeting::IsValidEnemyTarget` | The shared "valid enemy" check (has an ASC, alive, not the echo). Fold will reuse it. |
| `GlobalAttributeSet` | Ignores damage while `State.Combat.Invulnerable` is held, and `Damage.High` damage while ducking. Other effects of the same hit (stun, knockback) are not blocked. |

- **Input:** both abilities share one InputTag, bound to Shift. Each checks for movement input in `CanActivateAbility`, so only one can start. No change to the input rules.
- **Vault:** a dodge that overlaps a valid enemy holds `State.Combat.Vaulting` for the rest of the dodge and sends `Event.Combat.VaultSuccess` once per enemy. Add a combat meter profile entry for that event to make vaults fill the meter.
- **High attacks:** put the asset tag `Damage.High` on enemy damage effects that come from high attacks.
- **Cooldown:** optional, set `CooldownGameplayEffectClass` on each ability asset. Leave `CostGameplayEffectClass` empty: stamina is spent through the stamina API.

---

## 12. Hold (Phase 3)

| Part | What it does |
|---|---|
| `UGa_Hold` | Verb I. The existing time field, configured: World Slow factor 0.28, radius 1500, 3.5 s. Sends `Event.Time.AbilityActivated` once it has really started. Holds `State.Time.Holding` while active. |
| `UGa_TimeField` (modified) | Now derives from `UAntataGameplayAbilityBase` (gets an `InputTag`). New `bAttachToAvatar` (true = field follows the player, false = stays where cast). The cost is committed only after the field exists. The field's own timer is a backstop slightly longer than the ability. New hook `OnFieldStarted`. Existing World Slow and Time Stop behave as before. |
| `TemporalResources::GetCastDelay` | Extra activation seconds from low Coherence: 0 at or above 25, rising linearly to `MaxLowCoherenceDelay` at 0. |
| `CoreVerbTags` | `Ability.Time.Hold`, `State.Time.Holding`, `State.Time.Casting`, `Event.Time.AbilityActivated`. |

- **Margin and cooldown:** Blueprint effects on the ability asset. Cost: Instant, one modifier on `Margin`, Additive, -30. Cooldown: a 6 s duration effect granting a cooldown tag.
- **Variants by key combination:** one Blueprint child of `UGa_Hold` per variant, each with its own input. Only `bAttachToAvatar` differs.
- **Low Coherence:** the verb waits (world clock), holds `State.Time.Casting`, and spends nothing until the wait is over. Cancelling during the wait costs nothing. The player's TimeScale is never touched.
- **Targets:** each target's TimeSense still pulls the 0.28 toward 1. Projectiles and hazards need a `UTimeScaleReceiverComponent` added in the editor.
- Put `Ability.Time.Hold` in the Blueprint child's ability asset tags.

---

## 13. Redaction (Phase 4)

| Part | What it does |
|---|---|
| `UStateHistoryComponent` | The recorder (none existed). Takes a snapshot of the character every 0.05 s on a world-clock timer (no Tick): location, rotation, velocity, movement mode, health. Keeps 4 s. Interpolates between snapshots on request. Records nothing while dead. Also holds the last chronal scar (origin, destination). |
| `UGa_Redaction` | Puts the caster back where it was 3 s ago and heals at most 15. A self rewind only: nothing else in the world is touched. |
| `UGe_Heal` | Instant: `Health` += SetByCaller `Data.Time.Heal`. |
| `CoreVerbTags` (extended) | `Ability.Time.Redaction`, `State.Time.Redacting`, `Event.Time.RedactionCompleted`, `Data.Time.Heal`. |

**Rules**
- **Cost:** one cost effect on the ability asset with two modifiers, Margin -25 and Coherence -12, so both are checked and spent together, once. Cooldown 8 s is a cooldown effect on the asset. With less than 12 Coherence the cost can't be paid, so it can't start; at 0 it is locked outright.
- **Heal:** `min(15, RecordedHealth - CurrentHealth, MaxHealth - CurrentHealth)`, only if positive. It never restores damage beyond that, and never exceeds `MaxHealth`.
- **Safety:** needs Health above 0 and a history reaching back 3 s. The destination is tested first (a test teleport, which also finds a nearby free spot). A blocked destination fails before anything is spent.
- **Low Coherence:** below 25 the verb waits longer (`GetCastDelay`) on the world clock, holds `State.Time.Casting` and spends nothing. Everything is rechecked after the wait.
- **After the rewind:** the history is cleared, the scar is recorded, `State.Time.Redacting` is held for 0.25 s, and `Event.Time.AbilityActivated` and `Event.Time.RedactionCompleted` are sent.
- **Cleanup:** the casting and redacting tags and the wait tasks never outlive the ability.

**Editor:** add `UStateHistoryComponent` to the player Blueprint. Make a Blueprint child of `UGa_Redaction`: set its `InputTag`, add `Ability.Time.Redaction` to its ability tags, give it the two-modifier cost effect and an 8 s cooldown effect.

---

## 14. Marginalia and the echo (Phase 5)

| Part | What it does |
|---|---|
| `UStrikeLogComponent` | On the player. Listens to `Event.Combat.NodeStarted` (the combo ability already sends it) and remembers the last strikes: which attack set and node, and when. Stores references only, never damage or animation state. |
| `AEchoCharacter` | The echo. A normal character (ability system, global attribute set) with no abilities, so it can never cast a verb or make another echo. Finds the nearest valid enemy, steers towards it, and every 0.5 s replays the next recorded strike: plays that node's montage, then sweeps with that node's shape. |
| `UGa_Marginalia` | Verb III. Spawns the echo beside the caster for 4 s, refunds the Margin if it survives. |
| `CoreVerbTags` (extended) | `Ability.Time.Marginalia`, `State.Time.Marginalia`, `Event.Time.EchoExpired`, `Event.Time.EchoDestroyed`. |

**Damage:** one fixed 4 per strike (`DamagePerStrike`), applied through the same `UGe_Damage` as the player's attacks. The recorded node's own damage is ignored, so there is a single damage source and the design's 4 per 0.5 s is exact. It does not go through the posture pipeline.

**Refund:** the ability owns the 4 s timer. If the echo is alive when it ends: `RefundMargin` (35) once, `Event.Time.EchoExpired`. If the echo was destroyed first, or the ability was cancelled: nothing is refunded (`Event.Time.EchoDestroyed` when destroyed).

**Echo rules:** `State.Combat.Echo` marks it (never an enemy). TimeSense 0.5, so a Hold field slows it less than normal enemies. Its clocks run on its own time, so Hold also slows its strikes. It sends no combat events, so its strikes never fill the combat meter or the strike log. Health 30 by default, set on the echo.

**Safety:** needs a recent strike and an echo class. The echo is created first and the cost committed only after, so a failed spawn costs nothing. Below 25 Coherence the verb waits longer (`GetCastDelay`) and spends nothing. The echo's own lifespan is a backstop slightly longer than the ability.

**Editor:** add `UStrikeLogComponent` to the player. Make a Blueprint child of `AEchoCharacter` (same skeleton as the player, a look of your choice, no startup abilities) and a Blueprint child of `UGa_Marginalia` (set `EchoClass`, `InputTag`, ability tag `Ability.Time.Marginalia`, cost effect Margin -35, cooldown effect 9 s). Keep `MarginRefund` equal to the cost.

---

## 15. Fold (Phase 6)

| Part | What it does |
|---|---|
| `UGa_Fold` | Verb IV. The caster and the best valid enemy in front of them swap places; the enemy is disoriented for 0.5 s. |
| `UGe_Disoriented` | Timed effect that only grants `State.Combat.Disoriented`. It changes no AI variable and no attribute. |
| `CombatTargeting::FindBestEnemyInCone` | Reusable "best valid enemy in front of me" search (closer and more centered wins), with the caller's own extra filter. |
| `CoreVerbTags` (extended) | `Ability.Time.Fold`, `State.Time.Folding`, `State.Combat.Disoriented`, `State.Combat.NoTranspose`, `Event.Time.FoldCompleted`, `Data.Time.DisorientSeconds`. |

**A swap is allowed only if:** the target is a valid enemy (alive, has an ASC, not the echo, not the caster), is a Character in an allowed movement mode (walking, nav walking, falling), has none of `TargetBlockedTags` (default `State.Combat.NoTranspose`), is between 50 and 900 units away (flat), and BOTH destinations are free of blocking collision for the capsule that will stand there. The caster cannot start Fold while dodging.

**Order:** everything is validated before anything is spent or moved. Margin (30) and the 7 s cooldown are committed once, then both actors move (feet to feet, so capsules of different heights work) and stop, the target's attacks are cancelled, the disorientation is applied, the caster turns to face the target, and `Event.Time.AbilityActivated` and `Event.Time.FoldCompleted` are sent.

**Disorientation is only a tag with a timer.** The enemy decides what it means: put `State.Combat.Disoriented` in the ActivationBlockedTags of enemy abilities, and/or read it in the enemy AI. Put `State.Combat.NoTranspose` on bosses and anything that must never be swapped.

**Low Coherence:** below 25 the verb waits longer (`GetCastDelay`), holds `State.Time.Casting` and spends nothing. The target is chosen after the wait.

**Editor:** make a Blueprint child of `UGa_Fold`: set its `InputTag`, add `Ability.Time.Fold` to its ability tags, assign a Margin -30 cost effect and a 7 s cooldown effect.

---

## 16. Verb cues (presentation hooks)

Gameplay cues are pure presentation (particles, sound, camera). C++ only SAYS that something happened; what it looks like is made in the editor, one Gameplay Cue Notify per tag. No gameplay depends on a cue, so a missing asset is harmless. All calls go through `VerbCues` (`NS_VerbCues.h`).

| Cue tag | Kind | When / where | `RawMagnitude` |
|---|---|---|---|
| `GameplayCue.Time.Casting` | persistent | on the caster during the low-Coherence wait (any verb) | 0 |
| `GameplayCue.Time.Denied` | execute | a verb failed after it started | 0 |
| `GameplayCue.Time.Hold` | persistent | on the caster while the Hold field lasts | field radius |
| `GameplayCue.Time.Redaction.Depart` | execute | where the caster was when it rewound (the scar) | 0 |
| `GameplayCue.Time.Redaction.Arrive` | execute | where it landed | health restored |
| `GameplayCue.Time.Marginalia.Spawn` | execute | the echo appears | 0 |
| `GameplayCue.Time.Echo` | persistent | on the echo while it exists | 0 |
| `GameplayCue.Time.Marginalia.Expire` | execute | the echo lived its full time | Margin refunded |
| `GameplayCue.Time.Marginalia.Destroyed` | execute | the echo was destroyed early | 0 |
| `GameplayCue.Time.Fold.Swap` | execute | at each actor's old spot (twice) | 0 |
| `GameplayCue.Time.Fold.Disoriented` | execute | on the swapped enemy | disorientation seconds |

Every cue also receives a `Location` and an `Instigator` (the caster, or the echo for echo cues).

**Editor:** for each tag, make a Gameplay Cue Notify asset whose Gameplay Cue Tag is that tag, in a folder the Gameplay Cue manager scans (by default the project's `/Game` content). Use a `GameplayCueNotify_Static` for execute cues and a `GameplayCueNotify_Actor` for persistent ones.

---

## 17. Combat profile hooks (for the adaptive enemy; nothing on the enemy side is built)

`UCombatProfileComponent` on the player turns events that already exist into numbers, events and one tag. It builds no AI. No Tick, no timers.

| It reads | and keeps |
|---|---|
| `Event.Time.AbilityActivated` | recent uses per verb, and flags overuse |
| `Event.Combat.NodeStarted` | strike times and which actions: rhythm, variety, chain length |
| `Event.Combat.BoostStarted/Ended` | whether the player is in the boost state |
| `Event.Combat.MeterChanged` | the combat meter value |
| `Event.Combat.VaultSuccess` | recent vaults |

**It publishes**
- `Event.Profile.VerbOveruse`: one verb used `OveruseCount` times (default 3) within `OveruseWindowSeconds` (20). Instigator tags = that verb; magnitude = uses. One event per crossing.
- `Event.Profile.RhythmPredictable` and `Event.Profile.RhythmUnpredictable`, plus the tag `State.Combat.Predictable` while it holds. Predictability (0 to 1) is the average of regularity (even gaps between strikes) and repetition (the same action again and again). It needs at least 4 recent strikes. It becomes predictable at 0.7 and stops at 0.5, so it does not flicker. While the boost state lasts it is multiplied by 0.25: a player in the boost state is hard to profile. Varying attacks lowers it.
- Queries: `GetRecentVerbUses`, `GetPredictability`, `GetAverageChainLength`, `GetRecentVaults`, `GetMeterValue`, `IsBoosted`, `IsPredictable`, and `ClearProfile` for a future reset of the enemy's knowledge.

**What an enemy needs for each counter (the enemy side is not built)**

| Counter | Trigger | Data |
|---|---|---|
| Delayed verdict | `VerbOveruse` for Hold | `Event.Time.AbilityActivated`: Target = the field, magnitude = its radius |
| Scar snare | `VerbOveruse` for Redaction | `UStateHistoryComponent::GetLastScar()` (origin and destination) |
| Mirror chorus | `VerbOveruse` for Marginalia | `Event.Time.AbilityActivated`: Target = the echo |
| Closed margin | `VerbOveruse` for Fold | `Event.Time.FoldCompleted`: Target = the swapped enemy |
| Off-beat | `RhythmPredictable` / `State.Combat.Predictable` | `GetPredictability()` |

**Left out on purpose:** Attestation (a separate session), occlusion, memory that survives death or duels, the memory-reset rite, and approach aggression (it needs the deferred lunge).

**Editor:** add `UCombatProfileComponent` to the player Blueprint. Tune the thresholds on it if needed.

---

# ANTATA — Actual Temporal Implementation Audit

**Last reconciled:** 2026-12-16

Status: Resource, combat meter, evade, Hold, Redaction, Marginalia, and Fold C++ sources have been integrated and the AntataEditor Linux Development target was built successfully. Blueprint assets and runtime behavior still require editor configuration and playtesting.

## Source reconciliation
- The project-design PDF was available and reviewed at a relevant-mechanics level.
- `Pasted text(1).txt` was not available in the workspace or accessible environment; the implementation was reconciled against the proposal details supplied by the request and the repository's `AntataCombat` proposal files.
- Existing Time Core, damage pipeline, posture system, stamina system, combo system, combat meter, and evade implementation remain authoritative.
- No second Time Core or damage pipeline was introduced.
- A separate state-history component was added because no existing `UTimeRecorderComponent` or equivalent player rewind recorder was present in source.

## Implemented C++ state
- Margin, MaxMargin, MarginRegenRate, Coherence, and MaxCoherence are initialized and clamped in `UGlobalAttributeSet`.
- Margin uses existing GAS Instant/periodic effects and refunds through `TemporalResources::RefundMargin`.
- RewindFP remains separate and dormant.
- Combat Meter/Cadence and Flow State remain in the existing combat-meter components.
- Dodge, Duck, and Vault remain integrated with stamina and damage-negation tags.
- Hold reuses `UGa_TimeField` and `ATimeFieldActor`; configured for 0.28 nominal scale, 1500 radius, and 3.5 seconds.
- Redaction uses `UStateHistoryComponent`, rewinds only the player, validates a test destination, applies capped healing, and never restores Health directly from history.
- Marginalia uses `UStrikeLogComponent`, `AEchoCharacter`, fixed echo damage, the established `UGe_Damage` pipeline, and a once-only full-duration Margin refund.
- Fold validates front-cone targeting and both destinations, commits cost only after validation, stops movement, cancels configured target abilities, and applies a timed disorientation tag.
- Low-Coherence cast delay uses the existing world-clock ability-task timers and does not spend resources before delay completion.

## Deferred / Blueprint-dependent
- Ability Blueprint assets, cooldown/cost Gameplay Effects, startup Margin-regen effect, player component attachments, and Echo Blueprint subclass are not guaranteed by C++ source alone.
- Coherence reset on encounter end requires an encounter End event or explicit call to `TemporalResources::ResetCoherence`.
- Vault meter rewards require a Combat Meter Profile entry for `Event.Combat.VaultSuccess`.
- Gameplay Cue Notify assets are hooks only; gameplay logic does not depend on them.
- Enemy adaptive AI is not implemented.

