/* Window tilemap manager: VRAM tile slots and span lists, tile loading, and display reset and
 * restore. */

#include "global.h"
#include "struct/part_obj.h"
#include "ram_routines.h"
#include "tile_window.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/model_parts.h"
#include "gfx/tile_slots.h"
#include "text/text_window.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern u8 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gUnk_02000180[];
extern const u8 gSpriteObjectTag[];

struct SysBase
{
    u16 unk0;      /* OBJ palette banks to upload, one bit per bank */
    u16 unk2;      /* palette banks to upload: one bit per 32-byte bank (bit 8 = BG bank 8) */
    u8 filler4[0x888 - 4];
    u8 flags888;   /* bits 1-2 set: use the alternate palettes */
};



// Sets up a window tilemap manager: allocates and clears its RAM tilemap, clears the tile
// slots and threads the span and node pools onto their free lists.
struct PartObj *init_sprite_object(struct PartObj *obj)
{
    s32 i;
    u8 *tilemap;
    struct SpanNode *spans;
    struct TileWindow *win = (void *)obj;

    tilemap = heap_alloc_raw(1, TILE_WINDOW_MAP_SIZE, gSpriteObjectTag);
    win->tilemap = (u16 *)tilemap;
    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, tilemap, TILE_WINDOW_MAP_SIZE);
    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, (u8 *)win, sizeof(win->slots));
    win->dirtySpans = 0;
    spans = win->freeSpans = win->spanPool;
    for (i = TILE_WINDOW_SPAN_COUNT - 2; i >= 0; i--)
        win->spanPool[i].next = &win->spanPool[i + 1];
    spans[TILE_WINDOW_SPAN_COUNT - 1].next = 0;
    win->unk27C = 0;
    win->freeNodes = win->nodePool;
    for (i = TILE_WINDOW_NODE_COUNT - 2; i >= 0; i--)
        win->nodePool[i].next = &win->nodePool[i + 1];
    win->nodePool[TILE_WINDOW_NODE_COUNT - 1].next = 0;
    return (struct PartObj *)win;
}

/* Clears BG VRAM (0x06004000-0x0600CFFF and the tilemap at 0x0600F000), queues gMapTable
 * archive entry gGlyphIndexTable[0] (0x2C0 bytes of tiles) to 0x06008000, copies the six
 * palettes of entry [9] (or [10] when the alternate palettes are on) into BG palette banks
 * 8-13 (gUnk_02000180) and marks those banks for upload. */
void load_vram_tiles(void *p)
{
    u32 archiveIndex;
    u32 *entryOfs;
    void (*copy)(u8 *, u8 *, u32);
    u32 indexOfs;
    u32 flags;
    u32 altPalette;

    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, (u8 *)0x06004000, 0x9000);
    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, (u8 *)0x0600F000, 0x1000);
    archiveIndex = *(u16 *)gGlyphIndexTable;
    entryOfs = gMapTable + archiveIndex;
    queue_display_entry(2, (u8 *)gMapTable + *entryOfs, (u8 *)0x06008000, 0x2C0, 0, 0);

    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    flags = ((struct SysBase *)&gSys)->flags888;
    altPalette = 6;
    altPalette &= flags;
    /* byte offset into gGlyphIndexTable: entry 9, or 10 for the alternate palettes */
    indexOfs = 0x12;
    if (altPalette != 0)
        indexOfs = 0x14;
    archiveIndex = *(u16 *)(gGlyphIndexTable + indexOfs);
    entryOfs = gMapTable + archiveIndex;
    copy((u8 *)gMapTable + *entryOfs, gUnk_02000180, 0xC0);
    gSys.bgPalDirty |= 0x3F00; /* BG palette banks 8-13 */
}

#define DISPCNT_SHADOW 0x02000000

extern u32 gSavedDispcnt;
extern u16 gUnk_02000018;

void cpu_set(const void *src, void *dst, u32 ctl);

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
void alloc_tile_slot(u8 *obj, u8 idx, u8 palette)
{
    struct TileSlot *slot = (struct TileSlot *)(obj + idx * 0x14);
    void *list;
    void **head;
    u8 flags;
    u32 sel;
    u32 off;
    u32 size;
    u32 bytes;
    u32 block;
    u32 tile;
    u32 attr;
    u32 width;
    s32 rows;
    u32 left;
    u16 *p;
    u16 *cell;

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
        bytes = size << 5;
        block = free_list_alloc(list, bytes);
        slot->block = (u8 *)block;
        tile = ((block - 0x06004000) << 11) >> 16;
        ((void (*)(u32, u8 *, u32))gMemRoutines)(0, (u8 *)block, bytes);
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
            free_list_move(*(void **)((u8 *)heaps + off), (u32)block);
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
            free_list_move(window->tileHeaps[((struct TileSlotFlags *)slot)->bit6], (u32)slot->spare);
            slot->spare = NULL;
        }
    }
}
/*
 * Saves DISPCNT (for restore_display) and sets the display up in the register buffer: every layer
 * and both windows on, BG2 and BG3 unscrolled, both windows covering the whole screen with every
 * layer shown, an even alpha blend; then clears BG3's tiles (char block 2) and tilemap (screen block 31).
 */
void reset_display(u32 a)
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
