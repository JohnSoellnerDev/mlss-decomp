/* The page turn: the screen folds over to the pattern on BG2 and back, line by line. */

#include <string.h>

#include "global.h"
#include "battle/battle_engine.h"
#include "battle/tile_window.h"
#include "effect/page_turn.h"
#include "gba/oam.h"
#include "struct/actor.h"
#include "struct/battle_work.h"
#include "struct/map_units.h"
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

/* The tile map of the page: 21 rows, two entries in a word */
#define PAGE_MAP_WORDS (21 * 32 / 2)

extern u8 gPaletteGrayPink[];
extern const u32 gTileBlock5x2Table[];
extern const u8 gSpriteHalfSizes[];

/* Puts the pattern of gTileBlock5x2Table on BG2, in palette 8. */
void page_turn_load_bg2(void)
{
    s32 i;

    REG_BUF_BG2CNT = BGCNT_SCREENBASE(30) | BGCNT_CHARBASE(1) | BGCNT_PRIORITY(0);
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 8;

    for (i = 0; i < PAGE_MAP_WORDS; i++)
    {
        struct BattleWork *work = gWorkBuf;
        u32 offset = i * sizeof(u32);
        u8 *map = (u8 *)&work->flee; /* WORK_TILES */

        *(u32 *)(map + offset) = gTileBlock5x2Table[i] + TWICE(TILEMAP_PALETTE(8));
    }

    dma_copy_or_queue(WORK_TILES, BG_MAP(30), PAGE_MAP_WORDS * sizeof(u32), 32, DMA_NEXT_VBLANK);
    MEM_COPY(gPaletteGrayPink, BG_PALETTE(8), PALETTE_SIZE);
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.palMask = -1; /* reload every palette */
}

/* TaskNode.index of the task: the layers of the page above the edge and of the one below it */
#define PAGES(upper, lower) ((upper) | ((lower) << 4))
#define BG_LAYER(n)         (1 << (n))

/* The screen turns around its middle line like a page, to one side for n > 0 and back for n < 0; n is the
 * speed. */
struct TaskNode *page_turn_start(s32 n)
{
    struct TaskNode *task;

    page_turn_load_bg2();
    gWorld->savedIrq = gSys.irqCallback;
    set_irq_callback(IRQ_SLOT_VBLANK, page_turn_vblank);
    gWorld->displayFlags.lineBuffer = 0;
    task = late_task_add(page_turn_task, NULL);
    task->x = (n > 0) ? 0 : ANGLE_TO_SPIN(64);
    task->y = n;

    if (n < 0)
        task->index = PAGES(BG_LAYER(0) | BG_LAYER(1), BG_LAYER(2));
    else
        task->index = PAGES(BG_LAYER(2), BG_LAYER(0) | BG_LAYER(1));

    page_turn_task(task);
    return task;
}

#define SCROLL_LINE_SIZE 0x10

/* Loads the scroll registers of the first line, the HBlank DMA those of the others. */
void page_turn_vblank(void)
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
void page_turn_end_vblank(void)
{
    DmaStop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, gWorld->savedIrq);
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
#define ZOOM_SPRITES(lineStep, centre, slope)                                                     \
    {                                                                                             \
        s32 k;                                                                                    \
        u16 scale;                                                                                \
        u16 oldY; /* not used */                                                                  \
        struct OamHalf attr1;                                                                     \
        s32 dy;                                                                                   \
        s32 y;                                                                                    \
                                                                                                  \
        scale = (lineStep) + FIXED(1);                                                            \
        SET_SCALE(OAM_AFFINE(28), FIXED(1), scale);                                               \
        SET_SCALE(OAM_AFFINE(29), -FIXED(1), scale);                                              \
        SET_SCALE(OAM_AFFINE(30), FIXED(1), -scale);                                              \
        SET_SCALE(OAM_AFFINE(31), -FIXED(1), -scale);                                             \
                                                                                                  \
        for (k = 127; k >= 0; k--)                                                                \
        {                                                                                         \
            memcpy(halfSizes, gSpriteHalfSizes, sizeof halfSizes);                                \
            attr1 = oam->attr1;                                                                   \
            half = halfSizes[(attr1.v >> 14) | ((oam->attr0 >> 14) << 2)];                        \
            attr0 = oam->attr0;                                                                   \
                                                                                                  \
            mode = oam->attr0 & OAM_AFFINE_DOUBLE;                                                \
            if (mode != OAM_HIDDEN)                                                               \
            {                                                                                     \
                if (mode == OAM_AFFINE_DOUBLE)                                                    \
                    half *= 2;                                                                    \
                                                                                                  \
                oldY = attr0 & 0xFF;                                                              \
                dy = SCREEN_HEIGHT / 2 - ((attr0 & 0xFF) + half);                                 \
                y = (centre) - (dy * (slope)) / 256 - half;                                       \
                                                                                                  \
                if (mode != 0)                                                                    \
                {                                                                                 \
                    oam->attr0 = OAM_WITHOUT_Y(attr0) | OAM_Y(y);                                 \
                    matrix = &oamBase[((attr1.v >> 9) & 0x1F) * 4];                               \
                    matrix[3].affine = matrix[3].affine * scale / 256;                            \
                }                                                                                 \
                else                                                                              \
                {                                                                                 \
                    oam->attr0 = OAM_WITHOUT_Y(attr0) | OAM_Y(y) | OAM_AFFINE_ON;                 \
                                                                                                  \
                    /* the matrix for its flips; a flipped one is drawn one pixel to the right */ \
                    flips = attr1.v & (OAM_HFLIP | OAM_VFLIP);                                    \
                    oam->attr1.v = (attr1.v & ALL_BUT(OAM_HFLIP | OAM_VFLIP)) + (flips >> 3) +    \
                                   OAM_MATRIX(28) - ((flips / OAM_HFLIP) & 1);                    \
                }                                                                                 \
            }                                                                                     \
                                                                                                  \
            oam++;                                                                                \
        }                                                                                         \
    }

#define NO_LINE 0x1000

/* One line of the scroll table: the layers whose bit is set in `layers` are moved by shift, the others are
 * off the map. */
#define SCROLL_LINE(layers)                                                          \
    {                                                                                \
        vofs = ((layers) & BG_LAYER(0)) ? (shift + vofs0) & 0xFFFF : NO_LINE - line; \
        dst[0] = (vofs << 16) | hofs0;                                               \
        vofs = ((layers) & BG_LAYER(1)) ? (shift + vofs1) & 0xFFFF : NO_LINE - line; \
        dst[1] = (vofs << 16) | hofs1;                                               \
        vofs = ((layers) & BG_LAYER(2)) ? (shift + vofs2) & 0xFFFF : NO_LINE - line; \
        dst[2] = (vofs << 16) | hofs2;                                               \
        vofs = ((layers) & BG_LAYER(3)) ? (shift + vofs3) & 0xFFFF : NO_LINE - line; \
        dst[3] = (vofs << 16) | hofs3;                                               \
        dst += 4;                                                                    \
    }

/* Sets the scroll offsets of each line so that the layers shrink to the middle: those of the upper page
 * between the lines 0 and `rows`, those of the lower page below. The sprites are moved and squeezed with
 * them. */
void page_turn_task(struct TaskNode *task)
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
    u16 flips;
    s32 half;
    u16 mode;
    struct OamEntry *matrix;

    gWorld->displayFlags.lineBuffer ^= 1;
    upperLayers = task->index;
    lowerLayers = task->index >> 4;
    speed = task->y;
    task->x += speed;

    angle = TO_PIXELS(task->x);
    if ((speed > 0 && angle >= 64) || (speed < 0 && angle <= 0))
    {
        set_irq_callback(IRQ_SLOT_VBLANK, page_turn_end_vblank);
        task->fn = NULL;
        return;
    }

    sine = SINE(angle);
    cosine = COSINE(angle);
    top = ((FIXED(1) - cosine - sine) * (SCREEN_HEIGHT / 2)) / 256;
    rows = ((cosine + FIXED(1) - sine) * (SCREEN_HEIGHT / 2)) / 256;
    upperStep = DIV(FIXED(1) * 256, cosine) - FIXED(1);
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
        shift = ((line - top) * upperStep) / 256 - top;
        SCROLL_LINE(upperLayers);
    }

    lowerStep = DIV(FIXED(1) * 256, sine) - FIXED(1);
    for (; line < SCREEN_HEIGHT; line++)
    {
        shift = ((line - rows) * lowerStep) / 256 - rows;
        SCROLL_LINE(lowerLayers);
    }

    oamBase = (struct OamEntry *)gSys.oam[gSys.oamBank];
    oam = oamBase;

    if (speed > 0)
        ZOOM_SPRITES(lowerStep, ((cosine + FIXED(1)) * (SCREEN_HEIGHT / 2)) / 256, sine)
    else
        ZOOM_SPRITES(upperStep, ((FIXED(1) - sine) * (SCREEN_HEIGHT / 2)) / 256, cosine)
}

/* page_turn_start with the layers of the two pages swapped */
struct TaskNode *page_turn_start_swapped(s32 dir)
{
    struct TaskNode *task = page_turn_start(dir);

    if (dir < 0)
        task->index = PAGES(BG_LAYER(2), BG_LAYER(0) | BG_LAYER(1));
    else
        task->index = PAGES(BG_LAYER(0) | BG_LAYER(1), BG_LAYER(2));

    return task;
}
