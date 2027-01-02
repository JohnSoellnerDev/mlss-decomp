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

static u8 *gLineScrollBuf;
static u32 gLineScrollBank;
static s32 gLineScrollFirstBg;
static s32 gLineScrollBgCount;

/* The lines from `lines` down wave like water and are a bit darker. */
void line_scroll_fill_wave(s32 phase, s32 lines, s32 start, s32 amp, s32 freq)
{
    s32 i;
    s32 depth;
    u16 *dst = (u16 *)(gLineScrollBuf + (gLineScrollBgCount * SCREEN_HEIGHT) * 4 * gLineScrollBank);

    if (lines > SCREEN_HEIGHT)
        lines = SCREEN_HEIGHT;

    /* the lines at the top keep each background's scroll */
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

    /* the lower lines wave: each is shifted by a sine, more further down */
    for (depth = 0, i = lines; i < SCREEN_HEIGHT; i++)
    {
        /* the wave gets faster further down */
        s32 shift = DIV(freq << 8, depth + start);

        shift = depth * 2 +
                amp * (depth + start) * (gSineTable[(shift + phase) & 0xFF] / 64 + 0x100) / (256 * 256);
        depth++;

        s32 end = gLineScrollFirstBg + gLineScrollBgCount;
        for (s32 j = gLineScrollFirstBg; j < end; j++)
        {
            u16 *src = BG_SCROLL_BUF(j);

            *dst++ = *src++;
            *dst++ = *src - shift;
        }
    }

    /* the lower lines get a window that darkens them */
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
    DmaStop(0);
    u8 *src = gLineScrollBuf + (gLineScrollBgCount * SCREEN_HEIGHT) * 4 * gLineScrollBank;
    s32 size = gLineScrollBgCount * 4;
    u32 dst = gLineScrollFirstBg * 4 + REG_ADDR_BG0HOFS;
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
    gLineScrollBuf = heap_alloc_block(HEAP_EWRAM, (gLineScrollBgCount * SCREEN_HEIGHT) * 4 * 2, "YWAV");
    gMemFill(0, gLineScrollBuf, (gLineScrollBgCount * SCREEN_HEIGHT) * 4 * 2);
    gLineScrollBank = 0;
    set_irq_callback(IRQ_SLOT_VBLANK, line_scroll_vblank);
}

void line_scroll_stop(void)
{
    heap_free(gLineScrollBuf);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
}
