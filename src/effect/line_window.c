/* Shaped windows and wavy lines made during HBlank. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_screen.h"
#include "effect/line_window.h"
#include "effect/model_defs.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/text_printer.h"
#include "struct/vec.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "text/get_font.h"
#include "text/text_printer.h"

extern const u8 gTagYwav[];
extern u8 *gLineScrollBuf;

/* A table: x and y, 4 bytes, of each layer for each line. There are two: one is filled while the other is
 * shown. */
#define LINE_SCROLL_TABLE_SIZE ((gLineScrollBgCount * SCREEN_HEIGHT) << 2)

extern void *gWindowLinePrevVBlank; /* the VBlank callback line_window_vblank replaced (and calls first) */

/* window line table: 2 banks of 160 lines x WIN0H/WIN1H (0x280 bytes each) */
extern u32 (*gWindowLineTable)[SCREEN_HEIGHT];

/* DMA channel (0-3) that streams the line table to the window registers */
extern s32 gWindowLineDmaChannel;
extern const u8 gWindowBufTag[];

/* bank of gWindowLineTable being drawn into (0 or 1); the other one is shown */
extern u32 gWindowLineBank;
extern const u8 gEngineBlockTag[];
extern s32 gLineScrollFirstBg;
extern s32 gLineScrollBgCount;
extern u32 gLineScrollBank;

void line_window_stop(void)
{
    heap_free(gWindowLineTable);
    gWindowLineTable = NULL;

    switch (gWindowLineDmaChannel)
    {
    case 0:
        DmaStop(0);
        break;
    case 1:
        DmaStop(1);
        break;
    case 2:
        DmaStop(2);
        break;
    case 3:
        DmaStop(3);
        break;
    }

    set_irq_callback(IRQ_SLOT_VBLANK, gWindowLinePrevVBlank);
    REG_BUF_DISPCNT &= ~(DISPCNT_WIN0_ON | DISPCNT_WIN1_ON);
}

#define WINDOW_DMA_START(channel)                                          \
    {                                                                      \
        DmaStop(channel);                                                  \
        DmaSet(channel, gWindowLineTable[gWindowLineBank], REG_ADDR_WIN0H, \
               DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));           \
    }

/* Starts the HBlank DMA for the half of the table that was filled last, and changes halves. */
void line_window_vblank(void)
{
    ((void (*)(void))gWindowLinePrevVBlank)();

    switch (gWindowLineDmaChannel)
    {
    case 0:
        WINDOW_DMA_START(0);
        break;
    case 1:
        WINDOW_DMA_START(1);
        break;
    case 2:
        WINDOW_DMA_START(2);
        break;
    case 3:
        WINDOW_DMA_START(3);
        break;
    }

    REG_WINH = *gWindowLineTable[gWindowLineBank];
    gWindowLineBank ^= 1;
}

/* The windows show the inside of the polygon (24.8 fixed point). */
void line_window_draw_polygon(struct Vec2 *points, s32 count)
{
    u8 *line;
    struct Vec2 *to;
    struct Vec2 *from;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
    s32 dx;
    s32 dy;
    s32 err;
    s32 step;
    u8 *ends; /* [0] in window 0, [2] in window 1 */
    u32 old;
    u8 column;

    line = (u8 *)gWindowLineTable[gWindowLineBank];
    MEM_FILL(-1, line, SCREEN_HEIGHT * 4);

    to = points + count - 1;
    while (--count != -1)
    {
        from = to;
        to = points;
        points++;

        if (from->y < to->y)
        {
            x0 = TO_PIXELS(from->x);
            y0 = TO_PIXELS(from->y);
            x1 = TO_PIXELS(to->x);
            y1 = TO_PIXELS(to->y);
            ends = line;
        }
        else
        {
            x0 = TO_PIXELS(to->x);
            y0 = TO_PIXELS(to->y);
            x1 = TO_PIXELS(from->x);
            y1 = TO_PIXELS(from->y);
            ends = line + 1;
        }

        if (y1 > 0 && y0 < SCREEN_HEIGHT)
        {
            dx = x1 - x0;
            y1++;
            dy = y1 - y0;

            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }

            if (y0 < 0)
            {
                for (err = dx * y0; err < 0; err += dy)
                    x0 += step;

                y0 = 0;
            }
            else
            {
                err = 0;
                ends += y0 * 4;
            }

            if (y1 > SCREEN_HEIGHT)
                y1 = SCREEN_HEIGHT;
            y1 -= y0;
            while (--y1 != 0)
            {
                err -= dx;
                while (err < 0)
                {
                    x0 += step;
                    err += dy;
                }

                if (x0 < 0)
                    column = 0;
                else if (x0 < SCREEN_WIDTH)
                    column = x0;
                else
                    column = SCREEN_WIDTH;

                old = ends[0];
                if (old == NO_EDGE)
                {
                    ends[0] = column;
                }
                else if (old < column)
                {
                    ends[2] = column;
                }
                else
                {
                    ends[2] = old;
                    ends[0] = column;
                }

                ends += 4;
            }
        }
    }
}

/* The windows show an ellipse around (cx, cy) with the given radii in pixels. */
void line_window_draw_ellipse(s32 cx, s32 cy, s32 radiusX, s32 radiusY)
{
    s32 midY;
    s32 radSq;
    s32 rcp;
    s32 dy;
    s32 dySq;
    s32 half;
    s32 left;
    s32 right;
    u8 *line;

    line = (u8 *)gWindowLineTable[gWindowLineBank];
    MEM_FILL(-1, line, SCREEN_HEIGHT * 4);

    midY = cy;
    radSq = radiusY * radiusY;
    rcp = DIV(1 << 30, radSq);
    for (cy = 0; cy < SCREEN_HEIGHT; line += 4, cy++)
    {
        dy = cy - midY;
        dySq = dy * dy;
        if (dySq >= radSq)
            continue;

        half = radiusX * SQRT(128 * 128 - dySq * rcp / (256 * 256)) / 128;
        left = cx - half;
        if (left >= SCREEN_WIDTH)
            continue;

        if (left < 0)
            line[1] = 0;
        else
            line[1] = left;

        right = cx + half;
        if (right < 0)
            line[0] = 0; /* BUG: without an else, right is stored below all the same */
        if (right >= SCREEN_WIDTH)
            continue;
        line[0] = right;
    }
}

/* Windows 0 and 1 with a shape for each line, which show `layers`. dmaChannel is the DMA channel for it.
 * Returns 0 when the windows are in use already. */
bool line_window_start(s32 dmaChannel, u32 layers)
{
    bool started;

    if (gWindowLineTable != NULL)
    {
        started = false;
    }
    else
    {
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;

        REG_BUF_WININ = (layers << 8) | layers;
        REG_BUF_WINOUT = layers ^ 0x3F;
        REG_BUF_WIN0V = WIN_RANGE(0, SCREEN_HEIGHT);
        REG_BUF_WIN1V = WIN_RANGE(0, SCREEN_HEIGHT);

        gWindowLineTable = heap_alloc_block(1, SCREEN_HEIGHT * 8, gWindowBufTag);
        gWindowLineBank = 0;
        gWindowLinePrevVBlank = gSys.irqCallback;
        set_irq_callback(IRQ_SLOT_VBLANK, line_window_vblank);

        if (dmaChannel > 3)
            dmaChannel = 3;
        if (dmaChannel < 0)
            dmaChannel = 0;
        gWindowLineDmaChannel = dmaChannel;
        started = true;
    }

    return started;
}

/* The lines from `lines` down wave like water and are a bit darker. */
void line_scroll_fill_wave(s32 phase, s32 lines, s32 start, s32 amp, s32 freq)
{
    u16 *dst;
    u16 *src;
    s32 i;
    s32 j;
    s32 depth;
    s32 end;
    s32 shift;

    dst = (u16 *)(gLineScrollBuf + LINE_SCROLL_TABLE_SIZE * gLineScrollBank);
    if (lines > SCREEN_HEIGHT)
        lines = SCREEN_HEIGHT;
    for (i = 0; i < lines; i++)
    {
        s32 last = gLineScrollFirstBg + gLineScrollBgCount;
        s32 bg = gLineScrollFirstBg;

        for (; bg < last; bg++)
        {
            *(u32 *)dst = *(u32 *)BG_SCROLL_BUF(bg);
            dst += 2;
        }
    }

    for (depth = 0, i = lines; i < SCREEN_HEIGHT; i++)
    {
        shift = DIV(freq << 8, depth + start);
        shift = depth * 2 + amp * (depth + start) * (SINE(shift + phase) + FIXED(1)) / (256 * 256);
        depth++;

        end = gLineScrollFirstBg + gLineScrollBgCount;
        for (j = gLineScrollFirstBg; j < end; j++)
        {
            src = BG_SCROLL_BUF(j);
            *dst++ = *src++;
            *dst++ = *src - shift;
        }
    }

    REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
    REG_BUF_WININ = WIN_ALL_LAYERS;
    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
    REG_BUF_WIN0H = WIN_RANGE(0, SCREEN_WIDTH);
    REG_BUF_WIN0V = WIN_RANGE(lines, SCREEN_HEIGHT);
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG2 | BLDCNT_TGT1_BG3 | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 2;
}

void line_scroll_stop(void)
{
    heap_free(gLineScrollBuf);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
}

/* Scroll offsets for each line for the layers first to last. */
void line_scroll_start(s32 first, s32 last)
{
    if (first < 0)
        first = 0;
    else if (first > 3)
        first = 3;

    if (last < 0)
        last = 0;
    else if (last > 3)
        last = 3;

    if (last < first)
        last = first;

    gLineScrollFirstBg = first;
    gLineScrollBgCount = last - first + 1;
    gLineScrollBuf = heap_alloc_block(1, LINE_SCROLL_TABLE_SIZE * 2, gTagYwav);
    MEM_FILL(0, gLineScrollBuf, LINE_SCROLL_TABLE_SIZE * 2);
    gLineScrollBank = 0;
    set_irq_callback(IRQ_SLOT_VBLANK, line_scroll_vblank);
}

void line_scroll_vblank(void)
{
    u32 src;
    u32 dst;
    s32 size;

    DmaStop(0);
    src = (u32)gLineScrollBuf + LINE_SCROLL_TABLE_SIZE * gLineScrollBank;
    size = gLineScrollBgCount * 4;
    dst = gLineScrollFirstBg * 4 + REG_ADDR_BG0HOFS;
    DmaSet(0, src, dst, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, size / 4));
    gLineScrollBank ^= 1;
}

void free_engine_block(void)
{
    heap_free(gTileDrawRoutines);
}

/* Loads the text printer: its code and tables go to IWRAM. */
void load_engine_block(void)
{
    u32 driverOff;
    u32 textOff;
    u32 size;
    u8 **block;

    block = &gTileDrawRoutines;
    driverOff = tile_draw_routines_end - tile_draw;
    textOff = driverOff + GLYPH_ROUTINES_SIZE;
    size = textOff + (tile_shape_routines_end - tile_rect_fill);
    *block = heap_alloc_block(0, size, gEngineBlockTag);
    CpuCopy32(tile_draw, *block, driverOff);
    text_printer_init(*block + driverOff, gFonts);
    tile_rect_fill_load(*block + textOff);
}
