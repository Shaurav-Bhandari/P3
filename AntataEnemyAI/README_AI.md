# Antata AI: shared combat core (`AI/`) + two separate brain systems (`NPC/`, `Enemy/`)

## Integration status (2026-12-19)

The AI package has been integrated into `Source/Antata` under the existing `AI`, `NPC`, and `Enemy` folder conventions. The `AntataEditor-Linux-Development` target compiled and linked successfully after integration.

- Existing combo/damage/posture systems remain authoritative.
- `UGa_ComboBase::RequestAdvance` provides the AI-facing combo advance operation.
- `TAG_Data_PostureDamage` is owned by the existing posture tag module; no duplicate AI definition remains.
- StateTree assets, movesets, profiles, and controller setup remain Blueprint/editor work.

---

## 1. Layering

```
AI/     shared COMBAT CORE: UCombatBrain, moveset/pattern data, combo GA, StateTree combat nodes, director
NPC/    NPC brain system: UNpcBrain (one NPC, extendable) + UNpcSimulationSubsystem (LOD multi-NPC sim)
Enemy/  Enemy brain system: UEnemyBrain : UCombatBrain (learning, attempts, taunts)
```

| Rule | Detail |
|---|---|
| Dependency | `NPC/` → `AI/`, `Enemy/` → `AI/`. `NPC/` and `Enemy/` never reference each other. `AI/` references neither |
| Two brains, not one | NPC brain = life (routine, LOD). Enemy brain = hostile combat. They share only the combat core |
| Both of your options | **Per NPC**: `UNpcBrain` is a component you subclass; each instance controls exactly one NPC. **Multi NPC**: `UNpcSimulationSubsystem` is the single scheduler that steps all NPC brains by LOD tier and population caps |
| Combat for NPCs | Optional: add a plain `UCombatBrain` to an ally/guard. A fight forces that NPC to Full LOD |
| Enemies | Always full fidelity. Not part of the LOD simulation |

## 2. Files

| Folder | File | Purpose |
|---|---|---|
| **AI/** | `CombatAISettings.h` | Project Settings > **Antata Combat AI**: your tag mapping (`Target*`, `Owner*`), punish window, tokens |
| | `CombatAITags.h/.cpp` | `Pattern.Counter`, `Pattern.Punish`, `Data.PostureDamage` |
| | `CombatData.h` | `EOpponentTrait`, `EPulseOutcome`, `UCombatPattern`, `UCombatPlan`, `UCombatProfile` |
| | `CombatMovesetData.h/.cpp` | `UCombatMovesetData`, `FCombatMoveSpec` (+ tracking/movement), editor validation |
| | `Ga_CombatCombo.h/.cpp` | Combo executor: tracking, movement, posture, hit report |
| | `AbilityTask_TrackTarget.h/.cpp` | GAS task: yaw tracking |
| | `CombatBrain.h/.cpp` | **Combat core** (selection, execution, outcome classification, hooks) |
| | `CombatDirectorSubsystem.h/.cpp` | Attack tokens **per target**, brain registry, death event |
| | `CombatStateTreeTasks.h/.cpp` | `Combat: State` evaluator, Select/Execute Pattern, Spacing, Recover |
| | `CombatAIController.h/.cpp` | StateTree + perception + hostility targeting |
| **NPC/** | `NpcSimSettings.h` | Project Settings > **Antata NPC Simulation**: tier caps, hysteresis, step budget, clock |
| | `NpcLodProfile.h` | `ENpcLod`, `FNpcLodTier`, `UNpcLodProfile` (per-archetype distances + tier costs) |
| | `NpcRoutineData.h/.cpp` | `UNpcRoutineData`, `FNpcRoutineEntry` (daily schedule) |
| | `NpcBrain.h/.cpp` | **NPC brain**: one NPC, extendable hooks, LOD application, abstract simulation |
| | `NpcSimulationSubsystem.h/.cpp` | **Multi-NPC scheduler**: LOD assignment, batched stepping, game clock |
| | `NpcStateTreeTasks.h/.cpp` | `NPC: Life State` evaluator, `NPC: Go To Activity` task |
| | `NpcAIController.h` | `ANpcAIController : ACombatAIController` (team 2, friendly to player) |
| **Enemy/** | `EnemyAISettings.h` | Project Settings > **Antata Enemy AI**: learning constants, rewards, save slot |
| | `EnemyAITags.h/.cpp` | `Ability.Taunt`, `State.Taunting`, `GameplayCue.Enemy.Taunt` |
| | `EnemyAIData.h` | `ETauntReason`, `FTauntEntry`, `UEnemyTauntSet`, `UEnemyAIProfile : UCombatProfile` |
| | `PlayerProfileSubsystem.h/.cpp` | Saved memory of the human player (traits, pattern stats, attempts) |
| | `EnemyBrain.h/.cpp` | **Enemy brain**: `UEnemyBrain : UCombatBrain` (learning + attempts + taunts) |
| | `Ga_EnemyTaunt.h/.cpp` | Taunt GA |
| | `EnemyStateTreeTasks.h/.cpp` | `Enemy: Taunt State` evaluator, `Enemy: Taunt` task |
| | `EnemyAIController.h` | `AEnemyAIController : ACombatAIController` (team 1, hostile to player) |

## 3. Brain hooks (`UCombatBrain` protected virtuals)

| Hook | Default (plain NPC) | `UEnemyBrain` |
|---|---|---|
| `SelectPlan()` | weighted random by `Weight` | trait fit + never repeat last attempt's plan |
| `OnEngagementBegun()` | nothing | begin attempt, intro/retry taunt |
| `OnTargetChanged()` | nothing | attach profile observer to the player |
| `AdaptPatternScore()` | ×1 | counters × side × learned effectiveness × last-attempt variety |
| `GetAdaptConfidence()` | 0 | learning confidence (sharpens picks, lowers exploration) |
| `GetStrafeBias()` / `AdjustPreferredRange()` | 0 / unchanged | dodge-side bias / crowd kiters |
| `GetTargetDodgeLead()` | -1 | dodge timing for EarlyDodger |
| `OnPatternStarted/OnPulseResolved/OnPunishSample` | nothing | record stats, combo/predictable-dodge taunts |
| `OnBrainTick()` | nothing | taunt queue, bait watch, sampler feed |
| `IsBusy()` | false | true while taunting (blocks attacks) |
| `OnDeath()` | nothing | abort taunt |

Helpers for subclasses: `GetClock, GetASC, GetDirector, GetTargetASC, HasOwnerTag, GrantAbilityIfMissing, IsPatternRunning, IsTargetAttacking/Healing, SetForcedCounter, MarkAction, GetTimeSinceAction, GetLastOutcome`.

## 4. NPC brain system (`NPC/`)

**Per NPC (extend it).** `UNpcBrain` is a component; one instance controls one NPC. It never ticks itself. Subclass per archetype and override hooks:

| Hook | When | Default |
|---|---|---|
| `TickFull(Dt)` | Full tier, every frame | nothing (StateTree does the work) |
| `TickReduced(Dt)` | Reduced tier, every `BrainInterval` | nothing |
| `SimulateAbstract(Dt)` | Abstract tier (+ catch-up on waking from Dormant). Pure data, no pawn | walk `VirtualLocation` toward the routine destination at `AbstractWalkSpeed` |
| `OnActivityChanged(Old, New)` | routine entry changes (any tier) | nothing |
| `OnLodChanged(Old, New)` | after the pawn is re-configured | nothing |
| `ApplyLodToActor` / `PlaceAtVirtualLocation` | tier change | tick rates, visibility, collision, StateTree on/off, perception, combat-brain tick; re-place pawn on nav when it wakes |

```cpp
UCLASS() class UMerchantBrain : public UNpcBrain
{
	GENERATED_BODY()
protected:
	virtual void SimulateAbstract(float Dt) override { Super::SimulateAbstract(Dt); /* restock stock offscreen */ }
	virtual void OnActivityChanged(const FNpcRoutineEntry* Old, const FNpcRoutineEntry* New) override { /* open/close shop */ }
};
```

**Multi NPC (one scheduler).** `UNpcSimulationSubsystem`:

| Tier | Pawn | StateTree / perception | Brain step | Assigned when |
|---|---|---|---|---|
| Full | real, full rate | on / on | every frame (`TickFull`) | nearest, within `FullDistance`, up to `MaxFull`; **forced**: combat, `bAlwaysFull`, `SetForceFull` (ignore the cap) |
| Reduced | real, `PawnTickInterval` | on (throttled) / off | `BrainInterval` (0.2s) | within `ReducedDistance`, up to `MaxReduced` |
| Abstract | hidden, no collision, no tick | off / off | `BrainInterval` (2s), round-robin under `MaxStepsPerFrame` | within `AbstractDistance`, up to `MaxAbstract` |
| Dormant | frozen | off / off | never; fast-forwarded on wake | everything else |

| Mechanic | Detail |
|---|---|
| Ranking | every `LodEvalInterval`: forced NPCs first, then nearest to any player camera. Scarce slots go to the nearest; overflow is demoted one tier at a time |
| Hysteresis | moving to a farther tier needs distance > threshold × (1 + `Hysteresis`); nearer is immediate |
| Waking | Abstract/Dormant → active: pawn is teleported to `VirtualLocation` (projected on nav) before it is unhidden |
| Population | caps are per tier (the "NPCs in the LOD"), so cost stays bounded however many NPCs exist |
| Clock | built-in (`GameHoursPerRealMinute`), or `SetGameHour()`, or `SetClockOverride(fn)` from your day/night system |
| Debug | `ai.npc.sim.debug 1` shows hour and per-tier counts |

**Routine data**: `UNpcRoutineData` entries `{Id, ActivityTag, StartHour, EndHour (wraps midnight), Anchor actor or Location, AcceptRadius}`. Full/Reduced follow it with `NPC: Go To Activity`; Abstract follows it as data, so an NPC you meet at the market was "walking there" while hidden.

**NPC StateTree sketch**

```
Root   evaluators: Life = NPC: Life State, (allies) Combat = Combat: State
├─ Combat   enter: Life.bInCombat        (reuse the Combat tree from §9)
├─ Go       enter: Life.bHasActivity && !Life.bAtActivity   task: NPC: Go To Activity
├─ Do       enter: Life.bAtActivity      (anim/idle by Life.ActivityTag)
└─ Idle
```

**Recipes**

| NPC | Controller | Brain(s) | Profile(s) |
|---|---|---|---|
| Villager / merchant | `ANpcAIController` BP | `UNpcBrain` (or your subclass) | `UNpcLodProfile`, `UNpcRoutineData` |
| Ally / guard that fights | `ANpcAIController` BP | `UNpcBrain` + plain `UCombatBrain` | + `UCombatProfile`; `TeamId = 2` |
| Enemy / boss | `AEnemyAIController` BP | `UEnemyBrain` | `UEnemyAIProfile` |
| Neutral that turns hostile | `ANpcAIController` | `UNpcBrain` + `UCombatBrain` | flip `bHostileToPlayer` / team id, then `SetTarget` |

Team setup: enemy controllers `TeamId = 1`, NPC/ally controllers `TeamId = 2`; different teams rate each other Hostile. The player has no team and is handled by `bHostileToPlayer`. Override `ACombatAIController::IsValidTarget()` for factions/quest rules. Tokens are per target.

## 5. Combat data layers

```
UAttackSetData (yours, unchanged)    graph + montage, Damage, StaminaCost, Trace, links, node Label
      ^ referenced by
UCombatMovesetData (one kit/weapon)  AttackSet + AbilityClass + PostureEffect + Moves[] + Patterns[]
      |  Moves[] = FCombatMoveSpec joined to nodes by FAttackNode::Label (sidecar)
      v
UCombatPattern                       selectable intent: Entry/BranchTags, steps, cooldown, weight, counters
UCombatProfile -> Moveset, Plans     per NPC; swap kit live with UCombatBrain::SetMoveset()
UEnemyAIProfile : UCombatProfile     + EncounterId, Taunts, learning dials
```

| Concern | Lives in | Executed / used by |
|---|---|---|
| Damage, stamina, montage, hit reach | `FAttackNode` (existing) | `UGa_ComboBase` (unchanged) |
| Min / Max / Preferred range | `FCombatMoveSpec` | Brain gating, range-fit score, default spacing |
| Startup | `FCombatMoveSpec` | Tracking cut-off default |
| Recovery | `FCombatMoveSpec` | `RollRecoveryTime()` → Recover state |
| PostureDamage | `FCombatMoveSpec` + `PostureEffect` | `UGa_CombatCombo::OnHitTarget` (SetByCaller `Data.PostureDamage`) |
| Tracking / Movement | `FCombatMoveSpec` | `UAbilityTask_TrackTarget` / root-motion task per node |
| Move tags | `FCombatMoveSpec.MoveTags` | Descriptors for plans/UI |
| Entry/branch steering, chain length, weights, counters, phase gating | `UCombatPattern` | Brain |

| Join | Detail |
|---|---|
| Entry resolution | `Moveset->ResolveEntry(Pattern, OwnerTags)` = `AttackSet->FindEntry(OwnerTags + Pattern.EntryTags)`, the same query the GA runs |
| One AttackSet source | Brain pushes the moveset into the GA instance (`SetMoveset`). Leave AttackSet empty in the GA BP |
| Chain cut-off | Before pressing attack: `FindNext(Node, OwnerTags)`; stops if no next node or target beyond next node's `MaxRange + 100`. A Parried pulse also stops the chain |
| Per-node execution | `OnNodeStarted` ends last node's tasks, spawns tracking/movement; authored times ÷ `PlayRate` |
| Validation | `IsDataValid`: label join, duplicates, ranges, tracking order, missing posture GE, MaxRange vs node `Trace` reach, unresolvable pattern entries |

`Counters`, `CoverSide`, `ExploitedTraits` are plain data; only adaptive brains interpret them.

## 6. Required patch to `UGa_ComboBase` (1 line)

AI has no input. Add to the **public** section of `Ga_ComboBase.h`:

```cpp
UFUNCTION(BlueprintCallable, Category = "Combo") void RequestAdvance() { OnInputPressed(0.f); }
```

The AI steers your graph with tags: pattern `EntryTags` (during activation only) match `FAttackNode::EntryRequirements`; `BranchTags` (whole chain) match `FComboLinks::Requirements`.

## 7. Runtime flow (one attack)

| # | Step | Where |
|---|---|---|
| 1 | Brain tick: ready + live target → request token (per target) | Brain / Director |
| 2 | Evaluator: `bHasToken && bCanAttack` | `Combat: Combat State` |
| 3 | `Engage` → `Select Pattern` → `ChoosePattern()` | Task → Brain |
| 4 | `Execute Pattern` → optional `StartDelay` → Entry/Branch tags → `TryActivateAbility` | Brain |
| 5 | While `TAG_State_Attack_Cancelable` and steps left → `RequestAdvance()` | Brain |
| 6 | Each `TAG_Event_Attack_Hit` pulse → snapshot target tags (parry/block/dodge) | Brain |
| 7 | Next tick: Hit / Blocked / Dodged / Parried / Whiff → `OnPulseResolved` | Brain → hook |
| 8 | GA ends → token released → `Recover` state | Brain / Task |

Score: `Base × Plan × RangeFit × Variety × Context × AdaptPatternScore()`. Enemy adapt term: `Counter × Side × Effectiveness × LastAttemptVariety` (formulas in §8).

## 8. Enemy learning (only vs the human player)

**Traits** (0..1 EMA, 0.5 unknown, saved): Dodger, Parrier, Blocker (per pulse), EarlyDodger (dodge began > `EarlyDodgeSeconds` before hit), Aggressor/Kiter (every 0.5s), Punisher (attacked within `PunishWindow` after a non-hit pulse), Healer (heals/min), Provokable (took the bait), plus dodge side bias. Warm-up α = max(`TraitAlpha`, 1/N). Confidence = N / `FullConfidenceSamples`.

**Pulse reward**: Hit +1, Blocked +0.35, Whiff +0.1, Dodged 0, Parried −0.5 (per pattern, EMA).

| Term | Formula |
|---|---|
| Counter | `clamp(1 + Adapt × Σ Counters[t] × (Trait[t]−0.5)×2 × Conf[t], 0.25, 3)` |
| Side | `max(0.25, 1 + 0.5 × Adapt × CoverSide × DodgeSideBias)` |
| Effectiveness | `lerp(1, clamp(0.4 + 1.2×Reward, 0.15, 1.8), min(1, Samples/6) × Adapt)` |
| Last-attempt variety | `1/(1 + LastAttemptPenalty × usesInPreviousAttempt)` |
| RangeFit (base) | `lerp(0.6, 1, 1 − clamp(abs(Dist − Preferred)/max(Max−Min, 50), 0, 1))` |

Pick: probability `Exploration × (1−Conf)` uniform among legal, else weighted by `Score^(1/T)`, `T = lerp(1, MinTemperature, Conf)`.

**Different pattern per attempt**: plan never repeats the last attempt's plan (when >1), ranked by trait fit, ×0.6 per use in last 3; plan `OpeningScript` fixes openers; last-attempt variety discounts patterns used heavily last time; learned reward sinks parried/dodged patterns.

**Attempts** (per `EncounterId`): begin on first engagement of an adapting enemy; Lost when the player's `TargetDead` tag appears; Won when the last `UEnemyBrain` dies (via director event). Manual: `BeginAttempt/EndAttempt` are BlueprintCallable.

## 9. StateTree

Schema: **StateTree AI Component**. Evaluators: `Combat: Combat State` (name `Combat`), plus `Enemy: Taunt State` (name `TauntEval`) for enemies. Task `Actor` auto-binds to Context Actor.

**Combat tree** (allies; add the NPC life nodes from §4 around it):

```
Root
├─ Dead       enter: Combat.bDead
├─ Staggered  enter: Combat.bStaggered         on tick: !Combat.bStaggered → Combat
├─ Combat     enter: Combat.bHasTarget && !Combat.bTargetDead
│   ├─ Punish   enter: Combat.bCanPunish   task: NPC: Select Pattern (bPunishContext = true)  → Engage/Execute
│   ├─ Engage   enter: Combat.bCanAttack
│   │   ├─ Select    task: NPC: Select Pattern    ok → Execute   fail → Combat
│   │   ├─ Execute   task: NPC: Execute Pattern   ok → Recover   fail → Combat
│   │   └─ Recover   task: NPC: Recover           ok → Combat
│   ├─ Approach enter: Combat.bHasToken && !Combat.bInEngageRange   task: NPC: Spacing (Approach)
│   └─ Circle   (fallback) task: NPC: Spacing (Circle)   on tick: bCanAttack || bCanPunish → Combat
└─ Idle       patrol / follow player / stand
Global: Combat.bStaggered → Staggered; Combat.bDead → Dead
```

**Enemy tree** = the same plus, above `Punish`: state `Taunt` (enter: `TauntEval.bTauntReady && !Combat.bTargetThreatening`, task `Enemy: Taunt`, finished → Combat) and, at root above `Combat`, `Victory` (enter: `Combat.bTargetDead && TauntEval.bTauntReady`, task `Enemy: Taunt`). Add `bTauntReady` to the Circle exit condition.

## 10. Taunts (enemy)

Flow: trigger → queue (`TriggerLifetime`) → candidate every 0.2s → `Taunt` state → `StartTaunt()` → `UGa_EnemyTaunt` (montage or timed fallback, bark, `GameplayCue.Enemy.Taunt`, optional buff, `State.Taunting`).

| Reason | Source |
|---|---|
| EncounterIntro / AttemptRetry | auto, engagement begin (retry = attempt > 1) |
| LandedCombo | auto, 3 consecutive hits |
| PlayerHealing | auto, heal tag edge |
| PlayerPredictable | auto, same dodge side 3× (adaptive only) |
| PlayerPassive / Stalemate | auto, `PassiveSeconds` / `StalemateSeconds` |
| PlayerDied | auto, attempt Lost |
| PlayerLowHealth / PhaseChange / OwnerLowHealth | you call `ReportTauntTrigger()` |

Gates: global + per-taunt + per-reason (20s) cooldowns, `MaxPerMinute`, not staggered/taunting/mid-pattern, target not threatening, `MinPlayerDistance`, `ReasonChance`.
Bait: after a bait taunt the brain watches `BaitWindow`; if the target attacks or closes >250uu → `Provokable` ↑ and `SetForcedCounter(2.5s)` (Counter ×3, punish context, `bCanPunish`); else `Provokable` ↓.

## 11. Setup, migration, assumptions

| # | Setup |
|---|---|
| 1 | Plugins: **StateTree**, **GameplayStateTree**. `Build.cs`: `GameplayAbilities, GameplayTags, GameplayTasks, AIModule, NavigationSystem, StateTreeModule, GameplayStateTreeModule, DeveloperSettings` |
| 2 | Apply the §6 patch |
| 3 | Project Settings > Antata Combat AI: map `Target*` and `Owner*` tags. Unmapped = that signal reads false |
| 4 | Combo GA BP from `UGa_CombatCombo` (DamageEffectClass, TraceChannel; leave AttackSet empty). Enemy only: taunt BP from `UGa_EnemyTaunt` |
| 5 | Combat assets: `UCombatMovesetData` (AttackSet, AbilityClass, optional PostureEffect, one move spec per node label, patterns), plans, `UCombatProfile` (ally) or `UEnemyAIProfile` (enemy). Save the moveset and read validation |
| 6 | Enemy BP: ASC + `UEnemyBrain` + profile; controller BP (`AEnemyAIController`) with the StateTree; Auto Possess AI |
| 7 | NPC BP: `UNpcBrain` (+ `UNpcLodProfile`, `UNpcRoutineData`); optional ASC + `UCombatBrain` for fighters; controller BP (`ANpcAIController`) with the StateTree. Project Settings > Antata NPC Simulation: set caps and clock |
| 8 | CharacterMovement: `bUseControllerDesiredRotation = true`, `bOrientRotationToMovement = false` (strafing). NavMesh in level. `ai.combat.debug 1`, `ai.npc.sim.debug 1` |

| Migration (previous drop → now) | |
|---|---|
| `UNpcCombatBrain` | `UCombatBrain` (AI/). "Npc" now means the life brain in `NPC/` |
| `UEnemyCombatBrain` | `UEnemyBrain` |
| `UNpcDirectorSubsystem / UNpcAISettings / UGa_NpcCombo / ANpcAIController` | `UCombatDirectorSubsystem / UCombatAISettings / UGa_CombatCombo / ACombatAIController` |
| `FNpcEval_Combat / FNpcTask_* / ENpcSpacingMode` | `FCombatEval_State / FCombatTask_* / ECombatSpacingMode` (StateTree display names `Combat: ...`) |
| Console `ai.npc.debug` | `ai.combat.debug` (`ai.npc.sim.debug` is new) |
| Project Settings "Antata NPC AI" | "Antata Combat AI" (re-map tags once) |
| New | `NPC/` folder: `UNpcBrain`, `UNpcSimulationSubsystem`, LOD profile, routine data, NPC StateTree nodes, `ANpcAIController` |

| Assumption | Detail |
|---|---|
| Not compiled | StateTree code targets UE 5.5+. `UE_VERSION_OLD_THAN` guards `SetAssetTags` vs `AbilityTags` in the taunt GA |
| `.cpp` unseen | `RequestAdvance → OnInputPressed(0)` advances-or-buffers; base `StartNode()` calls `OnNodeStarted()`; `CanActivateAbility` may add checks I can't see |
| Hit event | Combat brain listens to `TAG_Event_Attack_Hit` on the pawn's own ASC; your notify must send it through the ASC |
| Outcome precedence | Parry > Block > landed Hit > Dodge > Whiff, from the target's tags at the pulse. Move into your `ResolveHit()` when it exists |
| Root motion | `UAbilityTask_ApplyRootMotionConstantForce` needs `ACharacter`; verify the argument list for your engine version |
| LOD application | Uses `UBrainComponent::StartLogic/StopLogic` on the StateTree component and tick toggles/intervals on pawn, movement, mesh, perception. StateTree may schedule its own ticks, so its interval is best effort. A resumed StateTree restarts from the root |
| Abstract sim | Straight-line walk on XY, no pathing; the pawn is nav-projected when it wakes. Override `SimulateAbstract` for roads/schedules |
| Initial tiers | A new NPC starts Full for one frame until the subsystem's next tick assigns its tier |
| Viewers | Distance is measured to every player controller's camera (split-screen safe) |
| Posture | Only data + GE hook (`Data.PostureDamage`). The posture attribute/GA is not part of this framework |
| Single-player | Loose tags aren't replicated; `OnHitTarget` is server-only. Fine standalone |
| Multi-enemy | One attempt per encounter, opened by the first adapting enemy brain; each brain picks its own plan, only the first is recorded |

