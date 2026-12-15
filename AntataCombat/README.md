# ANTATA combat code: everything delivered, latest version of each file

Status: Phases 1, 2a and 2b were reported as compiling. Hold, Redaction, Marginalia, Fold, the cues and the profile hooks
(Phases 3 to 7) have NOT been compiled or tested yet.

## What is in this zip

| Folder | What to do with it |
|---|---|
| `NEW_FILES/Public` and `NEW_FILES/Private` | 49 new files. Copy the contents into your module's `Public/` and `Private/` folders. The paths already match the includes in the code. |
| `MERGE_INTO_EXISTING_FILES/` | 6 files that already exist in your project and that I changed. **Do not overwrite yours with these.** Merge the changes below into your current versions (your posture work will differ from mine). |
| `implementation.md` | The full description of every module, rule, event, cue and editor recipe. Start here. |

## Merge these changes into your existing files

| File | What I changed |
|---|---|
| `GlobalAttributeSet.h/.cpp` | Added `Margin`, `MaxMargin`, `MarginRegenRate`, `Coherence`, `MaxCoherence` (defaults: 100, 100, 9, 100, 100) with clamps and a base re-clamp in `PostGameplayEffectExecute`. Removed replication. RewindFP gate kept but guarded with `#if 0`. Added the damage check `IsDamageNegated` (ignores damage while `State.Combat.Invulnerable`, and `Damage.High` damage while ducking). |
| `Ga_ComboBase.cpp` | Added a `SendComboEvent` helper and two calls: `Event.Combat.NodeStarted` after a node starts, `Event.Combat.HitConfirmed` after each hit. Added one include. |
| `PlayerCharacter.cpp` | Removed the Rewind FP section. `BeginPlay` and `EndPlay` are kept as plain pass-throughs. In `PlayerCharacter.h`, delete `RewindGainTable`, `RewindEventTags`, `RewindEventHandle`, `RewindEntryLastGain` and `OnRewindEvent`. |
| `Ga_TimeField.h/.cpp` | Now derives from `UAntataGameplayAbilityBase`. New `bAttachToAvatar` option. The cost is committed after the field exists. The field's own timer is a backstop. New `OnFieldStarted` hook. |

## Check after copying

1. **Folder name.** The resource files were written under `Abilities/Temporal/`. If you renamed that folder, change the include lines in these files: `Ga_Hold.cpp`, `Ga_Redaction.cpp`, `Ga_Marginalia.cpp`, `Ga_Fold.cpp`, and the three resource files.
2. **Attack data path.** `StrikeLogComponent.cpp` and `EchoCharacter.h` include `Abilities/Combat/AttackSetData.h`.
3. **Old files.** Delete any old `Cadence*` files and old copies of the verb files from earlier deliveries.
4. **Existing files these depend on:** `AttackSetData.h`, `CoreCombatTags.h`, `Ga_ComboBase.h`, `Ga_Stamina.h`, `TimeFieldActor.h`, `TimeDilationUtils.h`, `AntataCharacterBase.h`, `AntataGameplayAbilityBase.h`, `Logs.h`.

## Editor setup (details in implementation.md)

- **Player Blueprint components:** `UCombatMeterComponent` (with a `UCombatMeterProfile` asset), `UStateHistoryComponent`, `UStrikeLogComponent`, `UCombatProfileComponent`.
- **Player startup effects:** `UGe_MarginRegen`.
- **Combo ability:** set `DamageEffectClass` to `UGe_Damage`. Mark finisher nodes with `State.Combat.Finisher` in their `GrantedTags`.
- **Ability Blueprint children, each with its own `InputTag`, cost effect and cooldown effect:**
  - `UGa_Hold`: Margin 30, 6 s.
  - `UGa_Redaction`: Margin 25 and Coherence 12 in one effect, 8 s.
  - `UGa_Marginalia`: Margin 35, 9 s, with `EchoClass` set.
  - `UGa_Fold`: Margin 30, 7 s.
  - `UGa_Dodge` and `UGa_Duck`: no cost effect; they share the Shift input tag.
- **Echo:** a Blueprint child of `AEchoCharacter` with your player's skeleton and no startup abilities.
- **Enemy side:** add `State.Combat.Disoriented` to enemy abilities' blocked tags, `State.Combat.NoTranspose` on bosses, and the asset tag `Damage.High` on high-attack damage effects.
- **Cues:** one Gameplay Cue Notify asset per tag listed in `implementation.md` section 16.

## Not included

Attestation (a separate session), posture and lunge work, and the enemy AI itself (only the hooks it reads exist).
