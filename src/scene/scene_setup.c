/* Scene start and teardown, the iris and camera updates, scene object creation, and the hero
 * and dropping-object message handlers. */

#include "global.h"
#include "struct/vec2.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "struct/iris_obj.h"
#include "struct/game_mode_flags.h"
#include "struct/sys.h"
#include "structs.h"
#include "system/ram_routines.h"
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
#include "effect/banner_effects.h"
#include "effect/effect_scene.h"
#include "system/mt19937.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/trans_level.h"
#include "struct/trans_obj.h"
#include "struct/trans_step.h"
#include "struct/task.h"

extern const u8 gSceneTable08cdde80[];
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
        ((struct GameModeFlags *)gGameMode)->mode = game_var_read(0x1E);
        if ((gGameMode[0] & 0x1F) != 0)
        {
            if (read_var(0x1CD9) == 0)
                ((struct GameModeFlags *)gGameMode)->mode = 1;
            else
                ((struct GameModeFlags *)gGameMode)->mode = read_var(0x1CD9);
        }
        ((struct GameModeFlags *)gGameMode)->bit5 = 1;
        ((struct GameModeFlags *)gGameMode)->bit6 = 1;
        ((struct GameModeFlags *)gGameMode)->sub7 = 0;
        ((struct GameModeFlags *)gGameMode)->sub10 = 8;
        ((struct GameModeFlags *)gGameMode)->bit15 = 0;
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

/* Stores value at byte index of the 0x53C area in the save block (gSaveData). */
void store_byte_base_53c(s32 index, u8 value)
{
    u8 *area = gSaveData->roomVars8;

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
struct IrisObj *obj_init_table(struct IrisObj *iris)
{
    s32 row;
    u16 *table;
    u16 emptyRow;

    iris->scroll.x = 0;
    iris->scroll.y = 0;
    iris->offset.x = 0;
    iris->offset.y = 0xFFFF9C00;
    iris->wobbleX = 0;
    iris->wobbleY = 0;
    iris->wobblePhase = 0;
    iris->unk20 = 0;
    iris->unk24 = 0;
    iris->sprite = NULL;
    iris->flags = 0;
    iris->radius = 0x50;
    iris->scale = 0x10000;
    iris->unk40 = 0;
    iris->targetScale = 0x10000;
    table = heap_alloc(0x1C8, 1, gHeapTagObjTableBuf, 0);
    iris->rows = table;
    emptyRow = 0xEF;
    for (row = 0x9F; row >= 0; row--)
        table[row] = emptyRow;
    return iris;
}

/* Moves the iris's centre 4 pixels a frame with the held D-pad, and while flags 1 and 8 are set
 * grows its radius scale (base) towards value, or shrinks it by 0x20 down to 0, and sets the
 * blend's EVB from it (EVA 8). */
void cam_update(struct IrisObj *iris, u32 mode)
{
    struct Sys *sys = &gSys;
    s32 evb;

    if (sys->keys[0].held & DPAD_RIGHT)
        iris->offset.x += 0x400;
    if (sys->keys[0].held & DPAD_LEFT)
        iris->offset.x -= 0x400;
    if (sys->keys[0].held & DPAD_DOWN)
        iris->offset.y += 0x400;
    if (sys->keys[0].held & DPAD_UP)
        iris->offset.y -= 0x400;
    if ((iris->flags & 1) && (iris->flags & 8))
    {
        if (((s16)iris->flags & IRIS_FLAG_GROWING))
        {
            iris->scale += iris->scaleStep;
            if (iris->scale >= iris->targetScale)
            {
                iris->scale = iris->targetScale;
                *(s16 *)&iris->flags &= ~IRIS_FLAG_GROWING;
            }
        }
        else
        {
            iris->scale -= 0x20;
            if (iris->scale < 0)
                iris->scale = 0;
        }
        evb = iris->scale / 0x1000 + 1;
        gBldAlphaShadow = evb << 8 | 8;
    }
}

/* Keeps the iris circle's centre (camera + offset, 8.8 fixed point) inside the 240x160 screen,
 * runs the wobble obj_set_vy_if_free started (count steps 12 per frame through a cosine until it
 * passes 0xFF), then rebuilds the window's scanline rows and queues their copy into the HBlank
 * buffer at gIrisHblankBuf. */
void obj_place_on_screen(struct IrisObj *iris, struct Vec2 *hero)
{
    s32 screenX;
    s32 screenY;
    s32 heroY;
    s32 v;
    s32 wobble;
    s32 frozen;

    screenX = iris->offset.x + hero->x;
    screenY = iris->offset.y + hero->y;
    if (screenX > 240 << 8)
    {
        iris->offset.x = (240 << 8) - hero->x;
    }
    else if (screenX < 0)
    {
        iris->offset.x = -hero->x;
    }
    if (screenY > 160 << 8)
    {
        v = hero->y;
        iris->offset.y = (160 << 8) - v;
        heroY = v;
    }
    else
    {
        heroY = hero->y;
        if (screenY < 0)
        {
            iris->offset.y = -heroY;
        }
    }
    frozen = (s16)(iris->flags & 0x20);
    if (frozen == 0)
    {
        if ((s16)iris->wobblePhase > 0)
        {
            iris->wobblePhase += 12;
            if ((s16)iris->wobblePhase > 0xFF)
            {
                iris->wobblePhase = 0;
            }
            /* wobble = cos / 64 * 3, rounding towards zero */
            v = gCosineTable[(u8)iris->wobblePhase];
            if (v < 0)
            {
                v += 0x3F;
            }
            v >>= 6;
            wobble = (v << 1) + v;
            iris->unk20 = wobble;
            iris->wobbleY = wobble;
            iris->offset.x += iris->wobbleX;
            iris->offset.y += (s16)iris->wobbleY;
        }
    }
    iris->scroll.x = -(hero->x + iris->offset.x);
    iris->scroll.y = -(heroY + iris->offset.y);
    obj_build_iris_rows(iris, hero);
    dma_copy_or_queue(iris->rows, gIrisHblankBuf + 4, 228 * sizeof(u16), 0x10, 1);
}

/* Builds the window table of an iris (circle) wipe, one u16 per screen line (228 lines): the left
 * and right edge of the circle on that line, packed as (left << 8) | right and clamped to the
 * screen. Lines outside the circle, and every line when flag 1 is clear, are empty (0). */
void obj_build_iris_rows(struct IrisObj *iris, struct Vec2 *hero)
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

    centerX = (hero->x + iris->offset.x) >> 8;
    centerY = (hero->y + iris->offset.y) >> 8;
    if (iris->flags & 1)
    {
        radius = iris->radius;
        for (line = 0; line <= 0xE3; line++)
        {
            if (line <= centerY - radius || line >= centerY + radius)
            {
                iris->rows[line] = 0;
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
                iris->rows[line] = ((left << 8) | right);
            }
        }
    }
    else
    {
        for (i = 0; i < 0xE4; i++)
        {
            iris->rows[i] = 0;
        }
    }
}

/* Sets (on != 0) or clears (on == 0) bit 3 (0x08) of obj->flags. */
void obj_set_flag_08(struct IrisObj *iris, s32 on)
{
    if (on == 0)
    {
        s32 flags = iris->flags;
        s32 mask = -9; /* ~0x08 */
        mask &= flags;
        iris->flags = mask;
    }
    else
    {
        s32 flags = iris->flags;
        s32 mask = 8;
        mask |= flags;
        iris->flags = mask;
    }
}

/* Sets the object's behavior table pointer. field30 is a union, shared with the radius. */
void obj_set_behavior_table(struct IrisObj *iris, s32 radius)
{
    iris->radius = radius;
}

/* Returns the object's base value, the reference that obj_set_value_steps measures its value from. */
s32 obj_get_base(struct IrisObj *iris)
{
    return iris->scale;
}

/* Sets the object's target value, flags it (flags bit 2), and sets its step count to the distance
 * from its base value, in tenths. */
void obj_set_value_steps(struct IrisObj *iris, s32 value)
{
    iris->flags |= 4;
    iris->targetScale = value;
    iris->scaleStep = (value - iris->scale) / 10;
}

void call_zeroed_arg_block(struct IrisObj *iris)
{
    // Builds the iris rows with no offset: the zeroed {x, y} pair is the shift to apply.
    struct Vec2 origin;

    origin.y = 0;
    origin.x = 0;
    obj_build_iris_rows(iris, &origin);
}

/* Clears flag 0x01 in the object's flags (set again by obj_set_flag_01). */
void obj_clear_flag_01(struct IrisObj *iris)
{
    s32 flags;
    s32 masked;

    flags = iris->flags;
    masked = -2;
    masked &= flags;
    iris->flags = masked;
}

/* Sets flag 0x01 in the object's flags (the counterpart of the clear above it). */
void obj_set_flag_01(struct IrisObj *iris)
{
    iris->flags |= 1;
}

/* Starts the wobble that obj_place_on_screen runs: phase 1 and vertical speed vy. Skipped when the object
 * is frozen (flag 0x20). */
void obj_set_vy_if_free(struct IrisObj *iris, s32 vy)
{
    if ((iris->flags & 0x20) == 0)
    {
        iris->wobblePhase = 1;
        iris->wobbleY = vy;
    }
}

/* Returns 1 when the point target is inside obj's iris circle. The circle is centred on anchor plus
 * the object's position; its radius is field30.radius scaled by base / 256 and then by 3/4. */
u32 obj_point_in_iris(struct IrisObj *iris, struct Vec2 *point, struct Vec2 *hero)
{
    s32 centreX;
    s32 centreY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 reach;
    s32 dist;

    centreX = hero->x + iris->offset.x;
    centreY = hero->y + iris->offset.y;
    dx = point->x - centreX;
    dy = point->y - centreY;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    radius = iris->scale / 0x100 * iris->radius;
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
void obj_set_iris(struct IrisObj *iris, struct Vec2 *centre, struct Vec2 *hero, s32 radius)
{
    struct Vec2 *offset;

    iris->radius = radius;
    offset = &iris->offset;
    *offset = *hero;
    iris->offset.x = centre->x - iris->offset.x;
    iris->offset.y = centre->y - iris->offset.y;
    obj_build_iris_rows(iris, hero);
    obj_set_flag_01(iris);
    obj_set_flag_08(iris, 1);
}

// Address of the object's position block (x, at offset 0xC), so a caller can reach x, y and h from one
// pointer.
struct Vec2 *obj_ofs_addr(struct IrisObj *iris)
{
    return &iris->offset;
}

/* Nudges the object 4 pixels (0x400 in 24.8 fixed point) a frame while the d-pad is held in the system's raw
 * key state (gSys + 0x28): right and left move x, down and up move y. */
void obj_apply_flag_offsets(struct IrisObj *iris)
{
    struct Sys *sys = &gSys;

    if (sys->keys[0].held & 0x10)
        iris->offset.x += 0x400;
    if (sys->keys[0].held & 0x20)
        iris->offset.x -= 0x400;
    if (sys->keys[0].held & 0x80)
        iris->offset.y += 0x400;
    if (sys->keys[0].held & 0x40)
        iris->offset.y -= 0x400;
}

/* Frees an iris effect object: releases its sub-object and row table, and frees the object itself when
   bit 0 of freeFlags is set. */
void obj_destroy_iris(struct IrisObj *iris, u32 freeFlags)
{
    if (iris->sprite != NULL)
    {
        release_obj_131c(iris->sprite);
    }
    if (iris->rows != NULL)
    {
        heap_free_a(iris->rows);
    }
    if ((freeFlags & 1) != 0)
    {
        heap_free_b(iris);
    }
}

/* Saves the minigame's results in script vars: the level reached in 0x1CD9 (6 in modes above 5) and the
 * counter's value in 0x1CDA. A level or score above the records becomes the new record in 0x1CDF /
 * 0x1CE0. Game var 0x1C gets the current level. */
void sync_script_vars(void)
{
    u16 level;

    if (((gGameMode[0] << 27) >> 27) > 5)
    {
        write_var(0x1CD9, 6);
    }
    else
    {
        write_var(0x1CD9, gGamePtr->level);
    }
    level = read_var(0x1CD9);
    if (level > gGamePtr->levelRecord)
    {
        write_var(0x1CDF, level);
    }
    write_var(0x1CDA, obj_get_value(gGamePtr->counter));
    if ((s16)obj_get_value(gGamePtr->counter) > gGamePtr->scoreRecord)
    {
        write_var(0x1CE0, obj_get_value(gGamePtr->counter));
    }
    game_var_write(0x1C, gGamePtr->level);
}

/* One entry per screen line of the iris window, in the HBlank buffer (gIrisHblankBuf) that
 * hblank_iris_window reads. */
struct IrisBuf
{
    s16 surfaceY;      /* the surface's world y in pixels (actor/hero_chasers.c) */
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
    buf = (struct IrisBuf *)gIrisHblankBuf;
    if (line <= buf->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG3 | BLDCNT_TGT1_BG2 |
                     BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG0;
        REG_BLDY = 0x1F;
        REG_WIN0H = 0;
        REG_DISPCNT &= ~DISPCNT_WIN0_ON;
    }
    else if (line > SCREEN_HEIGHT - buf->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG3 | BLDCNT_TGT1_BG2 |
                     BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG0;
        REG_BLDY = 0x1F;
        REG_WIN0H = 0;
        REG_DISPCNT &= ~DISPCNT_WIN0_ON;
    }
    else
    {
        REG_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BLDCNT = BLDCNT_TGT2_ALL | BLDCNT_EFFECT_BLEND | BLDCNT_TGT1_BG2;
        REG_WIN0H = buf->win0h[line];
    }
    if ((gGamePtr->flags & GAME_FLAG_BG0) == 0)
    {
        *(u16 *)BG_PLTT = ((struct IrisBuf *)gIrisHblankBuf)->color[line];
    }
}

/* Returns 1 when the hitboxes of a and b overlap, 0 when they are apart horizontally or vertically.
   Each box is centred on the object's position; its half sizes come from field28. */
u32 hitboxes_overlap(struct TransObj *a, struct TransObj *b)
{
    s32 aHalfW;
    s32 aHalfH;
    s32 bHalfW;
    s32 bHalfH;
    s16 aTop;
    s16 bTop;
    s32 dx;
    s32 dy;

    aHalfW = a->width >> 1;
    aHalfH = a->height >> 1;
    bHalfW = b->width >> 1;
    bHalfH = b->height >> 1;
    dx = ((u32)((a->pos.x > b->pos.x)   ? a->pos.x - b->pos.x
                : (a->pos.x < b->pos.x) ? b->pos.x - a->pos.x
                                        : 0)
          << 8) >>
         16;
    aTop = (a->pos.y >> 8) - aHalfH;
    bTop = (b->pos.y >> 8) - bHalfH;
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

extern const struct TransLevel gSceneStateTable_083CCAC0[];

extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gScenePaletteB[];
extern const u8 gHeapTagSceneTask[];
extern const u8 gHeapTagSceneUnpack[];
extern const u8 gHeapTagScrollBuf[];
extern const u8 gHeapTagSceneTable[];
extern const u8 gHeapTagSceneObjB[];

/* Sets up a scene: its state from the game mode, the scene task that runs it, the BG and
   palette registers, the scene's tiles and tilemap, a dimmed copy of the palette, the scroll
   buffer and the transition object. Returns the scene. */
void *scene_init_display(void *obj, u32 kind, const void *table)
{
    struct GameState *scene;
    s32 mode;
    s32 pal;
    s32 i;
    s32 j;
    s32 n;
    u8 *unpacked;
    const u8 *packedGfx;

    scene = obj;
    task_insert(&scene->task, kind, table);
    scene->task.vtable = gSceneTable08cdde80;
    obj_clear_tile_ptrs(&scene->tileBufs[0]);
    obj_clear_tile_ptrs(&scene->tileBufs[1]);
    obj_clear_tile_ptrs(&scene->tileBufs[2]);
    *(u16 *)0x02000000 = 0;
    scene->flags = 0;

    mode = (gGameMode[0] << 27) >> 27;
    if (mode > 5)
    {
        scene->level = 1;
        scene->flags |= GAME_FLAG_MODE_6;
    }
    else
    {
        scene->level = mode;
    }

    scene->heroSpeed = gSceneStateTable_083CCAC0[scene->level].walkSpeed;
    scene->heroSlowSpeed = gSceneStateTable_083CCAC0[scene->level].walkSpeed - 0x64;
    scene->startGravity = 0xE;
    scene->jumpSpeed = 0x1F4;
    scene->unk1F21 = 0;
    scene->unk1F22 = 0;
    scene->light = NULL;
    scene->unk1CC6 = 0;
    scene->heroA = NULL;
    scene->heroB = NULL;
    scene->title = NULL;
    scene->endEffect = NULL;
    scene->levelRecord = read_var(0x1CDF);
    scene->scoreRecord = read_var(0x1CE0);
    scene->cooldownSound = 0;
    scene->cooldownFrames = 0;
    scene->score = 0;

    {
        struct Task **slot = &scene->drawTask;
        struct Task *task = heap_alloc2(0x1C, 1, gHeapTagSceneTask, 0);

        task_insert(task, 8, gHeapTagSceneTask);
        task->vtable = gSceneDisplayClass;
        *slot = task;
        task->parent = &scene->task;
    }
    gGamePtr = scene;
    *(vu16 *)0x02000050 = 0xDF;
    REG_BLDCNT = *(vu16 *)0x02000050;
    *(vu16 *)0x02000054 = 0x1F;
    REG_BLDY = *(vu16 *)0x02000054;
    *(u16 *)0x04000000 = *(u16 *)0x02000000 & 0xFBFF;
    *(vu16 *)0x0200000A = 0x1701;
    *(vu16 *)0x0200000C = 0x5801;
    *(vu16 *)0x0200000E = 0x1D02;

    packedGfx = gSceneBgGfxPack + 0x81F4;
    unpacked = heap_alloc(read_varlen_plus1(packedGfx), 1, gHeapTagSceneUnpack, 0);
    gRamDecompressRoutine(packedGfx, unpacked);
    cpu_fast_set(unpacked, (void *)0x06000000, 0x2000);
    if (unpacked != NULL)
        heap_free_a(unpacked);

    if (gSys.linkMode == 1)
        cpu_fast_set(gScenePaletteB, gBgPaletteShadow, 0x80);
    else
        cpu_fast_set(gScenePaletteA, gBgPaletteShadow, 0x80);
    *(u16 *)gBgPaletteShadow = 0x190;

    for (pal = 0; pal <= 15; pal++)
    {
        if (pal == 0 || pal == 2)
        {
            for (i = 0; i <= 15; i++)
            {
                u16 *p = (u16 *)((i << 1) + (pal << 5) + gBgPaletteShadow);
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
                u16 *p = (u16 *)((j << 1) + (pal << 5) + gBgPaletteShadow);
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
        u16 *src = (u16 *)gBgPaletteShadow;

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

    gIrisHblankBuf = heap_alloc_raw(0, 0x560, gHeapTagScrollBuf);
    {
        struct IrisObj **slot = &scene->light;

        *slot = obj_init_table(heap_alloc2(0x44, 0, gHeapTagSceneTable, 0));
    }
    gSys.oamSwap = 1;
    scene->counter = NULL;
    {
        struct TransStep **slot = &scene->step;
        struct TransStep *step = heap_alloc2(8, 1, gHeapTagSceneObjB, 0);

        obj_reset_e400(step);
        step->klass = &gTransitionClassDf60;
        *slot = step;
    }
    return scene;
}

/* Ends the scene: turns off the HBlank interrupt (shadow of REG_DISPSTAT at 0x02000004, REG_IE,
   pending REG_IF) and its callbacks, releases the scene's objects, game task and iris, stops the
   HBlank DMA from the scanline buffer gIrisHblankBuf and frees it, resets the display (shadow of
   REG_DISPCNT at 0x02000000) to OBJ 1D mapping only, frees the tile sets and removes the task. */
void scene_teardown(struct GameState *state, u32 flags)
{
    state->task.vtable = gSceneTable08cdde80;
    slot_reset(0);
    set_irq_callback(2, NULL);
    REG_IME = 0;
    gDispStatShadow = gDispStatShadow & ~DISPSTAT_HBLANK_IRQ;
    REG_IE = REG_IE & ~IRQ_HBLANK;
    REG_IF = REG_IF | IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(4, NULL);
    scene_release_objects(state);
    if (state->drawTask != NULL)
    {
        task_remove(state->drawTask, 3);
    }
    dma_cancel_request((u32)(gIrisHblankBuf + 4));
    if (state->light != NULL)
    {
        obj_destroy_iris(state->light, 3);
    }
    heap_free(gIrisHblankBuf);
    gSys.bgPalDirty = 0xFFFF;
    gSys.oamSwap = 0;
    set_flags_2_3(state->task.parent);
    obj_run_callbacks();
    *(u16 *)0x02000000 = DISPCNT_OBJ_1D_MAP;
    obj_free_tiles(&state->tileBufs[2], 2);
    obj_free_tiles(&state->tileBufs[1], 2);
    obj_free_tiles(&state->tileBufs[0], 2);
    task_remove(&state->task, flags);
}

extern const u8 gHeapTagTimer[];
extern const u8 gHeapTagBounds[];
extern const u8 gHeapTagDigits[];
struct TileRing;

static inline void window_set_unkA2(void *window, u16 value)
{
    *(u16 *)((u8 *)window + 0xA2) = value;
}

/* Builds the scene's per-state parts: the iris colour and window tables, the BG tiles of the
   current state, the timer, bounds and digit objects, the window or the BG2 tiles, and the
   scene's object list (one per table entry, up to 256). */
void scene_build_state(struct GameState *scene)
{
    s32 i;
    s32 j;
    s32 irisRed;
    s32 irisGreen;
    s32 irisRedStep;
    s32 irisGreenStep;
    struct TileRing *bg0Tiles;
    s32 objIndex;
    const struct TransSpawn *spawn;
    void **dst;

    if (scene->level == 0)
        scene->flags &= 4;
    else
        scene->flags |= GAME_FLAG_BG0;

    irisRed = 0x1F00;
    irisGreen = 0x1800;
    irisRedStep = 0x22;
    irisGreenStep = 0x1A;
    for (i = 0, bg0Tiles = &scene->tileBufs[0]; i < 228; i++)
    {
        ((struct IrisBuf *)gIrisHblankBuf)->color[i] = (irisRed >> 8) | ((irisGreen >> 8) << 5);
        irisRed -= irisRedStep;
        irisGreen -= irisGreenStep;
    }
    for (j = 0; j < 228; j++)
        ((struct IrisBuf *)gIrisHblankBuf)->win0h[j] = 0;

    scene->bg1OffsetX = 0;
    scene->bg1OffsetY = 0;
    scene->bg3OffsetX = 0;
    scene->bg3OffsetY = 0;
    scene->gravity = scene->startGravity;
    scene->scroll.x = 0;
    scene->scroll.y = 0;
    scene->unk1F14 = 0;

    scene->waterLine = gSceneStateTable_083CCAC0[scene->level].waterLine;
    obj_setup_tiles(bg0Tiles, gSceneStateTable_083CCAC0[scene->level].mapA,
                    ((s32)(gSceneStateTable_083CCAC0[scene->level].width << 21)) >> 16, 0x20, 0, 0,
                    0x0600B800, gSceneStateTable_083CCAC0[scene->level].surfacesA);
    obj_setup_tiles(&scene->tileBufs[1], gSceneStateTable_083CCAC0[scene->level].mapB,
                    (gSceneStateTable_083CCAC0[scene->level].width << 21) >> 16, 0x20, 0, 0, 0x0600E800,
                    gSceneStateTable_083CCAC0[scene->level].surfacesB);

    dst = (void **)&scene->title;
    *dst = obj_init_timer(heap_alloc2(0x20, 1, gHeapTagTimer, 0));
    dst = (void **)&scene->endEffect;
    *dst = obj_clear_bounds(heap_alloc2(0x18, 1, gHeapTagBounds, 0));
    dst = (void **)&scene->counter;
    *dst = obj_create_digits(heap_alloc2(0x38, 1, gHeapTagDigits, 0));
    if (((gGameMode[0] << 27) >> 27) > 5)
        obj_set_value(scene->counter, scene->score);

    dst = (void **)&scene->window;
    *dst = NULL;
    if ((scene->flags & GAME_FLAG_BG0) == 0)
    {
        *dst = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindowObj, 0), 0, 2, 0x1C, 0xD);
        window_set_unkA2(*dst, 0x6F);
    }
    else
    {
        gBg0CntShadow = 0x1C03;
        obj_setup_tiles(&scene->tileBufs[2], gSceneStateTable_083CCAC0[scene->level].mapBack, 0x60, 0x20, 0,
                        0, 0x0600E000, 0);
    }

    if (gGameMode[0] & 0x20)
        scene->flags |= GAME_FLAG_BLEND;

    spawn = gSceneStateTable_083CCAC0[scene->level].spawns;
    objIndex = 0;
    while (objIndex <= 0xFF && *(u32 *)spawn != 0)
    {
        scene->objects[objIndex] = obj_create(scene, spawn);
        spawn++;
        objIndex++;
    }
    for (; objIndex <= 0xFF; objIndex++)
        scene->objects[objIndex] = NULL;

    scene->heroA = scene->objects[0];
    scene->heroB = scene->objects[1];
}

/* Per-scanline horizontal scroll of the heat-wave effect (gIrisHblankBuf). */
struct WaveRows
{
    s16 start; /* first wavy scanline */
    u8 filler2[0x394 - 2];
    s16 rows[0xE4];
    u16 phase;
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

enum
{
    DROP_STATE_IDLE,    /* not armed */
    DROP_STATE_ARMED,   /* waits for hero A to come within 0x82 px */
    DROP_STATE_SHAKING, /* shakes for 15 frames, then falls */
    DROP_STATE_LANDED,  /* landed: 20 frames before it settles */
    DROP_STATE_DONE,
};

// Destroys and frees everything the scene holds: its 256 objects (through each one's virtual
// destructor), the main object, the objects at 0x1CA0/0x1CA4, the window, and the three tile buffers.
// Mode 3 asks each destructor to free the memory as well.
void scene_release_objects(struct GameState *state)
{
    s32 i;
    struct TransObj *obj;

    for (i = 0; i < 0x100; i++)
    {
        obj = state->objects[i];
        if (obj != NULL)
        {
            OBJ_CALL(obj, destroy, 3);
        }
        state->objects[i] = NULL;
    }
    if (state->counter != NULL)
    {
        obj_release_all(state->counter, 3);
        state->counter = NULL;
    }
    if (state->title != NULL)
    {
        obj_release_child(state->title, 3);
        state->title = NULL;
    }
    if (state->endEffect != NULL)
    {
        obj_release_two_children(state->endEffect, 3);
        state->endEffect = NULL;
    }
    if (state->window != NULL)
    {
        window_destroy(state->window, 3);
        state->window = NULL;
    }
    obj_free_tile_bufs(&state->tileBufs[0]);
    obj_free_tile_bufs(&state->tileBufs[1]);
    obj_free_tile_bufs(&state->tileBufs[2]);
}

s32 transition_scene_update(struct GameState *game)
{
    s32 result;
    struct Vec2 cam;
    s32 i;
    s32 j;

    result = 0;
    game_countdown_1f2a(game);
    cam = game->scroll;
    if (!(game->flags & GAME_FLAG_STOPPED))
    {
        s32 dx = game->heroA->pos.x - game->heroB->pos.x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                game->heroB->speedX += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                game->heroB->speedX -= mt19937_next() % 3;
        }
    }
    game_clamp_camera(game);
    {
        struct TransObj **hero = &game->heroA;

        if (OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME))
            result = 3;
        game_update_camera(game);
        obj_update_view_pos((*hero), &game->tileBufs[0]);
    }
    {
        struct TransObj **hero = &game->heroB;

        if (OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_FRAME))
            result = 3;
        obj_update_view_pos((*hero), &game->tileBufs[1]);
    }

    for (i = 2; i < 0x100; i++)
    {
        struct TransObj *obj = game->objects[i];
        s32 visible;
        u8 *flags;

        if (obj == NULL)
            continue;
        if (obj->pos.x >= game->scroll.x - 0x2000 && obj->pos.x <= game->scroll.x + 0x11000)
            visible = 1;
        else
            visible = 0;
        if (visible)
        {
            s32 on = obj->flags & 1;

            flags = &obj->flags;
            if (!on)
            {
                obj->flags |= 1;
                OBJ_CALL(obj, update, NULL, 0, &game->scroll, TRANS_MSG_ENTER);
            }
        }
        else
        {
            s32 on = obj->flags & 1;

            flags = &obj->flags;
            if (on)
            {
                *flags &= 0xFE;
                OBJ_CALL(obj, update, NULL, 0, &game->scroll, TRANS_MSG_LEAVE);
            }
        }

        switch (obj->kind)
        {
        case TRANS_KIND_LIGHT_CHASER:
            if (*flags & 1)
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            break;
        case TRANS_KIND_CLOUD:
            if (obj->variant == 1)
                obj->u.cloud.drift = (game->scroll.x - cam.x) * 3;
            else
                obj->u.cloud.drift = (game->scroll.x - cam.x) * 3 / 2;
            OBJ_CALL(obj, update, NULL, 0, &game->scroll, TRANS_MSG_FRAME);
            break;
        case TRANS_KIND_DROPPER_A:
            if (*flags & 1)
            {
                struct TransObj **hero = &game->heroA;

                if (hitboxes_overlap(obj, (*hero)) && !(game->flags & GAME_FLAG_STOPPED))
                {
                    game_set_1f28(game, 0x46);
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_HURT);
                }
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            }
            break;
        case TRANS_KIND_DROPPER_B:
            if (*flags & 1)
            {
                struct TransObj **hero = &game->heroB;

                if (hitboxes_overlap(obj, (*hero)) && !(game->flags & GAME_FLAG_STOPPED))
                {
                    game_set_1f28(game, 0x46);
                    OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_HURT);
                }
                OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            }
            break;
        case TRANS_KIND_WALKER:
            if (*flags & 1)
            {
                if (hitboxes_overlap(game->objects[i], game->heroA))
                    OBJ_CALL(game->heroA, update, &game->tileBufs[0], game->gravity, &game->scroll,
                             TRANS_MSG_HURT);
                if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME))
                {
                    struct TransObj *dead = game->objects[i];

                    if (dead != NULL)
                        OBJ_CALL(dead, destroy, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case TRANS_KIND_FLYER:
            if (*flags & 1)
            {
                if (hitboxes_overlap(game->objects[i], game->heroA))
                    OBJ_CALL(game->heroA, update, &game->tileBufs[0], game->gravity, &game->scroll,
                             TRANS_MSG_HURT);
                if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME))
                {
                    struct TransObj *dead = game->objects[i];

                    if (dead != NULL)
                        OBJ_CALL(dead, destroy, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case TRANS_KIND_COIN:
        case TRANS_KIND_COIN_16:
            if (*flags & 1)
            {
                if (obj->variant == 1)
                {
                    u32 r = OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll,
                                     TRANS_MSG_FRAME);

                    if (r == 1)
                    {
                        struct TransObj *dead = game->objects[i];

                        if (dead != NULL)
                            OBJ_CALL(dead, destroy, 3);
                        game->objects[i] = NULL;
                    }
                    else if (r == 2)
                    {
                        result = 3;
                    }
                }
                else
                {
                    u32 r = OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll,
                                     TRANS_MSG_FRAME);

                    if (r == 1)
                    {
                        struct TransObj *dead = game->objects[i];

                        if (dead != NULL)
                            OBJ_CALL(dead, destroy, 3);
                        game->objects[i] = NULL;
                    }
                    else if (r == 2)
                    {
                        result = 3;
                    }
                }
            }
            break;
        case TRANS_KIND_SIGN_A:
            if (*flags & 1)
            {
                if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME))
                {
                    if (gGamePtr->flags & GAME_FLAG_MODE_6)
                    {
                        s16 value = obj_get_value(gGamePtr->counter);

                        if (value >= gSceneStateTable_083CCAC0[gGamePtr->level].coinGoal)
                            result = 1;
                        else
                            result = 3;
                    }
                    else
                    {
                        s16 value = obj_get_value(gGamePtr->counter);

                        if (value >= gSceneStateTable_083CCAC0[gGamePtr->level].coinGoal)
                            result = 2;
                        else
                            result = 3;
                    }
                    obj_clear_field20(gGamePtr->counter);
                }
            }
            break;
        case TRANS_KIND_SIGN_B:
            if (*flags & 1)
                OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            break;
        case TRANS_KIND_LEAPER:
            if (*flags & 1)
            {
                struct TransObj **hero = &game->heroA;

                if (hitboxes_overlap(obj, (*hero)))
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            }
            break;
        case TRANS_KIND_LAMP:
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            break;
        case TRANS_KIND_BATTERY:
        {
            u32 hit = hitboxes_overlap(obj, game->heroA);

            if (hit)
            {
                struct TransObj *dead;

                set_slot_value(0x49, -1);
                obj_set_value_steps(game->light, 0x10000);
                dead = game->objects[i];
                if (dead != NULL)
                    OBJ_CALL(dead, destroy, 3);
                game->objects[i] = NULL;
            }
            else
            {
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, hit);
            }
            break;
        }
        case TRANS_KIND_FLAME:
            OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            break;
        case TRANS_KIND_FOCUS:
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            break;
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct TransObj *o = game->objects[j];

        if (o != NULL)
            OBJ_CALL(o, placeSprite, &game->scroll);
    }
    obj_shake_or_countdown(game->counter);
    if (result == 1)
        return 1;
    if (result == 2)
        return 2;
    if (result == 3)
        return 3;
    return 0;
}

/* While the scene's flag allows it, lets the player move the light with the D-pad and, unless he is
 * hurt, turns hero A towards it: sprite kind 0 when it is more than 10 px to the right, 4 above 4 px, 5
 * down to -4 px, else 6. Then puts the light around hero A. */
void game_update_camera(struct GameState *game)
{
    struct Vec2 heroPos;
    s32 *screenPos;
    s32 lightX;

    if (game->flags & GAME_FLAG_LIGHT_KEYS)
    {
        cam_update(game->light, 1);
        if (((game->heroA->u.hero.flags ^ CHAR_FLAG_HURT) & CHAR_FLAG_HURT) != 0)
        {
            lightX = game->light->offset.x >> 8;
            if (lightX > 10)
            {
                obj_set_sprite_kind(game->heroA, 0);
            }
            else if (lightX > 4)
            {
                obj_set_sprite_kind(game->heroA, 4);
            }
            else if (lightX > -5)
            {
                obj_set_sprite_kind(game->heroA, 5);
            }
            else
            {
                obj_set_sprite_kind(game->heroA, 6);
            }
        }
    }

    heroPos = game->heroA->pos;
    screenPos = &heroPos.x;
    screenPos[0] -= game->scroll.x;
    screenPos[1] -= game->scroll.y;
    obj_place_on_screen(game->light, (struct Vec2 *)screenPos);
}

/* Centres the camera between the two heroes, clamped to the level's width and to 0..96 px vertically. */
void game_clamp_camera(struct GameState *game)
{
    s32 dx;
    s32 cam;
    s32 *cam_p;
    s32 limit;
    s32 cam_y;

    dx = game->heroA->pos.x - game->heroB->pos.x;
    cam_p = &game->scroll.x;
    cam = game->heroB->pos.x + dx / 2 - 0x7800;
    *cam_p = cam;
    if (cam < 0)
    {
        *cam_p = 0;
    }
    else
    {
        s32 hi = cam >> 8;

        limit = gSceneStateTable_083CCAC0[game->level].width - 1;
        if (hi >= (limit << 8))
        {
            *cam_p = limit << 16;
        }
    }

    cam_y = game->scroll.y;
    if (cam_y < 0)
    {
        game->scroll.y = 0;
    }
    else if ((cam_y >> 8) > 0x5F)
    {
        game->scroll.y = 0x6000;
    }
}

/* Creates the field object a placement record describes: allocates an object of the size its
   kind needs (record->kind picks the class and the heap tag) and runs that class's constructor
   on it. Kinds 0 and 1 share one class and also get their class's slot-0x10 message right away;
   kind 4 sets up its sprites. Kinds 3, 10 and unknown kinds create nothing and return NULL. */
struct TransObj *obj_create(void *unused, const struct TransSpawn *spawn)
{
    struct TransObj *obj;
    const void *heapTag;

    switch (spawn->kind)
    {
    case TRANS_KIND_HERO_A:
        heapTag = gHeapTagObjKind0;
        goto generic;
    case TRANS_KIND_HERO_B:
        heapTag = gHeapTagObjKind1;
    generic:
        obj = obj_create_e3c0(heap_alloc2(0x48, 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, NULL, 0, NULL, TRANS_MSG_CREATED);
        return obj;
    case TRANS_KIND_LIGHT_CHASER:
        obj = obj_init_e380(heap_alloc2(0x44, 1, gHeapTagObjKind2, 0), spawn, 0);
        return obj;
    case TRANS_KIND_CLOUD:
        obj = set_class_e300_ex(heap_alloc2(0x40, 1, gHeapTagObjKind4, 0), spawn, 0);
        transition_states_obj_setup_sprites(obj);
        return obj;
    case TRANS_KIND_DROPPER_A:
        obj = obj_create_e2c0(heap_alloc2(0x44, 1, gHeapTagObjKind5, 0), spawn, 0);
        return obj;
    case TRANS_KIND_DROPPER_B:
        obj = obj_create_e280(heap_alloc2(0x44, 1, gHeapTagObjKind6, 0), spawn, 0);
        return obj;
    case TRANS_KIND_WALKER:
        obj = obj_create_e240_random(heap_alloc2(0x3C, 1, gHeapTagObjKind7, 0), spawn, 0);
        return obj;
    case TRANS_KIND_FLYER:
        obj = obj_create_e200(heap_alloc2(0x3C, 1, gHeapTagObjKind9, 0), spawn, 0);
        return obj;
    case TRANS_KIND_COIN:
        obj = set_class_e1c0_ex(heap_alloc2(0x38, 1, gHeapTagObjKind8, 0), spawn, 0);
        return obj;
    case TRANS_KIND_COIN_16:
        /* shares kind 8's heap tag */
        obj = set_class_e180_ex(heap_alloc2(0x38, 1, gHeapTagObjKind8, 0), spawn, 0);
        return obj;
    case TRANS_KIND_COIN_GOAL:
        obj = set_class_e140_ex(heap_alloc2(0x38, 1, gHeapTagObjE140, 0), spawn, 0);
        return obj;
    case TRANS_KIND_SIGN_A:
        obj = obj_init_e100(heap_alloc2(0x3C, 1, gHeapTagObjE100, 0), spawn, 0);
        return obj;
    case TRANS_KIND_SIGN_B:
        obj = set_class_e0c0_ex(heap_alloc2(0x38, 1, gHeapTagObjE0c0, 0), spawn, 0);
        return obj;
    case TRANS_KIND_LEAPER:
        obj = obj_init_e080(heap_alloc2(0x40, 1, gHeapTagObjE080, 0), spawn, 0);
        return obj;
    case TRANS_KIND_BATTERY:
        obj = set_class_e000_ex(heap_alloc2(0x40, 1, gHeapTagObjE000, 0), spawn, 0);
        return obj;
    case TRANS_KIND_LAMP:
        obj = set_class_e040_ex(heap_alloc2(0x3C, 1, gHeapTagObjE040, 0), spawn, 0);
        return obj;
    case TRANS_KIND_FLAME:
        obj = set_class_dfc0_ex(heap_alloc2(0x38, 1, gHeapTagObjDfc0, 0), spawn, 0);
        return obj;
    case TRANS_KIND_FOCUS:
        obj = set_class_df80_ex(heap_alloc2(0x3C, 1, gHeapTagObjDf80, 0), spawn, 0);
        return obj;
    case 3:
    case 10:
    default:
        return NULL;
    }
}

/* Stops the two heroes (active: they stand still and nothing hurts them) or lets them run again with
 * the player's jump keys and the light. */
void game_set_chars_active(struct GameState *game, u32 active)
{
    u16 clearMask = 0xFFEF;
    u16 setMask = 9;
    if (active != 0)
    {
        game->flags = (game->flags & 0xFFF6) | 0x10;
        obj_clear_offset_14(game->heroA);
        obj_clear_offset_14(game->heroB);
    }
    else
    {
        game->flags = (game->flags | setMask) & clearMask;
        obj_set_char_offset(game->heroA);
        obj_set_char_offset(game->heroB);
    }
}

/* the heat-wave view of the scanline buffer */
#define WAVE_ROWS ((struct WaveRows *)gIrisHblankBuf)

/* Per-frame screen update of the scene: refreshes the object lists and the OAM, scrolls the background
   tile rings to the camera (BG1, BG3, and BG3 at quarter speed when flag 4 is set), writes the BG scroll
   registers, and builds the wave table for the horizontal wobble when the game has a wave amplitude. */
void scene_update_screen(struct Task *task)
{
    struct GameState *game = (struct GameState *)task->parent;
    struct Sys *base;
    u16 **oamSlot;
    u16 *oam;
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
    oamSlot = &base->oamCur;
    oam = *oamSlot;
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
    *oamSlot = oam;

    obj_scroll_tile_ring(&game->tileBufs[0], (game->bg1OffsetX + game->scroll.x) >> 8,
                         (game->bg1OffsetY + game->scroll.y) >> 8);
    obj_scroll_tile_ring(&game->tileBufs[1], (game->bg3OffsetX + game->scroll.x) >> 8,
                         (game->bg3OffsetY + game->scroll.y) >> 8);
    if (game->flags & GAME_FLAG_BG0)
    {
        obj_scroll_tile_ring(&game->tileBufs[2], (game->bg3OffsetX + game->scroll.x) / 4 >> 8,
                             (game->bg3OffsetY + game->scroll.y) / 4 >> 8);
        x = (game->bg3OffsetX + game->scroll.x) / 4 >> 8;
        gBg0HOfsShadow = x;
        y = (game->bg3OffsetY + game->scroll.y) / 4 >> 8;
        gBg0VOfsShadow = y;
    }

    dst = &gBg1HOfsShadow;
    *dst++ = (game->bg1OffsetX + *(vs32 *)&game->scroll) >> 8;
    *dst = (game->bg1OffsetY + game->scroll.y) >> 8;
    bg2 = &gBg2HOfsShadow;
    *bg2++ = 0;
    *bg2 = 0;
    dst += 3;
    *dst++ = (game->bg3OffsetX + *(vs32 *)&game->scroll) >> 8;
    *dst = (game->bg3OffsetY + *(vs32 *)&game->scroll.y) >> 8;

    wave_amp = game->waterLine;
    scroll_x = game->scroll.x >> 8;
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

/* Update of a hero: hurt, he shows the hurt sprite (kind 0x28 or 0x29), keeps his flag for 100 frames
 * and costs 3 on the counter; at the end of the level he jumps. Everything else is obj_tick_state's. */
u32 obj_mode_switch(struct TransObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    int notHurt;
    switch (msg)
    {
    case TRANS_MSG_CREATED:
    {
        OBJ_CALL(hero, showSprite);
        break;
    }

    case 2:
        break;

    case TRANS_MSG_HURT:
    {
        struct Sprite *sprite;
        u16 hurtFlag;
        notHurt = hero->u.hero.flags ^ CHAR_FLAG_HURT;
        if ((((u16)notHurt) & CHAR_FLAG_HURT) != 0)
        {
            hurtFlag = CHAR_FLAG_HURT;
            hero->u.hero.flags = hero->u.hero.flags | hurtFlag;
            hero->u.hero.hurtTimer = 100;
            sprite = obj_get_sprite(hero);
            hero->u.hero.savedAnim = sprite->anim;
            if (hero->kind == 0)
            {
                obj_set_sprite_kind(hero, 0x28);
            }
            else
            {
                obj_set_sprite_kind(hero, 0x29);
            }
            obj_add_value(gGamePtr->counter, -3);
        }
        break;
    }

    case TRANS_MSG_PAST_SIGN:
        hero->state = 8;
        break;

    case TRANS_MSG_LEVEL_END:
        hero->speedY = -1000;
        hero->state = 2;
        break;

    default:
        return obj_tick_state(hero, ground, gravity, scroll);
    }

    return 0;
}

// Per-frame update of a scene hero's body: it jumps when the jump key is down and it stands on the
// floor, falls back to the floor, slides down a slope too steep to stand on, and flashes while hurt.
// It moves the hero by its speed and ticks the child object the hero carries.
u32 obj_tick_state(struct TransObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;
    s32 timer;

    switch (hero->state)
    {
    case 0:
    case 9:
        break;
    case HERO_STATE_GROUND:
        if (gGamePtr->flags & GAME_FLAG_JUMP_KEYS)
        {
            if (hero->kind == 0)
            {
                if (!(hero->u.hero.flags & CHAR_FLAG_NO_JUMP))
                {
                    if (gSys.keys[0].pressed & A_BUTTON)
                        hero->u.hero.flags |= CHAR_FLAG_JUMP_HELD;
                    else
                        hero->u.hero.flags &= ~CHAR_FLAG_JUMP_HELD;
                }
            }
            else if (hero->kind == 1)
            {
                if (!(hero->u.hero.flags & CHAR_FLAG_NO_JUMP))
                {
                    if (gSys.keys[0].pressed & B_BUTTON)
                        hero->u.hero.flags |= CHAR_FLAG_JUMP_HELD;
                    else
                        hero->u.hero.flags &= ~CHAR_FLAG_JUMP_HELD;
                }
            }
        }
        if (hero->u.hero.flags & CHAR_FLAG_JUMP_HELD)
        {
            set_slot_value(0x69, -1);
            hero->speedY = -gGamePtr->jumpSpeed;
            hero->state = HERO_STATE_AIR;
        }
        else
        {
            hero->pos.y = hero->u.hero.floorY;
            hero->speedY = 0;
            if (hero->kind == 0)
                angle = -view_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
            else if (hero->kind == 1)
                angle = -view_angle(ground, hero->pos.x - 0x400, hero->pos.x + 0x400);
            obj_get_sprite(hero)->rotation = angle << 8;
        }
        break;
    case HERO_STATE_AIR:
        if (hero->pos.y >= hero->u.hero.floorY)
        {
            s32 slope;

            hero->u.hero.flags &= ~CHAR_FLAG_JUMP_HELD;
            if (hero->kind == 0)
                obj_set_vy_if_free(gGamePtr->light, (s16)hero->speedY);
            slope = view_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
            {
                hero->state = HERO_STATE_GROUND;
            }
            else
            {
                hero->speedX = 0;
                hero->state = HERO_STATE_SLOPE;
            }
        }
        break;
    case HERO_STATE_SLOPE:
        if ((hero->pos.y >> 8) > 0xFF)
        {
            hero->state = 5;
            hero->speedY = 0;
        }
        hero->speedX = 0;
        hero->accelX = 0;
        hero->accelY = 0;
        obj_get_sprite(hero)->rotation = hero->sprite->rotation - 0x100;
        break;
    case 5:
        hero->state = 6;
        break;
    case 8:
    {
        s32 floorY;

        obj_get_sprite(hero)->rotation = 0;
        hero->speedX = 0;
        floorY = hero->u.hero.floorY;
        if (hero->pos.y > floorY)
        {
            hero->pos.y = floorY;
            hero->speedY = 0;
        }
        break;
    }
    }
    obj_step_by_speed(hero, (u32)ground, gravity);
    if (obj_get_sprite(hero) != NULL && (hero->u.hero.flags & CHAR_FLAG_HURT))
    {
        if (hero->u.hero.child != NULL)
        {
            if (OBJ_CALL(hero->u.hero.child, update, ground, gravity, scroll, TRANS_MSG_FRAME) != 0)
            {
                if (hero->u.hero.child != NULL)
                {
                    OBJ_CALL(hero->u.hero.child, destroy, 3);
                }
                hero->u.hero.child = NULL;
            }
            else
            {
                OBJ_CALL(hero->u.hero.child, placeSprite, scroll);
            }
        }
        timer = (s16)--hero->u.hero.hurtTimer;
        if (timer < 0)
        {
            hero->u.hero.flags &= ~CHAR_FLAG_HURT;
            obj_get_sprite(hero)->flags.bits.refresh = 0;
        }
        else if (timer <= 0x45)
        {
            obj_set_sprite_kind(hero, hero->u.hero.savedAnim);
            /* the hero blinks: its sprite's refresh flag (the old view called it "hidden") flips every 8
             * frames */
            if (hero->u.hero.hurtTimer & 8)
                obj_get_sprite(hero)->flags.bits.refresh = 0;
            else
                obj_get_sprite(hero)->flags.bits.refresh = 1;
        }
    }
    return 0;
}

/* Update of the dropper on hero A's ground: near the screen it waits until it is at most 0x81 px right
 * of hero A, shakes for 15 frames (sprite kind 0x19), then falls (kind 0x1A) to the ground under it.
 * Landing plays sound 0x38, makes the light wobble with the fall speed and shows the dust for 20
 * frames. */
u32 obj_mode_step(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    s32 dist_x;
    s32 groundY;
    s32 accel;

    switch (msg)
    {
    case TRANS_MSG_CREATED:
    case 2:
        break;
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = DROP_STATE_ARMED;
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.drop.dust->flags.bits.refresh = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        groundY = view_coord(ground, obj->pos.x);
        obj->u.drop.groundY = (groundY << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->pos.x - gGamePtr->heroA->pos.x;
            if (dist_x <= 0x81FF)
            {
                obj->u.drop.timer = 15;
                obj_set_sprite_kind(obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.drop.timer > 0)
            {
                break;
            }
            obj_set_sprite_kind(obj, 0x1A);
            obj->speedX += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->speedY += accel;
            obj->pos.x += (s16)obj->speedX;
            obj->pos.y += (s16)obj->speedY;
            if (obj->pos.y > obj->u.drop.groundY)
            {
                set_slot_value(0x38, -1);
                obj_get_sprite(obj)->priority.bits.prio0 = obj->priority;
                obj_get_sprite(obj)->priority.bits.prio1 = obj->priority;
                obj_get_sprite(obj)->priority.bits.prio2 = obj->priority;
                obj->u.drop.dust->flags.bits.refresh = 0;
                obj_set_vy_if_free(gGamePtr->light, (s16)obj->speedY);
                obj->u.drop.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.drop.timer > 0)
            {
                break;
            }
            obj->u.drop.dust->flags.bits.refresh = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}

/* Update of the dropper on hero B's ground: the same as obj_mode_step for hero B, without the light's
 * wobble. */
u32 obj_mode_step_alt(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    s32 dist_x;
    s32 groundY;
    s32 accel;

    switch (msg)
    {
    case TRANS_MSG_CREATED:
    case 2:
        break;
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = DROP_STATE_ARMED;
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.drop.dust->flags.bits.refresh = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        groundY = view_coord(ground, obj->pos.x);
        obj->u.drop.groundY = (groundY << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->pos.x - gGamePtr->heroB->pos.x;
            if (dist_x <= 0x81FF)
            {
                obj->u.drop.timer = 15;
                obj_set_sprite_kind(obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.drop.timer > 0)
            {
                break;
            }
            obj_set_sprite_kind(obj, 0x1A);
            obj->speedX += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->speedY += accel;
            obj->pos.x += (s16)obj->speedX;
            obj->pos.y += (s16)obj->speedY;
            if (obj->pos.y > obj->u.drop.groundY)
            {
                set_slot_value(0x38, -1);
                obj->u.drop.dust->flags.bits.refresh = 0;
                obj->u.drop.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.drop.timer > 0)
            {
                break;
            }
            obj->u.drop.dust->flags.bits.refresh = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}
