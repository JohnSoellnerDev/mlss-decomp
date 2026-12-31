/* Wavy lines: a scroll for each line of the screen, made during HBlank. */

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

extern u8 *gLineScrollBuf;
extern s32 gLineScrollFirstBg;
extern s32 gLineScrollBgCount;
extern u32 gLineScrollBank;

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

    dst = (u16 *)(gLineScrollBuf + ((gLineScrollBgCount * SCREEN_HEIGHT) << 2) * gLineScrollBank);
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
        shift = depth * 2 +
                amp * (depth + start) * (gSineTable[(shift + phase) & 0xFF] / 64 + 0x100) / (256 * 256);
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

static void line_scroll_vblank(void)
{
    u32 src;
    u32 dst;
    s32 size;

    DmaStop(0);
    src = (u32)gLineScrollBuf + ((gLineScrollBgCount * SCREEN_HEIGHT) << 2) * gLineScrollBank;
    size = gLineScrollBgCount * 4;
    dst = gLineScrollFirstBg * 4 + REG_ADDR_BG0HOFS;
    DmaSet(0, src, dst, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, size / 4));
    gLineScrollBank ^= 1;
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
    gLineScrollBuf = heap_alloc_block(1, ((gLineScrollBgCount * SCREEN_HEIGHT) << 2) * 2, "YWAV");
    gMemFill(0, gLineScrollBuf, ((gLineScrollBgCount * SCREEN_HEIGHT) << 2) * 2);
    gLineScrollBank = 0;
    set_irq_callback(IRQ_SLOT_VBLANK, line_scroll_vblank);
}

void line_scroll_stop(void)
{
    heap_free(gLineScrollBuf);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
}
