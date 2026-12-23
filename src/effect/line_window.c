/* agbcc: -fno-builtin */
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
#include "system/umull_high.h"
#include "text/get_font.h"
#include "text/text_printer.h"

extern const u8 gTagYwav[];
extern u8 *gLineScrollBuf;
extern void *gWindowLinePrevVBlank; /* the VBlank callback line_window_vblank replaced (and calls first) */
/* window line table: 2 banks of 160 lines x WIN0H/WIN1H (0x280 bytes each) */
extern u32 (*gWindowLineTable)[160];
/* DMA channel (0-3) that streams the line table to the window registers */
extern s32 gWindowLineDmaChannel;
extern const u8 gWindowBufTag[];
/* bank of gWindowLineTable being drawn into (0 or 1); the other one is shown */
extern u32 gWindowLineBank;
extern const u8 gEngineBlockTag[];
extern s32 gLineScrollFirstCol;
extern s32 gLineScrollColCount;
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
    set_irq_callback(2, gWindowLinePrevVBlank);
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
    *(vu32 *)REG_ADDR_WIN0H = *gWindowLineTable[gWindowLineBank];
    gWindowLineBank ^= 1;
}

/* The windows show the inside of the polygon (24.8 fixed point). */
void line_window_draw_polygon(struct Vec2 *pts, s32 count)
{
    u8 *line;
    struct Vec2 *prev;
    struct Vec2 *from;
    s32 x;
    s32 y;
    s32 x1;
    s32 y1;
    s32 dx;
    s32 dy;
    s32 err;
    s32 step;
    u8 *p;
    u32 old;
    u8 v;

    line = (u8 *)gWindowLineTable[gWindowLineBank];
    MEM_FILL(0xFFFFFFFF, line, 0x280);
    prev = pts + count - 1;
    while (--count != -1)
    {
        from = prev;
        prev = pts;
        pts++;
        if (from->y < prev->y)
        {
            x = from->x / 256;
            y = from->y / 256;
            x1 = prev->x / 256;
            y1 = prev->y / 256;
            p = line;
        }
        else
        {
            x = prev->x / 256;
            y = prev->y / 256;
            x1 = from->x / 256;
            y1 = from->y / 256;
            p = line + 1;
        }
        if (y1 > 0 && y < 160)
        {
            dx = x1 - x;
            y1++;
            dy = y1 - y;
            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }
            if (y < 0)
            {
                for (err = dx * y; err < 0; err += dy)
                    x += step;
                y = 0;
            }
            else
            {
                err = 0;
                p += y * 4;
            }
            if (y1 > 160)
                y1 = 160;
            y1 -= y;
            while (--y1 != 0)
            {
                err -= dx;
                while (err < 0)
                {
                    x += step;
                    err += dy;
                }
                if (x < 0)
                    v = 0;
                else if (x < 240)
                    v = x;
                else
                    v = 240;
                old = *p;
                if (old == 0xFF)
                    *p = v;
                else if (old < v)
                {
                    p[2] = v;
                }
                else
                {
                    p[2] = old;
                    *p = v;
                }
                p += 4;
            }
        }
    }
}

/* The windows show an ellipse around (cx, cy) with the height of `radius`, `scale` / 256 times as wide. */
void line_window_draw_ellipse(s32 cx, s32 cy, s32 scale, s32 radius)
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
    MEM_FILL(0xFFFFFFFF, line, 0x280);
    midY = cy;
    radSq = radius * radius;
    rcp = DIV(0x40000000, radSq);
    for (cy = 0; cy < 160; line += 4, cy++)
    {
        dy = cy - midY;
        dySq = dy * dy;
        if (dySq >= radSq)
            continue;
        half = scale * SQRT(0x4000 - dySq * rcp / 0x10000) / 128;
        left = cx - half;
        if (left > 239)
            continue;
        if (left < 0)
            line[1] = 0;
        else
            line[1] = left;
        right = cx + half;
        if (right < 0)
            line[0] = 0;
        if (right > 239)
            continue;
        line[0] = right;
    }
}

/* Windows 0 and 1 with a shape for each line, which show `layers`. dmaChannel is the DMA channel for it.
 * Returns 0 when the windows are in use already. */
u8 line_window_start(s32 dmaChannel, u32 layers)
{
    u32 started;

    if (gWindowLineTable != NULL)
    {
        started = 0;
    }
    else
    {
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;
        REG_BUF_WININ = (layers << 8) | layers;
        REG_BUF_WINOUT = layers ^ 0x3F;
        REG_BUF_WIN0V = 0xA0;
        REG_BUF_WIN1V = 0xA0;
        gWindowLineTable = heap_alloc_block(1, 0xA0 << 3, gWindowBufTag);
        gWindowLineBank = 0;
        gWindowLinePrevVBlank = gSys.irqCallback;
        set_irq_callback(2, line_window_vblank);
        if (dmaChannel > 3)
            dmaChannel = 3;
        if (dmaChannel < 0)
            dmaChannel = 0;
        gWindowLineDmaChannel = dmaChannel;
        started = 1;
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
    s32 k;
    s32 end;
    s32 off;

    dst = (u16 *)(gLineScrollBuf + ((gLineScrollColCount * 5) << 7) * gLineScrollBank);
    if (lines > 0xA0)
        lines = 0xA0;
    for (i = 0; i < lines; i++)
    {
        s32 last = gLineScrollFirstCol + gLineScrollColCount;
        s32 col = gLineScrollFirstCol;

        for (; col < last; col++)
        {
            *(u32 *)dst = ((u32 *)&REG_BUF_BG0HOFS)[col];
            dst += 2;
        }
    }
    for (k = 0, i = lines; i < 0xA0; i++)
    {
        off = DIV(freq << 8, k + start);
        off = k * 2 + amp * (k + start) * (gSineTable[(off + phase) & 0xFF] / 64 + 0x100) / 0x10000;
        k++;
        end = gLineScrollFirstCol + gLineScrollColCount;
        for (j = gLineScrollFirstCol; j < end; j++)
        {
            src = (u16 *)&REG_BUF_BG0HOFS + j * 2;
            *dst = *src;
            src++;
            *++dst = *src - off;
            dst++;
        }
    }
    REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
    REG_BUF_WININ = WIN_ALL_LAYERS;
    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
    REG_BUF_WIN0H = WIN_RANGE(0, 240);
    REG_BUF_WIN0V = (lines << 8) | 0xA0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG2 | BLDCNT_TGT1_BG3 | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 2;
}

void line_scroll_stop(void)
{
    heap_free(gLineScrollBuf);
    set_irq_callback(2, NULL);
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
    gLineScrollFirstCol = first;
    gLineScrollColCount = last - first + 1;
    gLineScrollBuf = heap_alloc_block(1, (gLineScrollColCount * 5) << 8, gTagYwav);
    MEM_FILL(0, gLineScrollBuf, (gLineScrollColCount * 5) << 8);
    gLineScrollBank = 0;
    set_irq_callback(2, line_scroll_vblank);
}

void line_scroll_vblank(void)
{
    u32 src;
    u32 dst;
    s32 size;

    DmaStop(0);
    src = (u32)gLineScrollBuf + ((gLineScrollColCount * 5) << 7) * gLineScrollBank;
    size = gLineScrollColCount * 4;
    dst = gLineScrollFirstCol * 4 + REG_ADDR_BG0HOFS;
    DmaSet(0, src, dst, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, size / 4));
    gLineScrollBank ^= 1;
}

void free_engine_block(void)
{
    heap_free(gTileShiftCodeRam);
}

/* Loads the text printer: its code and tables go to IWRAM. */
void load_engine_block(void)
{
    u32 driverOff;
    u32 textOff;
    u32 size;
    u8 **block;

    block = &gTileShiftCodeRam;
    driverOff = palette_blend_code - tile_shift_copy;
    textOff = driverOff + ((u32)umull_high - (u32)iwram_overlay);
    size = textOff + (var_block_routine - rect_fill_routine);
    *block = heap_alloc_block(0, size, gEngineBlockTag);
    CpuCopy32(tile_shift_copy, *block, driverOff);
    text_printer_init(*block + driverOff, gFonts);
    rect_fill_load(*block + textOff);
}
