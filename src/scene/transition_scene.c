/* Transition scene: camera and water effects, the transition scene task with its spawned
 * objects, banners and children, plus sprite helpers and near-screen flags. */

#include "global.h"
#include "struct/vec2.h"
#include "struct/sys.h"
#include "struct/trans_step.h"
#include "struct/game_mode.h"
#include "struct/vt_slot.h"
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
#include "struct/tile_ring.h"
#include "struct/trans_level.h"
#include "struct/trans_obj.h"
#include "struct/task.h"

struct EndBanner;
struct ScoreDisplay;
struct SlideBanner;
struct CamObj;
struct TransStep;
struct TransObj;

/* The first transition scene (transition_scene_init builds it, transition_exit tears it down).
 * Below its water line the hblank handlers swap in a darker palette and shift BG1 by a per-line
 * wave offset. Positions and scrolls are 24.8 fixed point. */
struct TransScene
{
    struct Task task;
    struct TileRing tileBufs[3]; /* BG1 (hero A's ground), BG3 (hero B's ground), BG0 */
    s32 bg1OffsetX; /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;
    struct TransObj *objects[256];
    struct TransObj *heroA; /* the one in the lead */
    struct TransObj *heroB;
    s16 gravity; /* passed to every object's update */
    u8 filler1CA2[2];
    struct Vec2 scroll; /* BG1's */
    u8 filler1CAC[4];
    u16 unk1CB0;
    u8 unk1CB2;
    u8 unk1CB3;
    u16 flags;
    u8 filler1CB6[2];
    struct ScoreDisplay *score;
    struct CamObj *cam;
    u16 unk1CC0;
    s16 waterLine;           /* scanline; 0: no water */
    u16 waterPalette[0x40];  /* used below the water line: the scene's palette halved */
    u16 waveOffsets[0xA0];   /* added to BG1's horizontal scroll, per scanline */
    u16 wavePhase;           /* +2 each frame */
    u8 filler1E86[2];
    struct SlideBanner *banner;
    struct EndBanner *endBanner;
    struct DialogWindow *window;
    struct TransStep *step; /* the step running now */
    u16 heroSpeed;           /* the level's walkSpeed */
    u16 heroSlowSpeed;       /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed;           /* upward speed a jump starts with */
    u8 filler1EA0[2];
    u8 level;                /* index into gSceneLayerSetupTable (gGameMode & 0x1F) */
    u8 filler1EA3;
    struct Task *drawTask; /* runs update_bg_scroll_shadows */
};

extern struct TransScene *gHblankFxState;

struct Sprite;

struct HblankLine
{
    u16 scrollX;               /* BG2HOFS */
    u16 scrollY;               /* BG2VOFS */
    u16 blend;               /* BLDALPHA: EVA | EVB << 8 */
    u16 unk6;
};

#define CAM_FLAG_ON 1      /* the lines give BG2's scroll and blend */
#define CAM_FLAG_GROWING 4 /* scale grows towards targetScale, else it shrinks */

/* The circle of light around hero A in the first transition scene, which BG2 draws scanline by scanline
 * (irq_hblank_fx_bg). The second scene's struct IrisObj is the same without the lines. 24.8 fixed point. */
struct CamObj
{
    struct HblankLine lines[0xA0];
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

#define IRQ_SLOT_HBLANK 4 /* set_irq_callback */

struct HblankTable
{
    s16 waterLine;               /* first scanline of the water effect (water line plus its bob) */
    u16 barLines; /* height of the black bars at the top and bottom of the screen, scanlines */
    struct HblankLine lines[0xA0]; /* per scanline: BG2HOFS, BG2VOFS, BLDALPHA */
};

extern struct HblankTable *gHblankTablePtr;
extern const u8 gClassE420[];

extern const u8 gClassE430[];
extern const u8 gHeapTagOtkd[];
extern const u8 gHeapTagWork[];
extern const u8 gHeapTagLigh[];
extern const u8 gHeapTagScor[];
extern const u8 gHeapTagHbwk[];
extern const u8 gHeapTagPhaz[];
extern const struct TransLevel gSceneLayerSetupTable[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Sets up a camera (struct CamObj) in a freshly allocated block: zeroes the scroll and
   wobble state, then fills the hblank line table (the block's first 0x500 bytes, one
   HblankLine per scanline) with the fade for the current game mode. */
void *obj_init_ext_fields(void *obj)
{
    struct CamObj *cam = obj;
    struct HblankLine *lines;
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
        if (gGameMode.shade > 1)
        {
            /* fade-in: alpha falls off with the distance from the middle line (0x50) */
            s32 dist = i - 0x50;

            if (dist < 0)
            {
                dist = -dist;
            }
            lines[i].blend = ((0x10 - dist / 5) << 8) | 0x10;
        }
        else if (gGameMode.shade == 1)
        {
            s32 fade = gGameMode.alpha;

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
void cam_pan_by_keys(struct CamObj *cam)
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
void cam_scroll_anim(struct CamObj *cam, u8 enable)
{
    cam_pan_by_keys(cam);
    if ((cam->flags.half & CAM_FLAG_ON) != 0)
    {
        if (enable != 0)
        {
            if ((cam->flags.half & CAM_FLAG_GROWING) != 0)
            {
                cam->scale += cam->scaleStep;
                if (cam->scale >= cam->targetScale)
                {
                    cam->scale = cam->targetScale;
                    cam->flags.half &= ~CAM_FLAG_GROWING;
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
}

/* Camera update for a followed point: clamps the camera offset so the point plus the offset stays on screen,
   runs the vertical wobble (cam_start_wobble) along a cosine until its phase passes 0xFF, sets the
   scroll to -(point + offset) and, during vblank, rebuilds the per-line table. */
void cam_follow_target(struct CamObj *cam, struct Vec2 *target)
{
    s32 x = cam->offset.x + target->x;
    s32 y = cam->offset.y + target->y;
    u16 phase;
    s32 step;
    s32 nextPhase;
    s32 cosine;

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
        cosine = gCosineTable[*(u8 *)&cam->wobblePhase];
        if (cosine < 0)
        {
            cosine += 0x3F;
        }
        step = (cosine >> 6) * 3;
        cam->unk51C = step;
        cam->wobbleY = step;
        cam->offset.x += cam->wobbleX;
        cam->offset.y += (s16)cam->wobbleY;
    }
    cam->scroll.x = -(target->x + cam->offset.x);
    cam->scroll.y = -(target->y + cam->offset.y);
    if (REG_VCOUNT >= SCREEN_HEIGHT)
    {
        cam_build_line_table(cam, target);
    }
}

/* Builds the per-scanline window table for a circular window of radius
   cam->scale around the point pos, offset by the camera. Scanlines outside
   the circle are masked; inside, each line gets its left and right edges.
   The table is written over cam, which holds it as HblankLine entries. */
void cam_build_line_table(struct CamObj *cam, struct Vec2 *pos)
{
    s32 cx = (pos->x + cam->offset.x) >> 8;
    s32 cy = (pos->y + cam->offset.y) >> 8;
    s32 r = (cam->radius * (cam->scale / 256)) / 256;
    s32 i;
    struct HblankLine *lines = cam->lines;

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
void cam_set_factor(struct CamObj *cam, s32 factor)
{
    cam->radius = factor;
}

/* Starts to grow the light to the given scale, in ten frames. */
void cam_start_scroll_to(struct CamObj *cam, s32 radius)
{
    cam->flags.half |= CAM_FLAG_GROWING;
    cam->targetScale = radius;
    cam->scaleStep = (radius - cam->scale) / 10;
}

/* Builds the camera's line table as if the target were at the origin (0, 0). */
void call_zeroed_arg_block_b(struct CamObj *cam)
{
    struct Vec2 origin;

    origin.y = 0;
    origin.x = 0;
    cam_build_line_table(cam, &origin);
}

/* Turns the light off: BG2's scroll and blend are no longer set per line. */
void obj_clear_halfword_528_bit0(struct CamObj *cam)
{
    cam->flags.half &= ~CAM_FLAG_ON;
}

/* Turns the light on: the hblank handlers take BG2's scroll and the blend per line from
 * gHblankTablePtr. */
void cam_enable_scroll(struct CamObj *cam)
{
    cam->flags.half |= CAM_FLAG_ON;
}

/* Starts a vertical wobble of the light (cam_follow_target runs it), first step `step`. */
void cam_start_wobble(struct CamObj *cam, s32 step)
{
    cam->wobblePhase = 1;
    cam->wobbleY = step;
}

/* Returns 1 when the target point lies within three quarters of the camera's window radius
   (scaled by its factor) from the origin point, offset by the camera's pan; 0 otherwise. */
s32 cam_target_within_range(struct CamObj *cam, struct Vec2 *target, struct Vec2 *origin)
{
    s32 originX;
    s32 originY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 reach;
    s32 dist;
    s32 *factor;

    originX = origin->x + cam->offset.x;
    originY = origin->y + cam->offset.y;
    dx = target->x - originX;
    dy = target->y - originY;
    dist = SQRT(dx * dx + dy * dy);
    factor = &cam->radius;
    radius = cam->scale / 0x100 * *factor;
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

void cam_setup_relative(struct CamObj *cam, struct Vec2 *target, struct Vec2 *anchor, s32 zoom)
{
    /* Sets the camera's zoom and makes its offset relative to the anchor point: the offset becomes
       target - anchor, the line table is rebuilt around the anchor and scrolling is enabled. */
    struct Vec2 *offset;

    cam->radius = zoom;
    offset = &cam->offset;
    *offset = *anchor;
    offset->x = target->x - offset->x;
    cam->offset.y = target->y - cam->offset.y;
    cam_build_line_table(cam, anchor);
    cam_enable_scroll(cam);
}

// Empty callback slot: does nothing. Its caller isn't identified yet, so it keeps the address-based name.
void stub_nop_0815a8a8(void)
{
}

/* Frees a camera object: releases the sub-object it holds, and frees the camera itself when bit 0 of
   flags is set. */
void cam_free(struct CamObj *cam, u32 flags)
{
    if (cam->sprite != NULL)
    {
        release_obj_131c(cam->sprite);
    }
    if ((flags & 1) != 0)
    {
        heap_free_b(cam);
    }
}

/* Per-frame update of the scene's water effect: copies the three BG tilemap buffers to VRAM,
   resets BG2's scroll, and while there is a water line, bobs it with the wave phase and fills
   the per-scanline wave offsets from the water line down to the bottom of the screen. */
void bg_update_wave(void)
{
    struct TransScene *fx;
    struct HblankTable *table;
    u16 phase;
    s32 line;

    dma3_copy_tilemap(&gHblankFxState->tileBufs[0]);
    dma3_copy_tilemap(&gHblankFxState->tileBufs[1]);
    dma3_copy_tilemap(&gHblankFxState->tileBufs[2]);
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0;
    gSys.bgPalDirty |= 0xF;
    fx = gHblankFxState;
    if (fx->waterLine != 0)
    {
        fx->wavePhase += 2;
        table = gHblankTablePtr;
        table->waterLine = ((gSineTable[(fx->wavePhase / 2) & 0xFF] / 64) * 2 + (fx->waterLine << 8)) >> 8;
        phase = fx->wavePhase;
        for (line = table->waterLine; line < 0xA0; line++)
        {
            gHblankFxState->waveOffsets[line] = (gCosineTable[phase & 0xFF] / 64) >> 8;
            phase++;
        }
    }
}

/* HBlank handler of the first transition scene: below the water line it DMAs the dark palette into BG
 * palette RAM and adds the line's wave offset to BG1's scroll. BG2 gets a flat scroll or, while the
 * light is on, its scroll and blend from the line table. Like irq_hblank_fx_blend without the black
 * bars. */
void irq_hblank_fx_bg(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        struct TransScene *fx = gHblankFxState;

        if (fx->waterLine != 0 && scanline >= gHblankTablePtr->waterLine)
        {
            DmaCopy32(0, fx->waterPalette, BG_PLTT, 0x80);
            REG_BG1HOFS = (fx->scroll.x >> 8) + fx->waveOffsets[scanline];
        }
        if (((gHblankFxState->cam->flags.byte ^ CAM_FLAG_ON) & CAM_FLAG_ON) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = gHblankTablePtr->lines[scanline].scrollX;
            REG_BG2VOFS = gHblankTablePtr->lines[scanline].scrollY;
            REG_BLDALPHA = gHblankTablePtr->lines[scanline].blend;
        }
    }
}

/* irq_hblank_fx_bg with black bars: the top and bottom lines (gHblankTablePtr->barLines each) are darkened
 * to black, the lines in between blend BG2 over the rest. */
void irq_hblank_fx_blend(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        struct TransScene *fx = gHblankFxState;

        if (fx->waterLine != 0 && scanline >= gHblankTablePtr->waterLine)
        {
            DmaCopy32(0, fx->waterPalette, BG_PLTT, 0x80);
            REG_BG1HOFS = (fx->scroll.x >> 8) + fx->waveOffsets[scanline];
        }
        if (scanline <= (s16)gHblankTablePtr->barLines)
        {
            REG_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
            REG_BLDY = 0x1F;
        }
        else if (scanline > 0xA0 - (s16)gHblankTablePtr->barLines)
        {
            REG_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
            REG_BLDY = 0x1F;
        }
        else if (((gHblankFxState->cam->flags.byte ^ CAM_FLAG_ON) & CAM_FLAG_ON) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = gHblankTablePtr->lines[scanline].scrollX;
            REG_BG2VOFS = gHblankTablePtr->lines[scanline].scrollY;
            REG_BLDALPHA = gHblankTablePtr->lines[scanline].blend;
            REG_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                         BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
        }
    }
}

/* 1 when the boxes of two objects overlap (width x height px, centred on their positions). */
u32 obj_overlap_box(struct TransObj *a, struct TransObj *b)
{
    s32 halfWidthA;
    s32 halfHeightA;
    s32 halfWidthB;
    s32 halfHeightB;
    s16 topA;
    s16 topB;
    s32 dx;
    s32 dy;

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
    dy = (u16)((topA > topB) ? topA - topB : (topA < topB) ? topB - topA : 0);
    if ((s16)dx > halfWidthA + halfWidthB)
    {
        return 0;
    }
    if ((s16)dy > halfHeightA + halfHeightB)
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
static inline void transition_score_create(struct ScoreDisplay **slot)
{
    *slot = sprite_group4_init(heap_alloc2(0x20, 1, gHeapTagScor, 0));
}

/* creates the transition scene's child task (class gClassE430) into *slot */
static inline void transition_task_create(struct Task **slot, struct Task *scene)
{
    struct Task *task = heap_alloc2(0x1C, 1, gHeapTagOtkd, 0);

    ((void (*)(void *, u8, const void *))task_insert)(task, 8, gHeapTagOtkd);
    task->vtable = gClassE430;
    *slot = task;
    task->parent = scene;
}

/* creates the transition scene's class gClassE4c0 object into *slot */
static inline void transition_phaz_create(struct TransStep **slot)
{
    struct TransStep *obj = heap_alloc2(8, 1, gHeapTagPhaz, 0);

    obj_reset_e920(obj);
    obj->klass = &gClassE4c0;
    *slot = obj;
}

/* Sets up the transition scene task: clears its fields, creates its child task, sets the blend and
   display shadows, unpacks its tiles into VRAM, loads the palette with every channel doubled, keeps
   a shifted copy of the first 64 colours, creates its camera, score sprites, hblank line table and
   phase object, and fills the hblank lines. */
struct TransScene *transition_scene_init(struct TransScene *game, u8 kind, const u8 *tag)
{
    const u8 *src;
    void *buf;
    s32 i;
    s32 j;
    s32 k;
    s32 zero;

    task_insert(&game->task, kind, tag);
    game->task.vtable = gClassE420;
    obj_clear_tile_ptrs(&game->tileBufs[0]);
    obj_clear_tile_ptrs(&game->tileBufs[1]);
    obj_clear_tile_ptrs(&game->tileBufs[2]);
    game->level = gGameMode.level;
    zero = 0;
    game->heroSpeed = gSceneLayerSetupTable[game->level].walkSpeed;
    game->heroSlowSpeed = gSceneLayerSetupTable[game->level].walkSpeed - 0x64;
    game->startGravity = 0x12;
    game->jumpSpeed = 0x28A;
    game->unk1CB2 = 0;
    game->unk1CB3 = 0;
    game->cam = (void *)zero;
    game->unk1CC0 = zero;
    game->heroA = (void *)zero;
    game->heroB = (void *)zero;
    game->banner = (void *)zero;
    game->endBanner = (void *)zero;
    game->flags = zero;
    transition_task_create(&game->drawTask, &game->task);
    gHblankFxState = game;

    {
        vu16 *p = &REG_BUF_BLDCNT;
        *p = 0xDF;
        REG_BLDCNT = *p;
        p += 2;
        *p = 0x1F;
        *(vu16 *)0x04000054 = *p;
        *(vu16 *)0x04000000 = p[-0x2A] & 0xFBFF;
        p[-0x2A] |= 0x1B40;
    }
    /* BG0-BG3 control shadows */
    REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(30);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(20);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(18) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(17);

    src = gSceneBgGfxPack + 0x81F4;
    buf = heap_alloc(read_varlen_plus1(src), 1, gHeapTagWork, 0);
    gRamDecompressRoutine(src, buf);
    CpuFastCopy(buf, (void *)0x06000000, 0x8000);
    if (buf != NULL)
    {
        heap_free_a(buf);
    }
    /* the palette shadow at 0x02000080 */
    CpuFastCopy(gScenePaletteA, (void *)BG_PLTT_BUF, 0x200);
    *(u16 *)BG_PLTT_BUF = zero;
    for (i = 0; i < 0x80; i++)
    {
        u16 *c = &((u16 *)BG_PLTT_BUF)[i];
        *c = palette_scale2(*c);
    }

    CpuFastCopy(gSceneTilemap, (void *)0x06009000, 0x1000);
    gSys.bgPalDirty |= 0xFF;
    for (j = 0; j < 0x40; j++)
    {
        game->waterPalette[j] = palette_half(&gScenePaletteA[j]);
    }
    {
        struct CamObj **cam = &game->cam;

        *cam = obj_init_ext_fields(heap_alloc2(0x540, 0, gHeapTagLigh, 0));
    }
    gSys.oamSwap = 1;
    transition_score_create(&game->score);
    gHblankTablePtr = heap_alloc_raw(1, sizeof(struct HblankTable), gHeapTagHbwk);
    transition_phaz_create(&game->step);
    for (k = 0; k < 0xA0; k++)
    {
        gHblankTablePtr->lines[k].scrollX = 0;
        gHblankTablePtr->lines[k].scrollY = 0x80;
        gHblankTablePtr->lines[k].blend = 0;
    }
    return game;
}

/* Tears down the transition scene (its destructor): stops music slot 0, turns the hblank
   interrupt and its handler off, frees the scene's objects, score sprites, child task, camera
   and hblank line table, resumes the task it paused (set_flags_2_3), frees its tile buffers
   and removes its own task. */
void transition_exit(struct TransScene *scene, u32 task)
{
    void *child;
    struct CamObj *cam;

    scene->task.vtable = gClassE420;
    slot_reset(0);
    set_irq_callback(2, NULL);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(IRQ_SLOT_HBLANK, NULL);
    scene_free_objects(scene);
    child = scene->score;
    if (child != NULL)
    {
        obj_release_children_4(child, 3);
    }
    child = scene->drawTask;
    if (child != NULL)
    {
        task_remove(child, 3);
    }
    cam = scene->cam;
    if (cam != NULL)
    {
        cam_free(cam, 3);
    }
    heap_free(gHblankTablePtr);
    gSys.bgPalDirty = 0xFFFF;
    gSys.oamSwap = 0;
    set_flags_2_3(scene->task.parent);
    obj_run_callbacks();
    obj_free_tiles(&scene->tileBufs[2], 2);
    obj_free_tiles(&scene->tileBufs[1], 2);
    obj_free_tiles(&scene->tileBufs[0], 2);
    task_remove(&scene->task, task);
}

extern const u8 gSlotTable[];
struct TileRing;
extern const u8 gHeapTagSpawnE8e0A[];
extern const u8 gHeapTagSpawnE8e0B[];
extern const u8 gHeapTagSpawnE8a0[];
extern const u8 gHeapTagSpawnE820[];
extern const u8 gHeapTagSpawnE7e0[];
extern const u8 gHeapTagSpawnE7a0[];
extern const u8 gSpawnTagKoum[];
extern const u8 gSpawnTagKoub[];
extern const u8 gSpawnTagCoin[];
extern const u8 gSpawnTagCgoa[];
extern const u8 gSpawnTagJump[];
extern const u8 gSpawnTagJumb[];
extern const u8 gSpawnTagPuku[];
extern const u8 gSpawnTagDenc[];
extern const u8 gSpawnTagLamp[];
extern const u8 gSpawnTagFlam[];

/* States of the class-E7e0 dropping object (obj_cmd_follow_a). */
enum DropState
{
    DROP_STATE_IDLE, /* inactive, nothing to do */
    DROP_STATE_WAIT, /* hangs until the lead character comes near */
    DROP_STATE_FALL, /* short wind-up, then falls under gravity */
    DROP_STATE_LANDED, /* landing sprite shown for a moment */
    DROP_STATE_DONE /* landed and settled */
};

extern const u8 gHeapTagGroupA[];
extern const u8 gHeapTagGroupB[];

/* Starts a scene for its level: resets the scrolling and the layer state, spawns one object per
   record of the level's setup (up to 256; the list ends at a record whose first word is 0) and
   clears the rest, uploads the three background maps into their tile buffers, creates the banner
   and group objects, and clears the window. Levels above 3 clear the game-mode bit 5. */
void scene_init_objects(struct TransScene *scene)
{
    const struct TransSpawn *spawn;
    s32 i;

    scene->bg1OffsetX = 0;
    scene->bg1OffsetY = 0;
    scene->bg3OffsetX = 0;
    scene->bg3OffsetY = 0;
    scene->gravity = scene->startGravity;
    scene->scroll.x = 0;
    scene->scroll.y = 0;
    scene->unk1CB0 = 0;
    scene->waterLine = gSceneLayerSetupTable[scene->level].waterLine;

    spawn = gSceneLayerSetupTable[scene->level].spawns;
    for (i = 0; i < 0x100 && *(u32 *)spawn != 0; i++)
    {
        scene->objects[i] = obj_spawn_by_kind(scene, spawn);
        spawn++;
    }
    for (; i < 0x100; i++)
        scene->objects[i] = NULL;

    scene->heroA = scene->objects[0];
    scene->heroB = scene->objects[1];

    obj_setup_tiles(&scene->tileBufs[0], gSceneLayerSetupTable[scene->level].mapA,
                    (s16)(gSceneLayerSetupTable[scene->level].width << 5), 0x20, 0, 0, 0x0600A000,
                    gSceneLayerSetupTable[scene->level].surfacesA);
    obj_setup_tiles(&scene->tileBufs[1], gSceneLayerSetupTable[scene->level].mapB,
                    (s16)(gSceneLayerSetupTable[scene->level].width << 5), 0x20, 0, 0, 0x06008800,
                    gSceneLayerSetupTable[scene->level].surfacesB);
    obj_setup_tiles(&scene->tileBufs[2], gSceneLayerSetupTable[scene->level].mapBack, 0x60, 0x20, 0, 0,
                    0x0600F000, 0);

    STORE_NEW(scene->banner, obj_create_group_e4a0(heap_alloc2(0x4C, 1, gHeapTagGroupA, 0)));
    STORE_NEW(scene->endBanner, obj_create_group_e714(heap_alloc2(0x60, 1, gHeapTagGroupB, 0)));
    scene->window = NULL;

    if (scene->level > 3)
        gGameMode.bg2On = 0;
}

/* Frees everything the transition scene owns: each pooled object through its class's
   destructor, then the banner, the nine-sprite group, the text window and the three tile
   buffer sets' tiles. */
void scene_free_objects(struct TransScene *scene)
{
    struct TransObj *obj;
    s32 i;

    for (i = 0; i < 0x100; i++)
    {
        obj = scene->objects[i];
        if (obj != NULL)
            OBJ_CALL(obj, destroy, 3);
        scene->objects[i] = NULL;
    }

    if (scene->banner != NULL)
    {
        obj_release_children_5(scene->banner, 3);
        scene->banner = NULL;
    }
    if (scene->endBanner != NULL)
    {
        obj_release_children_9(scene->endBanner, 3);
        scene->endBanner = NULL;
    }
    if (scene->window != NULL)
    {
        window_destroy(scene->window, 3);
        scene->window = NULL;
    }
    obj_free_tile_bufs(&scene->tileBufs[0]);
    obj_free_tile_bufs(&scene->tileBufs[1]);
    obj_free_tile_bufs(&scene->tileBufs[2]);
}

s32 transition_scene_step(struct TransScene *game)
{
    s32 result;
    struct Vec2 cam;
    struct Vec2 pos;
    s32 i;
    s32 j;

    result = 0;
    cam = game->scroll;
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
    camera_follow_chars(game);
    {
        struct TransObj **hero = &game->heroA;
        u32 mode;
        u32 follow;

        OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
        mode = game->flags;
        follow = 1;
        follow &= mode;
        if (follow)
        {
            cam_scroll_anim(game->cam, gGameMode.lightMoves);
            if (((*hero)->u.hero.flags ^ CHAR_FLAG_HURT) & 1)
            {
                s32 v = game->cam->offset.x >> 8;

                if (v > 10)
                    obj_set_sprite_kind(*hero, 0);
                else if (v > 4)
                    obj_set_sprite_kind(*hero, 4);
                else if (v > -5)
                    obj_set_sprite_kind(*hero, 5);
                else
                    obj_set_sprite_kind(*hero, 6);
            }
            VEC2_COPY(&pos, &game->heroA->pos);
            pos.x -= game->scroll.x;
            pos.y -= game->scroll.y;
            cam_follow_target(game->cam, &pos);
        }
        obj_update_y_limit(game->heroA, &game->tileBufs[0]);
    }
    {
        struct TransObj **hero = &game->heroB;

        OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_FRAME);
        obj_update_y_limit(*hero, &game->tileBufs[1]);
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

                if (obj_overlap_box(obj, *hero))
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            }
            break;
        case TRANS_KIND_DROPPER_B:
            if (*flags & 1)
            {
                struct TransObj **hero = &game->heroB;

                if (obj_overlap_box(obj, *hero))
                    OBJ_CALL(*hero, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            }
            break;
        case TRANS_KIND_WALKER:
            if (*flags & 1)
            {
                struct TransObj *heroA;

                if (obj_overlap_box(game->objects[i], game->heroA))
                {
                    heroA = game->heroA;
                    OBJ_CALL(heroA, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_HURT);
                }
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
            if (cam_target_within_range(game->cam, &obj->pos, &game->heroA->pos))
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_LIT);
            if (obj_overlap_box(game->objects[i], game->heroA))
            {
                struct TransObj *heroA = game->heroA;

                OBJ_CALL(heroA, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_HURT);
            }
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            break;
        case TRANS_KIND_COIN:
        case TRANS_KIND_COIN_16:
            if (*flags & 1)
            {
                if (obj->variant == 1)
                {
                    if (OBJ_CALL(obj, update, &game->tileBufs[1], game->gravity, &game->scroll,
                                 TRANS_MSG_FRAME))
                    {
                        struct TransObj *dead = game->objects[i];

                        if (dead != NULL)
                            OBJ_CALL(dead, destroy, 3);
                        game->objects[i] = NULL;
                    }
                }
                else
                {
                    if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll,
                                 TRANS_MSG_FRAME))
                    {
                        struct TransObj *dead = game->objects[i];

                        if (dead != NULL)
                            OBJ_CALL(dead, destroy, 3);
                        game->objects[i] = NULL;
                    }
                }
            }
            break;
        case TRANS_KIND_COIN_GOAL:
            if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME))
            {
                struct TransObj *dead = game->objects[i];

                if (dead != NULL)
                    OBJ_CALL(dead, destroy, 3);
                game->objects[i] = NULL;
                game->heroA->state = 6;
                game->heroB->state = 6;
                result = 2;
            }
            break;
        case TRANS_KIND_SIGN_A:
            if (*flags & 1)
            {
                if (OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME))
                {
                    result = 1;
                    obj_set_child_flag20(gHblankFxState->score);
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

                if (obj_overlap_box(obj, *hero))
                    OBJ_CALL(*hero, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_HURT);
                OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            }
            break;
        case TRANS_KIND_LAMP:
            OBJ_CALL(obj, update, &game->tileBufs[0], game->gravity, &game->scroll, TRANS_MSG_FRAME);
            break;
        case TRANS_KIND_BATTERY:
        {
            u32 hit = obj_overlap_box(obj, game->heroA);

            if (hit)
            {
                struct TransObj *dead;

                set_slot_value(0x51, -1);
                cam_start_scroll_to(game->cam, 0x10000);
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
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct TransObj *o = game->objects[j];

        if (o != NULL)
            OBJ_CALL(o, placeSprite, &game->scroll);
    }
    obj_update_sprites_e130(game->score);
    if (result == 1)
        return 1;
    if (result == 2)
        return 2;
    return 0;
}

/* Centres the scene's camera (BG1 scroll) between the two characters: 120 px left of and 140 px
   above their midpoint, kept within 0..(level width - 1) * 256 px horizontally (the level's
   gSceneLayerSetupTable entry gives its width in 256 px units) and 0..96 px vertically. */
void camera_follow_chars(struct TransScene *scene)
{
    s32 x;
    s32 y;
    s32 dx;

    dx = scene->heroA->pos.x - scene->heroB->pos.x;
    /* positions are 24.8 fixed point */
    scene->scroll.x = scene->heroB->pos.x + dx / 2 - 0x7800;
    scene->scroll.y = (scene->heroB->pos.y + scene->heroA->pos.y) / 2 - 0x8C00;

    x = scene->scroll.x;
    if (x < 0)
        scene->scroll.x = 0;
    else
    {
        s32 xPixels = x >> 8;
        s32 lastBlock = gSceneLayerSetupTable[scene->level].width - 1;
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
struct TransObj *obj_spawn_by_kind(struct TransScene *scene, const struct TransSpawn *spawn)
{
    struct TransObj *obj;
    const u8 *heapTag;

    switch (spawn->kind)
    {
    case TRANS_KIND_HERO_A:
        heapTag = gHeapTagSpawnE8e0A;
        goto spawn_e8e0;
    case TRANS_KIND_HERO_B:
        heapTag = gHeapTagSpawnE8e0B;
    spawn_e8e0:
        obj = set_class_e8e0_ex(heap_alloc2(0x48, 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, 0, 0, 0, TRANS_MSG_CREATED);
        return obj;
    case TRANS_KIND_LIGHT_CHASER:
        obj = obj_init_e8a0(heap_alloc2(0x44, 1, gHeapTagSpawnE8a0, 0), spawn, 0);
        return obj;
    case TRANS_KIND_CLOUD:
        obj = set_class_e820_ex(heap_alloc2(0x40, 1, gHeapTagSpawnE820, 0), spawn, 0);
        obj_finish_sprites(obj);
        return obj;
    case TRANS_KIND_DROPPER_A:
        obj = set_class_e7e0_ex(heap_alloc2(0x44, 1, gHeapTagSpawnE7e0, 0), spawn, 0);
        return obj;
    case TRANS_KIND_DROPPER_B:
        obj = set_class_e7a0_ex(heap_alloc2(0x44, 1, gHeapTagSpawnE7a0, 0), spawn, 0);
        return obj;
    case TRANS_KIND_WALKER:
        obj = set_class_e760_ex(heap_alloc2(0x3C, 1, gSpawnTagKoum, 0), spawn, 0);
        return obj;
    case TRANS_KIND_FLYER:
        obj = set_class_e720_ex(heap_alloc2(0x3C, 1, gSpawnTagKoub, 0), spawn, 0);
        return obj;
    case TRANS_KIND_COIN:
        obj = set_class_e6e0_ex(heap_alloc2(0x38, 1, gSpawnTagCoin, 0), spawn, 0);
        return obj;
    case TRANS_KIND_COIN_16:
        /* shares kind 8's heap tag */
        obj = set_class_e6a0_ex(heap_alloc2(0x38, 1, gSpawnTagCoin, 0), spawn, 0);
        return obj;
    case TRANS_KIND_COIN_GOAL:
        obj = set_class_e660_ex(heap_alloc2(0x38, 1, gSpawnTagCgoa, 0), spawn, 0);
        return obj;
    case TRANS_KIND_SIGN_A:
        obj = obj_init_e620(heap_alloc2(0x3C, 1, gSpawnTagJump, 0), spawn, 0);
        return obj;
    case TRANS_KIND_SIGN_B:
        obj = set_class_e5e0_ex(heap_alloc2(0x38, 1, gSpawnTagJumb, 0), spawn, 0);
        return obj;
    case TRANS_KIND_LEAPER:
        obj = set_class_e5a0_ex(heap_alloc2(0x38, 1, gSpawnTagPuku, 0), spawn, 0);
        return obj;
    case TRANS_KIND_BATTERY:
        obj = set_class_e520_ex(heap_alloc2(0x40, 1, gSpawnTagDenc, 0), spawn, 0);
        return obj;
    case TRANS_KIND_LAMP:
        obj = set_class_e560_ex(heap_alloc2(0x3C, 1, gSpawnTagLamp, 0), spawn, 0);
        return obj;
    case TRANS_KIND_FLAME:
        obj = set_class_e4e0_ex(heap_alloc2(0x38, 1, gSpawnTagFlam, 0), spawn, 0);
        return obj;
    default:
        return NULL;
    }
}

/* Per-frame scroll update of the transition scene: runs the object list passes, refreshes the
   three tile rings from the camera scroll, and writes the BG0/BG1/BG3 scroll and BLDCNT shadows. */
void update_bg_scroll_shadows(struct Task *task)
{
    struct TransScene *game = (struct TransScene *)task->parent;
    struct Sys *sys;
    struct ObjListHead *list;
    u16 *oamCur;
    s32 bg0ScrollX;
    s32 bg0ScrollY;

    update_obj_list();
    obj_list_pass_0a8c();
    sys = &gSys;
    oamCur = sys->oamCur;
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    list = &gObjLists;
    oamCur = gSpriteEmitRoutine(list->buf3C, oamCur);
    sys->oamCur = oamCur;

    obj_scroll_tile_ring(&game->tileBufs[0], (game->bg1OffsetX + game->scroll.x) >> 8,
                         (game->bg1OffsetY + game->scroll.y) >> 8);
    obj_scroll_tile_ring(&game->tileBufs[1], (game->bg3OffsetX + game->scroll.x) >> 8,
                         (game->bg3OffsetY + game->scroll.y) >> 8);
    obj_scroll_tile_ring(&game->tileBufs[2], (game->bg3OffsetX + game->scroll.x) / 4 >> 8,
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
 * other command is passed on to obj_step_by_state. */
u32 obj_command(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct Sprite *sprite;
    const u8 *slotTable;
    u8 kind;
    s32 slotIndex;
    u32 random;
    int timerClear;

    switch (msg)
    {
    case TRANS_MSG_CREATED:
        OBJ_CALL(obj, showSprite);
        break;
    case 2:
        break;
    case TRANS_MSG_HURT:
        timerClear = obj->u.hero.flags ^ CHAR_FLAG_HURT;
        if ((((u16)timerClear) & 1) != 0)
        {
            u16 flag = 1;
            obj->u.hero.flags = obj->u.hero.flags | flag;
            obj->u.hero.hurtTimer = 0x96;
            obj_step_pos18(gHblankFxState->score, -3);
            sprite = obj_get_sprite(obj);
            kind = sprite->anim;
            obj->u.hero.savedAnim = kind;
            if (obj->kind == 0)
                obj_set_sprite_kind(obj, 0x28);
            else
                obj_set_sprite_kind(obj, 0x29);
        }
        break;
    case TRANS_MSG_PAST_SIGN:
        obj->state = 8;
        break;
    case TRANS_MSG_LEVEL_END:
        if (obj->kind == 0)
        {
            slotTable = gSlotTable;
            random = mt19937_next();
            slotIndex = rand_below(0x24, random);
            set_slot_value(slotTable[slotIndex], -1);
        }
        obj->speedY = 0xFC18;
        obj->state = 2;
        break;
    default:
        return obj_step_by_state(obj, ground, gravity, scroll);
    }
    return 0;
}

/* Steps a jumping object by its state: idle (0, 9), ready on the ground (2: the jump button sets
   timer bit 8, a press jumps and the sprite tilts to the slope under it), in the air (3: lands, wobbles
   the camera for kind 0 and either goes back to ready or slides (4) on a steep slope), slides until
   it leaves the screen (5), and settles on the floor (8). Then it runs the physics step, updates the
   child object and counts down the blink. Returns 0. */
u32 obj_step_by_state(struct TransObj *obj, struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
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
                obj->u.hero.flags |= CHAR_FLAG_JUMP_HELD;
            else
                obj->u.hero.flags &= ~CHAR_FLAG_JUMP_HELD;
        }
        else if (obj->kind == 1)
        {
            if (gSys.keys[0].pressed & 2)
                obj->u.hero.flags |= CHAR_FLAG_JUMP_HELD;
            else
                obj->u.hero.flags &= ~CHAR_FLAG_JUMP_HELD;
        }
        if (obj->u.hero.flags & CHAR_FLAG_JUMP_HELD)
        {
            set_slot_value(0x2F, -1);
            obj->speedY = -gHblankFxState->jumpSpeed;
            obj->state = 3;
        }
        else if (obj->pos.y >= obj->u.hero.floorY)
        {
            if (obj->kind == 0)
                angle = -view_angle(ground, obj->pos.x - 0x800, obj->pos.x + 0x800);
            else if (obj->kind == 1)
                angle = -view_angle(ground, obj->pos.x - 0x400, obj->pos.x + 0x400);
            obj_get_sprite(obj)->rotation = angle << 8;
        }
        break;
    case 3:
        if (obj->pos.y >= obj->u.hero.floorY)
        {
            s32 slope;

            obj->u.hero.flags &= ~CHAR_FLAG_JUMP_HELD;
            if (obj->kind == 0)
                cam_start_wobble(gHblankFxState->cam, obj->speedY);
            slope = view_angle(ground, obj->pos.x - 0x800, obj->pos.x + 0x800);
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
        obj_get_sprite(obj)->rotation = obj->sprite->rotation - 0x100;
        break;
    case 5:
        obj->state = 6;
        break;
    case 8:
    {
        s32 floor;

        obj_get_sprite(obj)->rotation = 0;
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
    obj_apply_092c(obj, ground, gravity);
    if (obj_get_sprite(obj) != NULL && (obj->u.hero.flags & CHAR_FLAG_HURT))
    {
        if (obj->u.hero.child != NULL)
        {
            if (OBJ_CALL(obj->u.hero.child, update, ground, gravity, scroll, TRANS_MSG_FRAME) != 0)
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
            obj->u.hero.flags &= ~CHAR_FLAG_HURT;
            obj_get_sprite(obj)->flags.bits.refresh = 0;
        }
        else if ((s16)obj->u.hero.hurtTimer <= 0x81)
        {
            obj_set_sprite_kind(obj, obj->u.hero.savedAnim);
            if (obj->u.hero.hurtTimer & 8)
                obj_get_sprite(obj)->flags.bits.refresh = 0;
            else
                obj_get_sprite(obj)->flags.bits.refresh = 1;
        }
    }
    return 0;
}

/* Constructor of the dropping object (scene object kind 5, class E7e0, commands in obj_cmd_follow_a):
 * sets it up from its placement record, idle, and gives it two hidden child sprites: the hanging
 * marker (record 0x1C, counter byte2C, on the object's layer byte2D - 1) and the landing sprite
 * (record 0x1B). Returns obj. */
struct TransObj *set_class_e7e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 classIdx)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE7e0;
    obj->u.drop.param = classIdx;
    obj->state = DROP_STATE_IDLE;
    obj->u.drop.timer = 0;
    obj->u.drop.groundY = 0;
    obj->u.drop.dust = NULL;
    obj->u.drop.shadow = NULL;
    obj_create_sprite(obj, 0);

    obj->u.drop.shadow = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.drop.shadow, 0x1C, -1, NULL, 0);
    sprite_update_cd0(obj->u.drop.shadow);
    obj->u.drop.shadow->flags.bits.refresh = 1; /* hidden until armed */
    obj->u.drop.shadow->depth = obj->depth;
    obj->u.drop.shadow->priority.bits.prio0 = obj->priority - 1;
    obj->u.drop.shadow->priority.bits.prio1 = obj->priority - 1;
    obj->u.drop.shadow->priority.bits.prio2 = obj->priority - 1;
    obj->u.drop.shadow->priority.bits.prio3 = obj->priority - 1;

    obj->u.drop.dust = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.drop.dust, 0x1B, -1, NULL, 0);
    sprite_update_cd0(obj->u.drop.dust);
    obj->u.drop.dust->flags.bits.refresh = 1; /* hidden until it lands */
    return obj;
}

/* Command handler of the dropping object (class E7e0): command 3 arms it, 4 disarms it, and any
 * other command except 1 and 2 updates it. Once armed it hangs until the lead character is within
 * 0x82 pixels, then falls under gravity; on hitting the ground it plays sound 0x44, shakes the
 * camera and shows its landing sprite for 20 frames. Always returns 0. */
u32 obj_cmd_follow_a(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct Sprite *sprite;
    u8 *layer;
    s32 dist_to_lead;
    s32 fall_accel;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->u.drop.shadow->flags.bits.refresh = 0; /* show the hanging marker */
        obj->state = DROP_STATE_WAIT;
        break;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        obj->state = DROP_STATE_IDLE;
        break;
    case TRANS_MSG_CREATED:
    case 2:
        break;
    default:
        /* obj->u.drop.groundY holds the ground height under the object here (24.8 fixed point) */
        obj->u.drop.groundY = (view_coord(ground, obj->pos.x) << 8);
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_WAIT:
            dist_to_lead = obj->pos.x - gHblankFxState->heroA->pos.x;
            if (dist_to_lead <= 0x81FF)
            {
                obj->u.drop.timer = 0xF;
                obj_set_sprite_kind(obj, 0x19);
                obj->state = DROP_STATE_FALL;
                break;
            }
            obj->u.drop.shadow->flags.bits.refresh = 0;
            obj->u.drop.shadow->depth = 10;
            obj->u.drop.shadow->priority.bits.prio0 = obj_get_sprite(obj)->priority.bits.prio0 - 1;
            break;
        case DROP_STATE_FALL:
            if ((s16)--obj->u.drop.timer > 0)
                break;
            obj_set_sprite_kind(obj, 0x1A);
            obj->speedX += obj->accelX;
            fall_accel = (s16)gravity;
            obj->speedY += fall_accel + obj->accelY;
            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            if (obj->pos.y > obj->u.drop.groundY)
            {
                /* landed: hide the marker, play the thud, show the landing sprite */
                obj->u.drop.shadow->flags.bits.refresh = 1;
                set_slot_value(0x44, -1);
                sprite = obj_get_sprite(obj);
                layer = &obj->priority;
                sprite->priority.bits.prio0 = *layer - 1;
                obj_get_sprite(obj)->priority.bits.prio1 = *layer - 1;
                obj_get_sprite(obj)->priority.bits.prio2 = *layer - 1;
                obj->u.drop.dust->flags.bits.refresh = 0;
                cam_start_wobble(gHblankFxState->cam, obj->speedY);
                obj->u.drop.timer = 0x14;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.drop.timer > 0)
                break;
            obj->u.drop.dust->flags.bits.refresh = 1;
            obj->state = DROP_STATE_DONE;
            break;
        }
        break;
    }
    return 0;
}

/* Constructor of scene object kind 6 (class E7a0): sets it up from its placement record, idle, and
 * gives it two hidden child sprites: record 0x20 (counter 0, on layer 2) and the landing sprite
 * (record 0x1B), like the dropping object's set_class_e7e0_ex. Returns obj. */
struct TransObj *set_class_e7a0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 classIdx)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE7a0;
    obj->u.drop.param = classIdx;
    obj->state = 0;
    obj->u.drop.timer = 0;
    obj->u.drop.dust = NULL;
    obj->u.drop.shadow = NULL;
    obj_finish_sprites_c0(obj);

    obj->u.drop.shadow = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.drop.shadow, 0x20, -1, NULL, 0);
    sprite_update_cd0(obj->u.drop.shadow);
    obj->u.drop.shadow->depth = 0;
    obj->u.drop.shadow->priority.bits.prio0 = 2;
    obj->u.drop.shadow->priority.bits.prio1 = 2;
    obj->u.drop.shadow->priority.bits.prio2 = 2;
    obj->u.drop.shadow->flags.bits.refresh = 1; /* hidden */

    obj->u.drop.dust = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.drop.dust, 0x1B, -1, NULL, 0);
    sprite_update_cd0(obj->u.drop.dust);
    {
        obj->u.drop.dust->flags.bits.refresh = 1; /* hidden */
    }
    return obj;
}

/* A 3-digit counter at the top right (heap tag "Scor"). */
struct ScoreDisplay
{
    struct Sprite *digits[3]; /* hundreds, tens and ones */
    struct Sprite *marker; /* record 0x26, parked at SPRITE_OFFSCREEN when unused */
    s32 markerX; /* 8.8, the middle of its swing */
    s32 markerY;
    s16 value;
    u8 effect; /* enum ScoreEffect */
    u8 effectTimer; /* frames left of it */
    u8 shake; /* SCORE_EFFECT_SHAKE: 0 or 4, the digits move by it - 2 each frame */
    u8 swingPhase; /* SCORE_EFFECT_SWING: gCosineTable index */
};

/* Record of digit 0 in the digit sprites; digit n is SCORE_DIGIT_RECORD + n. */
#define SCORE_DIGIT_RECORD 0xA

/* x and y that park a sprite off screen. */
#define SPRITE_OFFSCREEN 0xFFF0

enum ScoreEffect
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
    FALL_ARMED, /* waits for hero B to come within 0x82 px */
    FALL_SHAKING, /* shakes for 15 frames, then falls */
    FALL_LANDED, /* landed: 20 frames before it settles */
    FALL_DONE,
};

// Drives a falling object by its mode: 3 arms it, 4 releases its sprite. In the default mode it tracks the
// ground under it and runs the fall: armed until hero B comes near, then it shakes 15 frames, falls
// under gravity, lands and settles after 20 frames.
u32 obj_cmd_follow_b(struct TransObj *obj, struct TileRing *groundCoord, u16 gravity, u32 unused, u8 msg)
{
    s32 distX;
    s32 groundY;
    s32 accel;

    switch (msg)
    {
    case TRANS_MSG_CREATED:
    case 2:
        break;
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = FALL_ARMED;
        break;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        obj->state = FALL_IDLE;
        break;
    default:
        groundY = view_coord(groundCoord, obj->pos.x);
        obj->u.drop.groundY = (groundY << 16) >> 8;
        switch (obj->state)
        {
        case FALL_IDLE:
        case FALL_DONE:
            break;
        case FALL_ARMED:
            distX = obj->pos.x - gHblankFxState->heroB->pos.x;
            if (distX <= 0x81FF)
            {
                obj->u.drop.timer = 15;
                obj_set_sprite_kind(obj, 0x19);
                obj->state = FALL_SHAKING;
            }
            else
            {
                obj->u.drop.shadow->flags.bits.refresh = 0;
            }
            break;
        case FALL_SHAKING:
            if ((s16)--obj->u.drop.timer > 0)
                break;
            obj_set_sprite_kind(obj, 0x1A);
            obj->speedX += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->speedY += accel;
            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            if (obj->pos.y > obj->u.drop.groundY)
            {
                obj->u.drop.shadow->flags.bits.refresh = 1;
                set_slot_value(0x44, -1);
                obj->u.drop.dust->flags.bits.refresh = 0;
                obj->u.drop.timer = 20;
                obj->state = FALL_LANDED;
            }
            break;
        case FALL_LANDED:
            if ((s16)--obj->u.drop.timer > 0)
                break;
            obj->u.drop.dust->flags.bits.refresh = 1;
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
    APPROACH_FALL, /* drops with gravity until its gone flag (flags2E bit 0) clears */
    APPROACH_BOB, /* bobs in place until the lead character comes near */
    APPROACH_CHASE, /* walks at the lead character, falls to the ground, then bounces */
    APPROACH_BOUNCE, /* lands and bounces on the ground */
    APPROACH_GONE,
};

/* Approaching object: bobs in place until the lead character comes near, then walks at it and jumps, lands and
 * bounces, and finally goes away. Mode 3 starts it and mode 4 releases its sprite. Returns 1 once it is gone. */
u32 obj_cmd_approach_char(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                          u8 msg)
{
    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = APPROACH_BOB;
        break;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        obj->pos.y = -0xA0;
        obj->state = APPROACH_GONE;
        break;
    default:
        if (obj->state == APPROACH_IDLE)
            break;
        if (obj->state == APPROACH_BOB)
        {
            obj->u.mover.phase += 4;
            obj_get_sprite(obj)->rotation = (gCosineTable[obj->u.mover.phase & 0xFF] / 512) << 8;
            if (obj->variant == 1)
            {
                if (obj->pos.x - gHblankFxState->heroA->pos.x > 0xB3FF)
                    break;
            }
            else
            {
                if (obj->pos.x - gHblankFxState->heroA->pos.x >= -0x2800)
                    break;
            }
            obj_init_state3(obj, (s16)gravity);
        }
        else if (obj->state == APPROACH_FALL)
        {
            s32 y;
            s32 fall;

            obj->u.mover.phase += 4;
            y = obj->pos.y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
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
            if (cam_target_within_range(gHblankFxState->cam, &obj->pos, &gHblankFxState->heroA->pos) != 0)
            {
                obj_set_dir_to_char_a(obj);
            }
            else
            {
                s32 fall;

                if (obj_get_sprite(obj) != NULL)
                {
                    obj_set_sprite_kind(obj, 0x16);
                    if (obj->pos.x > gHblankFxState->heroA->pos.x)
                        obj_get_sprite(obj)->oam.bits.flipX = 0;
                    else
                        obj_get_sprite(obj)->oam.bits.flipX = 1;
                }
                obj_get_sprite(obj)->rotation = 0;
                obj->speedX += obj->accelX;
                fall = (s16)gravity + obj->accelY;
                obj->speedY = obj->speedY + fall;
                obj->pos.x += obj->speedX;
                obj->pos.y += obj->speedY;
                if (obj->pos.y >= ((view_coord(ground, obj->pos.x) << 16) >> 8) - 0x1000)
                {
                    if (obj->pos.x > gHblankFxState->heroA->pos.x)
                        obj->speedX = -400;
                    else
                        obj->speedX = 400;
                    obj->speedY = 0;
                    obj->state = APPROACH_BOUNCE;
                }
            }
            obj->u.mover.phase += 4;
            obj->pos.y += (gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1;
        }
        else if (obj->state == APPROACH_BOUNCE)
        {
            if (cam_target_within_range(gHblankFxState->cam, &obj->pos, &gHblankFxState->heroA->pos) != 0)
            {
                obj_set_dir_to_char_a(obj);
            }
            else
            {
                s32 y;
                s32 fall;

                obj->u.mover.phase += 6;
                y = obj->pos.y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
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
u32 obj_cmd_seek_char(struct TransObj *obj, u32 unused1, u16 gravity, s32 *view, u8 msg)
{
    s32 y;
    s32 angle;
    s32 fall;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case TRANS_MSG_LEAVE:
        break;
    case TRANS_MSG_LIT:
        if (obj->state == HOMING_WAIT)
            break;
        if (obj->state == HOMING_KNOCKED)
            break;
        /* 2 px a frame away from the character */
        if (obj->pos.x > gHblankFxState->heroA->pos.x)
            obj->speedX = 0x200;
        else
            obj->speedX = -0x200;
        obj->accelX = 0;
        obj->speedY = 0;
        if (obj_get_sprite(obj) != NULL)
        {
            obj_set_sprite_kind(obj, 0x16);
            obj_get_sprite(obj)->rotation = 0;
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
                if (obj->pos.x - gHblankFxState->heroA->pos.x < -0x3200)
                {
                    obj->accelX = 0x4000;
                    obj_set_sprite_kind(obj, 0x16);
                    obj_get_sprite(obj)->rotation = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->u.mover.phase += 4;
                    obj_get_sprite(obj)->rotation = (gCosineTable[obj->u.mover.phase & 0xFF] / 512) << 8;
                }
            }
            else
            {
                if (obj->pos.x - gHblankFxState->heroA->pos.x < 0x6400)
                {
                    obj->accelX = 0x4000;
                    obj_set_sprite_kind(obj, 0x16);
                    obj_get_sprite(obj)->rotation = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->u.mover.phase += 4;
                    obj_get_sprite(obj)->rotation = (gCosineTable[obj->u.mover.phase & 0xFF] / 512) << 8;
                }
            }
            break;
        case HOMING_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            obj->u.mover.phase += 2;
            bobY = obj->pos.y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
            obj->pos.y = bobY;
            /* turn towards a point 32 px below the character, both angles wrapped to -127..127 */
            dx = gHblankFxState->heroA->pos.x - obj->pos.x;
            bobY += 0x2000;
            angle = atan2_angle(dx, gHblankFxState->heroA->pos.y - bobY);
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
            if (obj->pos.x - gHblankFxState->heroA->pos.x > 0)
                obj_get_sprite(obj)->oam.bits.flipX = 0;
            else
                obj_get_sprite(obj)->oam.bits.flipX = 1;
            break;
        }
        case HOMING_KNOCKED:
            obj->speedX = obj->speedX + obj->accelX;
            fall = (s16)gravity;
            fall += obj->accelY;
            obj->speedY = obj->speedY + fall;
            obj->pos.x += obj->speedX;
            y = obj->pos.y + obj->speedY;
            obj->pos.y = y;
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->pos.x - *view < -0x10000 || obj->pos.x - *view > 0x12C00)
            {
                obj->pos.x = 0;
                obj->state = HOMING_GONE;
                return 1;
            }
            obj->u.mover.phase += 4;
            obj->pos.y = y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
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

// Messages a pickup's behavior gets besides the per-frame update.
enum
{
    PICKUP_MSG_START = 3,
    PICKUP_MSG_FREE = 4,
    PICKUP_MSG_JUMP_TO_HERO_A = 6, // jump so it comes down where hero A will be in 90 frames
    PICKUP_MSG_JUMP_AWAY = 0x12, // jump and fall out of the screen
};

enum
{
    PICKUP_IDLE = 0,
    PICKUP_COLLECTED = 1, // pops up out of the hero that took it
    PICKUP_WAITING = 2, // lies on the ground until its hero touches it
    PICKUP_LANDING = 3, // falls until it reaches the ground
    PICKUP_LEAVING = 4, // falls out of the screen
};

// Sound a pickup plays when it is collected.
#define SE_PICKUP 0x30
// Upward speed (-0x190 in velY's 8.8 fixed point) a pickup jumps with.
#define PICKUP_JUMP_SPEED 0xFE70

/* Behavior of a pickup whose sprite already exists (obj_cmd_move_spawn without the sprite
   creation) that one hero collects (collector 0: hero A, 1: hero B): it falls to the ground and
   waits there; touched by its hero it plays SE_PICKUP, adds one to gHblankFxState->score and pops up out
   of the hero until the top of its jump (returns 1, it is done). `gravity` is the frame's fall
   speed step, `ctx` gives the ground height (view_coord). */
u32 obj_cmd_motion(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case PICKUP_MSG_START:
        OBJ_CALL(obj, showSprite);
        obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return 0;
    case PICKUP_MSG_FREE:
        obj_release_sprite(obj);
        return 0;
    case PICKUP_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return 0;
    case PICKUP_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return 0;
        obj->speedX = (gHblankFxState->heroA->pos.x + gHblankFxState->heroA->speedX * 90 - obj->pos.x) / 90;
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LANDING;
        return 0;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return 0;
    case PICKUP_COLLECTED:
    {
        s32 fall;

        obj->speedX = obj->speedX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY = obj->speedY + fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        // Done at the top of the jump (speedY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0)
        {
            obj->state = PICKUP_IDLE;
            return 1;
        }
        return 0;
    }
    case PICKUP_WAITING:
        if (obj->variant == 0)
        {
            if (obj_overlap_box(obj, gHblankFxState->heroA) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(gHblankFxState->score, 1);
            obj->speedY = PICKUP_JUMP_SPEED;
            obj->speedX = gHblankFxState->heroA->speedX;
            obj->pos.x = gHblankFxState->heroA->pos.x;
            obj_get_sprite(obj)->depth = 0x13;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        else if (obj->variant == 1)
        {
            if (obj_overlap_box(obj, gHblankFxState->heroB) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(gHblankFxState->score, 1);
            obj->speedY = PICKUP_JUMP_SPEED;
            obj->speedX = gHblankFxState->heroB->speedX;
            obj->pos.x = gHblankFxState->heroB->pos.x;
            obj_get_sprite(obj)->depth = 0x1D;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        return 0;
    case PICKUP_LEAVING:
    {
        s32 fall;

        obj->speedX = obj->speedX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY = obj->speedY + fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        // Gone once it has fallen below the screen.
        if (obj->pos.y > 0x10000)
            return 1;
        return 0;
    }
    case PICKUP_LANDING:
    {
        s32 fall;

        obj->speedX = obj->speedX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY = obj->speedY + fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        // Lands on the ground height under it (whole pixels, to 8.8 fixed point).
        if (obj->pos.y > (view_coord(ctx, obj->pos.x) << 16) >> 8)
        {
            obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return 0;
    }
    }
    return 0;
}

/* Behavior of a pickup with a sprite of its own (made on PICKUP_MSG_START, freed on PICKUP_MSG_FREE)
   that one hero collects (collector 0: hero A, 1: hero B): it falls to the ground and waits there;
   touched by its hero it plays SE_PICKUP, adds one to gHblankFxState->score and pops up out of the hero
   until the top of its jump (returns 1, it is done). `gravity` is the frame's fall speed step,
   `ctx` gives the ground height (view_coord). */
u32 obj_cmd_move_spawn(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case PICKUP_MSG_START:
        obj_create_sprite(obj, 0);
        OBJ_CALL(obj, showSprite);
        obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return 0;
    case PICKUP_MSG_FREE:
        obj_release_sprite(obj);
        return 0;
    case PICKUP_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return 0;
    case PICKUP_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return 0;
        obj->speedX = (gHblankFxState->heroA->pos.x + gHblankFxState->heroA->speedX * 90 - obj->pos.x) / 90;
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LANDING;
        return 0;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return 0;
    case PICKUP_COLLECTED:
    {
        s32 fall;

        obj->speedX = obj->speedX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY = obj->speedY + fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        // Done at the top of the jump (speedY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0)
        {
            obj->state = PICKUP_IDLE;
            return 1;
        }
        return 0;
    }
    case PICKUP_WAITING:
        if (obj->variant == 0)
        {
            if (obj_overlap_box(obj, gHblankFxState->heroA) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(gHblankFxState->score, 1);
            obj->speedY = PICKUP_JUMP_SPEED;
            obj->speedX = gHblankFxState->heroA->speedX;
            obj->pos.x = gHblankFxState->heroA->pos.x;
            obj_get_sprite(obj)->depth = 0x13;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        else if (obj->variant == 1)
        {
            if (obj_overlap_box(obj, gHblankFxState->heroB) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(gHblankFxState->score, 1);
            obj->speedY = PICKUP_JUMP_SPEED;
            obj->speedX = gHblankFxState->heroB->speedX;
            obj->pos.x = gHblankFxState->heroB->pos.x;
            obj_get_sprite(obj)->depth = 0x1D;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        return 0;
    case PICKUP_LEAVING:
    {
        s32 fall;

        obj->speedX = obj->speedX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY = obj->speedY + fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        // Gone once it has fallen below the screen.
        if (obj->pos.y > 0x10000)
            return 1;
        return 0;
    }
    case PICKUP_LANDING:
    {
        s32 fall;

        obj->speedX = obj->speedX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY = obj->speedY + fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        // Lands on the ground height under it (whole pixels, to 8.8 fixed point).
        if (obj->pos.y > (view_coord(ctx, obj->pos.x) << 16) >> 8)
        {
            obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return 0;
    }
    }
    return 0;
}

/* Makes a light chaser: its sprite and a puff sprite (record 0x27) with the same depth and priority. */
struct TransObj *obj_init_e8a0(struct TransObj *obj, const struct TransSpawn *spawn, u16 param)
{
    struct Sprite *child;

    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE8a0;
    obj->u.chaser.param = param;
    obj->u.chaser.child = 0;
    obj->state = 0;
    obj->u.chaser.lightTimer = 0;
    obj->u.chaser.shake = 0;
    obj->u.chaser.puff = NULL;
    obj->u.chaser.phase = 0;
    obj_create_sprite(obj, 0);
    child = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj->u.chaser.puff = child;
    obj_load_record(child, 0x27, -1, NULL, 0);
    obj->u.chaser.puff->depth = obj->depth;
    obj->u.chaser.puff->priority.bits.prio0 = obj->priority;
    obj->u.chaser.puff->priority.bits.prio1 = obj->priority;
    obj->u.chaser.puff->priority.bits.prio2 = obj->priority;
    obj->u.chaser.puff->priority.bits.prio3 = obj->priority;
    return obj;
}

/* Update of the light chaser: it flies at hero A and starts to shrink and wiggle once it is in the
 * light; then it is replaced by its puff and is done (returns 1). Knocked down, it falls. */
u32 obj_cmd_home(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 2;
        return 0;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        return 0;
    case TRANS_MSG_CREATED:
    case 2:
        return 0;
    }

    switch (obj->state)
    {
    case 5:
        if (!obj->u.chaser.puff->flags.bits.animDone)
        {
            obj->u.chaser.puff->x = obj->sprite->x;
            obj->u.chaser.puff->y = obj->sprite->y;
            obj->sprite->flags.bits.refresh = 1;
            return 0;
        }
        obj->u.chaser.puff->flags.bits.refresh = 1;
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
        if (cam_target_within_range(gHblankFxState->cam, &obj->pos, &gHblankFxState->heroA->pos) == 0)
        {
            obj_set_sprite_kind(obj, 2);
            obj->state = 2;
            return 0;
        }
        obj->u.chaser.lightTimer += 1;
        if (obj->u.chaser.lightTimer > 0x1D)
        {
            obj->sprite->scaleX -= 4;
            obj->sprite->scaleY -= 4;
            if (obj->sprite->scaleX <= 0x20)
            {
                obj->u.chaser.puff->x = obj->sprite->x;
                obj->u.chaser.puff->y = obj->sprite->y;
                sprite_update_cd0(obj->u.chaser.puff);
                obj->state = 5;
                return 0;
            }
        }
        obj->u.chaser.shake = 4 - obj->u.chaser.shake;
        obj->pos.x += ((s8)obj->u.chaser.shake - 2) << 8;
        return 0;
    case 2:
    {
        s32 dx;
        s32 dy;
        s32 dist;
        s32 baseY;
        s32 wobble;
        s32 heightOffset;

        heightOffset = 0x2000;
        if (cam_target_within_range(gHblankFxState->cam, &obj->pos, &gHblankFxState->heroA->pos) != 0)
        {
            obj->u.chaser.lightTimer = 0;
            obj_set_sprite_kind(obj, 7);
            obj->state = 6;
            return 0;
        }
        if (obj_overlap_box(obj, gHblankFxState->heroA) != 0)
        {
            OBJ_CALL(gHblankFxState->heroA, update, ground, (s16)gravity, scroll, TRANS_MSG_HURT);
        }
        if (obj->sprite->scaleX > 0xFF)
        {
            obj->sprite->scaleX = 0x100;
            obj->sprite->scaleY = 0x100;
            dx = gHblankFxState->heroA->pos.x - obj->pos.x;
            dy = gHblankFxState->heroA->pos.y - (obj->pos.y + heightOffset);
            dist = USQRT(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;
            obj->speedX = dx;
            obj->speedY = dy;
            obj->pos.x += obj->speedX;
            baseY = obj->pos.y + obj->speedY;
            obj->pos.y = baseY;
            wobble = gSineTable[obj->u.chaser.phase & 0xFF];
            if (wobble < 0)
                wobble += 0x3F;
            obj->pos.y = baseY + ((wobble >> 6) << 1);
            obj->u.chaser.phase = obj->u.chaser.phase + 2;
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
struct TransObj *obj_init_e620(struct TransObj *obj, const struct TransSpawn *spawn, u16 param)
{
    struct Sprite *sprite;
    struct Sprite *child;
    u32 zero;
    s32 none;
    u8 *level;
    u32 bits;
    s32 cur;

    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE620;
    zero = 0;
    obj->u.overlay.value = param;
    obj_create_sprite(obj, 0);
    obj->u.overlay.sprite = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    none = -1;
    level = &gHblankFxState->level;
    if (*level <= 3)
    {
        obj_load_record(obj->u.overlay.sprite, *level + 0x30, none, NULL, zero);
    }
    else
    {
        obj_load_record(obj->u.overlay.sprite, 0x30, none, NULL, zero);
    }
    sprite_update_cd0(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.bits.refresh = 1;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->x = sprite->x;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->y = sprite->y;
    obj->u.overlay.sprite->depth = 0x13;

    /* child->prio0 = sprite's prio0 */
    sprite = obj_get_sprite(obj);
    child = obj->u.overlay.sprite;
    bits = sprite->priority.byte;
    bits = bits << 30;
    bits = bits >> 30;
    cur = child->priority.byte;
    cur = (cur & -4) | bits;
    child->priority.byte = cur;
    /* prio1 */
    sprite = obj_get_sprite(obj);
    child = obj->u.overlay.sprite;
    bits = sprite->priority.byte & 0xC;
    cur = child->priority.byte;
    cur = (cur & -13) | bits;
    child->priority.byte = cur;
    /* prio2 */
    sprite = obj_get_sprite(obj);
    child = obj->u.overlay.sprite;
    bits = sprite->priority.byte & 0x30;
    cur = child->priority.byte;
    cur = (cur & -0x31) | bits;
    child->priority.byte = cur;
    /* prio3 */
    sprite = obj_get_sprite(obj);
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
u32 obj_cmd_follow(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct TransObj *hero;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->u.overlay.sprite->flags.bits.refresh = 0;
        obj->state = FOLLOW_WATCH;
        break;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        break;
    case TRANS_MSG_LEVEL_END:
        set_slot_value(0x59, -1);
        obj->state = FOLLOW_TRIGGERED;
        break;
    default:
        switch (obj->state)
        {
        case FOLLOW_IDLE:
            break;
        case FOLLOW_WATCH:
            obj->u.overlay.value = 0;
            if (gHblankFxState->heroA->pos.x > obj->pos.x &&
                obj_get_pos18(gHblankFxState->score) >= gSceneLayerSetupTable[gHblankFxState->level].coinGoal)
            {
                gHblankFxState->heroA->speedX = 0;
                hero = gHblankFxState->heroA;
                if (hero->pos.y >= (view_coord(&gHblankFxState->tileBufs[0], hero->pos.x) << 16) >> 8)
                {
                    obj->u.overlay.value++;
                    OBJ_CALL(gHblankFxState->heroA, update, 0, 0, 0, TRANS_MSG_PAST_SIGN);
                }
            }
            if (gHblankFxState->heroB->pos.x > obj->pos.x &&
                obj_get_pos18(gHblankFxState->score) >= gSceneLayerSetupTable[gHblankFxState->level].coinGoal)
            {
                gHblankFxState->heroB->speedX = 0;
                hero = gHblankFxState->heroB;
                if (hero->pos.y >= (view_coord(&gHblankFxState->tileBufs[1], hero->pos.x) << 16) >> 8)
                {
                    obj->u.overlay.value++;
                    OBJ_CALL(gHblankFxState->heroB, update, 0, 0, 0, TRANS_MSG_PAST_SIGN);
                }
            }
            if (obj->u.overlay.value > 1)
                obj->state = FOLLOW_WAIT;
            obj->pos.y = (view_coord(ground, obj->pos.x) << 16) >> 8;
            break;
        case FOLLOW_WAIT:
            if (gHblankFxState->heroA->state == 8 && gHblankFxState->heroB->state == 8)
                return 1;
            break;
        case FOLLOW_TRIGGERED:
            obj_set_sprite_kind(obj, 0x2F);
            obj_get_sprite(obj)->flags.bits.mode = 1;
            break;
        }
        break;
    }
    return 0;
}

/* Update of a leaper: once on screen it swings left and right (x speed 2/3 of a cosine wave, facing
 * where it goes) until hero A is less than 40 px left of it, then it jumps out (sprite kind 0x35) and
 * falls. */
u32 obj_cmd_fly(struct TransObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    s32 fall;
    u16 phase;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 1;
        break;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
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
                obj_get_sprite(obj)->oam.bits.flipX = 1;
            else
                obj_get_sprite(obj)->oam.bits.flipX = 0;
            if (gHblankFxState->heroA->pos.x - obj->pos.x > -0x2800)
            {
                obj_set_sprite_kind(obj, 0x35);
                obj->accelX = 0;
                obj->accelY = 0;
                obj->speedY = -1000;
                obj->speedX = 0;
                obj->state = 2;
            }
            break;
        case 2:
            obj->speedX += obj->accelX;
            fall = (s16)gravity + obj->accelY;
            obj->speedY = obj->speedY + fall;
            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            if (obj->speedY > 0)
            {
                obj_get_sprite(obj)->priority.bits.prio0 = 2;
                obj_get_sprite(obj)->priority.bits.prio1 = 2;
                obj_get_sprite(obj)->priority.bits.prio2 = 2;
                obj_get_sprite(obj)->priority.bits.prio3 = 2;
            }
            /* face the character */
            if (gHblankFxState->heroA->pos.x - obj->pos.x > 0)
                obj_get_sprite(obj)->oam.bits.flipX = 1;
            else
                obj_get_sprite(obj)->oam.bits.flipX = 0;
            break;
        }
        break;
    }
    return 0;
}

/* Update of an object that keeps hopping on its home spot: each hop starts with a y speed of -500 and
 * ends when it is back at the height of its home. */
u32 obj_cmd_drop(struct TransObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    s32 fall;
    s32 y;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->speedY = -500;
        obj->state = 1;
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = 2;
        break;
    case TRANS_MSG_HURT:
        break;
    default:
        if (obj->state == 1)
        {
            obj->speedX += obj->accelX;
            fall = (s16)gravity + obj->accelY;
            obj->speedY = obj->speedY + fall;
            obj->pos.x += obj->speedX;
            y = obj->pos.y + obj->speedY;
            obj->pos.y = y;
            if (y > obj->u.hopper.home.y)
            {
                s32 homeX = obj->u.hopper.home.x;
                s32 homeY = *(volatile s32 *)&obj->u.hopper.home.y;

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
struct ScoreDisplay *sprite_group4_init(struct ScoreDisplay *g)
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
        g->digits[i] = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
        obj_load_record(g->digits[i], SCORE_DIGIT_RECORD, -1, NULL, 0);
        sprite_update_cd0(g->digits[i]);
        g->digits[i]->x = 0xD8 + i * 8;
        g->digits[i]->y = 0x10;
    }
    g->marker = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(g->marker, 0x26, -1, NULL, 0);
    sprite_update_cd0(g->marker);
    g->marker->x = SPRITE_OFFSCREEN;
    g->marker->y = SPRITE_OFFSCREEN;
    return g;
}

/*
 * Per-frame update of the score display: reloads each digit sprite whose digit of the value changed,
 * then runs the current effect until its timer runs out (SCORE_EFFECT_SHAKE: the digits jitter 2 px;
 * SCORE_EFFECT_SWING: the marker swings around its base x), parking the marker off screen after it.
 */
void obj_update_sprites_e130(struct ScoreDisplay *obj)
{
    s32 minusTwo;
    struct Sprite *hundreds;
    struct Sprite *tens;
    struct Sprite *ones;
    s32 value;
    s32 digit;
    s32 timer;
    s32 x;
    s32 cos;

    value = obj->value;
    digit = (s16)(value / 100);
    hundreds = obj->digits[0];
    if (digit != hundreds->anim - SCORE_DIGIT_RECORD)
    {
        obj_load_record(hundreds, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);
    }
    value = obj->value;
    digit = (s16)(value / 10);
    tens = obj->digits[1];
    if (digit != tens->anim - SCORE_DIGIT_RECORD)
    {
        obj_load_record(tens, (s16)(digit % 10) + SCORE_DIGIT_RECORD, 0, NULL, 0);
    }
    value = obj->value;
    digit = (s16)(value % 10);
    ones = obj->digits[2];
    if (digit != ones->anim - SCORE_DIGIT_RECORD)
    {
        obj_load_record(ones, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);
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
            minusTwo = 0xFFFE; /* -2 in the u16 x */
            obj->digits[0]->x = obj->shake + minusTwo + obj->digits[0]->x;
            obj->digits[1]->x = obj->shake + minusTwo + obj->digits[1]->x;
            obj->digits[2]->x = obj->shake + minusTwo + obj->digits[2]->x;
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
            cos = gCosineTable[obj->swingPhase];
            x = x + (cos / 0x40) * 8;
            obj->marker->x = x >> 8;
            obj->marker->y = obj->markerY >> 8;
        }
        break;
    }
}

/* The banner at the start of a level: five sprites side by side, 16 px apart, that slide in from the
   left, wait and slide out to the right (obj_anim_e620). */
struct SlideBanner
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

/* what obj_anim_e620 returns */
enum BannerResult
{
    BANNER_BUSY = 0,
    BANNER_GONE = 2, /* it has left the screen and its parts are released */
    BANNER_LEAVING = 3, /* the wait is over, it starts to slide out (returned once) */
};

/* The banner at the end of a level: nine sprites in a row (a gap after the fourth) that pop up one
   after the other, growing to full size (obj_timer_e7c8). */
struct EndBanner
{
    u16 timer; /* frames left, from 1000 */
    u8 filler02[2];
    struct Sprite *parts[9]; /* left to right */
    u16 shown[9]; /* the part has reached full size */
    u16 delay[9]; /* frames before the part starts to grow */
    u16 phase[9]; /* its growth (gCosineTable index, +4 a frame) */
};

/* Five sprites that pop up the same way (sprite_group5_update). */
struct PopBanner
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
   (obj_timer_ea04). */
struct FinalBanner
{
    struct Sprite *parts[5];
    s16 shown[5];
    u16 phase[5];
    u16 delay[5];
    u8 filler32[0x3A - 0x32];
    s16 state; /* 0 waiting, 1 growing */
    u16 timer;
};

extern const u8 gTransitionTagPhaz[];

#define DISPCNT_SHADOW (*(u16 *)EWRAM_START)

static inline void trans_char_start(struct TransObj *obj)
{
    if (obj->kind == 0)
        obj->speedX = gSceneLayerSetupTable[gHblankFxState->level].walkSpeed;
    else
        obj->speedX = gSceneLayerSetupTable[gHblankFxState->level].walkSpeed - 0x64;
    obj->state = 2;
}

/* Sets up the five-sprite banner group: creates each part at its row position, staggers their growth
   (each part starts 5 frames after the one before), and starts the group's 150-frame wait. */
struct PopBanner *sprite_group5_init(struct PopBanner *group)
{
    s32 i;
    s32 delay;
    s32 unset;
    struct Sprite *part;

    i = 0;
    unset = -1;
    delay = 0;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, unset, unset, unset, unset);
        group->parts[i] = part;
        obj_load_record(part, i, unset, NULL, 0);
        group->parts[i]->x = (i << 4) + 0x58;
        group->parts[i]->y = 0x3C;
        group->shown[i] = 0;
        group->delay[i] = delay;
        group->phase[i] = 0;
        delay += 5;
        i++;
    } while (i <= 4);
    group->timer = 150;
    group->unk36 = 0;
    return group;
}

/* One frame of the pop-up banner: each part waits out its delay, then grows along gCosineTable to full
 * size. When the timer runs out, releases the parts and returns 2; 0 until then. */
s32 sprite_group5_update(struct PopBanner *group)
{
    s32 part;
    s16 cosine;
    u16 scale;
    struct Sprite **parts;
    do
    {
        if (((s16)(--group->timer)) < 0)
        {
            parts = group->parts;
            obj_release_slots(group->parts[0]);
            obj_release_slots(parts[1]);
            obj_release_slots(group->parts[2]);
            obj_release_slots(group->parts[3]);
            obj_release_slots(group->parts[4]);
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
struct SlideBanner *obj_create_group_e4a0(struct SlideBanner *banner)
{
    s32 i;
    s32 delay;
    s32 none;
    struct Sprite *part;

    banner->accel = 30;
    banner->x = -0x2000;
    banner->y = 0x3C00;
    banner->speed = SQRT(banner->accel * 0xF000);
    banner->unk44 = 0;
    i = 0;
    none = -1;
    delay = 0;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, none, none, none, none);
        banner->parts[i] = part;
        obj_load_record(part, i, none, NULL, 0);
        banner->parts[i]->x = (banner->x >> 8) + (i << 4);
        banner->parts[i]->y = banner->y >> 8;
        banner->shown[i] = 0;
        banner->delay[i] = delay;
        banner->phase[i] = 0;
        delay += 5;
        i++;
    } while (i <= 4);
    banner->timer = 0;
    banner->state = 0;
    return banner;
}

/*
 * Moves the transition banner one frame: it slides in with its speed falling by accel48 a frame
 * until the speed turns negative, waits 60 frames (then returns BANNER_LEAVING), and slides out
 * speeding up until it is past X 240, when its parts are released (BANNER_GONE).
 */
s32 obj_anim_e620(struct SlideBanner *banner)
{
    struct Sprite **parts;

    switch (banner->state)
    {
    case 0:
        banner->speed = banner->speed - banner->accel;
        banner->x = banner->x + banner->speed;
        banner->parts[0]->x = banner->x >> 8;
        banner->parts[1]->x = (banner->x >> 8) + 0x10;
        banner->parts[2]->x = (banner->x >> 8) + 0x20;
        banner->parts[3]->x = (banner->x >> 8) + 0x30;
        banner->parts[4]->x = (banner->x >> 8) + 0x40;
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
        parts = banner->parts;
        banner->parts[0]->x = banner->x >> 8;
        parts[1]->x = (banner->x >> 8) + 0x10;
        banner->parts[2]->x = (banner->x >> 8) + 0x20;
        banner->parts[3]->x = (banner->x >> 8) + 0x30;
        banner->parts[4]->x = (banner->x >> 8) + 0x40;
        if (banner->x > 0xEFFF) /* past X 240 */
        {
            obj_release_slots(banner->parts[0]);
            obj_release_slots(parts[1]);
            obj_release_slots(banner->parts[2]);
            obj_release_slots(banner->parts[3]);
            obj_release_slots(banner->parts[4]);
            return BANNER_GONE;
        }
        return BANNER_BUSY;
    }
    return BANNER_BUSY;
}

/* Sets up the transition's second banner: nine sprites (records 10-18) 16 px apart from X 0x28 at
   Y 0x3C, with a 16 px gap after the fourth, each waiting 5 frames longer than the one before it
   to grow in; the banner lasts 1000 frames. */
struct EndBanner *obj_create_group_e714(struct EndBanner *group)
{
    s32 index;
    s32 next;
    s32 none;
    u32 zero;
    struct Sprite *part;

    index = 0;
    none = -1;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, none, none, none, none);
        group->parts[index] = part;
        zero = 0;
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
        obj_load_record(group->parts[index], index + 0xA, -1, NULL, zero);
        group->shown[index] = zero;
        group->delay[index] = (index << 2) + index; /* index * 5 */
        group->phase[index] = zero;
        index = next;
    } while (index <= 8);
    group->timer = 1000;
    return group;
}

s32 obj_timer_e7c8(struct EndBanner *group)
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
struct FinalBanner *obj_create_group_e890(struct FinalBanner *group)
{
    s32 i;

    for (i = 0; i <= 4; i++)
    {
        group->parts[i] = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        group->parts[i]->x = (i << 4) + 0x50;
        group->parts[i]->y = 0x3C;
        obj_load_record(group->parts[i], i + 5, -1, NULL, 0);
        sprite_update_cd0(group->parts[i]);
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
s32 obj_timer_ea04(struct FinalBanner *group)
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
   iris camera from heroB to heroA's midpoint, turns on the hblank effects, ends the previous step
   (if any) and creates the iris step. */
s32 transition_setup(struct TransStep *prevStep, struct TransScene *scene)
{
    struct Sys *sys;
    struct TransObj *heroA;
    struct TransObj *heroB;
    struct Vec2 ref;
    struct Vec2 pos;
    struct Vec2 *rel;

    scene_init_objects(scene);
    sys = &gSys;
    sys->palMask = -1;
    heroA = scene->heroA;
    heroA->pos.y = heroA->u.hero.floorY = view_coord(&scene->tileBufs[0], heroA->pos.x) << 8;
    heroA->state = 9;
    heroB = scene->heroB;
    heroB->pos.y = heroB->u.hero.floorY = view_coord(&scene->tileBufs[1], heroB->pos.x) << 8;
    heroB->state = 9;
    ref.x = 0x7800;
    ref.y = scene->heroB->pos.y;
    /* "*&pos": pos has to be addressable before it is used (it lives on the stack from here on) */
    VEC2_COPY(&pos, &scene->heroA->pos);
    pos.x -= scene->scroll.x;
    rel = &pos;
    rel->y -= scene->scroll.y;
    cam_setup_relative(scene->cam, &ref, rel, 0x7E);
    cam_enable_scroll(scene->cam);
    set_slot_target(0, 1, -1);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(2, bg_update_wave);
    set_irq_callback(4, irq_hblank_fx_bg);
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    if (prevStep != NULL)
    {
        OBJ_CALL(prevStep, destroy, 3);
    }
    scene->step = obj_init_e4a0(heap_alloc2(0x28, 1, gTransitionTagPhaz, 0));
    return 1;
}

/* Transition step: shows the banner, and when it starts to leave, sets both heroes running
   and closes an iris on hero A over 30 frames, its centre drifting from the screen centre
   towards hero B (hero A's sprite turns to follow it). Once the banner is gone, hands over to
   the next step (class E480). */
s32 transition_children_transition_step_b(struct TransIrisStep *step, struct TransScene *scene)
{
    struct SlideBanner *banner;
    struct Sprite **parts;
    s32 offsetX;
    struct TransStep *next;

    transition_scene_step(scene);
    switch (step->base.state)
    {
    case 0:
        DISPCNT_SHADOW &= ~DISPCNT_BG2_ON;
        step->unk08 = 0;
        step->base.state++;
    case 1:
        banner = scene->banner;
        parts = banner->parts;
        sprite_update_cd0(banner->parts[0]);
        sprite_update_cd0(parts[1]);
        sprite_update_cd0(banner->parts[2]);
        sprite_update_cd0(banner->parts[3]);
        sprite_update_cd0(banner->parts[4]);
        step->base.state++;
    case 2:
        if (obj_anim_e620(scene->banner) != BANNER_LEAVING) /* still sliding in or waiting */
            break;
        trans_char_start(scene->heroA);
        trans_char_start(scene->heroB);
        if (gGameMode.bg2On)
            DISPCNT_SHADOW |= DISPCNT_BG2_ON;
        step->bg2Priority = REG_BUF_BG2CNT & BGCNT_PRIORITY_MASK;
        if (gGameMode.shade == 3)
            REG_BUF_BG2CNT &= ~BGCNT_PRIORITY_MASK;
        step->stepX = (gHblankFxState->heroB->pos.x - 0x7800) / 30;
        step->stepY = (gHblankFxState->heroB->pos.y - 0x5000) / 30;
        step->radius = 0x7E00;
        step->shrink = 0x288;
        step->timer = 30;
        step->base.state++;
    case 3:
        obj_anim_e620(scene->banner);
        if (--step->timer > 0)
        {
            scene->flags |= 1;
            cam_set_factor(scene->cam, step->radius >> 8);
            cam_build_line_table(scene->cam, &scene->heroA->pos);
            scene->cam->offset.x += step->stepX;
            scene->cam->offset.y += step->stepY;
            step->radius -= step->shrink;
            if (step->radius <= 0x3200)
                step->radius = 0x3200;
            offsetX = scene->cam->offset.x >> 8;
            if (offsetX > 10)
                obj_set_sprite_kind(scene->heroA, 0);
            else if (offsetX > 4)
                obj_set_sprite_kind(scene->heroA, 4);
            else if (offsetX > -5)
                obj_set_sprite_kind(scene->heroA, 5);
            else
                obj_set_sprite_kind(scene->heroA, 6);
            break;
        }
        step->base.state++;
    case 4:
        if (obj_anim_e620(scene->banner) == 2) /* banner gone */
        {
            OBJ_CALL(&step->base, destroy, 3);
            next = heap_alloc2(8, 1, gTransitionTagPhaz, 0);
            obj_reset_e920(next);
            next->klass = &gClassE480;
            scene->step = next;
        }
        break;
    }
    return 1;
}

/* Runs the scene transition's step while obj is active. When the step returns 1 or 2 (the step is
 * over), obj is released (mode 3) and the game's child slot at +0x1E94 gets the next object: a
 * scan-pool child for 1, a fresh E440-class object for 2. Always returns 1. */
s32 transition_spawn_child(struct TransStep *step, struct TransScene *scene)
{
    struct TransStep *child;
    s32 stepResult;

    if (step->state == 0)
    {
        stepResult = transition_scene_step(scene);
        if (stepResult == 1)
        {
            OBJ_CALL(step, destroy, 3);
            scene->step =
                transition_children_obj_init_scan_pool(heap_alloc2(0x1C, 1, gTransitionTagPhaz, 0), scene);
        }
        else if (stepResult == 2)
        {
            OBJ_CALL(step, destroy, 3);
            child = heap_alloc2(0x18, 1, gTransitionTagPhaz, 0);
            obj_reset_e920(child);
            child->klass = &gClassE440;
            scene->step = child;
        }
    }
    return 1;
}

/* First object of the given kind in the game's object pool, or 0. */
static inline struct TransObj *pool_find_kind(struct TransScene *game, u8 kind)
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
struct TransStep *transition_children_obj_init_scan_pool(struct TransLevelEndStep *step,
                                                         struct TransScene *scene)
{
    struct EndBanner *group;
    struct Sprite **sprites;

    step->base.state = 0;
    step->base.klass = &gClassE460;
    step->timer = 0;
    step->unk14 = 0;
    step->fade = 0;
    step->signA = pool_find_kind(scene, TRANS_KIND_SIGN_A);
    step->signB = pool_find_kind(scene, TRANS_KIND_SIGN_B);
    group = scene->endBanner;
    sprites = group->parts;
    if (group->parts[0] != NULL)
        sprite_update_cd0(group->parts[0]);
    if (sprites[1] != NULL)
        sprite_update_cd0(sprites[1]);
    if (group->parts[2] != NULL)
        sprite_update_cd0(group->parts[2]);
    if (group->parts[3] != NULL)
        sprite_update_cd0(group->parts[3]);
    if (group->parts[4] != NULL)
        sprite_update_cd0(group->parts[4]);
    if (group->parts[5] != NULL)
        sprite_update_cd0(group->parts[5]);
    if (group->parts[6] != NULL)
        sprite_update_cd0(group->parts[6]);
    if (group->parts[7] != NULL)
        sprite_update_cd0(group->parts[7]);
    if (group->parts[8] != NULL)
        sprite_update_cd0(group->parts[8]);
    return &step->base;
}

static inline void trans_track_view(struct TransObj *obj, void *view)
{
    s32 y = (s16)view_coord(view, obj->pos.x) << 8;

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
        obj_update_speed(obj);
    }
}

static inline void trans_fade_step_call(struct TransLevelEndStep *step)
{
    OBJ_CALL(&step->base, destroy, 3);
}

/* Step that ends the stage: the heroes walk on until both are 260 px past the camera (or, after the
 * last scene, the final banner grows in), then the screen fades out and in. */
struct TransEndStep
{
    struct TransStep base;
    s32 unk08;
    s32 fade; /* 8.8 */
    s32 timer;
    struct FinalBanner *group;
};

extern const u8 gTransitionTagClea[];

/* Transition step of class E460, run by the scene transition each frame (returns 1 while it runs, 0 when
   the last scene is done). State 0 waits for the second banner, then starts both heroes and the two
   objects running (65 frames). State 1 keeps them moving and, when the timer runs out, starts the blend
   fade (HBLANK effect). State 2 raises the fade to 0x5000, then frees the scene's objects and either
   ends the transition or sets up the next step (class E4C0). */
s32 transition_children_transition_step_d(struct TransLevelEndStep *step, struct TransScene *scene)
{
    struct TransStep *nextStep;

    switch (step->base.state)
    {
    case 0:
        scene->flags &= ~1;
        if (obj_timer_e7c8(scene->endBanner) != 2)
            break;
        OBJ_CALL(scene->heroA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        OBJ_CALL(scene->heroB, update, &scene->tileBufs[1], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        OBJ_CALL(step->signA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        OBJ_CALL(step->signB, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        step->timer = 65;
        step->base.state++;
        break;
    case 1:
    {
        s32 speed = scene->gravity;

        obj_move_by_speed(scene->heroA, speed);
    }
        {
            s32 speed = scene->gravity;

            obj_move_by_speed(scene->heroB, speed);
        }
        trans_track_view(scene->heroA, &scene->tileBufs[0]);
        trans_track_view(scene->heroB, &scene->tileBufs[1]);
        OBJ_CALL(scene->heroA, placeSprite, &scene->scroll);
        OBJ_CALL(scene->heroB, placeSprite, &scene->scroll);
        OBJ_CALL(step->signA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll, TRANS_MSG_FRAME);
        OBJ_CALL(step->signB, update, &scene->tileBufs[0], scene->gravity, &scene->scroll, TRANS_MSG_FRAME);
        if (--step->timer > 0)
            break;
        REG_BUF_BLDCNT = 0xDF;
        REG_BUF_BLDY = 0x1F;
        step->fade = 0;
        gHblankTablePtr->barLines = 0;
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 2:
        gHblankTablePtr->barLines = step->fade >> 8;
        step->fade += 0x200;
        if (step->fade <= 0x5000)
            break;
        scene_free_objects(scene);
        slot_reset(0);
        if (++scene->level > 4)
        {
            REG_BUF_BLDY = 0;
            trans_fade_step_call(step);
            return 0;
        }
        trans_fade_step_call(step);
        nextStep = heap_alloc2(8, 1, gTransitionTagPhaz, 0);
        obj_reset_e920(nextStep);
        nextStep->klass = &gClassE4c0;
        scene->step = nextStep;
        break;
    }
    return 1;
}

s32 transition_step_e(struct TransEndStep *step, struct TransScene *scene)
{
    s32 distA;
    s32 distB;

    switch (step->base.state)
    {
    case 0:
        if (scene->level > 3)
        {
            scene->heroA->sprite->rotation = 0;
            scene->heroB->sprite->rotation = 0;
            step->group = obj_create_group_e890(heap_alloc2(0x40, 1, gTransitionTagClea, 0));
            step->base.state = 3;
            break;
        }
        {
            s32 speed = scene->gravity;

            obj_move_by_speed(scene->heroA, speed);
        }
        {
            s32 speed = scene->gravity;

            obj_move_by_speed(scene->heroB, speed);
        }
        trans_track_view(scene->heroA, &scene->tileBufs[0]);
        trans_track_view(scene->heroB, &scene->tileBufs[1]);
        {
            OBJ_CALL(scene->heroA, placeSprite, &scene->scroll);
            OBJ_CALL(scene->heroB, placeSprite, &scene->scroll);
        }
        distA = scene->heroA->pos.x - scene->scroll.x;
        distB = scene->heroB->pos.x - scene->scroll.x;
        if (distA <= 0x103FF || distB <= 0x103FF)
            break;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = 0x1F;
        step->fade = 0;
        gHblankTablePtr->barLines = 0;
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 1:
        gHblankTablePtr->barLines = step->fade >> 8;
        step->fade += 0x400;
        if (step->fade <= 0x5000)
            break;
        step->timer = 60;
        step->base.state++;
    case 2:
        if (--step->timer > 0)
            break;
        if (gGameMode.keepBlend)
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
        transition_scene_step(scene);
        if (obj_timer_ea04(step->group) == 0)
            break;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = 0x1F;
        step->fade = 0;
        gHblankTablePtr->barLines = 0;
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 4:
        transition_scene_step(scene);
        gHblankTablePtr->barLines = step->fade >> 8;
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
struct TransStep *obj_init_e4a0(struct TransIrisStep *step)
{
    step->base.state = 0;
    step->base.klass = &gClassE4a0;
    step->unk08 = 0;
    step->timer = 0;
    step->radius = 0x7E00;
    step->unk14 = 0;
    return &step->base;
}

/* Gives a step the base class and state 0. */
void obj_reset_e920(struct TransStep *step)
{
    step->klass = &gReleaseVtableE920;
    step->state = 0;
}

/* Releases each of the object's five owned sub-objects that is set, and frees the object's own
 * memory when bit 0 of freeFlags is set. */
void obj_free_slots_flag(struct FinalBanner *obj, u32 freeFlags)
{
    if (obj->parts[0] != NULL)
        release_obj_131c(obj->parts[0]);
    if (obj->parts[1] != NULL)
        release_obj_131c(obj->parts[1]);
    if (obj->parts[2] != NULL)
        release_obj_131c(obj->parts[2]);
    if (obj->parts[3] != NULL)
        release_obj_131c(obj->parts[3]);
    if (obj->parts[4] != NULL)
        release_obj_131c(obj->parts[4]);
    if (freeFlags & 1)
        heap_free_b(obj);
}

/* Shows the nine parts of the end banner. */
void obj_free_ptr_fields_d(struct EndBanner *obj)
{
    struct Sprite **parts = obj->parts;

    if (obj->parts[0] != NULL)
        sprite_update_cd0(obj->parts[0]);
    if (parts[1] != NULL)
        sprite_update_cd0(parts[1]);
    if (obj->parts[2] != NULL)
        sprite_update_cd0(obj->parts[2]);
    if (obj->parts[3] != NULL)
        sprite_update_cd0(obj->parts[3]);
    if (obj->parts[4] != NULL)
        sprite_update_cd0(obj->parts[4]);
    if (obj->parts[5] != NULL)
        sprite_update_cd0(obj->parts[5]);
    if (obj->parts[6] != NULL)
        sprite_update_cd0(obj->parts[6]);
    if (obj->parts[7] != NULL)
        sprite_update_cd0(obj->parts[7]);
    if (obj->parts[8] != NULL)
        sprite_update_cd0(obj->parts[8]);
}

/* Releases the nine parts of the end banner; flags bit 0 also frees the banner itself. */
void obj_release_children_9(struct EndBanner *obj, u32 flags)
{
    struct Sprite **p = obj->parts;

    if (obj->parts[0] != NULL)
        release_obj_131c(obj->parts[0]);
    if (p[1] != NULL)
        release_obj_131c(p[1]);
    if (obj->parts[2] != NULL)
        release_obj_131c(obj->parts[2]);
    if (obj->parts[3] != NULL)
        release_obj_131c(obj->parts[3]);
    if (obj->parts[4] != NULL)
        release_obj_131c(obj->parts[4]);
    if (obj->parts[5] != NULL)
        release_obj_131c(obj->parts[5]);
    if (obj->parts[6] != NULL)
        release_obj_131c(obj->parts[6]);
    if (obj->parts[7] != NULL)
        release_obj_131c(obj->parts[7]);
    if (obj->parts[8] != NULL)
        release_obj_131c(obj->parts[8]);
    if (flags & 1)
        heap_free_b(obj);
}

/* Releases the five parts of the banner at the start of a level. */
void obj_free_ptr_fields_a(struct SlideBanner *obj)
{
    struct Sprite **links = obj->parts;

    sprite_update_cd0(obj->parts[0]);
    sprite_update_cd0(links[1]);
    sprite_update_cd0(obj->parts[2]);
    sprite_update_cd0(obj->parts[3]);
    sprite_update_cd0(obj->parts[4]);
}

/* Releases the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14) that are set, then frees
 * the object itself when flags bit 0 is set. */
void obj_release_children_5(struct SlideBanner *obj, u32 flags)
{
    struct Sprite **links = obj->parts;

    if (obj->parts[0] != NULL)
        release_obj_131c(obj->parts[0]);
    if (links[1] != NULL)
        release_obj_131c(links[1]);
    if (obj->parts[2] != NULL)
        release_obj_131c(obj->parts[2]);
    if (obj->parts[3] != NULL)
        release_obj_131c(obj->parts[3]);
    if (obj->parts[4] != NULL)
        release_obj_131c(obj->parts[4]);
    if (flags & 1)
        heap_free_b(obj);
}

/* Refreshes the sprite of each of the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14)
   with sprite_update_cd0. */
void obj_free_ptr_fields_b(struct PopBanner *obj)
{
    struct Sprite **children = obj->parts;

    sprite_update_cd0(obj->parts[0]);
    sprite_update_cd0(children[1]);
    sprite_update_cd0(obj->parts[2]);
    sprite_update_cd0(obj->parts[3]);
    sprite_update_cd0(obj->parts[4]);
}

/* Releases the five child objects of obj (empty slots are skipped). If bit 0 of flags is set,
   obj's own memory is freed too. */
void obj_free_ptr_fields_c(struct PopBanner *obj, u32 flags)
{
    struct Sprite **p = obj->parts;

    if (obj->parts[0] != NULL)
        release_obj_131c(obj->parts[0]);
    if (p[1] != NULL)
        release_obj_131c(p[1]);
    if (obj->parts[2] != NULL)
        release_obj_131c(obj->parts[2]);
    if (obj->parts[3] != NULL)
        release_obj_131c(obj->parts[3]);
    if (obj->parts[4] != NULL)
        release_obj_131c(obj->parts[4]);
    if (flags & 1)
        heap_free_b(obj);
}

/* Hides the counter's marker and stops its effect. */
void obj_set_child_flag20(struct ScoreDisplay *score)
{
    score->marker->flags.bits.refresh = 1;
    score->effect = SCORE_EFFECT_NONE;
}

/* Adds delta to the counter, not below 0: it shakes when the value goes down and its marker swings when
 * it goes up, for 100 frames. */
void obj_step_pos18(struct ScoreDisplay *score, s16 delta)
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

/* Returns the object's vertical speed (TransObj.speedY, at +0x18). */
s16 obj_get_pos18(struct ScoreDisplay *score)
{
    return score->value;
}

/* Stores value in speedY, but never a negative one: a negative value is stored as 0. */
void obj_store_nonneg_u16_18(struct ScoreDisplay *score, s16 value)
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
void obj_release_children_4(struct ScoreDisplay *score, u32 flags)
{
    if (score->digits[0] != NULL)
    {
        release_obj_131c(score->digits[0]);
    }
    if (score->digits[1] != NULL)
    {
        release_obj_131c(score->digits[1]);
    }
    if (score->digits[2] != NULL)
    {
        release_obj_131c(score->digits[2]);
    }
    release_obj_131c(score->marker);
    if (flags & 1)
    {
        heap_free_b(score);
    }
}

/* Update of an object that only moves: gains its acceleration, moves, and stays on the ground under it. */
s32 obj_move_dispatch(struct TransObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg)
{
    s32 step = speed;
    s32 viewLimitY;

    if (msg == TRANS_MSG_ENTER)
    {
        goto call_fn34;
    }
    if (msg == TRANS_MSG_LEAVE)
    {
        goto call_fn3c;
    }
    obj->speedX = obj->speedX + obj->accelX;
    step = (s16)speed;
    step += obj->accelY;
    obj->speedY = obj->speedY + step;
    obj->pos.x += obj->speedX;
    obj->pos.y += obj->speedY;
    viewLimitY = (view_coord(ctx, obj->pos.x) << 16) >> 8;
    if (obj->pos.y > viewLimitY)
    {
        obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
    }
    goto done;

call_fn34:
    OBJ_CALL(obj, showSprite);
    goto done;

call_fn3c:
    OBJ_CALL(obj, hideSprite);

done:
    return 0;
}

/* Switches obj to the gClassE4e0 class, then resets it. flags bit 0 also frees obj (see obj_reset). */
void set_class_e4e0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE4e0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record, sets its behavior to gClassE4e0,
 * stores kind in its slot pair and creates the sprite. Returns obj. */
struct TransObj *set_class_e4e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE4e0;
    obj->u.param = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Empty placeholder method: does nothing. */
void stub_nop_0815fbf4(void)
{
}

/* Update of an object that does nothing: shows its sprite near the screen and hides it when it leaves
 * (state 1). */
s32 transition_children_obj_dispatch_by_mode(struct TransObj *obj, u32 unused1, u32 unused2, u32 unused3,
                                             u8 msg)
{
    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = 1;
        break;
    }
    return 0;
}

/* Gives a transition object the class-E560 behaviour table, then resets it with the given flags (see
 * obj_reset). */
void set_class_e560(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE560;
    obj_reset(obj, flags);
}

/* Makes a lamp (class E560) with its sprite. */
struct TransObj *set_class_e560_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE560;
    obj->u.param = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Gives the transition object the E520 behaviour table, then resets it (obj_reset; arg is its flags). */
void set_class_e520(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE520;
    obj_reset(obj, flags);
}

/* Makes a battery (class E520) with its sprite; its start position is its home spot. */
struct TransObj *set_class_e520_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 speed)
{
    s32 startX;
    s32 startY;

    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE520;
    obj->u.hopper.param = speed;
    startX = obj->pos.x;
    startY = obj->pos.y;
    obj->u.hopper.home.x = startX;
    obj->u.hopper.home.y = startY;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Gives a transition object the E5A0 behavior and resets it with the given flags (see obj_reset). */
void set_class_e5a0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE5a0;
    obj_reset(obj, flags);
}

/* Initialises obj from record, gives it the class-E5A0 behaviour table with the given kind, creates its
 * sprite, and returns obj. */
struct TransObj *set_class_e5a0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE5a0;
    obj->u.param = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Update of the end sign on hero B's ground: stands on the ground and, once the level ends, shows
 * sprite kind 0x3C, whose animation holds its last frame. */
s32 obj_set_state_by_mode(struct TransObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg)
{
    struct Sprite *sprite;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 1;
        break;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        break;
    case TRANS_MSG_LEVEL_END:
        obj->state = 2;
        break;
    default:
        switch (obj->state)
        {
        case 0:
            break;
        case 1:
            obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
            break;
        case 2:
            obj_set_sprite_kind(obj, 0x3c);
            sprite = obj_get_sprite(obj);
            sprite->flags.bits.mode = 1;
            break;
        }
    }
    return 0;
}

/* Gives a transition object the E5e0 class and resets it with the given flags (see obj_reset). */
void set_class_e5e0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE5e0;
    obj_reset(obj, flags);
}

/* Makes the end sign on hero B's ground (class E5e0) with its sprite. */
struct TransObj *set_class_e5e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE5e0;
    obj->u.param = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object's sprite and its second sprite at its position relative to the camera. */
void transition_children_obj_sync_sprite_pos(struct TransObj *obj, struct Vec2 *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->u.overlay.sprite != NULL)
    {
        obj->u.overlay.sprite->x = (-cam->x + obj->pos.x) >> 8;
        obj->u.overlay.sprite->y = (-cam->y + obj->pos.y) >> 8;
    }
}

/* Gives the object the E620 class. A child object it already holds is released first, then the
 * object is reset with flags. */
void set_class_e620(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE620;
    if (obj->u.overlay.sprite != NULL)
    {
        release_obj_131c(obj->u.overlay.sprite);
        obj->u.overlay.sprite = NULL;
    }
    obj_reset(obj, flags);
}

/* In state 1, this char checks the two chars in the scene's slots 0x1C98 and 0x1C9C: each one this
 * char is left of goes to state 6, and when both are, this char goes to state 2. Returns 1 when this
 * char is already in state 2. */
s32 obj_check_chars(struct TransObj *obj)
{
    struct TransObj *other;
    s32 behind;

    s32 state = obj->state;

    if (state == 1)
    {
        goto phase_one;
    }
    if (state <= 1)
    {
        goto ret_zero;
    }
    if (state == 2)
    {
        goto ret_one;
    }
    goto ret_zero;

phase_one:
    behind = 0;
    other = gHblankFxState->heroA;
    if (obj->pos.x - other->pos.x < 0)
    {
        behind = 1;
        other->state = 6;
    }
    other = gHblankFxState->heroB;
    if (obj->pos.x - other->pos.x < 0)
    {
        behind += 1;
        other->state = 6;
    }
    if (behind > 1)
    {
        obj->state = 2;
    }
    goto ret_zero;

ret_one:
    return 1;

ret_zero:
    return 0;
}

/* Gives the object the E660 behaviour table, then resets it (obj_reset; flags is its flags). */
void set_class_e660(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE660;
    obj_reset(obj, flags);
}

/* Initialises obj from record, gives it the class-E660 behaviour table with the given kind, sets its state
 * to 1, and returns obj. */
struct TransObj *set_class_e660_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE660;
    obj->u.param = kind;
    obj->state = 1;
    return obj;
}

/* Update of a cloud: drifts left; once it is more than 32 px left of the screen it comes back 512-1023
 * px further right. */
u32 obj_drift_x(struct TransObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    obj->pos.x -= obj->u.cloud.drift;
    if (obj->pos.x - *scrollX < -0x2000)
    {
        obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Creates a cloud's sprite (1.25 times as big when variant is 1), puts it at y 160 and shows it. */
void obj_finish_sprites(struct TransObj *obj)
{
    obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        obj_get_sprite(obj)->scaleX = 0x140;
        obj_get_sprite(obj)->scaleY = 0x140;
    }
    obj->pos.y = 0xA000;
    OBJ_CALL(obj, showSprite);
}

/* Gives a transition object the E820 child vtable as its behavior and resets it with the given flags (see
 * obj_reset). */
void set_class_e820(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionChildVtableE820;
    obj_reset(obj, flags);
}

/* Makes a cloud (class E820), moved right by a random 512-1023 px. */
struct TransObj *set_class_e820_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionChildVtableE820;
    obj->u.cloud.param = kind;
    obj->u.cloud.drift = 0;
    obj->u.cloud.unk4 = 0;
    obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

/* Placeholder method for a transition class that has nothing to do: always returns 0. */
s32 stub_return_zero_0815ffac(void)
{
    return 0;
}

/* Gives a transition child object the E860 behaviour table, then resets it from animation record `record`. */
void set_class_e860(struct TransObj *obj, u32 record)
{
    obj->klass = &gTransitionChildVtableE860;
    obj_reset(obj, record);
}

/* Initialises obj from its init record, gives it the gTransitionChildVtableE860 class and stores kind in
 * its slot pair. Returns obj. */
struct TransObj *obj_set_class_e860_val(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionChildVtableE860;
    obj->u.param = kind;
    return obj;
}

/* Switches obj to the gClassE8a0 class (sibling of set_class_e380): its child, if it has one, runs its mode-3 handler,
 * then obj is reset with flags. */
void set_class_e8a0(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->klass = &gClassE8a0;
    child = obj->u.chaser.child;
    if (child != NULL)
    {
        OBJ_CALL(child, destroy, 3);
    }
    obj_reset(obj, flags);
}

/* Prepares a transform object for drawing by placing its sprite relative to the camera. */
void obj_prepare(struct TransObj *obj, struct Vec2 *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives a transition child object the E6A0 behaviour table, then resets it from animation record `record`. */
void set_class_e6a0(struct TransObj *obj, u32 record)
{
    obj->klass = &gTransitionChildVtableE6a0;
    obj_reset(obj, record);
}

/* Initialises a transition object from its init record, makes it a child with the
 * gTransitionChildVtableE6a0 behavior, stores kind in its slot pair and resets its state. Returns obj. */
struct TransObj *set_class_e6a0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionChildVtableE6a0;
    obj->u.param = kind;
    obj->state = 0;
    return obj;
}

/* Places the object on screen relative to the camera (sprite_set_pos_rel_cam). */
void obj_prepare_2(struct TransObj *obj, struct Vec2 *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives the object the E6E0 transition-child behaviour table, then resets it (obj_reset; flags is its
 * flags). */
void set_class_e6e0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionChildVtableE6e0;
    obj_reset(obj, flags);
}

/* Makes a coin (class E6e0) with its sprite; the sprite of a variant 0 coin starts at (0x120, 0x120). */
struct TransObj *set_class_e6e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionChildVtableE6e0;
    obj->u.param = kind;
    obj->state = 0;
    obj_create_sprite(obj, 0);
    if (obj->variant == 0)
    {
        obj->sprite->scaleX = 0x120;
        obj->sprite->scaleY = 0x120;
    }
    return obj;
}

/* Gives a transition child the E720 class and resets it with the given flags (see obj_reset). */
void set_class_e720(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionChildVtableE720;
    obj_reset(obj, flags);
}

/* Makes a flyer (class E720), waiting, with its sprite. */
struct TransObj *set_class_e720_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionChildVtableE720;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->state = 2;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Knocks the object away: y speed 100, falling with -speed; its bob and its sprite's rotation stop. */
void obj_init_state3(struct TransObj *obj, s32 arg)
{
    obj->speedY = 0x64;
    obj->accelY = -arg;
    obj->u.mover.phase = 0;
    obj_get_sprite(obj)->rotation = 0;
    obj->state = 3;
}

/* Sets the object walking toward the lead character (the scene's entry at 0x1C98): it turns to
   face that side at speed 0x200 (or -0x200), stops vertically, and goes into state 1. Its sprite
   is switched to kind 0x16 first if it has one. */
void obj_set_dir_to_char_a(struct TransObj *obj)
{
    struct TransObj *leadChar;

    if (obj_get_sprite(obj) != NULL)
    {
        obj_set_sprite_kind(obj, 0x16);
        obj_get_sprite(obj)->rotation = 0;
    }
    leadChar = gHblankFxState->heroA;
    if (obj->pos.x > leadChar->pos.x)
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
void set_class_e760(struct TransObj *obj, u32 record)
{
    obj->klass = &gTransitionChildVtableE760;
    obj_reset(obj, record);
}

/* Initialises a transition child from its init record, with the given kind, and creates its sprite. */
struct TransObj *set_class_e760_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionChildVtableE760;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object on screen relative to the camera, then copies its position onto its two
 * attached sprites: slot 3C (lowered 8 px below the object's centre) and slot 40 (same as the
 * object's own sprite). */
void obj_sync_sprites_a(struct TransObj *obj, struct Vec2 *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->u.drop.shadow != NULL)
    {
        obj->u.drop.shadow->x = (-cam->x + obj->pos.x) >> 8;
        obj->u.drop.shadow->y = ((-cam->y + obj->u.drop.groundY) >> 8) + 8;
    }
    if (obj->u.drop.dust != NULL)
    {
        obj->u.drop.dust->x = obj_get_sprite(obj)->x;
        obj->u.drop.dust->y = obj_get_sprite(obj)->y;
    }
}

/* Creates the object's sprite at three quarters of its size. */
void obj_finish_sprites_c0(struct TransObj *obj)
{
    obj_create_sprite(obj, 0);
    obj_get_sprite(obj)->scaleX = 0xC0;
    obj_get_sprite(obj)->scaleY = 0xC0;
}

/* Gives the object the class E7a0, releases its dust and shadow sprites and resets it (flags bit 0
 * frees it). */
void set_class_e7a0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE7a0;
    if (obj->u.drop.dust != NULL)
    {
        release_obj_131c(obj->u.drop.dust);
        obj->u.drop.dust = NULL;
    }
    if (obj->u.drop.shadow != NULL)
    {
        release_obj_131c(obj->u.drop.shadow);
        obj->u.drop.shadow = NULL;
    }
    obj_reset(obj, flags);
}

/* Places the object on screen relative to the camera, then copies its position onto its two attached
 * sprites: slot 40 (same as the object's own sprite) first, then slot 3C (lowered 8 px below the object's
 * centre). The sibling obj_sync_sprites_a does the same two steps in the other order. */
void obj_sync_sprites_b(struct TransObj *obj, struct Vec2 *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->u.drop.dust != NULL)
    {
        obj->u.drop.dust->x = obj_get_sprite(obj)->x;
        obj->u.drop.dust->y = obj_get_sprite(obj)->y;
    }
    if (obj->u.drop.shadow != NULL)
    {
        obj->u.drop.shadow->x = (-cam->x + obj->pos.x) >> 8;
        obj->u.drop.shadow->y = ((-cam->y + obj->u.drop.groundY) >> 8) + 8;
    }
}

/* Gives obj the gClassE7e0 behaviour: releases its two child objects, then resets it with flags. */
void set_class_e7e0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE7e0;
    if (obj->u.drop.dust != NULL)
    {
        release_obj_131c(obj->u.drop.dust);
        obj->u.drop.dust = NULL;
    }
    if (obj->u.drop.shadow != NULL)
    {
        release_obj_131c(obj->u.drop.shadow);
        obj->u.drop.shadow = NULL;
    }
    obj_reset(obj, flags);
}

/* Zeroes the u16 at +0x0C of obj's sprite (the field trans_reset_char resets too). */
void clear_child_u16_0c(struct TransObj *obj)
{
    obj->sprite->rotation = 0;
}

/* Starts a hero running: the level's walk speed (100 less for the second hero), state 2. */
void trans_obj_set_speed_from_level(struct TransObj *obj)
{
    s32 speed;

    if (obj->kind == 0)
    {
        speed = gSceneLayerSetupTable[gHblankFxState->level].walkSpeed;
    }
    else
    {
        speed = gSceneLayerSetupTable[gHblankFxState->level].walkSpeed - 0x64;
    }
    obj->speedX = speed;
    obj->state = 2;
}

/* Puts a hero on the ground under it, state 9. */
void set_pos_from_view_coord(struct TransObj *obj, struct TileRing *view)
{
    s32 ground = view_coord(view, obj->pos.x) << 8;

    obj->u.hero.floorY = ground;
    obj->pos.y = ground;
    obj->state = 9;
}

/* Keeps a hero on or above the ground (kept in floorY): when it is below, it is snapped up and its
 * speed set from the move, otherwise the speed is updated. */
void obj_update_y_limit(struct TransObj *obj, struct TileRing *view)
{
    s32 ground = view_coord(view, obj->pos.x) << 8;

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
        obj_update_speed(obj);
    }
}

/* Moves the object by its speed, with dy as an extra vertical offset (see obj_move_by_speed). */
void obj_apply_092c(struct TransObj *obj, struct TileRing *unused, s32 dy)
{
    obj_move_by_speed(obj, dy);
}

/* Clamps the object's Y position to maxY when it has gone past it (further down the screen); its vertical
 * speed is stopped too. */
void clamp_max_reset_timer(struct TransObj *obj, s32 maxY)
{
    if (obj->pos.y > maxY)
    {
        obj->pos.y = maxY;
        obj->speedY = 0;
    }
}

/* Switches obj to the e8e0 class: installs its behaviour table, releases the sprite of its child
   (the child's class gets mode 3 first), then resets the object with flags. */
void set_class_e8e0(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->klass = &gTransitionChildVtableE8e0;
    if (obj->u.hero.child != NULL)
    {
        obj_release_sprite(obj->u.hero.child);
        child = obj->u.hero.child;
        if (child != NULL)
        {
            OBJ_CALL(child, destroy, 3);
        }
    }
    obj_reset(obj, flags);
}

/* Makes a hero (class E8e0) with its sprite; flags are its CHAR_FLAG_*. */
struct TransObj *set_class_e8e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionChildVtableE8e0;
    obj->state = 0;
    obj->u.hero.param = 0;
    obj->u.hero.flags = kind;
    obj->u.hero.unkC = 0;
    obj->u.hero.child = 0;
    obj->u.hero.floorY = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Starts the transition's child list: allocates its 0x1C-byte table, stores the child scan pool that
 * uses it at game+0x1E94, and frees the previous pool's pointer fields (game+0x1E8C). */
void transition_child_init(struct TransScene *scene)
{
    struct TransLevelEndStep *step = heap_alloc2(0x1C, 1, gTransitionTagPhaz, 0);

    scene->step = transition_children_obj_init_scan_pool(step, scene);
    obj_free_ptr_fields_d(scene->endBanner);
}

/* Sets the transition's child slot (game+0x1E94) to child; see transition_spawn_child. */
void store_at_1e94(struct TransScene *scene, struct TransStep *step)
{
    scene->step = step;
}

struct TransObj *pool_find_kind1_2(struct TransScene *game, s32 kind)
{
    s32 i = 0;
    struct TransObj **slot = game->objects;
    struct TransObj *obj;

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

/* Spawns an object of the kind described by spec in the first free slot of the game's object pool
   (objects, 0x100 entries), stores it there and returns it. */
struct TransObj *pool_spawn_by_kind(struct TransScene *game, const struct TransSpawn *spawn)
{
    s32 i;
    s32 slot;

    for (i = 0; i < 0x100; i++)
    {
        if (game->objects[i] == NULL)
        {
            slot = i;
            goto found;
        }
    }
    slot = -1;
found:
    return game->objects[slot] = obj_spawn_by_kind(game, spawn);
}

/* Index of the first empty slot in the game's object pool (GameState.objects, 0x100 entries), or -1 if the
 * pool is full. */
s32 pool_first_free_slot_3(struct TransScene *game)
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
 * (gHblankTablePtr, its lines start at +4) into the registers, then calls the scene's
 * frame handler. If the handler returns 0, the transition is over and transition_exit tears it down.
 */
void game_dma3_scroll(struct TransScene *scene)
{
    DmaCopy32(3, scene->cam, gHblankTablePtr->lines, 0x500);
    if (OBJ_CALL(scene->step, run, scene) == 0 && scene != NULL)
    {
        transition_exit(scene, 3);
    }
}

/* Inserts a transition child task at priority kind and sets its class to gClassE430 (the scene's child
 * task class). Returns obj. */
struct Task *init_vt_08cde430(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gClassE430;
    return task;
}

// Empty callback slot: does nothing. Its caller isn't identified yet, so it keeps the address-based name.
void stub_nop_08160640(void)
{
}

/* Release handler for objects of the E920 class: switches the object to gReleaseVtableE920, then
 * frees its memory when flags bit 0 (free) is set. */
void obj_class_e920_free(struct TransStep *step, u32 flags)
{
    step->klass = &gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(step);
    }
}

/* Makes the step of class E440 (the end of the stage). */
struct TransStep *init_child_e440(struct TransStep *step)
{
    obj_reset_e920(step);
    step->klass = &gClassE440;
    return step;
}

/* Empty callback: a slot in a handler table that does nothing. */
void stub_nop_0816067c(void)
{
}

/* Destructor for a ChildRec: sets its class to gReleaseVtableE920, then frees the object when flags bit 0
 * is set. */
void obj_class_e920_free_2(struct TransStep *step, u32 flags)
{
    step->klass = &gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(step);
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_081606a0(void)
{
}

/* Resets the child's class to gReleaseVtableE920. When flags bit 0 is set, also frees the child. */
void obj_class_e920_free_3(struct TransStep *step, u32 flags)
{
    step->klass = &gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(step);
    }
}

/* Makes the step of class E480. */
struct TransStep *init_child_e480(struct TransStep *step)
{
    obj_reset_e920(step);
    step->klass = &gClassE480;
    return step;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_081606dc(void)
{
}

/* Releases a ChildRec: sets its class to gReleaseVtableE920, then frees the object when flags bit 0 is
 * set. */
void obj_class_e920_free_4(struct TransStep *step, u32 flags)
{
    step->klass = &gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(step);
    }
}

/* Empty placeholder method: does nothing. */
void stub_nop_08160700(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void obj_class_e920_free_5(struct TransStep *step, u32 flags)
{
    step->klass = &gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(step);
    }
}

/* Makes the step of class E4c0 (the setup of a level). */
struct TransStep *init_child_e4c0(struct TransStep *step)
{
    obj_reset_e920(step);
    step->klass = &gClassE4c0;
    return step;
}

/* Sets up a TransObj from its level-table record: position (8.8 fixed point), speed and state
 * cleared, and the sprite fields copied for obj_create_sprite. */
struct TransObj *obj_init_from_record(struct TransObj *obj, const struct TransSpawn *spawn)
{
    const struct TransSpawn *rec = spawn;

    obj->klass = &gClassE940;
    obj->pos.x = obj->prev.x = rec->x << 8;
    obj->pos.y = obj->prev.y = rec->y << 8;
    obj->speedX = 0;
    obj->speedY = 0;
    obj->accelX = 0;
    obj->accelY = 0;
    obj->state = 0;
    obj->kind = rec->kind;
    obj->variant = rec->variant;
    obj->spriteBank = rec->spriteBank;
    obj->width = rec->width;
    obj->height = rec->height;
    obj->spriteId = rec->spriteId;
    obj->anim = rec->anim;
    obj->depth = rec->depth;
    obj->priority = rec->priority;
    obj->sprite = NULL;
    obj->flags = 0;
    return obj;
}

/* Creates the object's sprite, unless it has one or its record has none (spriteId 0xFF), at its
 * position with its depth, priority and animation. */
void obj_create_sprite(struct TransObj *obj, u32 unused)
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
    obj->sprite = create_obj_de4(obj->spriteBank, obj->spriteId, 0, -1, -1, -1, -1);
    obj->sprite->depth = obj->depth;
    obj->sprite->priority.bits.prio0 = obj->priority;
    obj->sprite->priority.bits.prio1 = obj->priority;
    obj->sprite->priority.bits.prio2 = obj->priority;
    obj->sprite->priority.bits.prio3 = obj->priority;
    obj->sprite->x = obj->pos.x >> 8;
    obj->sprite->y = obj->pos.y >> 8;
    /* the last argument is 0: the old, empty sprite pointer */
    obj_load_record(obj->sprite, obj->anim, -1, NULL, (u32)sprite);
}

/* The object's sprite. */
struct Sprite *obj_get_sprite(struct TransObj *obj)
{
    return obj->sprite;
}

/* Releases the object's sprite slots, if it has a sprite. */
void obj_free_sprite_slots(struct TransObj *obj)
{
    if (obj->sprite != NULL)
    {
        obj_release_slots(obj->sprite);
    }
}

/* Advances the object's sprite animation, if it has a sprite. */
void obj_update_sprite(struct TransObj *obj)
{
    if (obj->sprite != NULL)
    {
        sprite_update_cd0(obj->sprite);
    }
}

/* Empty placeholder callback: does nothing. */
void stub_nop_081608a8(void)
{
}

/* Gives the object the gClassE940 behavior (its class table of callbacks). */
void obj_set_class_e940(struct TransObj *obj)
{
    obj->klass = &gClassE940;
}

/* Switches the object's sprite to animation `kind`, unless it already shows it. */
void obj_set_sprite_kind(struct TransObj *obj, s16 kind)
{
    struct Sprite *sprite = obj->sprite;

    if (sprite != NULL)
    {
        if (sprite->anim != kind)
        {
            obj_load_record(sprite, kind, 0, NULL, 0);
        }
    }
}

/* Places the object's sprite on screen: its world position (posX, posY) minus the camera position, in
 * pixels (>> 8). */
void sprite_set_pos_rel_cam(struct TransObj *obj, struct Vec2 *cam)
{
    if (obj->sprite != NULL)
    {
        obj->sprite->x = (-cam->x + obj->pos.x) >> 8;
        obj->sprite->y = (-cam->y + obj->pos.y) >> 8;
    }
}

/* Sets the speed to how far the object moved since the last call. */
void obj_update_speed(struct TransObj *obj)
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
void obj_move_by_speed(struct TransObj *obj, s32 extraY)
{
    obj->pos.x += obj->speedX;
    obj->pos.y = obj->pos.y + obj->speedY + extraY;
}

/* Frees the object's sprite (its list entry and slots, via release_obj_131c) and clears the pointer.
 * Objects without a sprite are skipped. */
void obj_release_sprite(struct TransObj *obj)
{
    if (obj->sprite != NULL)
    {
        release_obj_131c(obj->sprite);
        obj->sprite = NULL;
    }
}

/* Resets obj to the class-E940 behaviour table and releases its sprite; when flags bit 0 is set, also
 * frees the object. */
void obj_reset(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE940;
    obj_release_sprite(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Clears bit 1 (0x2) of the object's flags2E. obj_bit2e_set sets the same bit. */
void obj_bit2e_ops(struct TransObj *obj)
{
    obj->flags &= 0xFD;
}

/* Sets bit 1 (0x2) of the object's flags2E. obj_bit2e_ops clears it, obj_bit2e_test reads it. */
void obj_bit2e_set(struct TransObj *obj)
{
    obj->flags |= 2;
}

/* Returns the object's flags2E bit 1 (0x2), which obj_bit2e_set sets and obj_bit2e_ops clears. */
u8 obj_bit2e_test(struct TransObj *obj)
{
    return obj->flags & 2;
}

/* Clears bit 0 (0x1) of the object's flags2E (the "near the screen" flag). obj_near_flag_set sets it,
 * obj_near_flag_test reads it. */
void obj_near_flag_clear(struct TransObj *obj)
{
    obj->flags &= 0xFE;
}

/* Sets bit 0 (near the screen) of the object's flags2E. obj_near_flag_clear clears it, obj_near_flag_test
 * reads it. */
void obj_near_flag_set(struct TransObj *obj)
{
    obj->flags |= 1;
}

/* Returns bit 0 (0x1) of the object's flags2E: set while the object is near the screen (obj_near_flag_set
 * sets it, obj_near_flag_clear clears it). */
u32 obj_near_flag_test(struct TransObj *obj)
{
    return obj->flags & 1;
}
