/* The picture that zooms in and spins on BG2. */

#include <string.h>
#include "global.h"
#include "battle/battle_engine.h"
#include "battle/tile_window.h"
#include "effect/zoom_spin.h"
#include "struct/battle_work.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/ram_routines.h"

/* A halfword of an OAM entry copied as a whole (e.g. attr1). */
struct OamHalf
{
    u16 v;
} __attribute__((packed, aligned(2)));

/* An entry of the OAM buffer. The affine matrices lie in the last halfwords of four entries each. */
struct OamEntry
{
    u16 attr0;
    struct OamHalf attr1;
    u16 attr2;
    u16 affine;
};

extern u8 gPaletteGrayPink[];
extern const u32 gTileBlock5x2Table[];
extern const u8 gSpriteHalfSizes[];

/* Puts the pattern of gTileBlock5x2Table on BG2, in palette 8. */
void zoom_spin_load_bg2(s32 n)
{
    /* the shadows of BG2CNT (REG_BUF_BG2CNT), BG2HOFS and BG2VOFS */
    s32 i;

    REG_BUF_BG2CNT = BGCNT_SCREENBASE(30) | BGCNT_CHARBASE(1) | BGCNT_PRIORITY(0);
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 8;
    /* two tilemap entries per word */
    for (i = 0; i < 0x150; i++)
    {
        struct BattleWork *work = gWorkBuf;
        u32 off = i * 4;
        u8 *map = (u8 *)&work->flee;

        *(u32 *)(map + off) = gTileBlock5x2Table[i] + ((TILEMAP_PALETTE(8) << 16) | TILEMAP_PALETTE(8));
    }
    dma_copy_or_queue(WORK_TILES, BG_MAP(30), 0x150 * sizeof(u32), 0x20, 0);
    MEM_COPY(gPaletteGrayPink, BG_PALETTE(8), 0x20);
    gSys.bgPalDirty = 0xFFFF;
    gSys.palMask = -1; /* reload every palette */
}

/* The screen turns around its middle line like a page, to one side for n > 0 and back for n < 0; n is the
 * speed. */
struct TaskNode *zoom_spin_start(s32 n)
{
    struct TaskNode *task;

    zoom_spin_load_bg2(n);
    gWorld->savedIrq = gSys.irqCallback;
    set_irq_callback(2, zoom_spin_vblank);
    gWorld->displayFlags.lineBuffer = 0;
    task = late_task_add(zoom_spin_task, NULL);
    task->x = (n > 0) ? 0 : 0x4000;
    task->y = n;
    if (n < 0)
        task->index = 0x43;
    else
        task->index = 0x34;
    zoom_spin_task(task);
    return task;
}

#define SCROLL_LINE_SIZE 0x10

/* Loads the scroll registers of the first line, the HBlank DMA those of the others. */
void zoom_spin_vblank(void)
{
    if (gWorld->savedIrq != NULL)
        gWorld->savedIrq();
    MEM_COPY(gWorkBuf->lines.scroll[gWorld->displayFlags.lineBuffer], (u8 *)REG_ADDR_BG0HOFS,
             SCROLL_LINE_SIZE);
    DmaStop(0);
    DmaSet(0, gWorkBuf->lines.scroll[gWorld->displayFlags.lineBuffer], REG_ADDR_BG0HOFS,
           DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, SCROLL_LINE_SIZE / 4));
}

/* Puts the scroll registers back. */
void zoom_spin_end_vblank(void)
{
    DmaStop(0);
    set_irq_callback(2, gWorld->savedIrq);
    REG_BUF_BG2VOFS = 0;
    tile_window_load_frames(gWorld->tileWindow);
    gWorld->savedIrq = NULL;
    REG_BG0HOFS = REG_BUF_BG0HOFS;
    REG_BG1HOFS = REG_BUF_BG1HOFS;
    REG_BG2HOFS = REG_BUF_BG2HOFS;
    REG_BG3HOFS = REG_BUF_BG3HOFS;
    REG_BG0VOFS = REG_BUF_BG0VOFS;
    REG_BG1VOFS = REG_BUF_BG1VOFS;
    REG_BG2VOFS = REG_BUF_BG2VOFS;
    REG_BG3VOFS = REG_BUF_BG3VOFS;
}

#define SET_SCALE(matrix, scaleX, scaleY)        \
    {                                            \
        struct OamAffineParams *affine = matrix; \
                                                 \
        affine->pa = scaleX;                     \
        affine->pb = 0;                          \
        affine->pc = 0;                          \
        affine->pd = scaleY;                     \
    }

/* Turns and squeezes the sprites of the OAM buffer with the background: `centre` is where line 80 goes,
 * `slope` the height of a line there. */
#define ZOOM_SPRITES(lineStep, centre, slope)                                                      \
    {                                                                                              \
        s32 k;                                                                                     \
        u16 scale;                                                                                 \
        u16 oldY; /* old Y of the sprite, not used */                                              \
        struct OamHalf attr1;                                                                      \
        s32 dy;                                                                                    \
        s32 y;                                                                                     \
                                                                                                   \
        scale = (lineStep) + 0x100;                                                                \
        SET_SCALE(OAM_AFFINE(28), 0x100, scale);                                                   \
        SET_SCALE(OAM_AFFINE(29), -0x100, scale);                                                  \
        SET_SCALE(OAM_AFFINE(30), 0x100, -scale);                                                  \
        SET_SCALE(OAM_AFFINE(31), -0x100, -scale);                                                 \
        for (k = 127; k >= 0; k--)                                                                 \
        {                                                                                          \
            memcpy(halfSizes, gSpriteHalfSizes, sizeof halfSizes);                                 \
            attr1 = oam->attr1;                                                                    \
            half = halfSizes[(attr1.v >> 14) | ((oam->attr0 >> 14) << 2)];                         \
            attr0 = oam->attr0;                                                                    \
            mode = oam->attr0 & OAM_AFFINE_DOUBLE;                                                 \
            if (mode != OAM_HIDDEN)                                                                \
            {                                                                                      \
                if (mode == OAM_AFFINE_DOUBLE)                                                     \
                    half *= 2;                                                                     \
                oldY = attr0 & 0xFF;                                                               \
                dy = 0x50 - ((attr0 & 0xFF) + half);                                               \
                y = (centre) - (dy * (slope)) / 0x100 - half;                                      \
                if (mode != 0)                                                                     \
                {                                                                                  \
                    oam->attr0 = (attr0 & 0xFF00) | OAM_Y(y);                                      \
                    matrix = &oamBase[((attr1.v >> 9) & 0x1F) * 4];                                \
                    matrix[3].affine = matrix[3].affine * scale / 0x100;                           \
                }                                                                                  \
                else                                                                               \
                {                                                                                  \
                    oam->attr0 = (attr0 & 0xFF00) | OAM_Y(y) | OAM_AFFINE_ON;                      \
                    size = attr1.v & 0x3000;                                                       \
                    oam->attr1.v = (attr1.v & 0xCFFF) + (size >> 3) + 0x3800 - ((size >> 12) & 1); \
                }                                                                                  \
            }                                                                                      \
            oam++;                                                                                 \
        }                                                                                          \
    }

/* One line of the scroll table: the layers whose bit is set in `layers` are moved by shift, the others are
 * off the map. */
#define SCROLL_LINE(layers)                                               \
    {                                                                     \
        vofs = ((layers) & 1) ? (shift + vofs0) & 0xFFFF : 0x1000 - line; \
        dst[0] = (vofs << 16) | hofs0;                                    \
        vofs = ((layers) & 2) ? (shift + vofs1) & 0xFFFF : 0x1000 - line; \
        dst[1] = (vofs << 16) | hofs1;                                    \
        vofs = ((layers) & 4) ? (shift + vofs2) & 0xFFFF : 0x1000 - line; \
        dst[2] = (vofs << 16) | hofs2;                                    \
        vofs = ((layers) & 8) ? (shift + vofs3) & 0xFFFF : 0x1000 - line; \
        dst[3] = (vofs << 16) | hofs3;                                    \
        dst += 4;                                                         \
    }

/* Sets the scroll offsets of each line so that the layers shrink to the middle: the layers of index bits
 * 0-3 above `rows`, those of bits 4-7 below. The sprites are moved and squeezed with them. */
void zoom_spin_task(struct TaskNode *task)
{
    u8 halfSizes[12];
    s32 upperLayers;
    s32 lowerLayers;
    s32 speed;
    s32 angle;
    s32 sine;
    s32 cosine;
    s32 top;
    s32 rows;
    s32 upperStep;
    s32 lowerStep;
    u32 *dst;
    u32 hofs0;
    u32 hofs1;
    u32 hofs2;
    u32 hofs3;
    u32 vofs0;
    u32 vofs1;
    u32 vofs2;
    u32 vofs3;
    s32 shift;
    s32 line;
    u32 vofs;
    struct OamEntry *oamBase;
    struct OamEntry *oam;
    u32 attr0;
    u16 size;
    s32 half;
    u16 mode;
    struct OamEntry *matrix;

    gWorld->displayFlags.lineBuffer ^= 1;
    upperLayers = task->index;
    lowerLayers = task->index >> 4;
    speed = task->y;
    task->x += speed;
    angle = task->x / 0x100;
    if ((speed > 0 && angle > 0x3F) || (speed < 0 && angle <= 0))
    {
        set_irq_callback(2, zoom_spin_end_vblank);
        task->fn = NULL;
        return;
    }
    sine = gSineTable[angle & 0xFF] / 64;
    cosine = gCosineTable[angle & 0xFF] / 64;
    top = ((0x100 - cosine - sine) * 0x50) / 0x100;
    rows = ((cosine + 0x100 - sine) * 0x50) / 0x100;
    upperStep = DIV(0x10000, cosine) - 0x100;
    dst = (u32 *)gWorkBuf->lines.scroll[gWorld->displayFlags.lineBuffer];
    hofs0 = REG_BUF_BG0HOFS;
    hofs1 = REG_BUF_BG1HOFS;
    hofs2 = REG_BUF_BG2HOFS;
    hofs3 = REG_BUF_BG3HOFS;
    vofs0 = REG_BUF_BG0VOFS;
    vofs1 = REG_BUF_BG1VOFS;
    vofs2 = REG_BUF_BG2VOFS;
    vofs3 = REG_BUF_BG3VOFS;
    for (line = 0; line < rows; line++)
    {
        shift = ((line - top) * upperStep) / 0x100 - top;
        SCROLL_LINE(upperLayers);
    }
    lowerStep = DIV(0x10000, sine) - 0x100;
    for (; line < SCREEN_HEIGHT; line++)
    {
        shift = ((line - rows) * lowerStep) / 0x100 - rows;
        SCROLL_LINE(lowerLayers);
    }
    oamBase = (struct OamEntry *)gSys.oam[gSys.oamBank];
    oam = oamBase;
    if (speed > 0)
        ZOOM_SPRITES(lowerStep, ((cosine + 0x100) * 0x50) / 0x100, sine)
    else
        ZOOM_SPRITES(upperStep, ((0x100 - sine) * 0x50) / 0x100, cosine)
}

/* The same with the layers of the two pages swapped. */
struct TaskNode *zoom_spin_start_swapped(s32 dir)
{
    struct TaskNode *task = zoom_spin_start(dir);

    if (dir < 0)
        task->index = 0x34;
    else
        task->index = 0x43;
    return task;
}
