/* agbcc: -fno-builtin */
#include "global.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "text/text_box.h"

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);
#include "ram_routines.h"
#include "struct/sys_keys.h"
#include "struct/sys.h"
#include "struct/text_printer.h"

extern struct Sys gSys;

void cpu_set(const void *src, void *dst, u32 ctl);
void driver_tables_init(u8 *block, u32 *params);
extern const u8 gTagYwav[];
extern u8 *gUnk_03000F90;
extern u8 *gUnk_03000FA4;
extern void *gUnk_03000F9C;     /* the VBlank callback start_dma_window replaced (and calls first) */
extern void *gUnk_03000F94;     /* window line table: 2 banks of 160 lines x WIN0H/WIN1H (0x280 bytes each) */
extern s32 gUnk_03000FA0;       /* DMA channel (0-3) that streams the line table to the window registers */
extern u8 *gUnk_03000FB4;
extern u8 *gUnk_03000FB8;
extern u8 *gUnk_03000FBC;
extern const u8 gTextObjTag[];
extern const u8 gTextTableTag[];
extern const u8 gTextBlockTag[];
extern u8 gTextFrameTiles[];
struct FreeListState;
struct FreeListState *build_record_chain(struct FreeListState *state, u32 start, u32 size, u32 count);
struct TextPair;
void free_text_pair(struct TextPair *pair, u32 flags);
extern const u16 gTextModeTable[];
extern const u8 gRomPaletteStatus[];
void cpu_fast_set(const void *src, void *dst, u32 control);
extern u8 gUnk_02000280[];
extern const u8 gWindowBufTag[];
extern u16 gUnk_02000048;       /* shadow WININ, then WINOUT (copied to 0x04000048) */
extern u8 gUnk_02000044[];      /* shadow WIN0V, then WIN1V (copied to 0x04000044) */
extern u32 gUnk_03000F98;       /* bank of gUnk_03000F94 being drawn into (0 or 1); the other one is shown */
extern u8 menu_obj_routine[];
extern u8 tile_shift_copy[];
extern u8 iwram_overlay[];
extern u8 var_block_routine[];
extern u8 rect_fill_routine[];
extern const u8 gEngineBlockTag[];
extern u32 gDriverParams[];
extern s32 gUnk_03000FAC;
extern s32 gUnk_03000FB0;
extern u32 gUnk_03000FA8;

struct ListNode
{
    u8 unk0;
    u8 filler1[3];
    struct ListNode *unk4;
    void *unk8;
};

/* A polygon vertex in 24.8 fixed-point screen coordinates (clip_edges_to_lines). */
struct EdgePoint
{
    s32 x;
    s32 y;
};


/* gUnk_03000F90: the OBJ palettes (start..end-1) sub_080E5590 hands out, with the source palette
 * (0 when free) and shade each was loaded with. */
struct PalSlots
{
    u8 start;
    u8 end;
    u8 filler2[0x10 - 0x2];
    const u16 *src[16];
    s8 shade[16];
};

#define PAL_SLOTS ((struct PalSlots *)gUnk_03000F90)

s32 sub_080E5590(const u16 *pal, s32 shade)
{
    s32 slot = -1;
    s32 i;
    u16 *dst;
    u32 factor;
    u32 addRB;
    u32 addG;
    u32 color;
    u32 rb;
    u32 g;
    s32 n;

    i = PAL_SLOTS->end;
    while (i-- != PAL_SLOTS->start)
    {
        if (PAL_SLOTS->src[i] == 0)
            slot = i;
        else if (PAL_SLOTS->src[i] == pal && PAL_SLOTS->shade[i] == shade)
            return i;
    }
    if (slot < 0)
        return -1;
    {
        register u32 offset asm("r0") = slot * 32;
        dst = (u16 *)(gUnk_02000280 + offset);
    }
    PAL_SLOTS->src[slot] = pal;
    PAL_SLOTS->shade[slot] = shade;
    gSys.objPalDirty |= 1 << slot;
    if (shade == 0)
    {
        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(pal, dst, 0x20);
    }
    else
    {
        if (shade < 0)
        {
            factor = shade + 32;
            addRB = 0;
            addG = 0;
        }
        else
        {
            factor = 32 - shade;
            addRB = (shade << 5) | (shade << 15);
            addG = shade << 10;
        }
        for (n = 0; n < 16; n++)
        {
            color = pal[n];
            rb = color & 0x7C1F;
            g = color & 0x3E0;
            dst[n] = (((rb * factor + addRB) >> 5) & 0x7C1F) | (((g * factor + addG) >> 5) & 0x3E0);
        }
    }
    return slot;
}

/* Frees the OBJ palette slot table (gUnk_03000F90, see PAL_SLOTS) and clears the pointer. */
void sub_080E5728(void)
{
    heap_free(gUnk_03000F90);
    gUnk_03000F90 = 0;
}

/* Clears the 16 source-palette pointers (src) of the PalSlots table, so every OBJ palette slot is free. */
void sub_080E5740(void)
{
    ((void (*)(u32, void *, u32))gMemRoutines)(0, PAL_SLOTS->src, sizeof(PAL_SLOTS->src));
}

/* Removes key from the list along with the nodes it owns (unk8), directly or through other owned
 * nodes; the marked nodes (unk0 0xFF, set by sub_080E57D4) are freed here. key 0 frees the whole
 * list and returns 0. Returns the new head. */
struct ListNode *sub_080E5760(struct ListNode *head, void *key)
{
    struct ListNode *cur;
    struct ListNode *node;
    struct ListNode *next;
    struct ListNode *prev;

    if (key == 0)
    {
        struct ListNode *all;

        all = head;
        if (all != 0)
        {
            do
            {
                next = all->unk4;
                heap_free(all);
                all = next;
            } while (all != 0);
        }
        return 0;
    }
    for (cur = head; cur != 0; cur = cur->unk4)
    {
        if (key == cur->unk8)
        {
            sub_080E57D4(head, cur);
        }
        else if (key == cur)
        {
            cur->unk0 = 0xFF;
        }
    }
    prev = 0;
    for (node = head; node != 0; node = next)
    {
        next = node->unk4;
        if ((s8)node->unk0 < 0)
        {
            if (prev != 0)
            {
                prev->unk4 = next;
            }
            else
            {
                head = next;
            }
            heap_free(node);
        }
    }
    return head;
}

/* Marks key (unk0 = 0xFF) and every node it owns (nodes whose unk8 points at a marked node, found
 * through the list). sub_080E5760 frees the marked nodes. */
void sub_080E57D4(struct ListNode *head, void *key)
{
    struct ListNode *node;

    for (node = head; node != 0; node = node->unk4)
    {
        if (key == node->unk8)
        {
            sub_080E57D4(head, node);
        }
        else if (key == node)
        {
            node->unk0 = 0xFF;
        }
    }
}

static inline void dma_ctrl_stop(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
}

/* Stops the DMA that streams the window line table (channel gUnk_03000FA0), frees the table, and
 * restores the interrupt callback that start_dma_window replaced. */
void stop_dma_channel(void)
{
    s32 channel;

    heap_free(gUnk_03000F94);
    gUnk_03000F94 = 0;
    channel = gUnk_03000FA0;
    switch (channel)
    {
        case 0:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA0SAD);
            break;
        case 1:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA1SAD);
            break;
        case 2:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA2SAD);
            break;
        case 3:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA3SAD);
            break;
    }
    set_irq_callback(2, gUnk_03000F9C);
    *(vu16 *)0x02000000 &= 0x9FFF;
}

static inline void dma_window_start(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
    *(vu32 *)base = (u32)gUnk_03000F94 + ((gUnk_03000F98 * 5) << 7);
    *(vu32 *)(base + 4) = 0x04000040;
    *(vu32 *)(base + 8) = 0xA6600001;
    *(vu32 *)(base + 8);
}

/* VBlank callback of the scanline window effect: runs the callback it replaced, restarts the
   HBlank DMA on the chosen channel to stream the finished bank of the line table into
   WIN0H/WIN1H, writes line 0's entry itself, and flips to the other bank for the next frame. */
void start_dma_window(void)
{
    vu32 *winRegs;
    u32 bank;
    u32 lineTable;

    ((void (*)(void))gUnk_03000F9C)();
    switch (gUnk_03000FA0)
    {
        case 0:
            dma_window_start((u8 *)REG_ADDR_DMA0SAD);
            break;
        case 1:
            dma_window_start((u8 *)REG_ADDR_DMA1SAD);
            break;
        case 2:
            dma_window_start((u8 *)REG_ADDR_DMA2SAD);
            break;
        case 3:
            dma_window_start((u8 *)REG_ADDR_DMA3SAD);
            break;
    }
    winRegs = (vu32 *)REG_ADDR_WIN0H;
    bank = gUnk_03000F98;
    lineTable = (u32)gUnk_03000F94;
    *winRegs = *(u32 *)(((bank * 5) << 7) + lineTable);
    gUnk_03000F98 = bank ^ 1;
}

void clip_edges_to_lines(struct EdgePoint *pts, s32 count)
{
    u8 *line;
    struct EdgePoint *prev;
    struct EdgePoint *from;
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
    u32 v;
    u8 left;

    line = (u8 *)gUnk_03000F94 + ((gUnk_03000F98 * 5) << 7);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0xFFFFFFFF, line, 0x280);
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
                err = dx * y;
                while (err < 0)
                {
                    x += step;
                    err += dy;
                }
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
                    v = (u8)x;
                else
                    v = 240;
                old = *p;
                left = old;
                if (left == 0xFF)
                    *p = v;
                else if (left < v)
                    p[2] = v;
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

void fill_iris_spans(s32 cx, s32 cy, s32 scale, s32 radius)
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

    line = (u8 *)gUnk_03000F94 + ((gUnk_03000F98 * 5) << 7);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0xFFFFFFFF, line, 0x280);
    midY = cy;
    radSq = radius * radius;
    rcp = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x40000000, radSq);
    for (cy = 0; cy < 160; line += 4, cy++)
    {
        dy = cy - midY;
        dySq = dy * dy;
        if (dySq >= radSq)
            continue;
        half = scale * MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(0x4000 - dySq * rcp / 0x10000) / 128;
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

/* Starts the scanline window effect unless it already runs (returns 0 then, 1 when started):
   turns on windows 0 and 1 in the shadow DISPCNT, shows `layers` inside both windows and the other
   layers outside, makes both windows full height, allocates the two-bank line table and hooks
   start_dma_window in as the VBlank callback (saving the old one). dmaChannel (clamped to 0-3) is
   the DMA channel that streams the table into WIN0H/WIN1H. */
u32 start_window_buffer(s32 dmaChannel, u32 layers)
{
    vu16 *winIn;
    vu16 *winV;
    u32 started;
    void *lineTable;
    u32 vblankCbOffset;

    lineTable = gUnk_03000F94;
    if (lineTable != 0)
    {
        started = 0;
    }
    else
    {
        *(vu16 *)0x02000000 |= DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;
        winIn = (vu16 *)&gUnk_02000048;
        *winIn = (layers << 8) | layers;
        winIn++;
        *winIn = layers ^ 0x3F;
        winV = (vu16 *)gUnk_02000044;
        *winV = 0xA0;
        winV++;
        *winV = 0xA0;
        gUnk_03000F94 = heap_alloc_raw(1, 0xA0 << 3, gWindowBufTag);
        gUnk_03000F98 = (u32)lineTable;
        vblankCbOffset = 0x8C4;
        gUnk_03000F9C = *(void **)(((u8 *)&gSys) + vblankCbOffset);
        set_irq_callback(2, start_dma_window);
        if (dmaChannel > 3)
        {
            dmaChannel = 3;
        }
        if (dmaChannel < 0)
        {
            dmaChannel = 0;
        }
        gUnk_03000FA0 = dmaChannel;
        started = 1;
    }
    return started;
}

/* Fills buffer gUnk_03000FA8 of the line-scroll table gUnk_03000FA4 (one HOFS/VOFS pair per layer
 * and line): the first `lines` lines copy the BG scroll shadows, the lines below subtract a sine wave
 * from the vertical offsets. Window 0 covers the waving lines and darkens them slightly. */
void unknown_thumb_080e5cc8(s32 phase, s32 lines, s32 start, s32 amp, s32 freq)
{
    u16 *dst;
    u16 *src;
    s32 i;
    s32 j;
    s32 k;
    s32 end;
    s32 off;

    dst = (u16 *)(gUnk_03000FA4 + ((gUnk_03000FB0 * 5) << 7) * gUnk_03000FA8);
    if (lines > 0xA0)
        lines = 0xA0;
    for (i = 0; i < lines; i++)
    {
        s32 last = gUnk_03000FAC + gUnk_03000FB0;
        s32 col = gUnk_03000FAC;

        for (; col < last; col++)
        {
            *(u32 *)dst = ((u32 *)0x02000010)[col];
            dst += 2;
        }
    }
    for (k = 0, i = lines; i < 0xA0; i++)
    {
        off = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(freq << 8, k + start);
        off = k * 2 + amp * (k + start) * (gSineTable[(off + phase) & 0xFF] / 64 + 0x100) / 0x10000;
        k++;
        end = gUnk_03000FAC + gUnk_03000FB0;
        for (j = gUnk_03000FAC; j < end; j++)
        {
            src = (u16 *)0x02000010 + j * 2;
            *dst = *src;
            src++;
            *++dst = *src - off;
            dst++;
        }
    }
    /* DISPCNT shadow: enable window 0, then the WININ/WINOUT, WIN0H/WIN0V, BLDCNT and BLDY shadows */
    *(u16 *)0x02000000 |= 0x2000;
    *(u16 *)0x02000048 = 0x3F;
    *(u16 *)0x0200004A = 0x1F;
    *(u16 *)0x02000040 = 0xF0;
    *(u16 *)0x02000044 = (lines << 8) | 0xA0;
    *(u16 *)0x02000050 = 0xCE;
    *(u16 *)0x02000054 = 2;
}

/* Stops the line-scroll effect: frees its line buffer (gUnk_03000FA4) and clears the IRQ 2 callback. */
void sub_080E5F18(void)
{
    heap_free(gUnk_03000FA4);
    set_irq_callback(2, 0);
}

/* Starts the per-column scroll effect: clamps the first and last of the four
 * columns to 0..3 (last is never below first), sets gUnk_03000FAC (first column)
 * and gUnk_03000FB0 (column count), allocates a double-buffered line buffer of
 * count * 5 * 256 bytes, clears it, and hooks start_dma0_line_copy to the IRQ
 * that streams it to the BG0 horizontal offsets every line. */
void sub_080E5F34(s32 first, s32 last)
{
    if (first < 0)
    {
        first = 0;
    }
    else if (first > 3)
    {
        first = 3;
    }
    if (last < 0)
    {
        last = 0;
    }
    else if (last > 3)
    {
        last = 3;
    }
    if (last < first)
    {
        last = first;
    }
    gUnk_03000FAC = first;
    gUnk_03000FB0 = last - first + 1;
    gUnk_03000FA4 = heap_alloc_raw(1, (gUnk_03000FB0 * 5) << 8, gTagYwav);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gUnk_03000FA4, (gUnk_03000FB0 * 5) << 8);
    gUnk_03000FA8 = 0;
    set_irq_callback(2, start_dma0_line_copy);
}

struct DmaChannel
{
    vu32 sad;
    vu32 dad;
    vu32 cnt;
};

/* IRQ callback: streams the current bank of the line-scroll buffer (gUnk_03000FA4,
   gUnk_03000FB0 columns of 5 * 256 bytes each) into BG scroll registers from column
   gUnk_03000FAC on DMA0, then flips to the other bank for the next frame. */
void start_dma0_line_copy(void)
{
    struct DmaChannel *dma = (struct DmaChannel *)0x040000B0;
    s32 rows4;
    u32 sad;
    u32 dad;

    *(vu16 *)((u8 *)dma + 0xA) &= 0xC5FF;
    *(vu16 *)((u8 *)dma + 0xA) &= 0x7FFF;
    *(vu16 *)((u8 *)dma + 0xA);
    sad = (u32)gUnk_03000FA4 + ((((rows4 = gUnk_03000FB0 << 2) + gUnk_03000FB0) << 7) * gUnk_03000FA8);
    dad = (gUnk_03000FAC << 2) + REG_ADDR_BG0HOFS;
    dma->sad = sad;
    dma->dad = dad;
    if (rows4 < 0)
    {
        rows4 += 3;
    }
    dma->cnt = ((rows4 >> 2) | 0xA6600000);
    dma->cnt;
    gUnk_03000FA8 ^= 1;
}

/* Frees the engine block that load_engine_block allocated (the overlay code, the driver tables and
 * the text buffer that follow it). */
void free_engine_block(void)
{
    heap_free(gUnk_03000FB4);
}

/* Allocates the engine block (the overlay code copied from tile_shift_copy to menu_obj_routine, then the driver
 * tables after it and the text buffer after those) and fills it in: copies the code with CpuSet, sets up the
 * driver tables from gDriverParams, and sets the text buffer. */
void load_engine_block(void)
{
    u32 driverOff;
    u32 textOff;
    u32 size;
    u8 **block;

    block = &gUnk_03000FB4;
    driverOff = (u32)menu_obj_routine - (u32)tile_shift_copy;
    textOff = driverOff + ((u32)thunk_set_r0_91_jump - (u32)iwram_overlay);
    size = textOff + ((u32)var_block_routine - (u32)rect_fill_routine);
    *block = heap_alloc_raw(0, size, gEngineBlockTag);
    cpu_set(tile_shift_copy, *block, ((driverOff << 9) >> 11) | 0x04000000);
    driver_tables_init(*block + driverOff, gDriverParams);
    set_text_buffer(*block + textOff);
}

/* gUnk_03000FB8: the choice cursor of the text boxes. Its first 6 bytes are the cursor sprite
   emit_box_oam draws (struct BoxEnt in code_080E76A4.c). */
struct TextScratch
{
    u16 x;
    u16 y;
    u16 boxOn : 1;
    u16 boxKind : 2;
    u16 boxFrame : 3;
    u16 boxTimer : 8;
    u16 boxHi : 2;
    u8 filler6[2];
    u16 choiceX[8];     /* cursor position of each choice */
    u16 choiceY[8];
    u16 unk28;
    u16 unk2A;
    u16 unk2C;
    u16 unk2E;
    u8 cursor;          /* the selected choice */
    u8 count;           /* number of choices */
    u8 unk32;
};

#define TEXT_BOX ((struct TextScratch *)gUnk_03000FB8)

/* gUnk_03000FBC: what the text's insert codes print (flags_vars_setup_bg_layer sets them). */
struct TextVars
{
    u32 *number;        /* code 0x0F, 0x10: the number */
    u16 *itemId;        /* code 0x0E: the item whose name */
    u32 *compare;       /* code 0x0D: compared with the code's argument */
};

#define TEXT_VARS ((struct TextVars *)gUnk_03000FBC)

#define SYS_KEYS ((struct SysKeys *)&gSys)

/* One of the 5 text boxes of a TextObj (draw_text_box sets it up); starts with its text printer. */
struct TextSlot
{
    struct TextPrinter printer;
    u8 insert[0x14];    /* an inserted string (item name, number) */
    u8 *unk28;          /* where the text goes on after the inserted string; 0: none */
    u32 buffer;         /* tile buffer (in textBlock) the box is drawn into */
    u8 filler30[2];
    u16 dirty;          /* buffer changed: copy it to VRAM */
    u16 x;
    u16 y;
    u8 width;           /* in tiles */
    u8 height;
    u16 unk3A;
    u16 flags;          /* bits 0-2: frame style */
    u8 filler3E[3];
    u8 unk41_lo : 3;
    u8 unk41_b3 : 2;
    u8 sound : 3;       /* index into gTextModeTable */
    u16 unk42_b0 : 1;
    u16 unk42_b1 : 1;
    u16 unk42_b2 : 1;
    u16 unk42_b3 : 4;
    u16 unk42_b7 : 1;
    u16 unk43_b0 : 1;
    u16 unk43_b1 : 1;
    u16 unk43_b2 : 1;
    u16 unk43_hi : 5;
    u32 unk44;
    u32 unk48;
};

struct TextObj
{
    struct TextSlot slots[5];
    u8 *textBlock;
    void *frameTiles;
    u32 unk184;
    u16 *bgCnt;         /* shadow BGxCNT of its background layer */
    u16 *bgHofs;        /* shadow BGxHOFS */
    u16 *bgVofs;        /* shadow BGxVOFS */
    u32 bufferOffset;   /* added to an address in the record region to get its copy in textBlock */
    u8 filler198[0x1B0 - 0x198];
    u16 unk1B0;
    u8 flags1B2;
    u8 unk1B3;
    u8 unk1B4;
    u8 unk1B5;          /* the slot whose text asked for a choice */
    u16 unk1B6_b0 : 1;
    u16 frame : 3;
    u16 unk1B6_b4 : 1;
    u16 unk1B6_b5 : 1;
    u16 unk1B6_b6 : 1;
    u16 bgLayer : 2;
    u16 palette : 4;
    u16 unk1B7_hi : 3;
    u8 unk1B8;
    u8 filler1B9[0x1BC - 0x1B9];
};

struct TextHolder
{
    void *records;
    struct TextObj *obj;
};

static inline void release_part_sound(u8 *slot)
{
    if ((u8)sound_is_playing(gTextModeTable[slot[0x41] >> 5]))
    {
        sound_stop_song(gTextModeTable[slot[0x41] >> 5]);
    }
}

u32 lang_table_pair(u32 unused0, u8 **table);
u32 free_list_alloc(struct FreeListState *st, u32 wanted);
struct SlotState;
void fill_tile_map_rect(struct SlotState *st, u8 *obj, u16 x, u16 y, u8 width, u8 height);
struct SpriteRec;
void set_obj_fields(u32 unused0, struct SpriteRec *rec, u32 unused2, u32 unused3, u8 row, u16 x, u16 flags);
s32 voice_setup_params(void *printer, u32 buf, s32 width, u8 leftMargin, u8 rightMargin, u8 lo, s8 hi, u8 table, u8 level, u8 font);
void *voice_set_data_ptr(void *printer, u8 a1, u8 a2, void *ptr);
struct ObjWithState;
void draw_obj_dma_tiles(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h);
void upload_box_frame(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h);
struct ObjWithState;
void dma_tile_upload(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h);
void fill_rect_55(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void fill_rect_88(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
extern const u8 gHeightTable[];

struct SlotState;
u32 text_run_layout(struct SlotState *state, void *data, u32 mode);
s32 voice_setup_params(void *printer, u32 buf, s32 width, u8 leftMargin, u8 rightMargin, u8 lo, s8 hi, u8 table, u8 level, u8 font);
void *voice_set_data_ptr(void *printer, u8 a1, u8 a2, void *ptr);
extern const u8 gHeightTable[];

u32 track_run(struct TextPrinter *printer);
struct SlotRec;
void slot_tile_upload_draw_obj_tiles(struct ObjWithState *obj, struct SlotRec *rec);
void text_mode_update(u32 unused, u32 sound, u32 mode);
void *memcpy(void *dst, const void *src, unsigned long n);
u32 layout_text_run(struct TextPrinter printer, u32 mode);
char *text_copy_entry(char *dst, u16 idx);
void *format_decimal(void *dst, u16 width, s32 value);
extern u8 *gStrEqual;
extern u8 *gStrNotEqual;
