#include "global.h"
#include "ram_routines.h"

void heap_free(void *p);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void set_irq_callback(u32 kind, void *cb);
void start_dma0_line_copy(void);
void start_dma_window(void);
void cpu_set(const void *src, void *dst, u32 ctl);
void driver_tables_init(u8 *block, u32 *params);
u8 *set_text_buffer(u8 *buf);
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
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *build_record_chain(void *table, u32 a, u32 b, u32 c);
void free_text_pair(void *pair, u32 mode);
void heap_free_b(void *p);
u32 sound_is_playing(u32 kind);
void sound_stop_song(u32 song);
extern const u16 gTextModeTable[];
extern u8 gSys[];
extern u8 gUnk_02000008[];
extern u8 gUnk_02000012[];
extern u8 gUnk_02000080[];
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

void sub_080E57D4(struct ListNode *head, void *key);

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

NONMATCH("asm/code_080E5590/sub_080E5590.s", s32 sub_080E5590(const u16 *pal, s32 shade))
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
    dst = (u16 *)((u8 *)gUnk_02000280 + ((u32)slot << 5));
    PAL_SLOTS->src[slot] = pal;
    PAL_SLOTS->shade[slot] = shade;
    *(u16 *)gSys |= 1 << slot;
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
END_NONMATCH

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

NONMATCH("asm/code_080E5590/clip_edges_to_lines.s", void clip_edges_to_lines(struct EdgePoint *pts, s32 count))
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
    u8 old;
    u8 v;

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
                old = *p;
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
                if (old == 0xFF)
                {
                    *p = v;
                }
                else if (*p < v)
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
END_NONMATCH

NONMATCH("asm/code_080E5590/fill_iris_spans.s", void fill_iris_spans(s32 cx, s32 cy, s32 scale, s32 radius))
{
    s32 y;
    s32 radSq;
    s32 rcp;
    s32 dy;
    s32 dySq;
    s32 t;
    s32 frac;
    s32 h;
    s32 w;
    s32 half;
    s32 left;
    s32 right;
    u8 *line;

    line = (u8 *)gUnk_03000F94 + ((gUnk_03000F98 * 5) << 7);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0xFFFFFFFF, line, 0x280);
    radSq = radius * radius;
    rcp = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x40000000, radSq);
    for (y = 0; y < 160; y += 2)
    {
        dy = y - cy;
        dySq = dy * dy;
        if (dySq < radSq)
        {
            t = dySq * rcp;
            if (t < 0)
            {
                t += 0xFFFF;
            }
            frac = t >> 16;
            h = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(0x4000 - frac);
            w = h * scale;
            if (w < 0)
            {
                w += 0x7F;
            }
            half = w >> 7;
            left = cx - half;
            if (left <= 239)
            {
                if (left < 0)
                {
                    line[1] = 0;
                }
                else
                {
                    line[1] = left;
                }
                right = cx + half;
                if (right < 0)
                {
                    line[0] = 0;
                }
                if (right <= 239)
                {
                    line[0] = right;
                }
            }
        }
        dy = (y + 1) - cy;
        dySq = dy * dy;
        if (dySq < radSq)
        {
            t = dySq * rcp;
            if (t < 0)
            {
                t += 0xFFFF;
            }
            frac = t >> 16;
            h = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(0x4000 - frac);
            w = h * scale;
            if (w < 0)
            {
                w += 0x7F;
            }
            half = w >> 7;
            left = cx - half;
            if (left <= 239)
            {
                if (left < 0)
                {
                    line[5] = 0;
                }
                else
                {
                    line[5] = left;
                }
                right = cx + half;
                if (right < 0)
                {
                    line[4] = 0;
                }
                if (right <= 239)
                {
                    line[4] = right;
                }
            }
        }
        line += 8;
    }
}
END_NONMATCH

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
        gUnk_03000F9C = *(void **)(gSys + vblankCbOffset);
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

extern u32 gUnk_02000010[];
NONMATCH("asm/code_080E5590/unknown_thumb_080e5cc8.s", void unknown_thumb_080e5cc8(s32 phase, s32 lines, s32 start, s32 amp, s32 freq))
{
    u32 *dst;
    u16 *dst16;
    s32 i;
    s32 line;
    s32 j;
    s32 k;
    s32 end;
    s32 off;

    dst = (u32 *)(gUnk_03000FA4 + ((gUnk_03000FB0 * 5) << 7) * gUnk_03000FA8);
    if (lines > 0xA0)
        lines = 0xA0;
    for (i = 0; i < lines; i++)
    {
        j = gUnk_03000FAC;
        end = j + gUnk_03000FB0;
        for (; j < end; j++)
            *dst++ = gUnk_02000010[j];
    }
    dst16 = (u16 *)dst;
    for (k = 0, line = lines; line < 0xA0; line++)
    {
        s32 t = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(freq << 8, k + start);

        off = k * 2 + (k + start) * amp * (gSineTable[(t + phase) & 0xFF] / 64 + 0x100) / 0x10000;
        k++;
        j = gUnk_03000FAC;
        end = j + gUnk_03000FB0;
        for (; j < end; j++)
        {
            *dst16++ = ((u16 *)gUnk_02000010)[j * 2];
            *dst16++ = *(u16 *)(gUnk_02000012 + j * 4) - off;
        }
    }
    *(vu16 *)0x02000000 |= 0x2000;
    {
        register vu16 *win asm("r1") = (vu16 *)&gUnk_02000048;

        *win = 0x3F;
        win++;
        *win = 0x1F;
        win -= 5;
        *win = 0xF0;
        win += 2;
        *win = (lines << 8) | 0xA0;
        win += 6;
        *win = 0xCE;
        win += 2;
        *win = 2;
    }
}
END_NONMATCH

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
    textOff = driverOff + (0x0819A4F0 - (u32)iwram_overlay);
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

/* gSys + 0x28: the key state (0x2A: the keys newly pressed this frame). */
struct SysKeys
{
    u8 filler0[0x28];
    u16 unk28;
    u16 newKeys;
    u16 unk2C;
    u16 unk2E;
};

#define SYS_KEYS ((struct SysKeys *)gSys)

/* The text printer (struct TextPrinter in code_080E9020.c): voice_setup_params sets it up. */
struct TextPrinter
{
    u32 unk0;
    u32 font;
    u8 *text;           /* the next byte to read */
    u8 x;               /* cursor, in pixels */
    u8 y;
    u8 leftMargin;
    u8 rightMargin;
    u8 unk10;
    u8 levels;
    u8 flags;
    u8 width;
};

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

/* Sets up a text object: clears both 0x34-byte text states (gUnk_03000FB8 gets its defaults),
   allocates and clears the TextObj, builds a chain of recordCount records over the region
   [regionBase, regionBase + regionSize), and allocates textBlock, a 32-byte aligned buffer of
   regionSize bytes that mirrors the region (bufferOffset converts region addresses to it). */
struct TextHolder *init_text_obj(struct TextHolder *holder, u32 regionBase, u32 regionSize, u32 recordCount)
{
    struct TextScratch *state;
    void *table;
    u32 block;
    u32 aligned;

    ((void (*)(u32, void *, u32))gMemRoutines)(0, gUnk_03000FB8, 0x34);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gUnk_03000FBC, 0x34);
    state = (struct TextScratch *)gUnk_03000FB8;
    state->unk28 = 1;
    state->unk2A = 1;
    state->unk2C = 2;
    state->unk2E = 1;
    state->unk32 = 1;
    holder->obj = heap_alloc_raw(1, 0x1BC, gTextObjTag);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, holder->obj, 0x1BC);
    table = heap_alloc2(0x10, 1, gTextTableTag, 0);
    holder->records = build_record_chain(table, regionBase, regionSize, recordCount);
    block = (u32)heap_alloc_raw(1, regionSize + 0x20, gTextBlockTag);
    holder->obj->textBlock = (u8 *)block;
    aligned = (block + 0x1F) & 0xFFFFFFE0;
    holder->obj->bufferOffset = aligned - regionBase;
    holder->obj->frameTiles = gTextFrameTiles;
    return holder;
}

static inline void release_part_sound(u8 *slot)
{
    if ((u8)sound_is_playing(gTextModeTable[slot[0x41] >> 5]))
    {
        sound_stop_song(gTextModeTable[slot[0x41] >> 5]);
    }
}

/* Releases a text holder: frees its records, stops the song of each of the object's five
   parts that is marked in flags1B2 (the song is picked by its mode in gTextModeTable), then
   frees the object and its text block. keep bit 0 also frees the holder itself. */
void release_obj_parts(struct TextHolder *holder, u32 keep)
{
  struct TextObj *obj;
  u8 *base;
  s32 index;
  if (holder->records != 0)
  {
    free_text_pair(holder->records, 3);
  }
  holder->records = 0;
  obj = holder->obj;
  if (obj != 0)
  {
    index = 0;
    base = (u8 *) obj;
    for (; index < 5; index++, base += 0x4C)
    {
      if (((((u8) (holder->obj->flags1B2 >> index)) ^ 1) & 1) == 0)
      {
        const u16 *songTable = gTextModeTable;
        u8 *partMode = base + 0x41;
do { if ((u8) sound_is_playing(songTable[(*partMode) >> 5])) { sound_stop_song(songTable[(*partMode) >> 5]); } } while (0);
      }
    }

    if (holder->obj->textBlock != 0)
    {
      heap_free(holder->obj->textBlock);
    }
    heap_free(holder->obj);
    holder->obj = 0;
  }
  if (keep & 1)
  {
    heap_free_b(holder);
  }
}

NONMATCH("asm/code_080E5590/flags_vars_setup_bg_layer.s", void flags_vars_setup_bg_layer(struct TextHolder *holder, u8 layer, u8 palette, u32 a3, u8 a4, u16 a5, u32 a6, u32 a7, u32 a8))
{
    const u8 *src;
    u32 *vars;

    {
        struct TextObj *obj = holder->obj;

        obj->bgCnt = (u16 *)(gUnk_02000008 + layer * 2);
        obj->bgHofs = (u16 *)(gUnk_02000008 + 8 + layer * 4);
        obj->bgVofs = (u16 *)(gUnk_02000012 + layer * 4);
        obj->bgLayer = layer;
    }
    holder->obj->palette = palette;
    {
        struct TextObj *obj = holder->obj;

        obj->unk184 = a3;
        obj->unk1B0 = a5;
    }
    {
        struct TextObj *obj = holder->obj;

        obj->unk1B3 = 0;
        obj->flags1B2 = 0;
    }
    holder->obj->unk1B4 = 0;
    holder->obj->unk1B7_hi = a4;
    vars = (u32 *)gUnk_03000FBC;
    vars[0] = a6;
    vars[1] = a7;
    vars[2] = a8;
    if (palette < 16)
    {
        src = gRomPaletteStatus;
        if (gSys[0x888] & 6)
            src += 0x20;
        cpu_fast_set(src, gUnk_02000080 + palette * 32, 8);
        *(u16 *)(gSys + 2) |= 1 << palette;
    }
}
END_NONMATCH

u32 lang_table_pair(struct TextHolder *holder, u8 **table);
void clear_slot_rect(struct TextHolder *holder, u32 slot);
void copy_map_rects(struct TextHolder *holder, u32 mask);
u32 free_list_alloc(void *st, u32 size);
void fill_tile_map_rect(struct TextHolder *holder, struct TextSlot *slot, u16 x, u16 y, u8 width, u8 height);
void set_obj_fields(struct TextHolder *holder, struct TextSlot *slot, u32 index, u32 width, u8 height, u16 a6, u16 flags);
s32 voice_setup_params(void *printer, u32 buf, s32 width, u8 leftMargin, u8 rightMargin, u8 lo, s8 hi, u8 table, u8 level, u8 font);
void *voice_set_data_ptr(void *printer, u8 a1, u8 a2, void *ptr);
void draw_obj_dma_tiles(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void upload_box_frame(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void dma_tile_upload(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void fill_rect_55(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void fill_rect_88(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void dma_copy_or_queue(u32 src, u32 dst, u32 len, u32 unit, u32 flags);
extern const u8 gHeightTable[];

/* Draws one text box into a slot of the text holder: sizes the box (w/h are in tiles, 0 w = measure the
 * text from the language table), clears the slot's old box, allocates and clears its tile buffer,
 * draws the frame in the style given by flags & 7, and DMAs the buffer to VRAM (or queues the DMA
 * when the slot is in the queue mask). */
void draw_text_prim(struct TextHolder *holder, u8 slotIndex, u16 left, u16 top, u8 width, u8 height, u16 a6, u16 flags, u8 sound, u8 **langTable)
{
    struct TextSlot *slot;
    struct TextObj *obj;
    u8 *text;
    u32 tileBuf;
    u32 size;
    s16 sx;
    s16 sy;
    vu32 *dma;

    if (width == 0)
        width = lang_table_pair(holder, langTable) >> 16;
    text = langTable[gSys[0x8C0]];
    if ((flags & 7) == 2)
    {
        if (height < 4)
            height = 4;
        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }
    width += 4;
    height += 2;
    if (slotIndex != 4)
    {
        clear_slot_rect(holder, 4);
        copy_map_rects(holder, 0x10);
    }
    slot = &holder->obj->slots[slotIndex];
    slot->x = left;
    slot->y = top;
    slot->width = width;
    slot->height = height;
    slot->flags = flags;
    slot->sound = sound;
    slot->unk41_b3 = 0;
    slot->unk42_b0 = 0;
    slot->unk42_b1 = 1;
    slot->unk42_b2 = 0;
    slot->unk42_b3 = 0;
    slot->unk28 = 0;
    slot->unk3A = 0;
    slot->unk43_b2 = 0;
    slot->unk43_b1 = 0;
    slot->unk43_b0 = 0;
    slot->unk42_b7 = 0;
    slot->unk48 = 0;
    slot->unk44 = 0;
    size = (width + 1) * (height + 1) * 32;
    tileBuf = slot->buffer = free_list_alloc(holder->records, size) + holder->obj->bufferOffset;
    ((void (*)(u32, u32, u32))gMemRoutines)(0, tileBuf, size);
    sx = left;
    sy = top;
    fill_tile_map_rect(holder, slot, sx, sy, width + 1, height + 1);
    set_obj_fields(holder, slot, slotIndex, width, height, a6, flags);
    text += 2;
    left = sx % 8;
    top = sy % 8;
    voice_setup_params(slot, tileBuf, width + 1, left + 16, 24 - left, 0, 0, 6, 1, holder->obj->unk1B7_hi);
    voice_set_data_ptr(slot, 0, (s16)top + 9 + (height - 4 <= 5 ? gHeightTable[height - 4] : 3), text);
    holder->obj->unk1B4 |= holder->obj->flags1B2 |= 1 << slotIndex;
    switch (flags & 7)
    {
    case 1:
        draw_obj_dma_tiles(holder, tileBuf, left, top, width, height);
        fill_rect_55(holder, tileBuf, left, top, width, height);
        break;
    case 2:
        upload_box_frame(holder, tileBuf, left, top, width, height);
        fill_rect_55(holder, tileBuf, left, top, width, height);
        break;
    case 3:
        dma_tile_upload(holder, tileBuf, left, top, width, height);
        fill_rect_88(holder, tileBuf, left, top, width, height);
        break;
    default:
        ((void (*)(u32, u32, u32))gMemRoutines)(0, tileBuf, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->obj;
    if ((obj->unk1B3 >> slotIndex) & 1)
    {
        dma_copy_or_queue(tileBuf, tileBuf - obj->bufferOffset, (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = tileBuf;
        dma[1] = tileBuf - obj->bufferOffset;
        dma[2] = (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | 0x84000000;
        dma[2];
    }
}

u32 text_run_layout(void *obj, void *dataPtr, u32 mode);
u32 free_list_alloc(void *st, u32 size);
void fill_tile_map_rect(struct TextHolder *holder, struct TextSlot *slot, u16 x, u16 y, u8 width, u8 height);
void set_obj_fields(struct TextHolder *holder, struct TextSlot *slot, u32 index, u32 width, u8 height, u16 a6, u16 flags);
s32 voice_setup_params(void *printer, u32 buf, s32 width, u8 leftMargin, u8 rightMargin, u8 lo, s8 hi, u8 table, u8 level, u8 font);
void *voice_set_data_ptr(void *printer, u8 a1, u8 a2, void *ptr);
void draw_obj_dma_tiles(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void upload_box_frame(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void dma_tile_upload(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void fill_rect_55(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void fill_rect_88(struct TextHolder *holder, u32 buf, s16 x, s16 y, u8 w, u8 h);
void dma_copy_or_queue(u32 src, u32 dst, u32 len, u32 unit, u32 flags);
extern const u8 gHeightTable[];
/*
 * Sets up text box `index` of the holder at (x, y), sized in 8x8 tiles (width, height): fills in the
 * slot's geometry, flags and sound, clears its tile buffer, lays the text out, draws the box frame for
 * its style (flags & 7) and queues the tiles for DMA upload.
 */
void draw_text_box(struct TextHolder *holder, u8 index, u16 x, u16 y, u8 width, u8 height, u16 a6, u16 flags, u8 sound, u8 *text)
{
    struct TextSlot *slot;
    struct TextObj *obj;
    u32 tiles;
    u32 byteSize;
    s32 row;
    s32 pos;
    u8 line;
    s16 sx;
    s16 sy;
    vu32 *dma;

    if (width == 0)
        width = text_run_layout(holder, text, 0) >> 16;
    if ((flags & 7) == 2)
    {
        if (height < 4)
            height = 4;
        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }
    width += 4;
    height += 2;
    slot = &holder->obj->slots[index];
    slot->x = x;
    slot->y = y;
    slot->width = width;
    slot->height = height;
    slot->flags = flags;
    slot->sound = sound;
    slot->unk41_b3 = 0;
    slot->unk42_b0 = 0;
    slot->unk42_b1 = 1;
    slot->unk42_b2 = 0;
    slot->unk42_b3 = 0;
    slot->unk28 = 0;
    slot->unk3A = 0;
    slot->unk43_b2 = 0;
    slot->unk43_b1 = 0;
    slot->unk43_b0 = 0;
    slot->unk42_b7 = 0;
    slot->unk48 = 0;
    slot->unk44 = 0;
    byteSize = (width + 1) * (height + 1) * 32;
    tiles = slot->buffer = free_list_alloc(holder->records, byteSize) + holder->obj->bufferOffset;
    ((void (*)(u32, u32, u32))gMemRoutines)(0, tiles, byteSize);
    sx = x;
    sy = y;
    fill_tile_map_rect(holder, slot, sx, sy, width + 1, height + 1);
    set_obj_fields(holder, slot, index, width, height, a6, flags);
    text += 2;
    x = sx % 8;
    y = sy % 8;
    voice_setup_params(slot, tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1, holder->obj->unk1B7_hi);
    row = (s16)y + 9;
    if (height - 4 <= 5)
    {
        pos = row + gHeightTable[height - 4];
        line = pos;
    }
    else
    {
        pos = row + 3;
        line = pos;
    }
    voice_set_data_ptr(slot, 0, line, text);
    holder->obj->unk1B4 |= holder->obj->flags1B2 |= 1 << index;
    switch (flags & 7)
    {
    case 1:
        draw_obj_dma_tiles(holder, tiles, x, y, width, height);
        fill_rect_55(holder, tiles, x, y, width, height);
        break;
    case 2:
        upload_box_frame(holder, tiles, x, y, width, height);
        fill_rect_55(holder, tiles, x, y, width, height);
        break;
    case 3:
        dma_tile_upload(holder, tiles, x, y, width, height);
        fill_rect_88(holder, tiles, x, y, width, height);
        break;
    default:
        ((void (*)(u32, u32, u32))gMemRoutines)(0, tiles, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->obj;
    if ((obj->unk1B3 >> index) & 1)
    {
        dma_copy_or_queue(tiles, tiles - obj->bufferOffset, (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = tiles;
        dma[1] = tiles - obj->bufferOffset;
        dma[2] = (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | 0x84000000;
        dma[2];
    }
}

void set_slot_value(u32 id, s32 value);
void emit_box_oam(struct TextHolder *holder, struct TextScratch *box);
void emit_oam_entry(struct TextHolder *holder, struct TextSlot *slot, u16 index);
u32 track_run(struct TextPrinter *printer);
void slot_tile_upload_draw_obj_tiles(struct TextHolder *holder, struct TextSlot *slot);
void text_mode_update(struct TextHolder *holder, u32 sound, u32 mode);
void mem_copy_fast(void *dst, const void *src, u32 n);
u32 layout_text_run(struct TextPrinter printer, u32 mode);
u8 *text_copy_entry(u8 *dst, u16 idx);
u8 *format_decimal(u8 *dst, u16 width, s32 value);
extern u8 *gStrEqual;
extern u8 *gStrNotEqual;
NONMATCH("asm/code_080E5590/text_layer_step.s", u16 text_layer_step(struct TextHolder *holder))
{
    struct TextScratch *st;
    struct TextSlot *slot;
    struct TextPrinter *printer;
    struct TextPrinter copy;
    u16 lineY;
    u16 drawn;
    u16 tmp;
    u16 cleared;
    s16 i;
    u8 count;
    s32 c;
    u32 mode;
    u32 w;
    u32 snd;

    if (holder->obj->flags1B2 == 0)
        return 0;
    holder->obj->frame++;
    if (holder->obj->unk1B6_b4)
    {
        TEXT_BOX->boxKind = 0;
        TEXT_BOX->boxOn = 0;
        holder->obj->unk1B6_b4 = 0;
    }
    else if (holder->obj->unk1B6_b6)
    {
        st = TEXT_BOX;
        if ((count = st->count) > 1)
        {
            if (SYS_KEYS->unk28 & 0x40)
            {
                if (SYS_KEYS->unk2E & 0x40)
                {
                    if (st->cursor != 0)
                        st->cursor--;
                    else
                        st->cursor = count - 1;
                    set_slot_value(0x4E, -1);
                }
            }
            else if (SYS_KEYS->unk28 & 0x20)
            {
                if (SYS_KEYS->unk2E & 0x20)
                {
                    if (st->cursor != 0)
                        st->cursor--;
                    else
                        st->cursor = count - 1;
                    set_slot_value(0x4E, -1);
                }
            }
            else if (SYS_KEYS->unk28 & 0x80)
            {
                if (SYS_KEYS->unk2E & 0x80)
                {
                    if (st->cursor < st->count - 1)
                        st->cursor++;
                    else
                        st->cursor = 0;
                    set_slot_value(0x4E, -1);
                }
            }
            else if (SYS_KEYS->unk28 & 0x10)
            {
                if (SYS_KEYS->unk2E & 0x10)
                {
                    if (st->cursor < st->count - 1)
                        st->cursor++;
                    else
                        st->cursor = 0;
                    set_slot_value(0x4E, -1);
                }
            }
            st->x = TEXT_BOX->choiceX[TEXT_BOX->cursor];
            st->y = TEXT_BOX->choiceY[TEXT_BOX->cursor];
        }
        else if (st->count == 0)
        {
            slot = &holder->obj->slots[holder->obj->unk1B5];
            st->x = slot->width * 8 + slot->x - 0x11;
            st->y = slot->height * 8 + slot->y - 0x14;
            holder->obj->unk1B6_b0++;
            TEXT_BOX->count++;
        }
        if (holder->obj->unk1B6_b0)
        {
            st->boxOn = 1;
            st->boxFrame = 0;
            st->boxTimer = 1;
            holder->obj->unk1B6_b0 = 0;
        }
        else if (TEXT_BOX->count > 1)
        {
            if (TEXT_BOX->unk2A & SYS_KEYS->newKeys)
            {
                set_slot_value(0x60, -1);
                holder->obj->unk1B6_b6 = 0;
                holder->obj->unk1B6_b4 = 1;
                TEXT_BOX->unk32 = 1;
                TEXT_BOX->count = 0;
            }
            else if (TEXT_BOX->unk32 < TEXT_BOX->count && (TEXT_BOX->unk2C & SYS_KEYS->newKeys))
            {
                set_slot_value(0x61, -1);
                holder->obj->unk1B6_b6 = 0;
                holder->obj->unk1B6_b4 = 1;
                TEXT_BOX->cursor = TEXT_BOX->unk32;
                TEXT_BOX->unk32 = 1;
                TEXT_BOX->count = 0;
            }
        }
        else if (TEXT_BOX->unk28 & SYS_KEYS->newKeys)
        {
            holder->obj->unk1B6_b6 = 0;
            holder->obj->unk1B6_b4 = 1;
            TEXT_BOX->count = 0;
        }
        emit_box_oam(holder, st);
    }
    else if (TEXT_BOX->unk2E & SYS_KEYS->newKeys)
    {
        holder->obj->unk1B6_b5 = 1;
    }

    cleared = 0;
    drawn = 0;
    tmp = 0;
    holder->obj->unk1B4 = 0x7F;
    if (!holder->obj->unk1B6_b5)
        tmp = holder->obj->frame != 1;
    for (i = 0, slot = holder->obj->slots; i < 5; i++, slot++)
    {
        if ((((u8)(holder->obj->flags1B2 >> i)) ^ 1) & 1)
            continue;
        if (tmp)
        {
            emit_oam_entry(holder, slot, i);
            drawn |= 1 << i;
            continue;
        }
        if (slot->unk42_b1)
        {
            emit_oam_entry(holder, slot, i);
            holder->obj->flags1B2 &= ~(1 << i);
            holder->obj->unk1B3 |= 1 << i;
            slot->unk41_b3 = 0;
            slot->unk42_b1 = 0;
            cleared |= 1 << i;
            drawn |= 1 << i;
            continue;
        }
        if (slot->unk42_b2)
        {
            emit_oam_entry(holder, slot, i);
            slot->unk41_b3 = 0;
            drawn |= 1 << i;
            continue;
        }
        if (holder->obj->unk1B6_b6 && holder->obj->unk1B5 == i)
        {
            emit_oam_entry(holder, slot, i);
            slot->unk41_b3 = 0;
            drawn |= 1 << i;
            continue;
        }
        if (slot->unk3A != 0)
        {
            emit_oam_entry(holder, slot, i);
            slot->unk41_b3 = 0;
            slot->unk3A--;
            drawn |= 1 << i;
            continue;
        }
        printer = &slot->printer;
        slot->dirty = 0;
        mode = slot->unk41_b3;
    loop:
        c = (u16)track_run(printer);
        if (c == 0)
            continue;
        if (c == 0xFF00)
            goto flush;
        switch ((c & 0xFFE0) == 0xFF00 ? c & 0x1F : 0)
        {
        case 0:
            slot->unk42_b0 = slot->unk42_b0 | holder->obj->unk1B6_b5;
            if (mode != 0)
            {
                if (slot->unk42_b0)
                    mode = 2;
            }
            else
            {
                mode = 1;
            }
            slot->dirty = 1;
            if (slot->unk42_b0 || c == 0xFF)
                goto loop;
            break;
        case 1:
            slot_tile_upload_draw_obj_tiles(holder, slot);
            slot->unk42_b1 = 1;
            slot->unk42_b0 = 0;
            mode = 0;
            snd = slot->sound;
            if (snd > 4)
            {
                sound_stop_song(gTextModeTable[snd]);
                slot->sound = 1;
            }
            goto loop;
        case 3:
            slot->unk42_b0 = 1;
            mode = 2;
            goto loop;
        case 4:
            if (TEXT_BOX->count == 0)
            {
                if (slot->unk42_b0 && (mode & 1))
                    mode = 2;
                TEXT_BOX->boxKind = 2;
                TEXT_BOX->cursor = 0;
                holder->obj->unk1B6_b4 = 0;
                holder->obj->unk1B6_b0++;
            }
            TEXT_BOX->choiceX[TEXT_BOX->count] = (u16)(((s16)slot->x & ~7) + printer->x) + 11;
            TEXT_BOX->choiceY[TEXT_BOX->count] = (u16)(((s16)slot->y & ~7) + printer->y) + -7;
            TEXT_BOX->count++;
            goto loop;
        case 5:
            if (slot->unk42_b3)
            {
                slot->unk42_b3--;
                goto loop;
            }
            if (mode & 1)
                mode = 0;
            slot->unk42_b2 = 1;
            break;
        case 11:
            c = *printer->text++;
            tmp = (s16)slot->y % 8;
            mem_copy_fast(&copy, printer, 0x14);
            w = layout_text_run(copy, 0) & 0xFFFF;
            switch (c)
            {
            case 0:
                lineY = 9;
                break;
            case 1:
                lineY = (u16)((slot->height - 1) * 8 - w + 10) >> 1;
                break;
            case 2:
                lineY = (slot->height - 1) * 8 - w - 4;
                break;
            }
            voice_set_data_ptr(printer, 0, tmp + lineY, printer->text);
            goto loop;
        case 12:
            if (mode & 1)
                mode = 0;
            slot->unk3A = *printer->text++;
            break;
        case 13:
            c = *printer->text++;
            slot->unk28 = printer->text;
            if (*TEXT_VARS->compare != c)
                printer->text = gStrNotEqual;
            else
                printer->text = gStrEqual;
            goto loop;
        case 14:
            printer->text++;
            slot->unk28 = printer->text;
            printer->text = text_copy_entry(slot->insert, *TEXT_VARS->itemId);
            goto loop;
        case 15:
            printer->text++;
            slot->unk28 = printer->text;
            printer->text = format_decimal(slot->insert, 0, *TEXT_VARS->number);
            goto loop;
        case 16:
            c = *printer->text++;
            slot->unk28 = printer->text;
            printer->text = format_decimal(slot->insert, c, *TEXT_VARS->number);
            goto loop;
        case 17:
            if (TEXT_BOX->count == 0)
                TEXT_BOX->boxKind = *printer->text++ & 3;
            else
                printer->text++;
            if (mode & 1)
                mode = 0;
            slot->unk42_b0 = 0;
            holder->obj->unk1B6_b6 = 1;
            holder->obj->unk1B5 = i;
            break;
        case 10:
            if (mode & 1)
                mode = 0;
            if (slot->unk28 == 0)
            {
                if (slot->flags & 0x800)
                {
                    if (!holder->obj->unk1B6_b4 && !holder->obj->unk1B6_b6)
                    {
                        holder->obj->flags1B2 |= cleared;
                        clear_slot_rect(holder, (u16)i);
                        holder->obj->flags1B2 &= ~cleared;
                        cleared = 0;
                        text_mode_update(holder, slot->sound, mode);
                        slot->unk41_b3 = 0;
                        continue;
                    }
                }
                else
                {
                    holder->obj->unk1B4 &= ~(1 << i);
                }
                printer->text -= 2;
                if (!(slot->unk42_b0 | slot->unk42_b1))
                {
                    emit_oam_entry(holder, slot, i);
                    drawn |= 1 << i;
                    text_mode_update(holder, slot->sound, mode);
                    slot->unk41_b3 = 0;
                    continue;
                }
                break;
            }
            printer->text = slot->unk28;
            slot->unk28 = 0;
            goto loop;
        }
    flush:
        if (slot->dirty)
        {
            dma_copy_or_queue(slot->buffer, slot->buffer - holder->obj->bufferOffset, (slot->width + 1) * (slot->height + 1) * 32, 0x20, 0);
            slot->dirty = 0;
        }
        emit_oam_entry(holder, slot, i);
        drawn |= 1 << i;
        text_mode_update(holder, slot->sound, mode);
        slot->unk41_b3 = (mode == 0 || mode == 2) ? 0 : 3;
    }
    if (drawn == 0 || holder->obj->frame > 1)
        holder->obj->frame = 0;
    if (!(holder->obj->unk1B8 & 2))
        copy_map_rects(holder, holder->obj->flags1B2 ^ holder->obj->unk1B3);
    holder->obj->unk1B3 = holder->obj->flags1B2;
    holder->obj->unk1B4 &= drawn;
    holder->obj->unk1B6_b5 = 0;
    return drawn;
}
END_NONMATCH
