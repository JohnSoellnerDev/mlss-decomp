/* Transition scene: camera and water effects, the transition scene task with its spawned
 * objects, banners and children, plus sprite helpers and near-screen flags. */

#include "global.h"
#include "struct/game_state.h"
#include "struct/sys.h"
#include "struct/cam_obj.h"
#include "struct/class_obj.h"
#include "struct/task_obj.h"
#include "struct/transition_step.h"
#include "struct/bits12.h"
#include "struct/class_vt.h"
#include "struct/sprite_obj.h"
#include "struct/step_vt.h"
#include "struct/game_mode_flags.h"
#include "struct/vt_slot.h"
#include "struct/spr_bits12.h"
#include "struct/motion_obj.h"
#include "struct/sprite_ref.h"
#include "struct/pickup.h"
#include "struct/homing_obj.h"
#include "struct/homing_sprite.h"
#include "struct/spr_bits11.h"
#include "struct/part.h"
#include "struct/trans_char.h"
#include "struct/obj_class.h"
#include "struct/scene_obj.h"
#include "structs.h"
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
#include "globals.h"


struct ObjBit5
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct Pair
{
    s32 unk00;
    s32 unk04;
};


/* The transition scene (transition_scene_init builds it, transition_exit tears it down) and its
   water effect (gHblankFxState points at the scene): below the water line the hblank handlers
   swap in a darker palette and shift BG1 by a per-line wave offset. */
struct HblankFxState
{
    u8 filler0[0x14];
    u32 unk14;              /* the task paused while the scene runs (resumed on exit) */
    const void *unk18;      /* class table */
    u8 unk1C[3][0x824];     /* tile buffers (struct TileObj), freed with obj_free_tiles */
    u8 filler1888[0x1C98 - 0x1888];
    void *unk1C98;
    s32 unk1C9C;
    u8 filler1CA0[4];
    s32 unk1CA4;            /* BG1 horizontal scroll, 24.8 fixed point */
    u8 filler1CA8[0x1CB2 - 0x1CA8];
    u8 unk1CB2;
    u8 unk1CB3;
    u16 unk1CB4;
    u8 filler1CB6[2];
    void *unk1CB8;          /* score sprite group (four child objects) */
    u8 *unk1CBC;            /* the scene's camera (struct CamObj) */
    u16 unk1CC0;
    s16 unk1CC2;            /* water line (scanline); 0: no water effect */
    u16 unk1CC4[0x40];      /* palette used below the water line (the scene palette halved) */
    u16 unk1D44[0xA0];      /* wave offset added to BG1's horizontal scroll, per scanline */
    u16 unk1E84;            /* wave phase, advanced by 2 each frame */
    u8 filler1E86[2];
    u32 unk1E88;
    u32 unk1E8C;
    u8 filler1E90[4];
    void *unk1E94;          /* the scene's class gClassE4c0 object */
    u16 unk1E98;
    u16 unk1E9A;
    u16 unk1E9C;
    u16 unk1E9E;
    u8 filler1EA0[2];
    u8 unk1EA2;             /* gGameMode bits 0-4, signed */
    u8 filler1EA3;
    void *unk1EA4;          /* the scene's child task (class gClassE430) */
};

#define IRQ_SLOT_HBLANK 4 /* set_irq_callback */

struct HblankLine
{
    u16 unk0;               /* BG2HOFS */
    u16 unk2;               /* BG2VOFS */
    u16 unk4;               /* BLDALPHA: EVA | EVB << 8 */
    u16 unk6;
};

struct HblankTable
{
    s16 unk0;               /* first scanline of the water effect (water line plus its bob) */
    u16 unk2;               /* height of the black bars at the top and bottom of the screen, scanlines */
    struct HblankLine lines[0xA0]; /* per scanline: BG2HOFS, BG2VOFS, BLDALPHA */
};
extern u16 gDispStatShadow;
extern u16 *gHblankTablePtr;
extern u8 *gHblankFxState;
extern const u8 gClassE420[];
extern vu16 gBldCntShadow; /* shadow of REG_BLDCNT */

extern u8 gGameMode;

/* gGameMode's bits 7-9 and 10-14, read as signed */
struct GameModeFade
{
    u16 mode : 5;
    u16 bit5 : 1;
    u16 bit6 : 1;
    s16 sub7 : 3;
    s16 sub10 : 5;
    u16 bit15 : 1;
};
extern const u16 gScenePaletteA[];
extern const u8 gClassE430[];
extern const u8 gClassE4c0[];
extern const u8 gHeapTagOtkd[];
extern const u8 gHeapTagWork[];
extern const u8 gHeapTagLigh[];
extern const u8 gHeapTagScor[];
extern const u8 gHeapTagHbwk[];
extern const u8 gHeapTagPhaz[];
extern const struct SceneStateEntry gSceneLayerSetupTable[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Sets up a camera (struct CamObj) in a freshly allocated block: zeroes the scroll and
   wobble state, then fills the hblank line table (the block's first 0x500 bytes, one
   HblankLine per scanline) with the fade for the current game mode. */
void *obj_init_ext_fields(void *obj)
{
    struct CamObj *cam = obj;
    struct HblankLine *lines;
    s32 i;

    cam->unk500 = 0;
    cam->unk504 = 0;
    cam->unk508 = 0;
    cam->unk50C = -0x6400;
    cam->unk510 = 0;
    cam->unk514 = 0;
    cam->unk518 = 0;
    cam->unk51C = 0;
    cam->unk520 = 0;
    cam->unk524 = 0;
    cam->unk528 = 0;
    cam->unk52C = 0x50;
    cam->unk530 = 0x10000;
    cam->unk53C = 0;
    cam->unk534 = cam->unk530;

    lines = (struct HblankLine *)cam;
    for (i = 0; i < 0xA0; i++)
    {
        lines[i].unk0 = 0;
        lines[i].unk2 = i;
        if (((struct GameModeFade *)&gGameMode)->sub7 > 1)
        {
            /* fade-in: alpha falls off with the distance from the middle line (0x50) */
            s32 dist = i - 0x50;

            if (dist < 0)
            {
                dist = -dist;
            }
            lines[i].unk4 = ((0x10 - dist / 5) << 8) | 0x10;
        }
        else if (((struct GameModeFade *)&gGameMode)->sub7 == 1)
        {
            s32 fade = ((struct GameModeFade *)&gGameMode)->sub10;

            lines[i].unk4 = fade | ((0x10 - fade) << 8);
        }
        else
        {
            lines[i].unk4 = 0;
        }
    }
    return cam;
}

/* Moves the camera's pan offset by 0x400 (4 pixels in 8.8) per frame while the D-pad is held:
 * held 0x10 (right) / 0x20 (left) change unk508 (X), held 0x80 (down) / 0x40 (up) change unk50C (Y). */
void cam_pan_by_keys(struct CamObj *cam)
{
    if (gSys.keys[0].held & 0x10)
        cam->unk508 += 0x400;
    if (gSys.keys[0].held & 0x20)
        cam->unk508 -= 0x400;
    if (gSys.keys[0].held & 0x80)
        cam->unk50C += 0x400;
    if (gSys.keys[0].held & 0x40)
        cam->unk50C -= 0x400;
}

/* Runs the camera's pan and its window animation. While bit 0 of unk528 is set and enable is on,
   the window radius grows to unk534 (bit 2 set) or shrinks by 0x20 a frame down to 0. */
void cam_scroll_anim(struct CamObj *cam, u8 enable)
{
    cam_pan_by_keys(cam);
    if ((cam->unk528 & 1) != 0)
    {
        if (enable != 0)
        {
            if ((s16)(cam->unk528 & 4) != 0)
            {
                cam->unk530 += cam->unk538;
                if (cam->unk530 >= cam->unk534)
                {
                    cam->unk530 = cam->unk534;
                    cam->unk528 &= -5;
                }
            }
            else
            {
                cam->unk530 -= 0x20;
                if (cam->unk530 < 0)
                {
                    cam->unk530 = 0;
                }
            }
        }
    }
}

/* Camera update for a followed point: clamps the camera offset so the point plus the offset stays on screen,
   runs the vertical wobble (cam_start_wobble) along a cosine until its phase passes 0xFF, sets the
   scroll to -(point + offset) and, during vblank, rebuilds the per-line table. */
void cam_follow_target(struct CamObj *cam, struct Pair *target)
{
    s32 x = cam->unk508 + target->unk00;
    s32 y = cam->unk50C + target->unk04;
    u16 phase;
    s32 step;
    s32 nextPhase;
    s32 cosine;

    if (x > SCREEN_WIDTH << 8)
    {
        cam->unk508 = (SCREEN_WIDTH << 8) - target->unk00;
    }
    else if (x < 0)
    {
        cam->unk508 = -target->unk00;
    }
    if (y > SCREEN_HEIGHT << 8)
    {
        cam->unk50C = (SCREEN_HEIGHT << 8) - target->unk04;
    }
    else if (y < 0)
    {
        cam->unk50C = -target->unk04;
    }
    phase = cam->unk518;
    if ((s16)cam->unk518 > 0)
    {
        nextPhase = phase + 0xC;
        cam->unk518 = nextPhase;
        if ((s16)nextPhase > 0xFF)
        {
            cam->unk518 = 0;
        }
        cosine = gCosineTable[*(u8 *)&cam->unk518];
        if (cosine < 0)
        {
            cosine += 0x3F;
        }
        step = (cosine >> 6) * 3;
        cam->unk51C = step;
        cam->unk514 = step;
        cam->unk508 += cam->unk510;
        cam->unk50C += (s16)cam->unk514;
    }
    cam->unk500 = -(target->unk00 + cam->unk508);
    cam->unk504 = -(target->unk04 + cam->unk50C);
    if (REG_VCOUNT >= SCREEN_HEIGHT)
    {
        cam_build_line_table(cam, target);
    }
}

/* Builds the per-scanline window table for a circular window of radius
   cam->unk530 around the point pos, offset by the camera. Scanlines outside
   the circle are masked; inside, each line gets its left and right edges.
   The table is written over cam, which holds it as HblankLine entries. */
void cam_build_line_table(struct CamObj *cam, struct Pair *pos)
{
    s32 cx = (pos->unk00 + cam->unk508) >> 8;
    s32 cy = (pos->unk04 + cam->unk50C) >> 8;
    s32 r = (cam->unk52C * (cam->unk530 / 256)) / 256;
    s32 i;
    struct HblankLine *lines = (struct HblankLine *)cam;

    for (i = 0; i < 0xA0; i++)
    {
        if (i < cy - r || i > cy + r)
        {
            lines[i].unk0 = 0;
            lines[i].unk2 = 0x80 - i;
        }
        else
        {
            s32 dy = i - cy;
            s32 halfWidth = ((s32 (*)(s32))gMathRoutines)(r * r - dy * dy);
            lines[i].unk0 = 0x80 - cx;
            lines[i].unk2 = halfWidth - i;
        }
    }
}

/* Sets the camera's zoom factor, which scales the window radius for the range test and the line table. */
void cam_set_factor(struct CamObj *cam, s32 factor)
{
    cam->unk52C = factor;
}

/* Starts the camera's window growing: sets flag bit 2 (unk528), makes `radius` the target
 * (unk534) and steps towards it by a tenth of the distance each frame (unk538). */
void cam_start_scroll_to(struct CamObj *cam, s32 radius)
{
    cam->unk528 |= 4;
    cam->unk534 = radius;
    cam->unk538 = (radius - cam->unk530) / 10;
}

/* Builds the camera's line table as if the target were at the origin (0, 0). */
void call_zeroed_arg_block_b(struct CamObj *cam)
{
    struct Pair origin;

    origin.unk04 = 0;
    origin.unk00 = 0;
    cam_build_line_table(cam, &origin);
}

/* Turns off the camera's per-line scroll (unk528 bit 0). The opposite of cam_enable_scroll. */
void obj_clear_halfword_528_bit0(struct CamObj *cam)
{
    *(s16 *)&cam->unk528 &= ~1;
}

/* Sets flag bit 0 of the camera's flags (unk528): the hblank handlers then take BG2's scroll and
   the blend per scanline from gHblankTablePtr. */
void cam_enable_scroll(struct CamObj *cam)
{
    cam->unk528 |= 1;
}

/* Starts a vertical camera wobble: sets the phase (unk518) to 1 so cam_follow_target runs it, and the
   wobble's offset step (unk514) to the given value. */
void cam_start_wobble(struct CamObj *cam, s32 step)
{
    cam->unk518 = 1;
    cam->unk514 = step;
}

/* Returns 1 when the target point lies within three quarters of the camera's window radius
   (scaled by its factor) from the origin point, offset by the camera's pan; 0 otherwise. */
s32 cam_target_within_range(struct CamObj *cam, struct Pair *target, struct Pair *origin)
{
    s32 originX;
    s32 originY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 reach;
    s32 dist;
    s32 *factor;

    originX = origin->unk00 + cam->unk508;
    originY = origin->unk04 + cam->unk50C;
    dx = target->unk00 - originX;
    dy = target->unk04 - originY;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    factor = &cam->unk52C;
    radius = cam->unk530 / 0x100 * *factor;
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

void cam_setup_relative(struct CamObj *cam, struct Pair *target, struct Pair *anchor, s32 zoom)
{
    /* Sets the camera's zoom and makes its offset relative to the anchor point: the offset becomes
       target - anchor, the line table is rebuilt around the anchor and scrolling is enabled. */
    struct Pair *offset;

    cam->unk52C = zoom;
    offset = (struct Pair *)&cam->unk508;
    *offset = *anchor;
    offset->unk00 = target->unk00 - offset->unk00;
    cam->unk50C = target->unk04 - cam->unk50C;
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
    if (cam->unk524 != 0)
    {
        release_obj_131c(cam->unk524);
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
    struct HblankFxState *fx;
    struct HblankTable *table;
    u16 phase;
    s32 line;

    dma3_copy_tilemap((struct TileObj *)(gHblankFxState + 0x1C));
    dma3_copy_tilemap((struct TileObj *)(gHblankFxState + 0x840));
    dma3_copy_tilemap((struct TileObj *)(gHblankFxState + 0x1064));
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0;
    gSys.bgPalDirty |= 0xF;
    fx = (struct HblankFxState *)gHblankFxState;
    if (fx->unk1CC2 != 0)
    {
        fx->unk1E84 += 2;
        table = (struct HblankTable *)gHblankTablePtr;
        table->unk0 = ((gSineTable[(fx->unk1E84 / 2) & 0xFF] / 64) * 2 + (fx->unk1CC2 << 8)) >> 8;
        phase = fx->unk1E84;
        for (line = table->unk0; line < 0xA0; line++)
        {
            ((struct HblankFxState *)gHblankFxState)->unk1D44[line] = (gCosineTable[phase & 0xFF] / 64) >> 8;
            phase++;
        }
    }
}
/*
 * HBlank handler for the water scene: below the water line it DMAs the dark palette into BG
 * palette RAM and adds the line's wave offset to BG1's scroll. BG2 gets a flat scroll, or
 * (camera unk528 bit 0) its per-line scroll and blend from gHblankTablePtr. Like
 * irq_hblank_fx_blend without the letterbox bars.
 */
void irq_hblank_fx_bg(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        struct HblankFxState *fx = (struct HblankFxState *)gHblankFxState;

        if (fx->unk1CC2 != 0 && scanline >= ((struct HblankTable *)gHblankTablePtr)->unk0)
        {
            vu32 *dma = &REG_DMA0SAD;
            vu16 *hofs;

            dma[0] = (u32)fx->unk1CC4;
            dma[1] = BG_PLTT;
            dma[2] = 0x84000020; /* enable, 32-bit, 0x20 words: 64 colours */
            dma[2];
            hofs = &REG_BG1HOFS;
            *hofs = (fx->unk1CA4 >> 8) + fx->unk1D44[scanline];
        }
        if (((((struct HblankFxState *)gHblankFxState)->unk1CBC[0x528] ^ 1) & 1) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = ((struct HblankTable *)gHblankTablePtr)->lines[scanline].unk0;
            REG_BG2VOFS = ((struct HblankTable *)gHblankTablePtr)->lines[scanline].unk2;
            REG_BLDALPHA = ((struct HblankTable *)gHblankTablePtr)->lines[scanline].unk4;
        }
    }
}

/*
 * HBlank handler for the water scene with letterbox bars: below the water line it DMAs the dark
 * palette into BG palette RAM and adds the line's wave offset to BG1's scroll. The top and bottom
 * gHblankTablePtr->unk2 lines are blacked out (brightness decrease, full strength); in between, BG2
 * gets a flat scroll, or (camera unk528 bit 0) its per-line scroll and an alpha blend over the rest.
 */
void irq_hblank_fx_blend(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        struct HblankFxState *fx = (struct HblankFxState *)gHblankFxState;

        if (fx->unk1CC2 != 0 && scanline >= ((struct HblankTable *)gHblankTablePtr)->unk0)
        {
            vu32 *dma = &REG_DMA0SAD;
            vu16 *hofs;

            dma[0] = (u32)fx->unk1CC4;
            dma[1] = BG_PLTT;
            dma[2] = 0x84000020; /* enable, 32-bit, 0x20 words: 64 colours */
            dma[2];
            hofs = &REG_BG1HOFS;
            *hofs = (fx->unk1CA4 >> 8) + fx->unk1D44[scanline];
        }
        if (scanline <= (s16)((struct HblankTable *)gHblankTablePtr)->unk2)
        {
            REG_BLDCNT = 0xDF; /* everything, brightness decrease */
            REG_BLDY = 0x1F;
        }
        else if (scanline > 0xA0 - (s16)((struct HblankTable *)gHblankTablePtr)->unk2)
        {
            REG_BLDCNT = 0xDF;
            REG_BLDY = 0x1F;
        }
        else if (((((struct HblankFxState *)gHblankFxState)->unk1CBC[0x528] ^ 1) & 1) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = ((struct HblankTable *)gHblankTablePtr)->lines[scanline].unk0;
            REG_BG2VOFS = ((struct HblankTable *)gHblankTablePtr)->lines[scanline].unk2;
            REG_BLDALPHA = ((struct HblankTable *)gHblankTablePtr)->lines[scanline].unk4;
            REG_BLDCNT = 0x1F44; /* BG2 alpha-blended over BG0-3 and OBJ */
        }
    }
}

/*
 * Tests whether the boxes of two scene objects overlap. Each box is centred on the object's
 * position (x at unk04, y at unk08, 24.8 fixed point) and is unk28 wide and unk29 high. Returns 1
 * when they overlap, 0 when they are apart on either axis.
 */
u32 obj_overlap_box(struct ClassObj *a, struct ClassObj *b)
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
    dx = ((u32)((a->posX > b->posX) ? a->posX - b->posX
              : (a->posX < b->posX) ? b->posX - a->posX : 0) << 8) >> 16;
    topA = (a->posY >> 8) - halfHeightA;
    topB = (b->posY >> 8) - halfHeightB;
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

/* gSys + 0x888: bit 5 picks the palette bank of freshly loaded sprite records */
struct SysPalBank
{
    u8 filler0[0x888];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

/* the transition scene's score sprite group into *slot */
static inline void transition_score_create(void **slot)
{
    *slot = sprite_group4_init(heap_alloc2(0x20, 1, gHeapTagScor, 0));
}

/* creates the transition scene's child task (class gClassE430) into *slot */
static inline void transition_task_create(void **slot, void *scene)
{
    struct TaskObj *task = heap_alloc2(0x1C, 1, gHeapTagOtkd, 0);

    ((void (*)(void *, u8, const void *))task_insert)(task, 8, gHeapTagOtkd);
    task->cb18 = gClassE430;
    *slot = task;
    task->owner14 = scene;
}

/* creates the transition scene's class gClassE4c0 object into *slot */
static inline void transition_phaz_create(void **slot)
{
    struct TransitionStep *obj = heap_alloc2(8, 1, gHeapTagPhaz, 0);

    obj_reset_e920(obj);
    obj->klass04 = (void *)gClassE4c0;
    *slot = obj;
}

/* Sets up the transition scene task: clears its fields, creates its child task, sets the blend and
   display shadows, unpacks its tiles into VRAM, loads the palette with every channel doubled, keeps
   a shifted copy of the first 64 colours, creates its camera, score sprites, hblank line table and
   phase object, and fills the hblank lines. */
struct GameState *transition_scene_init(struct GameState *game, u8 kind, u8 *data)
{
    const u8 *src;
    void *buf;
    s32 i;
    s32 j;
    s32 k;
    s32 zero;

    task_insert((struct ListNode *)game, kind, data);
    ((struct HblankFxState *)game)->unk18 = gClassE420;
    obj_clear_tile_ptrs((struct TileObj *)((struct HblankFxState *)game)->unk1C[0]);
    obj_clear_tile_ptrs((struct TileObj *)((struct HblankFxState *)game)->unk1C[1]);
    obj_clear_tile_ptrs((struct TileObj *)((struct HblankFxState *)game)->unk1C[2]);
    ((struct HblankFxState *)game)->unk1EA2 = ((s32)(gGameMode << 27)) >> 27;
    zero = 0;
    ((struct HblankFxState *)game)->unk1E98 = gSceneLayerSetupTable[((struct HblankFxState *)game)->unk1EA2].unk1C;
    ((struct HblankFxState *)game)->unk1E9A = gSceneLayerSetupTable[((struct HblankFxState *)game)->unk1EA2].unk1C - 0x64;
    ((struct HblankFxState *)game)->unk1E9C = 0x12;
    ((struct HblankFxState *)game)->unk1E9E = 0x28A;
    ((struct HblankFxState *)game)->unk1CB2 = 0;
    ((struct HblankFxState *)game)->unk1CB3 = 0;
    ((struct HblankFxState *)game)->unk1CBC = (u8 *)zero;
    ((struct HblankFxState *)game)->unk1CC0 = zero;
    ((struct HblankFxState *)game)->unk1C98 = (void *)zero;
    ((struct HblankFxState *)game)->unk1C9C = zero;
    ((struct HblankFxState *)game)->unk1E88 = zero;
    ((struct HblankFxState *)game)->unk1E8C = zero;
    ((struct HblankFxState *)game)->unk1CB4 = zero;
    transition_task_create(&((struct HblankFxState *)game)->unk1EA4, game);
    gHblankFxState = (u8 *)game;

    {
        vu16 *p = &gBldCntShadow;
        *p = 0xDF;
        REG_BLDCNT = *p;
        p += 2;
        *p = 0x1F;
        *(vu16 *)0x04000054 = *p;
        *(vu16 *)0x04000000 = p[-0x2A] & 0xFBFF;
        p[-0x2A] |= 0x1B40;
    }
    /* BG0-BG3 control shadows */
    *(vu16 *)0x02000008 = 0x1E03;
    *(vu16 *)0x0200000A = 0x1400;
    *(vu16 *)0x0200000C = 0x5201;
    *(vu16 *)0x0200000E = 0x1102;

    src = gSceneBgGfxPack + 0x81F4;
    buf = heap_alloc(read_varlen_plus1((u8 *)src), 1, gHeapTagWork, 0);
    gRamDecompressRoutine(src, buf);
    cpu_fast_set(buf, (void *)0x06000000, 0x2000);
    if (buf != 0)
    {
        heap_free_a(buf);
    }
    /* the palette shadow at 0x02000080 */
    cpu_fast_set(gScenePaletteA, (void *)0x02000080, 0x80);
    *(u16 *)0x02000080 = zero;
    for (i = 0; i < 0x80; i++)
    {
        u16 *c = &((u16 *)0x02000080)[i];
        *c = palette_scale2(*c);
    }

    cpu_fast_set(gSceneTilemap, (void *)0x06009000, 0x400);
    gSys.bgPalDirty |= 0xFF;
    for (j = 0; j < 0x40; j++)
    {
        ((struct HblankFxState *)game)->unk1CC4[j] = palette_half(&gScenePaletteA[j]);
    }
    {
        u8 **cam = &((struct HblankFxState *)game)->unk1CBC;

        *cam = obj_init_ext_fields(heap_alloc2(0x540, 0, gHeapTagLigh, 0));
    }
    ((struct SysPalBank *)&gSys)->bit5 = 1;
    transition_score_create(&((struct HblankFxState *)game)->unk1CB8);
    gHblankTablePtr = heap_alloc_raw(1, 0x504, gHeapTagHbwk);
    transition_phaz_create(&((struct HblankFxState *)game)->unk1E94);
    for (k = 0; k < 0xA0; k++)
    {
        ((struct HblankTable *)gHblankTablePtr)->lines[k].unk0 = 0;
        ((struct HblankTable *)gHblankTablePtr)->lines[k].unk2 = 0x80;
        ((struct HblankTable *)gHblankTablePtr)->lines[k].unk4 = 0;
    }
    return game;
}

/* Tears down the transition scene (its destructor): stops music slot 0, turns the hblank
   interrupt and its handler off, frees the scene's objects, score sprites, child task, camera
   and hblank line table, resumes the task it paused (set_flags_2_3), frees its tile buffers
   and removes its own task. */
void transition_exit(struct HblankFxState *scene, u32 task)
{
    void *child;
    struct CamObj *cam;

    scene->unk18 = gClassE420;
    slot_reset(0);
    set_irq_callback(2, 0);
    REG_IME = 0;
    gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(IRQ_SLOT_HBLANK, 0);
    scene_free_objects((struct TransScene *)scene);
    child = scene->unk1CB8;
    if (child != 0)
    {
        obj_release_children_4(child, 3);
    }
    child = scene->unk1EA4;
    if (child != 0)
    {
        task_remove(child, 3);
    }
    cam = (struct CamObj *)scene->unk1CBC;
    if (cam != 0)
    {
        cam_free(cam, 3);
    }
    heap_free(gHblankTablePtr);
    gSys.bgPalDirty = 0xFFFF;
    ((struct ObjBit5 *)((u8 *)&gSys + 0x888))->bit5 = 0;
    set_flags_2_3((u8 *)scene->unk14);
    obj_run_callbacks();
    obj_free_tiles((struct TileObj *)scene->unk1C[2], 2);
    obj_free_tiles((struct TileObj *)scene->unk1C[1], 2);
    obj_free_tiles((struct TileObj *)scene->unk1C[0], 2);
    task_remove((struct ListNode *)scene, task);
}

struct CamChar
{
    u32 unk00;
    s32 x;
    s32 y;
};

struct ObjClassVt
{
    u8 filler0[0x30];
    s16 thisOffset30;
    u16 filler32;
    void (*fn34)(void *self, void *fn);
};

/* An object in the scene's pool: its class table sits at 0x30. */
struct PoolEntry
{
    u8 filler0[0x30];
    struct ClassVt *table;
};

struct TransScene
{
    u8 filler0[0x1C - 0x0];
    u8 tileBufs[3][2084]; /* tile buffer sets (effect/effect_scene.c TileObj) */
    s32 bg1OffsetX; /* BG1 offset added to the camera scroll, 24.8 fixed point */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG3 offset; BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;
    void *objects[256];
    struct TransChar *heroA; /* the lead character (LEAD_CHAR) */
    struct TransChar *heroB; /* the second character */
    s16 unk1CA0; /* speed passed to every object's update */
    u8 filler1CA2[0x1CA4 - 0x1CA2];
    s32 scrollX; /* BG1 scroll (camera), 24.8 fixed point */
    s32 scrollY;
    u8 filler1CAC[0x1CB0 - 0x1CAC];
    u16 unk1CB0;
    u8 filler1CB2[0x1CB4 - 0x1CB2];
    u16 flags;
    u8 filler1CB6[0x1CB8 - 0x1CB6];
    void *spriteObj1CB8; /* obj_update_sprites_e130 */
    struct CamObj *cam; /* the camera object (cam_start_wobble, cam_follow_target) */
    u8 filler1CC0[0x1CC2 - 0x1CC0];
    u16 unk1CC2;
    u8 filler1CC4[0x1E88 - 0x1CC4];
    void *banner; /* five-part banner (obj_release_children_5) */
    void *group9; /* nine more sprites (obj_release_children_9) */
    void *window; /* text window (window_destroy) */
    void *step; /* the transition step running now */
    u8 filler1E98[0x1E9C - 0x1E98];
    u16 unk1E9C;
    u16 jumpSpeed; /* upward speed a jumping object starts with */
    u8 filler1EA0[0x1EA2 - 0x1EA0];
    u8 level; /* index into gSceneLayerSetupTable */
    u8 filler1EA3;
};

extern const u8 gClassE7a0[];
extern const u8 gClassE7e0[];
extern u8 gObjLists[];
extern u32 gSpriteSortRoutine;
extern u32 gSpriteEmitRoutine;
extern u16 gBg0HOfsShadow;
extern u16 gBg0VOfsShadow;
extern u16 gBg1HOfsShadow;
extern u16 gBg3HOfsShadow;
extern u16 gBldCntShadow;
struct TileRing;
void obj_scroll_tile_ring(struct TileRing *obj, u32 x, u32 y);
extern const u8 gSlotTable[];
struct TileObj;
void obj_free_tile_bufs(struct TileObj *obj);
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
    DROP_STATE_IDLE,    /* inactive, nothing to do */
    DROP_STATE_WAIT,    /* hangs until the lead character comes near */
    DROP_STATE_FALL,    /* short wind-up, then falls under gravity */
    DROP_STATE_LANDED,  /* landing sprite shown for a moment */
    DROP_STATE_DONE     /* landed and settled */
};

struct KlassInit
{
    u8 filler0[0x10];
    s16 thisOffset10;
    u16 filler12;
    u32 (*fn14)(void *self, u32 a, u32 b, u32 c, u32 d);
};

struct KlassUpdate
{
    u8 filler0[0x18];
    s16 thisOffset18;
    u16 filler1A;
    void (*fn1C)(void *self, u32 arg);
};

void obj_setup_tiles(struct TileRing *ring, const void *packedMap, s32 mapW, s32 mapH, s32 x, s32 y, s32 unk810, s32 unk80C);
extern const u8 gHeapTagGroupA[];
extern const u8 gHeapTagGroupB[];
/* Starts a scene for its level: resets the scrolling and the layer state, spawns one object per
   record of the level's setup (up to 256; the list ends at a record whose first word is 0) and
   clears the rest, uploads the three background maps into their tile buffers, creates the banner
   and group objects, and clears the window. Levels above 3 clear the game-mode bit 5. */
void scene_init_objects(struct TransScene *scene)
{
    u8 *objRecord;
    void **groupSlot;
    s32 i;

    scene->bg1OffsetX = 0;
    scene->bg1OffsetY = 0;
    scene->bg3OffsetX = 0;
    scene->bg3OffsetY = 0;
    scene->unk1CA0 = scene->unk1E9C;
    scene->scrollX = 0;
    scene->scrollY = 0;
    scene->unk1CB0 = 0;
    scene->unk1CC2 = gSceneLayerSetupTable[scene->level].unk1B;

    objRecord = gSceneLayerSetupTable[scene->level].objs;
    for (i = 0; i < 0x100 && *(u32 *)objRecord != 0; i++)
    {
        scene->objects[i] = obj_spawn_by_kind(scene, objRecord);
        objRecord += 0x10;
    }
    for (; i < 0x100; i++)
        scene->objects[i] = 0;

    scene->heroA = scene->objects[0];
    scene->heroB = scene->objects[1];

    obj_setup_tiles((struct TileRing *)scene->tileBufs[0], gSceneLayerSetupTable[scene->level].tilesA,
                    (s16)(gSceneLayerSetupTable[scene->level].unk18 << 5), 0x20, 0, 0, 0x0600A000,
                    gSceneLayerSetupTable[scene->level].extraA);
    obj_setup_tiles((struct TileRing *)scene->tileBufs[1], gSceneLayerSetupTable[scene->level].tilesB,
                    (s16)(gSceneLayerSetupTable[scene->level].unk18 << 5), 0x20, 0, 0, 0x06008800,
                    gSceneLayerSetupTable[scene->level].extraB);
    obj_setup_tiles((struct TileRing *)scene->tileBufs[2], gSceneLayerSetupTable[scene->level].tilemap, 0x60, 0x20, 0, 0,
                    0x0600F000, 0);

    groupSlot = &scene->banner;
    *groupSlot = obj_create_group_e4a0(heap_alloc2(0x4C, 1, gHeapTagGroupA, 0));
    groupSlot = &scene->group9;
    *groupSlot = obj_create_group_e714(heap_alloc2(0x60, 1, gHeapTagGroupB, 0));
    scene->window = 0;

    if (scene->level > 3)
        ((struct GameModeFlags *)&gGameMode)->bit5 = 0;
}

/* A scene character (TransScene.heroA / heroB) as transition_scene_step drives it. */
struct StepChar
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 unk14;
    u8 filler16[0x24 - 0x16];
    u8 state;
    u8 filler25[0x30 - 0x25];
    struct StepVt *table;
    u8 filler34[0x36 - 0x34];
    u16 flags; /* bit 0: hurt */
};

/* One of the scene's pooled objects as transition_scene_step drives it. */
struct StepObj
{
    u8 filler0[4];
    s32 x;
    u8 filler08[0x25 - 0x08];
    u8 kind; /* the placement record's kind (obj_spawn_by_kind) */
    u8 unk26;
    u8 filler27[0x2E - 0x27];
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    struct StepVt *table;
    s16 unk34;
};

/* a position in 24.8 fixed point */
struct StepPos
{
    s32 x;
    s32 y;
};

/* gGameMode bit 6, read as a signed bit */
struct GameModeBit6
{
    s8 lo6 : 6;
    s8 bit6 : 1;
    s8 bit7 : 1;
};

/* Frees everything the transition scene owns: each pooled object through its class's
   destructor, then the banner, the nine-sprite group, the text window and the three tile
   buffer sets' tiles. */
void scene_free_objects(struct TransScene *scene)
{
    struct PoolEntry *obj;
    struct ClassVt *table;
    void **slot;
    s32 i;

    for (i = 0; i < 0x100; i++)
    {
        obj = scene->objects[i];
        if (obj != 0)
        {
            table = obj->table;
            table->fn0C((u8 *)obj + table->thisOffset, 3);
        }
        scene->objects[i] = 0;
    }

    slot = &scene->banner;
    if (*slot != 0)
    {
        obj_release_children_5(*slot, 3);
        *slot = 0;
    }
    slot = &scene->group9;
    if (*slot != 0)
    {
        obj_release_children_9(*slot, 3);
        *slot = 0;
    }
    slot = &scene->window;
    if (*slot != 0)
    {
        window_destroy(*slot, 3);
        *slot = 0;
    }
    obj_free_tile_bufs((struct TileObj *)scene->tileBufs[0]);
    obj_free_tile_bufs((struct TileObj *)scene->tileBufs[1]);
    obj_free_tile_bufs((struct TileObj *)scene->tileBufs[2]);
}

s32 transition_scene_step(struct TransScene *game)
{
    s32 result;
    struct StepPos cam;
    s32 pos[2];
    s32 i;
    s32 j;

    result = 0;
    cam = *(struct StepPos *)&game->scrollX;
    {
        s32 dx = ((struct StepChar *)game->heroA)->x - ((struct StepChar *)game->heroB)->x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                ((struct StepChar *)game->heroB)->unk14 += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                ((struct StepChar *)game->heroB)->unk14 -= mt19937_next() % 3;
        }
    }
    camera_follow_chars(game);
    {
        struct StepChar **hero = (struct StepChar **)&game->heroA;
        u32 mode;
        u32 follow;

        (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
        mode = game->flags;
        follow = 1;
        follow &= mode;
        if (follow)
        {
            cam_scroll_anim(game->cam, ((struct GameModeBit6 *)&gGameMode)->bit6);
            if (((*hero)->flags ^ 1) & 1)
            {
                s32 v = game->cam->unk508 >> 8;

                if (v > 10)
                    obj_set_sprite_kind((struct TransObj *)(*hero), 0);
                else if (v > 4)
                    obj_set_sprite_kind((struct TransObj *)(*hero), 4);
                else if (v > -5)
                    obj_set_sprite_kind((struct TransObj *)(*hero), 5);
                else
                    obj_set_sprite_kind((struct TransObj *)(*hero), 6);
            }
            *(struct StepPos *)pos = *(struct StepPos *)&((struct StepChar *)game->heroA)->x;
            pos[0] -= game->scrollX;
            pos[1] -= game->scrollY;
            cam_follow_target(game->cam, (struct Pair *)pos);
        }
        obj_update_y_limit((struct TransObj *)game->heroA, (struct TileObj *)game->tileBufs[0]);
    }
    {
        struct StepChar **hero = (struct StepChar **)&game->heroB;

        (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
        obj_update_y_limit((struct TransObj *)(*hero), (struct TileObj *)game->tileBufs[1]);
    }

    for (i = 2; i < 0x100; i++)
    {
        struct StepObj *obj = (struct StepObj *)game->objects[i];
        s32 visible;
        u8 *flags;

        if (obj == NULL)
            continue;
        if (obj->x >= game->scrollX - 0x2000 && obj->x <= game->scrollX + 0x11000)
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
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, &game->scrollX, 3);
            }
        }
        else
        {
            s32 on = obj->flags2E & 1;

            flags = &obj->flags2E;
            if (on)
            {
                *flags &= 0xFE;
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, &game->scrollX, 4);
            }
        }

        switch (obj->kind)
        {
        case 2:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            break;
        case 4:
            if (obj->unk26 == 1)
                obj->unk34 = (game->scrollX - cam.x) * 3;
            else
                obj->unk34 = (game->scrollX - cam.x) * 3 / 2;
            obj->table->update((u8 *)obj + obj->table->off10, 0, 0, &game->scrollX, 0);
            break;
        case 5:
            if (*flags & 1)
            {
                struct StepChar **hero = (struct StepChar **)&game->heroA;

                if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)(*hero)))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            }
            break;
        case 6:
            if (*flags & 1)
            {
                struct StepChar **hero = (struct StepChar **)&game->heroB;

                if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)(*hero)))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
            }
            break;
        case 7:
            if (*flags & 1)
            {
                struct StepChar *heroA;

                if (obj_overlap_box((struct ClassObj *)game->objects[i], (struct ClassObj *)game->heroA))
                {
                    heroA = (struct StepChar *)game->heroA;
                    heroA->table->update((u8 *)heroA + heroA->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
                }
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
                {
                    struct StepObj *dead = (struct StepObj *)game->objects[i];

                    if (dead != NULL)
                        dead->table->release((u8 *)dead + dead->table->off8, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case 9:
            if (cam_target_within_range(game->cam, (struct Pair *)(&obj->x), (struct Pair *)(&((struct StepChar *)game->heroA)->x)))
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 7);
            if (obj_overlap_box((struct ClassObj *)game->objects[i], (struct ClassObj *)game->heroA))
            {
                struct StepChar *heroA = (struct StepChar *)game->heroA;

                heroA->table->update((u8 *)heroA + heroA->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
            }
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            break;
        case 8:
        case 16:
            if (*flags & 1)
            {
                if (obj->unk26 == 1)
                {
                    if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0))
                    {
                        struct StepObj *dead = (struct StepObj *)game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                }
                else
                {
                    if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
                    {
                        struct StepObj *dead = (struct StepObj *)game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                }
            }
            break;
        case 11:
            if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
            {
                struct StepObj *dead = (struct StepObj *)game->objects[i];

                if (dead != NULL)
                    dead->table->release((u8 *)dead + dead->table->off8, 3);
                game->objects[i] = NULL;
                ((struct StepChar *)game->heroA)->state = 6;
                ((struct StepChar *)game->heroB)->state = 6;
                result = 2;
            }
            break;
        case 12:
            if (*flags & 1)
            {
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
                {
                    result = 1;
                    obj_set_child_flag20(*(void **)(gHblankFxState + 0x1CB8));
                }
            }
            break;
        case 13:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
            break;
        case 14:
            if (*flags & 1)
            {
                struct StepChar **hero = (struct StepChar **)&game->heroA;

                if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)(*hero)))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            }
            break;
        case 15:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            break;
        case 17:
        {
            u32 hit = obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)game->heroA);

            if (hit)
            {
                struct StepObj *dead;

                set_slot_value(0x51, -1);
                cam_start_scroll_to(game->cam, 0x10000);
                dead = (struct StepObj *)game->objects[i];
                if (dead != NULL)
                    dead->table->release((u8 *)dead + dead->table->off8, 3);
                game->objects[i] = NULL;
            }
            else
            {
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, hit);
            }
            break;
        }
        case 18:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
            break;
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct StepObj *o = (struct StepObj *)game->objects[j];

        if (o != NULL)
            o->table->idle((u8 *)o + o->table->off18, &game->scrollX);
    }
    obj_update_sprites_e130(game->spriteObj1CB8);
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
    /* the character slots are read as words, so they are read again after the scroll store */
    u32 *heroA = (u32 *)&scene->heroA;
    u32 *heroB;
    s32 *scrollX;
    u32 a;
    u32 b;
    s32 ax;
    s32 bx;
    s32 x;
    s32 y;
    s32 dx;

    a = *heroA;
    heroB = (u32 *)&scene->heroB;
    b = *heroB;
    ax = ((struct CamChar *)a)->x;
    bx = ((struct CamChar *)b)->x;
    dx = ax - bx;
    /* positions are 24.8 fixed point */
    scene->scrollX = bx + dx / 2 - 0x7800;
    scrollX = &scene->scrollX;
    scene->scrollY = (((struct CamChar *)*heroB)->y + ((struct CamChar *)*heroA)->y) / 2 - 0x8C00;

    x = *scrollX;
    if (x < 0)
    {
        *scrollX = 0;
    }
    else
    {
        s32 xPixels = x >> 8;
        s32 lastBlock = gSceneLayerSetupTable[scene->level].unk18 - 1;
        if (xPixels >= (lastBlock << 8))
        {
            *scrollX = lastBlock << 16;
        }
    }

    y = scene->scrollY;
    if (y < 0)
    {
        scene->scrollY = 0;
    }
    else if ((y >> 8) > 0x5F)
    {
        scene->scrollY = 0x6000;
    }
}

/*
 * Allocates and constructs the scene object a placement record asks for (its kind is
 * record[0xC]); each kind has its own size, heap tag and constructor. Returns the new
 * object, or NULL for an unknown kind (3, 10).
 */
void *obj_spawn_by_kind(void *game, u8 *record)
{
    struct ClassObj *obj;
    struct KlassInit *klass;
    const u8 *heapTag;

    switch (record[0xC])
    {
    case 0:
        heapTag = gHeapTagSpawnE8e0A;
        goto spawn_e8e0;
    case 1:
        heapTag = gHeapTagSpawnE8e0B;
    spawn_e8e0:
        obj = (struct ClassObj *)set_class_e8e0_ex(heap_alloc2(0x48, 1, heapTag, 0), (u32)record, 0);
        klass = (struct KlassInit *)obj->klass;
        klass->fn14((u8 *)obj + klass->thisOffset10, 0, 0, 0, 1);
        return obj;
    case 2:
        obj = (struct ClassObj *)obj_init_e8a0(heap_alloc2(0x44, 1, gHeapTagSpawnE8a0, 0), (u32)record, 0);
        return obj;
    case 4:
        obj = (struct ClassObj *)set_class_e820_ex(heap_alloc2(0x40, 1, gHeapTagSpawnE820, 0), (u32)record, 0);
        obj_finish_sprites((struct TransObj *)obj);
        return obj;
    case 5:
        obj = (struct ClassObj *)set_class_e7e0_ex(heap_alloc2(0x44, 1, gHeapTagSpawnE7e0, 0), record, 0);
        return obj;
    case 6:
        obj = (struct ClassObj *)set_class_e7a0_ex(heap_alloc2(0x44, 1, gHeapTagSpawnE7a0, 0), record, 0);
        return obj;
    case 7:
        obj = (struct ClassObj *)set_class_e760_ex(heap_alloc2(0x3C, 1, gSpawnTagKoum, 0), (u32)record, 0);
        return obj;
    case 9:
        obj = (struct ClassObj *)set_class_e720_ex(heap_alloc2(0x3C, 1, gSpawnTagKoub, 0), (u32)record, 0);
        return obj;
    case 8:
        obj = (struct ClassObj *)set_class_e6e0_ex(heap_alloc2(0x38, 1, gSpawnTagCoin, 0), (u32)record, 0);
        return obj;
    case 16:
        /* shares kind 8's heap tag */
        obj = (struct ClassObj *)set_class_e6a0_ex(heap_alloc2(0x38, 1, gSpawnTagCoin, 0), (u32)record, 0);
        return obj;
    case 11:
        obj = (struct ClassObj *)set_class_e660_ex(heap_alloc2(0x38, 1, gSpawnTagCgoa, 0), (u32)record, 0);
        return obj;
    case 12:
        obj = (struct ClassObj *)obj_init_e620(heap_alloc2(0x3C, 1, gSpawnTagJump, 0), (u32)record, 0);
        return obj;
    case 13:
        obj = (struct ClassObj *)set_class_e5e0_ex(heap_alloc2(0x38, 1, gSpawnTagJumb, 0), (u32)record, 0);
        return obj;
    case 14:
        obj = (struct ClassObj *)set_class_e5a0_ex(heap_alloc2(0x38, 1, gSpawnTagPuku, 0), (u32)record, 0);
        return obj;
    case 17:
        obj = (struct ClassObj *)set_class_e520_ex(heap_alloc2(0x40, 1, gSpawnTagDenc, 0), (u32)record, 0);
        return obj;
    case 15:
        obj = (struct ClassObj *)set_class_e560_ex(heap_alloc2(0x3C, 1, gSpawnTagLamp, 0), (u32)record, 0);
        return obj;
    case 18:
        obj = (struct ClassObj *)set_class_e4e0_ex(heap_alloc2(0x38, 1, gSpawnTagFlam, 0), (u32)record, 0);
        return obj;
    default:
        return NULL;
    }
}

/* Per-frame scroll update of the transition scene: runs the object list passes, refreshes the
   three tile rings from the camera scroll, and writes the BG0/BG1/BG3 scroll and BLDCNT shadows. */
void update_bg_scroll_shadows(void *node)
{
    struct TransScene *game = *(struct TransScene **)((u8 *)node + 0x14);
    struct Sys *sys;
    u32 *oamCurSlot;
    struct ListHeadX *list;
    u32 oamCur;
    vu16 *bg1Shadow;
    vu16 *bg3Shadow;
    s32 bg0ScrollX;
    s32 bg0ScrollY;

    update_obj_list();
    obj_list_pass_0a8c();
    sys = &gSys;
    oamCurSlot = (u32 *)&sys->oamCur;
    oamCur = *oamCurSlot;
    ((void (*)(u32, u32))gSpriteSortRoutine)(((struct ListHeadX *)gObjLists)->head3C,
        ((struct ListHeadX *)gObjLists)->head3C + 0xA14);
    list = (struct ListHeadX *)gObjLists;
    oamCur = ((u32 (*)(u32, u32))gSpriteEmitRoutine)(list->head3C, oamCur);
    *oamCurSlot = oamCur;

    obj_scroll_tile_ring((struct TileRing *)game->tileBufs[0], (game->bg1OffsetX + *(vs32 *)&game->scrollX) >> 8,
                         (game->bg1OffsetY + *(vs32 *)&game->scrollY) >> 8);
    obj_scroll_tile_ring((struct TileRing *)game->tileBufs[1], (game->bg3OffsetX + *(vs32 *)&game->scrollX) >> 8,
                         (game->bg3OffsetY + *(vs32 *)&game->scrollY) >> 8);
    obj_scroll_tile_ring((struct TileRing *)game->tileBufs[2], (game->bg3OffsetX + *(vs32 *)&game->scrollX) / 4 >> 8,
                         (game->bg3OffsetY + *(vs32 *)&game->scrollY) / 4 >> 8);

    bg1Shadow = &gBg1HOfsShadow;
    *bg1Shadow++ = (game->bg1OffsetX + *(vs32 *)&game->scrollX) >> 8;
    *bg1Shadow = (game->bg1OffsetY + *(vs32 *)&game->scrollY) >> 8;
    bg3Shadow = &gBg3HOfsShadow;
    *bg3Shadow++ = (game->bg3OffsetX + *(vs32 *)&game->scrollX) >> 8;
    *bg3Shadow = (game->bg3OffsetY + *(vs32 *)&game->scrollY) >> 8;
    bg0ScrollX = (game->bg3OffsetX + *(vs32 *)&game->scrollX) / 4 >> 8;
    gBg0HOfsShadow = bg0ScrollX;
    bg0ScrollY = (game->bg3OffsetY + *(vs32 *)&game->scrollY) / 4 >> 8;
    gBg0VOfsShadow = bg0ScrollY;
    gBldCntShadow = 0x1F44;
}

/* Runs one command on an object: 1 calls its class hook, 5 arms the timer and switches the
 * sprite kind, 12 drops it to state 2 after picking a random slot for kind-0 objects; any
 * other command is passed on to obj_step_by_state. */
u32 obj_command(struct ClassObj *obj, u32 view, u16 speed, u32 cmd_arg, u8 cmd)
{
    struct ObjClassVt *cls;
    u8 *arg;
    struct SpriteObj *sprite;
    const u8 *slotTable;
    u8 kind;
    s32 slotIndex;
    u32 random;
    int timerClear;

    switch (cmd)
    {
    case 1:
        cls = (struct ObjClassVt *)obj->klass;
        arg = (u8 *)obj + cls->thisOffset30;
        ((void (*)(void *))cls->fn34)(arg);
        break;
    case 2:
        break;
    case 5:
        timerClear = obj->timer ^ 1;
        if ((((long)((u16)timerClear)) & 1) != 0)
        {
            u16 flag = 1;
            obj->timer = obj->timer | flag;
            *(u16 *)&obj->angle = 0x96;
            obj_step_pos18(*(void **)(gHblankFxState + 0x1CB8), -3);
            sprite = obj_get_sprite((struct TransObj *)obj);
            kind = sprite->unk21;
            *((u8 *)obj + 0x42) = kind;
            if (obj->kind == 0)
                obj_set_sprite_kind((struct TransObj *)obj, 0x28);
            else
                obj_set_sprite_kind((struct TransObj *)obj, 0x29);
        }
        break;
    case 13:
        obj->state = 8;
        break;
    case 12:
        if (obj->kind == 0)
        {
            slotTable = gSlotTable;
            random = mt19937_next();
            slotIndex = rand_below(0x24, random);
            set_slot_value(slotTable[slotIndex], -1);
        }
        obj->vy = 0xFC18;
        obj->state = 2;
        break;
    default:
        return obj_step_by_state(obj, view, (s16)speed, cmd_arg);
    }
    return 0;
}

/* Steps a jumping object by its state: idle (0, 9), ready on the ground (2: the jump button sets
   timer bit 8, a press jumps and the sprite tilts to the slope under it), in the air (3: lands, wobbles
   the camera for kind 0 and either goes back to ready or slides (4) on a steep slope), slides until
   it leaves the screen (5), and settles on the floor (8). Then it runs the physics step, updates the
   child object and counts down the blink. Returns 0. */
u32 obj_step_by_state(struct ClassObj *obj, u32 view, s16 speed, u32 cmd_arg)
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
                obj->timer |= 0x100;
            else
                obj->timer &= ~0x100;
        }
        else if (obj->kind == 1)
        {
            if (gSys.keys[0].pressed & 2)
                obj->timer |= 0x100;
            else
                obj->timer &= ~0x100;
        }
        if (obj->timer & 0x100)
        {
            set_slot_value(0x2F, -1);
            obj->vy = -((struct TransScene *)gHblankFxState)->jumpSpeed;
            obj->state = 3;
        }
        else if (obj->posY >= obj->floorY)
        {
            if (obj->kind == 0)
                angle = -view_angle((struct TileObj *)view, obj->posX - 0x800, obj->posX + 0x800);
            else if (obj->kind == 1)
                angle = -view_angle((struct TileObj *)view, obj->posX - 0x400, obj->posX + 0x400);
            obj_get_sprite((struct TransObj *)obj)->unk0C = angle << 8;
        }
        break;
    case 3:
        if (obj->posY >= obj->floorY)
        {
            s32 slope;

            obj->timer &= ~0x100;
            if (obj->kind == 0)
                cam_start_wobble(((struct TransScene *)gHblankFxState)->cam, (s16)obj->vy);
            slope = view_angle((struct TileObj *)view, obj->posX - 0x800, obj->posX + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
            {
                obj->state = 2;
            }
            else
            {
                obj->unk14 = 0;
                obj->state = 4;
            }
        }
        break;
    case 4:
        if ((obj->posY >> 8) > 0xFF)
        {
            obj->state = 5;
            obj->vy = 0;
        }
        obj->unk14 = 0;
        obj->unk1C = 0;
        obj->unk20 = 0;
        obj_get_sprite((struct TransObj *)obj)->unk0C = (*(struct SpriteObj **)obj)->unk0C - 0x100;
        break;
    case 5:
        obj->state = 6;
        break;
    case 8:
    {
        s32 floor;

        obj_get_sprite((struct TransObj *)obj)->unk0C = 0;
        obj->unk14 = 0;
        floor = obj->floorY;
        if (obj->posY > floor)
        {
            obj->posY = floor;
            obj->vy = 0;
        }
        break;
    }
    }
    obj_apply_092c((struct TransObj *)obj, view, speed);
    if (obj_get_sprite((struct TransObj *)obj) != (struct SpriteObj *)0 && (obj->timer & 1))
    {
        if (obj->childA != 0)
        {
            struct KlassInit *klass = (struct KlassInit *)((struct PoolEntry *)obj->childA)->table;

            if (klass->fn14((u8 *)obj->childA + klass->thisOffset10, view, speed, cmd_arg, 0) != 0)
            {
                if (obj->childA != 0)
                {
                    struct ClassVt *table = ((struct PoolEntry *)obj->childA)->table;

                    table->fn0C((u8 *)obj->childA + table->thisOffset, 3);
                }
                obj->childA = 0;
            }
            else
            {
                struct KlassUpdate *update = (struct KlassUpdate *)((struct PoolEntry *)obj->childA)->table;

                update->fn1C((u8 *)obj->childA + update->thisOffset18, cmd_arg);
            }
        }
        if ((s16)--*(u16 *)&obj->angle < 0)
        {
            obj->timer &= ~1;
            ((struct Bits12 *)obj_get_sprite((struct TransObj *)obj))->unk12 = 0;
        }
        else if ((s16)*(u16 *)&obj->angle <= 0x81)
        {
            obj_set_sprite_kind((struct TransObj *)obj, *((u8 *)obj + 0x42));
            if (*(u16 *)&obj->angle & 8)
                ((struct Bits12 *)obj_get_sprite((struct TransObj *)obj))->unk12 = 0;
            else
                ((struct Bits12 *)obj_get_sprite((struct TransObj *)obj))->unk12 = 1;
        }
    }
    return 0;
}

/* Constructor of the dropping object (scene object kind 5, class E7e0, commands in obj_cmd_follow_a):
 * sets it up from its placement record, idle, and gives it two hidden child sprites: the hanging
 * marker (record 0x1C, counter byte2C, on the object's layer byte2D - 1) and the landing sprite
 * (record 0x1B). Returns obj. */
struct ClassObj *set_class_e7e0_ex(struct ClassObj *obj, void *record, u16 classIdx)
{
    u32 flags;

    obj_init_from_record((struct TransObj *)obj, record);
    obj->klass = gClassE7e0;
    obj->classIdx = classIdx;
    obj->state = DROP_STATE_IDLE;
    obj->timer = 0;
    obj->angle = 0;
    obj->childB = 0;
    obj->childA = 0;
    obj_create_sprite((struct TransObj *)obj, 0);

    obj->childA = (struct SpriteObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->childA, 0x1C, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->childA);
    obj->childA->unk12 |= 0x20; /* hidden until armed */
    obj->childA->unkE = obj->byte2C;
    ((struct Attr1F *)&obj->childA->flags1F)->f0 = obj->byte2D - 1;
    ((struct Attr1F *)&obj->childA->flags1F)->f2 = obj->byte2D - 1;
    ((struct Attr1F *)&obj->childA->flags1F)->f4 = obj->byte2D - 1;
    ((struct Attr1F *)&obj->childA->flags1F)->f6 = obj->byte2D - 1;

    obj->childB = (struct SpriteObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->childB, 0x1B, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->childB);
    flags = obj->childB->unk12;
    obj->childB->unk12 = flags | 0x20; /* hidden until it lands */
    return obj;
}

/* Command handler of the dropping object (class E7e0): command 3 arms it, 4 disarms it, and any
 * other command except 1 and 2 updates it. Once armed it hangs until the lead character is within
 * 0x82 pixels, then falls under gravity; on hitting the ground it plays sound 0x44, shakes the
 * camera and shows its landing sprite for 20 frames. Always returns 0. */
u32 obj_cmd_follow_a(struct ClassObj *obj, u32 ground, u16 gravity, u32 cmd_arg, u8 cmd)
{
    struct ObjClassVt *klass;
    struct SpriteObj *sprite;
    u8 *layer;
    s32 dist_to_lead;
    s32 fall_accel;

    switch (cmd)
    {
    case 3:
        klass = (struct ObjClassVt *)obj->klass;
        ((void (*)(void *))klass->fn34)((u8 *)obj + klass->thisOffset30);
        ((struct Bits12 *)obj->childA)->unk12 = 0; /* show the hanging marker */
        obj->state = DROP_STATE_WAIT;
        break;
    case 4:
        obj_release_sprite((struct TransObj *)obj);
        obj->state = DROP_STATE_IDLE;
        break;
    case 1:
    case 2:
        break;
    default:
        /* obj->angle holds the ground height under the object here (24.8 fixed point) */
        obj->angle = (view_coord((struct TileObj *)ground, obj->posX) << 8);
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_WAIT:
            dist_to_lead = obj->posX - ((struct CamChar *)*(u32 *)(gHblankFxState + 0x1C98))->x;
            if (dist_to_lead <= 0x81FF)
            {
                obj->timer = 0xF;
                obj_set_sprite_kind((struct TransObj *)obj, 0x19);
                obj->state = DROP_STATE_FALL;
                break;
            }
            ((struct Bits12 *)obj->childA)->unk12 = 0;
            obj->childA->unkE = 10;
            ((struct Attr1F *)&obj->childA->flags1F)->f0 = ((struct Attr1F *)&obj_get_sprite((struct TransObj *)obj)->flags1F)->f0 - 1;
            break;
        case DROP_STATE_FALL:
            obj->timer--;
            if ((s16)obj->timer > 0)
                break;
            obj_set_sprite_kind((struct TransObj *)obj, 0x1A);
            obj->unk14 += obj->unk1C;
            fall_accel = (s16)gravity;
            obj->vy += fall_accel + obj->unk20;
            obj->posX += (s16)obj->unk14;
            obj->posY += (s16)obj->vy;
            if (obj->posY > (s32)obj->angle)
            {
                /* landed: hide the marker, play the thud, show the landing sprite */
                ((struct Bits12 *)obj->childA)->unk12 = 1;
                set_slot_value(0x44, -1);
                sprite = obj_get_sprite((struct TransObj *)obj);
                layer = &obj->byte2D;
                ((struct Attr1F *)&sprite->flags1F)->f0 = *layer - 1;
                ((struct Attr1F *)&obj_get_sprite((struct TransObj *)obj)->flags1F)->f2 = *layer - 1;
                ((struct Attr1F *)&obj_get_sprite((struct TransObj *)obj)->flags1F)->f4 = *layer - 1;
                ((struct Bits12 *)obj->childB)->unk12 = 0;
                cam_start_wobble(*(void **)(gHblankFxState + 0x1CBC), (s16)obj->vy);
                obj->timer = 0x14;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            obj->timer--;
            if ((s16)obj->timer > 0)
                break;
            ((struct Bits12 *)obj->childB)->unk12 = 1;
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
struct ClassObj *set_class_e7a0_ex(struct ClassObj *obj, void *record, u16 classIdx)
{
    obj_init_from_record((struct TransObj *)obj, record);
    obj->klass = gClassE7a0;
    obj->classIdx = classIdx;
    obj->state = 0;
    obj->timer = 0;
    obj->childB = 0;
    obj->childA = 0;
    obj_finish_sprites_c0((struct TransObj *)obj);

    obj->childA = (struct SpriteObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->childA, 0x20, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->childA);
    obj->childA->unkE = 0;
    ((struct Attr1F *)&obj->childA->flags1F)->f0 = 2;
    ((struct Attr1F *)&obj->childA->flags1F)->f2 = 2;
    ((struct Attr1F *)&obj->childA->flags1F)->f4 = 2;
    obj->childA->unk12 |= 0x20; /* hidden */

    obj->childB = (struct SpriteObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->childB, 0x1B, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->childB);
    {
        u32 flags = obj->childB->unk12;
        obj->childB->unk12 = flags | 0x20; /* hidden */
    }
    return obj;
}

struct MotionClass
{
    u8 filler0[0x10];
    struct VtSlot slot10;
    u8 filler18[0x30 - 0x18];
    struct VtSlot slot30;
    struct VtSlot slot38;
};

extern const u8 gClassE8a0[];
extern const u8 gClassE620[];

struct SprChild
{
    u16 unk0;
    u16 unk2;
};

/* A 3-digit counter on screen (the game's score display, heap tag "Scor"). */
struct SpriteGroup
{
    struct SprChild *digit[3]; /* hundreds, tens and ones digit sprites, at x 0xD8 + 8 * i, y 0x10 */
    struct SprChild *childC; /* marker sprite (record 0x26), parked at SPRITE_OFFSCREEN when unused */
    s32 unk10;               /* marker's base x, 8.8 fixed point */
    s32 unk14;               /* marker's y, 8.8 fixed point */
    u16 unk18;               /* the value shown */
    u8 unk1A;                /* enum ScoreEffect */
    u8 unk1B;                /* frames left of the effect */
    u8 unk1C;                /* SCORE_SHAKE: 0 or 4, the digits move by it - 2 each frame */
    u8 unk1D;                /* SCORE_SWING: the marker's cosine phase */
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

struct InitObj
{
    struct ChildSprite *sprite;
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 velX;
    u8 filler16[2];
    u16 velY;
    u8 filler1A[0x20 - 0x1A];
    u16 fallAccel;
    u8 filler22[0x24 - 0x22];
    u8 unk24;
    u8 filler25[0x2C - 0x25];
    u8 unk2C;
    u8 unk2D;
    u8 filler2E[0x30 - 0x2E];
    struct MotionClass *cls30;
    s32 unk34;
    struct ChildSprite *child38;
    u16 unk3C;
    u16 unk3E;
    u8 unk40;
    u8 unk41;
};

struct ChildSprite
{
    u16 unk0;
    u16 unk2;
    u16 unk4; /* scale, 0x100 = full size */
    u16 unk6;
    u8 filler8[0xE - 8];
    u16 unkE;
    u8 filler10;
    u8 unk11;
    u8 unk12;
    u8 filler13[0x1F - 0x13];
    u8 g0 : 2;
    u8 g2 : 2;
    u8 g4 : 2;
    u8 g6 : 2;
    u8 filler20[0x21 - 0x20];
    u8 unk21;
};

struct E620Obj
{
    u8 filler0[0x30];
    struct MotionClass *cls30;
    struct ChildSprite *child34;
    u16 unk38;
};

enum HomingState
{
    HOMING_GONE,
    HOMING_CHASE,
    HOMING_WAIT,
    HOMING_KNOCKED,
};

/* the character it chases */
#define HOMING_TARGET (*(struct HomingObj **)(gHblankFxState + 0x1C98))

/* the scene's lead character, as a MotionObj (obj_cmd_fly) */
#define LEAD_CHAR (*(struct MotionObj **)(gHblankFxState + 0x1C98))

/* the game's level: gGameMode & 0x1F, an index into gSceneLayerSetupTable */
#define GAME_LEVEL (*(u8 *)(gHblankFxState + 0x1EA2))


/* An object that drops when hero B comes near and lands on the ground (obj_cmd_follow_b).
   Positions are 24.8 fixed point; the u16 speeds are read as s16. */
struct FallObj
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
    u8 state; /* enum FallState */
    u8 filler25[0x30 - 0x25];
    struct MotionClass *cls30;
    u8 filler34[0x36 - 0x34];
    u16 timer;
    s32 groundY;               /* ground height under x, refreshed every frame */
    struct SprBits12 *marker;  /* shown while it hangs */
    struct SprBits12 *landing; /* shown once it has landed */
};

enum FallState
{
    FALL_IDLE,
    FALL_ARMED,   /* waits for hero B to come within 0x82 px */
    FALL_SHAKING, /* shakes for 15 frames, then falls */
    FALL_LANDED,  /* landed: 20 frames before it settles */
    FALL_DONE,
};

/* the scene's second character, as a MotionObj */
#define SECOND_CHAR (*(struct MotionObj **)(gHblankFxState + 0x1C9C))

/* the camera that cam_target_within_range checks the lead character against */
#define GAME_CAM1 (*(void **)(gHblankFxState + 0x1CBC))

// Drives a FallObj by its mode: 3 arms it, 4 releases its sprite. In the default mode it tracks the
// ground under it and runs the fall: armed until hero B comes near, then it shakes 15 frames, falls
// under gravity, lands and settles after 20 frames.
u32 obj_cmd_follow_b(struct FallObj *obj, struct TileObj *groundCoord, u16 gravity, u32 unused, u8 mode)
{
    struct MotionClass *motion;
    s32 timer;
    s32 distX;
    s32 groundY;
    s32 accel;

    switch (mode)
    {
    case 1:
    case 2:
        break;
    case 3:
        motion = obj->cls30;
        motion->slot30.fn((u8 *)obj + motion->slot30.offset);
        obj->state = FALL_ARMED;
        break;
    case 4:
        obj_release_sprite((struct TransObj *)obj);
        obj->state = FALL_IDLE;
        break;
    default:
        groundY = view_coord(groundCoord, obj->x);
        obj->groundY = (s32)((u32)groundY << 16) >> 8;
        switch (obj->state)
        {
        case FALL_IDLE:
        case FALL_DONE:
            break;
        case FALL_ARMED:
            distX = obj->x - SECOND_CHAR->x;
            if (distX <= 0x81FF)
            {
                obj->timer = 15;
                obj_set_sprite_kind((struct TransObj *)obj, 0x19);
                obj->state = FALL_SHAKING;
            }
            else
            {
                obj->marker->bit5 = 0;
            }
            break;
        case FALL_SHAKING:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
                break;
            obj_set_sprite_kind((struct TransObj *)obj, 0x1A);
            obj->vx += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->vy += accel;
            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            if (obj->y > obj->groundY)
            {
                obj->marker->bit5 = 1;
                set_slot_value(0x44, -1);
                obj->landing->bit5 = 0;
                obj->timer = 20;
                obj->state = FALL_LANDED;
            }
            break;
        case FALL_LANDED:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
                break;
            obj->landing->bit5 = 1;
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
    APPROACH_FALL,   /* drops with gravity until its gone flag (unk2E bit 0) clears */
    APPROACH_BOB,    /* bobs in place until the lead character comes near */
    APPROACH_CHASE,  /* walks at the lead character, falls to the ground, then bounces */
    APPROACH_BOUNCE, /* lands and bounces on the ground */
    APPROACH_GONE,
};

/* An object that bobs in place until the lead character comes near, then walks at it and
   jumps (obj_cmd_approach_char). Positions are 24.8 fixed point, the u16 speeds are read as s16. */
struct ApproachObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 vx;
    u8 filler16[2];
    u16 vy;
    u8 filler1A[2];
    u16 accelX;
    u8 filler1E[2];
    u16 accelY;    /* added to the frame's gravity */
    u8 filler22[2];
    u8 state;
    u8 filler25;
    u8 unk26;      /* 1: starts once the character is less than 180 px left of it, else once it is 40 px past it */
    u8 filler27[0x2E - 0x27];
    u8 unk2E;      /* bit 0 clear: gone */
    u8 filler2F;
    struct MotionClass *cls30;
    u8 filler34[4];
    u16 bobPhase;  /* index into gCosineTable for the up-and-down bob */
};


/* Approaching object: bobs in place until the lead character comes near, then walks at it and jumps, lands and
 * bounces, and finally goes away. Mode 3 starts it and mode 4 releases its sprite. Returns 1 once it is gone. */
u32 obj_cmd_approach_char(struct ApproachObj *obj, struct TileObj *ground, u16 gravity, u32 arg3, u8 mode)
{
    struct MotionClass *cls;

    switch (mode)
    {
    case 3:
        cls = obj->cls30;
        cls->slot30.fn((u8 *)obj + cls->slot30.offset);
        obj->state = APPROACH_BOB;
        break;
    case 4:
        obj_release_sprite((struct TransObj *)obj);
        obj->y = -0xA0;
        obj->state = APPROACH_GONE;
        break;
    default:
        if (obj->state == APPROACH_IDLE)
            break;
        if (obj->state == APPROACH_BOB)
        {
            obj->bobPhase += 4;
            ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
            if (obj->unk26 == 1)
            {
                if (obj->x - LEAD_CHAR->x > 0xB3FF)
                    break;
            }
            else
            {
                if (obj->x - LEAD_CHAR->x >= -0x2800)
                    break;
            }
            obj_init_state3((struct TransObj *)obj, (s16)gravity);
        }
        else if (obj->state == APPROACH_FALL)
        {
            s32 y;
            s32 fall;

            obj->bobPhase += 4;
            y = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            obj->vx += obj->accelX;
            fall = (s16)gravity + obj->accelY;
            obj->vy = obj->vy + fall;
            obj->x += (s16)obj->vx;
            obj->y = y + (s16)obj->vy;
            if ((obj->unk2E & 1) == 0)
            {
                obj->x = 0;
                obj->state = APPROACH_GONE;
            }
        }
        else if (obj->state == APPROACH_CHASE)
        {
            if (cam_target_within_range(GAME_CAM1, (struct Pair *)(&obj->x), (struct Pair *)(&LEAD_CHAR->x)) != 0)
            {
                obj_set_dir_to_char_a((struct TransObj *)obj);
            }
            else
            {
                s32 fall;

                if (obj_get_sprite((struct TransObj *)obj) != (struct SpriteObj *)0)
                {
                    obj_set_sprite_kind((struct TransObj *)obj, 0x16);
                    if (obj->x > LEAD_CHAR->x)
                        ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 0;
                    else
                        ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 1;
                }
                ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
                obj->vx += obj->accelX;
                fall = (s16)gravity + obj->accelY;
                obj->vy = obj->vy + fall;
                obj->x += (s16)obj->vx;
                obj->y += (s16)obj->vy;
                if (obj->y >= ((s32)(view_coord(ground, obj->x) << 16) >> 8) - 0x1000)
                {
                    if (obj->x > LEAD_CHAR->x)
                        obj->vx = 0xFE70;
                    else
                        obj->vx = 400;
                    obj->vy = 0;
                    obj->state = APPROACH_BOUNCE;
                }
            }
            obj->bobPhase += 4;
            obj->y += (gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1;
        }
        else if (obj->state == APPROACH_BOUNCE)
        {
            if (cam_target_within_range(GAME_CAM1, (struct Pair *)(&obj->x), (struct Pair *)(&LEAD_CHAR->x)) != 0)
            {
                obj_set_dir_to_char_a((struct TransObj *)obj);
            }
            else
            {
                s32 y;
                s32 fall;

                obj->bobPhase += 6;
                y = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
                obj->vx += obj->accelX;
                fall = (s16)gravity + obj->accelY;
                obj->vy = obj->vy + fall;
                obj->x += (s16)obj->vx;
                obj->y = y + (s16)obj->vy;
                if ((obj->unk2E & 1) == 0)
                {
                    obj->x = 0;
                    obj->state = APPROACH_GONE;
                }
            }
        }
        else if (obj->state == APPROACH_GONE)
        {
            obj->y = -100;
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
u32 obj_cmd_seek_char(struct HomingObj *obj, u32 unused1, u16 gravity, s32 *view, u8 mode)
{
    struct MotionClass *cls;
    s32 y;
    s32 angle;
    s32 fall;

    switch (mode)
    {
    case 3:
        cls = (struct MotionClass *)obj->klass;
        cls->slot30.fn((u8 *)obj + cls->slot30.offset);
        break;
    case 4:
        break;
    case 7:
        if (obj->state == HOMING_WAIT)
            break;
        if (obj->state == HOMING_KNOCKED)
            break;
        /* 2 px a frame away from the character */
        if (obj->x > HOMING_TARGET->x)
            obj->vx = 0x200;
        else
            obj->vx = 0xFE00;
        obj->heading = 0;
        obj->vy = 0;
        if (obj_get_sprite((struct TransObj *)obj) != (struct SpriteObj *)0)
        {
            obj_set_sprite_kind((struct TransObj *)obj, 0x16);
            ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
        }
        obj->state = HOMING_KNOCKED;
        break;
    default:
        switch (obj->state)
        {
        case HOMING_GONE:
            break;
        case HOMING_WAIT:
            if (obj->waitBehind == 0)
            {
                if (obj->x - HOMING_TARGET->x < -0x3200)
                {
                    obj->heading = 0x4000;
                    obj_set_sprite_kind((struct TransObj *)obj, 0x16);
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->bobPhase += 4;
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
                }
            }
            else
            {
                if (obj->x - HOMING_TARGET->x < 0x6400)
                {
                    obj->heading = 0x4000;
                    obj_set_sprite_kind((struct TransObj *)obj, 0x16);
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->bobPhase += 4;
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
                }
            }
            break;
        case HOMING_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            obj->bobPhase += 2;
            bobY = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            obj->y = bobY;
            /* turn towards a point 32 px below the character, both angles wrapped to -127..127 */
            dx = HOMING_TARGET->x - obj->x;
            bobY += 0x2000;
            angle = atan2_angle(dx, HOMING_TARGET->y - bobY);
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            angle = ((s16)obj->heading >> 8) - angle;
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            if (angle < 0)
                obj->heading += 0x96;
            else
                obj->heading -= 0x96;
            obj->vx = gCosineTable[obj->heading >> 8] / 64;
            obj->vy = gSineTable[obj->heading >> 8] / 64;
            /* face the character */
            if (obj->x - HOMING_TARGET->x > 0)
                ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 0;
            else
                ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 1;
            break;
        }
        case HOMING_KNOCKED:
            obj->vx = obj->vx + obj->heading;
            fall = (s16)gravity;
            fall += obj->extraGravity;
            obj->vy = obj->vy + fall;
            obj->x += (s16)obj->vx;
            y = obj->y + (s16)obj->vy;
            obj->y = y;
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->x - *view < -0x10000 || obj->x - *view > 0x12C00)
            {
                obj->x = 0;
                obj->state = HOMING_GONE;
                return 1;
            }
            obj->bobPhase += 4;
            obj->y = y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            break;
        }
        break;
    }
    return 0;
}


struct PickupHero
{
    u8 filler0[4];
    s32 x;
    u8 filler08[0xC];
    u16 velX;
};

#define PICKUP_HERO_A (*(struct PickupHero **)(gHblankFxState + 0x1C98))
#define PICKUP_HERO_B (*(struct PickupHero **)(gHblankFxState + 0x1C9C))
// The counter a collected pickup adds one to (obj_step_pos18).
#define PICKUP_COUNTER (*(void **)(gHblankFxState + 0x1CB8))

/* An object that waits for both heroes to get past it (obj_cmd_follow). */
struct FollowObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x24 - 0x0C];
    u8 state; /* FOLLOW_* */
    u8 filler25[0x30 - 0x25];
    struct MotionClass *cls30;
    struct SprBits12 *marker;
    u16 passed; /* heroes past it this frame */
};

enum
{
    FOLLOW_IDLE = 0,
    FOLLOW_WATCH = 1,   /* sends message 0xD to each hero past it and on the ground */
    FOLLOW_WAIT = 2,    /* both are past it: done once both heroes are in state 8 */
    FOLLOW_TRIGGERED = 3,
};

// Messages a pickup's behavior gets besides the per-frame update.
enum
{
    PICKUP_MSG_START = 3,
    PICKUP_MSG_FREE = 4,
    PICKUP_MSG_JUMP_TO_HERO_A = 6, // jump so it comes down where hero A will be in 90 frames
    PICKUP_MSG_JUMP_AWAY = 0x12,   // jump and fall out of the screen
};

enum
{
    PICKUP_IDLE = 0,
    PICKUP_COLLECTED = 1, // pops up out of the hero that took it
    PICKUP_WAITING = 2,   // lies on the ground until its hero touches it
    PICKUP_LANDING = 3,   // falls until it reaches the ground
    PICKUP_LEAVING = 4,   // falls out of the screen
};

// Sound a pickup plays when it is collected.
#define SE_PICKUP 0x30
// Upward speed (-0x190 in velY's 8.8 fixed point) a pickup jumps with.
#define PICKUP_JUMP_SPEED 0xFE70

/* Behavior of a pickup whose sprite already exists (obj_cmd_move_spawn without the sprite
   creation) that one hero collects (collector 0: hero A, 1: hero B): it falls to the ground and
   waits there; touched by its hero it plays SE_PICKUP, adds one to PICKUP_COUNTER and pops up out
   of the hero until the top of its jump (returns 1, it is done). `gravity` is the frame's fall
   speed step, `ctx` gives the ground height (view_coord). */
u32 obj_cmd_motion(struct Pickup *obj, struct TileObj *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case PICKUP_MSG_START:
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        *((u8 *)obj_get_sprite((struct TransObj *)obj) + 0x20) = 8;
        obj->state = PICKUP_WAITING;
        return 0;
    case PICKUP_MSG_FREE:
        obj_release_sprite((struct TransObj *)obj);
        return 0;
    case PICKUP_MSG_JUMP_AWAY:
        obj->velY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return 0;
    case PICKUP_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return 0;
        obj->velX = (PICKUP_HERO_A->x + (s16)PICKUP_HERO_A->velX * 90 - obj->x) / 90;
        obj->velY = PICKUP_JUMP_SPEED;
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

        obj->velX = obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += (s16)obj->velX;
        obj->y += (s16)obj->velY;
        // Done at the top of the jump (velY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0)
        {
            obj->state = PICKUP_IDLE;
            return 1;
        }
        return 0;
    }
    case PICKUP_WAITING:
        if (obj->collector == 0)
        {
            if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)PICKUP_HERO_A) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(PICKUP_COUNTER, 1);
            obj->velY = PICKUP_JUMP_SPEED;
            obj->velX = PICKUP_HERO_A->velX;
            obj->x = PICKUP_HERO_A->x;
            ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->unkE = 0x13;
            obj_set_sprite_kind((struct TransObj *)obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        else if (obj->collector == 1)
        {
            if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)PICKUP_HERO_B) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(PICKUP_COUNTER, 1);
            obj->velY = PICKUP_JUMP_SPEED;
            obj->velX = PICKUP_HERO_B->velX;
            obj->x = PICKUP_HERO_B->x;
            ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->unkE = 0x1D;
            obj_set_sprite_kind((struct TransObj *)obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        return 0;
    case PICKUP_LEAVING:
    {
        s32 fall;

        obj->velX = obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += (s16)obj->velX;
        obj->y += (s16)obj->velY;
        // Gone once it has fallen below the screen.
        if (obj->y > 0x10000)
            return 1;
        return 0;
    }
    case PICKUP_LANDING:
    {
        s32 fall;

        obj->velX = obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += (s16)obj->velX;
        obj->y += (s16)obj->velY;
        // Lands on the ground height under it (whole pixels, to 8.8 fixed point).
        if (obj->y > (s32)(view_coord(ctx, obj->x) << 16) >> 8)
        {
            obj->y = (s32)(view_coord(ctx, obj->x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return 0;
    }
    }
    return 0;
}

/* Behavior of a pickup with a sprite of its own (made on PICKUP_MSG_START, freed on PICKUP_MSG_FREE)
   that one hero collects (collector 0: hero A, 1: hero B): it falls to the ground and waits there;
   touched by its hero it plays SE_PICKUP, adds one to PICKUP_COUNTER and pops up out of the hero
   until the top of its jump (returns 1, it is done). `gravity` is the frame's fall speed step,
   `ctx` gives the ground height (view_coord). */
u32 obj_cmd_move_spawn(struct Pickup *obj, struct TileObj *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case PICKUP_MSG_START:
        obj_create_sprite((struct TransObj *)obj, 0);
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        *((u8 *)obj_get_sprite((struct TransObj *)obj) + 0x20) = 8;
        obj->state = PICKUP_WAITING;
        return 0;
    case PICKUP_MSG_FREE:
        obj_release_sprite((struct TransObj *)obj);
        return 0;
    case PICKUP_MSG_JUMP_AWAY:
        obj->velY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return 0;
    case PICKUP_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return 0;
        obj->velX = (PICKUP_HERO_A->x + (s16)PICKUP_HERO_A->velX * 90 - obj->x) / 90;
        obj->velY = PICKUP_JUMP_SPEED;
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

        obj->velX = obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += (s16)obj->velX;
        obj->y += (s16)obj->velY;
        // Done at the top of the jump (velY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0)
        {
            obj->state = PICKUP_IDLE;
            return 1;
        }
        return 0;
    }
    case PICKUP_WAITING:
        if (obj->collector == 0)
        {
            if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)PICKUP_HERO_A) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(PICKUP_COUNTER, 1);
            obj->velY = PICKUP_JUMP_SPEED;
            obj->velX = PICKUP_HERO_A->velX;
            obj->x = PICKUP_HERO_A->x;
            ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->unkE = 0x13;
            obj_set_sprite_kind((struct TransObj *)obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        else if (obj->collector == 1)
        {
            if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)PICKUP_HERO_B) == 0)
                return 0;
            set_slot_value(SE_PICKUP, -1);
            obj_step_pos18(PICKUP_COUNTER, 1);
            obj->velY = PICKUP_JUMP_SPEED;
            obj->velX = PICKUP_HERO_B->velX;
            obj->x = PICKUP_HERO_B->x;
            ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->unkE = 0x1D;
            obj_set_sprite_kind((struct TransObj *)obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        return 0;
    case PICKUP_LEAVING:
    {
        s32 fall;

        obj->velX = obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += (s16)obj->velX;
        obj->y += (s16)obj->velY;
        // Gone once it has fallen below the screen.
        if (obj->y > 0x10000)
            return 1;
        return 0;
    }
    case PICKUP_LANDING:
    {
        s32 fall;

        obj->velX = obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += (s16)obj->velX;
        obj->y += (s16)obj->velY;
        // Lands on the ground height under it (whole pixels, to 8.8 fixed point).
        if (obj->y > (s32)(view_coord(ctx, obj->x) << 16) >> 8)
        {
            obj->y = (s32)(view_coord(ctx, obj->x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return 0;
    }
    }
    return 0;
}

/*
 * Sets up spawn kind 2 (obj_spawn_by_kind): class gClassE8a0, unk3C = param, its other fields
 * cleared, its own sprite and a child sprite with record 0x27. The child gets unkE from unk2C and
 * unk2D in all four 2-bit fields of its byte 0x1F (g0, g2, g4, g6). Returns obj.
 */
u32 obj_init_e8a0(struct InitObj *obj, u32 rec, u16 param)
{
    struct ChildSprite *child;

    obj_init_from_record((struct TransObj *)obj, (struct InitRecord *)rec);
    obj->cls30 = (struct MotionClass *)gClassE8a0;
    obj->unk3C = param;
    obj->unk34 = 0;
    obj->unk24 = 0;
    obj->unk40 = 0;
    obj->unk41 = 0;
    obj->child38 = 0;
    obj->unk3E = 0;
    obj_create_sprite((struct TransObj *)obj, 0);
    child = (struct ChildSprite *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj->child38 = (struct ChildSprite *)child;
    obj_load_record((struct RecObj *)child, 0x27, -1, (void (*)(void *, s32))0, 0);
    obj->child38->unkE = obj->unk2C;
    obj->child38->g0 = obj->unk2D;
    obj->child38->g2 = obj->unk2D;
    obj->child38->g4 = obj->unk2D;
    obj->child38->g6 = obj->unk2D;
    return (u32)obj;
}

/* The homing object's command handler. unk24 is its state: 2 flies toward the lead character (and
   switches to 6 once the camera shows it), 6 shrinks in view and wiggles, then hands its sprite to
   child38 (state 5, which finishes and returns 1); 4 falls under gravity. Messages 3 (set up) and 4
   (release) are handled first; 1 and 2 are ignored. */
u32 obj_cmd_home(struct InitObj *obj, u32 ctx, u16 gravity, u32 arg3, u8 msg)
{
    switch (msg)
    {
    case 3:
        obj->cls30->slot30.fn((u8 *)obj + obj->cls30->slot30.offset);
        obj->unk24 = 2;
        return 0;
    case 4:
        obj_release_sprite((struct TransObj *)obj);
        return 0;
    case 1:
    case 2:
        return 0;
    }

    switch (obj->unk24)
    {
    case 5:
        if ((obj->child38->unk12 & 8) == 0)
        {
            obj->child38->unk0 = obj->sprite->unk0;
            obj->child38->unk2 = obj->sprite->unk2;
            ((struct SprBits12 *)obj->sprite)->bit5 = 1;
            return 0;
        }
        ((struct SprBits12 *)obj->child38)->bit5 = 1;
        obj->unk24 = 0;
        return 1;
    case 4:
    {
        s32 accel;

        obj->y += (s16)obj->velY;
        accel = (s16)gravity + obj->fallAccel;
        obj->velY = obj->velY + accel;
        obj->fallAccel = 0;
        break;
    }
    case 6:
        if (cam_target_within_range(*(void **)(gHblankFxState + 0x1CBC), (struct Pair *)(&obj->x), (struct Pair *)(&LEAD_CHAR->x)) == 0)
        {
            obj_set_sprite_kind((struct TransObj *)obj, 2);
            obj->unk24 = 2;
            return 0;
        }
        obj->unk40 += 1;
        if (obj->unk40 > 0x1D)
        {
            obj->sprite->unk4 -= 4;
            obj->sprite->unk6 -= 4;
            if ((s16)obj->sprite->unk4 <= 0x20)
            {
                obj->child38->unk0 = obj->sprite->unk0;
                obj->child38->unk2 = obj->sprite->unk2;
                sprite_update_cd0((struct ObjNode *)obj->child38);
                obj->unk24 = 5;
                return 0;
            }
        }
        obj->unk41 = 4 - obj->unk41;
        obj->x += ((s8)obj->unk41 - 2) << 8;
        return 0;
    case 2:
    {
        struct MotionClass *heroClass;
        s32 dx;
        s32 dy;
        s32 dist;
        s32 baseY;
        s32 wobble;
        s32 heightOffset;

        heightOffset = 0x2000;
        if (cam_target_within_range(*(void **)(gHblankFxState + 0x1CBC), (struct Pair *)(&obj->x), (struct Pair *)(&LEAD_CHAR->x)) != 0)
        {
            obj->unk40 = 0;
            obj_set_sprite_kind((struct TransObj *)obj, 7);
            obj->unk24 = 6;
            return 0;
        }
        if (obj_overlap_box((struct ClassObj *)obj, (struct ClassObj *)LEAD_CHAR) != 0)
        {
            heroClass = LEAD_CHAR->cls30;
            heroClass->slot10.fn((u8 *)LEAD_CHAR + heroClass->slot10.offset, ctx, (s16)gravity, arg3, 5);
        }
        if ((s16)obj->sprite->unk4 > 0xFF)
        {
            obj->sprite->unk4 = 0x100;
            obj->sprite->unk6 = 0x100;
            dx = LEAD_CHAR->x - obj->x;
            dy = LEAD_CHAR->y - (obj->y + heightOffset);
            dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;
            obj->velX = dx;
            obj->velY = dy;
            obj->x += (s16)obj->velX;
            baseY = obj->y + (s16)obj->velY;
            obj->y = baseY;
            wobble = gSineTable[obj->unk3E & 0xFF];
            if (wobble < 0)
                wobble += 0x3F;
            obj->y = baseY + ((wobble >> 6) << 1);
            obj->unk3E = obj->unk3E + 2;
        }
        else
        {
            obj->sprite->unk4 += 4;
            obj->sprite->unk6 += 4;
        }
        if ((s16)obj->velX > 0)
            ((struct SprBits11 *)obj->sprite)->bit6 = 1;
        else
            ((struct SprBits11 *)obj->sprite)->bit6 = 0;
        return 0;
    }
    }
    return 0;
}

/*
 * Sets up spawn kind 12 (heap tag "JUMP"): class gClassE620, unk38 = param, its own sprite and a
 * child sprite with record 0x30 + the game's level (levels above 3 use 0x30). The child sits at the
 * sprite's position with unkE 0x13 and copies the four 2-bit fields of its byte 0x1F (g0, g2, g4,
 * g6) one by one. Returns obj.
 */
u32 obj_init_e620(struct E620Obj *obj, u32 rec, u16 param)
{
    struct SpriteRef *sprite;
    struct ChildSprite *child;
    u32 zero;
    s32 none;
    u8 *level;
    u32 bits;
    s32 cur;

    obj_init_from_record((struct TransObj *)obj, (struct InitRecord *)rec);
    obj->cls30 = (struct MotionClass *)gClassE620;
    zero = 0;
    obj->unk38 = param;
    obj_create_sprite((struct TransObj *)obj, 0);
    obj->child34 = (struct ChildSprite *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    none = -1;
    level = &GAME_LEVEL;
    if (*level <= 3)
    {
        obj_load_record((struct RecObj *)obj->child34, *level + 0x30, none, (void (*)(void *, s32))0, zero);
    }
    else
    {
        obj_load_record((struct RecObj *)obj->child34, 0x30, none, (void (*)(void *, s32))0, zero);
    }
    sprite_update_cd0((struct ObjNode *)obj->child34);
    ((struct SprBits12 *)obj->child34)->bit5 = 1;
    sprite = (struct SpriteRef *)obj_get_sprite((struct TransObj *)obj);
    obj->child34->unk0 = sprite->h0;
    sprite = (struct SpriteRef *)obj_get_sprite((struct TransObj *)obj);
    obj->child34->unk2 = sprite->h2;
    obj->child34->unkE = 0x13;

    /* child->g0 = sprite's g0 */
    sprite = (struct SpriteRef *)obj_get_sprite((struct TransObj *)obj);
    child = obj->child34;
    bits = sprite->flags1F;
    bits = bits << 30;
    bits = bits >> 30;
    cur = ((u8 *)child)[0x1F];
    cur = (cur & -4) | bits;
    ((u8 *)child)[0x1F] = cur;
    /* g2 */
    sprite = (struct SpriteRef *)obj_get_sprite((struct TransObj *)obj);
    child = obj->child34;
    bits = sprite->flags1F & 0xC;
    cur = ((u8 *)child)[0x1F];
    cur = (cur & -13) | bits;
    ((u8 *)child)[0x1F] = cur;
    /* g4 */
    sprite = (struct SpriteRef *)obj_get_sprite((struct TransObj *)obj);
    child = obj->child34;
    bits = sprite->flags1F & 0x30;
    cur = ((u8 *)child)[0x1F];
    cur = (cur & -0x31) | bits;
    ((u8 *)child)[0x1F] = cur;
    /* g6 */
    sprite = (struct SpriteRef *)obj_get_sprite((struct TransObj *)obj);
    child = obj->child34;
    bits = sprite->flags1F;
    bits = bits >> 6;
    bits = bits << 6;
    cur = ((u8 *)child)[0x1F];
    cur = (cur & 0x3F) | bits;
    ((u8 *)child)[0x1F] = cur;
    return (u32)obj;
}

/*
 * Runs one command for the follower object. Command 3 stops its motion and sets it to watch; 4 frees
 * its sprite; 0xC sets the trigger flag and switches to the triggered state. Otherwise, in the watch
 * state, each hero that has run past the follower (and has reached the level's pickup count) is
 * counted and sent its follow cue; once both are past, the follower waits. Returns 1 when both heroes
 * are idle, so the scene can go on.
 */
u32 obj_cmd_follow(struct FollowObj *obj, struct TileObj *ctx, u32 arg2, u32 arg3, u8 cmd)
{
    struct MotionClass *cls;
    struct MotionObj *hero;

    switch (cmd)
    {
    case 3:
        cls = obj->cls30;
        cls->slot30.fn((u8 *)obj + cls->slot30.offset);
        obj->marker->bit5 = 0;
        obj->state = FOLLOW_WATCH;
        break;
    case 4:
        obj_release_sprite((struct TransObj *)obj);
        break;
    case 0xC:
        set_slot_value(0x59, -1);
        obj->state = FOLLOW_TRIGGERED;
        break;
    default:
        switch (obj->state)
        {
        case FOLLOW_IDLE:
            break;
        case FOLLOW_WATCH:
            obj->passed = 0;
            if (LEAD_CHAR->x > obj->x
                && obj_get_pos18(PICKUP_COUNTER) >= gSceneLayerSetupTable[GAME_LEVEL].unk1A)
            {
                LEAD_CHAR->unk14 = 0;
                hero = LEAD_CHAR;
                if (hero->y >= (s32)(view_coord((struct TileObj *)(gHblankFxState + 0x1C), hero->x) << 16) >> 8)
                {
                    obj->passed++;
                    LEAD_CHAR->cls30->slot10.fn((u8 *)LEAD_CHAR + LEAD_CHAR->cls30->slot10.offset, 0, 0, 0, 0xD);
                }
            }
            if (SECOND_CHAR->x > obj->x
                && obj_get_pos18(PICKUP_COUNTER) >= gSceneLayerSetupTable[GAME_LEVEL].unk1A)
            {
                SECOND_CHAR->unk14 = 0;
                hero = SECOND_CHAR;
                if (hero->y >= (s32)(view_coord((struct TileObj *)(gHblankFxState + 0x840), hero->x) << 16) >> 8)
                {
                    obj->passed++;
                    SECOND_CHAR->cls30->slot10.fn((u8 *)SECOND_CHAR + SECOND_CHAR->cls30->slot10.offset, 0, 0, 0, 0xD);
                }
            }
            if (obj->passed > 1)
                obj->state = FOLLOW_WAIT;
            obj->y = (s32)(view_coord(ctx, obj->x) << 16) >> 8;
            break;
        case FOLLOW_WAIT:
            if (LEAD_CHAR->unk24 == 8 && SECOND_CHAR->unk24 == 8)
                return 1;
            break;
        case FOLLOW_TRIGGERED:
            obj_set_sprite_kind((struct TransObj *)obj, 0x2F);
            ((struct SprBits12 *)obj_get_sprite((struct TransObj *)obj))->mode = 1;
            break;
        }
        break;
    }
    return 0;
}

/*
 * Command handler of an object that paces and then hops away. mode 3 runs the class's slot-0x30
 * method and starts pacing, mode 4 releases its sprite, any other mode runs one frame. Pacing
 * (state 1), it swings left and right (x speed = 2/3 of a cosine wave, facing where it goes)
 * until the lead character is less than 40 px left of it; then it switches to sprite kind 0x35
 * and jumps (y speed -0x3E8). Jumping (state 2), it falls with the scene's gravity plus unk20,
 * changes its sprite's four 2-bit fields to 2 once it falls, and faces the character.
 * unk14/unk18 are its 8.8 x/y speed, unk1C the wave phase (state 1) or x acceleration (state 2).
 * Always returns 0.
 */
u32 obj_cmd_fly(struct MotionObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 mode)
{
    struct MotionClass *cls;
    s32 fall;
    u16 phase;

    switch (mode)
    {
    case 3:
        cls = obj->cls30;
        cls->slot30.fn((u8 *)obj + cls->slot30.offset);
        obj->unk24 = 1;
        break;
    case 4:
        obj_release_sprite((struct TransObj *)obj);
        break;
    default:
        switch (obj->unk24)
        {
        case 0:
            break;
        case 1:
            obj->x += (s16)obj->unk14;
            phase = obj->unk1C;
            obj->unk14 = gCosineTable[(u8)phase] / 64 * 2 / 3;
            obj->unk1C = (phase + 1) & 0xFF;
            if ((s16)obj->unk14 > 0)
                ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 1;
            else
                ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 0;
            if (LEAD_CHAR->x - obj->x > -0x2800)
            {
                obj_set_sprite_kind((struct TransObj *)obj, 0x35);
                obj->unk1C = 0;
                obj->unk20 = 0;
                obj->unk18 = 0xFC18;
                obj->unk14 = 0;
                obj->unk24 = 2;
            }
            break;
        case 2:
            obj->unk14 += obj->unk1C;
            fall = (s16)gravity + obj->unk20;
            obj->unk18 = obj->unk18 + fall;
            obj->x += (s16)obj->unk14;
            obj->y += (s16)obj->unk18;
            if ((s16)obj->unk18 > 0)
            {
                ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->g0 = 2;
                ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->g2 = 2;
                ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->g4 = 2;
                ((struct ChildSprite *)obj_get_sprite((struct TransObj *)obj))->g6 = 2;
            }
            /* face the character */
            if (LEAD_CHAR->x - obj->x > 0)
                ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 1;
            else
                ((struct SprBits11 *)obj_get_sprite((struct TransObj *)obj))->bit6 = 0;
            break;
        }
        break;
    }
    return 0;
}

/*
 * Command handler of an object that keeps hopping from one spot (unk38, unk3C). mode 3 runs the
 * class's slot-0x30 method and starts the first hop (y speed -500), mode 4 runs the slot-0x38 method
 * and stops it (state 2), mode 5 does nothing, any other mode runs one frame. Hopping (state 1), it
 * moves by its 8.8 speeds (unk14 x, unk18 y); x speed grows by unk1C, y speed by the scene's gravity
 * plus unk20. Once it falls below its spot it is put back there and hops again. Always returns 0.
 */
u32 obj_cmd_drop(struct MotionObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 mode)
{
    struct MotionClass *cls;
    s32 fall;
    s32 y;

    switch (mode)
    {
    case 3:
        cls = obj->cls30;
        cls->slot30.fn((u8 *)obj + cls->slot30.offset);
        obj->unk18 = 0xFE0C;
        obj->unk24 = 1;
        break;
    case 4:
        cls = obj->cls30;
        cls->slot38.fn((u8 *)obj + cls->slot38.offset);
        obj->unk24 = 2;
        break;
    case 5:
        break;
    default:
        if (obj->unk24 == 1)
        {
            obj->unk14 += obj->unk1C;
            fall = (s16)gravity + obj->unk20;
            obj->unk18 = obj->unk18 + fall;
            obj->x += (s16)obj->unk14;
            y = obj->y + (s16)obj->unk18;
            obj->y = y;
            if (y > obj->unk3C)
            {
                s32 homeX = obj->unk38;
                s32 homeY = *(volatile s32 *)&obj->unk3C;

                obj->x = homeX;
                obj->y = homeY;
                obj->unk18 = 0xFE0C;
            }
        }
        break;
    }
    return 0;
}

/* Clears the score display and creates its sprites: the three digit sprites (record
   SCORE_DIGIT_RECORD, i.e. digit 0) at x 0xD8, 0xE0, 0xE8 and y 0x10, and the marker (record 0x26)
   parked off screen. */
struct SpriteGroup *sprite_group4_init(struct SpriteGroup *g)
{
    s32 i;

    g->unk18 = 0;
    for (i = 3; i > 0; i--)
        g->digit[i - 1] = NULL;
    g->unk1A = 0;
    g->unk1B = 0;
    g->unk1C = 0;
    g->unk1D = 0;
    g->unk10 = 0xE800;
    g->unk14 = 0x1400;
    for (i = 0; i < 3; i++)
    {
        g->digit[i] = (struct SprChild *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)g->digit[i], SCORE_DIGIT_RECORD, -1, (void (*)(void *, s32))0, 0);
        sprite_update_cd0((struct ObjNode *)g->digit[i]);
        g->digit[i]->unk0 = 0xD8 + i * 8;
        g->digit[i]->unk2 = 0x10;
    }
    g->childC = (struct SprChild *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)g->childC, 0x26, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)g->childC);
    g->childC->unk0 = SPRITE_OFFSCREEN;
    g->childC->unk2 = SPRITE_OFFSCREEN;
    return g;
}

/*
 * Per-frame update of the score display: reloads each digit sprite whose digit of the value changed,
 * then runs the current effect until its timer runs out (SCORE_EFFECT_SHAKE: the digits jitter 2 px;
 * SCORE_EFFECT_SWING: the marker swings around its base x), parking the marker off screen after it.
 */
void obj_update_sprites_e130(struct SpriteGroup *obj)
{
    s32 minusTwo;
    struct ChildSprite *hundreds;
    struct ChildSprite *tens;
    struct ChildSprite *ones;
    s32 value;
    s32 digit;
    s32 timer;
    s32 x;
    s32 cos;

    value = (s16)obj->unk18;
    digit = (s16)(value / 100);
    hundreds = (struct ChildSprite *)obj->digit[0];
    if (digit != (s32)hundreds->unk21 - SCORE_DIGIT_RECORD)
    {
        obj_load_record((struct RecObj *)hundreds, digit + SCORE_DIGIT_RECORD, 0, (void (*)(void *, s32))0, 0);
    }
    value = (s16)obj->unk18;
    digit = (s16)(value / 10);
    tens = (struct ChildSprite *)obj->digit[1];
    if (digit != (s32)tens->unk21 - SCORE_DIGIT_RECORD)
    {
        obj_load_record((struct RecObj *)tens, (s16)(digit % 10) + SCORE_DIGIT_RECORD, 0, (void (*)(void *, s32))0, 0);
    }
    value = (s16)obj->unk18;
    digit = (s16)(value % 10);
    ones = (struct ChildSprite *)obj->digit[2];
    if (digit != (s32)ones->unk21 - SCORE_DIGIT_RECORD)
    {
        obj_load_record((struct RecObj *)ones, digit + SCORE_DIGIT_RECORD, 0, (void (*)(void *, s32))0, 0);
    }
    switch (obj->unk1A)
    {
    case SCORE_EFFECT_NONE:
        break;
    case SCORE_EFFECT_SHAKE:
        timer = obj->unk1B - 1;
        obj->unk1B = timer;
        timer = (u8)timer;
        if (timer == 0)
        {
            obj->unk1A = timer;
        }
        else
        {
            obj->childC->unk0 = SPRITE_OFFSCREEN;
            obj->childC->unk2 = SPRITE_OFFSCREEN;
            obj->unk1C = 4 - obj->unk1C;
            minusTwo = 0xFFFE; /* -2 in the u16 x */
            obj->digit[0]->unk0 = obj->unk1C + minusTwo + obj->digit[0]->unk0;
            obj->digit[1]->unk0 = obj->unk1C + minusTwo + obj->digit[1]->unk0;
            obj->digit[2]->unk0 = obj->unk1C + minusTwo + obj->digit[2]->unk0;
        }
        break;
    case SCORE_EFFECT_SWING:
        timer = obj->unk1B - 1;
        obj->unk1B = timer;
        if ((u8)timer == 0)
        {
            obj->childC->unk0 = SPRITE_OFFSCREEN;
            obj->childC->unk2 = SPRITE_OFFSCREEN;
            obj->unk1A = SCORE_EFFECT_NONE;
        }
        else
        {
            obj->unk1D = obj->unk1D + 1;
            x = obj->unk10;
            cos = gCosineTable[obj->unk1D];
            x = x + (cos / 0x40) * 8;
            obj->childC->unk0 = x >> 8;
            obj->childC->unk2 = obj->unk14 >> 8;
        }
        break;
    }
}

/* The scene transition's banner: five sprites side by side, 16 px apart, moved by obj_anim_e620. */
struct Anim
{
    u16 unk00;          /* frames it has waited on screen */
    u8 filler02[2];
    void *child04;      /* the five parts (struct Part), left to right */
    void *child08;
    void *child0C;
    void *child10;
    void *child14;
    u16 unk18[5];
    s16 unk22[5];
    s16 unk2C[5];
    s16 state36;        /* 0 sliding in, 1 waiting, 2 sliding out */
    s32 pos38;          /* X of the leftmost part, 8.8 */
    s32 pos3C;          /* Y of the parts, 8.8 */
    s32 speed40;        /* X speed, 8.8 px a frame */
    s32 unk44;
    s32 accel48;
};

/* what obj_anim_e620 returns */
enum BannerResult
{
    BANNER_BUSY = 0,
    BANNER_GONE = 2,    /* it has left the screen and its parts are released */
    BANNER_LEAVING = 3, /* the wait is over, it starts to slide out (returned once) */
};

struct Obj9
{
    void *unk00;
    void *unk04;
    void *unk08;
    void *unk0C;
    void *unk10;
    void *unk14;
    void *unk18;
    void *unk1C;
    void *unk20;
    void *unk24;
};

/* The second banner: nine sprites in a row (a gap after the fourth) that pop up one after the
   other, growing to full size (obj_timer_e7c8). */
struct Group9
{
    u16 unk00;          /* frames left, from 1000 */
    u8 filler02[2];
    void *parts04[9];   /* struct Part, left to right */
    u16 unk28[9];       /* the part has reached full size */
    u16 unk3A[9];       /* frames before the part starts to grow */
    u16 unk4C[9];       /* the part's growth phase (gCosineTable index, +4 a frame) */
};

/* Five sprites that pop up one after the other, growing to full size (sprite_group5_update). */
struct Group5
{
    u16 unk00;          /* frames left */
    u8 filler02[2];
    void *parts04[5];   /* struct Part, left to right */
    u16 unk18[5];       /* frames before the part starts to grow */
    s16 unk22[5];       /* the part has reached full size */
    s16 unk2C[5];       /* the part's growth phase (gCosineTable index, +4 a frame) */
    s16 unk36;
};

/* Another five sprites that grow in one after the other once the wait (state 0) is over
   (obj_timer_ea04). */
struct GrowGroup5
{
    void *parts00[5];   /* struct Part, left to right */
    s16 unk14[5];       /* the part has reached full size */
    u16 unk1E[5];       /* the part's growth phase (gCosineTable index, +4 a frame) */
    u16 unk28[5];       /* frames before the part starts to grow */
    u8 filler32[0x3A - 0x32];
    s16 state3A;        /* 0 waiting, 1 growing */
    u16 timer3C;
};
extern const u8 gClassE440[];
extern const u8 gTransitionTagPhaz[];
extern const u8 gClassE460[];


extern const u8 gClassE4a0[];
extern const u8 gClassE480[];

/* An x, y pair (8.8), as TransChar keeps its position */
struct TransPos
{
    s32 x;
    s32 y;
};

/* Iris-in step of the scene transition: once the banner has dropped in, both heroes start
   running and a circle closes on them over 30 frames. */
struct TransIrisStep
{
    s32 state;
    const struct ClassVt *klass04;
    s32 unk08;
    s32 timer;          /* frames of the iris left */
    s32 radius;         /* 8.8 */
    s32 unk14;
    s32 stepX;          /* added to the iris offset each frame */
    s32 stepY;
    s32 shrink;         /* taken off the radius each frame */
    s32 bg2Priority;    /* BG2CNT priority before the iris */
};

#define BG2CNT_SHADOW (*(vu16 *)&gBg2CntShadow)
#define DISPCNT_SHADOW (*(u16 *)EWRAM_START)
extern u16 gBg2CntShadow;


static inline void trans_char_start(struct TransChar *obj)
{
    if (obj->unk25 == 0)
        obj->speedX = gSceneLayerSetupTable[*((u8 *)gHblankFxState + 0x1EA2)].unk1C;
    else
        obj->speedX = gSceneLayerSetupTable[*((u8 *)gHblankFxState + 0x1EA2)].unk1C - 0x64;
    obj->state = 2;
}

/* Sets up the five-sprite banner group: creates each part at its row position, staggers their growth
   (each part starts 5 frames after the one before), and starts the group's 150-frame wait. */
struct Group5 *sprite_group5_init(struct Group5 *group)
{
    s32 i;
    s32 delay;
    s32 unset;
    void *part;

    i = 0;
    unset = -1;
    delay = 0;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, unset, unset, unset, unset);
        group->parts04[i] = part;
        obj_load_record(part, i, unset, 0, 0);
        ((struct Part *)group->parts04[i])->unk00 = (i << 4) + 0x58;
        ((struct Part *)group->parts04[i])->unk02 = 0x3C;
        group->unk22[i] = 0;
        group->unk18[i] = delay;
        group->unk2C[i] = 0;
        delay += 5;
        i++;
    } while (i <= 4);
    group->unk00 = 150;
    group->unk36 = 0;
    return group;
}

/* Runs one frame of the five-sprite banner: counts down the group's frames and,
 * when they run out, releases all five parts and returns 2. Until then each part
 * waits out its own delay (unk18), then grows by 4 a frame along gCosineTable
 * until it passes 0x100, where it stays at full size. Returns 0 while running. */
s32 sprite_group5_update(struct Group5 *group)
{
  s32 part;
  s16 cosine;
  u16 scale;
  void **parts;
  do {
    if (((s16)(--group->unk00)) < 0)
    {
      parts = group->parts04;
      obj_release_slots(group->parts04[0]);
      obj_release_slots(parts[1]);
      obj_release_slots(group->parts04[2]);
      obj_release_slots(group->parts04[3]);
      obj_release_slots(group->parts04[4]);
      return 2;
    }
    for (part = 0; part <= 4; part++)
    {
      if ((((s16)(--group->unk18[part])) <= 0) && (group->unk22[part] == 0))
      {
        group->unk2C[part] += 4;
        cosine = gCosineTable[group->unk2C[part] & 0xFF] / 64;
        if (cosine != 0)
        {
          scale = cosine;
        }
        else
        {
          scale = 10;
        }
        ((struct Part *)group->parts04[part])->unk04 = scale;
        if (((s16)group->unk2C[part]) > 0x100)
        {
          group->unk22[part] = 1;
          ((struct Part *)group->parts04[part])->unk04 = 0x100;
        }
      }
    }
    return 0;
  } while (0);
}

/* Sets up the scene transition's banner: its slide-in start (32 px left of the screen, 60 px down,
 * speed from accel48), then creates its five sprites (struct Part), 16 px apart, each set to start
 * 5 frames after the one before it (unk18), with the banner in the sliding-in state. */
struct Anim *obj_create_group_e4a0(struct Anim *banner)
{
    s32 i;
    s32 delay;
    s32 none;
    void *part;

    banner->accel48 = 30;
    banner->pos38 = -0x2000;
    banner->pos3C = 0x3C00;
    banner->speed40 = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(banner->accel48 * 0xF000);
    banner->unk44 = 0;
    i = 0;
    none = -1;
    delay = 0;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, none, none, none, none);
        ((struct Group5 *)banner)->parts04[i] = part;
        obj_load_record(part, i, none, 0, 0);
        ((struct Part *)((struct Group5 *)banner)->parts04[i])->unk00 = (banner->pos38 >> 8) + (i << 4);
        ((struct Part *)((struct Group5 *)banner)->parts04[i])->unk02 = banner->pos3C >> 8;
        banner->unk22[i] = 0;
        banner->unk18[i] = delay;
        banner->unk2C[i] = 0;
        delay += 5;
        i++;
    } while (i <= 4);
    banner->unk00 = 0;
    banner->state36 = 0;
    return banner;
}

/*
 * Moves the transition banner one frame: it slides in with its speed falling by accel48 a frame
 * until the speed turns negative, waits 60 frames (then returns BANNER_LEAVING), and slides out
 * speeding up until it is past X 240, when its parts are released (BANNER_GONE).
 */
s32 obj_anim_e620(struct Anim *banner)
{
    void **parts;

    switch (banner->state36)
    {
    case 0:
        banner->speed40 = banner->speed40 - banner->accel48;
        banner->pos38 = banner->pos38 + banner->speed40;
        ((struct Part *)banner->child04)->unk00 = banner->pos38 >> 8;
        ((struct Part *)banner->child08)->unk00 = (banner->pos38 >> 8) + 0x10;
        ((struct Part *)banner->child0C)->unk00 = (banner->pos38 >> 8) + 0x20;
        ((struct Part *)banner->child10)->unk00 = (banner->pos38 >> 8) + 0x30;
        ((struct Part *)banner->child14)->unk00 = (banner->pos38 >> 8) + 0x40;
        if (banner->speed40 < 0)
        {
            banner->unk00 = 0;
            banner->state36 = 1;
        }
        return BANNER_BUSY;
    case 1:
        banner->unk00++;
        if ((s16)banner->unk00 > 59)
        {
            banner->unk00 = 0;
            banner->state36 = 2;
            return BANNER_LEAVING;
        }
        return BANNER_BUSY;
    case 2:
        banner->speed40 = banner->speed40 + banner->accel48;
        banner->pos38 = banner->pos38 + banner->speed40;
        parts = &banner->child04;
        ((struct Part *)banner->child04)->unk00 = banner->pos38 >> 8;
        ((struct Part *)parts[1])->unk00 = (banner->pos38 >> 8) + 0x10;
        ((struct Part *)banner->child0C)->unk00 = (banner->pos38 >> 8) + 0x20;
        ((struct Part *)banner->child10)->unk00 = (banner->pos38 >> 8) + 0x30;
        ((struct Part *)banner->child14)->unk00 = (banner->pos38 >> 8) + 0x40;
        if (banner->pos38 > 0xEFFF) /* past X 240 */
        {
            obj_release_slots(banner->child04);
            obj_release_slots(parts[1]);
            obj_release_slots(banner->child0C);
            obj_release_slots(banner->child10);
            obj_release_slots(banner->child14);
            return BANNER_GONE;
        }
        return BANNER_BUSY;
    }
    return BANNER_BUSY;
}

/* Sets up the transition's second banner: nine sprites (records 10-18) 16 px apart from X 0x28 at
   Y 0x3C, with a 16 px gap after the fourth, each waiting 5 frames longer than the one before it
   to grow in; the banner lasts 1000 frames. */
struct Group9 *obj_create_group_e714(struct Group9 *group)
{
    s32 index;
    s32 next;
    s32 none;
    u32 zero;
    void *part;

    index = 0;
    none = -1;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, none, none, none, none);
        group->parts04[index] = part;
        zero = 0;
        if (index > 3)
        {
            ((struct Part *)part)->unk00 = ((index + 1) << 4) + 0x28;
            next = index + 1;
        }
        else
        {
            ((struct Part *)part)->unk00 = (index << 4) + 0x28;
            next = index + 1;
        }
        ((struct Part *)group->parts04[index])->unk02 = 0x3C;
        obj_load_record(group->parts04[index], index + 0xA, -1, 0, zero);
        group->unk28[index] = zero;
        group->unk3A[index] = (index << 2) + index; /* index * 5 */
        group->unk4C[index] = zero;
        index = next;
    } while (index <= 8);
    group->unk00 = 1000;
    return group;
}
s32 obj_timer_e7c8(struct Group9 *group)
{
    s32 i;
    s16 left;
    s16 grow;
    u16 scale;

    do
    {
        left = --group->unk00;
        if (left <= 0x31F)
            return 2;
        if (left > 0x3B6)
            return 1;
        for (i = 0; i <= 8; i++)
        {
            if ((s16)--group->unk3A[i] <= 0 && (s16)group->unk28[i] == 0)
            {
                group->unk4C[i] += 4;
                grow = gCosineTable[group->unk4C[i] & 0xFF] / 64;
                if (grow != 0)
                    scale = grow;
                else
                    scale = 10;
                ((struct Part *)group->parts04[i])->unk04 = scale;
                if ((s16)group->unk4C[i] > 0x100)
                {
                    group->unk28[i] = 1;
                    ((struct Part *)group->parts04[i])->unk04 = 0x100;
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
struct GrowGroup5 *obj_create_group_e890(struct GrowGroup5 *group)
{
    s32 i;

    for (i = 0; i <= 4; i++)
    {
        group->parts00[i] = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        ((struct Part *)group->parts00[i])->unk00 = (i << 4) + 0x50;
        ((struct Part *)group->parts00[i])->unk02 = 0x3C;
        obj_load_record(group->parts00[i], i + 5, -1, 0, 0);
        sprite_update_cd0(group->parts00[i]);
        group->unk14[i] = 0;
        group->unk28[i] = i * 5;
        group->unk1E[i] = 0;
    }
    group->state3A = 0;
    group->timer3C = 90;
    return group;
}

/* Runs the group's wait (state 0, 200 frames), then grows its five parts one after
 * another (state 1): each part starts after its own delay, its growth phase
 * advances 4 a frame, and it is set to full size (0x100) once it passes that.
 * Returns 1 when the growing time is over, else 0. */
s32 obj_timer_ea04(struct GrowGroup5 *group)
{
    s32 part;
    s16 cosine;
    u16 scale;

    switch (group->state3A)
    {
    case 0:
        if ((s16)--group->timer3C <= 0)
        {
            group->timer3C = 200;
            group->state3A++;
        }
        break;
    case 1:
        for (part = 0; part <= 4; part++)
        {
            if ((s16)--group->unk28[part] <= 0 && group->unk14[part] == 0)
            {
                group->unk1E[part] += 4;
                cosine = gCosineTable[group->unk1E[part] & 0xFF] / 64;
                if (cosine != 0)
                    scale = cosine;
                else
                    scale = 10;
                ((struct Part *)group->parts00[part])->unk04 = scale;
                if ((s16)group->unk1E[part] > 0x100)
                {
                    group->unk14[part] = 1;
                    ((struct Part *)group->parts00[part])->unk04 = 0x100;
                }
            }
        }
        if ((s16)--group->timer3C <= 0)
            return 1;
        break;
    }
    return 0;
}

extern vu16 gDispStatShadow;
/* Sets up a scene transition: places both heroes on the ground of their views, aims the scene's
   iris camera from heroB to heroA's midpoint, turns on the hblank effects, ends the previous step
   (if any) and creates the iris step. */
s32 transition_setup(struct TransitionStep *prevStep, struct TransScene *scene)
{
    struct Sys *sys;
    struct TransChar *heroA;
    struct TransChar *heroB;
    struct ClassVt *prevClass;
    struct TransPos ref;
    struct TransPos pos;
    struct TransPos *rel;

    scene_init_objects(scene);
    sys = &gSys;
    sys->palMask = -1;
    heroA = scene->heroA;
    heroA->posY = heroA->groundY = (s16)view_coord((struct TileObj *)((u8 *)scene + 0x1C), heroA->posX) << 8;
    heroA->state = 9;
    heroB = scene->heroB;
    heroB->posY = heroB->groundY = (s16)view_coord((struct TileObj *)((u8 *)scene + 0x840), heroB->posX) << 8;
    heroB->state = 9;
    ref.x = 0x7800;
    ref.y = scene->heroB->posY;
    /* "*&pos": pos has to be addressable before it is used (it lives on the stack from here on) */
    *&pos = *(struct TransPos *)&scene->heroA->posX;
    pos.x -= scene->scrollX;
    rel = &pos;
    rel->y -= scene->scrollY;
    cam_setup_relative(scene->cam, (struct Pair *)(&ref), (struct Pair *)rel, 0x7E);
    cam_enable_scroll(scene->cam);
    set_slot_target(0, 1, -1);
    REG_IME = 0;
    gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(2, bg_update_wave);
    set_irq_callback(4, irq_hblank_fx_bg);
    REG_IME = 0;
    gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    if (prevStep != NULL)
    {
        prevClass = prevStep->klass04;
        prevClass->fn0C((u8 *)prevStep + prevClass->thisOffset, 3);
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
    struct Anim *banner;
    void **parts;
    s32 offsetX;
    const struct ClassVt *cls;
    struct TransitionStep *next;

    transition_scene_step(scene);
    switch (step->state)
    {
    case 0:
        DISPCNT_SHADOW &= ~DISPCNT_BG2_ON;
        step->unk08 = 0;
        step->state++;
    case 1:
        banner = scene->banner;
        parts = &banner->child04;
        sprite_update_cd0(banner->child04);
        sprite_update_cd0(parts[1]);
        sprite_update_cd0(banner->child0C);
        sprite_update_cd0(banner->child10);
        sprite_update_cd0(banner->child14);
        step->state++;
    case 2:
        if (obj_anim_e620(scene->banner) != BANNER_LEAVING) /* still sliding in or waiting */
            break;
        trans_char_start(scene->heroA);
        trans_char_start(scene->heroB);
        if (((struct GameModeFlags *)&gGameMode)->bit5)
            DISPCNT_SHADOW |= DISPCNT_BG2_ON;
        step->bg2Priority = BG2CNT_SHADOW & BGCNT_PRIORITY_MASK;
        if (((struct GameModeFlags *)&gGameMode)->sub7 == 3)
            BG2CNT_SHADOW &= ~BGCNT_PRIORITY_MASK;
        step->stepX = (((struct TransScene *)gHblankFxState)->heroB->posX - 0x7800) / 30;
        step->stepY = (((struct TransScene *)gHblankFxState)->heroB->posY - 0x5000) / 30;
        step->radius = 0x7E00;
        step->shrink = 0x288;
        step->timer = 30;
        step->state++;
    case 3:
        obj_anim_e620(scene->banner);
        if (--step->timer > 0)
        {
            scene->flags |= 1;
            cam_set_factor(scene->cam, step->radius >> 8);
            cam_build_line_table(scene->cam, (struct Pair *)(&scene->heroA->posX));
            scene->cam->unk508 += step->stepX;
            scene->cam->unk50C += step->stepY;
            step->radius -= step->shrink;
            if (step->radius <= 0x3200)
                step->radius = 0x3200;
            offsetX = scene->cam->unk508 >> 8;
            if (offsetX > 10)
                obj_set_sprite_kind((struct TransObj *)scene->heroA, 0);
            else if (offsetX > 4)
                obj_set_sprite_kind((struct TransObj *)scene->heroA, 4);
            else if (offsetX > -5)
                obj_set_sprite_kind((struct TransObj *)scene->heroA, 5);
            else
                obj_set_sprite_kind((struct TransObj *)scene->heroA, 6);
            break;
        }
        step->state++;
    case 4:
        if (obj_anim_e620(scene->banner) == 2) /* banner gone */
        {
            cls = step->klass04;
            cls->fn0C((u8 *)step + cls->thisOffset, 3);
            next = heap_alloc2(8, 1, gTransitionTagPhaz, 0);
            obj_reset_e920(next);
            next->klass04 = (void *)gClassE480;
            scene->step = next;
        }
        break;
    }
    return 1;
}

/* Runs the scene transition's step while obj is active. When the step returns 1 or 2 (the step is
 * over), obj is released (mode 3) and the game's child slot at +0x1E94 gets the next object: a
 * scan-pool child for 1, a fresh E440-class object for 2. Always returns 1. */
s32 transition_spawn_child(struct TransitionStep *obj, u8 *game)
{
    const struct ClassVt *klass;
    void *child;
    s32 stepResult;

    if (obj->unk00 == 0)
    {
        stepResult = transition_scene_step((struct TransScene *)game);
        if (stepResult == 1)
        {
            klass = obj->klass04;
            klass->fn0C((u8 *)obj + klass->thisOffset, 3);
            *(void **)(game + 0x1E94) = transition_children_obj_init_scan_pool(heap_alloc2(0x1C, 1, gTransitionTagPhaz, 0), game);
        }
        else if (stepResult == 2)
        {
            klass = obj->klass04;
            klass->fn0C((u8 *)obj + klass->thisOffset, 3);
            child = heap_alloc2(0x18, 1, gTransitionTagPhaz, 0);
            obj_reset_e920(child);
            ((struct TransitionStep *)child)->klass04 = (void *)gClassE440;
            *(void **)(game + 0x1E94) = child;
        }
    }
    return 1;
}

struct Entry25
{
    u8 filler0[0x25];
    u8 type25;
};

struct PoolGame
{
    u8 filler0[0x1898];
    struct Entry25 *pool[0x100];
};

/* First object of the given kind in the game's object pool, or 0. */
static inline struct Entry25 *pool_find_kind(struct PoolGame *game, u8 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->pool[i] != 0 && game->pool[i]->type25 == kind)
            return game->pool[i];
    }
    return 0;
}

/* Sets up the transition step of class E460 (transition_spawn_child makes it on mode 1): clears
   its fields, finds the scene's pool objects of kind 0xC and 0xD, and shows (sprite_update_cd0)
   each of the nine sprites of the scene's group9 that exists. Returns the step. */
void *transition_children_obj_init_scan_pool(struct TransitionStep *step, u8 *game)
{
    struct Obj9 *group;
    void **sprites;

    step->unk00 = 0;
    step->klass04 = (void *)gClassE460;
    step->unk10 = 0;
    step->unk14 = 0;
    *(void **)&step->filler18 = 0;
    step->unk08 = pool_find_kind((struct PoolGame *)game, 0xC);
    step->child0C = pool_find_kind((struct PoolGame *)game, 0xD);
    group = ((struct TransScene *)game)->group9;
    sprites = &group->unk04;
    if (group->unk04 != 0)
        sprite_update_cd0(group->unk04);
    if (sprites[1] != 0)
        sprite_update_cd0(sprites[1]);
    if (group->unk0C != 0)
        sprite_update_cd0(group->unk0C);
    if (group->unk10 != 0)
        sprite_update_cd0(group->unk10);
    if (group->unk14 != 0)
        sprite_update_cd0(group->unk14);
    if (group->unk18 != 0)
        sprite_update_cd0(group->unk18);
    if (group->unk1C != 0)
        sprite_update_cd0(group->unk1C);
    if (group->unk20 != 0)
        sprite_update_cd0(group->unk20);
    if (group->unk24 != 0)
        sprite_update_cd0(group->unk24);
    return step;
}

/* Transition step of class E460 (set up by transition_children_obj_init_scan_pool) */
struct TransFadeStep
{
    s32 state;
    const struct ClassVt *klass04;
    struct TransChar *objA;     /* the pool object of kind 0xC */
    struct TransChar *objB;     /* the pool object of kind 0xD */
    s32 timer;
    s32 unk14;
    s32 fade;                   /* 8.8 */
};
extern vu16 gBldYShadow; /* shadow of REG_BLDY */

static inline void trans_track_view(struct TransChar *obj, void *view)
{
    s32 y = (s16)view_coord(view, obj->posX) << 8;

    obj->groundY = y;
    if (obj->posY > y)
    {
        obj->posY = y;
        obj->speedX = obj->posX - obj->prevX;
        obj->vspd = y - obj->prevY;
        obj->prevX = obj->posX;
        obj->prevY = y;
    }
    else
    {
        obj_update_speed((struct TransObj *)obj);
    }
}

static inline void trans_fade_step_call(struct TransFadeStep *step)
{
    const struct ClassVt *cls = step->klass04;

    cls->fn0C((u8 *)step + cls->thisOffset, 3);
}

/* Transition step that ends the stage: the heroes walk on until both are 260 px past the camera
   (or, after the last scene, a GrowGroup5 banner grows in), then the screen fades out and in. */
struct TransEndStep
{
    s32 state;
    const struct ClassVt *klass04;
    s32 unk08;
    s32 fade;                   /* 8.8 */
    s32 timer;
    struct GrowGroup5 *group;
};

/* The sprite of a TransChar */
struct TransCharSprite
{
    u8 filler0[0xC];
    u16 unk0C;
};

extern const u8 gTransitionTagClea[];
/* Transition step of class E460, run by the scene transition each frame (returns 1 while it runs, 0 when
   the last scene is done). State 0 waits for the second banner, then starts both heroes and the two
   objects running (65 frames). State 1 keeps them moving and, when the timer runs out, starts the blend
   fade (HBLANK effect). State 2 raises the fade to 0x5000, then frees the scene's objects and either
   ends the transition or sets up the next step (class E4C0). */
s32 transition_children_transition_step_d(struct TransFadeStep *step, struct TransScene *scene)
{
    vu16 *bldReg;
    struct TransitionStep *nextStep;

    switch (step->state)
    {
    case 0:
        scene->flags &= ~1;
        if (obj_timer_e7c8((struct Group9 *)scene->group9) != 2)
            break;
        scene->heroA->klass->fn14((u8 *)scene->heroA + scene->heroA->klass->thisOffset10, (u8 *)scene + 0x1C, scene->unk1CA0, &scene->scrollX, 0xC);
        scene->heroB->klass->fn14((u8 *)scene->heroB + scene->heroB->klass->thisOffset10, (u8 *)scene + 0x840, scene->unk1CA0, &scene->scrollX, 0xC);
        step->objA->klass->fn14((u8 *)step->objA + step->objA->klass->thisOffset10, (u8 *)scene + 0x1C, scene->unk1CA0, &scene->scrollX, 0xC);
        step->objB->klass->fn14((u8 *)step->objB + step->objB->klass->thisOffset10, (u8 *)scene + 0x1C, scene->unk1CA0, &scene->scrollX, 0xC);
        step->timer = 65;
        step->state++;
        break;
    case 1:
        {
            s32 speed = scene->unk1CA0;

            obj_move_by_speed((struct TransObj *)scene->heroA, speed);
        }
        {
            s32 speed = scene->unk1CA0;

            obj_move_by_speed((struct TransObj *)scene->heroB, speed);
        }
        trans_track_view(scene->heroA, (u8 *)scene + 0x1C);
        trans_track_view(scene->heroB, (u8 *)scene + 0x840);
        scene->heroA->klass->fn1C((u8 *)scene->heroA + scene->heroA->klass->thisOffset18, &scene->scrollX);
        scene->heroB->klass->fn1C((u8 *)scene->heroB + scene->heroB->klass->thisOffset18, &scene->scrollX);
        step->objA->klass->fn14((u8 *)step->objA + step->objA->klass->thisOffset10, (u8 *)scene + 0x1C, scene->unk1CA0, &scene->scrollX, 0);
        step->objB->klass->fn14((u8 *)step->objB + step->objB->klass->thisOffset10, (u8 *)scene + 0x1C, scene->unk1CA0, &scene->scrollX, 0);
        if (--step->timer > 0)
            break;
        bldReg = &gBldCntShadow;
        *bldReg = 0xDF;
        bldReg += 2;
        *bldReg = 0x1F;
        step->fade = 0;
        ((struct LineScroll *)gHblankTablePtr)->x = 0;
        REG_IME = 0;
        gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->state++;
        break;
    case 2:
        ((struct LineScroll *)gHblankTablePtr)->x = step->fade >> 8;
        step->fade += 0x200;
        if (step->fade <= 0x5000)
            break;
        scene_free_objects(scene);
        slot_reset(0);
        if (++scene->level > 4)
        {
            bldReg = &gBldYShadow;
            *bldReg = 0;
            trans_fade_step_call(step);
            return 0;
        }
        trans_fade_step_call(step);
        nextStep = heap_alloc2(8, 1, gTransitionTagPhaz, 0);
        obj_reset_e920(nextStep);
        nextStep->klass04 = (void *)gClassE4c0;
        scene->step = nextStep;
        break;
    }
    return 1;
}

s32 transition_step_e(struct TransEndStep *step, struct TransScene *scene)
{
    vu16 *reg;
    s32 distA;
    s32 distB;
    const struct ClassVt *cls;

    switch (step->state)
    {
    case 0:
        if (scene->level > 3)
        {
            ((struct TransCharSprite *)scene->heroA->sprite)->unk0C = 0;
            ((struct TransCharSprite *)scene->heroB->sprite)->unk0C = 0;
            step->group = obj_create_group_e890(heap_alloc2(0x40, 1, gTransitionTagClea, 0));
            step->state = 3;
            break;
        }
        {
            s32 speed = scene->unk1CA0;

            obj_move_by_speed((struct TransObj *)scene->heroA, speed);
        }
        {
            s32 speed = scene->unk1CA0;

            obj_move_by_speed((struct TransObj *)scene->heroB, speed);
        }
        trans_track_view(scene->heroA, (u8 *)scene + 0x1C);
        trans_track_view(scene->heroB, (u8 *)scene + 0x840);
        scene->heroA->klass->fn1C((u8 *)scene->heroA + scene->heroA->klass->thisOffset18, &scene->scrollX);
        scene->heroB->klass->fn1C((u8 *)scene->heroB + scene->heroB->klass->thisOffset18, &scene->scrollX);
        distA = scene->heroA->posX - scene->scrollX;
        distB = scene->heroB->posX - scene->scrollX;
        if (distA <= 0x103FF || distB <= 0x103FF)
            break;
        reg = &gBldCntShadow;
        *reg = 0xDF;
        reg += 2;
        *reg = 0x1F;
        step->fade = 0;
        ((struct LineScroll *)gHblankTablePtr)->x = 0;
        REG_IME = 0;
        gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->state++;
        break;
    case 1:
        ((struct LineScroll *)gHblankTablePtr)->x = step->fade >> 8;
        step->fade += 0x400;
        if (step->fade <= 0x5000)
            break;
        step->timer = 60;
        step->state++;
    case 2:
        if (--step->timer > 0)
            break;
        if (((struct GameModeFlags *)&gGameMode)->bit15)
        {
            vu16 *blend = &gBldCntShadow;

            *blend = 0;
            blend += 2;
            *blend = 0;
        }
        else
        {
            vu16 *shadow = &gBldCntShadow;
            vu16 *io;

            *shadow = 0xDF;
            io = &REG_BLDCNT;
            *io = *shadow;
            shadow += 2;
            *shadow = 0x1F;
            do
            {
                io += 2;
            } while (0);
            *io = *shadow;
        }
        cls = step->klass04;
        cls->fn0C((u8 *)step + cls->thisOffset, 3);
        return 0;
    case 3:
        transition_scene_step(scene);
        if (obj_timer_ea04(step->group) == 0)
            break;
        reg = &gBldCntShadow;
        *reg = 0xDF;
        reg += 2;
        *reg = 0x1F;
        step->fade = 0;
        ((struct LineScroll *)gHblankTablePtr)->x = 0;
        REG_IME = 0;
        gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->state++;
        break;
    case 4:
        transition_scene_step(scene);
        ((struct LineScroll *)gHblankTablePtr)->x = step->fade >> 8;
        step->fade += 0x400;
        if (step->fade > 0x5000)
        {
            step->timer = 60;
            step->state = 2;
        }
        break;
    }
    return 1;
}

/* Sets up a scene transition step object: its class is gClassE4a0, its unk10 starts at 0x7E00 and the
 * rest is cleared. Returns obj. */
struct TransitionStep *obj_init_e4a0(struct TransitionStep *obj)
{
    obj->unk00 = 0;
    obj->klass04 = (void *)gClassE4a0;
    obj->unk08 = 0;
    obj->child0C = 0;
    obj->unk10 = (void *)0x7E00;
    obj->unk14 = 0;
    return obj;
}

/* Switches the object to the E920 release class (its klass04 becomes gReleaseVtableE920) and clears unk00. */
void obj_reset_e920(struct TransitionStep *obj)
{
    obj->klass04 = (void *)gReleaseVtableE920;
    obj->unk00 = 0;
}

/* Releases each of the object's five owned sub-objects that is set, and frees the object's own
 * memory when bit 0 of freeFlags is set. */
void obj_free_slots_flag(struct TransitionStep *obj, u32 freeFlags)
{
    if (obj->unk00 != 0)
        release_obj_131c(obj->unk00);
    if (obj->klass04 != 0)
        release_obj_131c(obj->klass04);
    if (obj->unk08 != 0)
        release_obj_131c(obj->unk08);
    if (obj->child0C != 0)
        release_obj_131c(obj->child0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (freeFlags & 1)
        heap_free_b(obj);
}

/* Runs sprite_update_cd0 on each of the group's nine sprite parts (unk04..unk24) that is set.
 * The counterpart of obj_release_children_9, which releases them instead. */
void obj_free_ptr_fields_d(struct Obj9 *obj)
{
    void **parts = &obj->unk04;

    if (obj->unk04 != 0)
        sprite_update_cd0(obj->unk04);
    if (parts[1] != 0)
        sprite_update_cd0(parts[1]);
    if (obj->unk0C != 0)
        sprite_update_cd0(obj->unk0C);
    if (obj->unk10 != 0)
        sprite_update_cd0(obj->unk10);
    if (obj->unk14 != 0)
        sprite_update_cd0(obj->unk14);
    if (obj->unk18 != 0)
        sprite_update_cd0(obj->unk18);
    if (obj->unk1C != 0)
        sprite_update_cd0(obj->unk1C);
    if (obj->unk20 != 0)
        sprite_update_cd0(obj->unk20);
    if (obj->unk24 != 0)
        sprite_update_cd0(obj->unk24);
}

/* Releases the nine sprite parts of a group (unk04..unk24, a gap at unk00), each one if it is
 * set; with bit 0 of flags the group block itself is freed too. */
void obj_release_children_9(struct Obj9 *obj, u32 flags)
{
    void **p = &obj->unk04;

    if (obj->unk04 != 0)
        release_obj_131c(obj->unk04);
    if (p[1] != 0)
        release_obj_131c(p[1]);
    if (obj->unk0C != 0)
        release_obj_131c(obj->unk0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (obj->unk14 != 0)
        release_obj_131c(obj->unk14);
    if (obj->unk18 != 0)
        release_obj_131c(obj->unk18);
    if (obj->unk1C != 0)
        release_obj_131c(obj->unk1C);
    if (obj->unk20 != 0)
        release_obj_131c(obj->unk20);
    if (obj->unk24 != 0)
        release_obj_131c(obj->unk24);
    if (flags & 1)
        heap_free_b(obj);
}

/* Releases the sprites this object holds: the slots at klass04 and unk08, child0C, unk10 and unk14. */
void obj_free_ptr_fields_a(struct TransitionStep *obj)
{
    void **links = &obj->klass04;

    sprite_update_cd0(obj->klass04);
    sprite_update_cd0(links[1]);
    sprite_update_cd0(obj->child0C);
    sprite_update_cd0(obj->unk10);
    sprite_update_cd0(obj->unk14);
}

/* Releases the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14) that are set, then frees
 * the object itself when flags bit 0 is set. */
void obj_release_children_5(struct TransitionStep *obj, u32 flags)
{
    void **links = &obj->klass04;

    if (obj->klass04 != 0)
        release_obj_131c(obj->klass04);
    if (links[1] != 0)
        release_obj_131c(links[1]);
    if (obj->child0C != 0)
        release_obj_131c(obj->child0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (obj->unk14 != 0)
        release_obj_131c(obj->unk14);
    if (flags & 1)
        heap_free_b(obj);
}

/* Refreshes the sprite of each of the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14)
   with sprite_update_cd0. */
void obj_free_ptr_fields_b(struct TransitionStep *obj)
{
    void **children = &obj->klass04;

    sprite_update_cd0(obj->klass04);
    sprite_update_cd0(children[1]);
    sprite_update_cd0(obj->child0C);
    sprite_update_cd0(obj->unk10);
    sprite_update_cd0(obj->unk14);
}

/* Releases the five child objects of obj (empty slots are skipped). If bit 0 of flags is set,
   obj's own memory is freed too. */
void obj_free_ptr_fields_c(struct TransitionStep *obj, u32 flags)
{
    void **p = &obj->klass04;

    if (obj->klass04 != 0)
        release_obj_131c(obj->klass04);
    if (p[1] != 0)
        release_obj_131c(p[1]);
    if (obj->child0C != 0)
        release_obj_131c(obj->child0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (obj->unk14 != 0)
        release_obj_131c(obj->unk14);
    if (flags & 1)
        heap_free_b(obj);
}

/* Unlinks the child sprite (SpriteEntry flags12 bit 5, SPRITE_ENTRY_UNLINKED) and clears the object's unk1A. */
void obj_set_child_flag20(struct TransitionStep *obj)
{
    ((u8 *)obj->child0C)[0x12] |= 0x20;
    obj->unk1A = 0;
}


/* One object's init data from the level table; obj_init_from_record copies it into the TransObj. */
struct InitRecord
{
    s16 x;      /* pixels; the object keeps 8.8 fixed point */
    s16 y;
    u8 unk4;    /* -> obj->filler27[1] */
    u8 unk5;    /* -> obj->filler27[2] */
    u8 unk6;    /* -> obj->unk26 */
    u8 unk7;    /* sprite bank -> obj->filler27[0] */
    u8 unk8;    /* sprite id (0xFF: none) -> obj->filler27[3] */
    u8 unk9;    /* animation -> obj->filler27[4] */
    u8 unkA;    /* the sprite's unk0E -> obj->filler27[5] */
    u8 unkB;    /* 2-bit value for the sprite's unk1F -> obj->filler27[6] */
    u8 unkC;    /* -> obj->filler25 */
};

struct ChildPtrs
{
    void *c00;
    void *c04;
    void *c08;
    void *c0C;
};

struct ChildRec
{
    void *unk00;
    const void *klass04;
    u8 filler08[0x18 - 0x08];
    const void *vt18;
};

struct TransObj
{
    struct SpriteObj *sprite;
    s32 posX;
    s32 posY;
    s32 prevX;
    s32 prevY;
    s16 speedX;
    u8 filler16[2];
          s16 speedY;
      u8 unk1A;     /* set to 1 (speed down) or 2 (speed up) by obj_add_speed_y */
      u8 unk1B;     /* timer, set to 100 by obj_add_speed_y */
      u16 unk1C;    /* acceleration X per frame */
      u8 filler1E[2];
      u16 unk20;    /* acceleration Y per frame */
      u8 filler22[2];
    u8 state;
    u8 filler25;
    u8 unk26;
    /* copied from the InitRecord by obj_init_from_record, used by obj_create_sprite:
     * [0] sprite bank, [3] sprite id (0xFF: none), [4] animation, [5] the sprite's unk0E,
     * [6] the 2-bit value put in all four fields of the sprite's unk1F; [1], [2] unknown */
    u8 filler27[0x2E - 0x27];
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    const void *behavior;
    union
    {
        struct TransObj *child;
        struct SpriteObj *sprite;
        struct
        {
            s16 kind;
            u16 unk36;
        } pair;
    } slot34;
    union
    {
        u16 half;
        s32 word;
        struct TransObj *child;
    } slot38;
    union
    {
        u16 half;
        s32 word;
        struct TransObj *child;
        struct SpriteObj *sprite;
    } slot3C;
    union
    {
        u16 half;
        struct TransObj *child;
        struct SpriteObj *sprite;
    } slot40;
    s32 unk44;
};

extern const u8 gClassE940[];
extern const u8 gClassE4e0[];
extern const u8 gClassE520[];
extern const u8 gClassE560[];
extern const u8 gClassE5a0[];
extern const u8 gClassE5e0[];
extern const u8 gClassE660[];
extern const u8 gTransitionChildVtableE820[];
extern const u8 gTransitionChildVtableE860[];
extern const u8 gTransitionChildVtableE6a0[];
extern const u8 gTransitionChildVtableE6e0[];
extern const u8 gTransitionChildVtableE720[];
extern const u8 gTransitionChildVtableE760[];
extern const u8 gTransitionChildVtableE8e0[];

/* Adds delta to the counter kept in speedY (it never goes below 0; obj_get_pos18 reads it back).
 * A negative delta sets unk1A to 1 and a positive one sets it to 2, with unk1B set to 100 either way. */
void obj_step_pos18(struct TransObj *obj, s16 delta)
{
    if (obj->speedY + delta < 0)
    {
        obj->speedY = 0;
    }
    else
    {
        obj->speedY = obj->speedY + delta;
    }
    if (delta < 0)
    {
        obj->unk1B = 100;
        obj->unk1A = 1;
    }
    else if (delta > 0)
    {
        obj->unk1B = 100;
        obj->unk1A = 2;
    }
}
/* Returns the object's vertical speed (TransObj.speedY, at +0x18). */
s16 obj_get_pos18(struct TransObj *obj)
{
    return obj->speedY;
}

/* Stores value in speedY, but never a negative one: a negative value is stored as 0. */
void obj_store_nonneg_u16_18(struct TransObj *obj, s16 value)
{
    if (value < 0)
    {
        obj->speedY = 0;
    }
    else
    {
        obj->speedY = value;
    }
}
/* Releases the four child sprites of an object (c00, c04, c08, c0C; the null ones are skipped except
 * c0C), then frees the block itself when flags bit 0 is set. */
void obj_release_children_4(struct ChildPtrs *children, u32 flags)
{
    if (children->c00 != 0)
    {
        release_obj_131c(children->c00);
    }
    if (children->c04 != 0)
    {
        release_obj_131c(children->c04);
    }
    if (children->c08 != 0)
    {
        release_obj_131c(children->c08);
    }
    release_obj_131c(children->c0C);
    if (flags & 1)
    {
        heap_free_b(children);
    }
}

/* Moves a transition object one frame. Mode 3 and 4 hand the frame to the object's behavior (its fn34 or fn3C
 * callback, each on the sub-object at the given offset). Any other mode accelerates the object by its speed
 * (speedX and speedY gain unk1C and unk20 each frame) and moves it, and when it has fallen below the view's
 * bottom edge it is put back on that edge. */
s32 obj_move_dispatch(struct TransObj *obj, struct TileObj *ctx, u16 speed, u32 unused, u8 mode)
{
    const struct ObjClass *klass;
    s32 step = speed;
    s32 viewLimitY;

    if (mode == 3)
    {
        goto call_fn34;
    }
    if (mode == 4)
    {
        goto call_fn3c;
    }
    obj->speedX = obj->speedX + obj->unk1C;
    step = (s16)speed;
    step += obj->unk20;
    obj->speedY = obj->speedY + step;
    obj->posX += obj->speedX;
    obj->posY += obj->speedY;
    viewLimitY = (s32)(view_coord(ctx, obj->posX) << 16) >> 8;
    if (obj->posY > viewLimitY)
    {
        obj->posY = (s32)(view_coord(ctx, obj->posX) << 16) >> 8;
    }
    goto done;

call_fn34:
    klass = obj->behavior;
    klass->fn34((u8 *)obj + klass->thisOffset30);
    goto done;

call_fn3c:
    klass = obj->behavior;
    klass->fn3C((u8 *)obj + klass->thisOffset38);

done:
    return 0;
}

/* Switches obj to the gClassE4e0 class, then resets it. flags bit 0 also frees obj (see obj_reset). */
void set_class_e4e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE4e0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record, sets its behavior to gClassE4e0,
 * stores kind in its slot pair and creates the sprite. Returns obj. */
struct TransObj *set_class_e4e0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->behavior = gClassE4e0;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Empty placeholder method: does nothing. */
void stub_nop_0815fbf4(void)
{
}

/* Frame dispatch for the children of a transition object, by mode. Mode 3 calls the behavior's
 * fn34 on its sub-object (at thisOffset30); mode 4 calls fn3C on the sub-object at thisOffset38
 * and then sets the object's state to 1. Other modes do nothing. */
s32 transition_children_obj_dispatch_by_mode(struct TransObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 mode)
{
    const struct ObjClass *klass;
    void *sub;

    switch (mode)
    {
    case 3:
        klass = obj->behavior;
        sub = (u8 *)obj + klass->thisOffset30;
        klass->fn34(sub);
        break;
    case 4:
        klass = obj->behavior;
        sub = (u8 *)obj + klass->thisOffset38;
        klass->fn3C(sub);
        obj->state = 1;
        break;
    }
    return 0;
}

/* Gives a transition object the class-E560 behaviour table, then resets it with the given flags (see obj_reset). */
void set_class_e560(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE560;
    obj_reset(obj, flags);
}

/* Initialises obj from the init record at recAddr, gives it the class-E560 behaviour table with the given kind, creates its sprite, and returns obj. */
struct TransObj *set_class_e560_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->behavior = gClassE560;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Gives the transition object the E520 behaviour table, then resets it (obj_reset; arg is its flags). */
void set_class_e520(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE520;
    obj_reset(obj, flags);
}

/* Sets up a class E520 transition object from the level record at recAddr, with the given drift
 * speed. Its start position is kept in slot38/slot3C, and the object gets its sprite. */
struct TransObj *set_class_e520_ex(struct TransObj *obj, u32 recAddr, u16 speed)
{
    s32 startX;
    s32 startY;

    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->behavior = gClassE520;
    obj->slot34.pair.kind = speed;
    startX = obj->posX;
    startY = obj->posY;
    obj->slot38.word = startX;
    obj->slot3C.word = startY;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Gives a transition object the E5A0 behavior and resets it with the given flags (see obj_reset). */
void set_class_e5a0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE5a0;
    obj_reset(obj, flags);
}

/* Initialises obj from record, gives it the class-E5A0 behaviour table with the given kind, creates its sprite, and returns obj. */
struct TransObj *set_class_e5a0_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->behavior = gClassE5a0;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Applies a mode change to a transition object: mode 3 runs its class's fn34 hook and sets state 1,
 * mode 4 releases its sprite, mode 0xC sets state 2. Any other mode runs the step for the current
 * state: state 1 puts posY on the ground under posX (view_coord), state 2 sets sprite kind 0x3C and
 * sprite mode 1. Always returns 0. */
s32 obj_set_state_by_mode(struct TransObj *obj, struct TileObj *ctx, u16 speed, u32 unused, u8 mode)
{
    const struct ObjClass *klass;
    struct SpriteObj *sprite;

    switch (mode)
    {
    case 3:
        klass = obj->behavior;
        klass->fn34((u8 *)obj + klass->thisOffset30);
        obj->state = 1;
        break;
    case 4:
        obj_release_sprite(obj);
        break;
    case 0xc:
        obj->state = 2;
        break;
    default:
        switch (obj->state)
        {
        case 0:
            break;
        case 1:
            obj->posY = (s32)(view_coord(ctx, obj->posX) << 16) >> 8;
            break;
        case 2:
            obj_set_sprite_kind(obj, 0x3c);
            sprite = obj_get_sprite(obj);
            ((struct Bits12Field *)&sprite->unk12)->mode = 1;
            break;
        }
    }
    return 0;
}

/* Gives a transition object the E5e0 class and resets it with the given flags (see obj_reset). */
void set_class_e5e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE5e0;
    obj_reset(obj, flags);
}

/* Sets up a transition object from the init record at recAddr, gives it the E5e0 behavior and the sprite
 * kind, then creates its sprite. Returns obj. */
struct TransObj *set_class_e5e0_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->behavior = gClassE5e0;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object's own sprite relative to the camera, then the sprite in its slot34 (the child's sprite) at the same place. */
void transition_children_obj_sync_sprite_pos(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->slot34.sprite != 0)
    {
        obj->slot34.sprite->x = (-cam->x + obj->posX) >> 8;
        obj->slot34.sprite->attr1 = (-cam->y + obj->posY) >> 8;
    }
}

/* Gives the object the E620 class. A child object it already holds is released first, then the
 * object is reset with flags. */
void set_class_e620(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE620;
    if (obj->slot34.child != 0)
    {
        release_obj_131c((struct ObjNode *)obj->slot34.child);
        obj->slot34.child = 0;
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
    other = *(struct TransObj **)(gHblankFxState + 0x1C98);
    if (obj->posX - other->posX < 0)
    {
        behind = 1;
        other->state = 6;
    }
    other = *(struct TransObj **)(gHblankFxState + 0x1C9C);
    if (obj->posX - other->posX < 0)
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
    obj->behavior = gClassE660;
    obj_reset(obj, flags);
}

/* Initialises obj from record, gives it the class-E660 behaviour table with the given kind, sets its state to 1, and returns obj. */
struct TransObj *set_class_e660_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->behavior = gClassE660;
    obj->slot34.pair.kind = kind;
    obj->state = 1;
    return obj;
}

/* Per-frame drift to the left: moves the object by its speed (slot34.pair.kind). Once it is more than
 * 0x2000 left of the scroll position, it wraps back to the right by a random 0x200..0x3FF (8.8 fixed point). */
u32 obj_drift_x(struct TransObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    obj->posX -= obj->slot34.pair.kind;
    if (obj->posX - *scrollX < -0x2000)
    {
        obj->posX += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Finishes a TransObj's sprite: creates it, makes it 320 pixels wide and high when unk26 is 1, puts the
 * object at y 160 (8.8 fixed point, 0xA000), and runs the class's fn34 on its sub-block. */
void obj_finish_sprites(struct TransObj *obj)
{
    const struct ObjClass *cls;

    obj_create_sprite(obj, 0);
    if (obj->unk26 == 1)
    {
        obj_get_sprite(obj)->unk4 = 0x140;
        obj_get_sprite(obj)->unk6 = 0x140;
    }
    obj->posY = 0xA000;
    cls = obj->behavior;
    cls->fn34((u8 *)obj + cls->thisOffset30);
}

/* Gives a transition object the E820 child vtable as its behavior and resets it with the given flags (see obj_reset). */
void set_class_e820(struct TransObj *obj, u32 flags)
{
    obj->behavior = gTransitionChildVtableE820;
    obj_reset(obj, flags);
}

/* Sets up a transition child object from its record and kind: it gets the E820 behavior table, kind goes in
 * slot3C, slot34 and slot38 are cleared, and posX is moved on by a random 0x200-0x3FF px (8.8 fixed point). */
struct TransObj *set_class_e820_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->behavior = gTransitionChildVtableE820;
    obj->slot3C.half = kind;
    obj->slot34.pair.kind = 0;
    obj->slot38.half = 0;
    obj->posX += ((mt19937_next() & 0x1FF) + 0x200) << 8;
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
    obj->behavior = gTransitionChildVtableE860;
    obj_reset(obj, record);
}

/* Initialises obj from its init record, gives it the gTransitionChildVtableE860 class and stores kind in its slot pair. Returns obj. */
struct TransObj *obj_set_class_e860_val(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->behavior = gTransitionChildVtableE860;
    obj->slot34.pair.kind = kind;
    return obj;
}

/* Switches obj to the gClassE8a0 class (sibling of set_class_e380): its child, if it has one, runs its mode-3 handler,
 * then obj is reset with flags. */
void set_class_e8a0(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->behavior = gClassE8a0;
    child = obj->slot34.child;
    if (child != 0)
    {
        const struct ClassVt *vt = child->behavior;

        vt->fn0C((u8 *)child + vt->thisOffset, 3);
    }
    obj_reset(obj, flags);
}

/* Prepares a transform object for drawing by placing its sprite relative to the camera. */
void obj_prepare(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives a transition child object the E6A0 behaviour table, then resets it from animation record `record`. */
void set_class_e6a0(struct TransObj *obj, u32 record)
{
    obj->behavior = gTransitionChildVtableE6a0;
    obj_reset(obj, record);
}

/* Initialises a transition object from its init record, makes it a child with the
 * gTransitionChildVtableE6a0 behavior, stores kind in its slot pair and resets its state. Returns obj. */
struct TransObj *set_class_e6a0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->behavior = gTransitionChildVtableE6a0;
    obj->slot34.pair.kind = kind;
    obj->state = 0;
    return obj;
}

/* Places the object on screen relative to the camera (sprite_set_pos_rel_cam). */
void obj_prepare_2(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives the object the E6E0 transition-child behaviour table, then resets it (obj_reset; flags is its flags). */
void set_class_e6e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gTransitionChildVtableE6e0;
    obj_reset(obj, flags);
}

/* Sets up a transition child from its init record in the level table, gives it the
 * e6e0 behaviour and the given kind, and creates its sprite. An object whose unk26 is 0
 * has its sprite parked at the fixed position 0x120, 0x120. Returns obj. */
struct TransObj *set_class_e6e0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->behavior = gTransitionChildVtableE6e0;
    obj->slot34.pair.kind = kind;
    obj->state = 0;
    obj_create_sprite(obj, 0);
    if (obj->unk26 == 0)
    {
        obj->sprite->unk4 = 0x120;
        obj->sprite->unk6 = 0x120;
    }
    return obj;
}

/* Gives a transition child the E720 class and resets it with the given flags (see obj_reset). */
void set_class_e720(struct TransObj *obj, u32 flags)
{
    obj->behavior = gTransitionChildVtableE720;
    obj_reset(obj, flags);
}

/* Sets up a transition child as class E720 from its init record (record), with kind stored in the
 * pair at slot34. The child starts in state 2 and gets its sprite. Returns obj. */
struct TransObj *set_class_e720_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->behavior = gTransitionChildVtableE720;
    obj->slot34.pair.kind = kind;
    obj->slot34.pair.unk36 = 0;
    obj->slot38.half = 0;
    obj->state = 2;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Moves obj into state 3: sets its speedY to 100, stores -arg in unk20, clears slot38 and the sprite's unk0C. */
void obj_init_state3(struct TransObj *obj, s32 arg)
{
    obj->speedY = 0x64;
    obj->unk20 = -arg;
    obj->slot38.half = 0;
    obj_get_sprite(obj)->unk0C = 0;
    obj->state = 3;
}

/* Sets the object walking toward the lead character (the scene's entry at 0x1C98): it turns to
   face that side at speed 0x200 (or -0x200), stops vertically, and goes into state 1. Its sprite
   is switched to kind 0x16 first if it has one. */
void obj_set_dir_to_char_a(struct TransObj *obj)
{
    struct TransObj *leadChar;

    if (obj_get_sprite(obj) != 0)
    {
        obj_set_sprite_kind(obj, 0x16);
        obj_get_sprite(obj)->unk0C = 0;
    }
    leadChar = *(struct TransObj **)(gHblankFxState + 0x1C98);
    if (obj->posX > leadChar->posX)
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
    obj->behavior = gTransitionChildVtableE760;
    obj_reset(obj, record);
}

/* Initialises a transition child from its init record, with the given kind, and creates its sprite. */
struct TransObj *set_class_e760_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->behavior = gTransitionChildVtableE760;
    obj->slot34.pair.kind = kind;
    obj->slot34.pair.unk36 = 0;
    obj->slot38.half = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object on screen relative to the camera, then copies its position onto its two
 * attached sprites: slot 3C (lowered 8 px below the object's centre) and slot 40 (same as the
 * object's own sprite). */
void obj_sync_sprites_a(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->slot3C.sprite != 0)
    {
        obj->slot3C.sprite->x = (-cam->x + obj->posX) >> 8;
        obj->slot3C.sprite->attr1 = ((-cam->y + obj->slot38.word) >> 8) + 8;
    }
    if (obj->slot40.sprite != 0)
    {
        obj->slot40.sprite->x = obj_get_sprite(obj)->x;
        obj->slot40.sprite->attr1 = obj_get_sprite(obj)->attr1;
    }
}

/* Creates the object's sprite and sets its scale (unk04/unk06, 0x100 = full size) to 0xC0 (three quarters). */
void obj_finish_sprites_c0(struct TransObj *obj)
{
    obj_create_sprite(obj, 0);
    obj_get_sprite(obj)->unk4 = 0xC0;
    obj_get_sprite(obj)->unk6 = 0xC0;
}

/* Switches the object to the gClassE7a0 class: releases its two child
 * objects (slot40, then slot3C) and resets it with the given flags. */
void set_class_e7a0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE7a0;
    if (obj->slot40.child != 0)
    {
        release_obj_131c((struct ObjNode *)obj->slot40.child);
        obj->slot40.child = 0;
    }
    if (obj->slot3C.child != 0)
    {
        release_obj_131c((struct ObjNode *)obj->slot3C.child);
        obj->slot3C.child = 0;
    }
    obj_reset(obj, flags);
}

/* Places the object on screen relative to the camera, then copies its position onto its two attached
 * sprites: slot 40 (same as the object's own sprite) first, then slot 3C (lowered 8 px below the object's
 * centre). The sibling obj_sync_sprites_a does the same two steps in the other order. */
void obj_sync_sprites_b(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->slot40.sprite != 0)
    {
        obj->slot40.sprite->x = obj_get_sprite(obj)->x;
        obj->slot40.sprite->attr1 = obj_get_sprite(obj)->attr1;
    }
    if (obj->slot3C.sprite != 0)
    {
        obj->slot3C.sprite->x = (-cam->x + obj->posX) >> 8;
        obj->slot3C.sprite->attr1 = ((-cam->y + obj->slot38.word) >> 8) + 8;
    }
}

/* Gives obj the gClassE7e0 behaviour: releases its two child objects, then resets it with flags. */
void set_class_e7e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE7e0;
    if (obj->slot40.child != 0)
    {
        release_obj_131c((struct ObjNode *)obj->slot40.child);
        obj->slot40.child = 0;
    }
    if (obj->slot3C.child != 0)
    {
        release_obj_131c((struct ObjNode *)obj->slot3C.child);
        obj->slot3C.child = 0;
    }
    obj_reset(obj, flags);
}

/* Zeroes the u16 at +0x0C of obj's sprite (the field trans_reset_char resets too). */
void clear_child_u16_0c(struct TransObj *obj)
{
    obj->sprite->unk0C = 0;
}

/* Sets the object's horizontal speed from the current level's entry in gSceneLayerSetupTable (unk1C),
 * 0x64 less when filler25 is set, then moves the object to state 2. */
void trans_obj_set_speed_from_level(struct TransObj *obj)
{
    s32 speed;

    if (obj->filler25 == 0)
    {
        speed = gSceneLayerSetupTable[*((u8 *)gHblankFxState + 0x1EA2)].unk1C;
    }
    else
    {
        speed = gSceneLayerSetupTable[*((u8 *)gHblankFxState + 0x1EA2)].unk1C - 0x64;
    }
    obj->speedX = speed;
    obj->state = 2;
}

/* Puts the object on the ground under its x: view_coord gives the height at posX, stored in 8.8 fixed
 * point in both unk44 and posY. Then the state becomes 9. */
void set_pos_from_view_coord(struct TransObj *obj, struct TileObj *view)
{
    s32 ground = (s16)view_coord(view, obj->posX) << 8;

    obj->unk44 = ground;
    obj->posY = ground;
    obj->state = 9;
}

/* Keeps the object on or above the ground height under it (view_coord, in 8.8 fixed point). The ground height
 * is also stored in unk44. If the object has sunk below it, it is snapped up and its speed is set from the move;
 * otherwise the normal speed update runs. */
void obj_update_y_limit(struct TransObj *obj, struct TileObj *view)
{
    s32 ground = (s16)view_coord(view, obj->posX) << 8;

    obj->unk44 = ground;
    if (obj->posY > ground)
    {
        s32 x;

        obj->posY = ground;
        x = obj->posX;
        obj->speedX = x - obj->prevX;
        obj->speedY = ground - obj->prevY;
        obj->prevX = x;
        obj->prevY = ground;
    }
    else
    {
        obj_update_speed(obj);
    }
}

/* Moves the object by its speed, with dy as an extra vertical offset (see obj_move_by_speed). */
void obj_apply_092c(struct TransObj *obj, u32 unused, s32 dy)
{
    obj_move_by_speed(obj, dy);
}

/* Clamps the object's Y position to maxY when it has gone past it (further down the screen); its vertical speed is stopped too. */
void clamp_max_reset_timer(struct TransObj *obj, s32 maxY)
{
    if (obj->posY > maxY)
    {
        obj->posY = maxY;
        obj->speedY = 0;
    }
}

/* Switches obj to the e8e0 class: installs its behaviour table, releases the sprite of its child
   (the child's class gets mode 3 first), then resets the object with flags. */
void set_class_e8e0(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->behavior = gTransitionChildVtableE8e0;
    if (obj->slot3C.child != 0)
    {
        obj_release_sprite(obj->slot3C.child);
        child = obj->slot3C.child;
        if (child != 0)
        {
            const struct ClassVt *vt = child->behavior;

            vt->fn0C((u8 *)child + vt->thisOffset, 3);
        }
    }
    obj_reset(obj, flags);
}

/* Initialises obj as a transition child of the e8e0 class from an init record (obj_init_from_record):
 * slot34 gets kind 0 in its pair's kind and the given kind in unk36, state and the other slots are
 * cleared, then the sprite is created. */
struct TransObj *set_class_e8e0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->behavior = gTransitionChildVtableE8e0;
    obj->state = 0;
    obj->slot34.pair.kind = 0;
    obj->slot34.pair.unk36 = kind;
    obj->slot40.half = 0;
    obj->slot3C.word = 0;
    obj->unk44 = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Starts the transition's child list: allocates its 0x1C-byte table, stores the child scan pool that
 * uses it at game+0x1E94, and frees the previous pool's pointer fields (game+0x1E8C). */
void transition_child_init(u8 *game)
{
    void *table = heap_alloc2(0x1C, 1, gTransitionTagPhaz, 0);

    *(void **)(game + 0x1E94) = transition_children_obj_init_scan_pool(table, game);
    obj_free_ptr_fields_d(*(void **)(game + 0x1E8C));
}

/* Sets the transition's child slot (game+0x1E94) to child; see transition_spawn_child. */
void store_at_1e94(u8 *game, void *child)
{
    *(void **)(game + 0x1E94) = child;
}

struct SceneObj *pool_find_kind1_2(struct GameState *game, s32 kind)
{
    s32 i = 0;
    void **slot = game->objects;
    struct SceneObj *obj;

    /* Returns the first object in the game's object pool (objects, 0x100 slots) whose kind (unk25)
       is kind, or 0 if there is none. */
    for (; i <= 0xFF; i++)
    {
        obj = slot[0];
        if (obj != 0 && obj->unk25 == kind) return obj;
        slot++;
    }
    return 0;
}

/* Spawns an object of the kind described by spec in the first free slot of the game's object pool
   (objects, 0x100 entries), stores it there and returns it. */
void *pool_spawn_by_kind(struct GameState *game, u8 *spec)
{
    s32 i;
    s32 slot;

    for (i = 0; i < 0x100; i++)
    {
        if (game->objects[i] == 0)
        {
            slot = i;
            goto found;
        }
    }
    slot = -1;
found:
    return game->objects[slot] = obj_spawn_by_kind(game, spec);
}

/* Index of the first empty slot in the game's object pool (GameState.objects, 0x100 entries), or -1 if the pool is full. */
s32 pool_first_free_slot_3(struct GameState *game)
{
    s32 slot;

    for (slot = 0; slot < 0x100; slot++)
    {
        if (game->objects[slot] == 0)
            return slot;
    }
    return -1;
}
/*
 * Runs once per frame for the scroll effect: DMA3 copies the hblank line table
 * (gHblankTablePtr, its lines start at +4) into the registers, then calls the scene's
 * frame handler. If the handler returns 0, the transition is over and transition_exit tears it down.
 */
void game_dma3_scroll(struct GameState *gv)
{
    vu32 *dma3;
    u8 *scene;
    u8 *handler;
    u32 done;

    dma3 = (vu32 *)0x040000D4;
    dma3[0] = gv->camY;
    dma3[1] = (u32)gHblankTablePtr + 4;
    dma3[2] = 0x84000140;
    (void)dma3[2];
    scene = *(u8 **)((u8 *)gv + 0x1E94);
    handler = *(u8 **)(scene + 4);
    done = ((u32 (*)(void *, void *))*(void **)(handler + 0x14))(scene + *(s16 *)(handler + 0x10), gv);
    if (done == 0 && gv != NULL)
    {
        transition_exit((struct HblankFxState *)gv, 3);
    }
}

/* Inserts a transition child task at priority kind and sets its class to gClassE430 (the scene's child
 * task class). Returns obj. */
struct ChildRec *init_vt_08cde430(struct ChildRec *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->vt18 = gClassE430;
    return obj;
}

// Empty callback slot: does nothing. Its caller isn't identified yet, so it keeps the address-based name.
void stub_nop_08160640(void)
{
}

/* Release handler for objects of the E920 class: switches the object to gReleaseVtableE920, then
 * frees its memory when flags bit 0 (free) is set. */
void obj_class_e920_free(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Resets a child record and gives it the E440 class (its klass04 vtable pointer). Returns the record. */
struct ChildRec *init_child_e440(struct ChildRec *obj)
{
    obj_reset_e920((struct TransitionStep *)obj);
    obj->klass04 = gClassE440;
    return obj;
}

/* Empty callback: a slot in a handler table that does nothing. */
void stub_nop_0816067c(void)
{
}

/* Destructor for a ChildRec: sets its class to gReleaseVtableE920, then frees the object when flags bit 0 is set. */
void obj_class_e920_free_2(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_081606a0(void)
{
}

/* Resets the child's class to gReleaseVtableE920. When flags bit 0 is set, also frees the child. */
void obj_class_e920_free_3(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Resets a child record and gives it the E480 class (its klass04 vtable pointer). Returns the record. */
struct ChildRec *init_child_e480(struct ChildRec *obj)
{
    obj_reset_e920((struct TransitionStep *)obj);
    obj->klass04 = gClassE480;
    return obj;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_081606dc(void)
{
}

/* Releases a ChildRec: sets its class to gReleaseVtableE920, then frees the object when flags bit 0 is set. */
void obj_class_e920_free_4(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Empty placeholder method: does nothing. */
void stub_nop_08160700(void)
{
}

/* Releases a child record: resets its class pointer (klass04) to gReleaseVtableE920, and frees the
 * record itself when flags bit 0 is set. */
void obj_class_e920_free_5(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Resets a child record and gives it the E4C0 class (its klass04 vtable pointer). Returns the record. */
struct ChildRec *init_child_e4c0(struct ChildRec *child)
{
    obj_reset_e920((struct TransitionStep *)child);
    child->klass04 = gClassE4c0;
    return child;
}

/* Sets up a TransObj from its level-table record: position (8.8 fixed point), speed and state
 * cleared, and the sprite fields copied for obj_create_sprite. */
struct TransObj *obj_init_from_record(struct TransObj *obj, struct InitRecord *recAddr)
{
    struct InitRecord *rec = recAddr;

    obj->behavior = gClassE940;
    obj->posX = obj->prevX = rec->x << 8;
    obj->posY = obj->prevY = rec->y << 8;
    obj->speedX = 0;
    obj->speedY = 0;
    obj->unk1C = 0;
    obj->unk20 = 0;
    obj->state = 0;
    obj->filler25 = rec->unkC;
    obj->unk26 = rec->unk6;
    obj->filler27[0] = rec->unk7;
    obj->filler27[1] = rec->unk4;
    obj->filler27[2] = rec->unk5;
    obj->filler27[3] = rec->unk8;
    obj->filler27[4] = rec->unk9;
    obj->filler27[5] = rec->unkA;
    obj->filler27[6] = rec->unkB;
    obj->sprite = NULL;
    obj->flags2E = 0;
    return obj;
}

/* Creates the object's sprite from its record (filler27) unless it already has one or the record
 * has no sprite (id 0xFF): sets its unk0E and the four unk1F fields, puts it at the object's
 * position in pixels and loads its animation. */
void obj_create_sprite(struct TransObj *obj, u32 unused)
{
    struct SpriteObj *sprite;

    sprite = obj->sprite;
    if (sprite != NULL)
    {
        return;
    }
    if (obj->filler27[3] == 0xFF)
    {
        return;
    }
    obj->sprite = (struct SpriteObj *)create_obj_de4(obj->filler27[0], obj->filler27[3], 0, -1, -1, -1, -1);
    obj->sprite->unkE = obj->filler27[5];
    ((struct Attr1F *)&obj->sprite->flags1F)->f0 = obj->filler27[6];
    ((struct Attr1F *)&obj->sprite->flags1F)->f2 = obj->filler27[6];
    ((struct Attr1F *)&obj->sprite->flags1F)->f4 = obj->filler27[6];
    ((struct Attr1F *)&obj->sprite->flags1F)->f6 = obj->filler27[6];
    obj->sprite->x = obj->posX >> 8;
    obj->sprite->attr1 = obj->posY >> 8;
    /* the last argument is 0: the old, empty sprite pointer */
    obj_load_record((struct RecObj *)obj->sprite, obj->filler27[4], -1, (void (*)(void *, s32))0, (u32)sprite);
}

/* Returns the object's sprite (the unk34 union read as a sprite pointer). */
struct SpriteObj *obj_get_sprite(struct TransObj *obj)
{
    return obj->sprite;
}

/* Releases the object's sprite slots, if it has a sprite. */
void obj_free_sprite_slots(struct TransObj *obj)
{
    if (obj->sprite != 0)
    {
        obj_release_slots((struct ObjNode *)obj->sprite);
    }
}

/* Advances the object's sprite animation, if it has a sprite. */
void obj_update_sprite(struct TransObj *obj)
{
    if (obj->sprite != 0)
    {
        sprite_update_cd0((struct ObjNode *)obj->sprite);
    }
}

/* Empty placeholder callback: does nothing. */
void stub_nop_081608a8(void)
{
}

/* Gives the object the gClassE940 behavior (its class table of callbacks). */
void obj_set_class_e940(struct TransObj *obj)
{
    obj->behavior = gClassE940;
}

/* Loads record `kind` into the object's sprite, unless that record is already the one loaded
 * (sprite->unk21 is the loaded record's group). Objects without a sprite are skipped. */
void obj_set_sprite_kind(struct TransObj *obj, s16 kind)
{
    struct SpriteObj *sprite = obj->sprite;

    if (sprite != 0)
    {
        if (sprite->unk21 != kind)
        {
            obj_load_record((struct RecObj *)sprite, kind, 0, (void (*)(void *, s32))0, 0);
        }
    }
}

/* Places the object's sprite on screen: its world position (posX, posY) minus the camera position, in pixels (>> 8). */
void sprite_set_pos_rel_cam(struct TransObj *obj, struct CamPos *cam)
{
    if (obj->sprite != 0)
    {
        obj->sprite->x = (-cam->x + obj->posX) >> 8;
        obj->sprite->attr1 = (-cam->y + obj->posY) >> 8;
    }
}

/* Sets speedX/speedY to how far the object moved since the last call (posX/posY minus prevX/prevY),
 * then saves its current position as the new prevX/prevY. */
void obj_update_speed(struct TransObj *obj)
{
    s32 x = obj->posX;
    s32 y;

    obj->speedX = x - obj->prevX;
    y = obj->posY;
    obj->speedY = y - obj->prevY;
    obj->prevX = x;
    obj->prevY = y;
}

/* Advances obj by one frame of its speed: posX by speedX, and posY by speedY plus the extra vertical
 * offset extraY (in the object's fixed-point units). */
void obj_move_by_speed(struct TransObj *obj, s32 extraY)
{
    obj->posX += obj->speedX;
    obj->posY = obj->posY + obj->speedY + extraY;
}

/* Frees the object's sprite (its list entry and slots, via release_obj_131c) and clears the pointer. Objects without a sprite are skipped. */
void obj_release_sprite(struct TransObj *obj)
{
    if (obj->sprite != 0)
    {
        release_obj_131c((struct ObjNode *)obj->sprite);
        obj->sprite = 0;
    }
}

/* Resets obj to the class-E940 behaviour table and releases its sprite; when flags bit 0 is set, also frees the object. */
void obj_reset(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE940;
    obj_release_sprite(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Clears bit 1 (0x2) of the object's flags2E. obj_bit2e_set sets the same bit. */
void obj_bit2e_ops(struct TransObj *obj)
{
    obj->flags2E &= 0xFD;
}

/* Sets bit 1 (0x2) of the object's flags2E. obj_bit2e_ops clears it, obj_bit2e_test reads it. */
void obj_bit2e_set(struct TransObj *obj)
{
    obj->flags2E |= 2;
}

/* Returns the object's flags2E bit 1 (0x2), which obj_bit2e_set sets and obj_bit2e_ops clears. */
u8 obj_bit2e_test(struct TransObj *obj)
{
    return obj->flags2E & 2;
}

/* Clears bit 0 (0x1) of the object's flags2E (the "near the screen" flag). obj_near_flag_set sets it, obj_near_flag_test reads it. */
void obj_near_flag_clear(struct TransObj *obj)
{
    obj->flags2E &= 0xFE;
}

/* Sets bit 0 (near the screen) of the object's flags2E. obj_near_flag_clear clears it, obj_near_flag_test reads it. */
void obj_near_flag_set(struct TransObj *obj)
{
    obj->flags2E |= 1;
}

/* Returns bit 0 (0x1) of the object's flags2E: set while the object is near the screen (obj_near_flag_set sets it, obj_near_flag_clear clears it). */
u32 obj_near_flag_test(struct TransObj *obj)
{
    return obj->flags2E & 1;
}
