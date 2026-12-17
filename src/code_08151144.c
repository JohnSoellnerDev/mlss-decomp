#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/game_state.h"
#include "struct/lo3_bits.h"
#include "struct/bit5_bits.h"
#include "struct/cell.h"
#include "struct/bit3_bits.h"
#include "struct/bit4_bits.h"
#include "struct/bit2_bits.h"
#include "struct/seq_bits.h"
#include "struct/sys_keys28.h"
#include "struct/sys_pal_dirty.h"
#include "struct/game_mode_flags.h"
#include "enemy/enemy_motion.h"
#include "field/obj_flags.h"
#include "field/obj_state.h"
#include "field/obj_tweens.h"
#include "gfx/sprite_parts.h"
#include "minigame/jump_rope.h"
#include "minigame/slot_puzzle.h"
#include "minigame/stack_game.h"
#include "scene/digit_counter.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/scene_setup.h"
#include "scene/sprite_nodes.h"
#include "scene/transition_states.h"
#include "scene/zone_hits.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "actor/companion_ai.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct SceneState
{
    u8 filler0[0x14];
    s32 x14;
    void *sceneTable;
    u8 bg0[0x840 - 0x1C];           /* tile objects set up by obj_setup_tiles */
    u8 bg1[0x1064 - 0x840];
    u8 bg2[0x1888 - 0x1064];
    s32 unk1888;
    s32 unk188C;
    s32 unk1890;
    s32 unk1894;
    void *objs[256];                /* from the state record's object list, zero-filled */
    void *obj1C98;
    void *obj1C9C;
    u8 *timer;
    u8 *bounds;
    u8 *window;
    void *transition;               /* gTransitionClassDf60 object */
    u8 *digits;
    void *iris;
    s32 unk1CB8;
    s32 unk1CBC;
    u8 filler1CC0[4];
    u16 flags;
    u16 unk1CC6;
    u16 unk1CC8;
    u16 dimPalette[0x40];           /* the first 4 palette rows, recoloured */
    u8 filler1D4A[0x1F12 - 0x1D4A];
    u16 unk1F12;
    u16 unk1F14;
    u16 unk1F16;
    u16 unk1F18;
    u16 unk1F1A;
    u16 unk1F1C;
    u8 filler1F1E[0x1F20 - 0x1F1E];
    u8 stateIndex;                  /* record of gSceneStateTable_083CCAC0 */
    u8 unk1F21;
    u8 unk1F22;
    u8 filler1F23;
    s16 unk1F24;
    s16 unk1F26;
    u16 unk1F28;
    u16 unk1F2A;
    s16 unk1F2C;
    u8 filler1F2E[0x1F30 - 0x1F2E];
    void *gameTask;
};

struct Obj
{
    void *rows;
    s32 posX;
    s32 posY;
    s32 x;
    s32 y;
    s32 z;
    union
    {
        u16 vy;
        s32 dz;
    } field18;
    u16 count;
    u8 filler1E[0x20 - 0x1E];
    u16 unk20;
    u8 filler22[0x24 - 0x22];
    u8 unk24;
    u8 filler25[0x28 - 0x25];
    union
    {
        void *sub28;
        struct
        {
            u8 halfW;
            u8 halfH;
        } half;
    } field28;
    u16 flags;
    u8 filler2E[0x30 - 0x2E];
    union
    {
        void *behavior;
        s32 radius;
    } field30;
    s32 base;
    s32 value;
    s32 steps;
    s32 unk40;
    u8 filler44[0x100 - 0x44];
    u16 tbl[0x18];
    u8 filler130[0x198 - 0x130];
    void *handlerA;
    u8 filler19C[0x1A0 - 0x19C];
    void *handlerB;
    void *handlerC;
    u8 filler1A8[0x1B0 - 0x1A8];
    void *record;
    u8 filler1B4[0x1BE - 0x1B4];
    s16 kind;
    u8 filler1C0[0x1D0 - 0x1C0];
    u16 entryIndex; /* frames to wait before each move (record +0x18), reloads timerB */
    u16 timerB;     /* counts the wait down (zone_timer_step) */
    u8 filler1D4[0x1DC - 0x1D4];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x200 - 0x1EC];
    s32 tgtA;
    u8 filler204[0x20D - 0x204];
    u8 flags20D;
    u8 filler20E[0x212 - 0x20E];
    u16 seq;
    u8 flags214;
    u8 filler215;
    u8 unk216;
    u8 filler217[0x242 - 0x217];
    s16 speedX;
    s16 speedY;
    u8 filler246[0x248 - 0x246];
    s32 jumpCount;
    u8 filler24C[0x283 - 0x24C];
    u8 width283;
    u8 filler284[0x294 - 0x284];
    void *cell294;
    u8 filler298[0x2B4 - 0x298];
    u8 unk2B4;
    u8 filler2B5[0x2C8 - 0x2B5];
    s32 jumpInit;
    u8 filler2CC[0x33E - 0x2CC];
    u8 flags33E;
    u8 filler33F[0x344 - 0x33F];
    void *linked;
};

/* The facing direction (0-7) in unk24's low 3 bits. */
static inline u32 obj_facing(struct Obj *obj)
{
    return ((u32)obj->unk24 << 29) >> 29;
}

extern u8 gGameMode;

extern u8 *gUnk_03000FC0;
u32 mt19937_next(void);
u32 rand_below(u32 range, u32 rnd);
extern const u8 gFrameAttrTable[];
void obj_random_cell(struct Obj *obj, s32 baseKind);
void obj_halt(struct Obj *obj, u8 entry);
struct OwnerObj;
struct CompanionObj;
void zone_move_handler(struct OwnerObj *owner, struct CompanionObj *obj, u32 *slot);
void enter_zone_move(s32 unused, struct Obj *obj, void **handler_slot);
void enter_zone_entry(s32 unused, struct Obj *obj, void **handler_slot);
void obj_jump_step(s32 unused, struct Obj *obj, void **slot);
void obj_air_step(s32 unused, struct Obj *obj, void **slot);
void zone_timer_step(void *parent, struct Obj *obj, void **slot);
void zone_start_move(void *parent, struct Obj *obj, void **slot);
u8 obj_target_in_reach(struct Obj *obj, s32 target);
void obj_apply_speed_xy(s32 unused, struct Obj *obj);
void load_anim_tables_plain(struct Obj *obj);
struct Owner;
void zone_entry_handler(struct Owner *parent, struct Obj *obj);
void zone_pick_handler(void *parent, struct Obj *obj, void **out);
void obj_load_kind_record(s32 unused, struct Obj *obj, void **slot);
void spawn_small_handler(s32 unused0, s32 unused1, void **slot);
void spawn_big_handler(s32 unused0, s32 unused1, void **slot);
struct TileObj;
void obj_free_tiles(struct TileObj *obj, u32 flags);
extern const u8 gSceneTable08cdde80[];
extern u16 gUnk_02000004;
extern u8 *gUnk_03001014;
extern u16 gUnk_02000000;
extern const u8 gHeapTagSceneKind0[];
extern const u8 gHeapTagSceneKind1[];
extern const u8 gHeapTagSceneKind2[];
extern const u8 gHeapTagSceneKind3[];
extern const u8 gHeapTagSceneKind4[];

/* Halts the object: clears its seq mid2 bits and unk2B4, then hands it to the zone entry handler when
 * entry is nonzero, or to the zone move handler when entry is 0. */
void obj_halt(struct Obj *obj, u8 entry)
{
    ((struct SeqBits *)&obj->seq)->dir = 0;
    obj->unk2B4 = 0;
    if (entry == 0)
    {
        obj->handlerB = (void *)enter_zone_move;
    }
    else
    {
        obj->handlerB = (void *)enter_zone_entry;
    }
}

/* Whether obj's facing is one of the directions that may pass the edge at (x, y). The edge sits at
 * the object's width (width283 * 0x100) from its origin: near the corner any of dirDiag, dirY or dirX
 * passes, past the edge in y only dirY passes (it's the side the point is on), past it in x only dirX,
 * and past both only dirDiag. */
u32 edge_facing_ok(struct Obj *obj, s32 x, s32 y, u8 dirDiag, u8 dirY, u8 dirX)
{
    s32 edge;

    edge = obj->width283 << 8;
    if (x <= edge)
    {
        if (y <= edge)
        {
            if (obj_facing(obj) == dirDiag || obj_facing(obj) == dirY || obj_facing(obj) == dirX)
                return 1;
        }
        else
        {
            if (obj_facing(obj) == dirY)
                return 1;
        }
    }
    else
    {
        if (y <= edge)
        {
            if (obj_facing(obj) == dirX)
                return 1;
        }
        else
        {
            if (obj_facing(obj) == dirDiag)
                return 1;
        }
    }
    return 0;
}

/* Picks a random entry (table slots 4-7) as the object's cell value, sets the low 3 mode
   bits of flags214 to 1, and moves the object to the cell at baseKind plus the frame
   attribute for its unk216 and facing (gFrameAttrTable). */
void obj_random_cell(struct Obj *obj, s32 baseKind)
{
    u8 kind;
    u16 *table;
    u8 *cell;
    u16 value;
    s32 idx;

    kind = (u8)baseKind;
    table = obj->tbl;
    idx = rand_below(4, mt19937_next());
    cell = (u8 *)obj->cell294;
    value = table[idx + 4];
    cell[0x20] = value;
    ((struct Lo3Bits *)&obj->flags214)->lo3 = 1;
    obj_set_cell_coord((struct FieldObj *)obj, kind + gFrameAttrTable[((((u32)obj->unk216 << 28) >> 30) << 4) + (((u32)obj->unk24 << 29) >> 29) + 8], 0);
}

/* Checks obj against its zone: if it has left the zone it halts. If it is still in the zone but out
   of reach of the parent's target, it reloads its wait (timerB from entryIndex) and sets the
   handlers zone_timer_step (slot[0]) and zone_start_move (slot[3]). */
void zone_target_check(struct Obj *parent, struct Obj *obj, void **slot)
{
    if ((s8)zone_point_code(parent, obj, 0) == -1)
    {
        obj_halt(obj, 1);
    }
    else if (obj_target_in_reach(obj, parent->tgtA) == 0)
    {
        obj->timerB = obj->entryIndex;
        slot[0] = zone_timer_step;
        slot[3] = zone_start_move;
    }
}

/* Starts the zone AI: plain animation tables, motion axis A eased to 0x10 at speed 1, sprite
 * unlinked, the current position kept as home, the wait between moves loaded from the record,
 * and zone_entry_handler installed as the state handler. */
void obj_reset_home(void *parent, struct Obj *obj)
{
    ((struct Bit4Bits *)&obj->flags33E)->bit4 = 0;
    load_anim_tables_plain(obj);
    obj_set_motion_a_08046AA4((struct FieldObj *)obj, 2, 0, 0x10, 1);
    obj_advance_axes((struct FieldObj *)obj);
    obj_clear_flags_2b5_30((struct FieldObj *)obj);
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    obj->homeX = obj->x;
    obj->homeY = obj->y;
    obj->homeZ = obj->z;
    obj->homeDZ = obj->field18.dz;
    obj->entryIndex = ((u16 *)obj->record)[0x18 / 2];
    obj->handlerA = (void *)run_state_handler;
    obj->handlerB = (void *)zone_entry_handler;
}

/* Turns the object off (not active) and unlinks it from its sprite. */
void obj_deactivate(struct Obj *obj)
{
    obj_set_active((struct FieldObj *)obj, 0);
    obj_set_sprite_link((struct FieldObj *)obj, 0);
}

/* Loads the record for the object's kind (0 or 1) into its cell, marks its low3 state as 1, and hands the
 * object's next step to follow_entry_axis. */
void obj_load_kind_record(s32 unused, struct Obj *obj, void **handler)
{
    s32 kind;

    kind = obj->kind;
    switch (kind)
    {
    case 0:
        obj_load_record(obj->cell294, 6, -1, 0, kind);
        break;
    case 1:
        obj_load_record(obj->cell294, 7, -1, 0, 0);
        break;
    }
    ((struct Lo3Bits *)&obj->flags214)->lo3 = 1;
    handler[0] = follow_entry_axis;
}

/* Once obj's cell value v2C passes 0xDF, clears obj's and its linked object's flags and starts the
 * linked one at a random offset: 3 times in 4 (roll above 249 of 1000) with flag 1 and
 * spawn_big_handler, else with flag 0 and spawn_small_handler. obj goes on to zone_pick_handler. */
void obj_roll_spawn(s32 unused, struct Obj *obj, void **slot)
{
    struct Obj *linked = obj->linked;
    u32 rnd;

    if (((struct Cell *)obj->cell294)->unk2C > 0xDF)
    {
        ((struct Lo3Bits *)&obj->flags214)->lo3 = 0;
        ((struct Bit2Bits *)&obj->flags20D)->bit2 = 0;
        ((struct Bit5Bits *)&linked->unk216)->bit5 = 0;
        rnd = mt19937_next();
        if (rand_below(1000, rnd) > 249)
        {
            spawn_random_offset((struct CompanionObj *)linked, 1);
            linked->handlerB = (void *)spawn_big_handler;
        }
        else
        {
            spawn_random_offset((struct CompanionObj *)linked, 0);
            linked->handlerB = (void *)spawn_small_handler;
        }
        *slot = zone_pick_handler;
    }
}

/* Runs when an object's wait in its zone is over (see zone_timer_step): picks a new random cell (kind 0),
 * puts zone_move_handler in slot[3] for the next wait, and runs that handler now. */
void zone_start_move(void *parent, struct Obj *obj, void **slot)
{
    void (*handler)();

    obj_random_cell(obj, 0);
    handler = zone_move_handler;
    slot[3] = handler;
    handler(parent, obj, slot);
}

/* Counts down the wait (timerB) of an object that is still in its zone. If it has left the zone it
   halts. When the wait runs out, the handler in slot[0] is replaced by slot[3] (zone_start_move). */
void zone_timer_step(void *parent, struct Obj *obj, void **slot)
{
    if ((s8)zone_point_code(parent, obj, 0) == -1)
    {
        obj_halt(obj, 1);
    }
    else
    {
        obj->timerB--;
        if (obj->timerB == 0)
        {
            slot[0] = slot[3];
        }
    }
}

/* Handler for a small spawn (see obj_roll_spawn): the object moves on to obj_jump_step. */
void spawn_small_handler(s32 unused0, s32 unused1, void **next)
{
    next[0] = obj_jump_step;
}

/* Handler for a big spawn (see obj_roll_spawn): puts obj_apply_speed_xy in the slot, so the object moves by its speed in x and y next. */
void spawn_big_handler(s32 unused0, s32 unused1, void **slot)
{
    *slot = obj_apply_speed_xy;
}

/* Picks the handler for an object in a zone: entry_switch_handler when the object is not linked; otherwise obj_load_kind_record, for the active entry if it is within reach, else for the other entry, or nothing when neither is. The chosen handler goes to *out. */
void zone_pick_handler(void *owner, struct Obj *obj, void **out)
{
    u8 entry;
    void *handler;

    if (obj->linked == 0)
    {
        handler = entry_switch_handler;
    }
    else
    {
        find_active_entry(owner, &entry);
        if (!entry_within_reach((struct CompanionObj *)obj, ((void **)owner)[entry + 10]))
        {
            entry = entry == 0;
            if (!entry_within_reach((struct CompanionObj *)obj, ((void **)owner)[entry + 10]))
                return;
        }
        handler = obj_load_kind_record;
    }
    *out = handler;
}

/* Jump step: each frame the height dz drops by jumpCount, and jumpCount grows by 0x20 (gravity).
   When dz reaches the ground, the object lands: dz is clamped to 0, the bit3 flag in flags20D is
   cleared, and obj_air_step becomes the next handler. */
void obj_jump_step(s32 unused, struct Obj *obj, void **next)
{
    obj->field18.dz -= obj->jumpCount;
    if (obj->field18.dz <= 0)
    {
        obj->field18.dz = 0;
        ((struct Bit3Bits *)&obj->flags20D)->bit3 = 0;
        next[0] = (void *)obj_air_step;
    }
    else
        obj->jumpCount += 0x20;
}

/* Moves the object one frame by its X and Y speeds (speedX, speedY). The first argument is unused. */
void obj_apply_speed_xy(s32 unused, struct Obj *obj)
{
    obj->x += obj->speedX;
    obj->y += obj->speedY;
}

/* Airborne step: while the height dz is above 255 it restarts the jump (jumpCount = jumpInit) and hands over
   to obj_jump_step; below that it just moves the object by its X and Y speeds. */
void obj_air_step(s32 unused, struct Obj *obj, void **next)
{
    if (obj->field18.dz > 255)
    {
        obj->jumpCount = obj->jumpInit;
        next[0] = obj_jump_step;
    }
    else
    {
        obj->x += obj->speedX;
        obj->y += obj->speedY;
    }
}

extern const u8 gHeapTagObjTableBuf[];

extern u16 gUnk_02000052; /* BLDALPHA shadow: EVB << 8 | EVA */

/* Obj.flags of an iris: base (the radius scale) is growing towards value (obj_set_value_steps) */
#define IRIS_FLAG_GROWING 4


struct CamXY
{
    s32 x;
    s32 y;
};

extern struct GameState *gGamePtr;

/* One entry per screen line of the iris window, in the HBlank buffer (gUnk_03001014) that
 * hblank_iris_window reads. */
struct IrisBuf
{
    s16 surfaceY;      /* the surface's world y in pixels (code_08154490) */
    s16 barLines;      /* lines blacked out at the top and at the bottom */
    u16 win0h[0xE4];   /* REG_WIN0H for each line */
    u16 color[0xE4];   /* backdrop colour for each line */
};


extern const struct SceneStateEntry gSceneStateTable_083CCAC0[];
static inline u8 *state_rec_for(u8 *game)
{
    return (u8 *)gSceneStateTable_083CCAC0 + (game[0x1F20] << 5);
}

extern u16 gUnk_02000050;
extern u16 gUnk_02000054;
extern u16 gUnk_0200000A;
extern u16 gUnk_02000080;
extern const u8 gUnk_08002D2C[];

extern void (*gUnk_03000C84)(const void *src, void *dst);
extern const u8 gSceneDisplayClass[];
extern const u8 gTransitionClassDf60[];
extern const u8 gSceneTilemap[];
extern const u8 gScenePaletteA[];
extern const u8 gScenePaletteB[];
extern const u8 gHeapTagSceneTask[];
extern const u8 gHeapTagSceneUnpack[];
extern const u8 gHeapTagScrollBuf[];
extern const u8 gHeapTagSceneTable[];
extern const u8 gHeapTagSceneObjB[];
struct TileObj *obj_clear_tile_ptrs(struct TileObj *obj);
void cpu_fast_set(const void *src, void *dst, u32 ctl);

extern u16 gUnk_02000008;
extern const u8 gHeapTagTimer[];
extern const u8 gHeapTagBounds[];
extern const u8 gHeapTagDigits[];
extern const u8 gHeapTagWindowObj[];
struct TileRing;
void obj_setup_tiles(struct TileRing *ring, const void *packedMap, s32 mapW, s32 mapH, s32 x, s32 y, s32 unk810, s32 unk80C);
struct EffectB;
struct EffectB *obj_clear_bounds(struct EffectB *obj);

static inline void window_set_unkA2(void *window, u16 value)
{
    *(u16 *)((u8 *)window + 0xA2) = value;
}
