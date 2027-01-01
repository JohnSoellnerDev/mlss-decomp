/* Shaped windows made during HBlank. */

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

/* The window lines: 2 banks of 160 lines x WIN0H/WIN1H (0x280 bytes each) */
static u32 (*gWindowLineTable)[SCREEN_HEIGHT];
static u32 gWindowLineBank; /* the bank that is drawn into (0 or 1); the other one is shown */
static void (*gWindowLinePrevVBlank)(
    void);                        /* the VBlank callback that line_window_vblank replaced (and calls first) */
static s32 gWindowLineDmaChannel; /* the DMA channel (0-3) that streams them to the window registers */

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

/* Starts the HBlank DMA for the half of the table that was filled last, and changes halves. */
static void line_window_vblank(void)
{
    /* the vblank handler that was there before runs first */
    gWindowLinePrevVBlank();

    /* the HBlank DMA sends the table to WIN0H, one entry each line */
    switch (gWindowLineDmaChannel)
    {
    case 0:
        DmaStop(0);
        DmaSet(0, gWindowLineTable[gWindowLineBank], REG_ADDR_WIN0H,
               DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
        break;

    case 1:
        DmaStop(1);
        DmaSet(1, gWindowLineTable[gWindowLineBank], REG_ADDR_WIN0H,
               DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
        break;

    case 2:
        DmaStop(2);
        DmaSet(2, gWindowLineTable[gWindowLineBank], REG_ADDR_WIN0H,
               DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
        break;

    case 3:
        DmaStop(3);
        DmaSet(3, gWindowLineTable[gWindowLineBank], REG_ADDR_WIN0H,
               DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
        break;
    }

    /* the first line of the table is set at once */
    REG_WINH = *gWindowLineTable[gWindowLineBank];
    gWindowLineBank ^= 1;
}

/* The windows show the inside of the polygon (24.8 fixed point). */
void line_window_draw_polygon(Vec2 *points, s32 count)
{
    u8 *ends; /* [0] in window 0, [2] in window 1 */
    u8 *line = (u8 *)gWindowLineTable[gWindowLineBank];

    /* the line table is cleared: no edges yet */
    gMemFill(-1, line, SCREEN_HEIGHT * 4);
    Vec2 *to = points + count - 1;

    while (--count != -1)
    {
        s32 y1;
        s32 x1;
        s32 y0;
        s32 x0;

        /* each edge goes from the previous point to this one */
        Vec2 *from = to;

        to = points;
        points++;

        /* the upper end of the edge goes first; the side is noted */
        if (from->y < to->y)
        {
            x0 = from->x / ONE_PIXEL;
            y0 = from->y / ONE_PIXEL;
            x1 = to->x / ONE_PIXEL;
            y1 = to->y / ONE_PIXEL;
            ends = line;
        }
        else
        {
            x0 = to->x / ONE_PIXEL;
            y0 = to->y / ONE_PIXEL;
            x1 = from->x / ONE_PIXEL;
            y1 = from->y / ONE_PIXEL;
            ends = line + 1;
        }

        /* only edges that reach into the screen are drawn */
        if (y1 > 0 && y0 < SCREEN_HEIGHT)
        {
            s32 step;
            s32 err;
            s32 dx = x1 - x0;

            y1++;
            s32 dy = y1 - y0;

            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }

            /* an edge that starts above the screen is walked down to the top */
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

            /* the edge is cut at the bottom of the screen */
            if (y1 > SCREEN_HEIGHT)
                y1 = SCREEN_HEIGHT;

            /* one step for each line of the screen the edge covers */
            y1 -= y0;
            while (--y1 != 0)
            {
                u8 column;

                err -= dx;
                while (err < 0)
                {
                    x0 += step;
                    err += dy;
                }

                /* the column is kept inside the screen */
                if (x0 < 0)
                    column = 0;
                else if (x0 < SCREEN_WIDTH)
                    column = x0;
                else
                    column = SCREEN_WIDTH;

                /* the first free side takes the column; the two sides stay in order */
                u32 old = ends[0];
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
        /* both windows are switched on; inside them the chosen layers show, outside the rest */
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;
        REG_BUF_WININ = (layers << 8) | layers;
        REG_BUF_WINOUT = layers ^ 0x3F;
        REG_BUF_WIN0V = WIN_RANGE(0, SCREEN_HEIGHT);
        REG_BUF_WIN1V = WIN_RANGE(0, SCREEN_HEIGHT);

        /* a table with one shape for each line of the screen */
        gWindowLineTable = heap_alloc_block(1, SCREEN_HEIGHT * 8, "YWIN");
        gWindowLineBank = 0;
        gWindowLinePrevVBlank = gSys.irqCallback;
        set_irq_callback(IRQ_SLOT_VBLANK, line_window_vblank);

        /* only DMA channels 0 to 3 exist */
        if (dmaChannel > 3)
            dmaChannel = 3;
        if (dmaChannel < 0)
            dmaChannel = 0;

        gWindowLineDmaChannel = dmaChannel;
        started = true;
    }

    return started;
}

/* The windows show an ellipse around (cx, cy) with the given radii in pixels. */
void line_window_draw_ellipse(s32 cx, s32 cy, s32 radiusX, s32 radiusY)
{
    u8 *line = (u8 *)gWindowLineTable[gWindowLineBank];

    gMemFill(-1, line, SCREEN_HEIGHT * 4);
    s32 midY = cy;
    s32 radSq = radiusY * radiusY;
    s32 rcp = DIV(1 << 30, radSq);

    for (cy = 0; cy < SCREEN_HEIGHT; line += 4, cy++)
    {
        s32 dy = cy - midY;
        s32 dySq = dy * dy;

        if (dySq >= radSq)
            continue;

        s32 half = radiusX * gSqrt(128 * 128 - dySq * rcp / (256 * 256)) / 128;
        s32 left = cx - half;
        if (left >= SCREEN_WIDTH)
            continue;

        if (left < 0)
            line[1] = 0;
        else
            line[1] = left;

        s32 right = cx + half;
        if (right < 0)
            line[0] = 0; /* BUG: without an else, right is stored below all the same */
        if (right >= SCREEN_WIDTH)
            continue;

        line[0] = right;
    }
}
