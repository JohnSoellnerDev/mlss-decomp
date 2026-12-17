#include "global.h"
#include "struct/game_state.h"
#include "struct/char_obj.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sub_obj.h"
#include "struct/class_vt.h"
#include "struct/sprite.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/cam_obj.h"

extern struct Sys gSys;

struct CamPos;

struct ObjBit5
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct SceneObj
{
    struct ObjCore *core;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    s16 unk14;
    u8 filler16[2];
    s16 unk18;
    u8 filler1A[2];
    u16 unk1C;
    u8 filler1E[6];
    u8 unk24;
    u8 unk25;
    u8 unk26;
    u8 filler27;
    u8 unk28;
    u8 unk29;
    u8 filler2A[6];
    const void *unk30;      /* class table (gClassE280, gClassE2c0, ...): picks the object's behaviour */
    u16 unk34;
    u16 unk36;
    u32 unk38;
    struct SceneObj *unk3C;
    struct SubObj *unk40;   /* sub-sprite object from create_obj_de4, released on reset */
    s32 unk44;
};

struct Pair
{
    s32 unk00;
    s32 unk04;
};


/* The transition scene (transition_scene_init builds it, transition_exit tears it down) and its
   water effect (gUnk_03001020 points at the scene): below the water line the hblank handlers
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

struct ClassObj
{
    u8 filler0[4];
    const void *unk04;
    s32 unk08;
    u8 filler0C[8];
    s32 unk14;
    const void *unk18;
};

extern const u8 gClassE400[];
extern const u8 gTransitionClassDec0[];
extern const u8 gTransitionClassDf20[];
extern const u8 gTransitionClassDf60[];
extern const u8 gSceneDisplayClass[];
extern u16 gUnk_02000004;
extern void *gUnk_0300101C;
extern u8 *gUnk_03001020;
extern const u8 gClassE420[];

struct SceneVt
{
    u8 filler0[0x10];
    s16 unk10;
    u8 filler12[2];
    s32 (*unk14)(void *, void *);
};

struct NewObj
{
    u8 filler0[4];
    const struct SceneVt *unk04;
};

struct LineTables
{
    u32 unk0;
    u16 unk4[0xE4];    /* per scanline: REG_WIN0H */
    u16 unk1CC[0xE4];  /* per scanline: backdrop colour (BG palette entry 0) */
};

extern u16 gUnk_02000048[];
extern vu16 gUnk_02000050; /* shadow of REG_BLDCNT */
extern u8 *gUnk_03001014;
extern struct GameState *gGamePtr;
extern const struct SceneStateEntry gSceneStateTable_083CCAC0[];

extern const u8 gClassE280[];
extern const u8 gClassE2c0[];
extern const u8 gClassE3c0[];

void cpu_fast_set(const void *src, void *dst, u32 control);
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
extern const u8 gSceneTilemap[];
extern const u8 gUnk_08002D2C[];
extern const u8 gClassE430[];
extern const u8 gClassE4c0[];
extern const u8 gHeapTagOtkd[];
extern const u8 gHeapTagWork[];
extern const u8 gHeapTagLigh[];
extern const u8 gHeapTagScor[];
extern const u8 gHeapTagHbwk[];
extern const u8 gHeapTagPhaz[];
extern const struct SceneStateEntry gSceneLayerSetupTable[];
extern void (*gUnk_03000C84)(const void *src, void *dst);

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
   the blend per scanline from gUnk_0300101C. */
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

    dma3_copy_tilemap((struct TileObj *)(gUnk_03001020 + 0x1C));
    dma3_copy_tilemap((struct TileObj *)(gUnk_03001020 + 0x840));
    dma3_copy_tilemap((struct TileObj *)(gUnk_03001020 + 0x1064));
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0;
    gSys.bgPalDirty |= 0xF;
    fx = (struct HblankFxState *)gUnk_03001020;
    if (fx->unk1CC2 != 0)
    {
        fx->unk1E84 += 2;
        table = (struct HblankTable *)gUnk_0300101C;
        table->unk0 = ((gSineTable[(fx->unk1E84 / 2) & 0xFF] / 64) * 2 + (fx->unk1CC2 << 8)) >> 8;
        phase = fx->unk1E84;
        for (line = table->unk0; line < 0xA0; line++)
        {
            ((struct HblankFxState *)gUnk_03001020)->unk1D44[line] = (gCosineTable[phase & 0xFF] / 64) >> 8;
            phase++;
        }
    }
}

extern u8 *gUnk_03001020;
/*
 * HBlank handler for the water scene: below the water line it DMAs the dark palette into BG
 * palette RAM and adds the line's wave offset to BG1's scroll. BG2 gets a flat scroll, or
 * (camera unk528 bit 0) its per-line scroll and blend from gUnk_0300101C. Like
 * irq_hblank_fx_blend without the letterbox bars.
 */
void irq_hblank_fx_bg(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        struct HblankFxState *fx = (struct HblankFxState *)gUnk_03001020;

        if (fx->unk1CC2 != 0 && scanline >= ((struct HblankTable *)gUnk_0300101C)->unk0)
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
        if (((((struct HblankFxState *)gUnk_03001020)->unk1CBC[0x528] ^ 1) & 1) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = ((struct HblankTable *)gUnk_0300101C)->lines[scanline].unk0;
            REG_BG2VOFS = ((struct HblankTable *)gUnk_0300101C)->lines[scanline].unk2;
            REG_BLDALPHA = ((struct HblankTable *)gUnk_0300101C)->lines[scanline].unk4;
        }
    }
}

/*
 * HBlank handler for the water scene with letterbox bars: below the water line it DMAs the dark
 * palette into BG palette RAM and adds the line's wave offset to BG1's scroll. The top and bottom
 * gUnk_0300101C->unk2 lines are blacked out (brightness decrease, full strength); in between, BG2
 * gets a flat scroll, or (camera unk528 bit 0) its per-line scroll and an alpha blend over the rest.
 */
void irq_hblank_fx_blend(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < 0xA0)
    {
        struct HblankFxState *fx = (struct HblankFxState *)gUnk_03001020;

        if (fx->unk1CC2 != 0 && scanline >= ((struct HblankTable *)gUnk_0300101C)->unk0)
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
        if (scanline <= (s16)((struct HblankTable *)gUnk_0300101C)->unk2)
        {
            REG_BLDCNT = 0xDF; /* everything, brightness decrease */
            REG_BLDY = 0x1F;
        }
        else if (scanline > 0xA0 - (s16)((struct HblankTable *)gUnk_0300101C)->unk2)
        {
            REG_BLDCNT = 0xDF;
            REG_BLDY = 0x1F;
        }
        else if (((((struct HblankFxState *)gUnk_03001020)->unk1CBC[0x528] ^ 1) & 1) != 0)
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 0x80 - scanline;
        }
        else
        {
            REG_BG2HOFS = ((struct HblankTable *)gUnk_0300101C)->lines[scanline].unk0;
            REG_BG2VOFS = ((struct HblankTable *)gUnk_0300101C)->lines[scanline].unk2;
            REG_BLDALPHA = ((struct HblankTable *)gUnk_0300101C)->lines[scanline].unk4;
            REG_BLDCNT = 0x1F44; /* BG2 alpha-blended over BG0-3 and OBJ */
        }
    }
}

/*
 * Tests whether the boxes of two scene objects overlap. Each box is centred on the object's
 * position (x at unk04, y at unk08, 24.8 fixed point) and is unk28 wide and unk29 high. Returns 1
 * when they overlap, 0 when they are apart on either axis.
 */
u32 obj_overlap_box(struct SceneObj *a, struct SceneObj *b)
{
    s32 halfWidthA;
    s32 halfHeightA;
    s32 halfWidthB;
    s32 halfHeightB;
    s16 topA;
    s16 topB;
    s32 dx;
    s32 dy;

    halfWidthA = a->unk28 >> 1;
    halfHeightA = a->unk29 >> 1;
    halfWidthB = b->unk28 >> 1;
    halfHeightB = b->unk29 >> 1;
    dx = ((u32)((a->unk04 > b->unk04) ? a->unk04 - b->unk04
              : (a->unk04 < b->unk04) ? b->unk04 - a->unk04 : 0) << 8) >> 16;
    topA = (a->unk08 >> 8) - halfHeightA;
    topB = (b->unk08 >> 8) - halfHeightB;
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
    struct ClassObj *task = heap_alloc2(0x1C, 1, gHeapTagOtkd, 0);

    ((void (*)(void *, u8, const void *))task_insert)(task, 8, gHeapTagOtkd);
    task->unk18 = gClassE430;
    *slot = task;
    task->unk14 = (s32)scene;
}

/* creates the transition scene's class gClassE4c0 object into *slot */
static inline void transition_phaz_create(void **slot)
{
    struct ClassObj *obj = heap_alloc2(8, 1, gHeapTagPhaz, 0);

    obj_reset_e920((struct Obj *)obj);
    obj->unk04 = gClassE4c0;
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
    gUnk_03001020 = (u8 *)game;

    {
        vu16 *p = &gUnk_02000050;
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

    src = gUnk_08002D2C + 0x81F4;
    buf = heap_alloc(read_varlen_plus1((u8 *)src), 1, gHeapTagWork, 0);
    gUnk_03000C84(src, buf);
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
    gUnk_0300101C = (struct HblankTable *)heap_alloc_raw(1, 0x504, gHeapTagHbwk);
    transition_phaz_create(&((struct HblankFxState *)game)->unk1E94);
    for (k = 0; k < 0xA0; k++)
    {
        ((struct HblankTable *)gUnk_0300101C)->lines[k].unk0 = 0;
        ((struct HblankTable *)gUnk_0300101C)->lines[k].unk2 = 0x80;
        ((struct HblankTable *)gUnk_0300101C)->lines[k].unk4 = 0;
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
    gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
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
    heap_free(gUnk_0300101C);
    gSys.bgPalDirty = 0xFFFF;
    ((struct ObjBit5 *)((u8 *)&gSys + 0x888))->bit5 = 0;
    set_flags_2_3((u8 *)scene->unk14);
    obj_run_callbacks();
    obj_free_tiles((struct TileObj *)scene->unk1C[2], 2);
    obj_free_tiles((struct TileObj *)scene->unk1C[1], 2);
    obj_free_tiles((struct TileObj *)scene->unk1C[0], 2);
    task_remove((struct ListNode *)scene, task);
}
