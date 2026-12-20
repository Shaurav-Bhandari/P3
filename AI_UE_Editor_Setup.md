# ANTATA AI setup in Unreal Engine 5.8

This guide configures the C++ enemy, shared combat, and civilian NPC AI systems in the editor. The project supplies the runtime classes and StateTree nodes; it does not currently contain authored ANTATA StateTree or data asset examples. Names below are suggested asset names.

## 1. Enable the required project modules

1. Open `Antata.uproject` with Unreal Engine 5.8 and allow the project to compile.
2. Confirm the **GameplayAbilities**, **StateTree**, and **GameplayStateTree** plugins are enabled under **Edit > Plugins**. Restart the editor if you change plugin state.
3. Confirm the `Antata` runtime module compiles. It already declares `AIModule`, `NavigationSystem`, `StateTreeModule`, `GameplayStateTreeModule`, and GAS dependencies. Do not remove those dependencies when changing module configuration.
4. In **Project Settings > Engine > Gameplay Tags**, add or confirm the gameplay tags used by your existing combat abilities. In **Project Settings > Game > Antata Combat AI**, map the tag settings to the project’s actual tags:
   - Target: `TargetDodging`, `TargetParrying`, `TargetBlocking`, `TargetAttacking`, `TargetHealing`, `TargetDead`.
   - Owner: `OwnerStaggered`, `OwnerDead`.
   - Use tags that the relevant ASC actually owns while each state is active. In particular, the hit pulse listener uses `TAG_Event_Attack_Hit`; keep the GAS event and the combo ability’s event send in sync.
   - ANTATA defines `Ability.Attack`, `Ability.Attack.Light`, `Ability.Attack.Heavy`, `Ability.Attack.Air`, `State.Attacking`, `State.Attack.Cancelable`, `Event.Attack.Hit`, `Event.Attack.WindowOpen`, `Event.Attack.WindowClose`, and `Data.Damage`. It also defines `Pattern.Counter`, `Pattern.Punish`, `Ability.Taunt`, `State.Taunting`, and `GameplayCue.Enemy.Taunt`. Use these exact names when authoring assets or event/cue wiring; do not create duplicate spelling variants.
5. Set `MaxSimultaneousAttackers` and `TokenLease` in the same settings panel. A lease is refreshed while a brain is waiting to attack or executing a pattern and is released when the brain disengages.
6. Optional: configure **Project Settings > Game > Antata Enemy AI** for profile learning and save history. Set a unique save slot if multiple game modes should keep separate player profiles.
7. Optional: configure **Project Settings > Game > Antata NPC Simulation** for tier distances, population caps, scheduler budget, clock rate, and initial in-game hour.

## 2. Prepare the character and GAS assets

Repeat these steps for each combat-capable pawn archetype.

1. Create or open the character Blueprint derived from the project’s GAS-enabled character base. Confirm it has an Ability System Component and Attribute Sets initialized using the project’s existing ownership/avatar conventions.
2. Confirm its ASC can grant and activate the configured combo ability on authority. The combat brain grants a missing moveset ability when the owner has authority; it expects a primary instance of `UGa_CombatCombo` configured as **Instanced Per Actor**.
3. Open the existing `UAttackSetData` asset. Check every node’s label, entry requirements, links, montage, damage, stamina cost, and trace. These values remain the execution source of truth for GAS; do not duplicate montage or damage values in AI metadata.
4. Create a `UCombatMovesetData` Data Asset (**Content Browser > Add > Miscellaneous > Data Asset**) and set:
   - **Attack Set**: the existing combo graph.
   - **Ability Class**: the `UGa_CombatCombo` subclass used by this character.
   - **Posture Effect**: optional Gameplay Effect with the expected `Data.PostureDamage` SetByCaller magnitude.
   - **Moves**: one entry per graph node label. Add min/max/preferred range, startup, recovery, posture damage, tracking, movement, and descriptive move tags as needed. Missing node metadata uses defaults, but authored labels should match the graph exactly.
   - **Patterns**: references to the intent assets created in the next section.
5. Create one or more `UCombatPattern` Data Assets. Configure entry/branch tags to select graph entries and links, min/max chain steps, start delay, cooldown, owner tag requirements, base weight, pattern tags, and any adaptive counter or side-coverage values. `Pattern.Counter` and `Pattern.Punish` are interpreted by the shared brain.
6. Create one or more `UCombatPlan` Data Assets. Set positive weights, optional pattern bias and favored tags, opening script, range, aggression/tempo multipliers, and granted stance tags. Add granted tags only if they are registered and intentionally used by the owner’s GAS logic.
7. Create a `UCombatProfile` Data Asset for non-enemy combatants. Assign the moveset and plans; set recovery jitter, default range, exploration rate, temperature, and maximum repeated pattern count.
8. For enemies, create a `UEnemyAIProfile` Data Asset instead. It extends the combat profile with encounter ID, learning strength, taunt set, passive/stalemate timing, and previous-attempt variety penalty. Use the same `EncounterId` for enemies participating in the same encounter.

## 3. Create and configure the StateTree assets

Create a StateTree asset using the **StateTree AI Component** schema (`StateTreeAIComponentSchema`). The pawn actor is the context object for the custom nodes; bind each node’s **Actor** context field to the schema-provided actor context.

### Combat tree for enemies, guards, and allies

1. Add the **Combat: State** evaluator (`FCombatEval_State`). Bind its Actor context. Its outputs include target presence/death, token, legal attack/punish opportunity, engagement range, threat, stagger, death, and distance.
2. Build root states with transitions driven by that evaluator. Recommended priority is:
   - **Dead/Disabled**: enter when `bDead`; no movement or attack task.
   - **No Target / Idle**: enter when `!bHasTarget` or `bTargetDead`; stop movement or idle animation as appropriate. A fresh target begins a fresh plan/engagement in the brain.
   - **Staggered**: enter when `bStaggered`; stop movement. Leave when the tag clears.
   - **Punish**: enter when `bCanPunish`; add **Combat: Select Pattern** with `bPunishContext = true`, then **Combat: Execute Pattern**. If selection fails, transition back to combat spacing.
   - **Attack**: enter when `bCanAttack`; add **Combat: Select Pattern** with `bPunishContext = false`, then **Combat: Execute Pattern**. If selection fails, return to spacing.
   - **Spacing**: enter while a live target exists and the actor is not attacking. Add **Combat: Spacing** and select `Approach`, `Circle`, `Retreat`, or `Hold` for the intended behavior. Leave through transitions when attack, punish, no-target, stagger, or dead conditions take precedence.
   - **Recover** (optional): add **Combat: Recover** after execution if you want the tree to explicitly wait before spacing/attacking. The brain also applies its data-driven cooldown/recovery, so avoid stacking an unintended long fixed wait.
3. Configure transition order so dead/staggered/no-target conditions take precedence over attack and spacing. The evaluator exposes `bHasToken`, but legal attack readiness is already represented by `bCanAttack`; configure the tree to avoid trying to attack if the token is unavailable.
4. The execution task owns cleanup: on exit it aborts its pattern if still active. Keep the select and execute tasks in the same logical branch so the pending choice is consumed immediately.

### Enemy taunts

1. On enemy trees, add **Enemy: Taunt State** evaluator (`FEnemyEval_Taunt`) and bind its Actor.
2. Add a **Taunt** state that can preempt spacing when `bTauntReady` is true. Add **Enemy: Taunt** (`FEnemyTask_Taunt`) as the state task. It stops controller movement, starts the taunt GAS ability, and cancels it on state exit if still running.
3. Keep taunts lower priority than dead/staggered states. Ensure the `UEnemyTauntSet` ability class references a `UGa_EnemyTaunt` subclass, and assign montage or fallback duration, bark/cue, cooldown, optional buff, and bait behavior per entry.
4. Add the `Cue.Enemy.Taunt` gameplay cue tag and implement its cue assets if taunt effects need visuals/audio. The code sends the cue and separately plays an optional bark sound.

### Civilian routine tree

1. Create a tree with the same StateTree AI schema. Add **NPC: Life State** evaluator (`FNpcEval_Life`) and bind Actor.
2. Add **Go To Activity** (`FNpcTask_GoToActivity`) under a travel state. It returns failed without a routine/destination/controller, succeeds inside the entry’s acceptance radius, and periodically issues a navigation move request otherwise.
3. Use evaluator outputs `bHasActivity`, `bAtActivity`, `ActivityTag`, `ActivityLocation`, `bInCombat`, and `Lod` for state transitions and animation/work states. For example, when `bAtActivity` is true, branch on `ActivityTag` to idle, work, sleep, or use a level-specific interaction.
4. If the NPC can fight, compose combat states/tasks from the combat tree into the same StateTree. `UNpcBrain` forces Full LOD while its optional `UCombatBrain` has a live target.

## 4. Configure AI controllers and pawn Blueprints

1. Create a Blueprint subclass of `AEnemyAIController` for hostile characters or `ANpcAIController` for civilians. For allies, use `ACombatAIController` and set a team ID distinct from hostile pawns. The built-in defaults are enemy team 1, NPC team 2, and player/no-team 255.
2. In the controller Blueprint’s inherited **StateTreeAI** component, assign the appropriate StateTree asset. Keep the schema as StateTree AI component schema.
3. Configure sight/hearing on the inherited perception component if project defaults need adjustment. The C++ controller enables all affiliation categories and filters candidates through team attitude, dead tag, and `bHostileToPlayer`. Enemy controller treats a player-controlled pawn as hostile; NPC controller does not.
4. In the pawn Blueprint, set **AI Controller Class** to the controller Blueprint and **Auto Possess AI** to *Placed in World or Spawned* (or the project’s equivalent spawn path).
5. Add a `UCombatBrain` component for any pawn that should fight. Assign its `UCombatProfile` (enemy pawns require `UEnemyAIProfile`). Ensure its ASC owner/avatar is the actor path expected by the GAS character base.
6. Add `UNpcBrain` only for routine/simulated civilian NPCs. Assign a `UNpcRoutineData` and optionally a `UNpcLodProfile`; configure **Always Full** for quest/dialogue characters. An enemy that should not be abstracted should not use `UNpcBrain` unless the project deliberately integrates both systems.
7. Add a NavMeshBoundsVolume over all expected routes, build navigation, and check collision/agent settings. Movement StateTree tasks rely on an AI controller and navigation.
8. Enable **Show Navigation** and confirm the pawn’s capsule fits the nav agent. For custom character movement, check that stopping the controller does not conflict with root motion or GAS montage movement.

## 5. Create civilian routine and LOD data

1. Create a `UNpcRoutineData` Data Asset. Add schedule entries with unique IDs, activity gameplay tags, start/end game hours, fallback world locations, optional level anchor actors, and acceptance radii. An end hour before the start hour wraps across midnight. Schedule entries are checked in array order; avoid overlapping intervals unless the first matching entry should win.
2. Create a `UNpcLodProfile` Data Asset per archetype if the defaults are unsuitable. Set Full, Reduced, Abstract, and Dormant distance thresholds in ascending order and tune each tier’s brain/pawn/StateTree intervals plus StateTree, perception, and pawn-active toggles.
3. In **Antata NPC Simulation** settings, tune maximum NPC counts per tier and `MaxStepsPerFrame`. Combat, dialogue/forced-full NPCs ignore the tier caps. The subsystem measures from player viewpoints; without a player controller it keeps current tiers.
4. Abstract NPCs are hidden, collision-disabled, and moved as data toward the current activity destination. On activation, their virtual location is projected to navigation when possible. Provide valid fallback locations for unloaded/unassigned anchors.

## 6. Validation and play-in-editor procedures

These are editor procedures, not automated test claims. Use a small test map first.

1. Place a player and one enemy. Confirm navmesh coverage and that the enemy possesses the intended controller and StateTree.
2. Start PIE and inspect the StateTree debugger. Confirm the Combat evaluator reports target acquisition and that transitions progress from spacing to attack and recovery. Check the ASC receives the expected attack ability and the combo montage plays.
3. Exercise each GAS outcome: hit, block, dodge, parry, stagger, and death. Confirm the configured tags/events are observed and the controller drops dead targets. Verify the tree leaves attack/taunt states on stagger or death.
4. Place two enemies targeting one player. Confirm the director’s per-target token cap serializes attacks. Raise `MaxSimultaneousAttackers` to confirm the configured number can engage concurrently.
5. Change targets during combat (for example, spawn or possess a second valid target). Confirm the old plan tags and attack token are released and the new engagement selects its own plan.
6. For enemy learning, repeat attacks with predictable dodge/block/parry behavior. Check **Antata Enemy AI** settings, save slot, encounter ID, and `bAdaptsToPlayer`; enable `ai.combat.debug 1` to inspect brain scores. `ai.npc.sim.debug 1` displays NPC tier counts.
7. For taunts, use a taunt set with a short fallback duration and deterministic reason chance. Verify the GAS ability activates, cue/bark plays, state exits cleanly, and bait opens counter behavior only when configured.
8. Place a civilian with a routine anchor and test before/after schedule boundaries, including midnight wrap. Confirm it navigates to the destination, transitions to the activity state, and reacts when the game hour changes.
9. Move the player across Full/Reduced/Abstract/Dormant thresholds. Confirm perception and StateTree are disabled/enabled as authored, the NPC moves while abstract, and it returns at its virtual location. Test `SetForceFull`/Always Full for dialogue and combat overrides.
10. Check Output Log for missing ASC/profile/moveset warnings, missing StateTree assignment, failed navigation requests, gameplay tag registration problems, and ability instancing/grant issues. Remove debug CVars after inspection.

## Runtime ownership summary

- `UCombatBrain` owns generic combat decisions, plan/pattern scoring, combo ability driving, observations, and token requests.
- `UEnemyBrain` extends the combat brain with player learning, attempt history, and taunts.
- `UNpcBrain` owns civilian routines and LOD policy; `UNpcSimulationSubsystem` schedules all registered NPC brains and owns the optional game clock.
- `ACombatAIController` owns perception and target selection; enemy/NPC controller subclasses set team defaults.
- StateTrees select when to run tasks. GAS combo/taunt abilities remain the execution layer, preserving the existing GAS architecture.
