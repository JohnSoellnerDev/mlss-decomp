# Architecture

How the game starts, where it keeps its things in memory, how it runs its tasks and what happens in one frame. Read
this first; [field.md](field.md), [battle.md](battle.md) and [scripts_and_engine.md](scripts_and_engine.md) build on
it.

## The cartridge

The ROM holds two programs that share nothing but the cartridge and eight bytes of RAM:

| Program | Address | Source |
|---|---|---|
| The main game | `0x08000000` | everything in `src/` except the three directories below |
| *Mario Bros.* | `0x08F50000`–`0x08FDF73C` | `src/mario_bros/` |
| The battle of *Mario Bros.* for consoles without a cartridge, runs in EWRAM | stored inside *Mario Bros.* | `src/mario_bros_battle/` |
| The program that receives this battle, runs in EWRAM | stored inside *Mario Bros.* | `src/mario_bros_boot/` |

*Mario Bros.* has its own start code, heap, sound driver and link library.
[scripts_and_engine.md](scripts_and_engine.md#mario-bros-and-its-multiboot-programs) tells how its programs are built
and sent. The rest of this document is about the main game.

## From power-on to the first task

`src/system/crt0.s` is the first code to run. It sets the two stacks, puts `irq_handler` into the interrupt vector and
calls `agb_main` in `src/system/main.cpp`, which sets up everything and never returns:

1. **Which program?** If `gResetInfo.bootMode` is `BOOT_MARIO_BROS`, the title screen has asked for *Mario Bros.* and
   `agb_main` jumps straight to it.
2. **Clean up.** All hardware but the RAM is reset. IWRAM and EWRAM are cleared, except `gResetInfo`.
3. **Interrupts.** `irq_handler` is copied to IWRAM and `gIrqHandlerTable` filled with `irq_nop`; only the VBlank gets
   a handler, `vblank_irq_callback`.
4. **Memory.** `init_heaps` makes the two heaps. The DMA queue is the first block in them.
5. **Input, math, random numbers.** The key slots get their repeat times, the fast math and memory routines go to
   IWRAM, and the random generator (a Mersenne Twister, `src/system/mt19937.cpp`) gets a fixed seed.
6. **Saves and sound.** `save_init` checks the EEPROM, `sound_init` starts the driver, `unpack_init` the unpack
   thread.
7. **The first task.** Usually a `GbPlayerLogoTask`, and after it `start_logo_or_format`: the logos, or the screen
   that erases all saves when L, R, A, B and Select are held.

The main loop is three calls:

```cpp
run_tasks();                          /* every task, once */
__unpack_task_resume_from_thumb();    /* unpack graphics until the frame is over */
frame_update();                       /* wait for the VBlank, read the keys */
```

### Soft reset and `gResetInfo`

`gResetInfo` is the last eight bytes of EWRAM. It is the only thing that lives through a reset, and so it is how the
two programs talk to each other:

| `bootMode` | Who sets it | What happens next |
|---|---|---|
| `BOOT_NORMAL` | power-on, `agb_main` | the logos and the title screen |
| `BOOT_MARIO_BROS` | the title screen, before its soft reset | `agb_main` starts *Mario Bros.* |
| `BOOT_RESTARTED` | *Mario Bros.*, when the player leaves it | the record is saved, then the title screen comes without the logos |

It also carries the language, the sleep settings, whether a Game Boy Player was found, and the record of *Mario Bros.*
(`score` and `phase`). If that record cannot be saved, `SaveErrorScreen` comes before the title.

A, B, Select and Start together call `restart_game`, which stops the DMA channels and resets everything but the RAM.

## Memory

### EWRAM, 256 KB

| Address | Contents |
|---|---|
| `0x02000000` | `IoShadow`: a copy of the video registers, written through the `REG_BUF_*` macros |
| `+0x080` | `BG_PLTT_BUF`, `OBJ_PLTT_BUF`: copies of both palettes |
| `+0x480` | `gSoundInfo`, the state of the sound driver |
| `+0xC80` | `HEAP_EWRAM`, up to `gResetInfo` |
| near the end | `gFirstSpriteBlock`, `gObjLists` and, in the last eight bytes, `gResetInfo` |

Two things grow toward each other here. The heap fills from the bottom; `src/gfx/sprite_alloc.cpp` keeps the unpacked
pictures of the sprites in a list of blocks (`BlockRec`) that begins below `gObjLists` and grows down. Nothing marks
the border between them.

### IWRAM, 32 KB

| Address | Contents |
|---|---|
| `0x03000000` | the variables of the program |
| behind them | `HEAP_IWRAM`, up to `0x03007800` |
| `0x03007800` | the stack of the unpack thread (`UNPACK_STACK_SIZE`, 0x200 bytes) |
| below `0x03007D00` | the main stack |
| below `0x03007FA0` | the interrupt stack |
| `0x03007FF0` | the address of `gSoundInfo`, for the driver |
| `0x03007FF8` | the two words the BIOS uses for interrupts |

### The heaps

Both heaps (`src/system/heap.cpp`) are doubly linked lists of blocks with a header of 16 bytes, `HeapBlock`: its
neighbors, its size (bit 0: free) and a tag of four letters. `heap_alloc_block` takes the first block that fits and
splits it, `heap_free` joins it with free neighbors. There are no handles and nothing is ever moved.

Everything is made with the same `operator new`:

```cpp
new (HEAP_IWRAM, "FLDM", false) Room(...)    /* which heap, tag, whether to clear it first */
```

What is used in every frame goes to IWRAM, which is fast; the big buffers go to EWRAM. The tags are the original's:
they are strings in the ROM, and often the only hint at what the developers called a thing.

### Code in RAM

ROM is slow, so the inner loops are copied to IWRAM and called there. Most are ARM assembly. Each of these files is
one block with a start and an end label; a routine in it is called at `copy + (routine - block)`.

| Source | What it holds | Copied by |
|---|---|---|
| `src/math/math_routines.s` | square root, division, remainder | `math_routines_init` |
| `src/system/mem_routines.s` | fill and copy | `mem_routines_init` |
| `src/gfx/oam_nodes.s` | clear, sort and write the list of OAM entries | `sprite_routines_init` |
| `draw_parts_format0` to `draw_parts_format5` in `src/gfx/sprite.cpp`, which are C++ | draw the parts of the sprites | the same; its mask says which of the six are worth the space, the others run from ROM |
| `src/gfx/tile_shapes.s`, `src/gfx/tile_draw.s`, `src/text/glyph_routines.s` | draw letters, frames and boxes into tiles | `load_text_routines` |
| `src/gfx/canvas_routines.s` | fill shapes and turn the picture of the canvas into tiles | the constructor of `Canvas` |
| `src/system/decompress.s` | unpack graphics and maps | `unpack_init` |
| `src/gfx/palette_blend.s` | fade palettes | each `PaletteFader` |
| `src/minigame/tile_canvas_routines.s` | draw shapes into tiles | the constructor of `TileCanvas` |
| `src/minigame/dialog_frame.s` | draw the frame of a window in the minigames | `src/minigame/dialog_window.cpp` |
| `src/minigame/rope_physics.s` | move and draw the rope of Border Jump | `src/minigame/border_jump.cpp` |
| `script_read_bits` in `src/script/script_bits.s` | read the arguments of a script command | `script_reader_alloc` |
| `src/sound/mixer_iwram.s` | mix the voices | `sound_driver_init`, which unpacks it |

### Unpacking in the background

Packed graphics are unpacked by a second thread with its own stack (`src/system/unpack.cpp`,
`src/system/unpack_task.s`). `submit_unpack_job` puts a job into a queue of 32. When all tasks have run, the thread
works until the queue is empty or the VBlank interrupt takes the turn away from it, in the middle of a job if need be.
A room or a menu that loads graphics waits in a step of its own (`ROOM_WAIT_UNPACKING`) while the rest of the game
goes on.

## Tasks

Everything that runs is a `Task` (`include/struct/task.h`, `src/system/task.cpp`): the room, a battle, a menu, the
window of a text, a fade.

- **The list** is sorted by `prio`, the lowest first. A new task goes behind those of the same priority. `run_tasks`
  walks the list once per frame and calls the virtual `run` of each active task.
- **`period`** says how often: `n` runs it `n` times in a frame, `-n` every `n`th frame.
- **`parent`** is the task that was running when this one was made. A menu that wants to be alone pauses its parent
  and resumes it at the end (`pause`, `resume`).
- **Life.** The constructor links the task into the list, and it runs for the first time in the next frame. The
  destructor unlinks it. Most tasks end with `delete this` in their own `run`.

Larger tasks are state machines. The field and the menus use a `switch` over an enum (`RoomStep`, `RoomPhase`); a
battle keeps a pointer to the function of its present state.

## Interrupts

`irq_handler` looks for the source of an interrupt and calls its entry of `gIrqHandlerTable`. Four kinds matter:

- **VBlank**, always on: `vblank_irq_callback`, see below.
- **HBlank and VCount**, switched on where the picture changes from line to line: HBlank in the mine cart game, VCount
  for the raster effects of a battle.
- **Serial and Timer 3** belong to the link cable. They are looked up first, and while a link is open other interrupts
  may be interrupted by them. In this game nothing opens one: `multi_link_open` in `src/system/multi_link.cpp` has no
  caller, and the battles for several players are all in *Mario Bros.*.
- **Game Pak**: the cartridge was pulled out. The sound goes off and the program stops.

## Input

`gSys.keys` has four slots, each with the keys held, pressed, released and repeated:

| Slot | Contents |
|---|---|
| `KEY_SLOT_PAD` | the buttons as they are. Menus and debug keys read this one. |
| `KEY_SLOT_GAME` | the same after `poll_keys`, which applies `gSys.keyMask`, turns the D-pad if a script wants that, and adds the keys that a script presses. The game itself reads this one. |
| 2, 3 | set up like the others, never read |

`gSys.noPoll` lets a task call `poll_keys` itself, at the moment that suits it. A battle does.

## Drawing

Nothing writes to the screen in the middle of a frame. The tasks prepare everything in RAM, and the VBlank interrupt
copies it:

- **Registers.** `REG_BUF_BG0CNT` and its relatives are the fields of `IoShadow`. `copy_shadow_to_io` writes them all.
- **Sprites.** `gSys.oam` has two buffers of 128 entries. If `gSys.oamSwap` is set, one is shown while the next frame
  is drawn into the other. Only the mine cart games and a few menus do that; otherwise one buffer serves both.
- **Palettes.** `gSys.bgPalDirty` and `gSys.objPalDirty` have a bit for each of the 16 palettes of the backgrounds and
  of the sprites. `flush_palette_blocks` copies those that changed.
- **Tiles and maps** go through the DMA queue (`include/system/dma_queue.h`, `src/system/main.cpp`).
  `dma_copy_or_queue` and `dma_fill_or_queue` take a `DmaWhen`: `DMA_AT_ONCE`, `DMA_NEXT_VBLANK`, or
  `DMA_EVERY_VBLANK`, which stays in the queue until `dma_cancel_request`. `dma_queue_drain` works through it for as
  long as the VBlank lasts and leaves the rest for the next one.

## One frame

```mermaid
flowchart TD
    subgraph main ["Main loop"]
        A["run_tasks: every task runs once, lowest prio first"] --> B["Unpack thread: unpacks graphics until its queue is empty or the VBlank comes"]
        B --> C["frame_update: rumble, sound fades, reset keys, sleep"]
        C --> D["Wait for the VBlank"]
        D --> E["Read the buttons into KEY_SLOT_PAD"]
        E --> F["Change and clear the OAM buffer"]
        F --> G["poll_keys: fill KEY_SLOT_GAME"]
        G --> A
    end
    subgraph irq ["VBlank interrupt: vblank_irq_callback"]
        H["sound_flip_buffer"] --> I["copy_shadow_to_io"]
        I --> J["OAM by DMA"]
        J --> K["flush_palette_blocks"]
        K --> L["dma_queue_drain"]
        L --> M["gSys.irqCallback: what the running screen wants done"]
        M --> N["sound_update: mix the next half buffer"]
    end
    D -. "interrupted by" .-> H
    N -. "goes on with" .-> E
```

If the tasks take longer than a frame, the interrupt still comes: it shows what is ready, keeps the music going, and
the game slows down. `gSys.irqCallback` is how the field and the battle get their own work into the VBlank; in a
battle it is `battle_vblank`, which also runs the list `World.frameTasks`.

## Two styles of code

The code was not written in one style, and it is useful to know why before changing any of it.

**Classes** make up `src/field/`, `src/menu/`, `src/minigame/`, `src/script/` and the text system. `Room`,
`PauseMenu`, `CartGame` and the script tasks are real C++ classes with constructors, virtual functions and
inheritance.

**Functions over an `Actor`** make up most of `src/battle/`, and functions over a `PointModel` most of `src/effect/`.
The reason is in the structs: `Actor.state` is a plain `void (*)(Actor *)`. An attack is a chain of short functions
that each wait for something and then store the next one in it.

```cpp
/* how almost every state looks (not one from the game) */
static void swoop_down(Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = swoop_wait;
}
```

These functions cannot become methods. In GCC 2.95 a pointer to a member function is eight bytes, with a test for a
virtual function at each call; the ROM has four bytes and a plain call. The same goes for `Actor.handlers`,
`PointModel.step` and the steps of the enemies on the map (`EnemyStep`).

**What is private.** The methods only a class itself uses stand in a `private:` section in `TileRing`, `ShopMenu` and
`PauseMenu`. That is a note to the reader: the compiler makes the same code either way. Most classes cannot have it
without many `friend`s. `FieldObj` and `Room` above all are read and written by everything on the map, and so their
fields are public and are used directly, `bro->posX`, without getters. New code should do the same.
