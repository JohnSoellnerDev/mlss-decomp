/* The page turn: the screen folds over to the pattern on BG2 and back, line by line. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/tile_window.h"
#include "effect/model_defs.h"
#include "effect/page_turn.h"
#include "gba/oam.h"
#include "struct/actor.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/tile_window.h"
#include "struct/world.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/ram_routines.h"
#include "text/get_font.h"

/* A halfword of an OAM entry copied as a whole (e.g. attr1). */
struct OamHalf
{
    u16 v;
} __attribute__((packed, aligned(2)));

/* An entry of the OAM buffer. The affine matrices lie in the last halfwords of four entries each. */
struct OamEntry
{
    u16 attr0;
    OamHalf attr1;
    u16 attr2;
    u16 affine;
};

/* The tile map of the page: 21 rows, two entries in a word */
#define PAGE_MAP_WORDS (21 * 32 / 2)

extern u8 gPaletteGrayPink[];
extern const u32 gTileBlock5x2Table[];

#define SCROLL_LINE_SIZE 0x10
#define NO_LINE          0x1000

extern u8 gShadowShapeTiles[];

static void page_turn_vblank(void);
static void page_turn_task(TaskNode *task);

/* Puts the pattern of gTileBlock5x2Table on BG2, in palette 8. */
static void page_turn_load_bg2(void)
{
    REG_BUF_BG2CNT = BGCNT_SCREENBASE(30) | BGCNT_CHARBASE(1) | BGCNT_PRIORITY(0);
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 8;
    for (s32 i = 0; i < PAGE_MAP_WORDS; i++)
        gWorkBuf->scratch[i] = gTileBlock5x2Table[i] + TWICE(TILEMAP_PALETTE(8));

    dma_copy_or_queue(gWorkBuf->scratch, BG_MAP(30), PAGE_MAP_WORDS * sizeof(u32), 32, DMA_NEXT_VBLANK);
    MEM_COPY(gPaletteGrayPink, BG_PALETTE(8), PALETTE_SIZE);
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.palMask = -1; /* reload every palette */
}

/* The screen turns around its middle line like a page, to one side for n > 0 and back for n < 0; n is the
 * speed. */
static TaskNode *page_turn_start(s32 n)
{
    TaskNode *task;

    page_turn_load_bg2();
    gWorld->savedIrq = gSys.irqCallback;
    set_irq_callback(IRQ_SLOT_VBLANK, page_turn_vblank);
    gWorld->lineBuffer = 0;

    task = late_task_add(page_turn_task, NULL);
    task->x = (n > 0) ? 0 : 0x4000;
    task->y = n;

    if (n < 0)
        task->index = 0x43;
    else
        task->index = 0x34;

    page_turn_task(task);
    return task;
}

/* Loads the scroll registers of the first line, the HBlank DMA those of the others. */
static void page_turn_vblank(void)
{
    if (gWorld->savedIrq != NULL)
        gWorld->savedIrq();

    MEM_COPY(gWorkBuf->lines.scroll[gWorld->lineBuffer], (u8 *)REG_ADDR_BG0HOFS, SCROLL_LINE_SIZE);
    DmaStop(0);
    DmaSet(0, gWorkBuf->lines.scroll[gWorld->lineBuffer], REG_ADDR_BG0HOFS,
           DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, SCROLL_LINE_SIZE / 4));
}

/* Puts the scroll registers back. */
static void page_turn_end_vblank(void)
{
    DmaStop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, gWorld->savedIrq);
    REG_BUF_BG2VOFS = 0;
    gWorld->tileWindow->load_frames();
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

/* Sets the scroll offsets of each line so that the layers shrink to the middle: those of the upper page
 * between the lines 0 and `rows`, those of the lower page below. The sprites are moved and squeezed with
 * them. */
static void page_turn_task(TaskNode *task)
{
    s32 line;
    u16 mode;

    /* the line tables take turns */
    gWorld->lineBuffer ^= 1;
    s32 upperLayers = task->index;
    s32 lowerLayers = task->index >> 4;
    s32 speed = task->y;
    task->x += speed;

    s32 angle = task->x / ONE_PIXEL;

    /* the turn is over at either end: the end callback is set */
    if ((speed > 0 && angle >= 64) || (speed < 0 && angle <= 0))
    {
        set_irq_callback(IRQ_SLOT_VBLANK, page_turn_end_vblank);
        task->fn = NULL;
        return;
    }

    /* the sine and cosine of the angle, scaled */
    s32 sine = gSineTable[angle & 0xFF] / 64;
    s32 cosine = gCosineTable[angle & 0xFF] / 64;
    s32 top = ((0x100 - cosine - sine) * (SCREEN_HEIGHT / 2)) / 256;
    s32 rows = ((cosine + 0x100 - sine) * (SCREEN_HEIGHT / 2)) / 256;
    s32 upperStep = DIV(0x100 * 256, cosine) - 0x100;
    u32 *dst = (u32 *)gWorkBuf->lines.scroll[gWorld->lineBuffer];

    /* the scroll offsets of the layers, to copy per line */
    u32 hofs0 = REG_BUF_BG0HOFS;
    u32 hofs1 = REG_BUF_BG1HOFS;
    u32 hofs2 = REG_BUF_BG2HOFS;
    u32 hofs3 = REG_BUF_BG3HOFS;
    u32 vofs0 = REG_BUF_BG0VOFS;
    u32 vofs1 = REG_BUF_BG1VOFS;
    u32 vofs2 = REG_BUF_BG2VOFS;
    u32 vofs3 = REG_BUF_BG3VOFS;

    /* the upper page: each line is shifted by its own step */
    for (line = 0; line < rows; line++)
    {
        s32 shift = ((line - top) * upperStep) / 256 - top;
        u32 vofs = (upperLayers & 1) ? (shift + vofs0) & 0xFFFF : NO_LINE - line;

        dst[0] = (vofs << 16) | hofs0;
        vofs = (upperLayers & 2) ? (shift + vofs1) & 0xFFFF : NO_LINE - line;
        dst[1] = (vofs << 16) | hofs1;

        vofs = (upperLayers & 4) ? (shift + vofs2) & 0xFFFF : NO_LINE - line;
        dst[2] = (vofs << 16) | hofs2;
        vofs = (upperLayers & 8) ? (shift + vofs3) & 0xFFFF : NO_LINE - line;
        dst[3] = (vofs << 16) | hofs3;
        dst += 4;
    }

    /* the lower page gets its own steps */
    s32 lowerStep = DIV(0x100 * 256, sine) - 0x100;

    /* the lines below the fold: the lower page's offsets */
    for (; line < SCREEN_HEIGHT; line++)
    {
        s32 shift = ((line - rows) * lowerStep) / 256 - rows;
        u32 vofs = (lowerLayers & 1) ? (shift + vofs0) & 0xFFFF : NO_LINE - line;

        dst[0] = (vofs << 16) | hofs0;
        vofs = (lowerLayers & 2) ? (shift + vofs1) & 0xFFFF : NO_LINE - line;
        dst[1] = (vofs << 16) | hofs1;

        vofs = (lowerLayers & 4) ? (shift + vofs2) & 0xFFFF : NO_LINE - line;
        dst[2] = (vofs << 16) | hofs2;
        vofs = (lowerLayers & 8) ? (shift + vofs3) & 0xFFFF : NO_LINE - line;
        dst[3] = (vofs << 16) | hofs3;
        dst += 4;
    }

    /* the sprites are moved and squeezed with the page */
    OamEntry *oamBase = (OamEntry *)gSys.oam[gSys.oamBank];
    OamEntry *oam = oamBase;

    /* forward: the sprites are scaled with the lower page's step */
    if (speed > 0)
    {
        s32 k;
        u16 scale;
        u16 oldY; /* not used */
        s32 dy;
        s32 y;

        scale = lowerStep + 0x100;
        OamAffineParams *matrix28 = &gSys.affine[gSys.oamBank][28];
        matrix28->pa = 0x100;
        matrix28->pb = 0;
        matrix28->pc = 0;
        matrix28->pd = scale;

        OamAffineParams *matrix29 = &gSys.affine[gSys.oamBank][29];
        matrix29->pa = -0x100;
        matrix29->pb = 0;
        matrix29->pc = 0;
        matrix29->pd = scale;

        OamAffineParams *matrix30 = &gSys.affine[gSys.oamBank][30];
        matrix30->pa = 0x100;
        matrix30->pb = 0;
        matrix30->pc = 0;
        matrix30->pd = -scale;

        OamAffineParams *matrix31 = &gSys.affine[gSys.oamBank][31];
        matrix31->pa = -0x100;
        matrix31->pb = 0;
        matrix31->pc = 0;
        matrix31->pd = -scale;

        /* every sprite, from the last to the first */
        for (k = 127; k >= 0; k--)
        {
            /* the half sizes of the sprite shapes and sizes */
            u8 halfSizes[12] = { 4, 8, 16, 32, 4, 4, 8, 16, 8, 16, 16, 32 };
            s32 half = halfSizes[(oam->attr1.v >> 14) | ((oam->attr0 >> 14) << 2)];
            u32 attr0 = oam->attr0;

            mode = oam->attr0 & OAM_AFFINE_DOUBLE;

            /* hidden sprites are skipped */
            if (mode != OAM_HIDDEN)
            {
                if (mode == OAM_AFFINE_DOUBLE)
                    half *= 2;

                oldY = attr0 & 0xFF;
                dy = SCREEN_HEIGHT / 2 - ((attr0 & 0xFF) + half);
                y = ((cosine + 0x100) * (SCREEN_HEIGHT / 2)) / 256 - (dy * sine) / 256 - half;

                /* a turned sprite gets its new y and the matrix is scaled */
                if (mode != 0)
                {
                    oam->attr0 = OAM_WITHOUT_Y(attr0) | OAM_Y(y);
                    OamEntry *matrix = &oamBase[((oam->attr1.v >> 9) & 0x1F) * 4];
                    matrix[3].affine = matrix[3].affine * scale / 256;
                }
                else
                {
                    /* a plain sprite gets its new y and the affine matrix 28 */
                    oam->attr0 = OAM_WITHOUT_Y(attr0) | OAM_Y(y) | OAM_AFFINE_ON;

                    /* the matrix for its flips; a flipped one is drawn one pixel to the right */
                    u16 flips = oam->attr1.v & (OAM_HFLIP | OAM_VFLIP);
                    oam->attr1.v = (oam->attr1.v & ~(OAM_HFLIP | OAM_VFLIP)) + (flips >> 3) + OAM_MATRIX(28) -
                                   ((flips / OAM_HFLIP) & 1);
                }
            }

            oam++;
        }
    }

    else
    {
        s32 k;
        u16 scale;
        u16 oldY; /* not used */
        s32 dy;
        s32 y;

        scale = upperStep + 0x100;
        OamAffineParams *matrix28 = &gSys.affine[gSys.oamBank][28];
        matrix28->pa = 0x100;
        matrix28->pb = 0;
        matrix28->pc = 0;
        matrix28->pd = scale;

        OamAffineParams *matrix29 = &gSys.affine[gSys.oamBank][29];
        matrix29->pa = -0x100;
        matrix29->pb = 0;
        matrix29->pc = 0;
        matrix29->pd = scale;

        OamAffineParams *matrix30 = &gSys.affine[gSys.oamBank][30];
        matrix30->pa = 0x100;
        matrix30->pb = 0;
        matrix30->pc = 0;
        matrix30->pd = -scale;

        OamAffineParams *matrix31 = &gSys.affine[gSys.oamBank][31];
        matrix31->pa = -0x100;
        matrix31->pb = 0;
        matrix31->pc = 0;
        matrix31->pd = -scale;

        for (k = 127; k >= 0; k--)
        {
            u8 halfSizes[12] = { 4, 8, 16, 32, 4, 4, 8, 16, 8, 16, 16, 32 };
            s32 half = halfSizes[(oam->attr1.v >> 14) | ((oam->attr0 >> 14) << 2)];
            u32 attr0 = oam->attr0;

            mode = oam->attr0 & OAM_AFFINE_DOUBLE;

            if (mode != OAM_HIDDEN)
            {
                if (mode == OAM_AFFINE_DOUBLE)
                    half *= 2;

                oldY = attr0 & 0xFF;
                dy = SCREEN_HEIGHT / 2 - ((attr0 & 0xFF) + half);
                y = ((0x100 - sine) * (SCREEN_HEIGHT / 2)) / 256 - (dy * cosine) / 256 - half;

                if (mode != 0)
                {
                    oam->attr0 = OAM_WITHOUT_Y(attr0) | OAM_Y(y);
                    OamEntry *matrix = &oamBase[((oam->attr1.v >> 9) & 0x1F) * 4];
                    matrix[3].affine = matrix[3].affine * scale / 256;
                }
                else
                {
                    oam->attr0 = OAM_WITHOUT_Y(attr0) | OAM_Y(y) | OAM_AFFINE_ON;

                    /* the matrix for its flips; a flipped one is drawn one pixel to the right */
                    u16 flips = oam->attr1.v & (OAM_HFLIP | OAM_VFLIP);
                    oam->attr1.v = (oam->attr1.v & ~(OAM_HFLIP | OAM_VFLIP)) + (flips >> 3) + OAM_MATRIX(28) -
                                   ((flips / OAM_HFLIP) & 1);
                }
            }

            oam++;
        }
    }
}

void shadow_upload_tiles(void)
{
    queue_tile_upload(2, gShadowShapeTiles, BG_TILES(1, 0), -1, NULL, 0);
}

/* page_turn_start with the layers of the two pages swapped */
TaskNode *page_turn_start_swapped(s32 dir)
{
    TaskNode *task = page_turn_start(dir);

    if (dir < 0)
        task->index = 0x34;
    else
        task->index = 0x43;

    return task;
}
