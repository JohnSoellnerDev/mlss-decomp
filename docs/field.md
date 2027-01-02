# The field

Everything outside of battles: the rooms, the bros, the people, blocks and enemies in them. The code is in
`src/field/`. [architecture.md](architecture.md) explains the tasks this runs in.

## The room

`Room` (`include/struct/room.h`, `src/field/room.cpp`) is one task, and there is one for as long as the game is on the
field. It owns the objects, the map, the camera, the message window and what the two bros do together. Two script
tasks run just before it: `FieldScript`, which moves the story, and `SideScript` for what goes on beside it.

### Loading

`field_start` makes the task when a game starts. It stays when the bros go to another room: `Room::change_room` throws
away the objects, the map and the graphics, notes where the bros come in, and sets `state` back to the first step.
`Room::run` then goes through the steps of `enum RoomStep`, one each frame: objects, text, fader, map, tiles,
palettes, sprites, and then `ROOM_RUN`, from where on `Room::update` does the work. A menu, a battle or a minigame
tears the room down (`Room::tear_down`) but keeps the objects; the way back starts in the middle, with
`ROOM_LOAD_FADER` or `ROOM_LOAD_TEXT`.

### What goes on

`Room.phase` (`enum RoomPhase`) says what the room is busy with:

| Phase | |
|---|---|
| `ROOM_ENTER` | the picture fades in and the bros walk in |
| `ROOM_PLAY` | the player has control, or a script |
| `ROOM_BROS_JOIN`, `ROOM_SWITCH_LEADER` | the second bro comes along, or the camera moves to him |
| `ROOM_FILL_WATER` | a bro drinks |
| `ROOM_CHANGE_ROOM`, `ROOM_CHANGE_ROOM_SURFING`, `ROOM_SWITCH_ROOM` | the picture is fading out, the next room comes |
| `ROOM_BATTLE`, `ROOM_MENU`, `ROOM_SAVE_MENU`, `ROOM_MAP`, `ROOM_SHOP`, `ROOM_GAME_OVER`, `ROOM_ENDING` | the same, and a screen opens |

Scripts and buttons never open a screen themselves. They leave a wish in the room (`Room::request_menu`,
`request_shop`, `request_minigame` …), and the next `Room::update` begins with the first one it finds.

### One update

```mermaid
flowchart TD
    A["Open a screen that was asked for, and stop here"] --> B["Work of the phase: fades, scrolling, walking in"]
    B --> C["START and SELECT: switch the bros, open the menu"]
    C --> D["Forget last frame's contacts, move the blocks"]
    D --> E["Advance the jumps of people and enemies"]
    E --> F["Move the bros: buttons, actions, hammers, hands"]
    F --> G["Inside of it: step_contacts, who touches whom"]
    G --> H["Inside of it: step_entries, every object but the bros stops at tiles, settles on the floor and goes on with its action"]
    H --> I["Water shots and enemies thrown into the air"]
    I --> J["Camera"]
    J --> K["Place the sprites, pick their animations and priorities"]
    K --> L["Draw order of the two bros, popups, message window"]
```

`Room::step_contacts` and `Room::step_entries` have no fixed place in `Room::update`: the code that moves the bros
calls them (`Room::bros_update` in `src/field/bros/bros.cpp`), each way of walking at its own moment.

The camera has a dead zone in the middle of the screen and only follows when the leading bro leaves it.

## Objects

`Room.entries` holds up to 32 objects. The first two are always the bros (`Room.bros` is the same memory), and the
rest is sorted by `enum FieldObjType`: characters, boards, enemies, barrels, rocks, screens, blocks. `charStart` and
`charCount`, `enemyStart` and `enemyCount` and so on say where each kind begins. Scripts, contacts and platforms name
an object by its index in this array.

```mermaid
classDiagram
    FieldObj <|-- Bro
    FieldObj <|-- Enemy
    FieldObj <|-- EnemyBody
    FieldObj <|-- Block
    FieldObj <|-- OverlayObj
    Enemy "1" -- "0..1" EnemyBody : body / enemy
    FieldObj *-- FieldObjPose : prev
    FieldObj *-- FieldObjAi : ai

    class FieldObj {
        s32 posX, posY, posZ
        s32 zOffset
        startScript
        onMeet
        stop_at_tiles()
        settle_on_tiles()
        update_depth()
        resolve_contacts()
    }
    class Bro {
        doing
        land_on_tiles()
        find_zone()
    }
    class Enemy {
        step_toss()
    }
    class Block {
        blockId
    }
```

| Class | What it is |
|---|---|
| `FieldObj` | anything with a place on the map: a person, a sign, a rock. Most objects are plain `FieldObj`s. |
| `Bro` | Mario or Luigi, with all their actions (`src/field/bros/bro.cpp`); what they do as a pair is in `Room` (`src/field/bros/bros.cpp`) |
| `Enemy` | an enemy on the map. `onMeet` holds its battle and its flag instead of a script. |
| `EnemyBody` | the second body some enemies have: the skull of a Dry Bones, the laser of a Laser Snifit, the shadow of a Goomdiver |
| `Block` | a block to hit from below, with what it gives |
| `OverlayObj` | an object that a script places on the screen instead of the map (`FIELD_OBJ_SCREEN`) |

The fields are public and everything reads them directly.

### Positions

Positions and sizes are 24.8 fixed point, in pixels (`include/struct/map_units.h`):

| Constant | Value | Use |
|---|---|---|
| `ONE_PIXEL` | `0x100` | `pos / ONE_PIXEL` are whole pixels |
| `ONE_CELL` | `0x1000` | a cell of the map is 16 pixels wide: `pos / ONE_CELL` is its number |
| `PIXEL_FRAC_MASK` | `0xFF` | `pos & ~PIXEL_FRAC_MASK` rounds down to a pixel |
| `CELL_OFFSET_MASK` | `0xF00` | `pos & CELL_OFFSET_MASK`: whole pixels from the start of the cell |

x goes to the right, y down the screen, z up. An object has two heights: **`posZ`** is the height of the ground it is
over, **`zOffset`** how far above that it is. A jump changes only `zOffset`. Speeds are 8.8 pixels per frame. The
usual jump starts with `DEFAULT_JUMP_SPEED` and is slowed by `DEFAULT_GRAVITY` each frame.

Directions come in two sizes: `dir` counts eighths of a turn, `heading` has `0x100` to a turn.

### The frame before: `FieldObjPose`

What an object needs to remember of the last frame is a struct of its own, `FieldObjPose`, and each object has one as
`prev`. `store_previous` fills it at the start of each frame, before the scripts and the room run (`RoomTriggerTask`).
Whoever wants to know what has changed compares: the collision uses the edges of the old box to find the side from
which a wall was hit, and `move_angle()` returns the direction from `prev.posX`, `prev.posY` to the present place, or
-1 if the object stayed.

Use `move_angle()` instead of writing out the subtraction. The two signs in it differ, and both are right: y grows
downward.

### The boxes

Each object has two boxes: one for other objects (`boxWidth`, `boxDepth`, `boxHeight`) and one for the tiles
(`tileBoxWidth` and so on). `FieldObj::load_boxes` takes them from `gSpriteSizeTables`, which has seven bytes for each
sprite.

## The ground

### Cells

The map has a `MapTile` (`include/struct/map_tile.h`) for each cell of 16×16 pixels, packed into 32 bits. It describes
**a floor and a block above it**, in steps of 8 pixels:

```text
        ┌────────┐  floor + height + top
        │ block  │
        └────────┘  floor + height
           gap       (a bro can walk through here)
        ▔▔▔▔▔▔▔▔▔▔  floor
```

So there are two places to stand in every cell: on the floor and on the block. `onUpperFloor` says which of them an
object is on. This is what makes bridges, roofs and tunnels possible without a second map.

- **Slopes.** `floorSlope` makes the floor rise to the right, the left or the back; 4 to 6 in `blockShape` do the same
  with the top of the block.
- **Corners.** From 8 on, `blockShape` is the half or the corner of the cell that is solid. Diagonal walls are made of
  these.
- **Kinds.** `enum TileKind` has the exceptions: passages only mini Mario fits through, ledges, tiles that hammers or
  shots pass.
- **Ledges.** The block of a `TILE_KIND_LEDGE` cell stops everyone but Luigi while he is buried, who passes below:
  only then his `stoppedByLedges` is cleared.
- **Layers.** `layers` tells objects on different levels apart, where a cell alone is not enough.

### Stopping and landing

1. **`FieldObj::stop_at_tiles`** runs after an object has moved. The first pass looks at the cells the box was in, the
   second at those beyond. Where there is something solid at its height, it goes back to the edge; at a slanted corner
   it slides along. It returns and keeps the sides it was stopped on (`tileSides`).
2. **`FieldObj::settle_on_tiles`**, called by `update_depth`, looks for the highest floor below the box, sets `posZ`
   to it and ends the jump if the object has reached it.
3. **`Bro::land_on_tiles`** does the same for a bro, with more care: he can hit his head, hang over an edge with one
   corner of his box and be pushed out of the tile, and ride on objects.

An object that stands on another one (`standingOn`) is moved along with it by `FieldObj::ride_platform`.

### The map

A room has up to three layers of metatiles, pictures of 16×16 pixels, and a grid with a number for each cell. All are in `data/`:

| | |
|---|---|
| `data/maps/layouts/gRoomNNNLayer0.map`, `…1`, `…2` | the metatiles of BG1, of BG2 and of the main layer |
| `data/maps/collision.s` | the grids, a line for each row of cells: numbers in one of the 14 tables `gMapGridTiles_N` |
| `data/maps/tile_anims.s` | these tables, a `MapTile` in each line, and the parts of maps that change, as rectangles of cells |
| `data/maps/tilesets/`, `data/maps/palettes/` | the tiles as pictures, the metatiles made of them, and the colors |
| `data/maps/change_metatiles/`, `data/maps/anim_tiles/` | metatiles that only the changes use, and the tiles of animations |

Which of these a room has is in two tables of `src/field/map_tables.cpp`: `gMapLayoutSets` by its number, and
`gAreaEntryTable` the rest. A layer consists of whole screens of 15×10 cells. The layers of 15 rooms are not of the same size. In
three rooms (30, 450 and 451) the grid is larger than the main layer, though the game counts the columns of the main layer.

```sh
python3 tools/render_map.py 40 town.png --objects --zones --blocks      # as a picture, see --help
python3 tools/tiled_map.py export 40 town/                              # as a map for Tiled: town/room_040.tmx
python3 tools/tiled_map.py import town/room_040.tmx changed/            # back into the files for data/
```

`import` says for each part whether it has changed and where it belongs. Copy a `.map` file to its place, and put the rows of a
grid or a list where the old ones are. Some rooms share a layer, a grid or a list, and then change together. `tools/tiled_map.py
check` exports and imports every room and compares the result with `data/`; all of them come back the same.
[data_formats.md](data_formats.md#maps) has more about editing rooms, and what to watch out for.

## What is in a room

The data of the rooms is in `data/`, which `tools/extract.py` writes from the ROM: a line for each zone or
block and mostly two for an object, as its flags stand on a line of their own. A comment names the columns, and the
scripts have labels. In `config/symbols.txt` the three tables have the kinds `room.objs`, `room.zones` and `room.blocks`.

### `room.objs`: the objects

`gRoomObjLists` points to one list for each room: a header with counts and with offsets back to the sprites and the
palettes the room needs, and then an `ObjDef` of 20 bytes for each object (`include/field/obj_defs.h`).

- **`startScript`** runs when the room is loaded: it dresses the object, hides it, or starts its behavior.
- **`meetScript`** (`FieldObj.onMeet`) is what happens when a bro meets it. For a person it is a script. For an
  enemy it is the number of a battle (bits 0–9) and for a rock the hammer that breaks it. From bit 10 on these two
  have a flag number.
- **The flags**, `enum ObjDefFlag`: whether it is there from the start, what stops it and what it stops, whether it
  falls, which shadow it has, its `FieldObjType`, and in bits 1–3 what starts its script (`enum ObjTrigger`).

### `room.zones`: places that start a script

`gRoomZoneTables` has a `RoomZoneTable` for each room: the script for entering it (`enterScript`) and boxes on the map
(`RoomZone`). A zone starts its script when a bro touches it, stands well inside, or presses his button there
(`enum ZoneTrigger`). Exits are another table, of `RoomExit`.

### `room.blocks`: blocks and bean spots

`gRoomBlockTables` has a `BlockDef` of eight bytes for each block: its kind, its place and what is in it.
`BLOCK_HIDDEN`, `BLOCK_PER_BRO` and the two bean spots (`BEAN_SPOT`, `BEAN_SPOT_HIDDEN`) are kinds as well.

### What is gone for good

Three ranges of the saved flags keep what the player has done to the objects. The number of the object is added to the
base:

| Base | Set when | Added to it |
|---|---|---|
| `FLAG_ENEMY_DEFEATED_BASE` | an enemy was beaten; it stays away until `Room::revive_enemies` or a script clears it | the flag number in `onMeet` |
| `FLAG_OBJ_BROKEN_BASE` | a rock was broken | the flag number in `onMeet` |
| `FLAG_BLOCK_HIT_BASE` | a block is used up or a bean dug out | `Block.blockId`, `BeanSpot.flagId` |

## Enemies

What an enemy does on the map is a state machine in two layers (`include/struct/field_obj.h`):

```mermaid
flowchart LR
    S["Script: set_behavior_and_sensor"] --> B["gFieldBehaviors: the start function"]
    B --> ST["FieldObjAi.state, EnemyState: runs every frame"]
    ST -- "calls" --> N["steps.now, EnemyStep: a move, a wait, a look around"]
    N -- "sets" --> N2["steps.now: the step that follows"]
    ST -- "for a new mood" --> ST2["another EnemyState"]
```

- **The state** (`EnemyState`) is the mood: wander, chase, hide. It runs each frame, checks what ends the mood and
  calls the present step.
- **The steps** (`EnemyStep`) are short: walk to there, wait, turn round. `EnemySteps` has the one that runs (`now`),
  the one after a move (`next`), the one after a wait (`afterWait`) and a spare one (`extra`). A step picks its
  successor by writing to `now`. `ready` and `busy` tell the state whether it may step in.

`FieldObjAi` holds all of this together with the script thread of the object. Its `params` is a union,
`FieldObjAiParams`: an enemy that wanders, follows a path, circles, strikes or shoots reads the same bytes in its own
way.

### Parameters and sensor

An enemy gets its behavior from a script:

```text
set_behavior_and_sensor BEHAVIOR, parameters, sensor
```

`BEHAVIOR` is an index into `gFieldBehaviors` in `src/script/field_script.cpp`; the comment above each start function
has its number. The other two are addresses of records in `gSensorBoxes`. They end up in `FieldObjAi.tables`:
`AI_PARAMS` has speeds, waits and chances (`include/struct/enemy_params.h`), `AI_SENSOR` the places the enemy watches,
usually its home and the box in which it notices a bro (`include/struct/sensor.h`).

A record does not say what it is, only the command that uses it does. So `tools/sensor_records.py` goes by the scripts: 38 of
the 377 records are parameters, 339 are sensors, and none is both. In `data/scripts/sensor_boxes.s` each one has the behaviors
that use it and the structs they read above it, and the names of the fields behind the numbers. Many end early: where a count
is 0, the rest of the struct is missing. What a behavior does not read is marked as `not read`.

### Bits with a meaning of their own

`ai.bit2` to `ai.bit5` mean something else for each enemy. Each file gives them names at its top:

```cpp
#define SHARPEA_RUSHING(ai) ((ai)->bit4)    /* src/field/enemies/troopea_and_others.cpp */
#define BOB_OMB_LIT(ai)     ((ai)->bit4)    /* in the same file */
#define BOO_SCALING(ai)     ((ai)->bit2)    /* src/field/enemies/gunner_guy_boo_magikoopa.cpp */
```

Do not use one enemy's names for another, even where the bit is the same. `DASH_BLOCKED_X` and `DASH_BLOCKED_Y` in
`include/struct/field_obj.h` are shared by all enemies that dash ([and never set](curiosities.md#bugs)).

### Where to find an enemy

Each file in `src/field/enemies/` has the enemies its name says. `src/field/enemies/enemy_base.cpp` has what all use:
reading the records, distances, boxes, the basic moves; `src/field/enemies/enemy_modes.cpp` the simple behaviors and
the common steps; `src/field/enemies/enemy_class.cpp` the methods of `Enemy`, such as what it does after a battle.

## From the map to a battle

When a bro and an enemy touch, `Room::meet_enemy` is called. How they met is an `enum BattleStart`: he touched it,
jumped on it, hit it with the hammer, jumped on its spikes (with or without the gear for it), or it caught him from
behind or with an attack. `Room::set_battle` notes the battle, its background and its music, the star breaks up the
picture (`src/field/bros/bros_battle_start.cpp`), and `Room::start_battle` makes the `BattleTask`. From there on
[battle.md](battle.md) goes on. Back on the map the room gives the enemy an `EnemyAfterBattle`: it blinks and is gone,
or the bros have run away and it leaves them alone for a while.
