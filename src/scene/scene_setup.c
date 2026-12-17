/* Scene start and teardown, the iris and camera updates, scene object creation, and the hero
 * and dropping-object message handlers. */

#include "global.h"
#include "struct/obj_pos.h"
#include "struct/game_state.h"
#include "struct/game_mode_flags.h"
#include "struct/sys.h"
#include "struct/child_obj.h"
#include "struct/sprite_bits1_f.h"
#include "struct/char_obj.h"
#include "struct/cam_target.h"
#include "structs.h"
#include "ram_routines.h"
#include "minigame/jump_rope.h"
#include "minigame/slot_puzzle.h"
#include "minigame/stack_game.h"
#include "scene/digit_counter.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/scene_setup.h"
#include "scene/sprite_nodes.h"
#include "scene/transition_states.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "actor/leaper.h"
#include "actor/light_chaser.h"
#include "scene/transition_scene.h"
#include "effect/effect_scene.h"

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

extern u8 gGameMode;

extern u8 *gUnk_03000FC0;
struct TileObj;
void obj_free_tiles(struct TileObj *obj, u32 flags);
extern const u8 gSceneTable08cdde80[];
extern u16 gUnk_02000004;
extern u8 *gUnk_03001014;
extern const u8 gHeapTagSceneKind0[];
extern const u8 gHeapTagSceneKind1[];
extern const u8 gHeapTagSceneKind2[];
extern const u8 gHeapTagSceneKind3[];
extern const u8 gHeapTagSceneKind4[];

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
        obj_scene_init(state, 8, (u8 *)gHeapTagSceneKind1);
        break;
    case 2:
        init_obj_09a8(0, 0, 0, 0);
        state = heap_alloc2(0x70, 0, gHeapTagSceneKind2, 0);
        scene_init_kind2(state, 8, gHeapTagSceneKind2);
        break;
    case 3:
        init_obj_09a8(0, 0, 0, 0);
        state = heap_alloc2(0x54, 0, gHeapTagSceneKind3, 0);
        scene_build_hud(state, 8, (u8 *)gHeapTagSceneKind3);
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

extern u16 gUnk_02000052; /* BLDALPHA shadow: EVB << 8 | EVA */

/* Obj.flags of an iris: base (the radius scale) is growing towards value (obj_set_value_steps) */
#define IRIS_FLAG_GROWING 4

/* Moves the iris's centre 4 pixels a frame with the held D-pad, and while flags 1 and 8 are set
 * grows its radius scale (base) towards value, or shrinks it by 0x20 down to 0, and sets the
 * blend's EVB from it (EVA 8). */
void cam_update(struct Obj *cam, u32 mode)
{
    struct Sys *sys = &gSys;
    s32 evb;

    if (sys->keys[0].held & DPAD_RIGHT)
        cam->x += 0x400;
    if (sys->keys[0].held & DPAD_LEFT)
        cam->x -= 0x400;
    if (sys->keys[0].held & DPAD_DOWN)
        cam->y += 0x400;
    if (sys->keys[0].held & DPAD_UP)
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
struct ObjPos *obj_ofs_addr(struct Obj *obj)
{
    return (struct ObjPos *)&obj->x;
}

/* Nudges the object 4 pixels (0x400 in 24.8 fixed point) a frame while the d-pad is held in the system's raw
 * key state (gSys + 0x28): right and left move x, down and up move y. */
void obj_apply_flag_offsets(struct Obj *obj)
{
    struct Sys *sys = &gSys;

    if (sys->keys[0].held & 0x10)
        obj->x += 0x400;
    if (sys->keys[0].held & 0x20)
        obj->x -= 0x400;
    if (sys->keys[0].held & 0x80)
        obj->y += 0x400;
    if (sys->keys[0].held & 0x40)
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

extern struct GameState *gGamePtr;
/* Saves the minigame's results in script vars: the level reached in 0x1CD9 (6 in modes above 5)
 * and the score (the digits object mainObj) in 0x1CDA. A level or score above the records
 * read at setup (levelRecord / scoreRecord) becomes the new record in 0x1CDF / 0x1CE0. Game var
 * 0x1C gets the current level (sceneState). */
void sync_script_vars(void)
{
    u16 level;

    if (((s32)((u32)gGameMode << 27) >> 27) > 5)
    {
        write_var(0x1CD9, 6);
    }
    else
    {
        write_var(0x1CD9, gGamePtr->sceneState);
    }
    level = read_var(0x1CD9);
    if (level > gGamePtr->levelRecord)
    {
        write_var(0x1CDF, level);
    }
    write_var(0x1CDA, obj_get_value(gGamePtr->mainObj));
    if ((s16)obj_get_value(gGamePtr->mainObj) > gGamePtr->scoreRecord)
    {
        write_var(0x1CE0, obj_get_value(gGamePtr->mainObj));
    }
    game_var_write(0x1C, gGamePtr->sceneState);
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
    if ((gGamePtr->flags & 4) == 0)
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


extern const struct SceneStateEntry gSceneStateTable_083CCAC0[];

extern u16 gUnk_02000050;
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
    task_insert((struct ListNode *)scene, kind, (u8 *)table);
    scene->sceneTable = (void *)gSceneTable08cdde80;
    obj_clear_tile_ptrs((struct TileObj *)scene->bg0);
    obj_clear_tile_ptrs((struct TileObj *)scene->bg1);
    obj_clear_tile_ptrs((struct TileObj *)scene->bg2);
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

        task_insert(task, 8, (u8 *)gHeapTagSceneTask);
        *(u32 *)((u8 *)task + 0x18) = (u32)gSceneDisplayClass;
        *slot = task;
        *(void **)((u8 *)task + 0x14) = scene;
    }
    gGamePtr = (struct GameState *)scene;
    {
        vu16 *reg;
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
    unpacked = heap_alloc(read_varlen_plus1((u8 *)packedGfx), 1, gHeapTagSceneUnpack, 0);
    gUnk_03000C84(packedGfx, unpacked);
    cpu_fast_set(unpacked, (void *)0x06000000, 0x2000);
    if (unpacked != 0)
        heap_free_a(unpacked);

    if (gSys.linkMode == 1)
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
    gSys.bgPalDirty |= 0x7FFF;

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
    gSys.oamSwap = 1;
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
    scene_release_objects((struct GameState *)state);
    if (state->gameTask != NULL)
    {
        task_remove(state->gameTask, 3);
    }
    dma_cancel_request((u32)(gUnk_03001014 + 4));
    if (state->iris != NULL)
    {
        obj_destroy_iris((struct Obj *)state->iris, 3);
    }
    heap_free(gUnk_03001014);
    gSys.bgPalDirty = 0xFFFF;
    flagsByte = *(u8 *)(((u8 *)&gSys) + 0x888);
    mask = ~0x20;
    mask &= flagsByte;
    *(u8 *)(((u8 *)&gSys) + 0x888) = mask;
    set_flags_2_3((u8 *)state->x14);
    obj_run_callbacks();
    *(u16 *)0x02000000 = DISPCNT_OBJ_1D_MAP;
    obj_free_tiles((struct TileObj *)((u8 *)state + 0x1064), 2);
    obj_free_tiles((struct TileObj *)((u8 *)state + 0x840), 2);
    obj_free_tiles((struct TileObj *)((u8 *)state + 0x1C), 2);
    task_remove((struct ListNode *)state, task);
}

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
    obj_setup_tiles((struct TileRing *)bg0Tiles, gSceneStateTable_083CCAC0[scene->stateIndex].tilesA,
                    ((s32)((u32)gSceneStateTable_083CCAC0[scene->stateIndex].unk18 << 21)) >> 16,
                    0x20, 0, 0, 0x0600B800, gSceneStateTable_083CCAC0[scene->stateIndex].extraA);
    obj_setup_tiles((struct TileRing *)scene->bg1, gSceneStateTable_083CCAC0[scene->stateIndex].tilesB,
                    ((s32)((u32)gSceneStateTable_083CCAC0[scene->stateIndex].unk18 << 21)) >> 16,
                    0x20, 0, 0, 0x0600E800, gSceneStateTable_083CCAC0[scene->stateIndex].extraB);

    dst = (void **)&scene->timer;
    *dst = obj_init_timer(heap_alloc2(0x20, 1, gHeapTagTimer, 0));
    dst = (void **)&scene->bounds;
    *dst = obj_clear_bounds(heap_alloc2(0x18, 1, gHeapTagBounds, 0));
    dst = (void **)&scene->digits;
    *dst = obj_create_digits(heap_alloc2(0x38, 1, gHeapTagDigits, 0));
    if (((s32)((u32)gGameMode << 27) >> 27) > 5)
        obj_set_value((struct TransObj *)scene->digits, scene->unk1F2C);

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
        obj_setup_tiles((struct TileRing *)scene->bg2, gSceneStateTable_083CCAC0[scene->stateIndex].tilemap,
                        0x60, 0x20, 0, 0, 0x0600E000, 0);
    }

    if (gGameMode & 0x20)
        scene->flags |= 2;

    objDef = gSceneStateTable_083CCAC0[scene->stateIndex].objs;
    objIndex = 0;
    while (objIndex <= 0xFF && *(u32 *)objDef != 0)
    {
        scene->objs[objIndex] = obj_create(scene, (struct PlacementRecord *)objDef);
        objDef += 0x10;
        objIndex++;
    }
    for (; objIndex <= 0xFF; objIndex++)
        scene->objs[objIndex] = 0;

    scene->obj1C98 = scene->objs[0];
    scene->obj1C9C = scene->objs[1];
}

/* Per-scanline horizontal scroll of the heat-wave effect (gUnk_03001014). */
struct WaveRows
{
    s16 start; /* first wavy scanline */
    u8 filler2[0x394 - 2];
    s16 rows[0xE4];
    u16 phase;
};

struct ListHead
{
    u8 filler0[0x3C];
    u32 head3C;
};

/* a position in 24.8 fixed point */
struct Vec2
{
    s32 x;
    s32 y;
};

struct ModeTable
{
    u8 filler0[0x30];
    s16 off30;
    u8 filler32[0x34 - 0x32];
    void (*fn34)(void *);
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*fn3C)(void *);
};

/* An object's placement record in a map's object list; kind picks its class (obj_create). */
struct PlacementRecord
{
    u8 filler0[0xC];
    u8 kind;
};

struct CreateTable
{
    u8 filler0[0x10];
    s16 off10;
    u8 filler12[0x14 - 0x12];
    void (*fn14)(void *obj, u32 a, u32 b, u32 c, u32 d);
};

struct CreateObj
{
    u8 filler0[0x30];
    struct CreateTable *table;
};

extern const u8 gHeapTagObjKind0[];
extern const u8 gHeapTagObjKind1[];
extern const u8 gHeapTagObjKind2[];
extern const u8 gHeapTagObjKind4[];
extern const u8 gHeapTagObjKind5[];
extern const u8 gHeapTagObjKind6[];
extern const u8 gHeapTagObjKind7[];
extern const u8 gHeapTagObjKind8[];
extern const u8 gHeapTagObjKind9[];
extern const u8 gHeapTagObjE140[];
extern const u8 gHeapTagObjE100[];
extern const u8 gHeapTagObjE0c0[];
extern const u8 gHeapTagObjE080[];
extern const u8 gHeapTagObjE040[];
extern const u8 gHeapTagObjE000[];
extern const u8 gHeapTagObjDfc0[];
extern const u8 gHeapTagObjDf80[];

struct StepSub
{
    u8 filler0[0x12];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

/* A field object that drops when a hero comes near and lands on the ground
   (obj_mode_step). Positions are 24.8 fixed point; the u16 speeds are read as s16. */
struct DropObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 vx;
    u8 filler16[0x18 - 0x16];
    u16 vy;
    u8 filler1A[0x1C - 0x1A];
    u16 accelX;
    u8 filler1E[0x20 - 0x1E];
    u16 accelY;
    u8 filler22[0x24 - 0x22];
    u8 state; /* DROP_STATE_* */
    u8 filler25[0x2D - 0x25];
    u8 landedBits; /* goes into the sprite's three 2-bit fields at 0x1F on landing */
    u8 filler2E[0x30 - 0x2E];
    struct ModeTable *table;
    u8 filler34[0x36 - 0x34];
    u16 timer;
    s32 groundY; /* ground height under x, refreshed every frame */
    u8 filler3C[0x40 - 0x3C];
    struct StepSub *sub;
};

enum
{
    DROP_STATE_IDLE,    /* not armed */
    DROP_STATE_ARMED,   /* waits for hero A to come within 0x82 px */
    DROP_STATE_SHAKING, /* shakes for 15 frames, then falls */
    DROP_STATE_LANDED,  /* landed: 20 frames before it settles */
    DROP_STATE_DONE,
};

/* A hero of the scene (gGamePtr->charA / charB) as its message handler sees it. */
struct HeroSprite
{
    u8 filler0[0xC];
    u16 rotation; /* high byte: angle 0-255 */
    u8 filler0E[0x12 - 0x0E];
    u8 low : 5;
    u8 bit5 : 1; /* hidden */
    u8 high : 2;
};

struct HeroObj
{
    struct HeroSprite *baseSprite;
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 unk14;
    u8 filler16[0x18 - 0x16];
    u16 vy;
    u8 filler1A[0x1C - 0x1A];
    u16 unk1C;
    u8 filler1E[0x20 - 0x1E];
    u16 unk20;
    u8 filler22[0x24 - 0x22];
    u8 state;
    u8 heroId; /* 0 or 1: picks the hurt sprite kind */
    u8 filler26[0x30 - 0x26];
    struct ModeTable *table;
    u8 filler34[0x36 - 0x34];
    u16 flags; /* CHAR_FLAG_* */
    u16 hurtTimer;
    u8 filler3A[0x3C - 0x3A];
    void *child; /* an object with a class table at 0x30 */
    u8 filler40[0x42 - 0x40];
    u8 savedSpriteByte21;
    u8 filler43;
    s32 floorY;
};

/* The class table of a hero's child object as obj_tick_state calls it. */
struct ChildTable
{
    u8 filler0[8];
    s16 off8;
    u8 filler0A[0xC - 0xA];
    void (*release)(void *obj, u32 mode);
    s16 off10;
    u8 filler12[0x14 - 0x12];
    u32 (*update)(void *obj, void *ctx, s16 speed, u32 arg3, u32 msg);
    s16 off18;
    u8 filler1A[0x1C - 0x1A];
    void (*idle)(void *obj, u32 arg3);
};

#define CHAR_FLAG_HURT 1
#define CHAR_FLAG_JUMP_HELD 0x100 /* the jump key is down: a hero on the ground jumps */

#define KEY_A 1
#define KEY_B 2

/* HeroObj.state values that obj_tick_state switches on */
enum HeroState
{
    HERO_STATE_GROUND = 2, /* on the floor: follows the slope, waits for a jump */
    HERO_STATE_AIR = 3,    /* jumping or falling until it reaches the floor */
    HERO_STATE_SLOPE = 4,  /* landed on a slope too steep to stand on: slides */
};

/* A C++ (GCC 2) vtable: entry 1 is the destructor; off8 is the `this` adjustment it needs. */
struct ReleaseTable
{
    u8 filler0[8];
    s16 off8;
    u8 filler0A[0xC - 0xA];
    void (*release)(void *obj, u32 mode); /* mode 3: destroy and free */
};

struct ReleaseObj
{
    u8 filler0[0x30];
    struct ReleaseTable *table; /* vtable */
};


// Destroys and frees everything the scene holds: its 256 objects (through each one's virtual
// destructor), the main object, the objects at 0x1CA0/0x1CA4, the window, and the three tile buffers.
// Mode 3 asks each destructor to free the memory as well.
void scene_release_objects(struct GameState *state)
{
    s32 i;
    struct ReleaseObj *obj;
    struct ReleaseTable *vtable;

    for (i = 0; i < 0x100; i++)
    {
        obj = state->objects[i];
        if (obj != 0)
        {
            vtable = obj->table;
            vtable->release((u8 *)obj + vtable->off8, 3);
        }
        state->objects[i] = 0;
    }
    if (state->mainObj != 0)
    {
        obj_release_all(state->mainObj, 3);
        state->mainObj = 0;
    }
    if (state->unk1CA0 != 0)
    {
        obj_release_child(state->unk1CA0, 3);
        state->unk1CA0 = 0;
    }
    if (state->unk1CA4 != 0)
    {
        obj_release_two_children(state->unk1CA4, 3);
        state->unk1CA4 = 0;
    }
    if (state->window != 0)
    {
        window_destroy(state->window, 3);
        state->window = 0;
    }
    obj_free_tile_bufs((struct TileObj *)state->tileBufs[0]);
    obj_free_tile_bufs((struct TileObj *)state->tileBufs[1]);
    obj_free_tile_bufs((struct TileObj *)state->tileBufs[2]);
}

/* One of the scene's objects as transition_scene_update drives it. */
struct SceneObj
{
    u8 filler0[4];
    s32 x;
    u8 filler08[0x25 - 0x08];
    u8 kind; /* PlacementRecord.kind */
    u8 unk26;
    u8 filler27[0x2E - 0x27];
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    struct ChildTable *table;
    s16 unk34;
};

u32 mt19937_next(void);

s32 transition_scene_update(struct GameState *game)
{
    s32 result;
    struct Vec2 cam;
    s32 i;
    s32 j;

    result = 0;
    game_countdown_1f2a((struct GameState *)game);
    cam = *(struct Vec2 *)&game->camX;
    if (!(game->flags & 0x10))
    {
        s32 dx = game->charA->x - game->charB->x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                game->charB->unk14 += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                game->charB->unk14 -= mt19937_next() % 3;
        }
    }
    game_clamp_camera(game);
    {
        struct CharObj **hero = &game->charA;

        if ((*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
            result = 3;
        game_update_camera(game);
        obj_update_view_pos((struct SceneObj *)(*hero), (struct TileObj *)game->tileBufs[0]);
    }
    {
        struct CharObj **hero = &game->charB;

        if ((*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0))
            result = 3;
        obj_update_view_pos((struct SceneObj *)(*hero), (struct TileObj *)game->tileBufs[1]);
    }

    for (i = 2; i < 0x100; i++)
    {
        struct SceneObj *obj = game->objects[i];
        s32 visible;
        u8 *flags;

        if (obj == NULL)
            continue;
        if (obj->x >= game->camX - 0x2000 && obj->x <= game->camX + 0x11000)
            visible = 1;
        else
            visible = 0;
        if (visible)
        {
            union { u8 v; } __attribute__((packed)) cur;
            u8 bit;
            register u32 one asm("r0");
            s32 on;

            cur.v = obj->flags2E;
            bit = 1;
            one = 1;
            on = (u8)one & cur.v;
            flags = &obj->flags2E;
            if (!on)
            {
                *flags = bit | *flags;
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, (u32)&game->camX, 3);
            }
        }
        else
        {
            s32 on = obj->flags2E & 1;

            flags = &obj->flags2E;
            if (on)
            {
                *flags &= 0xFE;
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, (u32)&game->camX, 4);
            }
        }

        switch (obj->kind)
        {
        case 2:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            break;
        case 4:
            if (obj->unk26 == 1)
                obj->unk34 = (game->camX - cam.x) * 3;
            else
                obj->unk34 = (game->camX - cam.x) * 3 / 2;
            obj->table->update((u8 *)obj + obj->table->off10, 0, 0, (u32)&game->camX, 0);
            break;
        case 5:
            if (*flags & 1)
            {
                struct CharObj **hero = &game->charA;

                if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)(*hero)) && !(game->flags & 0x10))
                {
                    game_set_1f28((struct GameState *)game, 0x46);
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                }
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            }
            break;
        case 6:
            if (*flags & 1)
            {
                struct CharObj **hero = &game->charB;

                if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)(*hero)) && !(game->flags & 0x10))
                {
                    game_set_1f28((struct GameState *)game, 0x46);
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 5);
                }
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);
            }
            break;
        case 7:
            if (*flags & 1)
            {
                if (hitboxes_overlap(game->objects[i], (struct Obj *)game->charA))
                    game->charA->table->update((u8 *)game->charA + game->charA->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
                {
                    struct ReleaseObj *dead = game->objects[i];

                    if (dead != NULL)
                        dead->table->release((u8 *)dead + dead->table->off8, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case 9:
            if (*flags & 1)
            {
                if (hitboxes_overlap(game->objects[i], (struct Obj *)game->charA))
                    game->charA->table->update((u8 *)game->charA + game->charA->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
                {
                    struct ReleaseObj *dead = game->objects[i];

                    if (dead != NULL)
                        dead->table->release((u8 *)dead + dead->table->off8, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case 8:
        case 16:
            if (*flags & 1)
            {
                if (obj->unk26 == 1)
                {
                    u32 r = obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);

                    if (r == 1)
                    {
                        struct ReleaseObj *dead = game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                    else if (r == 2)
                    {
                        result = 3;
                    }
                }
                else
                {
                    u32 r = obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);

                    if (r == 1)
                    {
                        struct ReleaseObj *dead = game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                    else if (r == 2)
                    {
                        result = 3;
                    }
                }
            }
            break;
        case 12:
            if (*flags & 1)
            {
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
                {
                    if (gGamePtr->flags & 0x20)
                    {
                        s16 value = obj_get_value(gGamePtr->mainObj);

                        if (value >= gSceneStateTable_083CCAC0[gGamePtr->sceneState].unk1A)
                            result = 1;
                        else
                            result = 3;
                    }
                    else
                    {
                        s16 value = obj_get_value(gGamePtr->mainObj);

                        if (value >= gSceneStateTable_083CCAC0[gGamePtr->sceneState].unk1A)
                            result = 2;
                        else
                            result = 3;
                    }
                    obj_clear_field20(gGamePtr->mainObj);
                }
            }
            break;
        case 13:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);
            break;
        case 14:
            if (*flags & 1)
            {
                struct CharObj **hero = &game->charA;

                if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)(*hero)))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            }
            break;
        case 15:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            break;
        case 17:
        {
            u32 hit = hitboxes_overlap((struct Obj *)obj, (struct Obj *)game->charA);

            if (hit)
            {
                struct ReleaseObj *dead;

                set_slot_value(0x49, -1);
                obj_set_value_steps((struct Obj *)game->camTarget, 0x10000);
                dead = game->objects[i];
                if (dead != NULL)
                    dead->table->release((u8 *)dead + dead->table->off8, 3);
                game->objects[i] = NULL;
            }
            else
            {
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, hit);
            }
            break;
        }
        case 18:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);
            break;
        case 19:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            break;
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct ChildObj *o = game->objects[j];

        if (o != NULL)
            o->table->idle((u8 *)o + o->table->off18, (u32)&game->camX);
    }
    obj_shake_or_countdown(game->mainObj);
    if (result == 1)
        return 1;
    if (result == 2)
        return 2;
    if (result == 3)
        return 3;
    return 0;
}

/* While the scene's flag 8 is set, lets the player steer the spotlight (camTarget, an iris
 * window) with the d-pad, and while hero A isn't hurt turns the hero towards it: sprite kind 0
 * when the light is more than 10 px to the right, 4 above 4 px, 5 down to -4 px, else 6.
 * Then draws the light around hero A's position on screen (relative to the camera). */
void game_update_camera(struct GameState *game)
{
    struct Vec2 heroPos;
    s32 *screenPos;
    s32 lightX;

    if (game->flags & 8)
    {
        cam_update((struct Obj *)game->camTarget, 1);
        if (((game->charA->flags ^ CHAR_FLAG_HURT) & CHAR_FLAG_HURT) != 0)
        {
            lightX = game->camTarget->ofsX >> 8;
            if (lightX > 10)
            {
                obj_set_sprite_kind((struct TransObj *)game->charA, 0);
            }
            else if (lightX > 4)
            {
                obj_set_sprite_kind((struct TransObj *)game->charA, 4);
            }
            else if (lightX > -5)
            {
                obj_set_sprite_kind((struct TransObj *)game->charA, 5);
            }
            else
            {
                obj_set_sprite_kind((struct TransObj *)game->charA, 6);
            }
        }
    }

    heroPos = *(struct Vec2 *)&game->charA->x;
    screenPos = &heroPos.x;
    screenPos[0] -= game->camX;
    screenPos[1] -= game->camY;
    obj_place_on_screen((struct Obj *)game->camTarget, (struct CamXY *)screenPos);
}

/* Centres the camera between the two characters (camX in 1/256 px, with 0x7800 offset), clamped to
 * the scene's width (from gSceneStateTable_083CCAC0) and to the vertical range 0..0x6000. */
void game_clamp_camera(struct GameState *game)
{
    s32 dx;
    s32 cam;
    s32 *cam_p;
    s32 limit;
    s32 cam_y;

    dx = game->charA->x - game->charB->x;
    cam_p = &game->camX;
    cam = game->charB->x + dx / 2 - 0x7800;
    *cam_p = cam;
    if (cam < 0)
    {
        *cam_p = 0;
    }
    else
    {
        s32 hi = cam >> 8;

        limit = gSceneStateTable_083CCAC0[game->sceneState].unk18 - 1;
        if (hi >= (limit << 8))
        {
            *cam_p = limit << 16;
        }
    }

    cam_y = game->camY;
    if (cam_y < 0)
    {
        game->camY = 0;
    }
    else if ((cam_y >> 8) > 0x5F)
    {
        game->camY = 0x6000;
    }
}

/* Creates the field object a placement record describes: allocates an object of the size its
   kind needs (record->kind picks the class and the heap tag) and runs that class's constructor
   on it. Kinds 0 and 1 share one class and also get their class's slot-0x10 message right away;
   kind 4 sets up its sprites. Kinds 3, 10 and unknown kinds create nothing and return NULL. */
void *obj_create(void *unused, struct PlacementRecord *record)
{
    void *obj;
    const void *heapTag;
    struct CreateTable *klass;

    switch (record->kind)
    {
    case 0:
        heapTag = gHeapTagObjKind0;
        goto generic;
    case 1:
        heapTag = gHeapTagObjKind1;
    generic:
        obj = obj_create_e3c0(heap_alloc2(0x48, 1, heapTag, 0), record, 0);
        klass = ((struct CreateObj *)obj)->table;
        klass->fn14((u8 *)obj + klass->off10, 0, 0, 0, 1);
        return obj;
    case 2:
        obj = obj_init_e380(heap_alloc2(0x44, 1, gHeapTagObjKind2, 0), (u32)record, 0);
        return obj;
    case 4:
        obj = set_class_e300_ex(heap_alloc2(0x40, 1, gHeapTagObjKind4, 0), (u32)record, 0);
        transition_states_obj_setup_sprites(obj);
        return obj;
    case 5:
        obj = obj_create_e2c0(heap_alloc2(0x44, 1, gHeapTagObjKind5, 0), record, 0);
        return obj;
    case 6:
        obj = obj_create_e280(heap_alloc2(0x44, 1, gHeapTagObjKind6, 0), record, 0);
        return obj;
    case 7:
        obj = obj_create_e240_random(heap_alloc2(0x3C, 1, gHeapTagObjKind7, 0), (u32)record, 0);
        return obj;
    case 9:
        obj = obj_create_e200(heap_alloc2(0x3C, 1, gHeapTagObjKind9, 0), (u32)record, 0);
        return obj;
    case 8:
        obj = set_class_e1c0_ex(heap_alloc2(0x38, 1, gHeapTagObjKind8, 0), (u32)record, 0);
        return obj;
    case 16:
        /* shares kind 8's heap tag */
        obj = set_class_e180_ex(heap_alloc2(0x38, 1, gHeapTagObjKind8, 0), (u32)record, 0);
        return obj;
    case 11:
        obj = set_class_e140_ex(heap_alloc2(0x38, 1, gHeapTagObjE140, 0), (u32)record, 0);
        return obj;
    case 12:
        obj = obj_init_e100(heap_alloc2(0x3C, 1, gHeapTagObjE100, 0), (u32)record, 0);
        return obj;
    case 13:
        obj = set_class_e0c0_ex(heap_alloc2(0x38, 1, gHeapTagObjE0c0, 0), (u32)record, 0);
        return obj;
    case 14:
        obj = obj_init_e080(heap_alloc2(0x40, 1, gHeapTagObjE080, 0), (u32)record, 0);
        return obj;
    case 17:
        obj = set_class_e000_ex(heap_alloc2(0x40, 1, gHeapTagObjE000, 0), (u32)record, 0);
        return obj;
    case 15:
        obj = set_class_e040_ex(heap_alloc2(0x3C, 1, gHeapTagObjE040, 0), (u32)record, 0);
        return obj;
    case 18:
        obj = set_class_dfc0_ex(heap_alloc2(0x38, 1, gHeapTagObjDfc0, 0), (u32)record, 0);
        return obj;
    case 19:
        obj = set_class_df80_ex(heap_alloc2(0x3C, 1, gHeapTagObjDf80, 0), (u32)record, 0);
        return obj;
    case 3:
    case 10:
    default:
        return NULL;
    }
}

/* Turns the two characters (charA, charB) on or off. On: the game flags lose bits 0x9 and gain
 * 0x10, and both characters' offsets are cleared. Off: the bits swap back and both characters'
 * offsets are set. */
void game_set_chars_active(struct GameState *game, u32 active)
{
    u16 clearMask = 0xFFEF;
    u16 setMask = 9;
    if (active != 0)
    {
        game->flags = (game->flags & 0xFFF6) | 0x10;
        obj_clear_offset_14((struct SceneObj *)game->charA);
        obj_clear_offset_14((struct SceneObj *)game->charB);
    }
    else
    {
        game->flags = (game->flags | setMask) & clearMask;
        obj_set_char_offset((struct SceneObj *)game->charA);
        obj_set_char_offset((struct SceneObj *)game->charB);
    }
}

extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];
extern u16 gUnk_02000010;
extern u16 gUnk_02000012;
extern u16 gUnk_02000014;
extern u16 gUnk_02000018;
/* the heat-wave view of the scanline buffer */
#define WAVE_ROWS ((struct WaveRows *)gUnk_03001014)
extern u8 *gMemRoutines;
extern s16 gSineTable[];
extern s16 gCosineTable[];
/* Per-frame screen update of the scene: refreshes the object lists and the OAM, scrolls the background
   tile rings to the camera (BG1, BG3, and BG3 at quarter speed when flag 4 is set), writes the BG scroll
   registers, and builds the wave table for the horizontal wobble when the game has a wave amplitude. */
void scene_update_screen(void *node)
{
    struct GameState *game = *(struct GameState **)((u8 *)node + 0x14);
    struct Sys *base;
    u32 *oamSlot;
    u32 oam;
    vu16 *dst;
    vu16 *bg2;
    s32 x;
    s32 y;
    s32 wave_amp;
    s32 scroll_x;
    u16 phase;
    s32 row;

    update_obj_list();
    obj_list_pass_0a8c();
    base = &gSys;
    oamSlot = (u32 *)&base->oamCur;
    oam = *oamSlot;
    ((void (*)(u32, u32))gUnk_03000D48)(((struct ListHead *)gUnk_0203FFB8)->head3C,
        ((struct ListHead *)gUnk_0203FFB8)->head3C + 0xA14);
    oam = ((u32 (*)(u32, u32))gUnk_03000D4C)(((struct ListHead *)gUnk_0203FFB8)->head3C, oam);
    *oamSlot = oam;

    obj_scroll_tile_ring((struct TileRing *)game->tileBufs[0], (game->bg1OffsetX + *(vs32 *)&game->camX) >> 8,
                         (game->bg1OffsetY + *(vs32 *)&game->camY) >> 8);
    obj_scroll_tile_ring((struct TileRing *)game->tileBufs[1], (game->bg3OffsetX + *(vs32 *)&game->camX) >> 8,
                         (game->bg3OffsetY + *(vs32 *)&game->camY) >> 8);
    if (game->flags & 4)
    {
        obj_scroll_tile_ring((struct TileRing *)game->tileBufs[2], (game->bg3OffsetX + *(vs32 *)&game->camX) / 4 >> 8,
                             (game->bg3OffsetY + *(vs32 *)&game->camY) / 4 >> 8);
        x = (game->bg3OffsetX + *(vs32 *)&game->camX) / 4 >> 8;
        gUnk_02000010 = x;
        y = (game->bg3OffsetY + *(vs32 *)&game->camY) / 4 >> 8;
        gUnk_02000012 = y;
    }

    dst = &gUnk_02000014;
    *dst++ = (game->bg1OffsetX + *(vs32 *)&game->camX) >> 8;
    *dst = (game->bg1OffsetY + *(vs32 *)&game->camY) >> 8;
    bg2 = &gUnk_02000018;
    *bg2++ = 0;
    *bg2 = 0;
    dst += 3;
    *dst++ = (game->bg3OffsetX + *(vs32 *)&game->camX) >> 8;
    *dst = (game->bg3OffsetY + *(vs32 *)&game->camY) >> 8;

    wave_amp = game->waveAmp;
    scroll_x = game->camX >> 8;
    if (wave_amp != 0)
    {
        WAVE_ROWS->phase += 4;
        phase = WAVE_ROWS->phase;
        WAVE_ROWS->start = ((gSineTable[(phase >> 1) & 0xFF] / 0x40) * 2 + (wave_amp << 8)) >> 8;
        ((void (*)(u32, s32, u32))gMemRoutines)(0, WAVE_ROWS->start, 0x1C8);
        for (row = WAVE_ROWS->start; row < 0xA0; row++)
        {
            WAVE_ROWS->rows[row] = scroll_x + (gCosineTable[phase & 0xFF] / 0x40 >> 7);
            phase += 4;
        }
    }
}

// Message handler of a scene hero. Message 1 calls the class's slot-0x34 method, 2 is ignored.
// Message 5 hurts the hero unless it is already hurt: it sets the hurt flag for 100 frames,
// keeps sprite byte 0x21, shows the hurt sprite (kind 0x28 or 0x29 by hero) and takes 3 off
// the scene's counter (obj_add_value). 12 starts a jump (vy = -1000, state 2), 13 sets state 8.
// Anything else goes to the base handler, obj_tick_state.
u32 obj_mode_switch(struct HeroObj *hero, void *ctx, u16 speed, u32 arg3, u8 msg)
{
  int notHurt;
  switch (msg)
  {
    case 1:
    {
      struct ModeTable *table = hero->table;
      table->fn34(((u8 *) hero) + table->off30);
      break;
    }

    case 2:
      break;

    case 5:
    {
      void *sprite;
      u16 hurtFlag;
      notHurt = hero->flags ^ CHAR_FLAG_HURT;
      if ((((long) ((u16) notHurt)) & CHAR_FLAG_HURT) != 0)
      {
        hurtFlag = CHAR_FLAG_HURT;
        hero->flags = hero->flags | hurtFlag;
        hero->hurtTimer = 100;
        sprite = obj_get_sprite((struct TransObj *)hero);
        hero->savedSpriteByte21 = ((u8 *) sprite)[0x21];
        if (hero->heroId == 0)
        {
          obj_set_sprite_kind((struct TransObj *)hero, 0x28);
        }
        else
        {
          obj_set_sprite_kind((struct TransObj *)hero, 0x29);
        }
        obj_add_value(gGamePtr->mainObj, -3);
      }
      break;
    }

    case 13:
      hero->state = 8;
      break;

    case 12:
      hero->vy = -1000;
      hero->state = 2;
      break;

    default:
      return obj_tick_state(hero, ctx, speed, arg3);

  }

  return 0;
}

// Per-frame update of a scene hero's body: it jumps when the jump key is down and it stands on the
// floor, falls back to the floor, slides down a slope too steep to stand on, and flashes while hurt.
// It moves the hero by its speed and ticks the child object the hero carries.
u32 obj_tick_state(struct HeroObj *hero, void *view, s16 speed, u32 childArg)
{
    s32 angle;
    s32 timer;

    switch (hero->state)
    {
    case 0:
    case 9:
        break;
    case HERO_STATE_GROUND:
        if (gGamePtr->flags & 1)
        {
            if (hero->heroId == 0)
            {
                if (!(hero->flags & 4))
                {
                    if (gSys.keys[0].pressed & KEY_A)
                        hero->flags |= CHAR_FLAG_JUMP_HELD;
                    else
                        hero->flags &= ~CHAR_FLAG_JUMP_HELD;
                }
            }
            else if (hero->heroId == 1)
            {
                if (!(hero->flags & 4))
                {
                    if (gSys.keys[0].pressed & KEY_B)
                        hero->flags |= CHAR_FLAG_JUMP_HELD;
                    else
                        hero->flags &= ~CHAR_FLAG_JUMP_HELD;
                }
            }
        }
        if (hero->flags & CHAR_FLAG_JUMP_HELD)
        {
            set_slot_value(0x69, -1);
            hero->vy = -gGamePtr->jumpSpeed;
            hero->state = HERO_STATE_AIR;
        }
        else
        {
            hero->y = hero->floorY;
            hero->vy = 0;
            if (hero->heroId == 0)
                angle = -view_angle(view, hero->x - 0x800, hero->x + 0x800);
            else if (hero->heroId == 1)
                angle = -view_angle(view, hero->x - 0x400, hero->x + 0x400);
            ((struct HeroSprite *)obj_get_sprite((struct TransObj *)hero))->rotation = angle << 8;
        }
        break;
    case HERO_STATE_AIR:
        if (hero->y >= hero->floorY)
        {
            s32 slope;

            hero->flags &= ~CHAR_FLAG_JUMP_HELD;
            if (hero->heroId == 0)
                obj_set_vy_if_free((struct Obj *)gGamePtr->camTarget, (s16)hero->vy);
            slope = view_angle(view, hero->x - 0x800, hero->x + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
            {
                hero->state = HERO_STATE_GROUND;
            }
            else
            {
                hero->unk14 = 0;
                hero->state = HERO_STATE_SLOPE;
            }
        }
        break;
    case HERO_STATE_SLOPE:
        if ((hero->y >> 8) > 0xFF)
        {
            hero->state = 5;
            hero->vy = 0;
        }
        hero->unk14 = 0;
        hero->unk1C = 0;
        hero->unk20 = 0;
        ((struct HeroSprite *)obj_get_sprite((struct TransObj *)hero))->rotation = hero->baseSprite->rotation - 0x100;
        break;
    case 5:
        hero->state = 6;
        break;
    case 8:
    {
        s32 floorY;

        ((struct HeroSprite *)obj_get_sprite((struct TransObj *)hero))->rotation = 0;
        hero->unk14 = 0;
        floorY = hero->floorY;
        if (hero->y > floorY)
        {
            hero->y = floorY;
            hero->vy = 0;
        }
        break;
    }
    }
    obj_step_by_speed((struct SceneObj *)hero, (u32)view, speed);
    if (obj_get_sprite((struct TransObj *)hero) != (struct SpriteObj *)0 && (hero->flags & CHAR_FLAG_HURT))
    {
        if (hero->child != 0)
        {
            struct ChildTable *childTable = ((struct ChildObj *)hero->child)->table;

            if (childTable->update((u8 *)hero->child + childTable->off10, view, speed, childArg, 0) != 0)
            {
                if (hero->child != 0)
                {
                    struct ChildTable *table = ((struct ChildObj *)hero->child)->table;

                    table->release((u8 *)hero->child + table->off8, 3);
                }
                hero->child = 0;
            }
            else
            {
                struct ChildTable *table = ((struct ChildObj *)hero->child)->table;

                table->idle((u8 *)hero->child + table->off18, childArg);
            }
        }
        timer = (s16)--hero->hurtTimer;
        if (timer < 0)
        {
            hero->flags &= ~CHAR_FLAG_HURT;
            ((struct HeroSprite *)obj_get_sprite((struct TransObj *)hero))->bit5 = 0;
        }
        else if (timer <= 0x45)
        {
            obj_set_sprite_kind((struct TransObj *)hero, hero->savedSpriteByte21);
            if (hero->hurtTimer & 8)
                ((struct HeroSprite *)obj_get_sprite((struct TransObj *)hero))->bit5 = 0;
            else
                ((struct HeroSprite *)obj_get_sprite((struct TransObj *)hero))->bit5 = 1;
        }
    }
    return 0;
}

/* Handler of a dropping object. Message 3 arms it (table slot 0x34), message 4 disarms it
   (slot 0x3C) and sets sub->bit5; anything else but 1 and 2 is a frame update: armed, it
   waits until it is at most 0x81 px right of hero A, shakes for 15 frames (sprite kind 0x19),
   then falls (kind 0x1A) with its own acceleration plus `gravity` until it is below the ground
   height under it (view_coord). Landing plays sound 0x38, knocks the camera target with the
   fall speed and clears sub->bit5 for 20 frames. */
u32 obj_mode_step(struct DropObj *obj, void *ctx, u16 gravity, u32 arg3, u8 mode)
{
    struct ModeTable *table;
    s32 timer;
    s32 dist_x;
    s32 ground;
    s32 accel;

    switch (mode)
    {
    case 1:
    case 2:
        break;
    case 3:
        table = obj->table;
        table->fn34((u8 *)obj + table->off30);
        obj->state = DROP_STATE_ARMED;
        break;
    case 4:
        table = obj->table;
        table->fn3C((u8 *)obj + table->off38);
        obj->sub->bit5 = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        ground = view_coord(ctx, obj->x);
        obj->groundY = (s32)((u32)ground << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->x - gGamePtr->charA->x;
            if (dist_x <= 0x81FF)
            {
                obj->timer = 15;
                obj_set_sprite_kind((struct TransObj *)obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj_set_sprite_kind((struct TransObj *)obj, 0x1A);
            obj->vx += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->vy += accel;
            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            if (obj->y > obj->groundY)
            {
                set_slot_value(0x38, -1);
                ((struct SpriteBits1F *)obj_get_sprite((struct TransObj *)obj))->a = obj->landedBits;
                ((struct SpriteBits1F *)obj_get_sprite((struct TransObj *)obj))->b = obj->landedBits;
                ((struct SpriteBits1F *)obj_get_sprite((struct TransObj *)obj))->c = obj->landedBits;
                obj->sub->bit5 = 0;
                obj_set_vy_if_free((struct Obj *)gGamePtr->camTarget, (s16)obj->vy);
                obj->timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj->sub->bit5 = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}

/* Handler of a dropping object that watches hero B (obj_mode_step watches hero A). Message 3 arms
   it (table slot 0x34), message 4 disarms it (slot 0x3C) and sets sub->bit5; anything else but 1
   and 2 is a frame update: armed, it waits until it is at most 0x81 px right of hero B, shakes for
   15 frames (sprite kind 0x19), then falls (kind 0x1A) with its own acceleration plus `gravity`
   until it is below the ground height under it (view_coord). Landing plays sound 0x38 and clears
   sub->bit5 for 20 frames. */
u32 obj_mode_step_alt(struct DropObj *obj, void *ctx, u16 gravity, u32 arg3, u8 mode)
{
    struct ModeTable *table;
    s32 timer;
    s32 dist_x;
    s32 ground;
    s32 accel;

    switch (mode)
    {
    case 1:
    case 2:
        break;
    case 3:
        table = obj->table;
        table->fn34((u8 *)obj + table->off30);
        obj->state = DROP_STATE_ARMED;
        break;
    case 4:
        table = obj->table;
        table->fn3C((u8 *)obj + table->off38);
        obj->sub->bit5 = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        ground = view_coord(ctx, obj->x);
        obj->groundY = (s32)((u32)ground << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->x - gGamePtr->charB->x;
            if (dist_x <= 0x81FF)
            {
                obj->timer = 15;
                obj_set_sprite_kind((struct TransObj *)obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj_set_sprite_kind((struct TransObj *)obj, 0x1A);
            obj->vx += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->vy += accel;
            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            if (obj->y > obj->groundY)
            {
                set_slot_value(0x38, -1);
                obj->sub->bit5 = 0;
                obj->timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj->sub->bit5 = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}
