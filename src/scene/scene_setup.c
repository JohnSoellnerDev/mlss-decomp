/* Scene start and teardown, the iris and camera updates, scene object creation, and the hero
 * and dropping-object message handlers. */

#include "global.h"
#include "struct/dialog_window.h"
#include "struct/vec.h"
#include "struct/sprite.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/sys.h"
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
#include "struct/cart_obj.h"
#include "struct/task.h"

extern const u8 gCartGameClass[];
extern const u8 gHeapTagCartGame[];
extern const u8 gHeapTagMinigamePach[];
extern const u8 gHeapTagMinigameRope[];
extern const u8 gHeapTagMinigameKOr[];
extern const u8 gHeapTagMinigameKR4[];

/*
 * Starts scene `scene` (0-4) once the previous one is unloaded (room_start_minigame): resets the sprite
 * heap (sprites_init), allocates the scene's state and runs its init. Scene 0 also sets
 * gCartMode: its mode is game var 0x1E, and when that's nonzero, var 0x1CD9 (1 if that is 0).
 */
void minigame_start(s32 scene)
{
    void *state;

    switch (scene)
    {
    case 0:
        sprites_init(0, 0, 0, 0xBF);
        gCartMode.level = game_var_read(0x1E);
        if (CART_LEVEL != 0)
        {
            if (read_var(0x1CD9) == 0)
                gCartMode.level = 1;
            else
                gCartMode.level = read_var(0x1CD9);
        }
        gCartMode.bg2On = 1;
        gCartMode.lightMoves = 1;
        gCartMode.shade = 0;
        gCartMode.alpha = 8;
        gCartMode.keepBlend = 0;
        state = heap_new(0x1F34, 1, gHeapTagCartGame, 0);
        cart_game_init(state, 8, gHeapTagCartGame);
        break;
    case 1:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x70, 0, gHeapTagMinigamePach, 0);
        obj_scene_init(state, 8, gHeapTagMinigamePach);
        break;
    case 2:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x70, 0, gHeapTagMinigameRope, 0);
        scene_init_kind2(state, 8, gHeapTagMinigameRope);
        break;
    case 3:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x54, 0, gHeapTagMinigameKOr, 0);
        scene_build_hud(state, 8, gHeapTagMinigameKOr);
        break;
    case 4:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x494, 0, gHeapTagMinigameKR4, 0);
        obj_init_screen(state, 8, gHeapTagMinigameKR4);
        break;
    }
}

/* Stores value at byte index of the 0x53C area in the save block (gGameVars). */
void save_set_minigame_byte(s32 index, u8 value)
{
    gGameVars->roomVars8[index] = value;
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

/* Runs the object callbacks pending at the end of a step (sprites_free). */
void minigame_free_sprites(void)
{
    sprites_free();
}

extern const u8 gHeapTagCartLightRows[];

/*
 * Resets a table object to its start state: zero position and velocity, y at
 * -0x640 (0xFFFF9C00), radius 0x50, scale 1.0 (0x10000), and allocates its
 * 160-row table, every row set to 0xEF (empty). Returns the object.
 */
struct CartLight *cart_light_init(struct CartLight *iris)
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
    table = heap_new_array(0x1C8, 1, gHeapTagCartLightRows, 0);
    iris->rows = table;
    emptyRow = 0xEF;
    for (row = 0x9F; row >= 0; row--)
        table[row] = emptyRow;
    return iris;
}

/* Moves the iris's centre 4 pixels a frame with the held D-pad, and while flags 1 and 8 are set
 * grows its radius scale (base) towards value, or shrinks it by 0x20 down to 0, and sets the
 * blend's EVB from it (EVA 8). */
void cart_light_update(struct CartLight *iris, u32 mode)
{
    s32 evb;

    if (gSys.keys[0].held & DPAD_RIGHT)
        iris->offset.x += 0x400;
    if (gSys.keys[0].held & DPAD_LEFT)
        iris->offset.x -= 0x400;
    if (gSys.keys[0].held & DPAD_DOWN)
        iris->offset.y += 0x400;
    if (gSys.keys[0].held & DPAD_UP)
        iris->offset.y -= 0x400;
    if ((iris->flags & 1) && (iris->flags & 8))
    {
        if ((s16)iris->flags & CART_LIGHT_GROWING)
        {
            iris->scale += iris->scaleStep;
            if (iris->scale >= iris->targetScale)
            {
                iris->scale = iris->targetScale;
                iris->flags = (s16)iris->flags & ~CART_LIGHT_GROWING;
            }
        }
        else
        {
            iris->scale -= 0x20;
            if (iris->scale < 0)
                iris->scale = 0;
        }
        evb = iris->scale / 0x1000 + 1;
        REG_BUF_BLDALPHA = evb << 8 | 8;
    }
}

/* Keeps the iris circle's centre (camera + offset, 8.8 fixed point) inside the 240x160 screen,
 * runs the wobble cart_light_start_wobble started (count steps 12 per frame through a cosine until it
 * passes 0xFF), then rebuilds the window's scanline rows and queues their copy into the HBlank
 * buffer at gCartLines. */
void cart_light_follow_mario(struct CartLight *iris, struct Vec2 *hero)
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
    if (frozen == 0 && (s16)iris->wobblePhase > 0)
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
        wobble = v * 3;
        iris->unk20 = wobble;
        iris->wobbleY = wobble;
        iris->offset.x += iris->wobbleX;
        iris->offset.y += (s16)iris->wobbleY;
    }
    iris->scroll.x = -(hero->x + iris->offset.x);
    iris->scroll.y = -(heroY + iris->offset.y);
    cart_light_build_rows(iris, hero);
    dma_copy_or_queue(iris->rows, gCartLines->win0h, 228 * sizeof(u16), 0x10, 1);
}

/* Builds the window table of an iris (circle) wipe, one u16 per screen line (228 lines): the left
 * and right edge of the circle on that line, packed as (left << 8) | right and clamped to the
 * screen. Lines outside the circle, and every line when flag 1 is clear, are empty (0). */
void cart_light_build_rows(struct CartLight *iris, struct Vec2 *hero)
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
                halfWidth = SQRT(radius * radius - dy * dy);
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
                iris->rows[line] = (left << 8) | right;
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
void cart_light_allow_change(struct CartLight *iris, s32 on)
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

/* Sets the iris' radius. */
void cart_light_set_radius(struct CartLight *iris, s32 radius)
{
    iris->radius = radius;
}

/* Returns the object's base value, the reference that cart_light_grow_to measures its value from. */
s32 cart_light_get_scale(struct CartLight *iris)
{
    return iris->scale;
}

/* Sets the object's target value, flags it (flags bit 2), and sets its step count to the distance
 * from its base value, in tenths. */
void cart_light_grow_to(struct CartLight *iris, s32 value)
{
    iris->flags |= 4;
    iris->targetScale = value;
    iris->scaleStep = (value - iris->scale) / 10;
}

void cart_light_build_rows_at_origin(struct CartLight *iris)
{
    // Builds the iris rows with no offset: the zeroed {x, y} pair is the shift to apply.
    struct Vec2 origin;

    origin.y = 0;
    origin.x = 0;
    cart_light_build_rows(iris, &origin);
}

/* Clears flag 0x01 in the object's flags (set again by cart_light_turn_on). */
void cart_light_turn_off(struct CartLight *iris)
{
    s32 flags;
    s32 masked;

    flags = iris->flags;
    masked = -2;
    masked &= flags;
    iris->flags = masked;
}

/* Sets flag 0x01 in the object's flags (the counterpart of the clear above it). */
void cart_light_turn_on(struct CartLight *iris)
{
    iris->flags |= 1;
}

/* Starts the wobble that cart_light_follow_mario runs: phase 1 and vertical speed vy. Skipped when the object
 * is frozen (flag 0x20). */
void cart_light_start_wobble(struct CartLight *iris, s32 vy)
{
    if ((iris->flags & 0x20) == 0)
    {
        iris->wobblePhase = 1;
        iris->wobbleY = vy;
    }
}

/* Returns 1 when the point target is inside obj's iris circle. The circle is centred on anchor plus
 * the object's position; its radius is scaled by scale / 256 and then by 3/4. */
u32 cart_light_hits(struct CartLight *iris, struct Vec2 *point, struct Vec2 *hero)
{
    s32 centreX;
    s32 centreY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 dist;

    centreX = hero->x + iris->offset.x;
    centreY = hero->y + iris->offset.y;
    dx = point->x - centreX;
    dy = point->y - centreY;
    dist = SQRT(dx * dx + dy * dy);
    radius = iris->scale / 0x100 * iris->radius;
    radius = (radius * 3) / 4;
    if (dist < radius)
    {
        return 1;
    }
    return 0;
}

/* Sets up an iris object: the anchor point becomes its position, x and y
 * become the offset from the anchor to target, and its iris rows and flags
 * are rebuilt around the anchor. */
void cart_light_set(struct CartLight *iris, struct Vec2 *centre, struct Vec2 *hero, s32 radius)
{
    iris->radius = radius;
    iris->offset = *hero;
    iris->offset.x = centre->x - iris->offset.x;
    iris->offset.y = centre->y - iris->offset.y;
    cart_light_build_rows(iris, hero);
    cart_light_turn_on(iris);
    cart_light_allow_change(iris, 1);
}

// Address of the object's position block (x, at offset 0xC), so a caller can reach x, y and h from one
// pointer.
struct Vec2 *cart_light_get_offset(struct CartLight *iris)
{
    return &iris->offset;
}

/* Nudges the object 4 pixels (0x400 in 24.8 fixed point) a frame while the d-pad is held in the system's raw
 * key state (gSys.keys[0]): right and left move x, down and up move y. */
void cart_light_move_by_keys(struct CartLight *iris)
{
    if (gSys.keys[0].held & 0x10)
        iris->offset.x += 0x400;
    if (gSys.keys[0].held & 0x20)
        iris->offset.x -= 0x400;
    if (gSys.keys[0].held & 0x80)
        iris->offset.y += 0x400;
    if (gSys.keys[0].held & 0x40)
        iris->offset.y -= 0x400;
}

/* Frees an iris effect object: releases its sub-object and row table, and frees the object itself when
   bit 0 of freeFlags is set. */
void cart_light_destroy(struct CartLight *iris, u32 freeFlags)
{
    if (iris->sprite != NULL)
    {
        sprite_delete(iris->sprite);
    }
    if (iris->rows != NULL)
    {
        heap_delete_array(iris->rows);
    }
    if ((freeFlags & 1) != 0)
    {
        heap_delete(iris);
    }
}

/* Saves the minigame's results in script vars: the level reached in 0x1CD9 (6 in modes above 5) and the
 * counter's value in 0x1CDA. A level or score above the records becomes the new record in 0x1CDF /
 * 0x1CE0. Game var 0x1C gets the current level. */
void cart_save_results(void)
{
    u16 level;

    if (gCartMode.level > 5)
    {
        write_var(0x1CD9, 6);
    }
    else
    {
        write_var(0x1CD9, gCartGame->level);
    }
    level = read_var(0x1CD9);
    if (level > gCartGame->levelRecord)
    {
        write_var(0x1CDF, level);
    }
    write_var(0x1CDA, cart_counter_get(gCartGame->counter));
    if (cart_counter_get(gCartGame->counter) > gCartGame->diamondRecord)
    {
        write_var(0x1CE0, cart_counter_get(gCartGame->counter));
    }
    game_var_write(0x1C, gCartGame->level);
}

// HBlank handler of the shutter effect: every line shows BG2's row 0x80. The top and bottom
// barLines lines are darkened to black with window 0 off. The lines between them show window 0's
// span for that line, with BG2 alpha-blended over everything. Unless game flag 4 is set, it also
// sets the backdrop colour from the per-line gradient.
void cart_irq_hblank_bars(void)
{
    u8 line = REG_VCOUNT;

    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - line;
    if (line <= gCartLines->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG3 | BLDCNT_TGT1_BG2 |
                     BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG0;
        REG_BLDY = 0x1F;
        REG_WIN0H = 0;
        REG_DISPCNT &= ~DISPCNT_WIN0_ON;
    }
    else if (line > SCREEN_HEIGHT - gCartLines->barLines)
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
        REG_WIN0H = gCartLines->win0h[line];
    }
    if ((gCartGame->flags & CART_FLAG_BG0) == 0)
    {
        *(u16 *)BG_PLTT = gCartLines->color[line];
    }
}

/* Returns 1 when the hitboxes of a and b overlap, 0 when they are apart horizontally or vertically.
   Each box is centred on the object's position; its size is width x height. */
u32 cart_obj_overlap(struct CartObj *a, struct CartObj *b)
{
    s32 aHalfW;
    s32 aHalfH;
    s32 bHalfW;
    s32 bHalfH;
    s16 aTop;
    s16 bTop;
    s32 dx;
    s16 dy;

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
    dy = (aTop > bTop) ? aTop - bTop : (aTop < bTop) ? bTop - aTop : 0;
    if ((s16)dx > aHalfW + bHalfW)
    {
        return 0;
    }
    if (dy > aHalfH + bHalfH)
    {
        return 0;
    }
    return 1;
}

extern const struct CartLevel gCartLevels[];

extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gCartPaletteBright[];
extern const u8 gHeapTagCartDrawTask[];
extern const u8 gHeapTagCartUnpack[];
extern const u8 gHeapTagCartLines[];
extern const u8 gHeapTagCartLight[];
extern const u8 gHeapTagCartStep[];

/* Sets up a scene: its state from the game mode, the scene task that runs it, the BG and
   palette registers, the scene's tiles and tilemap, a dimmed copy of the palette, the scroll
   buffer and the transition object. Returns the scene. */
void *cart_game_init(void *obj, u32 kind, const u8 *tag)
{
    struct CartGame *scene;
    s32 mode;
    s32 pal;
    s32 i;
    s32 j;
    s32 n;
    u8 *unpacked;
    const u8 *packedGfx;
    s32 mask;
    u16 *dst;
    u16 *src;

    scene = obj;
    task_insert(&scene->task, kind, tag);
    scene->task.vtable = gCartGameClass;
    tile_ring_clear_buffers(&scene->tileBufs[0]);
    tile_ring_clear_buffers(&scene->tileBufs[1]);
    tile_ring_clear_buffers(&scene->tileBufs[2]);
    REG_BUF_DISPCNT = 0;
    scene->flags = 0;

    mode = gCartMode.level;
    if (mode > 5)
    {
        scene->level = 1;
        scene->flags |= CART_FLAG_LEVEL_6;
    }
    else
    {
        scene->level = mode;
    }

    scene->heroSpeed = gCartLevels[scene->level].walkSpeed;
    scene->heroSlowSpeed = gCartLevels[scene->level].walkSpeed - 0x64;
    scene->startGravity = 0xE;
    scene->jumpSpeed = 0x1F4;
    scene->unk1F21 = 0;
    scene->unk1F22 = 0;
    scene->light = NULL;
    scene->unk1CC6 = 0;
    scene->mario = NULL;
    scene->luigi = NULL;
    scene->title = NULL;
    scene->clearBanner = NULL;
    scene->levelRecord = read_var(0x1CDF);
    scene->diamondRecord = read_var(0x1CE0);
    scene->cooldownSound = 0;
    scene->cooldownFrames = 0;
    scene->diamonds = 0;

    {
        struct Task **slot = &scene->drawTask;
        struct Task *task = heap_new(sizeof(struct Task), 1, gHeapTagCartDrawTask, 0);

        task_insert(task, 8, gHeapTagCartDrawTask);
        task->vtable = gCartDrawTaskClass;
        *slot = task;
        task->parent = &scene->task;
    }
    gCartGame = scene;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = 0x1F;
    REG_BLDY = REG_BUF_BLDY;
    *(u16 *)0x04000000 = REG_BUF_DISPCNT & 0xFBFF;
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(23);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(24) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(29);

    packedGfx = gCartTilesPack + 0x81F4;
    unpacked = heap_new_array(read_packed_length(packedGfx), 1, gHeapTagCartUnpack, 0);
    gRamDecompressRoutine(packedGfx, unpacked);
    CpuFastCopy(unpacked, (void *)0x06000000, 0x8000);
    if (unpacked != NULL)
        heap_delete_array(unpacked);

    if (gSys.gbPlayer == 1)
        CpuFastCopy(gCartPaletteBright, BG_PALETTE(0), 0x200);
    else
        CpuFastCopy(gCartPalette, BG_PALETTE(0), 0x200);
    BG_PALETTE(0)[0] = 0x190;

    for (pal = 0; pal <= 15; pal++)
    {
        if (pal == 0 || pal == 2)
        {
            for (i = 0; i <= 15; i++)
            {
                u16 *p = (u16 *)(i * 2 + pal * 0x20 + BG_PLTT_BUF);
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
                u16 *p = (u16 *)(j * 2 + pal * 0x20 + BG_PLTT_BUF);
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

    CpuFastCopy(gCartDarknessMap, (void *)0x0600C000, 0x1000);
    gSys.bgPalDirty |= 0x7FFF;

    mask = 0x1F;
    dst = scene->dimPalette;
    src = BG_PALETTE(0);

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

    gCartLines = heap_alloc_block(0, sizeof(struct CartLines), gHeapTagCartLines);
    {
        struct CartLight **slot = &scene->light;

        *slot = cart_light_init(heap_new(sizeof(struct CartLight), 0, gHeapTagCartLight, 0));
    }
    gSys.oamSwap = 1;
    scene->counter = NULL;
    {
        struct CartStep **slot = &scene->step;
        struct CartStep *step = heap_new(sizeof(struct CartStep), 1, gHeapTagCartStep, 0);

        cart_step_init(step);
        step->klass = &gCartSetupStepClass;
        *slot = step;
    }
    return scene;
}

/* Ends the scene: turns off the HBlank interrupt (shadow of REG_DISPSTAT at 0x02000004, REG_IE,
   pending REG_IF) and its callbacks, releases the scene's objects, game task and iris, stops the
   HBlank DMA from the scanline buffer gCartLines and frees it, resets the display (shadow of
   REG_DISPCNT at 0x02000000) to OBJ 1D mapping only, frees the tile sets and removes the task. */
void cart_game_destroy(struct CartGame *state, u32 flags)
{
    s32 i;

    state->task.vtable = gCartGameClass;
    music_stop(0);
    set_irq_callback(2, NULL);
    REG_IME = 0;
    REG_BUF_DISPSTAT = REG_BUF_DISPSTAT & ~DISPSTAT_HBLANK_IRQ;
    REG_IE = REG_IE & ~IRQ_HBLANK;
    REG_IF = REG_IF | IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(4, NULL);
    cart_game_free_level(state);
    if (state->drawTask != NULL)
    {
        task_remove(state->drawTask, 3);
    }
    dma_cancel_request((u32)(gCartLines->win0h));
    if (state->light != NULL)
    {
        cart_light_destroy(state->light, 3);
    }
    heap_free(gCartLines);
    gSys.bgPalDirty = 0xFFFF;
    gSys.oamSwap = 0;
    task_resume(state->task.parent);
    minigame_free_sprites();
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP;
    for (i = 2; i >= 0; i--)
        tile_ring_destroy(&state->tileBufs[i], 2);
    task_remove(&state->task, flags);
}

extern const u8 gHeapTagCartTitle[];
extern const u8 gHeapTagCartClearBanner[];
extern const u8 gHeapTagCartCounter[];
struct TileRing;

/* Builds the scene's per-state parts: the iris colour and window tables, the BG tiles of the
   current state, the timer, bounds and digit objects, the window or the BG2 tiles, and the
   scene's object list (one per table entry, up to 256). */
void cart_game_load_level(struct CartGame *scene)
{
    s32 i;
    s32 j;
    s32 irisRed;
    s32 irisGreen;
    s32 irisRedStep;
    s32 irisGreenStep;
    struct TileRing *bg0Tiles;
    s32 objIndex;
    const struct CartSpawn *spawn;
    struct DialogWindow **window;
    u16 soundId;

    if (scene->level == 0)
        scene->flags &= 4;
    else
        scene->flags |= CART_FLAG_BG0;

    irisRed = 0x1F00;
    irisGreen = 0x1800;
    irisRedStep = 0x22;
    irisGreenStep = 0x1A;
    for (i = 0, bg0Tiles = &scene->tileBufs[0]; i < 228; i++)
    {
        gCartLines->color[i] = (irisRed >> 8) | ((irisGreen >> 8) << 5);
        irisRed -= irisRedStep;
        irisGreen -= irisGreenStep;
    }
    for (j = 0; j < 228; j++)
        gCartLines->win0h[j] = 0;

    scene->bg1OffsetX = 0;
    scene->bg1OffsetY = 0;
    scene->bg3OffsetX = 0;
    scene->bg3OffsetY = 0;
    scene->gravity = scene->startGravity;
    scene->scroll.x = 0;
    scene->scroll.y = 0;
    scene->unk1F14 = 0;

    scene->waterLine = gCartLevels[scene->level].waterLine;
    tile_ring_init_packed(bg0Tiles, gCartLevels[scene->level].mapA,
                          (gCartLevels[scene->level].width << 21) >> 16, 0x20, 0, 0, 0x0600B800,
                          gCartLevels[scene->level].surfacesA);
    tile_ring_init_packed(&scene->tileBufs[1], gCartLevels[scene->level].mapB,
                          (gCartLevels[scene->level].width << 21) >> 16, 0x20, 0, 0, 0x0600E800,
                          gCartLevels[scene->level].surfacesB);

    STORE_NEW(scene->title, cart_title_init(heap_new(0x20, 1, gHeapTagCartTitle, 0)));
    STORE_NEW(scene->clearBanner,
              slide_banner_init(heap_new(sizeof(struct SlideBanner), 1, gHeapTagCartClearBanner, 0)));
    STORE_NEW(scene->counter,
              cart_counter_init(heap_new(sizeof(struct CartCounter), 1, gHeapTagCartCounter, 0)));
    if (gCartMode.level > 5)
        cart_counter_set(scene->counter, scene->diamonds);

    window = &scene->window;
    *window = NULL;
    if ((scene->flags & CART_FLAG_BG0) == 0)
    {
        *window =
            window_obj_setup(heap_new(sizeof(struct DialogWindow), 0, gHeapTagWindowObj, 0), 0, 2, 0x1C, 0xD);
        soundId = 0x6F;

        (*window)->soundId = soundId;
    }
    else
    {
        REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(28);
        tile_ring_init_packed(&scene->tileBufs[2], gCartLevels[scene->level].mapBack, 0x60, 0x20, 0, 0,
                              0x0600E000, NULL);
    }

    if (gCartMode.bg2On)
        scene->flags |= CART_FLAG_BLEND;

    spawn = gCartLevels[scene->level].spawns;
    for (objIndex = 0; objIndex <= 0xFF && *(u32 *)spawn != 0; objIndex++)
    {
        scene->objects[objIndex] = cart_obj_create(scene, spawn);
        spawn++;
    }
    for (; objIndex <= 0xFF; objIndex++)
        scene->objects[objIndex] = NULL;

    scene->mario = scene->objects[0];
    scene->luigi = scene->objects[1];
}

extern const u8 gHeapTagCartMario[];
extern const u8 gHeapTagCartLuigi[];
extern const u8 gHeapTagCartBoo[];
extern const u8 gHeapTagCartPole[];
extern const u8 gHeapTagCartMarioDropper[];
extern const u8 gHeapTagCartLuigiDropper[];
extern const u8 gHeapTagCartGroundBat[];
extern const u8 gHeapTagCartDiamond[];
extern const u8 gHeapTagCartHomingBat[];
extern const u8 gHeapTagCartDiamondGoal[];
extern const u8 gHeapTagCartMarioSign[];
extern const u8 gHeapTagCartLuigiSign[];
extern const u8 gHeapTagCartCheep[];
extern const u8 gHeapTagCartLamp[];
extern const u8 gHeapTagCartBattery[];
extern const u8 gHeapTagCartFlame[];
extern const u8 gHeapTagCartGuide[];

enum
{
    DROP_STATE_IDLE,    /* not armed */
    DROP_STATE_ARMED,   /* waits for Mario to come within 0x82 px */
    DROP_STATE_SHAKING, /* shakes for 15 frames, then falls */
    DROP_STATE_LANDED,  /* landed: 20 frames before it settles */
    DROP_STATE_DONE,
};

// Destroys and frees everything the scene holds: its 256 objects (through each one's virtual
// destructor), the main object, the objects at 0x1CA0/0x1CA4, the window, and the three tile buffers.
// Mode 3 asks each destructor to free the memory as well.
void cart_game_free_level(struct CartGame *state)
{
    s32 j;
    s32 i;
    struct CartObj *obj;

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
        cart_counter_destroy(state->counter, 3);
        state->counter = NULL;
    }
    if (state->title != NULL)
    {
        cart_title_destroy(state->title, 3);
        state->title = NULL;
    }
    if (state->clearBanner != NULL)
    {
        slide_banner_destroy(state->clearBanner, 3);
        state->clearBanner = NULL;
    }
    if (state->window != NULL)
    {
        window_destroy(state->window, 3);
        state->window = NULL;
    }
    for (j = 0; j < 3; j++)
        tile_ring_free_buffers(&state->tileBufs[j]);
}

s32 cart_game_update_objects(struct CartGame *game)
{
    s32 result;
    struct Vec2 cam;
    s32 i;
    s32 j;

    result = 0;
    cart_game_update_sound(game);
    cam = game->scroll;
    if (!(game->flags & CART_FLAG_STOPPED))
    {
        s32 dx = game->mario->pos.x - game->luigi->pos.x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                game->luigi->speedX += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                game->luigi->speedX -= mt19937_next() % 3;
        }
    }
    cart_game_center_camera(game);
    {
        struct CartObj **hero = &game->mario;

        if (OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME))
            result = 3;
        cart_game_move_light(game);
        cart_hero_keep_above_ground(*hero, &game->tileBufs[0]);
    }
    {
        struct CartObj **hero = &game->luigi;

        if (OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_FRAME))
            result = 3;
        cart_hero_keep_above_ground(*hero, &game->tileBufs[1]);
    }

    for (i = 2; i < 0x100; i++)
    {
        struct CartObj *obj = game->objects[i];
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
                OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_ENTER);
            }
        }
        else
        {
            s32 on = obj->flags & 1;

            flags = &obj->flags;
            if (on)
            {
                *flags &= 0xFE;
                OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_LEAVE);
            }
        }

        switch (obj->kind)
        {
        case CART_OBJ_BOO:
            if (*flags & 1)
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_POLE:
            if (obj->variant == 1)
                obj->u.pole.drift = (game->scroll.x - cam.x) * 3;
            else
                obj->u.pole.drift = (game->scroll.x - cam.x) * 3 / 2;
            OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_MARIO_DROPPER:
            if (*flags & 1)
            {
                struct CartObj **hero = &game->mario;

                if (cart_obj_overlap(obj, *hero) && !(game->flags & CART_FLAG_STOPPED))
                {
                    cart_game_play_sound(game, 0x46);
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_HURT);
                }
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_LUIGI_DROPPER:
            if (*flags & 1)
            {
                struct CartObj **hero = &game->luigi;

                if (cart_obj_overlap(obj, *hero) && !(game->flags & CART_FLAG_STOPPED))
                {
                    cart_game_play_sound(game, 0x46);
                    OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_HURT);
                }
                OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_GROUND_BAT:
            if (*flags & 1)
            {
                if (cart_obj_overlap(game->objects[i], game->mario))
                    OBJ_CALL(game->mario, update, &game->tileBufs[0], game->gravity, &game->scroll,
                             CART_MSG_HURT);
                if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME))
                {
                    struct CartObj *dead = game->objects[i];

                    if (dead != NULL)
                        OBJ_CALL(dead, destroy, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case CART_OBJ_HOMING_BAT:
            if (*flags & 1)
            {
                if (cart_obj_overlap(game->objects[i], game->mario))
                    OBJ_CALL(game->mario, update, &game->tileBufs[0], game->gravity, &game->scroll,
                             CART_MSG_HURT);
                if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME))
                {
                    struct CartObj *dead = game->objects[i];

                    if (dead != NULL)
                        OBJ_CALL(dead, destroy, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            if (*flags & 1)
            {
                if (obj->variant == 1)
                {
                    u32 r = OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll,
                                     CART_MSG_FRAME);

                    if (r == 1)
                    {
                        struct CartObj *dead = game->objects[i];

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
                                     CART_MSG_FRAME);

                    if (r == 1)
                    {
                        struct CartObj *dead = game->objects[i];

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
        case CART_OBJ_MARIO_SIGN:
            if (*flags & 1 &&
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME))
            {
                if (gCartGame->flags & CART_FLAG_LEVEL_6)
                {
                    s16 value = cart_counter_get(gCartGame->counter);

                    if (value >= gCartLevels[gCartGame->level].diamondGoal)
                        result = 1;
                    else
                        result = 3;
                }
                else
                {
                    s16 value = cart_counter_get(gCartGame->counter);

                    if (value >= gCartLevels[gCartGame->level].diamondGoal)
                        result = 2;
                    else
                        result = 3;
                }
                cart_counter_stop_effect(gCartGame->counter);
            }
            break;
        case CART_OBJ_LUIGI_SIGN:
            if (*flags & 1)
                OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_CHEEP:
            if (*flags & 1)
            {
                struct CartObj **hero = &game->mario;

                if (cart_obj_overlap(obj, *hero))
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_LAMP:
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_BATTERY:
        {
            u32 hit = cart_obj_overlap(obj, game->mario);

            if (hit)
            {
                struct CartObj *dead;

                play_sound(0x49, -1);
                cart_light_grow_to(game->light, 0x10000);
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
        case CART_OBJ_FLAME:
            OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_GUIDE:
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            break;
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct CartObj *o = game->objects[j];

        if (o != NULL)
            OBJ_CALL(o, placeSprite, &game->scroll);
    }
    cart_counter_update(game->counter);
    if (result == 1)
        return 1;
    if (result == 2)
        return 2;
    if (result == 3)
        return 3;
    return 0;
}

/* While the scene's flag allows it, lets the player move the light with the D-pad and, unless he is
 * hurt, turns Mario towards it: sprite kind 0 when it is more than 10 px to the right, 4 above 4 px, 5
 * down to -4 px, else 6. Then puts the light around Mario. */
void cart_game_move_light(struct CartGame *game)
{
    struct Vec2 pos;
    s32 lightX;

    if (game->flags & CART_FLAG_LIGHT_KEYS)
    {
        cart_light_update(game->light, 1);
        if (((game->mario->u.hero.flags ^ HERO_FLAG_HURT) & HERO_FLAG_HURT) != 0)
        {
            lightX = game->light->offset.x >> 8;
            if (lightX > 10)
            {
                cart_obj_set_anim(game->mario, 0);
            }
            else if (lightX > 4)
            {
                cart_obj_set_anim(game->mario, 4);
            }
            else if (lightX > -5)
            {
                cart_obj_set_anim(game->mario, 5);
            }
            else
            {
                cart_obj_set_anim(game->mario, 6);
            }
        }
    }

    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.x;
    pos.y -= game->scroll.y;
    cart_light_follow_mario(game->light, &pos);
}

/* Centres the camera between the two heroes, clamped to the level's width and to 0..96 px vertically. */
void cart_game_center_camera(struct CartGame *game)
{
    s32 dx;
    s32 cam;
    s32 *cam_p;
    s32 limit;
    s32 cam_y;

    dx = game->mario->pos.x - game->luigi->pos.x;
    cam_p = &game->scroll.x;
    cam = game->luigi->pos.x + dx / 2 - 0x7800;
    *cam_p = cam;
    if (cam < 0)
    {
        *cam_p = 0;
    }
    else
    {
        s32 hi = cam >> 8;

        limit = gCartLevels[game->level].width - 1;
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
struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn)
{
    struct CartObj *obj;
    const void *heapTag;

    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        heapTag = gHeapTagCartMario;
        obj = cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, NULL, 0, NULL, CART_MSG_CREATED);
        return obj;
    case CART_OBJ_LUIGI:
        heapTag = gHeapTagCartLuigi;
        obj = cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, NULL, 0, NULL, CART_MSG_CREATED);
        return obj;
    case CART_OBJ_BOO:
        obj = cart_boo_init(heap_new(0x44, 1, gHeapTagCartBoo, 0), spawn, 0);
        return obj;
    case CART_OBJ_POLE:
        obj = cart_pole_init(heap_new(0x40, 1, gHeapTagCartPole, 0), spawn, 0);
        cart_pole_create_sprite(obj);
        return obj;
    case CART_OBJ_MARIO_DROPPER:
        obj = cart_mario_dropper_init(heap_new(0x44, 1, gHeapTagCartMarioDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_DROPPER:
        obj = cart_luigi_dropper_init(heap_new(0x44, 1, gHeapTagCartLuigiDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_GROUND_BAT:
        obj = cart_ground_bat_init(heap_new(0x3C, 1, gHeapTagCartGroundBat, 0), spawn, 0);
        return obj;
    case CART_OBJ_HOMING_BAT:
        obj = cart_homing_bat_init(heap_new(0x3C, 1, gHeapTagCartHomingBat, 0), spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND:
        obj = cart_diamond_init(heap_new(0x38, 1, gHeapTagCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_LATE_DIAMOND:
        /* shares kind 8's heap tag */
        obj = cart_late_diamond_init(heap_new(0x38, 1, gHeapTagCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND_GOAL:
        obj = cart_diamond_goal_init(heap_new(0x38, 1, gHeapTagCartDiamondGoal, 0), spawn, 0);
        return obj;
    case CART_OBJ_MARIO_SIGN:
        obj = cart_mario_sign_init(heap_new(0x3C, 1, gHeapTagCartMarioSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_SIGN:
        obj = cart_luigi_sign_init(heap_new(0x38, 1, gHeapTagCartLuigiSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_CHEEP:
        obj = cart_cheep_init(heap_new(0x40, 1, gHeapTagCartCheep, 0), spawn, 0);
        return obj;
    case CART_OBJ_BATTERY:
        obj = cart_battery_init(heap_new(0x40, 1, gHeapTagCartBattery, 0), spawn, 0);
        return obj;
    case CART_OBJ_LAMP:
        obj = cart_lamp_init(heap_new(0x3C, 1, gHeapTagCartLamp, 0), spawn, 0);
        return obj;
    case CART_OBJ_FLAME:
        obj = cart_flame_init(heap_new(0x38, 1, gHeapTagCartFlame, 0), spawn, 0);
        return obj;
    case CART_OBJ_GUIDE:
        obj = cart_guide_init(heap_new(0x3C, 1, gHeapTagCartGuide, 0), spawn, 0);
        return obj;
    case 3:
    case 10:
    default:
        return NULL;
    }
}

/* Stops the two heroes (active: they stand still and nothing hurts them) or lets them run again with
 * the player's jump keys and the light. */
void cart_game_set_stopped(struct CartGame *game, u32 active)
{
    u16 clearMask = 0xFFEF;
    u16 setMask = 9;
    if (active != 0)
    {
        game->flags = (game->flags & 0xFFF6) | 0x10;
        cart_hero_stop(game->mario);
        cart_hero_stop(game->luigi);
    }
    else
    {
        game->flags = (game->flags | setMask) & clearMask;
        cart_hero_start_run(game->mario);
        cart_hero_start_run(game->luigi);
    }
}

/* Per-frame screen update of the scene: refreshes the object lists and the OAM, scrolls the background
   tile rings to the camera (BG1, BG3, and BG3 at quarter speed when flag 4 is set), writes the BG scroll
   registers, and builds the wave table for the horizontal wobble when the game has a wave amplitude. */
void cart_draw_task_update(struct Task *task)
{
    struct CartGame *game = (struct CartGame *)task->parent;
    u16 *oam;
    s32 x;
    s32 y;
    s32 wave_amp;
    s32 scroll_x;
    u16 phase;
    s32 row;

    sprites_step_anims();
    sprites_draw();
    oam = gSys.oamCur;
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;

    tile_ring_scroll(&game->tileBufs[0], (game->bg1OffsetX + game->scroll.x) >> 8,
                     (game->bg1OffsetY + game->scroll.y) >> 8);
    tile_ring_scroll(&game->tileBufs[1], (game->bg3OffsetX + game->scroll.x) >> 8,
                     (game->bg3OffsetY + game->scroll.y) >> 8);
    if (game->flags & CART_FLAG_BG0)
    {
        tile_ring_scroll(&game->tileBufs[2], (game->bg3OffsetX + game->scroll.x) / 4 >> 8,
                         (game->bg3OffsetY + game->scroll.y) / 4 >> 8);
        x = (game->bg3OffsetX + game->scroll.x) / 4 >> 8;
        REG_BUF_BG0HOFS = x;
        y = (game->bg3OffsetY + game->scroll.y) / 4 >> 8;
        REG_BUF_BG0VOFS = y;
    }

    REG_BUF_BG1HOFS = (game->bg1OffsetX + *(vs32 *)&game->scroll) >> 8;
    REG_BUF_BG1VOFS = (game->bg1OffsetY + game->scroll.y) >> 8;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG3HOFS = (game->bg3OffsetX + *(vs32 *)&game->scroll) >> 8;
    REG_BUF_BG3VOFS = (game->bg3OffsetY + *(vs32 *)&game->scroll.y) >> 8;

    wave_amp = game->waterLine;
    scroll_x = game->scroll.x >> 8;
    if (wave_amp != 0)
    {
        gCartLines->wavePhase += 4;
        phase = gCartLines->wavePhase;
        gCartLines->surfaceY = ((gSineTable[(phase >> 1) & 0xFF] / 0x40) * 2 + (wave_amp << 8)) >> 8;
        MEM_FILL(0, (void *)(u32)gCartLines->surfaceY, 0x1C8);
        for (row = gCartLines->surfaceY; row < 0xA0; row++)
        {
            gCartLines->waveScroll[row] = scroll_x + (gCosineTable[phase & 0xFF] / 0x40 >> 7);
            phase += 4;
        }
    }
}

/* Update of a hero: hurt, he shows the hurt sprite (kind 0x28 or 0x29), keeps his flag for 100 frames
 * and costs 3 on the counter; at the end of the level he jumps. Everything else is cart_hero_move's. */
u32 cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    int notHurt;
    switch (msg)
    {
    case CART_MSG_CREATED:
        OBJ_CALL(hero, showSprite);
        break;

    case 2:
        break;

    case CART_MSG_HURT:
    {
        struct Sprite *sprite;
        u16 hurtFlag;
        notHurt = hero->u.hero.flags ^ HERO_FLAG_HURT;
        if ((((u16)notHurt) & HERO_FLAG_HURT) != 0)
        {
            hurtFlag = HERO_FLAG_HURT;
            hero->u.hero.flags = hero->u.hero.flags | hurtFlag;
            hero->u.hero.hurtTimer = 100;
            sprite = cart_obj_get_sprite(hero);
            hero->u.hero.savedAnim = sprite->anim;
            if (hero->kind == 0)
            {
                cart_obj_set_anim(hero, 0x28);
            }
            else
            {
                cart_obj_set_anim(hero, 0x29);
            }
            cart_counter_add(gCartGame->counter, -3);
        }
        break;
    }

    case CART_MSG_PAST_SIGN:
        hero->state = 8;
        break;

    case CART_MSG_LEVEL_END:
        hero->speedY = -1000;
        hero->state = 2;
        break;

    default:
        return cart_hero_move(hero, ground, gravity, scroll);
    }

    return 0;
}

// Per-frame update of a scene hero's body: it jumps when the jump key is down and it stands on the
// floor, falls back to the floor, slides down a slope too steep to stand on, and flashes while hurt.
// It moves the hero by its speed and ticks the child object the hero carries.
u32 cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;
    s32 timer;

    switch (hero->state)
    {
    case 0:
    case 9:
        break;
    case HERO_STATE_GROUND:
        if (gCartGame->flags & CART_FLAG_JUMP_KEYS)
        {
            if (hero->kind == 0)
            {
                if (!(hero->u.hero.flags & HERO_FLAG_NO_JUMP))
                {
                    if (gSys.keys[0].pressed & A_BUTTON)
                        hero->u.hero.flags |= HERO_FLAG_JUMP_HELD;
                    else
                        hero->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
                }
            }
            else if (hero->kind == 1)
            {
                if (!(hero->u.hero.flags & HERO_FLAG_NO_JUMP))
                {
                    if (gSys.keys[0].pressed & B_BUTTON)
                        hero->u.hero.flags |= HERO_FLAG_JUMP_HELD;
                    else
                        hero->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
                }
            }
        }
        if (hero->u.hero.flags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(0x69, -1);
            hero->speedY = -gCartGame->jumpSpeed;
            hero->state = HERO_STATE_AIR;
        }
        else
        {
            hero->pos.y = hero->u.hero.floorY;
            hero->speedY = 0;
            if (hero->kind == 0)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
            else if (hero->kind == 1)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - 0x400, hero->pos.x + 0x400);
            cart_obj_get_sprite(hero)->rotation = angle << 8;
        }
        break;
    case HERO_STATE_AIR:
        if (hero->pos.y >= hero->u.hero.floorY)
        {
            s32 slope;

            hero->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
            if (hero->kind == 0)
                cart_light_start_wobble(gCartGame->light, hero->speedY);
            slope = tile_ring_ground_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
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
        cart_obj_get_sprite(hero)->rotation = hero->sprite->rotation - 0x100;
        break;
    case 5:
        hero->state = 6;
        break;
    case 8:
    {
        s32 floorY;

        cart_obj_get_sprite(hero)->rotation = 0;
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
    cart_hero_move_by_speed(hero, (u32)ground, gravity);
    if (cart_obj_get_sprite(hero) != NULL && (hero->u.hero.flags & HERO_FLAG_HURT))
    {
        if (hero->u.hero.child != NULL)
        {
            if (OBJ_CALL(hero->u.hero.child, update, ground, gravity, scroll, CART_MSG_FRAME) != 0)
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
            hero->u.hero.flags &= ~HERO_FLAG_HURT;
            cart_obj_get_sprite(hero)->flags.bits.hidden = 0;
        }
        else if (timer <= 0x45)
        {
            cart_obj_set_anim(hero, hero->u.hero.savedAnim);
            /* the hero blinks: its sprite's refresh flag (the old view called it "hidden") flips every 8
             * frames */
            if (hero->u.hero.hurtTimer & 8)
                cart_obj_get_sprite(hero)->flags.bits.hidden = 0;
            else
                cart_obj_get_sprite(hero)->flags.bits.hidden = 1;
        }
    }
    return 0;
}

/* Update of the dropper on Mario's ground: near the screen it waits until it is at most 0x81 px right
 * of Mario, shakes for 15 frames (sprite kind 0x19), then falls (kind 0x1A) to the ground under it.
 * Landing plays sound 0x38, makes the light wobble with the fall speed and shows the dust for 20
 * frames. */
u32 cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg)
{
    s32 dist_x;
    s32 groundY;
    s32 accel;

    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = DROP_STATE_ARMED;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.dropper.dust->flags.bits.hidden = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        groundY = tile_ring_ground_y(ground, obj->pos.x);
        obj->u.dropper.groundY = (groundY << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->pos.x - gCartGame->mario->pos.x;
            if (dist_x <= 0x81FF)
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.dropper.timer > 0)
            {
                break;
            }
            cart_obj_set_anim(obj, 0x1A);
            obj->speedX += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->speedY += accel;
            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                play_sound(0x38, -1);
                cart_obj_get_sprite(obj)->priority.bits.prio0 = obj->priority;
                cart_obj_get_sprite(obj)->priority.bits.prio1 = obj->priority;
                cart_obj_get_sprite(obj)->priority.bits.prio2 = obj->priority;
                obj->u.dropper.dust->flags.bits.hidden = 0;
                cart_light_start_wobble(gCartGame->light, obj->speedY);
                obj->u.dropper.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
            {
                break;
            }
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}

/* Update of the dropper on Luigi's ground: the same as cart_mario_dropper_update for Luigi, without the light's
 * wobble. */
u32 cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg)
{
    s32 dist_x;
    s32 groundY;
    s32 accel;

    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = DROP_STATE_ARMED;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.dropper.dust->flags.bits.hidden = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        groundY = tile_ring_ground_y(ground, obj->pos.x);
        obj->u.dropper.groundY = (groundY << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->pos.x - gCartGame->luigi->pos.x;
            if (dist_x <= 0x81FF)
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.dropper.timer > 0)
            {
                break;
            }
            cart_obj_set_anim(obj, 0x1A);
            obj->speedX += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->speedY += accel;
            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                play_sound(0x38, -1);
                obj->u.dropper.dust->flags.bits.hidden = 0;
                obj->u.dropper.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
            {
                break;
            }
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}
