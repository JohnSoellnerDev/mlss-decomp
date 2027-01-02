# Battles

How a battle is put together, how things move in it, what an attack is and how its damage is worked out. The code is
in `src/battle/`, the moves of the bros in `src/battle/bros/`, the attacks of the enemies in `src/battle/enemies/`.
Read [architecture.md](architecture.md) first.

## The objects

```mermaid
flowchart TD
    T["BattleTask"] --> W["World (gWorld)"]
    W -- "slots[0] to slots[5]" --> E["ActorPart of an enemy"]
    W -- "slots[SLOT_MARIO], slots[SLOT_LUIGI]" --> H["ActorPart of a bro"]
    E --> BE["body: Actor"]
    H --> BH["body: Actor"]
    BE -- "child" --> C1["Actor: a fireball"]
    C1 -- "child" --> C2["Actor: its smoke"]
    BE -- "attack" --> AT["Attack"]
    BE -- "sprite" --> SP["Sprite"]
    W -- "objs, by activeNext" --> C1
    W --> TL["TaskNode lists"]
    W -- "cur" --> BS["BattleScript"]
```

- **`World`** (`include/struct/world.h`) is the battle: the slots, whose turn it is, the lists of tasks, the menu, the
  camera. There is one, `gWorld`, in IWRAM. The bigger buffers are in `BattleWork`.
- **`ActorPart`** (`include/struct/actor_part.h`) is a battler: HP, stats, statuses, its place in the formation
  (`homeX`, `homeY`, `homeZ`). There are eight. Slots 0 to 5 are the enemies, 6 is `SLOT_MARIO`, 7 is `SLOT_LUIGI`.
  What kind of enemy it is stands in its `PartTemplate` in the ROM (`gPartTemplates`, by `enum EnemyId` in
  `include/struct/enemy_id.h`). What it drops has the names of `include/struct/goods.h`.
- **`Actor`** (`include/struct/actor.h`) is anything that is drawn and moves. Each `ActorPart` contains one, its
  `body`. Fireballs, hammers, shadows and afterimages are more of them, taken from a pool by `actor_spawn` and
  `actor_spawn_child` and hung behind the body as a chain of `child`.

Mario and Luigi have more behind them: `gParty->bros` keeps their stats between battles. `hero_stats(hero)` in
`include/battle/bros/hero_moves.h` gets from the `Actor` to this entry (`BroStats`).

### What is in an `Actor`

| Field | |
|---|---|
| `pos`, `baseX`, `baseY`, `baseZ` | where it is, in pixels with 8 bits of fraction. x to the right, y into the depth, z is the height. |
| `state` | the function that runs each frame, `void (*)(Actor *)`; NULL: it is idle |
| `handlers[4]` | what happens when a bro touches it, one for each way of touching |
| `onHit`, `onEnd` | the next state after a hit; what to tidy up at the end |
| `attack` | the `Attack` it is carrying out |
| `target` | the battler it is after |
| `timer`, `work[]` | for the attack to use as it likes |
| `side` | `SIDE_HERO`, `SIDE_ENEMY`, or none of them if it is out of the battle (`IN_PLAY`) |

`work[]` and a few more fields mean something else in every attack. An enum above the attack names the entries, such
as `SWOOP_CURVE` in `src/battle/enemies/boo.cpp`. Some attacks also keep their own numbers in fields that have a name
for something else, such as `arcHeight` in the same attack; a comment says so where it happens.

### Lists of tasks

A battle does not use `Task` for its small jobs but lists of `TaskNode`s, each a function with some data:

| List | Runs |
|---|---|
| `stateTask` | a single node: the state of the battle, such as `turn_act`. Its end is the end of the battle. |
| `blockingTasks` | things the battle waits for |
| `modelTasks` | the effects made of points ([PointModel](scripts_and_engine.md#effects-made-of-points)) |
| `drawTasks` | damage numbers, marks, icons |
| `lateTasks` | at the end of the frame |
| `frameTasks` | in the VBlank, by `battle_vblank` |

A node whose function is NULL goes back to the pool.

## The course of a battle

`BattleTask` (`src/battle/battle_task.cpp`) sets the battle up over some frames (`battle_setup_frame`) and then calls
`battle_frame` in each. Who acts is decided by the states in `stateTask` (`turn_*`):

```mermaid
flowchart TD
    A["turn_next_battler: the fastest who has not had a turn"] --> B["turn_start: regeneration, poison, statuses that run out"]
    B --> C["turn_act"]
    C -- "a bro" --> D["turn_choose_*: command, attack, target"]
    C -- "an enemy" --> E["its battle script picks the attack"]
    D --> F["turn_start_attack: wait for the graphics, pay the BP, call attack->routine"]
    E --> F
    F --> G["turn_run_action: until nobody is busy"]
    G --> H["turn_finish_action, turn_check_sides"]
    H -- "both sides stand" --> A
    H -- "one is beaten" --> I["battle_end_*, level_up_*"]
```

While an attack runs, `battle_actors_step` goes through all bodies and their chains in every frame: it moves each
actor and then calls its `state`. An attack is over when no actor of that side is busy any more. In the turn of an
enemy the A and B buttons make the bros dodge at the same time.

## Motion

There are two systems. Look at which functions an attack calls to know which one it uses: some fields mean different
things in them.

### `start_motion`: a straight move

The attack sets `targetX`, `targetY`, `targetZ` (8.8) and either the frames (`motionStart`) or the speed
(`motionSpeed`), and calls `start_motion`. From then on the battle moves the actor by itself. `motionLeft` is 0 when
it is there.

### Paths

With a path the attack calls a step function in every frame, which returns whether the actor has arrived:

| Set up with | Step | The way |
|---|---|---|
| `path_set_end`, `path_set_speed` or `path_set_frames` | `path_step` | a straight line |
| `path_set_end`, `set_peak`, `path_set_jump_speed` | `path_step` | a parabola that ends at the target |
| the same | `path_jump_step` | the same parabola, but it goes on falling behind the target until the actor is on the ground |
| `path_set_end`, `path_set_accel` | `path_accel_step` | a line, faster and faster |

- **`progress`** runs from 0 to `PATH_END` (`0x4000`). Each frame adds what the speed gives.
- **`targetX`, `targetY`, `targetZ` are packed here**: the start in the low half, the end in the high half, both in
  whole pixels. Do not read them as 8.8 numbers while a path runs.
- **The parabola** is worked out by `parabola_height(fraction, span, offset, baseHeight)`:

  ```text
  height = baseHeight - (span * fraction / PATH_END - offset)² / 256
  ```

  `span` is in `dhStep` and `offset` in `ground`. An `offset` below zero turns the curve upside down, and a `ground`
  of 0 means a straight line.

A jump that falls freely has no target: `Actor::start_jump(height, gravity)` works out the speed at the start, and the
attack subtracts the gravity in each frame. Jumps at a target that have to fit a given height or speed use
`jump_velocity` in `src/battle/actor.cpp`.

### The moves of the bros

What a bro does in an attack is almost always one of a few steps, and `include/battle/bros/hero_moves.h` has them as
macros: `HERO_GO_TO`, `HERO_GO_HOME`, `HERO_JUMP_TO`, `HERO_PLAY`, `HERO_ACT`, `HERO_WALK`, `HERO_STAND_STILL`. Each
does nothing for a bro who is out of play. They are macros because the compiler would make other code of a function;
the comment there has the details.

## Attacks

`Attack` (`include/struct/part_template.h`) says what is known before it starts: the `routine` that starts it, whom it
can hit, whether the enemy can be jumped on during it, and which dodge it asks for (`DodgeKind`: none, jump, hammer or
shell). An enemy has a list of `EnemyAttack`, which adds the power, the speed and the place.

An attack is a chain of states:

```cpp
/* the usual shape (the names are made up) */
u32 attack(Actor *obj);                  /* Attack.routine: pick the target, set up the first move */
static void attack_approach(Actor *obj); /* wait until it is there, then contact_list_add_enemy */
static void attack_strike(Actor *obj);   /* dangerous now */
static void attack_return(Actor *obj);   /* walk home */
static void attack_end(Actor *obj);      /* obj->state = NULL */
```

### Touching

An actor that can hurt somebody is put into `World.objs` by `contact_list_add_enemy`. `contact_list_update` then
compares its box with those of the bros, and `contact_check_hero` calls a `ContactHandler`.

1. What the bro touches it with is a `ContactKind`: his feet, his hammer, or just his body. It is the index into
   `handlers[]`.
2. The handler returns a `ContactResult`: **ignored**, **parried**, or **it hits**. If the handler for a jump or the
   hammer does not deal with the contact, the one for the body runs as well.
3. Without handlers of its own an attack gets the usual three: `enemy_attack_hit`, `enemy_hit_by_jump`,
   `enemy_hit_by_hammer`.

## Damage

`src/battle/damage.cpp` works in 8.8 fixed point, `Q8(0.4)` (`include/global.h`), and cuts off instead of rounding.

### A bro hits an enemy

`bro_attack_hit` gets one number, `hit`, made of the `HIT_` bits in `include/battle/damage.h`: who it was, with what,
in which kind of attack, how well, and what the hit does besides. `bro_attack_damage` turns it into damage:

```text
base = POW * 0.4 * (temporary POW factor) - DEF * 0.2 * (temporary DEF factor)
```

**Solo attacks** multiply it by a factor for the grade (`SoloGrade`):

| | `SOLO_WEAK` | `SOLO_GOOD` | `SOLO_LUCKY` |
|---|---|---|---|
| Mario's jump | 0.6 | 1.2 | 2.3 |
| Luigi's jump | 0.6 | 1.0 | 2.0 |
| Mario's hammer | 0.4 | random, by the level of the hammer | 2.1 |
| Luigi's hammer | 0.4 | random, by the level of the hammer | 2.5 |
| hands | 0.3 | 1.15 | 2.2 |

The result is at least 1, at least 2 for a factor above 0.6, and at least 4 from 2.0 on. A good hit becomes a lucky
one by chance; the chance depends on the levels of both and on the gear.

**Bros. Attacks** go through three helpers:

1. `bros_damage_floor` raises the base to at least 2.0.
2. It is multiplied by the factor of the grade. Each attack has an enum of its own for that, from `SplashHit` to
   `ThunderHit`, whose members say what happened: who came down, whether the button was pressed in time, whether it is
   the advanced form.
3. It is multiplied by `bros_level_factor`, and `bros_damage_finish` cuts it to a whole number of at least 1.

| Attack | Slow | Normal | Expert |
|---|---|---|---|
| Splash, Swing, Knockback, Cyclone | 0.96 | 1.2 | 1.44 |
| Chopper, Bounce, Thunder | 0.8 | 1.0 | 1.2 |
| Fire | 0.8 | 0.9 | 1.0 |

`HIT_SECOND` picks the second Bros. Attack of a weapon. Some weapons have only one, and a third, `HIT_THIRD`, none
has; these combinations return 1.

**A counterattack** in the enemy's turn does half of the base (`Actor::counter_damage`).

After that come the element (`PartElement`: twice the damage for a weakness, or it heals), spikes, the gear and what
an enemy does against a whole kind of attack (`PartReaction`: it avoids it, or takes exactly 1).

### An enemy hits a bro

`enemy_attack_hit` uses the same formula with the `power` of the `EnemyAttack` in place of POW, and at least 1.

## Bros. Attacks and dodging

Each Bros. Attack has a file in `src/battle/bros/`, such as `src/battle/bros/splash_bros.cpp`. The level of the attack
(slow, normal, expert) sets how much help the player gets: `dims`, `slowPress` and `showButtons` in `World`.

The moves that get a bro out of the way exist **twelve times**: plain, heavy, light, each alone or carrying the
brother, each on the ground or on a shell. The code is the same and the numbers are not. The table at the top of
`src/battle/bros/dodge.cpp` compares all of them: height, gravity, time in the air and the wait before the jump, and
for the hammer how long it can be held.

Two things to know about that table:

- **The times in the air are computed** from the jump formula (`Actor::start_jump`), not measured in the game.
- **Carrying is stronger than heavy and light.** `STATUS_HEAVY` doubles the gravity of a plain jump and `STATUS_LIGHT`
  about halves it. With the brother on his back a bro jumps with the normal gravity in all three cases; being heavy or
  light only changes how long he waits before the jump.

## Statuses

`BattleStatus` in `include/struct/actor_part.h` has a bit for each: two kinds of poison, POW, DEF and SPEED up or
down, down, tripped, heavy, light, and the four that take away jump, hammer, hand or items. `src/battle/status.cpp`
has a function to try, to show and to end each. Whether one takes hold depends on the chance of the attack, on the
class of the enemy in its `PartTemplate`, and on the gear of a bro.

### How easily an enemy gets one

`PartTemplate.status` (`include/struct/part_template.h`) has a class for each group of statuses. 0 is immune, the
others stand for 30, 60 and 100 percent:

| Bits | Names | For | Table of the chances |
|---|---|---|---|
| 0–1 | `PART_STAT_30`, `_60`, `_100` | lowered POW, DEF or SPEED | `gStatChancePct` |
| 2–3 | `PART_POISON_30`, `_60`, `_100` | poison | `gPoisonChancePct` |
| 4–5 | `PART_DOWN_30`, `_60`, `_100` | down | `gDownChancePct` |
| 6 (`0x40`) | none | unknown: nothing asks for it alone. Only body parts, copies and the like do not have it. | |
| 7 | `IS_MAIN_PART` | the main part of an enemy made of several | |

### The swapped arguments of `status_inflict`

**The names `statusArg` and `statusExtra` say what was meant, not what happens.** Every attack puts the *chance* into
`Actor.statusArg` and, for POW, DEF and SPEED, the *factor* into `Actor.statusExtra`. The hit passes them on in this
order. But `status_inflict(battler, mask, value, extra)` takes them like this:

| Status | `value` (`statusArg`) | `extra` (`statusExtra`) |
|---|---|---|
| POW, DEF, SPEED | used as the **factor** | used as the **chance** |
| all others | the chance | not used |

So for the three stats they are swapped. The Thunder Bros. were to lower DEF to 0.8 times with a chance of 30%. What
they do is lower it to 30/256, about 0.12 times, with a chance of 204%, which is always. The scripts of the enemies
(`cmd_own_set_hit_status`, `cmd_slot_set_hit_status`) give the numbers in the same order and are hit by the same
mistake. Items call the functions behind it directly and are right.

Keep the names, and keep the calls as they are: the ROM has the bug. [curiosities.md](curiosities.md) lists the
others.
