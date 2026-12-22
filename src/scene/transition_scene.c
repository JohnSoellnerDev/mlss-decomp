/* Transition scene: camera and water effects, the transition scene task with its spawned
 * objects, banners and children, plus sprite helpers and near-screen flags. */

#include "global.h"
#include "struct/vec.h"
#include "struct/sys.h"
#include "struct/cart_mode.h"
#include "struct/vtable.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "effect/effect_scene.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "scene/transition_scene.h"
#include "system/agb_main.h"
#include "gfx/sprite_parts.h"
#include "minigame/jump_rope.h"
#include "scene/sprite_nodes.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "actor/pickup_steps.h"
#include "struct/tile_ring.h"
#include "struct/cart_obj.h"
#include "struct/task.h"

struct OldCartEndBanner;
struct OldCartCounter;
struct OldCartTitle;
struct OldCartLight;
struct CartStep;
struct CartObj;

/* The first transition scene (old_cart_game_init builds it, old_cart_game_destroy tears it down).
 * Below its water line the hblank handlers swap in a darker palette and shift BG1 by a per-line
 * wave offset. Positions and scrolls are 24.8 fixed point. */
struct OldCartGame
{
    struct Task task;
    struct TileRing tileBufs[3]; /* BG1 (Mario's ground), BG3 (Luigi's ground), BG0 */
    s32 bg1OffsetX; /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;
    struct CartObj *objects[256];
    struct CartObj *mario; /* the one in the lead */
    struct CartObj *luigi;
    s16 gravity; /* passed to every object's update */
    u8 filler1CA2[2];
    struct Vec2 scroll; /* BG1's */
    u8 filler1CAC[4];
    u16 unk1CB0;
    u8 unk1CB2;
    u8 unk1CB3;
    u16 flags;
    u8 filler1CB6[2];
    struct OldCartCounter *counter;
    struct OldCartLight *light;
    u16 unk1CC0;
    s16 waterLine;           /* scanline; 0: no water */
    u16 waterPalette[0x40];  /* used below the water line: the scene's palette halved */
    u16 waveOffsets[0xA0];   /* added to BG1's horizontal scroll, per scanline */
    u16 wavePhase;           /* +2 each frame */
    u8 filler1E86[2];
    struct OldCartTitle *title;
    struct OldCartEndBanner *endBanner;
    struct DialogWindow *window;
    struct CartStep *step; /* the step running now */
    u16 heroSpeed;           /* the level's walkSpeed */
    u16 heroSlowSpeed;       /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed;           /* upward speed a jump starts with */
    u8 filler1EA0[2];
    u8 level;                /* index into gOldCartLevels (gCartMode & 0x1F) */
    u8 filler1EA3;
    struct Task *drawTask; /* runs old_cart_draw_task_update */
};

extern struct OldCartGame *gOldCartGame;

struct Sprite;

struct OldCartLine
{
    u16 scrollX;               /* BG2HOFS */
    u16 scrollY;               /* BG2VOFS */
    u16 blend;               /* BLDALPHA: EVA | EVB << 8 */
    u16 unk6;
};

#define OLD_CART_LIGHT_ON 1      /* the lines give BG2's scroll and blend */
#define OLD_CART_LIGHT_GROWING 4 /* scale grows towards targetScale, else it shrinks */

/* The circle of light around Mario in the first transition scene, which BG2 draws scanline by scanline
 * (old_cart_irq_hblank). The second scene's struct CartLight is the same without the lines. 24.8 fixed point. */
struct OldCartLight
{
    struct OldCartLine lines[0xA0];
    struct Vec2 scroll; /* minus the centre */
    struct Vec2 offset; /* the centre, from the hero; the D-pad moves it */
    s16 wobbleX;        /* added to the offset each frame of the wobble */
    u8 filler512[2];
    u16 wobbleY;
    u8 filler516[2];
    u16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler51A[2];
    s16 unk51C; /* copy of wobbleY */
    u8 filler51E[2];
    u16 unk520;
    u8 filler522[2];
    struct Sprite *sprite;

    union
    {
        s16 half;
        u8 byte;
    } flags; /* CAM_FLAG_* */

    s32 radius; /* pixels */
    s32 scale;  /* 16.16 */
    s32 targetScale;
    s32 scaleStep;
    s32 unk53C;
};

struct OldCartLines
{
    s16 waterLine;               /* first scanline of the water effect (water line plus its bob) */
    u16 barLines; /* height of the black bars at the top and bottom of the screen, scanlines */
    struct OldCartLine lines[0xA0]; /* per scanline: BG2HOFS, BG2VOFS, BLDALPHA */
};

extern struct OldCartLines *gOldCartLines;
extern const u8 gOldCartGameClass[];

extern const u8 gOldCartDrawTaskClass[];
extern const u8 gHeapTagOldCartDrawTask[];
extern const u8 gHeapTagOldCartUnpack[];
extern const u8 gHeapTagOldCartLight[];
extern const u8 gHeapTagOldCartCounter[];
extern const u8 gHeapTagOldCartLines[];
extern const u8 gHeapTagOldCartStep[];
extern const struct CartLevel gOldCartLevels[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Sets up a camera (struct OldCartLight) in a freshly allocated block: zeroes the scroll and
   wobble state, then fills the hblank line table (the block's first 0x500 bytes, one
   OldCartLine per scanline) with the fade for the current game mode. */
void *old_cart_light_init(void *obj)
{
    struct OldCartLight *cam = obj;
    struct OldCartLine *lines;
    s32 i;

    cam->scroll.x = 0;
    cam->scroll.y = 0;
    cam->offset.x = 0;
    cam->offset.y = -0x6400;
    cam->wobbleX = 0;
    cam->wobbleY = 0;
    cam->wobblePhase = 0;
    cam->unk51C = 0;
    cam->unk520 = 0;
    cam->sprite = NULL;
    cam->flags.half = 0;
    cam->radius = 0x50;
    cam->scale = 0x10000;
    cam->unk53C = 0;
    cam->targetScale = cam->scale;

    lines = cam->lines;
    for (i = 0; i < 0xA0; i++)
    {
        lines[i].scrollX = 0;
        lines[i].scrollY = i;
        if (gCartMode.shade > 1)
        {
            /* fade-in: alpha falls off with the distance from the middle line (0x50) */
            s32 dist = i - 0x50;

            if (dist < 0)
            {
                dist = -dist;
            }
            lines[i].blend = ((0x10 - dist / 5) << 8) | 0x10;
        }
        else if (gCartMode.shade == 1)
        {
            s32 fade = gCartMode.alpha;

            lines[i].blend = fade | ((0x10 - fade) << 8);
        }
        else
        {
            lines[i].blend = 0;
        }
    }
    return cam;
}

/* Moves the light 4 px a frame with the held D-pad. */
void old_cart_light_move_by_keys(struct OldCartLight *cam)
{
    if (gSys.keys[0].held & 0x10)
        cam->offset.x += 0x400;
    if (gSys.keys[0].held & 0x20)
        cam->offset.x -= 0x400;
    if (gSys.keys[0].held & 0x80)
        cam->offset.y += 0x400;
    if (gSys.keys[0].held & 0x40)
        cam->offset.y -= 0x400;
}

/* Moves the light with the D-pad and, while it is on and enable is set, lets it grow to its target
 * scale or shrink by 0x20 a frame. */
void old_cart_light_update(struct OldCartLight *cam, u8 enable)
{
    old_cart_light_move_by_keys(cam);
    if ((cam->flags.half & OLD_CART_LIGHT_ON) != 0 && enable != 0)
    {
        if ((cam->flags.half & OLD_CART_LIGHT_GROWING) != 0)
        {
            cam->scale += cam->scaleStep;
            if (cam->scale >= cam->targetScale)
            {
                cam->scale = cam->targetScale;
                cam->flags.half &= ~OLD_CART_LIGHT_GROWING;
            }
        }
        else
        {
            cam->scale -= 0x20;
            if (cam->scale < 0)
            {
                cam->scale = 0;
            }
        }
    }
}

/* Camera update for a followed point: clamps the camera offset so the point plus the offset stays on screen,
   runs the vertical wobble (old_cart_light_start_wobble) along a cosine until its phase passes 0xFF, sets the
   scroll to -(point + offset) and, during vblank, rebuilds the per-line table. */
void old_cart_light_follow_mario(struct OldCartLight *cam, struct Vec2 *target)
{
    s32 x = cam->offset.x + target->x;
    s32 y = cam->offset.y + target->y;
    u16 phase;
    s32 step;
    s32 nextPhase;

    if (x > SCREEN_WIDTH << 8)
    {
        cam->offset.x = (SCREEN_WIDTH << 8) - target->x;
    }
    else if (x < 0)
    {
        cam->offset.x = -target->x;
    }
    if (y > SCREEN_HEIGHT << 8)
    {
        cam->offset.y = (SCREEN_HEIGHT << 8) - target->y;
    }
    else if (y < 0)
    {
        cam->offset.y = -target->y;
    }
    phase = cam->wobblePhase;
    if ((s16)cam->wobblePhase > 0)
    {
        nextPhase = phase + 0xC;
        cam->wobblePhase = nextPhase;
        if ((s16)nextPhase > 0xFF)
        {
            cam->wobblePhase = 0;
        }
        step = (gCosineTable[(u8)cam->wobblePhase] / 0x40) * 3;
        cam->unk51C = step;
        cam->wobbleY = step;
        cam->offset.x += cam->wobbleX;
        cam->offset.y += (s16)cam->wobbleY;
    }
    cam->scroll.x = -(target->x + cam->offset.x);
    cam->scroll.y = -(target->y + cam->offset.y);
    if (REG_VCOUNT >= SCREEN_HEIGHT)
    {
        old_cart_light_build_rows(cam, target);
    }
}

/* Builds the per-scanline window table for a circular window of radius
   cam->scale around the point pos, offset by the camera. Scanlines outside
   the circle are masked; inside, each line gets its left and right edges.
   The table is written over cam, which holds it as OldCartLine entries. */
void old_cart_light_build_rows(struct OldCartLight *cam, struct Vec2 *pos)
{
    s32 cx = (pos->x + cam->offset.x) >> 8;
    s32 cy = (pos->y + cam->offset.y) >> 8;
    s32 r = (cam->radius * (cam->scale / 256)) / 256;
    s32 i;
    struct OldCartLine *lines = cam->lines;

    for (i = 0; i < 0xA0; i++)
    {
        if (i < cy - r || i > cy + r)
        {
            lines[i].scrollX = 0;
            lines[i].scrollY = 0x80 - i;
        }
        else
        {
            s32 dy = i - cy;
            s32 halfWidth = SQRT(r * r - dy * dy);
            lines[i].scrollX = 0x80 - cx;
            lines[i].scrollY = halfWidth - i;
        }
    }
}

/* Sets the camera's zoom factor, which scales the window radius for the range test and the line table. */
void old_cart_light_set_radius(struct OldCartLight *cam, s32 factor)
{
    cam->radius = factor;
}

/* Starts to grow the light to the given scale, in ten frames. */
void old_cart_light_grow_to(struct OldCartLight *cam, s32 radius)
{
    cam->flags.half |= OLD_CART_LIGHT_GROWING;
    cam->targetScale = radius;
    cam->scaleStep = (radius - cam->scale) / 10;
}

/* Builds the camera's line table as if the target were at the origin (0, 0). */
void old_cart_light_build_rows_at_origin(struct OldCartLight *cam)
{
    struct Vec2 origin;

    origin.y = 0;
    origin.x = 0;
    old_cart_light_build_rows(cam, &origin);
}

/* Turns the light off: BG2's scroll and blend are no longer set per line. */
void old_cart_light_turn_off(struct OldCartLight *cam)
{
    cam->flags.half &= ~OLD_CART_LIGHT_ON;
}

/* Turns the light on: the hblank handlers take BG2's scroll and the blend per line from
 * gOldCartLines. */
void old_cart_light_turn_on(struct OldCartLight *cam)
{
    cam->flags.half |= OLD_CART_LIGHT_ON;
}

/* Starts a vertical wobble of the light (old_cart_light_follow_mario runs it), first step `step`. */
void old_cart_light_start_wobble(struct OldCartLight *cam, s32 step)
{
    cam->wobblePhase = 1;
    cam->wobbleY = step;
}

/* Returns 1 when the target point lies within three quarters of the camera's window radius
   (scaled by its factor) from the origin point, offset by the camera's pan; 0 otherwise. */
s32 old_cart_light_hits(struct OldCartLight *cam, struct Vec2 *target, struct Vec2 *origin)
{
    s32 originX;
    s32 originY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 dist;
    s32 *factor;

    originX = origin->x + cam->offset.x;
    originY = origin->y + cam->offset.y;
    dx = target->x - originX;
    dy = target->y - originY;
    dist = SQRT(dx * dx + dy * dy);
    factor = &cam->radius;
    radius = cam->scale / 0x100 * *factor;
    radius = (radius * 3) / 4;
    if (dist < radius)
    {
        return 1;
    }
    return 0;
}

void old_cart_light_set(struct OldCartLight *cam, struct Vec2 *target, struct Vec2 *anchor, s32 zoom)
{
    /* Sets the camera's zoom and makes its offset relative to the anchor point: the offset becomes
       target - anchor, the line table is rebuilt around the anchor and scrolling is enabled. */
    struct Vec2 *offset;

    cam->radius = zoom;
    offset = &cam->offset;
    *offset = *anchor;
    offset->x = target->x - offset->x;
    cam->offset.y = target->y - cam->offset.y;
    old_cart_light_build_rows(cam, anchor);
    old_cart_light_turn_on(cam);
}

// Empty callback slot: does nothing. Its caller isn't identified yet, so it keeps the address-based name.
void old_cart_light_nop(void)
{
}

/* Frees a camera object: releases the sub-object it holds, and frees the camera itself when bit 0 of
   flags is set. */
void old_cart_light_destroy(struct OldCartLight *cam, u32 flags)
{
    if (cam->sprite != NULL)
    {
        sprite_delete(cam->sprite);
    }
    if ((flags & 1) != 0)
    {
        heap_delete(cam);
    }
}

/* Per-frame update of the scene's water effect: copies the three BG tilemap buffers to VRAM,
   resets BG2's scroll, and while there is a water line, bobs it with the wave phase and fills
   the per-scanline wave offsets from the water line down to the bottom of the screen. */
void old_cart_irq_vblank(void)
{
    u16 phase;
    s32 line;

    tile_ring_copy_to_vram(&gOldCartGame->tileBufs[0]);
    tile_ring_copy_to_vram(&gOldCartGame->tileBufs[1]);
    tile_ring_copy_to_vram(&gOldCartGame->tileBufs[2]);
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0;
    gSys.bgPalDirty |= 0xF;
    if (gOldCartGame->waterLine != 0)
    {
        gOldCartGame->wavePhase += 2;
        gOldCartLines->waterLine =
            ((gSineTable[(gOldCartGame->wavePhase / 2) & 0xFF] / 64) * 2 + (gOldCartGame->waterLine << 8)) >>
            8;
        phase = gOldCartGame->wavePhase;
        for (line = gOldCartLines->waterLine; line < 0xA0; line++)
        {
            gOldCartGame->waveOffsets[line] = (gCosineTable[phase & 0xFF] / 64) >> 8;
            phase++;
        }
    }
}

/* HBlank handler of the first transition scene: below the water line it DMAs the dark palette into BG
 * palette RAM and adds the line's wave offset to BG1's scroll. BG2 gets a flat scroll or, while the
 * light is on, its scroll and blend from the line table. Like old_cart_irq_hblank_bars without the black
 * bars. */
void old_cart_irq_hblank(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        if (gOldCartGame->waterLine != 0 && scanline >= gOldCartLines->waterLine)
        {
            DmaCopy32(0, gOldCartGame->waterPalette, BG_PLTT, 0x80);
            REG_BG1HOFS = (gOldCartGame->scroll.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }
        if (((gOldCartGame->light->flags.byte ^ OLD_CART_LIGHT_ON) & OLD_CART_LIGHT_ON) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = gOldCartLines->lines[scanline].scrollX;
            REG_BG2VOFS = gOldCartLines->lines[scanline].scrollY;
            REG_BLDALPHA = gOldCartLines->lines[scanline].blend;
        }
    }
}

/* old_cart_irq_hblank with black bars: the top and bottom lines (gOldCartLines->barLines each) are darkened
 * to black, the lines in between blend BG2 over the rest. */
void old_cart_irq_hblank_bars(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        if (gOldCartGame->waterLine != 0 && scanline >= gOldCartLines->waterLine)
        {
            DmaCopy32(0, gOldCartGame->waterPalette, BG_PLTT, 0x80);
            REG_BG1HOFS = (gOldCartGame->scroll.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }
        if (scanline <= (s16)gOldCartLines->barLines)
        {
            REG_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
            REG_BLDY = 0x1F;
        }
        else if (scanline > 0xA0 - (s16)gOldCartLines->barLines)
        {
            REG_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
            REG_BLDY = 0x1F;
        }
        else if (((gOldCartGame->light->flags.byte ^ OLD_CART_LIGHT_ON) & OLD_CART_LIGHT_ON) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = gOldCartLines->lines[scanline].scrollX;
            REG_BG2VOFS = gOldCartLines->lines[scanline].scrollY;
            REG_BLDALPHA = gOldCartLines->lines[scanline].blend;
            REG_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                         BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
        }
    }
}

/* 1 when the boxes of two objects overlap (width x height px, centred on their positions). */
u32 old_cart_obj_overlap(struct CartObj *a, struct CartObj *b)
{
    s32 halfWidthA;
    s32 halfHeightA;
    s32 halfWidthB;
    s32 halfHeightB;
    s16 topA;
    s16 topB;
    s32 dx;
    s16 dy;

    halfWidthA = a->width >> 1;
    halfHeightA = a->height >> 1;
    halfWidthB = b->width >> 1;
    halfHeightB = b->height >> 1;
    dx = ((u32)((a->pos.x > b->pos.x)   ? a->pos.x - b->pos.x
                : (a->pos.x < b->pos.x) ? b->pos.x - a->pos.x
                                        : 0)
          << 8) >>
         16;
    topA = (a->pos.y >> 8) - halfHeightA;
    topB = (b->pos.y >> 8) - halfHeightB;
    dy = (topA > topB) ? topA - topB : (topA < topB) ? topB - topA : 0;
    if ((s16)dx > halfWidthA + halfWidthB)
    {
        return 0;
    }
    if (dy > halfHeightA + halfHeightB)
    {
        return 0;
    }
    return 1;
}

/* doubles each channel of colour v, clamped to 0x1F */
static inline u16 palette_scale2(u16 v)
{
    u32 b = ((v >> 10) & 0x1F) << 1;
    u32 g;
    u32 r;

    if (b > 0x1F)
        b = 0x1F;
    g = ((v >> 5) & 0x1F) << 1;
    if (g > 0x1F)
        g = 0x1F;
    r = (v & 0x1F) << 1;
    if (r > 0x1F)
        r = 0x1F;
    return r | (g << 5) | (b << 10);
}

/* the colour at *c with its fields shifted (blue up, green and red down), reading *c for each field */
static inline u16 palette_half(const u16 *c)
{
    u16 b = (*c & 0xFC00) << 1;
    u16 g = (*c & 0x3E0) >> 1;
    u16 r = (*c & 0x1F) >> 1;

    return (b & 0xFC00) | (g & 0x3E0) | (r & 0x1F);
}

/* the transition scene's score sprite group into *slot */
static inline void transition_score_create(struct OldCartCounter **slot)
{
    *slot = old_cart_counter_init(heap_new(0x20, 1, gHeapTagOldCartCounter, 0));
}

/* creates the transition scene's child task (class gOldCartDrawTaskClass) into *slot */
static inline void transition_task_create(struct Task **slot, struct Task *scene)
{
    struct Task *task = heap_new(sizeof(struct Task), 1, gHeapTagOldCartDrawTask, 0);

    ((void (*)(void *, u8, const void *))task_insert)(task, 8, gHeapTagOldCartDrawTask);
    task->vtable = gOldCartDrawTaskClass;
    *slot = task;
    task->parent = scene;
}

/* creates the transition scene's class gOldCartSetupStepClass object into *slot */
static inline void transition_phaz_create(struct CartStep **slot)
{
    struct CartStep *obj = heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartStep, 0);

    old_cart_step_init(obj);
    obj->klass = &gOldCartSetupStepClass;
    *slot = obj;
}

/* Sets up the transition scene task: clears its fields, creates its child task, sets the blend and
   display shadows, unpacks its tiles into VRAM, loads the palette with every channel doubled, keeps
   a shifted copy of the first 64 colours, creates its camera, score sprites, hblank line table and
   phase object, and fills the hblank lines. */
struct OldCartGame *old_cart_game_init(struct OldCartGame *game, u8 kind, const u8 *tag)
{
    const u8 *src;
    void *buf;
    s32 i;
    s32 j;
    s32 k;
    struct OldCartLight **cam;

    task_insert(&game->task, kind, tag);
    game->task.vtable = gOldCartGameClass;
    tile_ring_clear_buffers(&game->tileBufs[0]);
    tile_ring_clear_buffers(&game->tileBufs[1]);
    tile_ring_clear_buffers(&game->tileBufs[2]);
    game->level = gCartMode.level;
    game->heroSpeed = gOldCartLevels[game->level].walkSpeed;
    game->heroSlowSpeed = gOldCartLevels[game->level].walkSpeed - 0x64;
    game->startGravity = 0x12;
    game->jumpSpeed = 0x28A;
    game->unk1CB2 = 0;
    game->unk1CB3 = 0;
    game->light = NULL;
    game->unk1CC0 = 0;
    game->mario = NULL;
    game->luigi = NULL;
    game->title = NULL;
    game->endBanner = NULL;
    game->flags = 0;
    transition_task_create(&game->drawTask, &game->task);
    gOldCartGame = game;

    REG_BUF_BLDCNT = 0xDF;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = 0x1F;
    *(vu16 *)0x04000054 = REG_BUF_BLDY;
    *(vu16 *)0x04000000 = REG_BUF_DISPCNT & 0xFBFF;
    REG_BUF_DISPCNT |= 0x1B40;
    /* BG0-BG3 control shadows */
    REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(30);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(20);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(18) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(17);

    src = gCartTilesPack + 0x81F4;
    buf = heap_new_array(read_packed_length(src), 1, gHeapTagOldCartUnpack, 0);
    gRamDecompressRoutine(src, buf);
    CpuFastCopy(buf, (void *)0x06000000, 0x8000);
    if (buf != NULL)
    {
        heap_delete_array(buf);
    }
    /* the palette shadow at 0x02000080 */
    CpuFastCopy(gCartPalette, BG_PALETTE(0), 0x200);
    BG_PALETTE(0)[0] = 0;
    for (i = 0; i < 0x80; i++)
    {
        u16 *c = &((u16 *)BG_PLTT_BUF)[i];
        *c = palette_scale2(*c);
    }

    CpuFastCopy(gCartDarknessMap, (void *)0x06009000, 0x1000);
    gSys.bgPalDirty |= 0xFF;
    for (j = 0; j < 0x40; j++)
    {
        game->waterPalette[j] = palette_half(&gCartPalette[j]);
    }
    cam = &game->light;

    *cam = old_cart_light_init(heap_new(sizeof(struct OldCartLight), 0, gHeapTagOldCartLight, 0));
    gSys.oamSwap = 1;
    transition_score_create(&game->counter);
    gOldCartLines = heap_alloc_block(1, sizeof(struct OldCartLines), gHeapTagOldCartLines);
    transition_phaz_create(&game->step);
    for (k = 0; k < 0xA0; k++)
    {
        gOldCartLines->lines[k].scrollX = 0;
        gOldCartLines->lines[k].scrollY = 0x80;
        gOldCartLines->lines[k].blend = 0;
    }
    return game;
}

/* Tears down the transition scene (its destructor): stops music slot 0, turns the hblank
   interrupt and its handler off, frees the scene's objects, score sprites, child task, camera
   and hblank line table, resumes the task it paused (task_resume), frees its tile buffers
   and removes its own task. */
void old_cart_game_destroy(struct OldCartGame *scene, u32 task)
{
    s32 i;
    void *child;
    struct OldCartLight *cam;

    scene->task.vtable = gOldCartGameClass;
    music_stop(0);
    set_irq_callback(2, NULL);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(IRQ_SLOT_HBLANK, NULL);
    old_cart_game_free_level(scene);
    child = scene->counter;
    if (child != NULL)
    {
        old_cart_counter_destroy(child, 3);
    }
    child = scene->drawTask;
    if (child != NULL)
    {
        task_remove(child, 3);
    }
    cam = scene->light;
    if (cam != NULL)
    {
        old_cart_light_destroy(cam, 3);
    }
    heap_free(gOldCartLines);
    gSys.bgPalDirty = 0xFFFF;
    gSys.oamSwap = 0;
    task_resume(scene->task.parent);
    minigame_free_sprites();
    for (i = 2; i >= 0; i--)
        tile_ring_destroy(&scene->tileBufs[i], 2);
    task_remove(&scene->task, task);
}

extern const u8 gSlotTable[];
struct TileRing;
extern const u8 gHeapTagOldCartMario[];
extern const u8 gHeapTagOldCartLuigi[];
extern const u8 gHeapTagOldCartBoo[];
extern const u8 gHeapTagOldCartPole[];
extern const u8 gHeapTagOldCartMarioDropper[];
extern const u8 gHeapTagOldCartLuigiDropper[];
extern const u8 gHeapTagOldCartGroundBat[];
extern const u8 gHeapTagOldCartHomingBat[];
extern const u8 gHeapTagOldCartDiamond[];
extern const u8 gHeapTagOldCartDiamondGoal[];
extern const u8 gHeapTagOldCartMarioSign[];
extern const u8 gHeapTagOldCartLuigiSign[];
extern const u8 gHeapTagOldCartCheep[];
extern const u8 gHeapTagOldCartBattery[];
extern const u8 gHeapTagOldCartLamp[];
extern const u8 gHeapTagOldCartFlame[];

/* States of the class-E7e0 dropping object (old_cart_mario_dropper_update). */
enum DropState
{
    OLD_DROPPER_IDLE, /* inactive, nothing to do */
    OLD_DROPPER_WAIT, /* hangs until the lead character comes near */
    OLD_DROPPER_FALL, /* short wind-up, then falls under gravity */
    OLD_DROPPER_LANDED, /* landing sprite shown for a moment */
    OLD_DROPPER_DONE /* landed and settled */
};

extern const u8 gHeapTagOldCartTitle[];
extern const u8 gHeapTagOldCartGoalBanner[];

/* Starts a scene for its level: resets the scrolling and the layer state, spawns one object per
   record of the level's setup (up to 256; the list ends at a record whose first word is 0) and
   clears the rest, uploads the three background maps into their tile buffers, creates the banner
   and group objects, and clears the window. Levels above 3 clear the game-mode bit 5. */
void old_cart_game_load_level(struct OldCartGame *scene)
{
    const struct CartSpawn *spawn;
    s32 i;

    scene->bg1OffsetX = 0;
    scene->bg1OffsetY = 0;
    scene->bg3OffsetX = 0;
    scene->bg3OffsetY = 0;
    scene->gravity = scene->startGravity;
    scene->scroll.x = 0;
    scene->scroll.y = 0;
    scene->unk1CB0 = 0;
    scene->waterLine = gOldCartLevels[scene->level].waterLine;

    spawn = gOldCartLevels[scene->level].spawns;
    for (i = 0; i < 0x100 && *(u32 *)spawn != 0; i++)
    {
        scene->objects[i] = old_cart_obj_create(scene, spawn);
        spawn++;
    }
    for (; i < 0x100; i++)
        scene->objects[i] = NULL;

    scene->mario = scene->objects[0];
    scene->luigi = scene->objects[1];

    tile_ring_init_packed(&scene->tileBufs[0], gOldCartLevels[scene->level].mapA,
                          gOldCartLevels[scene->level].width << 5, 0x20, 0, 0, 0x0600A000,
                          gOldCartLevels[scene->level].surfacesA);
    tile_ring_init_packed(&scene->tileBufs[1], gOldCartLevels[scene->level].mapB,
                          gOldCartLevels[scene->level].width << 5, 0x20, 0, 0, 0x06008800,
                          gOldCartLevels[scene->level].surfacesB);
    tile_ring_init_packed(&scene->tileBufs[2], gOldCartLevels[scene->level].mapBack, 0x60, 0x20, 0, 0,
                          0x0600F000, NULL);

    STORE_NEW(scene->title, old_cart_title_init(heap_new(0x4C, 1, gHeapTagOldCartTitle, 0)));
    STORE_NEW(scene->endBanner, old_cart_end_banner_init(heap_new(0x60, 1, gHeapTagOldCartGoalBanner, 0)));
    scene->window = NULL;

    if (scene->level > 3)
        gCartMode.bg2On = 0;
}

/* Frees everything the transition scene owns: each pooled object through its class's
   destructor, then the banner, the nine-sprite group, the text window and the three tile
   buffer sets' tiles. */
void old_cart_game_free_level(struct OldCartGame *scene)
{
    s32 j;
    struct CartObj *obj;
    s32 i;

    for (i = 0; i < 0x100; i++)
    {
        obj = scene->objects[i];
        if (obj != NULL)
            OBJ_CALL(obj, destroy, 3);
        scene->objects[i] = NULL;
    }

    if (scene->title != NULL)
    {
        old_cart_title_destroy(scene->title, 3);
        scene->title = NULL;
    }
    if (scene->endBanner != NULL)
    {
        old_cart_end_banner_destroy(scene->endBanner, 3);
        scene->endBanner = NULL;
    }
    if (scene->window != NULL)
    {
        window_destroy(scene->window, 3);
        scene->window = NULL;
    }
    for (j = 0; j < 3; j++)
        tile_ring_free_buffers(&scene->tileBufs[j]);
}

s32 old_cart_game_update_objects(struct OldCartGame *game)
{
    s32 result;
    struct Vec2 cam;
    struct Vec2 pos;
    s32 i;
    s32 j;
    s32 dx;

    result = 0;
    cam = game->scroll;
    dx = game->mario->pos.x - game->luigi->pos.x;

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
    old_cart_game_center_camera(game);
    {
        struct CartObj **hero = &game->mario;
        u32 mode;
        u32 follow;

        OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
        mode = game->flags;
        follow = 1;
        follow &= mode;
        if (follow)
        {
            old_cart_light_update(game->light, gCartMode.lightMoves);
            if (((*hero)->u.hero.flags ^ HERO_FLAG_HURT) & 1)
            {
                s32 v = game->light->offset.x >> 8;

                if (v > 10)
                    cart_obj_set_anim(*hero, 0);
                else if (v > 4)
                    cart_obj_set_anim(*hero, 4);
                else if (v > -5)
                    cart_obj_set_anim(*hero, 5);
                else
                    cart_obj_set_anim(*hero, 6);
            }
            VEC2_COPY(&pos, &game->mario->pos);
            pos.x -= game->scroll.x;
            pos.y -= game->scroll.y;
            old_cart_light_follow_mario(game->light, &pos);
        }
        old_cart_hero_keep_above_ground(game->mario, &game->tileBufs[0]);
    }
    {
        struct CartObj **hero = &game->luigi;

        OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_FRAME);
        old_cart_hero_keep_above_ground(*hero, &game->tileBufs[1]);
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

                if (old_cart_obj_overlap(obj, *hero))
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_LUIGI_DROPPER:
            if (*flags & 1)
            {
                struct CartObj **hero = &game->luigi;

                if (old_cart_obj_overlap(obj, *hero))
                    OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_GROUND_BAT:
            if (*flags & 1)
            {
                struct CartObj *mario;

                if (old_cart_obj_overlap(game->objects[i], game->mario))
                {
                    mario = game->mario;
                    OBJ_CALL(mario, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_HURT);
                }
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
            if (old_cart_light_hits(game->light, &obj->pos, &game->mario->pos))
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_LIT);
            if (old_cart_obj_overlap(game->objects[i], game->mario))
            {
                struct CartObj *mario = game->mario;

                OBJ_CALL(mario, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_HURT);
            }
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            if (*flags & 1)
            {
                if (obj->variant == 1)
                {
                    if (OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll,
                                 CART_MSG_FRAME))
                    {
                        struct CartObj *dead = game->objects[i];

                        if (dead != NULL)
                            OBJ_CALL(dead, destroy, 3);
                        game->objects[i] = NULL;
                    }
                }
                else if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll,
                                  CART_MSG_FRAME))
                {
                    struct CartObj *dead = game->objects[i];

                    if (dead != NULL)
                        OBJ_CALL(dead, destroy, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case CART_OBJ_DIAMOND_GOAL:
            if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME))
            {
                struct CartObj *dead = game->objects[i];

                if (dead != NULL)
                    OBJ_CALL(dead, destroy, 3);
                game->objects[i] = NULL;
                game->mario->state = 6;
                game->luigi->state = 6;
                result = 2;
            }
            break;
        case CART_OBJ_MARIO_SIGN:
            if (*flags & 1 &&
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME))
            {
                result = 1;
                old_cart_counter_stop_effect(gOldCartGame->counter);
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

                if (old_cart_obj_overlap(obj, *hero))
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_LAMP:
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_BATTERY:
        {
            u32 hit = old_cart_obj_overlap(obj, game->mario);

            if (hit)
            {
                struct CartObj *dead;

                play_sound(0x51, -1);
                old_cart_light_grow_to(game->light, 0x10000);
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
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct CartObj *o = game->objects[j];

        if (o != NULL)
            OBJ_CALL(o, placeSprite, &game->scroll);
    }
    old_cart_counter_update(game->counter);
    if (result == 1)
        return 1;
    if (result == 2)
        return 2;
    return 0;
}

/* Centres the scene's camera (BG1 scroll) between the two characters: 120 px left of and 140 px
   above their midpoint, kept within 0..(level width - 1) * 256 px horizontally (the level's
   gOldCartLevels entry gives its width in 256 px units) and 0..96 px vertically. */
void old_cart_game_center_camera(struct OldCartGame *scene)
{
    s32 x;
    s32 y;
    s32 dx;

    dx = scene->mario->pos.x - scene->luigi->pos.x;
    /* positions are 24.8 fixed point */
    scene->scroll.x = scene->luigi->pos.x + dx / 2 - 0x7800;
    scene->scroll.y = (scene->luigi->pos.y + scene->mario->pos.y) / 2 - 0x8C00;

    x = scene->scroll.x;
    if (x < 0)
        scene->scroll.x = 0;
    else
    {
        s32 xPixels = x >> 8;
        s32 lastBlock = gOldCartLevels[scene->level].width - 1;
        if (xPixels >= (lastBlock << 8))
            scene->scroll.x = lastBlock << 16;
    }

    y = scene->scroll.y;
    if (y < 0)
        scene->scroll.y = 0;
    else if ((y >> 8) > 0x5F)
    {
        scene->scroll.y = 0x6000;
    }
}

/*
 * Allocates and constructs the scene object a placement record asks for (its kind is
 * record[0xC]); each kind has its own size, heap tag and constructor. Returns the new
 * object, or NULL for an unknown kind (3, 10).
 */
struct CartObj *old_cart_obj_create(struct OldCartGame *scene, const struct CartSpawn *spawn)
{
    struct CartObj *obj;
    const u8 *heapTag;

    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        heapTag = gHeapTagOldCartMario;
        obj = old_cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, 0, 0, 0, CART_MSG_CREATED);
        return obj;
    case CART_OBJ_LUIGI:
        heapTag = gHeapTagOldCartLuigi;
        obj = old_cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, 0, 0, 0, CART_MSG_CREATED);
        return obj;
    case CART_OBJ_BOO:
        obj = old_cart_boo_init(heap_new(0x44, 1, gHeapTagOldCartBoo, 0), spawn, 0);
        return obj;
    case CART_OBJ_POLE:
        obj = old_cart_pole_init(heap_new(0x40, 1, gHeapTagOldCartPole, 0), spawn, 0);
        old_cart_pole_create_sprite(obj);
        return obj;
    case CART_OBJ_MARIO_DROPPER:
        obj = old_cart_mario_dropper_init(heap_new(0x44, 1, gHeapTagOldCartMarioDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_DROPPER:
        obj = old_cart_luigi_dropper_init(heap_new(0x44, 1, gHeapTagOldCartLuigiDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_GROUND_BAT:
        obj = old_cart_ground_bat_init(heap_new(0x3C, 1, gHeapTagOldCartGroundBat, 0), spawn, 0);
        return obj;
    case CART_OBJ_HOMING_BAT:
        obj = old_cart_homing_bat_init(heap_new(0x3C, 1, gHeapTagOldCartHomingBat, 0), spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND:
        obj = old_cart_diamond_init(heap_new(0x38, 1, gHeapTagOldCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_LATE_DIAMOND:
        /* shares kind 8's heap tag */
        obj = old_cart_late_diamond_init(heap_new(0x38, 1, gHeapTagOldCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND_GOAL:
        obj = old_cart_diamond_goal_init(heap_new(0x38, 1, gHeapTagOldCartDiamondGoal, 0), spawn, 0);
        return obj;
    case CART_OBJ_MARIO_SIGN:
        obj = old_cart_mario_sign_init(heap_new(0x3C, 1, gHeapTagOldCartMarioSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_SIGN:
        obj = old_cart_luigi_sign_init(heap_new(0x38, 1, gHeapTagOldCartLuigiSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_CHEEP:
        obj = old_cart_cheep_init(heap_new(0x38, 1, gHeapTagOldCartCheep, 0), spawn, 0);
        return obj;
    case CART_OBJ_BATTERY:
        obj = old_cart_battery_init(heap_new(0x40, 1, gHeapTagOldCartBattery, 0), spawn, 0);
        return obj;
    case CART_OBJ_LAMP:
        obj = old_cart_lamp_init(heap_new(0x3C, 1, gHeapTagOldCartLamp, 0), spawn, 0);
        return obj;
    case CART_OBJ_FLAME:
        obj = old_cart_flame_init(heap_new(0x38, 1, gHeapTagOldCartFlame, 0), spawn, 0);
        return obj;
    default:
        return NULL;
    }
}

/* Per-frame scroll update of the transition scene: runs the object list passes, refreshes the
   three tile rings from the camera scroll, and writes the BG0/BG1/BG3 scroll and BLDCNT shadows. */
void old_cart_draw_task_update(struct Task *task)
{
    struct OldCartGame *game = (struct OldCartGame *)task->parent;
    u16 *oamCur;
    s32 bg0ScrollX;
    s32 bg0ScrollY;

    sprites_step_anims();
    sprites_draw();
    oamCur = gSys.oamCur;
    WRITE_OAM_NODES(oamCur);
    gSys.oamCur = oamCur;

    tile_ring_scroll(&game->tileBufs[0], (game->bg1OffsetX + game->scroll.x) >> 8,
                     (game->bg1OffsetY + game->scroll.y) >> 8);
    tile_ring_scroll(&game->tileBufs[1], (game->bg3OffsetX + game->scroll.x) >> 8,
                     (game->bg3OffsetY + game->scroll.y) >> 8);
    tile_ring_scroll(&game->tileBufs[2], (game->bg3OffsetX + game->scroll.x) / 4 >> 8,
                     (game->bg3OffsetY + game->scroll.y) / 4 >> 8);

    REG_BUF_BG1HOFS = (game->bg1OffsetX + game->scroll.x) >> 8;
    REG_BUF_BG1VOFS = (game->bg1OffsetY + game->scroll.y) >> 8;
    REG_BUF_BG3HOFS = (game->bg3OffsetX + *(vs32 *)&game->scroll) >> 8;
    REG_BUF_BG3VOFS = (game->bg3OffsetY + *(vs32 *)&game->scroll.y) >> 8;
    bg0ScrollX = (game->bg3OffsetX + *(vs32 *)&game->scroll) / 4 >> 8;
    REG_BUF_BG0HOFS = bg0ScrollX;
    bg0ScrollY = (game->bg3OffsetY + *(vs32 *)&game->scroll.y) / 4 >> 8;
    REG_BUF_BG0VOFS = bg0ScrollY;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                     BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
}

/* Runs one command on an object: 1 calls its class hook, 5 arms the timer and switches the
 * sprite kind, 12 drops it to state 2 after picking a random slot for kind-0 objects; any
 * other command is passed on to old_cart_hero_move. */
u32 old_cart_hero_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                         u8 msg)
{
    struct Sprite *sprite;
    const u8 *slotTable;
    s32 slotIndex;
    u32 random;
    int timerClear;

    switch (msg)
    {
    case CART_MSG_CREATED:
        OBJ_CALL(obj, showSprite);
        break;
    case 2:
        break;
    case CART_MSG_HURT:
        timerClear = obj->u.hero.flags ^ HERO_FLAG_HURT;
        if ((((u16)timerClear) & 1) != 0)
        {
            u16 flag = 1;
            obj->u.hero.flags = obj->u.hero.flags | flag;
            obj->u.hero.hurtTimer = 0x96;
            old_cart_counter_add(gOldCartGame->counter, -3);
            sprite = cart_obj_get_sprite(obj);
            obj->u.hero.savedAnim = sprite->anim;
            if (obj->kind == 0)
                cart_obj_set_anim(obj, 0x28);
            else
                cart_obj_set_anim(obj, 0x29);
        }
        break;
    case CART_MSG_PAST_SIGN:
        obj->state = 8;
        break;
    case CART_MSG_LEVEL_END:
        if (obj->kind == 0)
        {
            slotTable = gSlotTable;
            random = mt19937_next();
            slotIndex = rand_below(0x24, random);
            play_sound(slotTable[slotIndex], -1);
        }
        obj->speedY = 0xFC18;
        obj->state = 2;
        break;
    default:
        return old_cart_hero_move(obj, ground, gravity, scroll);
    }
    return 0;
}

/* Steps a jumping object by its state: idle (0, 9), ready on the ground (2: the jump button sets
   timer bit 8, a press jumps and the sprite tilts to the slope under it), in the air (3: lands, wobbles
   the camera for kind 0 and either goes back to ready or slides (4) on a steep slope), slides until
   it leaves the screen (5), and settles on the floor (8). Then it runs the physics step, updates the
   child object and counts down the blink. Returns 0. */
u32 old_cart_hero_move(struct CartObj *obj, struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;

    switch (obj->state)
    {
    case 0:
    case 9:
        break;
    case 2:
        if (obj->kind == 0)
        {
            if (gSys.keys[0].pressed & 1)
                obj->u.hero.flags |= HERO_FLAG_JUMP_HELD;
            else
                obj->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
        }
        else if (obj->kind == 1)
        {
            if (gSys.keys[0].pressed & 2)
                obj->u.hero.flags |= HERO_FLAG_JUMP_HELD;
            else
                obj->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
        }
        if (obj->u.hero.flags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(0x2F, -1);
            obj->speedY = -gOldCartGame->jumpSpeed;
            obj->state = 3;
        }
        else if (obj->pos.y >= obj->u.hero.floorY)
        {
            if (obj->kind == 0)
                angle = -tile_ring_ground_angle(ground, obj->pos.x - 0x800, obj->pos.x + 0x800);
            else if (obj->kind == 1)
                angle = -tile_ring_ground_angle(ground, obj->pos.x - 0x400, obj->pos.x + 0x400);
            cart_obj_get_sprite(obj)->rotation = angle << 8;
        }
        break;
    case 3:
        if (obj->pos.y >= obj->u.hero.floorY)
        {
            s32 slope;

            obj->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
            if (obj->kind == 0)
                old_cart_light_start_wobble(gOldCartGame->light, obj->speedY);
            slope = tile_ring_ground_angle(ground, obj->pos.x - 0x800, obj->pos.x + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
            {
                obj->state = 2;
            }
            else
            {
                obj->speedX = 0;
                obj->state = 4;
            }
        }
        break;
    case 4:
        if ((obj->pos.y >> 8) > 0xFF)
        {
            obj->state = 5;
            obj->speedY = 0;
        }
        obj->speedX = 0;
        obj->accelX = 0;
        obj->accelY = 0;
        cart_obj_get_sprite(obj)->rotation = obj->sprite->rotation - 0x100;
        break;
    case 5:
        obj->state = 6;
        break;
    case 8:
    {
        s32 floor;

        cart_obj_get_sprite(obj)->rotation = 0;
        obj->speedX = 0;
        floor = obj->u.hero.floorY;
        if (obj->pos.y > floor)
        {
            obj->pos.y = floor;
            obj->speedY = 0;
        }
        break;
    }
    }
    old_cart_hero_move_by_speed(obj, ground, gravity);
    if (cart_obj_get_sprite(obj) != NULL && (obj->u.hero.flags & HERO_FLAG_HURT))
    {
        if (obj->u.hero.child != NULL)
        {
            if (OBJ_CALL(obj->u.hero.child, update, ground, gravity, scroll, CART_MSG_FRAME) != 0)
            {
                if (obj->u.hero.child != NULL)
                {
                    OBJ_CALL(obj->u.hero.child, destroy, 3);
                }
                obj->u.hero.child = NULL;
            }
            else
            {
                OBJ_CALL(obj->u.hero.child, placeSprite, scroll);
            }
        }
        if ((s16)-- * &obj->u.hero.hurtTimer < 0)
        {
            obj->u.hero.flags &= ~HERO_FLAG_HURT;
            cart_obj_get_sprite(obj)->flags.bits.hidden = 0;
        }
        else if ((s16)obj->u.hero.hurtTimer <= 0x81)
        {
            cart_obj_set_anim(obj, obj->u.hero.savedAnim);
            if (obj->u.hero.hurtTimer & 8)
                cart_obj_get_sprite(obj)->flags.bits.hidden = 0;
            else
                cart_obj_get_sprite(obj)->flags.bits.hidden = 1;
        }
    }
    return 0;
}

/* Constructor of the dropping object (scene object kind 5, class E7e0, commands in old_cart_mario_dropper_update):
 * sets it up from its placement record, idle, and gives it two hidden child sprites: the shadow
 * (record 0x1C, one priority in front of the object) and the landing sprite
 * (record 0x1B). Returns obj. */
struct CartObj *old_cart_mario_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 classIdx)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartMarioDropperClass;
    obj->u.dropper.param = classIdx;
    obj->state = OLD_DROPPER_IDLE;
    obj->u.dropper.timer = 0;
    obj->u.dropper.groundY = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    cart_obj_create_sprite(obj, 0);

    obj->u.dropper.shadow = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.shadow, 0x1C, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.shadow);
    obj->u.dropper.shadow->flags.bits.hidden = 1; /* hidden until armed */
    obj->u.dropper.shadow->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->u.dropper.shadow, obj->priority - 1);

    obj->u.dropper.dust = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, 0x1B, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1; /* hidden until it lands */
    return obj;
}

/* Command handler of the dropping object (class E7e0): command 3 arms it, 4 disarms it, and any
 * other command except 1 and 2 updates it. Once armed it hangs until the lead character is within
 * 0x82 pixels, then falls under gravity; on hitting the ground it plays sound 0x44, shakes the
 * camera and shows its landing sprite for 20 frames. Always returns 0. */
u32 old_cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity,
                                  struct Vec2 *scroll, u8 msg)
{
    struct Sprite *sprite;
    s32 dist_to_lead;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->u.dropper.shadow->flags.bits.hidden = 0; /* show the hanging marker */
        obj->state = OLD_DROPPER_WAIT;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        obj->state = OLD_DROPPER_IDLE;
        break;
    case CART_MSG_CREATED:
    case 2:
        break;
    default:
        /* obj->u.drop.groundY holds the ground height under the object here (24.8 fixed point) */
        obj->u.dropper.groundY = tile_ring_ground_y(ground, obj->pos.x) << 8;
        switch (obj->state)
        {
        case OLD_DROPPER_IDLE:
        case OLD_DROPPER_DONE:
            break;
        case OLD_DROPPER_WAIT:
            dist_to_lead = obj->pos.x - gOldCartGame->mario->pos.x;
            if (dist_to_lead <= 0x81FF)
            {
                obj->u.dropper.timer = 0xF;
                cart_obj_set_anim(obj, 0x19);
                obj->state = OLD_DROPPER_FALL;
                break;
            }
            obj->u.dropper.shadow->flags.bits.hidden = 0;
            obj->u.dropper.shadow->depth = 10;
            obj->u.dropper.shadow->priority.bits.prio0 = cart_obj_get_sprite(obj)->priority.bits.prio0 - 1;
            break;
        case OLD_DROPPER_FALL:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            cart_obj_set_anim(obj, 0x1A);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                /* landed: hide the marker, play the thud, show the landing sprite */
                obj->u.dropper.shadow->flags.bits.hidden = 1;
                play_sound(0x44, -1);
                sprite = cart_obj_get_sprite(obj);
                sprite->priority.bits.prio0 = obj->priority - 1;
                cart_obj_get_sprite(obj)->priority.bits.prio1 = obj->priority - 1;
                cart_obj_get_sprite(obj)->priority.bits.prio2 = obj->priority - 1;
                obj->u.dropper.dust->flags.bits.hidden = 0;
                old_cart_light_start_wobble(gOldCartGame->light, obj->speedY);
                obj->u.dropper.timer = 0x14;
                obj->state = OLD_DROPPER_LANDED;
            }
            break;
        case OLD_DROPPER_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = OLD_DROPPER_DONE;
            break;
        }
        break;
    }
    return 0;
}

/* Constructor of scene object kind 6 (class E7a0): sets it up from its placement record, idle, and
 * gives it two hidden child sprites: record 0x20 (counter 0, on layer 2) and the landing sprite
 * (record 0x1B), like the dropping object's old_cart_mario_dropper_init. Returns obj. */
struct CartObj *old_cart_luigi_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 classIdx)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLuigiDropperClass;
    obj->u.dropper.param = classIdx;
    obj->state = 0;
    obj->u.dropper.timer = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    old_cart_dropper_create_sprite(obj);

    obj->u.dropper.shadow = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.shadow, 0x20, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.shadow);
    obj->u.dropper.shadow->depth = 0;
    obj->u.dropper.shadow->priority.bits.prio0 = 2;
    obj->u.dropper.shadow->priority.bits.prio1 = 2;
    obj->u.dropper.shadow->priority.bits.prio2 = 2;
    obj->u.dropper.shadow->flags.bits.hidden = 1; /* hidden */

    obj->u.dropper.dust = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, 0x1B, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1; /* hidden */
    return obj;
}

/* A 3-digit counter at the top right (heap tag "Scor"). */
struct OldCartCounter
{
    struct Sprite *digits[3]; /* hundreds, tens and ones */
    struct Sprite *marker; /* record 0x26, parked at SPRITE_OFFSCREEN when unused */
    s32 markerX; /* 8.8, the middle of its swing */
    s32 markerY;
    s16 value;
    u8 effect; /* enum OldCartCounterEffect */
    u8 effectTimer; /* frames left of it */
    u8 shake; /* SCORE_EFFECT_SHAKE: 0 or 4, the digits move by it - 2 each frame */
    u8 swingPhase; /* SCORE_EFFECT_SWING: gCosineTable index */
};

/* Record of digit 0 in the digit sprites; digit n is SCORE_DIGIT_RECORD + n. */
#define SCORE_DIGIT_RECORD 0xA

/* x and y that park a sprite off screen. */
#define SPRITE_OFFSCREEN 0xFFF0

enum OldCartCounterEffect
{
    SCORE_EFFECT_NONE = 0,
    SCORE_EFFECT_SHAKE = 1, /* the digits jitter 2 px left and right */
    SCORE_EFFECT_SWING = 2, /* the marker swings left and right around its base x */
};

enum HomingState
{
    HOMING_GONE,
    HOMING_CHASE,
    HOMING_WAIT,
    HOMING_KNOCKED,
};

enum FallState
{
    FALL_IDLE,
    FALL_ARMED, /* waits for Luigi to come within 0x82 px */
    FALL_SHAKING, /* shakes for 15 frames, then falls */
    FALL_LANDED, /* landed: 20 frames before it settles */
    FALL_DONE,
};

// Drives a falling object by its mode: 3 arms it, 4 releases its sprite. In the default mode it tracks the
// ground under it and runs the fall: armed until Luigi comes near, then it shakes 15 frames, falls
// under gravity, lands and settles after 20 frames.
u32 old_cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *groundCoord, u16 gravity, u32 unused,
                                  u8 msg)
{
    s32 distX;
    s32 groundY;

    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = FALL_ARMED;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        obj->state = FALL_IDLE;
        break;
    default:
        groundY = tile_ring_ground_y(groundCoord, obj->pos.x);
        obj->u.dropper.groundY = (groundY << 16) >> 8;
        switch (obj->state)
        {
        case FALL_IDLE:
        case FALL_DONE:
            break;
        case FALL_ARMED:
            distX = obj->pos.x - gOldCartGame->luigi->pos.x;
            if (distX <= 0x81FF)
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, 0x19);
                obj->state = FALL_SHAKING;
            }
            else
            {
                obj->u.dropper.shadow->flags.bits.hidden = 0;
            }
            break;
        case FALL_SHAKING:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            cart_obj_set_anim(obj, 0x1A);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                obj->u.dropper.shadow->flags.bits.hidden = 1;
                play_sound(0x44, -1);
                obj->u.dropper.dust->flags.bits.hidden = 0;
                obj->u.dropper.timer = 20;
                obj->state = FALL_LANDED;
            }
            break;
        case FALL_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = FALL_DONE;
            break;
        }
        break;
    }
    return 0;
}

enum ApproachState
{
    APPROACH_IDLE,
    APPROACH_FALL, /* drops with gravity until its gone flag (bit 0 of flags) clears */
    APPROACH_BOB, /* bobs in place until the lead character comes near */
    APPROACH_CHASE, /* walks at the lead character, falls to the ground, then bounces */
    APPROACH_BOUNCE, /* lands and bounces on the ground */
    APPROACH_GONE,
};

/* Approaching object: bobs in place until the lead character comes near, then walks at it and jumps, lands and
 * bounces, and finally goes away. Mode 3 starts it and mode 4 releases its sprite. Returns 1 once it is gone. */
u32 old_cart_ground_bat_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                               u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = APPROACH_BOB;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        obj->pos.y = -0xA0;
        obj->state = APPROACH_GONE;
        break;
    default:
        if (obj->state == APPROACH_IDLE)
            break;
        if (obj->state == APPROACH_BOB)
        {
            MOVER_SWING(obj);
            if (obj->variant == 1)
            {
                if (obj->pos.x - gOldCartGame->mario->pos.x > 0xB3FF)
                    break;
            }
            else if (obj->pos.x - gOldCartGame->mario->pos.x >= -0x2800)
                break;
            old_cart_ground_bat_knock_away(obj, (s16)gravity);
        }
        else if (obj->state == APPROACH_FALL)
        {
            s32 y;
            s32 fall;

            obj->u.mover.phase += 4;
            y = obj->pos.y + MOVER_BOB(obj);
            obj->speedX += obj->accelX;
            fall = (s16)gravity + obj->accelY;
            obj->speedY = obj->speedY + fall;
            obj->pos.x += obj->speedX;
            obj->pos.y = y + obj->speedY;
            if ((obj->flags & 1) == 0)
            {
                obj->pos.x = 0;
                obj->state = APPROACH_GONE;
            }
        }
        else if (obj->state == APPROACH_CHASE)
        {
            if (old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos) != 0)
            {
                old_cart_ground_bat_walk_to_mario(obj);
            }
            else
            {
                if (cart_obj_get_sprite(obj) != NULL)
                {
                    cart_obj_set_anim(obj, 0x16);
                    if (obj->pos.x > gOldCartGame->mario->pos.x)
                        cart_obj_get_sprite(obj)->oam.bits.flipX = 0;
                    else
                        cart_obj_get_sprite(obj)->oam.bits.flipX = 1;
                }
                cart_obj_get_sprite(obj)->rotation = 0;
                cart_obj_fall(obj, gravity);
                if (obj->pos.y >= (tile_ring_ground_y(ground, obj->pos.x) << 8) - 0x1000)
                {
                    if (obj->pos.x > gOldCartGame->mario->pos.x)
                        obj->speedX = -400;
                    else
                        obj->speedX = 400;
                    obj->speedY = 0;
                    obj->state = APPROACH_BOUNCE;
                }
            }
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
        }
        else if (obj->state == APPROACH_BOUNCE)
        {
            if (old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos) != 0)
            {
                old_cart_ground_bat_walk_to_mario(obj);
            }
            else
            {
                s32 y;
                s32 fall;

                obj->u.mover.phase += 6;
                y = obj->pos.y + MOVER_BOB(obj);
                obj->speedX += obj->accelX;
                fall = (s16)gravity + obj->accelY;
                obj->speedY = obj->speedY + fall;
                obj->pos.x += obj->speedX;
                obj->pos.y = y + obj->speedY;
                if ((obj->flags & 1) == 0)
                {
                    obj->pos.x = 0;
                    obj->state = APPROACH_GONE;
                }
            }
        }
        else if (obj->state == APPROACH_GONE)
        {
            obj->pos.y = -100;
            return 1;
        }
        break;
    }
    return 0;
}

/*
 * Command handler of a homing object. mode 3 releases it, mode 7 (hit) knocks it away from the
 * character it chases, any other mode runs one frame: it bobs in place until the character comes
 * close, then flies at the character turning a little each frame, and once knocked away falls
 * until it is off screen. Returns 1 once it has left the screen (it is gone), else 0.
 */
u32 old_cart_homing_bat_update(struct CartObj *obj, u32 unused1, u16 gravity, s32 *view, u8 msg)
{
    s32 y;
    s32 angle;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case CART_MSG_LEAVE:
        break;
    case CART_MSG_LIT:
        if (obj->state == HOMING_WAIT)
            break;
        if (obj->state == HOMING_KNOCKED)
            break;
        /* 2 px a frame away from the character */
        if (obj->pos.x > gOldCartGame->mario->pos.x)
            obj->speedX = 0x200;
        else
            obj->speedX = -0x200;
        obj->accelX = 0;
        obj->speedY = 0;
        if (cart_obj_get_sprite(obj) != NULL)
        {
            cart_obj_set_anim(obj, 0x16);
            cart_obj_get_sprite(obj)->rotation = 0;
        }
        obj->state = HOMING_KNOCKED;
        break;
    default:
        switch (obj->state)
        {
        case HOMING_GONE:
            break;
        case HOMING_WAIT:
            if (obj->variant == 0)
            {
                if (obj->pos.x - gOldCartGame->mario->pos.x < -0x3200)
                {
                    obj->accelX = 0x4000;
                    cart_obj_set_anim(obj, 0x16);
                    cart_obj_get_sprite(obj)->rotation = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    MOVER_SWING(obj);
                }
            }
            else if (obj->pos.x - gOldCartGame->mario->pos.x < 0x6400)
            {
                obj->accelX = 0x4000;
                cart_obj_set_anim(obj, 0x16);
                cart_obj_get_sprite(obj)->rotation = 0;
                obj->state = HOMING_CHASE;
            }
            else
            {
                MOVER_SWING(obj);
            }
            break;
        case HOMING_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            obj->u.mover.phase += 2;
            bobY = obj->pos.y + MOVER_BOB(obj);
            obj->pos.y = bobY;
            /* turn towards a point 32 px below the character, both angles wrapped to -127..127 */
            dx = gOldCartGame->mario->pos.x - obj->pos.x;
            bobY += 0x2000;
            angle = atan2_angle(dx, gOldCartGame->mario->pos.y - bobY);
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            angle = ((s16)obj->accelX >> 8) - angle;
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            if (angle < 0)
                obj->accelX += 0x96;
            else
                obj->accelX -= 0x96;
            obj->speedX = gCosineTable[obj->accelX >> 8] / 64;
            obj->speedY = gSineTable[obj->accelX >> 8] / 64;
            /* face the character */
            if (obj->pos.x - gOldCartGame->mario->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.bits.flipX = 0;
            else
                cart_obj_get_sprite(obj)->oam.bits.flipX = 1;
            break;
        }
        case HOMING_KNOCKED:
            cart_obj_fall(obj, gravity);
            y = obj->pos.y;
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->pos.x - *view < -0x10000 || obj->pos.x - *view > 0x12C00)
            {
                obj->pos.x = 0;
                obj->state = HOMING_GONE;
                return 1;
            }
            obj->u.mover.phase += 4;
            obj->pos.y = y + MOVER_BOB(obj);
            break;
        }
        break;
    }
    return 0;
}

enum
{
    FOLLOW_IDLE = 0,
    FOLLOW_WATCH = 1, /* sends message 0xD to each hero past it and on the ground */
    FOLLOW_WAIT = 2, /* both are past it: done once both heroes are in state 8 */
    FOLLOW_TRIGGERED = 3,
};

// Sound a pickup plays when it is collected.
#define SE_PICKUP 0x30

/* Behavior of a pickup whose sprite already exists (old_cart_late_diamond_update without the sprite
   creation) that one hero collects (collector 0: Mario, 1: Luigi): it falls to the ground and
   waits there; touched by its hero it plays SE_PICKUP, adds one to gOldCartGame->score and pops up out
   of the hero until the top of its jump (returns 1, it is done). `gravity` is the frame's fall
   speed step, `ctx` gives the ground height (tile_ring_ground_y). */
u32 old_cart_diamond_update(struct CartObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        cart_obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return 0;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return 0;
    case CART_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return 0;
    case CART_MSG_JUMP_TO_MARIO:
        if (obj->state == PICKUP_LANDING)
            return 0;
        pickup_jump_to(obj, gOldCartGame->mario);
        return 0;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return 0;
    case PICKUP_COLLECTED:
        cart_obj_fall(obj, gravity);
        if (PICKUP_AT_TOP(obj))
        {
            obj->state = PICKUP_IDLE;
            return 1;
        }
        return 0;
    case PICKUP_WAITING:
        if (obj->variant == 0)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->mario) == 0)
                return 0;
            play_sound(SE_PICKUP, -1);
            old_cart_counter_add(gOldCartGame->counter, 1);
            PICKUP_POP_OUT(obj, gOldCartGame->mario, 0x13);
        }
        else if (obj->variant == 1)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->luigi) == 0)
                return 0;
            play_sound(SE_PICKUP, -1);
            old_cart_counter_add(gOldCartGame->counter, 1);
            PICKUP_POP_OUT(obj, gOldCartGame->luigi, 0x1D);
        }
        return 0;
    case PICKUP_LEAVING:
        cart_obj_fall(obj, gravity);
        // Gone once it has fallen below the screen.
        if (obj->pos.y > 0x10000)
            return 1;
        return 0;
    case PICKUP_LANDING:
        pickup_land(obj, ctx, gravity);
        return 0;
    }
    return 0;
}

/* Behavior of a pickup with a sprite of its own (made on CART_MSG_ENTER, freed on CART_MSG_LEAVE)
   that one hero collects (collector 0: Mario, 1: Luigi): it falls to the ground and waits there;
   touched by its hero it plays SE_PICKUP, adds one to gOldCartGame->score and pops up out of the hero
   until the top of its jump (returns 1, it is done). `gravity` is the frame's fall speed step,
   `ctx` gives the ground height (tile_ring_ground_y). */
u32 old_cart_late_diamond_update(struct CartObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        cart_obj_create_sprite(obj, 0);
        OBJ_CALL(obj, showSprite);
        cart_obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return 0;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return 0;
    case CART_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return 0;
    case CART_MSG_JUMP_TO_MARIO:
        if (obj->state == PICKUP_LANDING)
            return 0;
        pickup_jump_to(obj, gOldCartGame->mario);
        return 0;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return 0;
    case PICKUP_COLLECTED:
        cart_obj_fall(obj, gravity);
        if (PICKUP_AT_TOP(obj))
        {
            obj->state = PICKUP_IDLE;
            return 1;
        }
        return 0;
    case PICKUP_WAITING:
        if (obj->variant == 0)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->mario) == 0)
                return 0;
            play_sound(SE_PICKUP, -1);
            old_cart_counter_add(gOldCartGame->counter, 1);
            PICKUP_POP_OUT(obj, gOldCartGame->mario, 0x13);
        }
        else if (obj->variant == 1)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->luigi) == 0)
                return 0;
            play_sound(SE_PICKUP, -1);
            old_cart_counter_add(gOldCartGame->counter, 1);
            PICKUP_POP_OUT(obj, gOldCartGame->luigi, 0x1D);
        }
        return 0;
    case PICKUP_LEAVING:
        cart_obj_fall(obj, gravity);
        // Gone once it has fallen below the screen.
        if (obj->pos.y > 0x10000)
            return 1;
        return 0;
    case PICKUP_LANDING:
        pickup_land(obj, ctx, gravity);
        return 0;
    }
    return 0;
}

/* Makes a light chaser: its sprite and a puff sprite (record 0x27) with the same depth and priority. */
struct CartObj *old_cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    struct Sprite *child;

    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartBooClass;
    obj->u.boo.param = param;
    obj->u.boo.child = NULL;
    obj->state = 0;
    obj->u.boo.lightTimer = 0;
    obj->u.boo.shake = 0;
    obj->u.boo.puff = NULL;
    obj->u.boo.phase = 0;
    cart_obj_create_sprite(obj, 0);
    child = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    obj->u.boo.puff = child;
    sprite_set_anim(child, 0x27, -1, NULL, 0);
    obj->u.boo.puff->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->u.boo.puff, obj->priority);
    return obj;
}

/* Update of the light chaser: it flies at Mario and starts to shrink and wiggle once it is in the
 * light; then it is replaced by its puff and is done (returns 1). Knocked down, it falls. */
u32 old_cart_boo_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                        u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 2;
        return 0;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return 0;
    case CART_MSG_CREATED:
    case 2:
        return 0;
    }

    switch (obj->state)
    {
    case 5:
        if (!obj->u.boo.puff->flags.bits.animDone)
        {
            obj->u.boo.puff->x = obj->sprite->x;
            obj->u.boo.puff->y = obj->sprite->y;
            obj->sprite->flags.bits.hidden = 1;
            return 0;
        }
        obj->u.boo.puff->flags.bits.hidden = 1;
        obj->state = 0;
        return 1;
    case 4:
    {
        s32 accel;

        obj->pos.y += obj->speedY;
        accel = (s16)gravity + obj->accelY;
        obj->speedY = obj->speedY + accel;
        obj->accelY = 0;
        break;
    }
    case 6:
        if (old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos) == 0)
        {
            cart_obj_set_anim(obj, 2);
            obj->state = 2;
            return 0;
        }
        obj->u.boo.lightTimer += 1;
        if (obj->u.boo.lightTimer > 0x1D)
        {
            obj->sprite->scaleX -= 4;
            obj->sprite->scaleY -= 4;
            if (obj->sprite->scaleX <= 0x20)
            {
                obj->u.boo.puff->x = obj->sprite->x;
                obj->u.boo.puff->y = obj->sprite->y;
                sprite_turn_on(obj->u.boo.puff);
                obj->state = 5;
                return 0;
            }
        }
        obj->u.boo.shake = 4 - obj->u.boo.shake;
        obj->pos.x += ((s8)obj->u.boo.shake - 2) << 8;
        return 0;
    case 2:
    {
        s32 dx;
        s32 dy;
        s32 dist;
        s32 baseY;
        s32 heightOffset;

        heightOffset = 0x2000;
        if (old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos) != 0)
        {
            obj->u.boo.lightTimer = 0;
            cart_obj_set_anim(obj, 7);
            obj->state = 6;
            return 0;
        }
        if (old_cart_obj_overlap(obj, gOldCartGame->mario) != 0)
        {
            OBJ_CALL(gOldCartGame->mario, update, ground, gravity, scroll, CART_MSG_HURT);
        }
        if (obj->sprite->scaleX > 0xFF)
        {
            obj->sprite->scaleX = 0x100;
            obj->sprite->scaleY = 0x100;
            dx = gOldCartGame->mario->pos.x - obj->pos.x;
            dy = gOldCartGame->mario->pos.y - (obj->pos.y + heightOffset);
            dist = USQRT(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;
            obj->speedX = dx;
            obj->speedY = dy;
            obj->pos.x += obj->speedX;
            baseY = obj->pos.y + obj->speedY;
            obj->pos.y = baseY;
            obj->pos.y = baseY + (gSineTable[obj->u.boo.phase & 0xFF] / 0x40 << 1);
            obj->u.boo.phase = obj->u.boo.phase + 2;
        }
        else
        {
            obj->sprite->scaleX += 4;
            obj->sprite->scaleY += 4;
        }
        if (obj->speedX > 0)
            obj->sprite->oam.bits.flipX = 1;
        else
            obj->sprite->oam.bits.flipX = 0;
        return 0;
    }
    }
    return 0;
}

/* Makes the sign at the end of the level (heap tag "JUMP"): its sprite and a caption sprite, record
 * 0x30 + the level (levels above 3 use 0x30), at the same place with the same priorities. */
struct CartObj *old_cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    struct Sprite *sprite;
    struct Sprite *child;
    u32 bits;
    s32 cur;

    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartMarioSignClass;
    obj->u.overlay.value = param;
    cart_obj_create_sprite(obj, 0);
    obj->u.overlay.sprite = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    if (gOldCartGame->level <= 3)
    {
        sprite_set_anim(obj->u.overlay.sprite, gOldCartGame->level + 0x30, -1, NULL, 0);
    }
    else
    {
        sprite_set_anim(obj->u.overlay.sprite, 0x30, -1, NULL, 0);
    }
    sprite_turn_on(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.bits.hidden = 1;
    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->x = sprite->x;
    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->y = sprite->y;
    obj->u.overlay.sprite->depth = 0x13;

    /* child->prio0 = sprite's prio0 */
    sprite = cart_obj_get_sprite(obj);
    child = obj->u.overlay.sprite;
    bits = sprite->priority.byte;
    bits = bits << 30;
    bits = bits >> 30;
    cur = child->priority.byte;
    cur = (cur & -4) | bits;
    child->priority.byte = cur;
    /* prio1 */
    sprite = cart_obj_get_sprite(obj);
    child = obj->u.overlay.sprite;
    bits = sprite->priority.byte & 0xC;
    cur = child->priority.byte;
    cur = (cur & -13) | bits;
    child->priority.byte = cur;
    /* prio2 */
    sprite = cart_obj_get_sprite(obj);
    child = obj->u.overlay.sprite;
    bits = sprite->priority.byte & 0x30;
    cur = child->priority.byte;
    cur = (cur & -0x31) | bits;
    child->priority.byte = cur;
    /* prio3 */
    sprite = cart_obj_get_sprite(obj);
    child = obj->u.overlay.sprite;
    bits = sprite->priority.byte;
    bits = bits >> 6;
    bits = bits << 6;
    cur = child->priority.byte;
    cur = (cur & 0x3F) | bits;
    child->priority.byte = cur;
    return obj;
}

/*
 * Runs one command for the follower object. Command 3 stops its motion and sets it to watch; 4 frees
 * its sprite; 0xC sets the trigger flag and switches to the triggered state. Otherwise, in the watch
 * state, each hero that has run past the follower (and has reached the level's pickup count) is
 * counted and sent its follow cue; once both are past, the follower waits. Returns 1 when both heroes
 * are idle, so the scene can go on.
 */
u32 old_cart_mario_sign_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                               u8 msg)
{
    struct CartObj *hero;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->u.overlay.sprite->flags.bits.hidden = 0;
        obj->state = FOLLOW_WATCH;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        break;
    case CART_MSG_LEVEL_END:
        play_sound(0x59, -1);
        obj->state = FOLLOW_TRIGGERED;
        break;
    default:
        switch (obj->state)
        {
        case FOLLOW_IDLE:
            break;
        case FOLLOW_WATCH:
            obj->u.overlay.value = 0;
            if (gOldCartGame->mario->pos.x > obj->pos.x &&
                old_cart_counter_get(gOldCartGame->counter) >=
                    gOldCartLevels[gOldCartGame->level].diamondGoal)
            {
                gOldCartGame->mario->speedX = 0;
                hero = gOldCartGame->mario;
                if (hero->pos.y >= tile_ring_ground_y(&gOldCartGame->tileBufs[0], hero->pos.x) << 8)
                {
                    obj->u.overlay.value++;
                    OBJ_CALL(gOldCartGame->mario, update, 0, 0, 0, CART_MSG_PAST_SIGN);
                }
            }
            if (gOldCartGame->luigi->pos.x > obj->pos.x &&
                old_cart_counter_get(gOldCartGame->counter) >=
                    gOldCartLevels[gOldCartGame->level].diamondGoal)
            {
                gOldCartGame->luigi->speedX = 0;
                hero = gOldCartGame->luigi;
                if (hero->pos.y >= tile_ring_ground_y(&gOldCartGame->tileBufs[1], hero->pos.x) << 8)
                {
                    obj->u.overlay.value++;
                    OBJ_CALL(gOldCartGame->luigi, update, 0, 0, 0, CART_MSG_PAST_SIGN);
                }
            }
            if (obj->u.overlay.value > 1)
                obj->state = FOLLOW_WAIT;
            obj->pos.y = tile_ring_ground_y(ground, obj->pos.x) << 8;
            break;
        case FOLLOW_WAIT:
            if (gOldCartGame->mario->state == 8 && gOldCartGame->luigi->state == 8)
                return 1;
            break;
        case FOLLOW_TRIGGERED:
            cart_obj_set_anim(obj, 0x2F);
            cart_obj_get_sprite(obj)->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        }
        break;
    }
    return 0;
}

/* Update of a leaper: once on screen it swings left and right (x speed 2/3 of a cosine wave, facing
 * where it goes) until Mario is less than 40 px left of it, then it jumps out (sprite kind 0x35) and
 * falls. */
u32 old_cart_cheep_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    u16 phase;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 1;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        break;
    default:
        switch (obj->state)
        {
        case 0:
            break;
        case 1:
            obj->pos.x += obj->speedX;
            phase = obj->accelX;
            obj->speedX = gCosineTable[(u8)phase] / 64 * 2 / 3;
            obj->accelX = (phase + 1) & 0xFF;
            if (obj->speedX > 0)
                cart_obj_get_sprite(obj)->oam.bits.flipX = 1;
            else
                cart_obj_get_sprite(obj)->oam.bits.flipX = 0;
            if (gOldCartGame->mario->pos.x - obj->pos.x > -0x2800)
            {
                cart_obj_set_anim(obj, 0x35);
                obj->accelX = 0;
                obj->accelY = 0;
                obj->speedY = -1000;
                obj->speedX = 0;
                obj->state = 2;
            }
            break;
        case 2:
            cart_obj_fall(obj, gravity);
            if (obj->speedY > 0)
            {
                SPRITE_SET_PRIORITIES(cart_obj_get_sprite(obj), 2);
            }
            /* face the character */
            if (gOldCartGame->mario->pos.x - obj->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.bits.flipX = 1;
            else
                cart_obj_get_sprite(obj)->oam.bits.flipX = 0;
            break;
        }
        break;
    }
    return 0;
}

/* Update of an object that keeps hopping on its home spot: each hop starts with a y speed of -500 and
 * ends when it is back at the height of its home. */
u32 old_cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    s32 y;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->speedY = -500;
        obj->state = 1;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = 2;
        break;
    case CART_MSG_HURT:
        break;
    default:
        if (obj->state == 1)
        {
            cart_obj_fall(obj, gravity);
            y = obj->pos.y;
            if (y > obj->u.battery.home.y)
            {
                s32 homeX = obj->u.battery.home.x;
                s32 homeY = *(volatile s32 *)&obj->u.battery.home.y;

                obj->pos.x = homeX;
                obj->pos.y = homeY;
                obj->speedY = -500;
            }
        }
        break;
    }
    return 0;
}

/* Clears the score display and creates its sprites: the three digit sprites (record
   SCORE_DIGIT_RECORD, i.e. digit 0) at x 0xD8, 0xE0, 0xE8 and y 0x10, and the marker (record 0x26)
   parked off screen. */
struct OldCartCounter *old_cart_counter_init(struct OldCartCounter *g)
{
    s32 i;

    g->value = 0;
    for (i = 3; i > 0; i--)
        g->digits[i - 1] = NULL;
    g->effect = 0;
    g->effectTimer = 0;
    g->shake = 0;
    g->swingPhase = 0;
    g->markerX = 0xE800;
    g->markerY = 0x1400;
    for (i = 0; i < 3; i++)
    {
        g->digits[i] = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
        sprite_set_anim(g->digits[i], SCORE_DIGIT_RECORD, -1, NULL, 0);
        sprite_turn_on(g->digits[i]);
        g->digits[i]->x = 0xD8 + i * 8;
        g->digits[i]->y = 0x10;
    }
    g->marker = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(g->marker, 0x26, -1, NULL, 0);
    sprite_turn_on(g->marker);
    g->marker->x = SPRITE_OFFSCREEN;
    g->marker->y = SPRITE_OFFSCREEN;
    return g;
}

/*
 * Per-frame update of the score display: reloads each digit sprite whose digit of the value changed,
 * then runs the current effect until its timer runs out (SCORE_EFFECT_SHAKE: the digits jitter 2 px;
 * SCORE_EFFECT_SWING: the marker swings around its base x), parking the marker off screen after it.
 */
void old_cart_counter_update(struct OldCartCounter *obj)
{
    s32 i;
    struct Sprite *hundreds;
    struct Sprite *tens;
    struct Sprite *ones;
    s32 value;
    s32 digit;
    s32 timer;
    s32 x;

    value = obj->value;
    digit = (s16)(value / 100);
    hundreds = obj->digits[0];
    if (digit != hundreds->anim - SCORE_DIGIT_RECORD)
    {
        sprite_set_anim(hundreds, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);
    }
    value = obj->value;
    digit = (s16)(value / 10);
    tens = obj->digits[1];
    if (digit != tens->anim - SCORE_DIGIT_RECORD)
    {
        sprite_set_anim(tens, (s16)(digit % 10) + SCORE_DIGIT_RECORD, 0, NULL, 0);
    }
    value = obj->value;
    digit = (s16)(value % 10);
    ones = obj->digits[2];
    if (digit != ones->anim - SCORE_DIGIT_RECORD)
    {
        sprite_set_anim(ones, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);
    }
    switch (obj->effect)
    {
    case SCORE_EFFECT_NONE:
        break;
    case SCORE_EFFECT_SHAKE:
        timer = obj->effectTimer - 1;
        obj->effectTimer = timer;
        timer = (u8)timer;
        if (timer == 0)
        {
            obj->effect = 0;
        }
        else
        {
            obj->marker->x = SPRITE_OFFSCREEN;
            obj->marker->y = SPRITE_OFFSCREEN;
            obj->shake = 4 - obj->shake;
            for (i = 0; i < 3; i++)
                obj->digits[i]->x += obj->shake - 2;
        }
        break;
    case SCORE_EFFECT_SWING:
        timer = obj->effectTimer - 1;
        obj->effectTimer = timer;
        if ((u8)timer == 0)
        {
            obj->marker->x = SPRITE_OFFSCREEN;
            obj->marker->y = SPRITE_OFFSCREEN;
            obj->effect = SCORE_EFFECT_NONE;
        }
        else
        {
            obj->swingPhase = obj->swingPhase + 1;
            x = obj->markerX;
            x = x + (gCosineTable[obj->swingPhase] / 0x40) * 8;
            obj->marker->x = x >> 8;
            obj->marker->y = obj->markerY >> 8;
        }
        break;
    }
}

/* The banner at the start of a level: five sprites side by side, 16 px apart, that slide in from the
   left, wait and slide out to the right (old_cart_title_update). */
struct OldCartTitle
{
    u16 timer; /* frames it has waited on screen */
    u8 filler02[2];
    struct Sprite *parts[5]; /* left to right */
    u16 delay[5];
    s16 shown[5];
    s16 phase[5];
    s16 state; /* 0 sliding in, 1 waiting, 2 sliding out */
    s32 x; /* of the leftmost part, 8.8 */
    s32 y;
    s32 speed; /* 8.8 px a frame */
    s32 unk44;
    s32 accel;
};

/* what old_cart_title_update returns */
enum BannerResult
{
    BANNER_BUSY = 0,
    BANNER_GONE = 2, /* it has left the screen and its parts are released */
    BANNER_LEAVING = 3, /* the wait is over, it starts to slide out (returned once) */
};

/* The banner at the end of a level: nine sprites in a row (a gap after the fourth) that pop up one
   after the other, growing to full size (old_cart_end_banner_update). */
struct OldCartEndBanner
{
    u16 timer; /* frames left, from 1000 */
    u8 filler02[2];
    struct Sprite *parts[9]; /* left to right */
    u16 shown[9]; /* the part has reached full size */
    u16 delay[9]; /* frames before the part starts to grow */
    u16 phase[9]; /* its growth (gCosineTable index, +4 a frame) */
};

/* Five sprites that pop up the same way (old_cart_pop_banner_update). */
struct OldCartPopBanner
{
    u16 timer;
    u8 filler02[2];
    struct Sprite *parts[5];
    u16 delay[5];
    s16 shown[5];
    s16 phase[5];
    s16 unk36;
};

/* The banner after the last level: five sprites that pop up once the wait (state 0) is over
   (old_cart_final_banner_update). */
struct OldCartFinalBanner
{
    struct Sprite *parts[5];
    s16 shown[5];
    u16 phase[5];
    u16 delay[5];
    u8 filler32[0x3A - 0x32];
    s16 state; /* 0 waiting, 1 growing */
    u16 timer;
};

extern const u8 gHeapTagOldCartNewStep[];

#define DISPCNT_SHADOW (*(u16 *)EWRAM_START)

static inline void trans_char_start(struct CartObj *obj)
{
    if (obj->kind == 0)
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed;
    else
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed - 0x64;
    obj->state = 2;
}

/* Sets up the five-sprite banner group: creates each part at its row position, staggers their growth
   (each part starts 5 frames after the one before), and starts the group's 150-frame wait. */
struct OldCartPopBanner *old_cart_pop_banner_init(struct OldCartPopBanner *group)
{
    s32 i;
    s32 delay;
    struct Sprite *part;

    delay = 0;
    for (i = 0; i <= 4; i++)
    {
        part = sprite_new(4, 0x5005, 0, -1, -1, -1, -1);
        group->parts[i] = part;
        sprite_set_anim(part, i, -1, NULL, 0);
        group->parts[i]->x = (i << 4) + 0x58;
        group->parts[i]->y = 0x3C;
        group->shown[i] = 0;
        group->delay[i] = delay;
        group->phase[i] = 0;
        delay += 5;
    }
    group->timer = 150;
    group->unk36 = 0;
    return group;
}

/* One frame of the pop-up banner: each part waits out its delay, then grows along gCosineTable to full
 * size. When the timer runs out, releases the parts and returns 2; 0 until then. */
s32 old_cart_pop_banner_update(struct OldCartPopBanner *group)
{
    s32 i;
    s32 part;
    s16 cosine;
    u16 scale;
    do
    {
        if (((s16)(--group->timer)) < 0)
        {
            for (i = 0; i < 5; i++)
                sprite_turn_off(group->parts[i]);
            return 2;
        }
        for (part = 0; part <= 4; part++)
        {
            if ((((s16)(--group->delay[part])) <= 0) && (group->shown[part] == 0))
            {
                group->phase[part] += 4;
                cosine = gCosineTable[group->phase[part] & 0xFF] / 64;
                if (cosine != 0)
                {
                    scale = cosine;
                }
                else
                {
                    scale = 10;
                }
                group->parts[part]->scaleX = scale;
                if (group->phase[part] > 0x100)
                {
                    group->shown[part] = 1;
                    group->parts[part]->scaleX = 0x100;
                }
            }
        }
        return 0;
    } while (0);
}

/* Sets up the banner at the start of a level: 32 px left of the screen, 60 px down, five sprites 16 px
 * apart, each starting 5 frames after the one before. */
struct OldCartTitle *old_cart_title_init(struct OldCartTitle *banner)
{
    s32 i;
    s32 delay;
    struct Sprite *part;

    banner->accel = 30;
    banner->x = -0x2000;
    banner->y = 0x3C00;
    banner->speed = SQRT(banner->accel * 0xF000);
    banner->unk44 = 0;
    delay = 0;
    for (i = 0; i <= 4; i++)
    {
        part = sprite_new(4, 0x5005, 0, -1, -1, -1, -1);
        banner->parts[i] = part;
        sprite_set_anim(part, i, -1, NULL, 0);
        banner->parts[i]->x = (banner->x >> 8) + (i << 4);
        banner->parts[i]->y = banner->y >> 8;
        banner->shown[i] = 0;
        banner->delay[i] = delay;
        banner->phase[i] = 0;
        delay += 5;
    }
    banner->timer = 0;
    banner->state = 0;
    return banner;
}

/*
 * Moves the transition banner one frame: it slides in with its speed falling by accel48 a frame
 * until the speed turns negative, waits 60 frames (then returns BANNER_LEAVING), and slides out
 * speeding up until it is past X 240, when its parts are released (BANNER_GONE).
 */
s32 old_cart_title_update(struct OldCartTitle *banner)
{
    s32 i;

    switch (banner->state)
    {
    case 0:
        banner->speed = banner->speed - banner->accel;
        banner->x = banner->x + banner->speed;
        for (i = 0; i < 5; i++)
            banner->parts[i]->x = (banner->x >> 8) + i * 0x10;
        if (banner->speed < 0)
        {
            banner->timer = 0;
            banner->state = 1;
        }
        return BANNER_BUSY;
    case 1:
        if ((s16)++banner->timer > 59)
        {
            banner->timer = 0;
            banner->state = 2;
            return BANNER_LEAVING;
        }
        return BANNER_BUSY;
    case 2:
        banner->speed = banner->speed + banner->accel;
        banner->x = banner->x + banner->speed;
        for (i = 0; i < 5; i++)
            banner->parts[i]->x = (banner->x >> 8) + i * 0x10;
        if (banner->x > 0xEFFF) /* past X 240 */
        {
            for (i = 0; i < 5; i++)
                sprite_turn_off(banner->parts[i]);
            return BANNER_GONE;
        }
        return BANNER_BUSY;
    }
    return BANNER_BUSY;
}

/* Sets up the transition's second banner: nine sprites (records 10-18) 16 px apart from X 0x28 at
   Y 0x3C, with a 16 px gap after the fourth, each waiting 5 frames longer than the one before it
   to grow in; the banner lasts 1000 frames. */
struct OldCartEndBanner *old_cart_end_banner_init(struct OldCartEndBanner *group)
{
    s32 index;
    s32 next;
    struct Sprite *part;

    index = 0;
    do
    {
        part = sprite_new(4, 0x5005, 0, -1, -1, -1, -1);
        group->parts[index] = part;
        if (index > 3)
        {
            part->x = ((index + 1) << 4) + 0x28;
            next = index + 1;
        }
        else
        {
            part->x = (index << 4) + 0x28;
            next = index + 1;
        }
        group->parts[index]->y = 0x3C;
        sprite_set_anim(group->parts[index], index + 0xA, -1, NULL, 0);
        group->shown[index] = 0;
        group->delay[index] = index * 5; /* index * 5 */
        group->phase[index] = 0;
        index = next;
    } while (index <= 8);
    group->timer = 1000;
    return group;
}

s32 old_cart_end_banner_update(struct OldCartEndBanner *group)
{
    s32 i;
    s16 left;
    s16 grow;
    u16 scale;

    do
    {
        left = --group->timer;
        if (left <= 0x31F)
            return 2;
        if (left > 0x3B6)
            return 1;
        for (i = 0; i <= 8; i++)
        {
            if ((s16)--group->delay[i] <= 0 && (s16)group->shown[i] == 0)
            {
                group->phase[i] += 4;
                grow = gCosineTable[group->phase[i] & 0xFF] / 64;
                if (grow != 0)
                    scale = grow;
                else
                    scale = 10;
                group->parts[i]->scaleX = scale;
                if ((s16)group->phase[i] > 0x100)
                {
                    group->shown[i] = 1;
                    group->parts[i]->scaleX = 0x100;
                }
            }
        }
        return 0;
    } while (0);
}

/*
 * Creates the group's five parts (one per row, each loaded with record i + 5 and spaced 16 units apart
 * from x = 0x50), sets each part's start values, and starts the group's timer at 90 frames.
 */
struct OldCartFinalBanner *old_cart_final_banner_init(struct OldCartFinalBanner *group)
{
    s32 i;

    for (i = 0; i <= 4; i++)
    {
        group->parts[i] = sprite_new(4, 0x5005, 1, -1, -1, -1, -1);
        group->parts[i]->x = (i << 4) + 0x50;
        group->parts[i]->y = 0x3C;
        sprite_set_anim(group->parts[i], i + 5, -1, NULL, 0);
        sprite_turn_on(group->parts[i]);
        group->shown[i] = 0;
        group->delay[i] = i * 5;
        group->phase[i] = 0;
    }
    group->state = 0;
    group->timer = 90;
    return group;
}

/* Runs the group's wait (state 0, 200 frames), then grows its five parts one after
 * another (state 1): each part starts after its own delay, its growth phase
 * advances 4 a frame, and it is set to full size (0x100) once it passes that.
 * Returns 1 when the growing time is over, else 0. */
s32 old_cart_final_banner_update(struct OldCartFinalBanner *group)
{
    s32 part;
    s16 cosine;
    u16 scale;

    switch (group->state)
    {
    case 0:
        if ((s16)--group->timer <= 0)
        {
            group->timer = 200;
            group->state++;
        }
        break;
    case 1:
        for (part = 0; part <= 4; part++)
        {
            if ((s16)--group->delay[part] <= 0 && group->shown[part] == 0)
            {
                group->phase[part] += 4;
                cosine = gCosineTable[group->phase[part] & 0xFF] / 64;
                if (cosine != 0)
                    scale = cosine;
                else
                    scale = 10;
                group->parts[part]->scaleX = scale;
                if ((s16)group->phase[part] > 0x100)
                {
                    group->shown[part] = 1;
                    group->parts[part]->scaleX = 0x100;
                }
            }
        }
        if ((s16)--group->timer <= 0)
            return 1;
        break;
    }
    return 0;
}

/* Sets up a scene transition: places both heroes on the ground of their views, aims the scene's
   iris camera from luigi to mario's midpoint, turns on the hblank effects, ends the previous step
   (if any) and creates the iris step. */
s32 old_cart_setup_step_run(struct CartStep *prevStep, struct OldCartGame *scene)
{
    struct CartObj *mario;
    struct CartObj *luigi;
    struct Vec2 ref;
    struct Vec2 pos;

    old_cart_game_load_level(scene);
    gSys.palMask = -1;
    mario = scene->mario;
    mario->pos.y = mario->u.hero.floorY = tile_ring_ground_y(&scene->tileBufs[0], mario->pos.x) << 8;
    mario->state = 9;
    luigi = scene->luigi;
    luigi->pos.y = luigi->u.hero.floorY = tile_ring_ground_y(&scene->tileBufs[1], luigi->pos.x) << 8;
    luigi->state = 9;
    ref.x = 0x7800;
    ref.y = scene->luigi->pos.y;
    /* "*&pos": pos has to be addressable before it is used (it lives on the stack from here on) */
    VEC2_COPY(&pos, &scene->mario->pos);
    pos.x -= scene->scroll.x;
    pos.y -= scene->scroll.y;
    old_cart_light_set(scene->light, &ref, &pos, 0x7E);
    old_cart_light_turn_on(scene->light);
    music_play(0, 1, -1);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(2, old_cart_irq_vblank);
    set_irq_callback(4, old_cart_irq_hblank);
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    if (prevStep != NULL)
    {
        OBJ_CALL(prevStep, destroy, 3);
    }
    scene->step =
        old_cart_ready_step_init(heap_new(sizeof(struct CartReadyStep), 1, gHeapTagOldCartNewStep, 0));
    return 1;
}

/* Transition step: shows the banner, and when it starts to leave, sets both heroes running
   and closes an iris on Mario over 30 frames, its centre drifting from the screen centre
   towards Luigi (Mario's sprite turns to follow it). Once the banner is gone, hands over to
   the next step (class E480). */
s32 old_cart_ready_step_run(struct CartReadyStep *step, struct OldCartGame *scene)
{
    s32 i;
    struct OldCartTitle *banner;
    s32 offsetX;
    struct CartStep *next;

    old_cart_game_update_objects(scene);
    switch (step->base.state)
    {
    case 0:
        DISPCNT_SHADOW &= ~DISPCNT_BG2_ON;
        step->unk08 = 0;
        step->base.state++;
    case 1:
        banner = scene->title;
        for (i = 0; i < 5; i++)
            sprite_turn_on(banner->parts[i]);
        step->base.state++;
    case 2:
        if (old_cart_title_update(scene->title) != BANNER_LEAVING) /* still sliding in or waiting */
            break;
        trans_char_start(scene->mario);
        trans_char_start(scene->luigi);
        if (gCartMode.bg2On)
            DISPCNT_SHADOW |= DISPCNT_BG2_ON;
        step->bg2Priority = REG_BUF_BG2CNT & BGCNT_PRIORITY_MASK;
        if (gCartMode.shade == 3)
            REG_BUF_BG2CNT &= ~BGCNT_PRIORITY_MASK;
        step->stepX = (gOldCartGame->luigi->pos.x - 0x7800) / 30;
        step->stepY = (gOldCartGame->luigi->pos.y - 0x5000) / 30;
        step->radius = 0x7E00;
        step->shrink = 0x288;
        step->timer = 30;
        step->base.state++;
    case 3:
        old_cart_title_update(scene->title);
        if (--step->timer > 0)
        {
            scene->flags |= 1;
            old_cart_light_set_radius(scene->light, step->radius >> 8);
            old_cart_light_build_rows(scene->light, &scene->mario->pos);
            scene->light->offset.x += step->stepX;
            scene->light->offset.y += step->stepY;
            step->radius -= step->shrink;
            if (step->radius <= 0x3200)
                step->radius = 0x3200;
            offsetX = scene->light->offset.x >> 8;
            if (offsetX > 10)
                cart_obj_set_anim(scene->mario, 0);
            else if (offsetX > 4)
                cart_obj_set_anim(scene->mario, 4);
            else if (offsetX > -5)
                cart_obj_set_anim(scene->mario, 5);
            else
                cart_obj_set_anim(scene->mario, 6);
            break;
        }
        step->base.state++;
    case 4:
        if (old_cart_title_update(scene->title) == 2) /* banner gone */
        {
            OBJ_CALL(&step->base, destroy, 3);
            next = heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartNewStep, 0);
            old_cart_step_init(next);
            next->klass = &gOldCartPlayStepClass;
            scene->step = next;
        }
        break;
    }
    return 1;
}

/* Runs the scene transition's step while obj is active. When the step returns 1 or 2 (the step is
 * over), obj is released (mode 3) and the game's child slot at +0x1E94 gets the next object: a
 * scan-pool child for 1, a fresh E440-class object for 2. Always returns 1. */
s32 old_cart_play_step_run(struct CartStep *step, struct OldCartGame *scene)
{
    struct CartStep *child;
    s32 stepResult;

    if (step->state == 0)
    {
        stepResult = old_cart_game_update_objects(scene);
        if (stepResult == 1)
        {
            OBJ_CALL(step, destroy, 3);
            scene->step = old_cart_next_step_init(
                heap_new(sizeof(struct CartNextStep), 1, gHeapTagOldCartNewStep, 0), scene);
        }
        else if (stepResult == 2)
        {
            OBJ_CALL(step, destroy, 3);
            child = heap_new(0x18, 1, gHeapTagOldCartNewStep, 0);
            old_cart_step_init(child);
            child->klass = &gOldCartEndStepClass;
            scene->step = child;
        }
    }
    return 1;
}

/* First object of the given kind in the game's object pool, or 0. */
static inline struct CartObj *pool_find_kind(struct OldCartGame *game, u8 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->objects[i] != 0 && game->objects[i]->kind == kind)
            return game->objects[i];
    }
    return 0;
}

/* Makes the step that ends a level: finds the two signs and shows the parts of the end banner. */
struct CartStep *old_cart_next_step_init(struct CartNextStep *step, struct OldCartGame *scene)
{
    s32 i;
    struct OldCartEndBanner *group;

    step->base.state = 0;
    step->base.klass = &gOldCartNextStepClass;
    step->timer = 0;
    step->unk14 = 0;
    step->bars = 0;
    step->marioSign = pool_find_kind(scene, CART_OBJ_MARIO_SIGN);
    step->luigiSign = pool_find_kind(scene, CART_OBJ_LUIGI_SIGN);
    group = scene->endBanner;
    for (i = 0; i < 9; i++)
    {
        if (group->parts[i] != NULL)
            sprite_turn_on(group->parts[i]);
    }
    return &step->base;
}

static inline void trans_track_view(struct CartObj *obj, void *view)
{
    s32 y = (s16)tile_ring_ground_y(view, obj->pos.x) << 8;

    obj->u.hero.floorY = y;
    if (obj->pos.y > y)
    {
        obj->pos.y = y;
        obj->speedX = obj->pos.x - obj->prev.x;
        obj->speedY = y - obj->prev.y;
        obj->prev.x = obj->pos.x;
        obj->prev.y = y;
    }
    else
    {
        cart_obj_update_speed(obj);
    }
}

static inline void trans_fade_step_call(struct CartNextStep *step)
{
    OBJ_CALL(&step->base, destroy, 3);
}

/* Step that ends the stage: the heroes walk on until both are 260 px past the camera (or, after the
 * last scene, the final banner grows in), then the screen fades out and in. */
struct OldCartEndStep
{
    struct CartStep base;
    s32 unk08;
    s32 fade; /* 8.8 */
    s32 timer;
    struct OldCartFinalBanner *group;
};

extern const u8 gHeapTagOldCartClearBanner[];

/* Transition step of class E460, run by the scene transition each frame (returns 1 while it runs, 0 when
   the last scene is done). State 0 waits for the second banner, then starts both heroes and the two
   objects running (65 frames). State 1 keeps them moving and, when the timer runs out, starts the blend
   fade (HBLANK effect). State 2 raises the fade to 0x5000, then frees the scene's objects and either
   ends the transition or sets up the next step (class E4C0). */
s32 old_cart_next_step_run(struct CartNextStep *step, struct OldCartGame *scene)
{
    struct CartStep *nextStep;

    switch (step->base.state)
    {
    case 0:
        scene->flags &= ~1;
        if (old_cart_end_banner_update(scene->endBanner) != 2)
            break;
        OBJ_CALL(scene->mario, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(scene->luigi, update, &scene->tileBufs[1], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->marioSign, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->luigiSign, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        step->timer = 65;
        step->base.state++;
        break;
    case 1:
    {
        s32 speed = scene->gravity;

        cart_obj_move_by_speed(scene->mario, speed);
    }
        {
            s32 speed = scene->gravity;

            cart_obj_move_by_speed(scene->luigi, speed);
        }
        trans_track_view(scene->mario, &scene->tileBufs[0]);
        trans_track_view(scene->luigi, &scene->tileBufs[1]);
        OBJ_CALL(scene->mario, placeSprite, &scene->scroll);
        OBJ_CALL(scene->luigi, placeSprite, &scene->scroll);
        OBJ_CALL(step->marioSign, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_FRAME);
        OBJ_CALL(step->luigiSign, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_FRAME);
        if (--step->timer > 0)
            break;
        REG_BUF_BLDCNT = 0xDF;
        REG_BUF_BLDY = 0x1F;
        step->bars = 0;
        gOldCartLines->barLines = 0;
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, old_cart_irq_hblank_bars);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 2:
        gOldCartLines->barLines = step->bars >> 8;
        step->bars += 0x200;
        if (step->bars <= 0x5000)
            break;
        old_cart_game_free_level(scene);
        music_stop(0);
        if (++scene->level > 4)
        {
            REG_BUF_BLDY = 0;
            trans_fade_step_call(step);
            return 0;
        }
        trans_fade_step_call(step);
        nextStep = heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartNewStep, 0);
        old_cart_step_init(nextStep);
        nextStep->klass = &gOldCartSetupStepClass;
        scene->step = nextStep;
        break;
    }
    return 1;
}

s32 old_cart_end_step_run(struct OldCartEndStep *step, struct OldCartGame *scene)
{
    s32 distA;
    s32 distB;

    switch (step->base.state)
    {
    case 0:
        if (scene->level > 3)
        {
            scene->mario->sprite->rotation = 0;
            scene->luigi->sprite->rotation = 0;
            step->group = old_cart_final_banner_init(
                heap_new(sizeof(struct OldCartFinalBanner), 1, gHeapTagOldCartClearBanner, 0));
            step->base.state = 3;
            break;
        }
        {
            s32 speed = scene->gravity;

            cart_obj_move_by_speed(scene->mario, speed);
        }
        {
            s32 speed = scene->gravity;

            cart_obj_move_by_speed(scene->luigi, speed);
        }
        trans_track_view(scene->mario, &scene->tileBufs[0]);
        trans_track_view(scene->luigi, &scene->tileBufs[1]);
        OBJ_CALL(scene->mario, placeSprite, &scene->scroll);
        OBJ_CALL(scene->luigi, placeSprite, &scene->scroll);
        distA = scene->mario->pos.x - scene->scroll.x;
        distB = scene->luigi->pos.x - scene->scroll.x;
        if (distA <= 0x103FF || distB <= 0x103FF)
            break;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = 0x1F;
        step->fade = 0;
        gOldCartLines->barLines = 0;
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, old_cart_irq_hblank_bars);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 1:
        gOldCartLines->barLines = step->fade >> 8;
        step->fade += 0x400;
        if (step->fade <= 0x5000)
            break;
        step->timer = 60;
        step->base.state++;
    case 2:
        if (--step->timer > 0)
            break;
        if (gCartMode.keepBlend)
        {
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDY = 0;
        }
        else
        {
            REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
            REG_BLDCNT = REG_BUF_BLDCNT;
            REG_BUF_BLDY = 0x1F;
            REG_BLDY = REG_BUF_BLDY;
        }
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    case 3:
        old_cart_game_update_objects(scene);
        if (old_cart_final_banner_update(step->group) == 0)
            break;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = 0x1F;
        step->fade = 0;
        gOldCartLines->barLines = 0;
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, old_cart_irq_hblank_bars);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 4:
        old_cart_game_update_objects(scene);
        gOldCartLines->barLines = step->fade >> 8;
        step->fade += 0x400;
        if (step->fade > 0x5000)
        {
            step->timer = 60;
            step->base.state = 2;
        }
        break;
    }
    return 1;
}

/* Makes the step that starts a level. */
struct CartStep *old_cart_ready_step_init(struct CartReadyStep *step)
{
    step->base.state = 0;
    step->base.klass = &gOldCartReadyStepClass;
    step->unk08 = 0;
    step->timer = 0;
    step->radius = 0x7E00;
    step->unk14 = 0;
    return &step->base;
}

/* Gives a step the base class and state 0. */
void old_cart_step_init(struct CartStep *step)
{
    step->klass = &gOldCartStepClass;
    step->state = 0;
}

/* Releases each of the object's five owned sub-objects that is set, and frees the object's own
 * memory when bit 0 of freeFlags is set. */
void old_cart_final_banner_destroy(struct OldCartFinalBanner *obj, u32 freeFlags)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (obj->parts[i] != NULL)
            sprite_delete(obj->parts[i]);
    }
    if (freeFlags & 1)
        heap_delete(obj);
}

/* Shows the nine parts of the end banner. */
void old_cart_end_banner_show(struct OldCartEndBanner *obj)
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        if (obj->parts[i] != NULL)
            sprite_turn_on(obj->parts[i]);
    }
}

/* Releases the nine parts of the end banner; flags bit 0 also frees the banner itself. */
void old_cart_end_banner_destroy(struct OldCartEndBanner *obj, u32 flags)
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        if (obj->parts[i] != NULL)
            sprite_delete(obj->parts[i]);
    }
    if (flags & 1)
        heap_delete(obj);
}

/* Releases the five parts of the banner at the start of a level. */
void old_cart_title_show(struct OldCartTitle *obj)
{
    s32 i;

    for (i = 0; i < 5; i++)
        sprite_turn_on(obj->parts[i]);
}

/* Releases the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14) that are set, then frees
 * the object itself when flags bit 0 is set. */
void old_cart_title_destroy(struct OldCartTitle *obj, u32 flags)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (obj->parts[i] != NULL)
            sprite_delete(obj->parts[i]);
    }
    if (flags & 1)
        heap_delete(obj);
}

/* Refreshes the sprite of each of the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14)
   with sprite_turn_on. */
void old_cart_pop_banner_show(struct OldCartPopBanner *obj)
{
    s32 i;

    for (i = 0; i < 5; i++)
        sprite_turn_on(obj->parts[i]);
}

/* Releases the five child objects of obj (empty slots are skipped). If bit 0 of flags is set,
   obj's own memory is freed too. */
void old_cart_pop_banner_destroy(struct OldCartPopBanner *obj, u32 flags)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (obj->parts[i] != NULL)
            sprite_delete(obj->parts[i]);
    }
    if (flags & 1)
        heap_delete(obj);
}

/* Hides the counter's marker and stops its effect. */
void old_cart_counter_stop_effect(struct OldCartCounter *score)
{
    score->marker->flags.bits.hidden = 1;
    score->effect = SCORE_EFFECT_NONE;
}

/* Adds delta to the counter, not below 0: it shakes when the value goes down and its marker swings when
 * it goes up, for 100 frames. */
void old_cart_counter_add(struct OldCartCounter *score, s16 delta)
{
    if (score->value + delta < 0)
    {
        score->value = 0;
    }
    else
    {
        score->value = score->value + delta;
    }
    if (delta < 0)
    {
        score->effectTimer = 100;
        score->effect = SCORE_EFFECT_SHAKE;
    }
    else if (delta > 0)
    {
        score->effectTimer = 100;
        score->effect = SCORE_EFFECT_SWING;
    }
}

/* Returns the object's vertical speed (CartObj.speedY, at +0x18). */
s16 old_cart_counter_get(struct OldCartCounter *score)
{
    return score->value;
}

/* Stores value in speedY, but never a negative one: a negative value is stored as 0. */
void old_cart_counter_set(struct OldCartCounter *score, s16 value)
{
    if (value < 0)
    {
        score->value = 0;
    }
    else
    {
        score->value = value;
    }
}

/* Releases the four child sprites of an object (c00, c04, c08, c0C; the null ones are skipped except
 * c0C), then frees the block itself when flags bit 0 is set. */
void old_cart_counter_destroy(struct OldCartCounter *score, u32 flags)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (score->digits[i] != NULL)
        {
            sprite_delete(score->digits[i]);
        }
    }
    sprite_delete(score->marker);
    if (flags & 1)
    {
        heap_delete(score);
    }
}

/* Update of an object that only moves: gains its acceleration, moves, and stays on the ground under it. */
s32 old_cart_flame_update(struct CartObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg)
{
    s32 viewLimitY;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        break;
    default:
        cart_obj_fall(obj, speed);
        viewLimitY = tile_ring_ground_y(ctx, obj->pos.x) << 8;
        if (obj->pos.y > viewLimitY)
            obj->pos.y = tile_ring_ground_y(ctx, obj->pos.x) << 8;
        break;
    }
    return 0;
}

/* Switches obj to the gOldCartFlameClass class, then resets it. flags bit 0 also frees obj (see cart_obj_destroy). */
void old_cart_flame_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartFlameClass;
    cart_obj_destroy(obj, flags);
}

/* Initialises a transition object from its init record, sets its behavior to gOldCartFlameClass,
 * stores kind in its slot pair and creates the sprite. Returns obj. */
struct CartObj *old_cart_flame_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartFlameClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Empty placeholder method: does nothing. */
void old_cart_lamp_place_sprite(void)
{
}

/* Update of an object that does nothing: shows its sprite near the screen and hides it when it leaves
 * (state 1). */
s32 old_cart_lamp_update(struct CartObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = 1;
        break;
    }
    return 0;
}

/* Gives a transition object the class-E560 behaviour table, then resets it with the given flags (see
 * cart_obj_destroy). */
void old_cart_lamp_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartLampClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a lamp (class E560) with its sprite. */
struct CartObj *old_cart_lamp_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLampClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Gives the transition object the E520 behaviour table, then resets it (cart_obj_destroy; arg is its flags). */
void old_cart_battery_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartBatteryClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a battery (class E520) with its sprite; its start position is its home spot. */
struct CartObj *old_cart_battery_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 speed)
{
    s32 startX;
    s32 startY;

    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartBatteryClass;
    obj->u.battery.param = speed;
    startX = obj->pos.x;
    startY = obj->pos.y;
    obj->u.battery.home.x = startX;
    obj->u.battery.home.y = startY;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Gives a transition object the E5A0 behavior and resets it with the given flags (see cart_obj_destroy). */
void old_cart_cheep_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartCheepClass;
    cart_obj_destroy(obj, flags);
}

/* Initialises obj from record, gives it the class-E5A0 behaviour table with the given kind, creates its
 * sprite, and returns obj. */
struct CartObj *old_cart_cheep_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartCheepClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Update of the end sign on Luigi's ground: stands on the ground and, once the level ends, shows
 * sprite kind 0x3C, whose animation holds its last frame. */
s32 old_cart_luigi_sign_update(struct CartObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg)
{
    struct Sprite *sprite;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 1;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        break;
    case CART_MSG_LEVEL_END:
        obj->state = 2;
        break;
    default:
        switch (obj->state)
        {
        case 0:
            break;
        case 1:
            obj->pos.y = tile_ring_ground_y(ctx, obj->pos.x) << 8;
            break;
        case 2:
            cart_obj_set_anim(obj, 0x3c);
            sprite = cart_obj_get_sprite(obj);
            sprite->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        }
    }
    return 0;
}

/* Gives a transition object the E5e0 class and resets it with the given flags (see cart_obj_destroy). */
void old_cart_luigi_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartLuigiSignClass;
    cart_obj_destroy(obj, flags);
}

/* Makes the end sign on Luigi's ground (class E5e0) with its sprite. */
struct CartObj *old_cart_luigi_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLuigiSignClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object's sprite and its second sprite at its position relative to the camera. */
void old_cart_mario_sign_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    cart_obj_place_sprite(obj, cam);
    if (obj->u.overlay.sprite != NULL)
    {
        obj->u.overlay.sprite->x = (-cam->x + obj->pos.x) >> 8;
        obj->u.overlay.sprite->y = (-cam->y + obj->pos.y) >> 8;
    }
}

/* Gives the object the E620 class. A child object it already holds is released first, then the
 * object is reset with flags. */
void old_cart_mario_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartMarioSignClass;
    if (obj->u.overlay.sprite != NULL)
    {
        sprite_delete(obj->u.overlay.sprite);
        obj->u.overlay.sprite = NULL;
    }
    cart_obj_destroy(obj, flags);
}

/* In state 1, this char checks the two chars in the scene's slots 0x1C98 and 0x1C9C: each one this
 * char is left of goes to state 6, and when both are, this char goes to state 2. Returns 1 when this
 * char is already in state 2. */
s32 old_cart_diamond_goal_update(struct CartObj *obj)
{
    struct CartObj *other;
    s32 behind;

    switch (obj->state)
    {
    case 0:
        return 0;
    case 1:
        behind = 0;
        other = gOldCartGame->mario;
        if (obj->pos.x - other->pos.x < 0)
        {
            behind = 1;
            other->state = 6;
        }
        other = gOldCartGame->luigi;
        if (obj->pos.x - other->pos.x < 0)
        {
            behind += 1;
            other->state = 6;
        }
        if (behind > 1)
            obj->state = 2;
        return 0;
    case 2:
        return 1;
    }
    return 0;
}

/* Gives the object the E660 behaviour table, then resets it (cart_obj_destroy; flags is its flags). */
void old_cart_diamond_goal_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartDiamondGoalClass;
    cart_obj_destroy(obj, flags);
}

/* Initialises obj from record, gives it the class-E660 behaviour table with the given kind, sets its state
 * to 1, and returns obj. */
struct CartObj *old_cart_diamond_goal_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartDiamondGoalClass;
    obj->u.param = kind;
    obj->state = 1;
    return obj;
}

/* Update of a cloud: drifts left; once it is more than 32 px left of the screen it comes back 512-1023
 * px further right. */
u32 old_cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    obj->pos.x -= obj->u.pole.drift;
    if (obj->pos.x - *scrollX < -0x2000)
    {
        obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Creates a cloud's sprite (1.25 times as big when variant is 1), puts it at y 160 and shows it. */
void old_cart_pole_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        cart_obj_get_sprite(obj)->scaleX = 0x140;
        cart_obj_get_sprite(obj)->scaleY = 0x140;
    }
    obj->pos.y = 0xA000;
    OBJ_CALL(obj, showSprite);
}

/* Gives a transition object the E820 child vtable as its behavior and resets it with the given flags (see
 * cart_obj_destroy). */
void old_cart_pole_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartPoleClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a cloud (class E820), moved right by a random 512-1023 px. */
struct CartObj *old_cart_pole_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartPoleClass;
    obj->u.pole.param = kind;
    obj->u.pole.drift = 0;
    obj->u.pole.unk4 = 0;
    obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

/* Placeholder method for a transition class that has nothing to do: always returns 0. */
s32 old_cart_empty_obj_update(void)
{
    return 0;
}

/* Gives a transition child object the E860 behaviour table, then resets it from animation record `record`. */
void old_cart_empty_obj_destroy(struct CartObj *obj, u32 record)
{
    obj->klass = &gOldCartEmptyObjClass;
    cart_obj_destroy(obj, record);
}

/* Initialises obj from its init record, gives it the gOldCartEmptyObjClass class and stores kind in
 * its slot pair. Returns obj. */
struct CartObj *old_cart_empty_obj_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartEmptyObjClass;
    obj->u.param = kind;
    return obj;
}

/* Switches obj to the gOldCartBooClass class (sibling of cart_boo_destroy): its child, if it has one, runs its mode-3 handler,
 * then obj is reset with flags. */
void old_cart_boo_destroy(struct CartObj *obj, u32 flags)
{
    struct CartObj *child;

    obj->klass = &gOldCartBooClass;
    child = obj->u.boo.child;
    if (child != NULL)
    {
        OBJ_CALL(child, destroy, 3);
    }
    cart_obj_destroy(obj, flags);
}

/* Prepares a transform object for drawing by placing its sprite relative to the camera. */
void old_cart_late_diamond_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    cart_obj_place_sprite(obj, cam);
}

/* Gives a transition child object the E6A0 behaviour table, then resets it from animation record `record`. */
void old_cart_late_diamond_destroy(struct CartObj *obj, u32 record)
{
    obj->klass = &gOldCartLateDiamondClass;
    cart_obj_destroy(obj, record);
}

/* Initialises a transition object from its init record, makes it a child with the
 * gOldCartLateDiamondClass behavior, stores kind in its slot pair and resets its state. Returns obj. */
struct CartObj *old_cart_late_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLateDiamondClass;
    obj->u.param = kind;
    obj->state = 0;
    return obj;
}

/* Places the object on screen relative to the camera (cart_obj_place_sprite). */
void old_cart_diamond_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    cart_obj_place_sprite(obj, cam);
}

/* Gives the object the E6E0 transition-child behaviour table, then resets it (cart_obj_destroy; flags is its
 * flags). */
void old_cart_diamond_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartDiamondClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a coin (class E6e0) with its sprite; the sprite of a variant 0 coin starts at (0x120, 0x120). */
struct CartObj *old_cart_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartDiamondClass;
    obj->u.param = kind;
    obj->state = 0;
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 0)
    {
        obj->sprite->scaleX = 0x120;
        obj->sprite->scaleY = 0x120;
    }
    return obj;
}

/* Gives a transition child the E720 class and resets it with the given flags (see cart_obj_destroy). */
void old_cart_homing_bat_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartHomingBatClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a flyer (class E720), waiting, with its sprite. */
struct CartObj *old_cart_homing_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartHomingBatClass;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->state = 2;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Knocks the object away: y speed 100, falling with -speed; its bob and its sprite's rotation stop. */
void old_cart_ground_bat_knock_away(struct CartObj *obj, s32 arg)
{
    obj->speedY = 0x64;
    obj->accelY = -arg;
    obj->u.mover.phase = 0;
    cart_obj_get_sprite(obj)->rotation = 0;
    obj->state = 3;
}

/* Sets the object walking toward the lead character (the scene's entry at 0x1C98): it turns to
   face that side at speed 0x200 (or -0x200), stops vertically, and goes into state 1. Its sprite
   is switched to kind 0x16 first if it has one. */
void old_cart_ground_bat_walk_to_mario(struct CartObj *obj)
{
    if (cart_obj_get_sprite(obj) != NULL)
    {
        cart_obj_set_anim(obj, 0x16);
        cart_obj_get_sprite(obj)->rotation = 0;
    }
    if (obj->pos.x > gOldCartGame->mario->pos.x)
    {
        obj->speedX = 0x200;
    }
    else
    {
        obj->speedX = -0x200;
    }
    obj->speedY = 0;
    obj->state = 1;
}

/* Gives a transition child object the E760 behaviour table, then resets it from animation record `record`. */
void old_cart_ground_bat_destroy(struct CartObj *obj, u32 record)
{
    obj->klass = &gOldCartGroundBatClass;
    cart_obj_destroy(obj, record);
}

/* Initialises a transition child from its init record, with the given kind, and creates its sprite. */
struct CartObj *old_cart_ground_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartGroundBatClass;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object on screen relative to the camera, then copies its position onto its two
 * attached sprites: slot 3C (lowered 8 px below the object's centre) and slot 40 (same as the
 * object's own sprite). */
void old_cart_luigi_dropper_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    cart_obj_place_sprite(obj, cam);
    if (obj->u.dropper.shadow != NULL)
    {
        obj->u.dropper.shadow->x = (-cam->x + obj->pos.x) >> 8;
        obj->u.dropper.shadow->y = ((-cam->y + obj->u.dropper.groundY) >> 8) + 8;
    }
    if (obj->u.dropper.dust != NULL)
    {
        obj->u.dropper.dust->x = cart_obj_get_sprite(obj)->x;
        obj->u.dropper.dust->y = cart_obj_get_sprite(obj)->y;
    }
}

/* Creates the object's sprite at three quarters of its size. */
void old_cart_dropper_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    cart_obj_get_sprite(obj)->scaleX = 0xC0;
    cart_obj_get_sprite(obj)->scaleY = 0xC0;
}

/* Gives the object the class E7a0, releases its dust and shadow sprites and resets it (flags bit 0
 * frees it). */
void old_cart_luigi_dropper_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartLuigiDropperClass;
    if (obj->u.dropper.dust != NULL)
    {
        sprite_delete(obj->u.dropper.dust);
        obj->u.dropper.dust = NULL;
    }
    if (obj->u.dropper.shadow != NULL)
    {
        sprite_delete(obj->u.dropper.shadow);
        obj->u.dropper.shadow = NULL;
    }
    cart_obj_destroy(obj, flags);
}

/* Places the object on screen relative to the camera, then copies its position onto its two attached
 * sprites: slot 40 (same as the object's own sprite) first, then slot 3C (lowered 8 px below the object's
 * centre). The sibling old_cart_luigi_dropper_place_sprite does the same two steps in the other order. */
void old_cart_mario_dropper_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    cart_obj_place_sprite(obj, cam);
    if (obj->u.dropper.dust != NULL)
    {
        obj->u.dropper.dust->x = cart_obj_get_sprite(obj)->x;
        obj->u.dropper.dust->y = cart_obj_get_sprite(obj)->y;
    }
    if (obj->u.dropper.shadow != NULL)
    {
        obj->u.dropper.shadow->x = (-cam->x + obj->pos.x) >> 8;
        obj->u.dropper.shadow->y = ((-cam->y + obj->u.dropper.groundY) >> 8) + 8;
    }
}

/* Gives obj the gOldCartMarioDropperClass behaviour: releases its two child objects, then resets it with flags. */
void old_cart_mario_dropper_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartMarioDropperClass;
    if (obj->u.dropper.dust != NULL)
    {
        sprite_delete(obj->u.dropper.dust);
        obj->u.dropper.dust = NULL;
    }
    if (obj->u.dropper.shadow != NULL)
    {
        sprite_delete(obj->u.dropper.shadow);
        obj->u.dropper.shadow = NULL;
    }
    cart_obj_destroy(obj, flags);
}

/* Zeroes the u16 at +0x0C of obj's sprite (the field trans_reset_char resets too). */
void old_cart_hero_reset(struct CartObj *obj)
{
    obj->sprite->rotation = 0;
}

/* Starts a hero running: the level's walk speed (100 less for the second hero), state 2. */
void old_cart_hero_start_run(struct CartObj *obj)
{
    s32 speed;

    if (obj->kind == 0)
    {
        speed = gOldCartLevels[gOldCartGame->level].walkSpeed;
    }
    else
    {
        speed = gOldCartLevels[gOldCartGame->level].walkSpeed - 0x64;
    }
    obj->speedX = speed;
    obj->state = 2;
}

/* Puts a hero on the ground under it, state 9. */
void old_cart_hero_put_on_ground(struct CartObj *obj, struct TileRing *view)
{
    s32 ground = tile_ring_ground_y(view, obj->pos.x) << 8;

    obj->u.hero.floorY = ground;
    obj->pos.y = ground;
    obj->state = 9;
}

/* Keeps a hero on or above the ground (kept in floorY): when it is below, it is snapped up and its
 * speed set from the move, otherwise the speed is updated. */
void old_cart_hero_keep_above_ground(struct CartObj *obj, struct TileRing *view)
{
    s32 ground = tile_ring_ground_y(view, obj->pos.x) << 8;

    obj->u.hero.floorY = ground;
    if (obj->pos.y > ground)
    {
        s32 x;

        obj->pos.y = ground;
        x = obj->pos.x;
        obj->speedX = x - obj->prev.x;
        obj->speedY = ground - obj->prev.y;
        obj->prev.x = x;
        obj->prev.y = ground;
    }
    else
    {
        cart_obj_update_speed(obj);
    }
}

/* Moves the object by its speed, with dy as an extra vertical offset (see cart_obj_move_by_speed). */
void old_cart_hero_move_by_speed(struct CartObj *obj, struct TileRing *unused, s32 dy)
{
    cart_obj_move_by_speed(obj, dy);
}

/* Clamps the object's Y position to maxY when it has gone past it (further down the screen); its vertical
 * speed is stopped too. */
void old_cart_hero_clamp_y(struct CartObj *obj, s32 maxY)
{
    if (obj->pos.y > maxY)
    {
        obj->pos.y = maxY;
        obj->speedY = 0;
    }
}

/* Switches obj to the e8e0 class: installs its behaviour table, releases the sprite of its child
   (the child's class gets mode 3 first), then resets the object with flags. */
void old_cart_hero_destroy(struct CartObj *obj, u32 flags)
{
    struct CartObj *child;

    obj->klass = &gOldCartHeroClass;
    if (obj->u.hero.child != NULL)
    {
        cart_obj_free_sprite(obj->u.hero.child);
        child = obj->u.hero.child;
        if (child != NULL)
        {
            OBJ_CALL(child, destroy, 3);
        }
    }
    cart_obj_destroy(obj, flags);
}

/* Makes a hero (class E8e0) with its sprite; flags are its CHAR_FLAG_*. */
struct CartObj *old_cart_hero_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartHeroClass;
    obj->state = 0;
    obj->u.hero.param = 0;
    obj->u.hero.flags = kind;
    obj->u.hero.unkC = 0;
    obj->u.hero.child = NULL;
    obj->u.hero.floorY = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Starts the transition's child list: allocates the step that ends the level and starts it,
 * and frees what the end banner holds. */
void old_cart_game_next_level(struct OldCartGame *scene)
{
    struct CartNextStep *step = heap_new(sizeof(struct CartNextStep), 1, gHeapTagOldCartNewStep, 0);

    scene->step = old_cart_next_step_init(step, scene);
    old_cart_end_banner_show(scene->endBanner);
}

/* Sets the step the scene is at; see old_cart_play_step_run. */
void old_cart_game_set_step(struct OldCartGame *scene, struct CartStep *step)
{
    scene->step = step;
}

struct CartObj *old_cart_game_find_obj(struct OldCartGame *game, s32 kind)
{
    s32 i = 0;
    struct CartObj **slot = game->objects;
    struct CartObj *obj;

    /* Returns the first object in the game's object pool (objects, 0x100 slots) whose kind
       is kind, or 0 if there is none. */
    for (; i <= 0xFF; i++)
    {
        obj = slot[0];
        if (obj != NULL && obj->kind == kind)
            return obj;
        slot++;
    }
    return NULL;
}

/* the first free place in the scene's object list */
static inline s32 trans_free_slot(struct OldCartGame *game)
{
    s32 i;

    for (i = 0; i < 0x100; i++)
        if (game->objects[i] == NULL)
            return i;
    return -1;
}

/* Spawns an object of the kind described by spec in the first free slot of the game's object pool
   (objects, 0x100 entries), stores it there and returns it. */
struct CartObj *old_cart_game_spawn(struct OldCartGame *game, const struct CartSpawn *spawn)
{
    s32 slot = trans_free_slot(game);

    return game->objects[slot] = old_cart_obj_create(game, spawn);
}

/* Index of the first empty slot in the game's object pool (CartGame.objects, 0x100 entries), or -1 if the
 * pool is full. */
s32 old_cart_game_find_free_slot(struct OldCartGame *game)
{
    s32 slot;

    for (slot = 0; slot < 0x100; slot++)
    {
        if (game->objects[slot] == NULL)
            return slot;
    }
    return -1;
}

/*
 * Runs once per frame for the scroll effect: DMA3 copies the hblank line table
 * (gOldCartLines, its lines start at +4) into the registers, then calls the scene's
 * frame handler. If the handler returns 0, the transition is over and old_cart_game_destroy tears it down.
 */
void old_cart_game_update(struct OldCartGame *scene)
{
    DmaCopy32(3, scene->light, gOldCartLines->lines, 0x500);
    if (OBJ_CALL(scene->step, run, scene) == 0 && scene != NULL)
    {
        old_cart_game_destroy(scene, 3);
    }
}

/* Inserts a transition child task at priority kind and sets its class to gOldCartDrawTaskClass (the scene's child
 * task class). Returns obj. */
struct Task *old_cart_draw_task_init(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gOldCartDrawTaskClass;
    return task;
}

// Empty callback slot: does nothing. Its caller isn't identified yet, so it keeps the address-based name.
void old_cart_end_step_nop(void)
{
}

/* Release handler for objects of the E920 class: switches the object to gOldCartStepClass, then
 * frees its memory when flags bit 0 (free) is set. */
void old_cart_end_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
    {
        heap_delete(step);
    }
}

/* Makes the step of class E440 (the end of the stage). */
struct CartStep *old_cart_end_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartEndStepClass;
    return step;
}

/* Empty callback: a slot in a handler table that does nothing. */
void old_cart_next_step_nop(void)
{
}

/* Destructor for a ChildRec: sets its class to gOldCartStepClass, then frees the object when flags bit 0
 * is set. */
void old_cart_next_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
    {
        heap_delete(step);
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as nop_method_1). */
void old_cart_play_step_nop(void)
{
}

/* Resets the child's class to gOldCartStepClass. When flags bit 0 is set, also frees the child. */
void old_cart_play_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
    {
        heap_delete(step);
    }
}

/* Makes the step of class E480. */
struct CartStep *old_cart_play_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartPlayStepClass;
    return step;
}

/* Empty placeholder callback: does nothing. */
void old_cart_ready_step_nop(void)
{
}

/* Releases a ChildRec: sets its class to gOldCartStepClass, then frees the object when flags bit 0 is
 * set. */
void old_cart_ready_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
    {
        heap_delete(step);
    }
}

/* Empty placeholder method: does nothing. */
void old_cart_setup_step_nop(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void old_cart_setup_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
    {
        heap_delete(step);
    }
}

/* Makes the step of class E4c0 (the setup of a level). */
struct CartStep *old_cart_setup_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartSetupStepClass;
    return step;
}

/* Sets up a CartObj from its level-table record: position (8.8 fixed point), speed and state
 * cleared, and the sprite fields copied for cart_obj_create_sprite. */
struct CartObj *cart_obj_init(struct CartObj *obj, const struct CartSpawn *spawn)
{
    obj->klass = &gCartObjClass;
    obj->pos.x = obj->prev.x = spawn->x << 8;
    obj->pos.y = obj->prev.y = spawn->y << 8;
    obj->speedX = 0;
    obj->speedY = 0;
    obj->accelX = 0;
    obj->accelY = 0;
    obj->state = 0;
    obj->kind = spawn->kind;
    obj->variant = spawn->variant;
    obj->spriteBank = spawn->spriteBank;
    obj->width = spawn->width;
    obj->height = spawn->height;
    obj->spriteId = spawn->spriteId;
    obj->anim = spawn->anim;
    obj->depth = spawn->depth;
    obj->priority = spawn->priority;
    obj->sprite = NULL;
    obj->flags = 0;
    return obj;
}

/* Creates the object's sprite, unless it has one or its record has none (spriteId 0xFF), at its
 * position with its depth, priority and animation. */
void cart_obj_create_sprite(struct CartObj *obj, u32 unused)
{
    struct Sprite *sprite;

    sprite = obj->sprite;
    if (sprite != NULL)
    {
        return;
    }
    if (obj->spriteId == 0xFF)
    {
        return;
    }
    obj->sprite = sprite_new(obj->spriteBank, obj->spriteId, 0, -1, -1, -1, -1);
    obj->sprite->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->sprite, obj->priority);
    obj->sprite->x = obj->pos.x >> 8;
    obj->sprite->y = obj->pos.y >> 8;
    /* the last argument is 0: the old, empty sprite pointer */
    sprite_set_anim(obj->sprite, obj->anim, -1, NULL, (u32)sprite);
}

/* The object's sprite. */
struct Sprite *cart_obj_get_sprite(struct CartObj *obj)
{
    return obj->sprite;
}

/* Releases the object's sprite slots, if it has a sprite. */
void cart_obj_hide_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
    {
        sprite_turn_off(obj->sprite);
    }
}

/* Advances the object's sprite animation, if it has a sprite. */
void cart_obj_show_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
    {
        sprite_turn_on(obj->sprite);
    }
}

/* Empty placeholder callback: does nothing. */
void cart_obj_nop(void)
{
}

/* Gives the object the gCartObjClass behavior (its class table of callbacks). */
void cart_obj_init_class(struct CartObj *obj)
{
    obj->klass = &gCartObjClass;
}

/* Switches the object's sprite to animation `kind`, unless it already shows it. */
void cart_obj_set_anim(struct CartObj *obj, s16 kind)
{
    struct Sprite *sprite = obj->sprite;

    if (sprite != NULL && sprite->anim != kind)
    {
        sprite_set_anim(sprite, kind, 0, NULL, 0);
    }
}

/* Places the object's sprite on screen: its world position (posX, posY) minus the camera position, in
 * pixels (>> 8). */
void cart_obj_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    if (obj->sprite != NULL)
    {
        obj->sprite->x = (-cam->x + obj->pos.x) >> 8;
        obj->sprite->y = (-cam->y + obj->pos.y) >> 8;
    }
}

/* Sets the speed to how far the object moved since the last call. */
void cart_obj_update_speed(struct CartObj *obj)
{
    s32 x = obj->pos.x;
    s32 y;

    obj->speedX = x - obj->prev.x;
    y = obj->pos.y;
    obj->speedY = y - obj->prev.y;
    obj->prev.x = x;
    obj->prev.y = y;
}

/* Moves the object by its speed; extraY is added to the y movement. */
void cart_obj_move_by_speed(struct CartObj *obj, s32 extraY)
{
    obj->pos.x += obj->speedX;
    obj->pos.y = obj->pos.y + obj->speedY + extraY;
}

/* Frees the object's sprite (its list entry and slots, via sprite_delete) and clears the pointer.
 * Objects without a sprite are skipped. */
void cart_obj_free_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
    {
        sprite_delete(obj->sprite);
        obj->sprite = NULL;
    }
}

/* Resets obj to the class-E940 behaviour table and releases its sprite; when flags bit 0 is set, also
 * frees the object. */
void cart_obj_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartObjClass;
    cart_obj_free_sprite(obj);
    if (flags & 1)
    {
        heap_delete(obj);
    }
}

/* Clears bit 1 of the object's flags. cart_obj_set_flag_2 sets the same bit. */
void cart_obj_clear_flag_2(struct CartObj *obj)
{
    obj->flags &= 0xFD;
}

/* Sets bit 1 of the object's flags. cart_obj_clear_flag_2 clears it, cart_obj_test_flag_2 reads it. */
void cart_obj_set_flag_2(struct CartObj *obj)
{
    obj->flags |= 2;
}

/* Returns bit 1 of the object's flags, which cart_obj_set_flag_2 sets and cart_obj_clear_flag_2 clears. */
u8 cart_obj_test_flag_2(struct CartObj *obj)
{
    return obj->flags & 2;
}

/* Clears bit 0 of the object's flags (the "near the screen" flag). cart_obj_set_near sets it,
 * cart_obj_is_near reads it. */
void cart_obj_clear_near(struct CartObj *obj)
{
    obj->flags &= 0xFE;
}

/* Sets bit 0 (near the screen) of the object's flags. cart_obj_clear_near clears it, cart_obj_is_near
 * reads it. */
void cart_obj_set_near(struct CartObj *obj)
{
    obj->flags |= 1;
}

/* Returns bit 0 of the object's flags: set while the object is near the screen (cart_obj_set_near
 * sets it, cart_obj_clear_near clears it). */
u32 cart_obj_is_near(struct CartObj *obj)
{
    return obj->flags & 1;
}
