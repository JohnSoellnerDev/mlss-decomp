#include "global.h"
#include "ram_routines.h"
#include "tile_window.h"

#define DISPCNT_SHADOW 0x02000000

extern u32 gSavedDispcnt;
extern u16 gUnk_02000018;
s32 distance_step(s32 x, s32 y, s32 z);

void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void dma_fill_or_queue(u32 value, void *dst, u32 len, u32 unit, u32 flags);
void heap_free(void *p);
void heap_free_b(void *p);
void alloc_tile_slot(u8 *obj, u8 idx, u8 palette);
void release_tile_slot(u8 *obj, u8 idx);
void cpu_set(const void *src, void *dst, u32 ctl);
void free_list_move(void *head, void *block);
u32 free_list_alloc(void *list, u32 size);
void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void vram_slots_draw_number(u8 *base, u8 maxTiles, u16 x, u16 y, u32 value, u8 palette, u32 align, u32 font);

static inline struct TileSlot *slot_at(u8 *obj, u32 idx)
{
    return (struct TileSlot *)(obj + idx * 0x14);
}

struct TileSlotFlags
{
    u8 filler0[5];
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* TileSlot.size as bitfields: the tile count (width * height) and the two flag bits of byte 5. */
struct TileSlotSizeBits
{
    u8 filler0[4];
    u16 tiles : 14;
    u16 map : 1;
    u16 allocated : 1;
};

struct MoveObj
{
    u8 filler0[0x10];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x7C - 0x1C];
    u16 rate;
    u16 timer;
    u8 filler80[0x84 - 0x80];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler90[0x94 - 0x90];
    s32 phase;
    s32 unk98;
    u8 filler9C[0xAE - 0x9C];
    s16 velX;
    s16 velY;
    s16 velH;
};


/* Sets up tile slot idx of a window (obj) as a width x height rectangle at column, row of tilemap
 * (0 or 1). A slot already in use is released first; its tile block is freed again later. */
void set_tile_slot(u8 *obj, u8 idx, u32 tilemap, u32 column, u32 row, u32 width, u32 height)
{
    struct TileSlot *slot = (struct TileSlot *)(obj + idx * 0x14);
    u32 bit6;

    if (slot->maxTiles != 0)
    {
        release_tile_slot(obj, idx);
    }
    ((struct TileSlotFlags *)slot)->bit6 = tilemap & 1;
    ((struct TileSlotFlags *)slot)->bit7 = 0;
    ((struct TileSlotSizeBits *)slot)->tiles = width * height;
    slot->value = column;
    slot->unk1 = row;
    slot->maxTiles = width;
    slot->unk3 = height;
    bit6 = ((struct TileSlotFlags *)slot)->bit6;
    slot->pos = (bit6 * 5 << 7) + (row << 5) + column;
    slot->end = ((height - 1) << 5) + width;
    slot->block = 0;
}

/* Adds the span [start, start + len) to the object's sorted list of spans, merging it into any span
 * it touches or overlaps. A new node comes from the free list at obj + 0x1F0. */
void insert_span(u8 *obj, s32 start, s32 len)
{
    s32 end = start + len;
    struct SpanNode *prev = 0;
    struct SpanNode *node = *(struct SpanNode **)(obj + 0x1F4);
    struct SpanNode *freeNode;

    if (node == 0 || end < node->start)
    {
        goto alloc;
    }
    do
    {
        if (node->start + node->len >= start)
        {
            goto merge;
        }
        prev = node;
        node = node->next;
        if (node == 0)
        {
            goto alloc;
        }
    } while (end >= node->start);
    goto alloc;
merge:
    if (start < node->start)
    {
        node->len = node->start - start + node->len;
        node->start = start;
    }
    if (node->start + node->len < end)
    {
        node->len = end - node->start;
    }
    return;
alloc:
    freeNode = *(struct SpanNode **)(obj + 0x1F0);
    *(struct SpanNode **)(obj + 0x1F0) = freeNode->next;
    if (prev != 0)
    {
        prev->next = freeNode;
    }
    else
    {
        *(struct SpanNode **)(obj + 0x1F4) = freeNode;
    }
    freeNode->next = node;
    freeNode->start = start;
    freeNode->len = len;
}

extern u8 *gMemRoutines;
void insert_span(u8 *obj, s32 start, s32 len);
NONMATCH("asm/code_08084DB4/alloc_tile_slot.s", void alloc_tile_slot(u8 *obj, u8 idx, u8 palette))
{
    struct TileSlot *slot = (struct TileSlot *)(obj + idx * 0x14);
    void *list;
    void **head;
    u8 flags;
    u32 sel;
    u32 off;
    u32 size;
    u32 block;
    u32 tile;
    u32 attr;
    u32 width;
    s32 rows;
    u16 *cell;
    u16 *p;
    u32 left;

    flags = ((u8 *)slot)[5];
    if ((flags & 0x80) == 0)
    {
        flags |= 0x80;
        ((u8 *)slot)[5] = flags;
        sel = ((u32)flags << 25) >> 31;
        size = ((u32)slot->size << 18) >> 18;
        if (slot->spare == 0)
        {
            slot->spare = slot->block;
        }
        off = sel * 4;
        head = (void **)(obj + 0x280);
        list = *(void **)((u8 *)head + off);
        size <<= 5;
        block = free_list_alloc(list, size);
        slot->block = (u8 *)block;
        tile = ((block - 0x06004000) << 11) >> 16;
        ((void (*)(u32, u8 *, u32))gMemRoutines)(0, (u8 *)block, size);
        width = slot->maxTiles;
        rows = slot->unk3;
        cell = *(u16 **)(obj + 0x288) + slot->pos;
        attr = ((palette & 0xF) << 12) | tile;
        while (--rows >= 0)
        {
            if (width != 0)
            {
                p = cell;
                left = width;
                do
                {
                    *p++ = attr++;
                } while (--left != 0);
            }
            cell += 0x20;
        }
        insert_span(obj, slot->pos, slot->end);
    }
}
END_NONMATCH


/* Draws one window frame into the slot's tile map: the rectangle record `rect_index` of `obj` gives the
 * frame's x, y, width and height in tiles, `kind` picks the frame style (0 plain, 1 with a notched right
 * edge, 2/3 a header frame with a tab, 4 a frame extended one row down). Each tile is palette 8 with the
 * frame's tile number. The map is 32 tiles wide, its base is in obj->0x288. */
void draw_slot_frame(u8 *obj, u8 slot, u8 rect_index, u32 kind)
{
    u8 *rect;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    u16 first_cell;
    u16 *cell;
    u16 *next_row;
    s32 inner_rows;
    s32 mid_rows;
    s32 col;
    u32 palette;

    rect = obj + rect_index * 0x14;
    switch (kind)
    {
    case 0:
        x = rect[0];
        y = rect[1];
        w = rect[2];
        h = rect[3];
        break;
    case 1:
        x = rect[0];
        y = rect[1];
        w = rect[2] - 1;
        h = rect[3];
        break;
    case 2:
    case 3:
        x = rect[0] - 1;
        y = rect[1] - 1;
        w = rect[2] + 2;
        h = rect[3];
        break;
    case 4:
        x = rect[0];
        y = rect[1];
        w = rect[2];
        h = rect[3] + 1;
        break;
    default:
        break;
    }

    set_tile_slot(obj, slot, 1, x, y, w, h);
    first_cell = (y << 5) + 0x280 + x;
    cell = *(u16 **)(obj + 0x288) + first_cell;
    insert_span(obj, first_cell, ((h - 1) << 5) + w);

    switch (kind)
    {
    case 0:
        palette = 8;
        cell[0] = (palette << 12) | 1;
        inner_rows = h - 2;
        next_row = cell + 0x20;
        for (col = 1; col < w; col++)
            cell[col] = (palette << 12) | 2;
        h = inner_rows;
        while (--h >= 0)
        {
            cell += 0x20;
            cell[0] = (palette << 12) | 3;
            for (col = 1; col < w; col++)
                cell[col] = (palette << 12) | 4;
            next_row = cell + 0x20;
        }
        cell = next_row;
        cell[0] = (palette << 12) | 5;
        for (col = 1; col < w; col++)
            cell[col] = (palette << 12) | 6;
        break;
    case 1:
        palette = 8;
        w--;
        col = 0;
        inner_rows = h - 2;
        next_row = cell + 0x20;
        for (; col < w; col++)
            cell[col] = (palette << 12) | 2;
        cell[col] = (palette << 12) | 0x401;
        h = inner_rows;
        while (--h >= 0)
        {
            cell += 0x20;
            for (col = 0; col < w; col++)
                cell[col] = (palette << 12) | 4;
            cell[col] = (palette << 12) | 0x403;
            next_row = cell + 0x20;
        }
        cell = next_row;
        for (col = 0; col < w; col++)
            cell[col] = (palette << 12) | 6;
        cell[col] = (palette << 12) | 0x405;
        break;
    case 2:
    case 3:
        palette = 8;
        cell[0] = (palette << 12) | 0x12;
        cell[1] = (palette << 12) | 0xD;
        w -= 2;
        col = 2;
        mid_rows = h - 4;
        for (; col < w; col++)
            cell[col] = (palette << 12) | 0xE;
        cell[col] = (palette << 12) | 0x40D;
        col++;
        cell[col] = (palette << 12) | 0x412;
        w++;
        cell += 0x20;
        cell[0] = (palette << 12) | 0x13;
        for (col = 1; col < w; col++)
            cell[col] = (palette << 12) | 4;
        cell[col] = (palette << 12) | 0x413;
        h = mid_rows;
        while (--h >= 0)
        {
            cell += 0x20;
            cell[0] = (palette << 12) | 0xF;
            for (col = 1; col < w; col++)
                cell[col] = (palette << 12) | 4;
            cell[col] = (palette << 12) | 0x40F;
        }
        cell += 0x20;
        cell[0] = (palette << 12) | 0x14;
        for (col = 1; col < w; col++)
            cell[col] = (palette << 12) | 4;
        cell[col] = (palette << 12) | 0x414;
        cell += 0x20;
        cell[0] = (palette << 12) | 0x15;
        cell[1] = (palette << 12) | 0x10;
        w--;
        for (col = 2; col < w; col++)
            cell[col] = (palette << 12) | 0x11;
        cell[col] = (palette << 12) | 0x410;
        col++;
        cell[col] = (palette << 12) | 0x415;
        break;
    case 4:
        palette = 8;
        cell[0] = (palette << 12) | 7;
        inner_rows = h - 2;
        next_row = cell + 0x20;
        for (col = 1; col < w; col++)
            cell[col] = (palette << 12) | 8;
        h = inner_rows;
        while (--h >= 0)
        {
            cell += 0x20;
            cell[0] = (palette << 12) | 9;
            for (col = 1; col < w; col++)
                cell[col] = (palette << 12) | 0xA;
            next_row = cell + 0x20;
        }
        cell = next_row;
        cell[0] = (palette << 12) | 0xB;
        for (col = 1; col < w; col++)
            cell[col] = (palette << 12) | 0xC;
        break;
    default:
        break;
    }
}

/* Returns the tile graphics block (TileSlot.block) of window slot idx. */
u8 *slot_block_ptr(struct TileWindow *win, u8 idx)
{
    u32 off = idx * sizeof(struct TileSlot);
    u8 *base = (u8 *)&win->slots[0].block;

    return *(u8 **)(base + off);
}

/* Clears a width x height rectangle of tilemap entries at (col_x, row_y) in the 32-tile screen
 * block `screen_block`, and frees its span in the window's tile allocator (insert_span). */
void clear_map_rect(u8 *win, u32 row_y, u32 col_x, u32 screen_block, s32 width, s32 height)
{
    u16 tile_off = row_y * 0x280 + screen_block * 32 + col_x;
    u16 *dst = *(u16 **)(win + 0x288) + tile_off;
    s32 j;

    insert_span(win, tile_off, ((height - 1) << 5) + width);
    while (--height >= 0)
    {
        j = width;
        while (--j >= 0)
            dst[j] = 0;
        dst += 0x20;
    }
}

// Copies a w x h block of cells from src (its rows TILE_WINDOW_MAP_WIDTH cells apart) to cell
// (x, y) of tilemap `map`, adding `add` to each cell (e.g. palette bits), and queues them for
// VRAM. Does nothing without src.
void copy_map_rect_add(struct TileWindow *win, u32 map, u32 x, u32 y, s32 w, s32 h, u16 *src, u32 add)
{
    if (src != NULL)
    {
        u16 start = map * TILE_WINDOW_MAP_CELLS + y * TILE_WINDOW_MAP_WIDTH + x;
        u16 *row = win->tilemap + start;
        s32 i;

        insert_span((u8 *)win, start, ((h - 1) << 5) + w);
        while (--h >= 0)
        {
            i = w;
            while (--i >= 0)
                row[i] = src[i] + add;
            row += TILE_WINDOW_MAP_WIDTH;
            src += TILE_WINDOW_MAP_WIDTH;
        }
    }
}

// Sets the first `rows` rows of tilemap `map`: copies them from src adding `value` to each cell,
// or, without src, fills them with `value`. The rows are queued for VRAM.
void fill_map_rect(struct TileWindow *win, u32 map, u16 *src, u32 rows, u32 value)
{
    u16 *dst;
    s32 cells;
    s32 i;
    u16 *cell;

    // map * TILE_WINDOW_MAP_CELLS cells, in bytes
    dst = (u16 *)((u8 *)win->tilemap + ((map * 5) << 8));
    if (src != NULL)
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)src, (u8 *)dst, rows << 6);
    }
    else
    {
        MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)((value << 16) | value, (u8 *)dst, rows << 6);
    }
    insert_span((u8 *)win, (map * 5) << 7, rows << 5);
    if (value != 0 && src != NULL)
    {
        cells = rows << 5;
        if (cells > 0)
        {
            cell = dst;
            i = cells;
            do
            {
                *cell = *cell + value;
                cell++;
            } while (--i != 0);
        }
    }
}

/* Queues a copy of tileCount tiles (32 bytes each) from tiles into the tile block of window slot
   idx, starting at its tile firstTile. */
void copy_slot_tiles(u8 *window, u8 idx, void *tiles, u32 firstTile, u32 tileCount)
{
    struct TileSlot *slot = slot_at(window, idx);
    u32 byteOffset = firstTile << 5;

    dma_copy_or_queue(tiles, slot->block + byteOffset, tileCount << 5, 0x20, 0);
}

/* Allocates tile graphics for window slot `slotIdx` with the given palette, then copies `src` into
   the slot's block. The copy length is the slot's width * height in tiles (32 bytes each). */
void copy_into_slot(u8 *window, u8 slotIdx, u8 *src, u8 palette)
{
    struct TileSlot *slot = slot_at(window, slotIdx);

    alloc_tile_slot(window, slotIdx, palette);
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(src, slot->block, ((u32)slot->size << 18) >> 13);
}

/* Fills tile slot idx of window obj with one colour: colors holds the palette in its high nibble and
 * the colour index in its low nibble. The slot's tiles are allocated, then every byte of their
 * block is set to that index (the four-byte pattern is built in pattern). */
void fill_slot(u8 *obj, u8 idx, u32 colors)
{
    struct TileSlot *slot = slot_at(obj, idx);
    u32 nibble;
    u32 pattern;

    alloc_tile_slot(obj, idx, (u8)(colors >> 4));
    nibble = colors & 0xF;
    pattern = (nibble << 4) + nibble;
    pattern += pattern << 8;
    pattern += pattern << 16;
    ((void (*)(u32, u8 *, u32))gMemRoutines)(pattern, slot->block, ((u32)slot->size << 18) >> 13);
}

/* Draws the number 'value' into tile slot idx of a window (obj) at column x, row y. The slot's tile
   block is allocated for the palette (the high nibble of palette), then the digits are drawn there. */
void draw_slot_number(u8 *obj, u8 idx, u32 x, u32 y, u32 value, u8 palette, u32 align)
{
    struct TileSlot *slot = slot_at(obj, idx);

    alloc_tile_slot(obj, idx, palette >> 4);
    vram_slots_draw_number(slot->block, slot->maxTiles, (u16)x, (u16)y, value, palette, align, 0);
}

/* Draws text into tile slot slotIdx of the window obj at pixel (x, y). The slot's tiles are
 * (re)allocated with the palette in the high nibble of color; NULL text draws nothing. */
void draw_slot_text(u8 *window, u8 slotIdx, u32 x, u32 y, u8 *text, u8 color)
{
    struct TileSlot *slot;

    if (text != 0)
    {
        slot = slot_at(window, slotIdx);
        alloc_tile_slot(window, slotIdx, color >> 4);
        draw_text(slot->block, slot->maxTiles, (u16)x, (u16)y, text, color);
    }
}

/* Frees window slot idx's tiles: gives its tile block back to its tilemap's free list (the first
 * time it only moves the block to spare), clears its rectangle of tilemap cells and queues them
 * for the copy to VRAM. A slot with no width is left alone. */
void release_tile_slot(u8 *obj, u8 idx)
{
    struct TileSlot *slot = (struct TileSlot *)(obj + idx * 0x14);
    u8 *block;
    void **heaps;
    u32 off;
    u16 *row;
    s32 rows;
    s32 col;
    u32 map;

    if (slot->maxTiles != 0)
    {
        if (slot->spare != 0)
        {
            block = slot->block;
            if (block == NULL)
            {
                return;
            }
            map = ((struct TileSlotFlags *)slot)->bit6;
            off = map * sizeof(void *);
            heaps = ((struct TileWindow *)obj)->tileHeaps;
            free_list_move(*(void **)((u8 *)heaps + off), block);
        }
        else
        {
            slot->spare = slot->block;
        }
        slot->block = NULL;
        rows = slot->unk3;
        row = ((struct TileWindow *)obj)->tilemap + slot->pos;
        while (--rows >= 0)
        {
            col = slot->maxTiles;
            while (--col >= 0)
                row[col] = 0;
            row += TILE_WINDOW_MAP_WIDTH;
        }
        insert_span(obj, slot->pos, slot->end);
    }
}

/* Copies every queued span of the window's tilemap to VRAM, then returns the span nodes to the
 * window's free list. Spans are read from the head of the dirty list (sorted by start). */
void flush_copy_queue(struct TileWindow *win)
{
    struct SpanNode *span;
    u32 mapVram;

    while ((span = win->dirtySpans) != 0)
    {
        /* Cells 0-0x27F are the first tilemap; the second one lives at a different VRAM address. */
        if (span->start <= TILE_WINDOW_MAP_CELLS - 1)
        {
            mapVram = 0x0600F000;
        }
        else
        {
            mapVram = 0x0600F300;
        }
        cpu_set((u8 *)win->tilemap + span->start * 2, (void *)(mapVram + span->start * 2), span->len & 0x1FFFFF);
        win->dirtySpans = span->next;
        span->next = win->freeSpans;
        win->freeSpans = span;
    }
}

/* Releases the tile blocks of every window slot: clears each slot's "allocated" bit and returns
 * its spare block to the free list of the tilemap the slot is on. */
void free_slot_blocks(u8 *obj)
{
    struct TileWindow *window = (struct TileWindow *)obj;
    struct TileSlot *slot;
    s32 i;

    for (i = 0; i < TILE_WINDOW_SLOT_COUNT; i++)
    {
        slot = &window->slots[i];
        ((struct TileSlotFlags *)slot)->bit7 = 0;
        if (slot->spare != NULL)
        {
            free_list_move(window->tileHeaps[((struct TileSlotFlags *)slot)->bit6], slot->spare);
            slot->spare = NULL;
        }
    }
}
/*
 * Saves DISPCNT (for restore_display) and sets the display up in the register buffer: every layer
 * and both windows on, BG2 and BG3 unscrolled, both windows covering the whole screen with every
 * layer shown, an even alpha blend; then clears BG3's tiles (char block 2) and tilemap (screen block 31).
 */
void reset_display(void)
{
    vu16 *reg;

    gSavedDispcnt = REG_BUF_DISPCNT;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON
                    | DISPCNT_OBJ_ON | DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;
    REG_BUF_BLDCNT = BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 | BLDCNT_TGT2_BG2
                   | BLDCNT_TGT2_OBJ | BLDCNT_TGT2_BD;
    REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 8);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(30);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(31);
    reg = (vu16 *)&gUnk_02000018;
    *reg = 0; // BG2HOFS
    reg++;
    *reg = 0; // BG2VOFS
    reg++;
    *reg = 0; // BG3HOFS
    reg++;
    *reg = 0; // BG3VOFS
    reg += 0x15;
    *reg = WIN_ALL_LAYERS | (WIN_ALL_LAYERS << 8); // WININ
    reg++;
    *reg = WIN_ALL_LAYERS | (WIN_ALL_LAYERS << 8); // WINOUT
    reg -= 5;
    *reg = WIN_RANGE(0, SCREEN_WIDTH); // WIN0H
    reg += 2;
    *reg = WIN_RANGE(0, SCREEN_HEIGHT); // WIN0V
    reg--;
    *reg = WIN_RANGE(0, SCREEN_WIDTH); // WIN1H
    reg += 2;
    *reg = WIN_RANGE(0, SCREEN_HEIGHT); // WIN1V
    dma_fill_or_queue(0, (void *)(VRAM + 0x8000), 0x5000, 0x20, 0);
    dma_fill_or_queue(0, (void *)(VRAM + 0xF800), 0x800, 0x20, 0);
}

/* Undoes reset_display: puts back the saved DISPCNT, frees the heap block at obj+0x288, and frees
 * obj itself when flags bit 0 is set. */
void restore_display(u8 *obj, u32 flags)
{
    *(u16 *)DISPCNT_SHADOW = gSavedDispcnt;
    heap_free(*(void **)(obj + 0x288));
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Solves a jump from height startH over the offset (targetX, targetY): from the air time, the
 * gravity and the per-frame damping, it works out the number of frames and the damped step sum, and
 * writes the per-frame velocities (outVx, outVy, outVh) that land it on the target. Returns the
 * gravity (per frame) the arc needs; extra, when not NULL, gets distance_step of the vertical
 * velocity, the gravity and startH. */
s32 jump_velocity(u16 *outVx, u16 *outVy, u16 *outVh, s32 targetX, s32 targetY, s32 startH, s32 airTime, s32 gravity, s32 damping, s32 *extra)
{
    s32 dist;
    s32 discriminant;
    s32 flightTime;
    s32 halfFtSq;
    s32 radicand;
    s32 scaledRoot;
    s32 steps;
    s32 dampSum;
    s32 stepsLeft;
    s32 i;
    s32 term;
    s32 triSteps;
    s32 accel;

    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(targetX * targetX + targetY * targetY);
    discriminant = (airTime * (airTime / 2)) / 2 - (airTime * (startH / 2)) / 2;
    flightTime = airTime + MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(discriminant) * 2;
    halfFtSq = (flightTime * (flightTime / 2)) / 2;
    radicand = halfFtSq + (dist * (dist / 4)) / 4;
    scaledRoot = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(radicand) * 4;
    *outVh = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((gravity * flightTime) << 1) + (scaledRoot >> 1), scaledRoot);
    steps = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(scaledRoot + gravity / 2, gravity);

    dampSum = 0;
    stepsLeft = steps;
    do
    {
        term = 0x4000;
        for (i = 0; i < stepsLeft; i++)
            term = (term * damping) / 0x100;
        dampSum += term;
        stepsLeft--;
    } while (stepsLeft != 0);

    *outVx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((targetX << 14) + dampSum / 2, dampSum);
    *outVy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((targetY << 14) + dampSum / 2, dampSum);

    triSteps = steps * (steps + 1);
    accel = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(2 * (startH - (s16)*outVh * steps) + triSteps / 2, triSteps);
    if (extra != NULL)
    {
        *extra = distance_step((s16)*outVh, accel, startH);
    }
    return accel;
}

s32 unknown_code_08085f6c(u16 *outDx, u16 *outDy, u16 *outDh, s32 dX, s32 dY, s32 dH, s32 peak, s32 speed, s32 damp, s32 *outLandFrame)
{
    s32 dist;
    s32 riseSq;
    s32 apex;
    s32 apexSq;
    s32 pathSq;
    s32 pathX4;
    s32 frames;
    s32 travel;
    s32 left;
    s32 i;
    s32 decay;
    s32 frameProduct;
    s32 gravity;

    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dX * dX + dY * dY);
    if (dH > 0)
        peak += dH;
    peak = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(peak * ((peak * (peak / 0x100)) / 0x100));
    peak = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(peak << 14);
    riseSq = (peak * (peak / 2)) / 2 - (peak * (dH / 2)) / 2;
    apex = peak + MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(riseSq) * 2;
    apexSq = (apex * (apex / 2)) / 2;
    pathSq = apexSq + (dist * (dist / 4)) / 4;
    pathX4 = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(pathSq) * 4;
    *outDh = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((speed * apex) << 1) + (pathX4 >> 1), pathX4);
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(pathX4 + speed / 2, speed);

    travel = 0;
    left = frames;
    do
    {
        decay = 0x4000;
        for (i = 0; i < left; i++)
            decay = (decay * damp) / 0x100;
        travel += decay;
        left--;
    } while (left != 0);

    *outDx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dX << 14) + travel / 2, travel);
    *outDy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dY << 14) + travel / 2, travel);

    frameProduct = frames * (frames + 1);
    gravity = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(2 * (dH - (s16)*outDh * frames) + frameProduct / 2, frameProduct);
    if (outLandFrame != NULL)
    {
        *outLandFrame = distance_step((s16)*outDh, gravity, dH);
    }
    return gravity;
}

s32 distance_step(s32 x, s32 y, s32 z);
/* Plans a jump (like jump_velocity, along one axis): it covers `distance` at `speed` per frame,
   rises over `peak` and lands `height` above the start. Returns the gravity per frame, with the
   starting vertical speed in *outVelH and the frame it reaches `height` again (distance_step)
   in *outLandFrame. */
s32 sub_080861A4(s32 *outLandFrame, s32 *outVelH, s32 distance, s32 height, s32 peak, s32 speed)
{
    s32 rise;
    s32 path;
    s32 frames;
    s32 gravity;
    s32 frameProduct;
    s32 apex;

    rise = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)((peak * (peak / 2)) / 2 - (peak * (height / 2)) / 2);
    apex = peak + rise * 2;
    path = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)((apex * (apex / 2)) / 2 + (distance * (distance / 4)) / 4);
    *outVelH = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * apex * 0x10 + path / 2, path) << 3;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(path * 4 + speed / 2, speed);
    frameProduct = frames * (frames + 1);
    gravity = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((height << 8) - *outVelH * frames) * 2 + frameProduct / 2, frameProduct);
    *outLandFrame = distance_step(*outVelH, gravity, height);
    return gravity;
}

struct MotionObj
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x79 - 0x1C];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 motionProgress; /* how much of index one frame of motion_step covers */
    s32 index;          /* motion left to the target: 0 = arrived */
    s32 tgtX;           /* where the motion ends */
    s32 tgtY;
    s32 tgtH;
};

/* One frame of a straight-line motion: moves x, y and h the fraction step / index of the way to the
   target (step = motionProgress, at most what's left) and takes step off index. Returns 1 once the
   target is reached, else 0. */
u32 motion_step(struct MotionObj *m)
{
    s32 left = m->index;
    s32 dx = m->tgtX - m->x;
    s32 dy = m->tgtY - m->y;
    s32 dh = m->tgtH - m->h;
    s32 step = m->motionProgress;

    if (left < step)
    {
        step = left;
    }
    if (dx != 0)
    {
        m->x += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * step, left);
    }
    if (dy != 0)
    {
        m->y += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * step, left);
    }
    if (dh != 0)
    {
        m->h += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dh * step, left);
    }
    m->index -= step;
    if (m->index != 0)
    {
        return 0;
    }
    return 1;
}

/* Starts a straight-line move of the motion object to its target. An offset target (flag 0x20 clear) is
   made absolute by adding the current position. With no preset duration (motionStart 0), the frame count
   is worked out from the distance and motionSpeed. Resets the speed and start, and the progress to 0x100. */
void start_motion(struct MotionObj *m)
{
    s32 index = m->motionStart << 8;
    s32 tx = m->tgtX;
    s32 ty = m->tgtY;
    s32 th = m->tgtH;

    if (!(m->flags & 0x20))
    {
        tx += m->x;
        ty += m->y;
        th += m->h;
    }
    m->tgtX = tx;
    m->tgtY = ty;
    m->tgtH = th;
    if (index == 0)
    {
        s32 len;

        /* quarter of the per-axis distance, then its length */
        tx = (tx - m->x) / 4;
        ty = (ty - m->y) / 4;
        th = (th - m->h) / 4;
        len = ((s32 (*)(s32))gMathRoutines)(tx * tx + ty * ty + th * th);
        index = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(len << 6, m->motionSpeed / 16);
    }
    m->index = index;
    *(s8 *)&m->flags &= ~0x20;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->motionProgress = 0x100;
}

static inline s32 move_obj_height(struct MoveObj *o, s32 tm)
{
    s32 h;

    if (o->phase != 0)
    {
        s32 inv = 0x4000 - tm;
        s32 u = o->unk98;
        s32 bh = o->baseH;

        if (u < 0)
        {
            s32 a = (o->phase * (0x4000 - inv)) / 0x4000 - u;
            s32 b = o->phase - u;

            h = bh - (u * u) / 0x100 - (b * b) / 0x100 + (a * a) / 0x100;
        }
        else
        {
            s32 x = (o->phase * inv) / 0x4000 - u;

            h = bh - (x * x) / 0x100;
        }
    }
    else
    {
        h = o->baseH - ((s16)o->velH * tm) / 0x1000;
    }
    return h;
}

// Steps an object's glide onto its base point: timer counts down by rate (from 0x4000), and the
// position is base - vel * timer / 0x1000, the height on an arc if phase is set (move_obj_height).
// Returns 1 once the timer runs out and the object sits on the base point, 0 while still moving.
u32 unknown_code_0808645c(u8 *obj)
{
    struct MoveObj *mover = (struct MoveObj *)obj;
    s32 remaining;

    mover->timer = mover->timer - mover->rate;
    if ((s16)mover->timer > 0)
    {
        remaining = (s16)mover->timer;
        mover->posX = mover->baseX - ((s16)mover->velX * remaining) / 0x1000;
        mover->posY = mover->baseY - ((s16)mover->velY * remaining) / 0x1000;
        mover->posH = move_obj_height(mover, remaining);
        return 0;
    }
    mover->posX = mover->baseX;
    mover->posY = mover->baseY;
    mover->posH = move_obj_height(mover, 0);
    mover->timer = 0;
    return 1;
}
