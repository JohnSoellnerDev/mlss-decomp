#include "global.h"
#include "ram_routines.h"

struct Bit4Bits
{
    u8 low4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Bit2Bits
{
    u8 low2 : 2;
    u8 bit2 : 1;
    u8 rest : 5;
};

struct Bit5Bits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

struct SeqBits
{
    u16 low7 : 7;
    u16 mid2 : 2;
    u16 rest : 7;
};

struct Cell
{
    u8 filler0[0x2C];
    s16 v2C;
};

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

struct Bit3Bits
{
    u8 low3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct Lo3Bits
{
    u8 low3 : 3;
    u8 rest : 5;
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

u32 read_var(u16 id);
void write_var(u16 id, u16 value);
u8 game_var_read(s32 index);
extern u8 gGameMode;

struct GameModeFlags
{
    u32 mode : 5;
    u32 bit5 : 1;
    u32 bit6 : 1;
    u32 sub7 : 3;
    u32 sub10 : 5;
    u32 bit15 : 1;
};

void *scene_init_display(void *obj, u32 kind, const void *table);
void run_pending_obj_callbacks(void);
extern u8 *gUnk_03000FC0;
void obj_set_active(struct Obj *obj, u32 on);
u32 mt19937_next(void);
u32 rand_below(u32 range, u32 rnd);
void obj_set_cell_coord(struct Obj *obj, s32 cell, u32 zero);
extern const u8 gFrameAttrTable[];
void obj_set_sprite_link(struct Obj *obj, u32 link);
void obj_build_iris_rows(struct Obj *obj, s32 *pos);
void obj_set_flag_08(struct Obj *obj, s32 on);
void heap_free_a(void *p);
void heap_free_b(void *p);
void release_obj_131c(void *p);
void obj_random_cell(struct Obj *obj, s32 zero);
void obj_halt(struct Obj *obj, u8 flag);
s32 zone_point_code(void *parent, struct Obj *obj, s32 zero);
void zone_move_handler(void);
void enter_zone_move(void);
void enter_zone_entry(void);
void obj_jump_step(s32 unused, struct Obj *obj, void **slot);
void obj_air_step(s32 unused, struct Obj *obj, void **slot);
void zone_timer_step(void *parent, struct Obj *obj, void **slot);
void zone_start_move(void *parent, struct Obj *obj, void **slot);
u8 obj_target_in_reach(struct Obj *obj, s32 target);
void obj_apply_speed_xy(s32 unused, struct Obj *obj);
void load_anim_tables_plain(struct Obj *obj);
void obj_set_motion_a_08046AA4(void *obj, u32 a, u32 b, u32 c, u32 d);
void obj_advance_axes(void *obj);
void obj_clear_flags_2b5_30(void *obj);
void run_state_handler(void);
void zone_entry_handler(void);
void obj_load_record(void *spr, u32 record, u32 loadFlags, u32 arg3, u32 arg4);
void follow_entry_axis(void);
void spawn_random_offset(void *obj, u32 flag);
void zone_pick_handler(void *parent, struct Obj *obj, void **out);
void entry_switch_handler(void);
void obj_load_kind_record(s32 unused, struct Obj *obj, void **slot);
u8 find_active_entry(void *owner, u8 *idx);
u8 entry_within_reach(struct Obj *obj, void *other);
void spawn_small_handler(s32 unused0, s32 unused1, void **slot);
void spawn_big_handler(s32 unused0, s32 unused1, void **slot);
void obj_free_tiles(void *p, u32 n);
void set_irq_callback(u32 id, void *cb);
void slot_reset(u32 value);
void dma_cancel_request(void *src);
void heap_free(void *p);
void task_remove(void *task, u32 id);
void set_flags_2_3(u32 value);
void scene_release_objects(struct SceneState *state);
extern const u8 gSceneTable08cdde80[];
extern u16 gUnk_02000004;
extern u8 gSys[];
extern u8 *gUnk_03001014;
extern u16 gUnk_02000000;
void init_obj_09a8(u32 a, u32 b, u32 c, u32 d);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void scene_init_kind2(void *obj, u32 kind, const void *table);
void obj_scene_init(void *obj, u32 kind, const void *table);
void scene_build_hud(void *obj, u32 kind, const void *table);
void obj_init_screen(void *obj, u32 kind, const void *table);
extern const u8 gHeapTagSceneKind0[];
extern const u8 gHeapTagSceneKind1[];
extern const u8 gHeapTagSceneKind2[];
extern const u8 gHeapTagSceneKind3[];
extern const u8 gHeapTagSceneKind4[];

/* Halts the object: clears its seq mid2 bits and unk2B4, then hands it to the zone entry handler when
 * entry is nonzero, or to the zone move handler when entry is 0. */
void obj_halt(struct Obj *obj, u8 entry)
{
    ((struct SeqBits *)&obj->seq)->mid2 = 0;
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
    ((struct Lo3Bits *)&obj->flags214)->low3 = 1;
    obj_set_cell_coord(obj, kind + gFrameAttrTable[((((u32)obj->unk216 << 28) >> 30) << 4) + (((u32)obj->unk24 << 29) >> 29) + 8], 0);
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
    obj_set_motion_a_08046AA4(obj, 2, 0, 0x10, 1);
    obj_advance_axes(obj);
    obj_clear_flags_2b5_30(obj);
    obj_set_sprite_link(obj, 0);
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
    obj_set_active(obj, 0);
    obj_set_sprite_link(obj, 0);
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
    ((struct Lo3Bits *)&obj->flags214)->low3 = 1;
    handler[0] = follow_entry_axis;
}

/* Once obj's cell value v2C passes 0xDF, clears obj's and its linked object's flags and starts the
 * linked one at a random offset: 3 times in 4 (roll above 249 of 1000) with flag 1 and
 * spawn_big_handler, else with flag 0 and spawn_small_handler. obj goes on to zone_pick_handler. */
void obj_roll_spawn(s32 unused, struct Obj *obj, void **slot)
{
    struct Obj *linked = obj->linked;
    u32 rnd;

    if (((struct Cell *)obj->cell294)->v2C > 0xDF)
    {
        ((struct Lo3Bits *)&obj->flags214)->low3 = 0;
        ((struct Bit2Bits *)&obj->flags20D)->bit2 = 0;
        ((struct Bit5Bits *)&linked->unk216)->bit5 = 0;
        rnd = mt19937_next();
        if (rand_below(1000, rnd) > 249)
        {
            spawn_random_offset(linked, 1);
            linked->handlerB = (void *)spawn_big_handler;
        }
        else
        {
            spawn_random_offset(linked, 0);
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
        if (!entry_within_reach(obj, ((void **)owner)[entry + 10]))
        {
            entry = entry == 0;
            if (!entry_within_reach(obj, ((void **)owner)[entry + 10]))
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

/*
 * Starts scene `scene` (0-4) once the previous one is unloaded (unload_scene): resets the sprite
 * heap (init_obj_09a8), allocates the scene's state and runs its init. Scene 0 also sets
 * gGameMode: its mode is game var 0x1E, and when that's nonzero, var 0x1CD9 (1 if that is 0).
 */
void scene_setup(s32 scene)
{
    void *state;

    switch (scene)
    {
    case 0:
        init_obj_09a8(0, 0, 0, 0xBF);
        ((struct GameModeFlags *)&gGameMode)->mode = game_var_read(0x1E);
        if ((gGameMode & 0x1F) != 0)
        {
            if ((u16)read_var(0x1CD9) == 0)
                ((struct GameModeFlags *)&gGameMode)->mode = 1;
            else
                ((struct GameModeFlags *)&gGameMode)->mode = (u16)read_var(0x1CD9);
        }
        ((struct GameModeFlags *)&gGameMode)->bit5 = 1;
        ((struct GameModeFlags *)&gGameMode)->bit6 = 1;
        ((struct GameModeFlags *)&gGameMode)->sub7 = 0;
        ((struct GameModeFlags *)&gGameMode)->sub10 = 8;
        ((struct GameModeFlags *)&gGameMode)->bit15 = 0;
        state = heap_alloc2(0x1F34, 1, gHeapTagSceneKind0, 0);
        scene_init_display(state, 8, gHeapTagSceneKind0);
        break;
    case 1:
        init_obj_09a8(0, 0, 0, 0);
        state = heap_alloc2(0x70, 0, gHeapTagSceneKind1, 0);
        obj_scene_init(state, 8, gHeapTagSceneKind1);
        break;
    case 2:
        init_obj_09a8(0, 0, 0, 0);
        state = heap_alloc2(0x70, 0, gHeapTagSceneKind2, 0);
        scene_init_kind2(state, 8, gHeapTagSceneKind2);
        break;
    case 3:
        init_obj_09a8(0, 0, 0, 0);
        state = heap_alloc2(0x54, 0, gHeapTagSceneKind3, 0);
        scene_build_hud(state, 8, gHeapTagSceneKind3);
        break;
    case 4:
        init_obj_09a8(0, 0, 0, 0);
        state = heap_alloc2(0x494, 0, gHeapTagSceneKind4, 0);
        obj_init_screen(state, 8, gHeapTagSceneKind4);
        break;
    }
}

/* Stores value at byte index of the 0x53C area in the save block (gUnk_03000FC0). */
void store_byte_base_53c(s32 index, u8 value)
{
    u8 *area = gUnk_03000FC0 + 0x53C;

    area[index] = value;
}

/* Reads the byte-sized game variable at index (variable ids start at 0x1B90, see read_var). */
u8 game_var_read(s32 index)
{
    return read_var(index + 0x1B90);
}

/* Sets game variable number index (counted from 0x1B90, the first game variable) to value. */
void game_var_write(s32 index, u8 value)
{
    write_var(index + 0x1B90, value);
}

/* Runs the object callbacks pending at the end of a step (run_pending_obj_callbacks). */
void obj_run_callbacks(void)
{
    run_pending_obj_callbacks();
}

void *heap_alloc(u32 size, u32 pool, const void *tag, u32 flags);
extern const u8 gHeapTagObjTableBuf[];

/*
 * Resets a table object to its start state: zero position and velocity, y at
 * -0x640 (0xFFFF9C00), radius 0x50, scale 1.0 (0x10000), and allocates its
 * 160-row table, every row set to 0xEF (empty). Returns the object.
 */
struct Obj *obj_init_table(struct Obj *obj)
{
    s32 row;
    u16 *table;
    u16 emptyRow;

    obj->posX = 0;
    obj->posY = 0;
    obj->x = 0;
    obj->y = 0xFFFF9C00;
    *(u16 *)&obj->z = 0;
    obj->field18.vy = 0;
    obj->count = 0;
    obj->unk20 = 0;
    *(u16 *)&obj->unk24 = 0;
    obj->field28.sub28 = 0;
    obj->flags = 0;
    obj->field30.radius = 0x50;
    obj->base = 0x10000;
    obj->unk40 = 0;
    obj->value = 0x10000;
    table = heap_alloc(0x1C8, 1, gHeapTagObjTableBuf, 0);
    obj->rows = table;
    emptyRow = 0xEF;
    for (row = 0x9F; row >= 0; row--)
        table[row] = emptyRow;
    return obj;
}

struct SysKeys28
{
    u8 filler0[0x28];
    u16 keys;
};

extern u16 gUnk_02000052; /* BLDALPHA shadow: EVB << 8 | EVA */

/* Obj.flags of an iris: base (the radius scale) is growing towards value (obj_set_value_steps) */
#define IRIS_FLAG_GROWING 4

/* Moves the iris's centre 4 pixels a frame with the held D-pad, and while flags 1 and 8 are set
 * grows its radius scale (base) towards value, or shrinks it by 0x20 down to 0, and sets the
 * blend's EVB from it (EVA 8). */
void cam_update(struct Obj *cam)
{
    u8 *sys = gSys;
    s32 evb;

    if (((struct SysKeys28 *)sys)->keys & DPAD_RIGHT)
        cam->x += 0x400;
    if (((struct SysKeys28 *)sys)->keys & DPAD_LEFT)
        cam->x -= 0x400;
    if (((struct SysKeys28 *)sys)->keys & DPAD_DOWN)
        cam->y += 0x400;
    if (((struct SysKeys28 *)sys)->keys & DPAD_UP)
        cam->y -= 0x400;
    if ((*(s16 *)&cam->flags & 1) && (*(s16 *)&cam->flags & 8))
    {
        if ((s16)(*(s16 *)&cam->flags & IRIS_FLAG_GROWING))
        {
            cam->base += cam->steps;
            if (cam->base >= cam->value)
            {
                cam->base = cam->value;
                *(s16 *)&cam->flags &= ~IRIS_FLAG_GROWING;
            }
        }
        else
        {
            cam->base -= 0x20;
            if (cam->base < 0)
                cam->base = 0;
        }
        evb = cam->base / 0x1000 + 1;
        gUnk_02000052 = evb << 8 | 8;
    }
}





void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);

struct CamXY
{
    s32 x;
    s32 y;
};

/* Keeps the iris circle's centre (camera + offset, 8.8 fixed point) inside the 240x160 screen,
 * runs the wobble obj_set_vy_if_free started (count steps 12 per frame through a cosine until it
 * passes 0xFF), then rebuilds the window's scanline rows and queues their copy into the HBlank
 * buffer at gUnk_03001014. */
void obj_place_on_screen(struct Obj *obj, struct CamXY *cam)
{
    s32 screenX;
    s32 screenY;
    s32 camY;
    s32 v;
    s32 wobble;
    s32 frozen;

    screenX = obj->x + cam->x;
    screenY = obj->y + cam->y;
    if (screenX > 240 << 8)
    {
        obj->x = (240 << 8) - cam->x;
    }
    else if (screenX < 0)
    {
        obj->x = -cam->x;
    }
    if (screenY > 160 << 8)
    {
        v = cam->y;
        obj->y = (160 << 8) - v;
        camY = v;
    }
    else
    {
        camY = cam->y;
        if (screenY < 0)
        {
            obj->y = -camY;
        }
    }
    frozen = (s16)(obj->flags & 0x20);
    if (frozen == 0)
    {
        if (*(s16 *)&obj->count > 0)
        {
            obj->count += 12;
            if (*(s16 *)&obj->count > 0xFF)
            {
                obj->count = 0;
            }
            /* wobble = cos / 64 * 3, rounding towards zero */
            v = gCosineTable[(u8)obj->count];
            if (v < 0)
            {
                v += 0x3F;
            }
            v >>= 6;
            wobble = (v << 1) + v;
            obj->unk20 = wobble;
            obj->field18.vy = wobble;
            obj->x += *(s16 *)&obj->z;
            obj->y += *(s16 *)&obj->field18.vy;
        }
    }
    obj->posX = -(cam->x + obj->x);
    obj->posY = -(camY + obj->y);
    obj_build_iris_rows(obj, (s32 *)cam);
    dma_copy_or_queue(obj->rows, gUnk_03001014 + 4, 228 * sizeof(u16), 0x10, 1);
}

/* Builds the window table of an iris (circle) wipe, one u16 per screen line (228 lines): the left
 * and right edge of the circle on that line, packed as (left << 8) | right and clamped to the
 * screen. Lines outside the circle, and every line when flag 1 is clear, are empty (0). */
void obj_build_iris_rows(struct Obj *obj, s32 *offset)
{
    s32 centerX;
    s32 centerY;
    s32 radius;
    s32 line;
    s32 dy;
    s32 halfWidth;
    s32 left;
    s32 right;
    s32 i;

    centerX = (offset[0] + obj->x) >> 8;
    centerY = (offset[1] + obj->y) >> 8;
    if (obj->flags & 1)
    {
        radius = obj->field30.radius;
        for (line = 0; line <= 0xE3; line++)
        {
            if (line <= centerY - radius || line >= centerY + radius)
            {
                ((u16 *)obj->rows)[line] = 0;
            }
            else
            {
                dy = line - centerY;
                halfWidth = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(radius * radius - dy * dy);
                left = centerX - halfWidth;
                if (left <= 0)
                {
                    left = 1;
                }
                else if (left > 0xEF)
                {
                    left = 0xEF;
                }
                right = centerX + halfWidth;
                if (right <= 0)
                {
                    right = 1;
                }
                else if (right > 0xEF)
                {
                    right = 0xEF;
                }
                ((u16 *)obj->rows)[line] = ((left << 8) | right);
            }
        }
    }
    else
    {
        for (i = 0; i < 0xE4; i++)
        {
            ((u16 *)obj->rows)[i] = 0;
        }
    }
}

/* Sets (on != 0) or clears (on == 0) bit 3 (0x08) of obj->flags. */
void obj_set_flag_08(struct Obj *obj, s32 on)
{
    if (on == 0)
    {
        s32 flags = obj->flags;
        s32 mask = -9; /* ~0x08 */
        mask &= flags;
        obj->flags = mask;
    }
    else
    {
        s32 flags = obj->flags;
        s32 mask = 8;
        mask |= flags;
        obj->flags = mask;
    }
}

/* Sets the object's behavior table pointer. field30 is a union, shared with the radius. */
void obj_set_behavior_table(struct Obj *obj, void *table)
{
    obj->field30.behavior = table;
}

/* Returns the object's base value, the reference that obj_set_value_steps measures its value from. */
s32 obj_get_base(struct Obj *obj)
{
    return obj->base;
}

/* Sets the object's target value, flags it (flags bit 2), and sets its step count to the distance
 * from its base value, in tenths. */
void obj_set_value_steps(struct Obj *obj, s32 value)
{
    obj->flags |= 4;
    obj->value = value;
    obj->steps = (value - obj->base) / 10;
}

void call_zeroed_arg_block(struct Obj *obj)
{
    // Builds the iris rows with no offset: the zeroed {x, y} pair is the shift to apply.
    s32 offset[2];

    offset[1] = 0;
    offset[0] = 0;
    obj_build_iris_rows(obj, offset);
}

/* Clears flag 0x01 in the object's flags (set again by obj_set_flag_01). */
void obj_clear_flag_01(struct Obj *obj)
{
    s32 flags;
    s32 masked;

    flags = obj->flags;
    masked = -2;
    masked &= flags;
    obj->flags = masked;
}

/* Sets flag 0x01 in the object's flags (the counterpart of the clear above it). */
void obj_set_flag_01(struct Obj *obj)
{
    obj->flags |= 1;
}

/* Starts the wobble that obj_place_on_screen runs: phase 1 and vertical speed vy. Skipped when the object is frozen (flag 0x20). */
void obj_set_vy_if_free(struct Obj *obj, s32 vy)
{
    if ((obj->flags & 0x20) == 0)
    {
        obj->count = 1;
        obj->field18.vy = vy;
    }
}

/* Returns 1 when the point target is inside obj's iris circle. The circle is centred on anchor plus
 * the object's position; its radius is field30.radius scaled by base / 256 and then by 3/4. */
u32 obj_point_in_iris(struct Obj *obj, s32 *target, s32 *anchor)
{
    s32 centreX;
    s32 centreY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 reach;
    s32 dist;

    centreX = anchor[0] + obj->x;
    centreY = anchor[1] + obj->y;
    dx = target[0] - centreX;
    dy = target[1] - centreY;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    radius = obj->base / 0x100 * obj->field30.radius;
    reach = (radius << 1) + radius;
    if (reach < 0)
    {
        reach += 3;
    }
    radius = reach >> 2;
    if (dist < radius)
    {
        return 1;
    }
    return 0;
}

/* Sets up an iris object: the anchor point becomes its position, x and y
 * become the offset from the anchor to target, and its iris rows and flags
 * are rebuilt around the anchor. radius goes into field30. */
void obj_set_iris(struct Obj *obj, s32 *target, s32 *anchor, s32 radius)
{
    struct XY { s32 x, y; } *offset;

    obj->field30.radius = radius;
    offset = (struct XY *)&obj->x;
    *offset = *(struct XY *)anchor;
    obj->x = target[0] - obj->x;
    obj->y = target[1] - obj->y;
    obj_build_iris_rows(obj, anchor);
    obj_set_flag_01(obj);
    obj_set_flag_08(obj, 1);
}

// Address of the object's position block (x, at offset 0xC), so a caller can reach x, y and h from one pointer.
void *obj_ofs_addr(struct Obj *obj)
{
    return &obj->x;
}

/* Nudges the object 4 pixels (0x400 in 24.8 fixed point) a frame while the d-pad is held in the system's raw
 * key state (gSys + 0x28): right and left move x, down and up move y. */
void obj_apply_flag_offsets(struct Obj *obj)
{
    u8 *sys = gSys;

    if (*(u16 *)(sys + 0x28) & 0x10)
        obj->x += 0x400;
    if (*(u16 *)(sys + 0x28) & 0x20)
        obj->x -= 0x400;
    if (*(u16 *)(sys + 0x28) & 0x80)
        obj->y += 0x400;
    if (*(u16 *)(sys + 0x28) & 0x40)
        obj->y -= 0x400;
}

/* Frees an iris effect object: releases its sub-object and row table, and frees the object itself when
   bit 0 of freeFlags is set. */
void obj_destroy_iris(struct Obj *obj, u32 freeFlags)
{
    if (obj->field28.sub28 != 0)
    {
        release_obj_131c(obj->field28.sub28);
    }
    if (obj->rows != 0)
    {
        heap_free_a(obj->rows);
    }
    if ((freeFlags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

extern u8 *gGamePtr;
s32 obj_get_value(void *obj);
/* Saves the minigame's results in script vars: the level reached in 0x1CD9 (6 in modes above 5)
 * and the score (the digits object at +0x1CB0) in 0x1CDA. A level or score above the records
 * read at setup (+0x1F24 / +0x1F26) becomes the new record in 0x1CDF / 0x1CE0. Game var 0x1C
 * gets the current level (+0x1F20). */
void sync_script_vars(void)
{
    u16 level;

    if (((s32)((u32)gGameMode << 27) >> 27) > 5)
    {
        write_var(0x1CD9, 6);
    }
    else
    {
        write_var(0x1CD9, gGamePtr[0x1F20]);
    }
    level = read_var(0x1CD9);
    if (level > *(s16 *)(gGamePtr + 0x1F24))
    {
        write_var(0x1CDF, level);
    }
    write_var(0x1CDA, obj_get_value(*(void **)(gGamePtr + 0x1CB0)));
    if ((s16)obj_get_value(*(void **)(gGamePtr + 0x1CB0)) > *(s16 *)(gGamePtr + 0x1F26))
    {
        write_var(0x1CE0, obj_get_value(*(void **)(gGamePtr + 0x1CB0)));
    }
    game_var_write(0x1C, gGamePtr[0x1F20]);
}

/* One entry per screen line of the iris window, in the HBlank buffer (gUnk_03001014) that
 * hblank_iris_window reads. */
struct IrisBuf
{
    s16 surfaceY;      /* the surface's world y in pixels (code_08154490) */
    s16 barLines;      /* lines blacked out at the top and at the bottom */
    u16 win0h[0xE4];   /* REG_WIN0H for each line */
    u16 color[0xE4];   /* backdrop colour for each line */
};

// HBlank handler of the shutter effect: every line shows BG2's row 0x80. The top and bottom
// barLines lines are darkened to black with window 0 off. The lines between them show window 0's
// span for that line, with BG2 alpha-blended over everything. Unless game flag 4 is set, it also
// sets the backdrop colour from the per-line gradient.
void hblank_iris_window(void)
{
    s32 line = (u8)REG_VCOUNT;
    struct IrisBuf *buf;

    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - line;
    buf = (struct IrisBuf *)gUnk_03001014;
    if (line <= buf->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG3 | BLDCNT_TGT1_BG2
                   | BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG0;
        REG_BLDY = 0x1F;
        REG_WIN0H = 0;
        REG_DISPCNT &= (u16)~DISPCNT_WIN0_ON;
    }
    else if (line > SCREEN_HEIGHT - buf->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG3 | BLDCNT_TGT1_BG2
                   | BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG0;
        REG_BLDY = 0x1F;
        REG_WIN0H = 0;
        REG_DISPCNT &= (u16)~DISPCNT_WIN0_ON;
    }
    else
    {
        REG_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BLDCNT = BLDCNT_TGT2_ALL | BLDCNT_EFFECT_BLEND | BLDCNT_TGT1_BG2;
        REG_WIN0H = buf->win0h[line];
    }
    if ((*(u16 *)(gGamePtr + 0x1CC4) & 4) == 0)
    {
        *(u16 *)BG_PLTT = ((struct IrisBuf *)gUnk_03001014)->color[line];
    }
}


/* Returns 1 when the hitboxes of a and b overlap, 0 when they are apart horizontally or vertically.
   Each box is centred on the object's position; its half sizes come from field28. */
u32 hitboxes_overlap(struct Obj *a, struct Obj *b)
{
    s32 aHalfW;
    s32 aHalfH;
    s32 bHalfW;
    s32 bHalfH;
    s16 aTop;
    s16 bTop;
    s32 dx;
    s32 dy;

    aHalfW = a->field28.half.halfW >> 1;
    aHalfH = a->field28.half.halfH >> 1;
    bHalfW = b->field28.half.halfW >> 1;
    bHalfH = b->field28.half.halfH >> 1;
    dx = ((u32)((a->posX > b->posX) ? a->posX - b->posX
              : (a->posX < b->posX) ? b->posX - a->posX : 0) << 8) >> 16;
    aTop = (a->posY >> 8) - aHalfH;
    bTop = (b->posY >> 8) - bHalfH;
    dy = (u16)((aTop > bTop) ? aTop - bTop : (aTop < bTop) ? bTop - aTop : 0);
    if ((s16)dx > aHalfW + bHalfW)
    {
        return 0;
    }
    if ((s16)dy > aHalfH + bHalfH)
    {
        return 0;
    }
    return 1;
}



/* One 32-byte record of gSceneStateTable_083CCAC0, picked by the scene's stateIndex. */
struct SceneStateRec
{
    const void *tilesA;     /* BG tiles for 0x0600B800 */
    u32 extraA;
    const void *tilesB;     /* BG tiles for 0x0600E800 */
    u32 extraB;
    u8 *objs;               /* 16-byte object records, ended by a zero word */
    const void *tilesC;     /* BG tiles for 0x0600E000 */
    u16 unk18;
    u8 unk1A;
    u8 unk1B;
    u16 unk1C;
    u8 filler1E[2];
};

extern struct SceneStateRec gSceneStateTable_083CCAC0[];
static inline u8 *state_rec_for(u8 *game)
{
    return (u8 *)gSceneStateTable_083CCAC0 + (game[0x1F20] << 5);
}

extern u16 gUnk_02000050;
extern u16 gUnk_02000054;
extern u16 gUnk_0200000A;
extern u16 gUnk_02000080;
extern const u8 gUnk_08002D2C[];

/* gSys: the BG palette rows to upload (u16 at 2) and the mode flags at 0x888 */
struct SysPalDirty
{
    u8 filler0[2];
    u16 bgPalDirty;
};
struct SysFlags888View { u8 filler0[0x888]; u8 flags888; };
/* gSys + 0x888 as bits: bit 5 picks the palette bank of freshly loaded sprite records */
struct SysFlags888Bits
{
    u8 filler0[0x888];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};
extern u32 gUnk_03000C84;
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
void task_insert(void *node, u8 kind, u32 data);
void obj_clear_tile_ptrs(void *p);
void obj_reset_e400(void *p);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
u32 read_varlen_plus1(const void *src);
void cpu_fast_set(const void *src, void *dst, u32 ctl);

/* Sets up a scene: its state from the game mode, the scene task that runs it, the BG and
   palette registers, the scene's tiles and tilemap, a dimmed copy of the palette, the scroll
   buffer and the transition object. Returns the scene. */
void *scene_init_display(void *obj, u32 kind, const void *table)
{
    struct SceneState *scene;
    s32 mode;
    s32 pal;
    s32 i;
    s32 j;
    s32 n;
    u8 *unpacked;
    const u8 *packedGfx;

    scene = obj;
    task_insert(scene, kind, (u32)table);
    scene->sceneTable = (void *)gSceneTable08cdde80;
    obj_clear_tile_ptrs(scene->bg0);
    obj_clear_tile_ptrs(scene->bg1);
    obj_clear_tile_ptrs(scene->bg2);
    *(u16 *)0x02000000 = 0;
    scene->flags = 0;

    mode = ((s32)((u32)gGameMode << 27)) >> 27;
    if (mode > 5)
    {
        scene->stateIndex = 1;
        scene->flags |= 0x20;
    }
    else
    {
        scene->stateIndex = mode;
    }

    scene->unk1F16 = gSceneStateTable_083CCAC0[scene->stateIndex].unk1C;
    scene->unk1F18 = gSceneStateTable_083CCAC0[scene->stateIndex].unk1C - 0x64;
    scene->unk1F1A = 0xE;
    scene->unk1F1C = 0x1F4;
    scene->unk1F21 = 0;
    scene->unk1F22 = 0;
    scene->iris = 0;
    scene->unk1CC6 = 0;
    scene->obj1C98 = 0;
    scene->obj1C9C = 0;
    scene->timer = 0;
    scene->bounds = 0;
    scene->unk1F24 = read_var(0x1CDF);
    scene->unk1F26 = read_var(0x1CE0);
    scene->unk1F28 = 0;
    scene->unk1F2A = 0;
    scene->unk1F2C = 0;

    {
        void **slot = &scene->gameTask;
        void *task = heap_alloc2(0x1C, 1, gHeapTagSceneTask, 0);

        task_insert(task, 8, (u32)gHeapTagSceneTask);
        *(u32 *)((u8 *)task + 0x18) = (u32)gSceneDisplayClass;
        *slot = task;
        *(void **)((u8 *)task + 0x14) = scene;
    }
    gGamePtr = (u8 *)scene;
    {
        register vu16 *reg asm("r1");
        register vu16 *shadow asm("r2");

        shadow = (vu16 *)&gUnk_02000050;
        *shadow = 0xDF;
        reg = (vu16 *)0x04000050;
        *reg = *shadow;
        shadow += 2;
        *shadow = 0x1F;
        reg += 2;
        *reg = *shadow;
    }
    *(u16 *)0x04000000 = *(u16 *)0x02000000 & 0xFBFF;
    {
        register vu16 *p asm("r1") = &gUnk_0200000A;

        *p = 0x1701;
        p++;
        *p = 0x5801;
        p++;
        *p = 0x1D02;
    }

    packedGfx = gUnk_08002D2C + 0x81F4;
    unpacked = heap_alloc(read_varlen_plus1(packedGfx), 1, gHeapTagSceneUnpack, 0);
    ((void (*)(const void *, void *))gUnk_03000C84)(packedGfx, unpacked);
    cpu_fast_set(unpacked, (void *)0x06000000, 0x2000);
    if (unpacked != 0)
        heap_free_a(unpacked);

    if ((((struct SysFlags888View *)gSys)->flags888 & 6) == 2)
        cpu_fast_set(gScenePaletteB, &gUnk_02000080, 0x80);
    else
        cpu_fast_set(gScenePaletteA, &gUnk_02000080, 0x80);
    gUnk_02000080 = 0x190;

    for (pal = 0; pal <= 15; pal++)
    {
        if (pal == 0 || pal == 2)
        {
            for (i = 0; i <= 15; i++)
            {
                u16 *p = (u16 *)((i << 1) + (pal << 5) + (u32)&gUnk_02000080);
                u16 px = *p;
                u16 r, g, b;

                b = ((px >> 10) & 0x1F) * 3 / 2;
                if (b > 0x1F)
                    b = 0x1F;
                g = ((px >> 5) & 0x1F) * 3 / 2;
                if (g > 0x1F)
                    g = 0x1F;
                r = (px & 0x1F) * 3 / 2;
                if (r > 0x1F)
                    r = 0x1F;
                *p = r | (g << 5) | (b << 10);
            }
        }
        else
        {
            for (j = 0; j <= 15; j++)
            {
                u16 *p = (u16 *)((j << 1) + (pal << 5) + (u32)&gUnk_02000080);
                u16 px = *p;
                u16 r, g, b;

                b = ((px >> 10) & 0x1F) * 5 / 2;
                if (b > 0x1F)
                    b = 0x1F;
                g = ((px >> 5) & 0x1F) * 5 / 2;
                if (g > 0x1F)
                    g = 0x1F;
                r = (px & 0x1F) * 5 / 2;
                if (r > 0x1F)
                    r = 0x1F;
                *p = r | (g << 5) | (b << 10);
            }
        }
    }

    cpu_fast_set(gSceneTilemap, (void *)0x0600C000, 0x400);
    ((struct SysPalDirty *)gSys)->bgPalDirty |= 0x7FFF;

    {
        s32 mask = 0x1F;
        u16 *dst = scene->dimPalette;
        u16 *src = &gUnk_02000080;

        for (n = 0x3F; n >= 0; n--)
        {
            s32 px = *src;
            s32 r, g, b;

            b = ((px >> 10) & mask) * 2;
            if (b > 0x1F)
                b = 0x1F;
            g = (px >> 5) & mask;
            if (g > 0x1F)
                g = 0x1F;
            r = (px & mask) >> 1;
            if (r > 0x1F)
                r = 0x1F;
            *dst = r | (g << 5) | (b << 10);
            dst++;
            src++;
        }
    }

    gUnk_03001014 = heap_alloc_raw(0, 0x560, gHeapTagScrollBuf);
    {
        void **slot = &scene->iris;

        *slot = obj_init_table(heap_alloc2(0x44, 0, gHeapTagSceneTable, 0));
    }
    ((struct SysFlags888Bits *)gSys)->bit5 = 1;
    scene->digits = 0;
    {
        void **slot = &scene->transition;
        void *trans = heap_alloc2(8, 1, gHeapTagSceneObjB, 0);

        obj_reset_e400(trans);
        ((void **)trans)[1] = (void *)gTransitionClassDf60;
        *slot = trans;
    }
    return scene;
}

struct SysHalf2
{
    u8 filler0[2];
    u16 v2;
};

/* Ends the scene: turns off the HBlank interrupt (shadow of REG_DISPSTAT at 0x02000004, REG_IE,
   pending REG_IF) and its callbacks, releases the scene's objects, game task and iris, stops the
   HBlank DMA from the scanline buffer gUnk_03001014 and frees it, resets the display (shadow of
   REG_DISPCNT at 0x02000000) to OBJ 1D mapping only, frees the tile sets and removes the task. */
void scene_teardown(struct SceneState *state, u32 task)
{
    s32 flagsByte;
    s32 mask;

    state->sceneTable = (void *)gSceneTable08cdde80;
    slot_reset(0);
    set_irq_callback(2, NULL);
    REG_IME = 0;
    gUnk_02000004 = gUnk_02000004 & (u16)~DISPSTAT_HBLANK_IRQ;
    REG_IE = REG_IE & (u16)~IRQ_HBLANK;
    REG_IF = REG_IF | IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(4, NULL);
    scene_release_objects(state);
    if (state->gameTask != NULL)
    {
        task_remove(state->gameTask, 3);
    }
    dma_cancel_request(gUnk_03001014 + 4);
    if (state->iris != NULL)
    {
        obj_destroy_iris((struct Obj *)state->iris, 3);
    }
    heap_free(gUnk_03001014);
    ((struct SysHalf2 *)gSys)->v2 = 0xFFFF;
    flagsByte = *(u8 *)(gSys + 0x888);
    mask = ~0x20;
    mask &= flagsByte;
    *(u8 *)(gSys + 0x888) = mask;
    set_flags_2_3(state->x14);
    obj_run_callbacks();
    *(u16 *)0x02000000 = DISPCNT_OBJ_1D_MAP;
    obj_free_tiles((u8 *)state + 0x1064, 2);
    obj_free_tiles((u8 *)state + 0x840, 2);
    obj_free_tiles((u8 *)state + 0x1C, 2);
    task_remove(state, task);
}

extern u16 gUnk_02000008;
extern const u8 gHeapTagTimer[];
extern const u8 gHeapTagBounds[];
extern const u8 gHeapTagDigits[];
extern const u8 gHeapTagWindowObj[];
void obj_setup_tiles(void *obj, const void *src, u32 w, u32 h, u32 x, u32 y, void *vram, u32 extra);
void *obj_init_timer(void *obj);
void *obj_clear_bounds(void *obj);
void *obj_create_digits(void *obj);
void obj_set_value(void *obj, s16 value);
void *window_obj_setup(void *obj, u32 a, u32 b, u32 c, u32 d);

static inline void window_set_unkA2(void *window, u16 value)
{
    *(u16 *)((u8 *)window + 0xA2) = value;
}
void *obj_create(void *unused, void *record);

/* Builds the scene's per-state parts: the iris colour and window tables, the BG tiles of the
   current state, the timer, bounds and digit objects, the window or the BG2 tiles, and the
   scene's object list (one per table entry, up to 256). */
void scene_build_state(struct SceneState *scene)
{
    s32 i;
    s32 j;
    s32 irisRed;
    s32 irisGreen;
    s32 irisRedStep;
    s32 irisGreenStep;
    u8 *bg0Tiles;
    s32 objIndex;
    u8 *objDef;
    void **dst;

    if (scene->stateIndex == 0)
        scene->flags &= 4;
    else
        scene->flags |= 4;

    irisRed = 0x1F00;
    irisGreen = 0x1800;
    irisRedStep = 0x22;
    irisGreenStep = 0x1A;
    for (i = 0, bg0Tiles = scene->bg0; i < 228; i++)
    {
        ((struct IrisBuf *)gUnk_03001014)->color[i] = (irisRed >> 8) | ((irisGreen >> 8) << 5);
        irisRed -= irisRedStep;
        irisGreen -= irisGreenStep;
    }
    for (j = 0; j < 228; j++)
        ((struct IrisBuf *)gUnk_03001014)->win0h[j] = 0;

    scene->unk1888 = 0;
    scene->unk188C = 0;
    scene->unk1890 = 0;
    scene->unk1894 = 0;
    scene->unk1F12 = scene->unk1F1A;
    scene->unk1CB8 = 0;
    scene->unk1CBC = 0;
    scene->unk1F14 = 0;

    scene->unk1CC8 = gSceneStateTable_083CCAC0[scene->stateIndex].unk1B;
    obj_setup_tiles(bg0Tiles, gSceneStateTable_083CCAC0[scene->stateIndex].tilesA,
                    ((s32)((u32)gSceneStateTable_083CCAC0[scene->stateIndex].unk18 << 21)) >> 16,
                    0x20, 0, 0, (void *)0x0600B800, gSceneStateTable_083CCAC0[scene->stateIndex].extraA);
    obj_setup_tiles(scene->bg1, gSceneStateTable_083CCAC0[scene->stateIndex].tilesB,
                    ((s32)((u32)gSceneStateTable_083CCAC0[scene->stateIndex].unk18 << 21)) >> 16,
                    0x20, 0, 0, (void *)0x0600E800, gSceneStateTable_083CCAC0[scene->stateIndex].extraB);

    dst = (void **)&scene->timer;
    *dst = obj_init_timer(heap_alloc2(0x20, 1, gHeapTagTimer, 0));
    dst = (void **)&scene->bounds;
    *dst = obj_clear_bounds(heap_alloc2(0x18, 1, gHeapTagBounds, 0));
    dst = (void **)&scene->digits;
    *dst = obj_create_digits(heap_alloc2(0x38, 1, gHeapTagDigits, 0));
    if (((s32)((u32)gGameMode << 27) >> 27) > 5)
        obj_set_value(scene->digits, scene->unk1F2C);

    dst = (void **)&scene->window;
    *dst = 0;
    if ((scene->flags & 4) == 0)
    {
        *dst = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindowObj, 0), 0, 2, 0x1C, 0xD);
        window_set_unkA2(*dst, 0x6F);
    }
    else
    {
        gUnk_02000008 = 0x1C03;
        obj_setup_tiles(scene->bg2, gSceneStateTable_083CCAC0[scene->stateIndex].tilesC,
                        0x60, 0x20, 0, 0, (void *)0x0600E000, 0);
    }

    if (gGameMode & 0x20)
        scene->flags |= 2;

    objDef = gSceneStateTable_083CCAC0[scene->stateIndex].objs;
    objIndex = 0;
    while (objIndex <= 0xFF && *(u32 *)objDef != 0)
    {
        scene->objs[objIndex] = obj_create(scene, objDef);
        objDef += 0x10;
        objIndex++;
    }
    for (; objIndex <= 0xFF; objIndex++)
        scene->objs[objIndex] = 0;

    scene->obj1C98 = scene->objs[0];
    scene->obj1C9C = scene->objs[1];
}
