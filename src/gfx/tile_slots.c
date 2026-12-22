/* The battle's text layer (struct TileWindow): two tile maps with slots for texts, numbers and window frames. */

#include "global.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "struct/tile_window.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/model_parts.h"
#include "gfx/tile_slots.h"
#include "text/text_window.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "globals.h"

extern const u8 gHeapTagTileWindowMap[];
extern u32 gTileWindowSavedDispcnt;

/* Constructor of a tile window: an empty tile map in RAM, and no slot in use. */
struct TileWindow *tile_window_init(struct TileWindow *win)
{
    s32 i;
    u16 *tilemap;
    struct SpanNode *spans;

    tilemap = heap_alloc_block(1, TILE_WINDOW_MAP_SIZE, gHeapTagTileWindowMap);
    win->tilemap = tilemap;
    MEM_FILL(0, tilemap, TILE_WINDOW_MAP_SIZE);
    MEM_FILL(0, win, sizeof win->slots);
    win->dirtySpans = NULL;
    spans = win->freeSpans = win->spanPool;
    for (i = TILE_WINDOW_SPAN_COUNT - 2; i >= 0; i--)
        win->spanPool[i].next = &win->spanPool[i + 1];
    spans[TILE_WINDOW_SPAN_COUNT - 1].next = NULL;
    win->unk27C = NULL;
    win->freeNodes = win->nodePool;
    for (i = TILE_WINDOW_NODE_COUNT - 2; i >= 0; i--)
        win->nodePool[i].next = &win->nodePool[i + 1];
    win->nodePool[TILE_WINDOW_NODE_COUNT - 1].next = NULL;
    return win;
}

/* Clears the VRAM of the text layer and loads the tiles and palettes of the window frames. */
void tile_window_load_frames(struct TileWindow *win)
{
    MEM_FILL(0, (u8 *)0x06004000, 0x9000);
    MEM_FILL(0, (u8 *)0x0600F000, 0x1000);
    queue_tile_upload(2, battle_picture(gBattlePictureIds[0]), (u8 *)0x06008000, 0x2C0, NULL, 0);
    MEM_COPY(battle_picture_palette(9), BG_PALETTE(8), 0xC0);
    gSys.bgPalDirty |= 0x3F00; /* BG palette banks 8-13 */
}

/* Gives a slot its rectangle on tile map 0 or 1. It has no tiles until tile_slot_alloc. */
void tile_slot_set(struct TileWindow *win, u8 idx, u32 tilemap, u32 column, u32 row, u32 width, u32 height)
{
    struct TileSlot *slot = &win->slots[idx];

    if (slot->width != 0)
    {
        tile_slot_release(win, idx);
    }
    slot->map = tilemap & 1;
    slot->allocated = 0;
    slot->tiles = width * height;
    slot->column = column;
    slot->row = row;
    slot->width = width;
    slot->height = height;
    slot->pos = slot->map * TILE_WINDOW_MAP_CELLS + row * TILE_WINDOW_MAP_WIDTH + column;
    slot->len = ((height - 1) << 5) + width;
    slot->block = NULL;
}

/* Marks cells of the tile maps for the next copy to VRAM. Spans of cells that touch become one. */
void tile_window_mark_changed(struct TileWindow *win, s32 start, s32 len)
{
    s32 end = start + len;
    struct SpanNode *prev = NULL;
    struct SpanNode *node = win->dirtySpans;
    struct SpanNode *span;

    if (node != NULL && end >= node->start)
    {
        do
        {
            if (node->start + node->len >= start)
            {
                goto merge;
            }
            prev = node;
            node = node->next;
            if (node == NULL)
            {
                break;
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
    }
alloc:
    span = win->freeSpans;
    win->freeSpans = span->next;
    if (prev != NULL)
    {
        prev->next = span;
    }
    else
    {
        win->dirtySpans = span;
    }
    span->next = node;
    span->start = start;
    span->len = len;
}

/* Gives a slot tiles of its own, all empty, and shows them in its rectangle with the palette. Nothing
 * happens when it has some already. */
void tile_slot_alloc(struct TileWindow *win, u8 idx, u8 palette)
{
    struct TileSlot *slot = &win->slots[idx];
    struct TileHeap *list;
    u32 sel;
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

    if (!slot->allocated)
    {
        slot->allocated = 1;
        sel = slot->map;
        size = slot->tiles;
        if (slot->spare == NULL)
        {
            slot->spare = slot->block;
        }
        list = win->tileHeaps[sel];
        bytes = size << 5;
        block = tile_heap_alloc(list, bytes);
        slot->block = (u8 *)block;
        tile = ((block - 0x06004000) << 11) >> 16;
        MEM_FILL(0, (u8 *)block, bytes);
        width = slot->width;
        rows = slot->height;
        cell = win->tilemap + slot->pos;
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
        tile_window_mark_changed(win, slot->pos, slot->len);
    }
}

/* Draws the frame of a window around the rectangle of slot rect_index, on tile map 1. Kind 0 has no right
 * edge and kind 1 no left edge, as they reach the edge of the screen; 2 and 3 are whole frames, one tile
 * larger than the rectangle, and 4 is a panel at the bottom. */
void tile_slot_draw_frame(struct TileWindow *win, u8 slot, u8 rect_index, u32 kind)
{
    struct TileSlot *rect;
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

    rect = &win->slots[rect_index];
    switch (kind)
    {
    case 0:
        x = rect->column;
        y = rect->row;
        w = rect->width;
        h = rect->height;
        break;
    case 1:
        x = rect->column;
        y = rect->row;
        w = rect->width - 1;
        h = rect->height;
        break;
    case 2:
    case 3:
        x = rect->column - 1;
        y = rect->row - 1;
        w = rect->width + 2;
        h = rect->height;
        break;
    case 4:
        x = rect->column;
        y = rect->row;
        w = rect->width;
        h = rect->height + 1;
        break;
    default:
        break;
    }

    tile_slot_set(win, slot, 1, x, y, w, h);
    first_cell = (y << 5) + 0x280 + x;
    cell = win->tilemap + first_cell;
    tile_window_mark_changed(win, first_cell, ((h - 1) << 5) + w);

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

/* Returns the tiles of a slot. */
void *tile_slot_tiles(struct TileWindow *win, u8 idx)
{
    return win->slots[idx].block;
}

/* Clears a rectangle of tile map `map`. */
void tile_window_clear_rect(struct TileWindow *win, u32 map, u32 x, u32 y, s32 width, s32 height)
{
    u16 start = map * TILE_WINDOW_MAP_CELLS + y * TILE_WINDOW_MAP_WIDTH + x;
    u16 *dst = win->tilemap + start;
    s32 j;

    tile_window_mark_changed(win, start, ((height - 1) << 5) + width);
    while (--height >= 0)
    {
        j = width;
        while (--j >= 0)
            dst[j] = 0;
        dst += TILE_WINDOW_MAP_WIDTH;
    }
}

/* Copies a rectangle of cells to (x, y) of tile map `map` and adds `add` to each of them, for example a
 * palette. The rows of src are as long as those of the tile map. */
void tile_window_copy_rect(struct TileWindow *win, u32 map, u32 x, u32 y, s32 w, s32 h, u16 *src, u32 add)
{
    if (src != NULL)
    {
        u16 start = map * TILE_WINDOW_MAP_CELLS + y * TILE_WINDOW_MAP_WIDTH + x;
        u16 *row = win->tilemap + start;
        s32 i;

        tile_window_mark_changed(win, start, ((h - 1) << 5) + w);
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

/* Copies the first rows of tile map `map` from src and adds `value` to each cell; without src all of them
 * become `value`. */
void tile_window_fill_rows(struct TileWindow *win, u32 map, u16 *src, u32 rows, u32 value)
{
    u16 *dst;
    s32 cells;
    s32 i;
    u16 *cell;

    dst = (u16 *)((u8 *)win->tilemap + map * TILE_WINDOW_MAP_CELLS * 2);
    if (src != NULL)
    {
        MEM_COPY(src, dst, rows << 6);
    }
    else
    {
        MEM_FILL((value << 16) | value, dst, rows << 6);
    }
    tile_window_mark_changed(win, map * TILE_WINDOW_MAP_CELLS, rows << 5);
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

/* Copies tiles into a slot, from its tile firstTile on, at the next VBlank. */
void tile_slot_queue_tiles(struct TileWindow *win, u8 idx, void *tiles, u32 firstTile, u32 tileCount)
{
    struct TileSlot *slot = &win->slots[idx];
    u32 byteOffset = firstTile << 5;

    dma_copy_or_queue(tiles, slot->block + byteOffset, tileCount << 5, 0x20, 0);
}

/* Fills a slot with tiles. */
void tile_slot_set_tiles(struct TileWindow *win, u8 slotIdx, u8 *src, u8 palette)
{
    struct TileSlot *slot = &win->slots[slotIdx];

    tile_slot_alloc(win, slotIdx, palette);
    MEM_COPY(src, slot->block, slot->tiles << 5);
}

/* Fills a slot with one colour. The high nibble of colors is the palette, the low one the colour. */
void tile_slot_fill(struct TileWindow *win, u8 idx, u32 colors)
{
    struct TileSlot *slot = &win->slots[idx];
    u32 nibble;
    u32 pattern;

    tile_slot_alloc(win, idx, colors >> 4);
    nibble = colors & 0xF;
    pattern = nibble * 17;
    pattern += pattern << 8;
    pattern += pattern << 16;
    MEM_FILL(pattern, slot->block, slot->tiles << 5);
}

/* Draws a number into a slot at pixel (x, y); see draw_text_number for align. The high nibble of palette
 * is the palette of the slot. */
void tile_slot_draw_number(struct TileWindow *win, u8 idx, u32 x, u32 y, u32 value, u8 palette, u32 align)
{
    struct TileSlot *slot = &win->slots[idx];

    tile_slot_alloc(win, idx, palette >> 4);
    draw_text_number(slot->block, slot->width, x, y, value, palette, align, NULL);
}

/* Draws a text into a slot at pixel (x, y). The high nibble of color is the palette of the slot. */
void tile_slot_draw_text(struct TileWindow *win, u8 slotIdx, u32 x, u32 y, u8 *text, u8 color)
{
    struct TileSlot *slot;

    if (text != NULL)
    {
        slot = &win->slots[slotIdx];
        tile_slot_alloc(win, slotIdx, color >> 4);
        draw_text(slot->block, slot->width, x, y, text, color);
    }
}

/* Takes a slot off the screen. Its first tiles are only put aside (spare) until tile_window_free_blocks,
 * as they are still on the screen for this frame. */
void tile_slot_release(struct TileWindow *win, u8 idx)
{
    struct TileSlot *slot = &win->slots[idx];
    u8 *block;
    u16 *row;
    s32 rows;
    s32 col;

    if (slot->width != 0)
    {
        if (slot->spare != NULL)
        {
            block = slot->block;
            if (block == NULL)
            {
                return;
            }
            tile_heap_free(win->tileHeaps[slot->map], (u32)block);
        }
        else
        {
            slot->spare = slot->block;
        }
        slot->block = NULL;
        rows = slot->height;
        row = win->tilemap + slot->pos;
        while (--rows >= 0)
        {
            col = slot->width;
            while (--col >= 0)
                row[col] = 0;
            row += TILE_WINDOW_MAP_WIDTH;
        }
        tile_window_mark_changed(win, slot->pos, slot->len);
    }
}

/* Copies the cells that have changed to VRAM. */
void tile_window_flush(struct TileWindow *win)
{
    struct SpanNode *span;
    u32 mapVram;

    while ((span = win->dirtySpans) != NULL)
    {
        if (span->start <= TILE_WINDOW_MAP_CELLS - 1)
        {
            mapVram = 0x0600F000;
        }
        else
        {
            mapVram = 0x0600F300;
        }
        cpu_set((u8 *)win->tilemap + span->start * 2, (void *)(mapVram + span->start * 2),
                span->len & 0x1FFFFF);
        win->dirtySpans = span->next;
        span->next = win->freeSpans;
        win->freeSpans = span;
    }
}

/* Frees the tiles tile_slot_release has put aside. */
void tile_window_free_blocks(struct TileWindow *win)
{
    struct TileSlot *slot;
    s32 i;

    for (i = 0; i < TILE_WINDOW_SLOT_COUNT; i++)
    {
        slot = &win->slots[i];
        slot->allocated = 0;
        if (slot->spare != NULL)
        {
            tile_heap_free(win->tileHeaps[slot->map], (u32)slot->spare);
            slot->spare = NULL;
        }
    }
}

/* Sets the display up for the window: all layers on, half transparent, with the text on BG2 and BG3. */
void tile_window_show(struct TileWindow *win)
{
    gTileWindowSavedDispcnt = REG_BUF_DISPCNT;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON |
                      DISPCNT_OBJ_ON | DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;
    REG_BUF_BLDCNT = BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 | BLDCNT_TGT2_BG2 |
                     BLDCNT_TGT2_OBJ | BLDCNT_TGT2_BD;
    REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 8);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(30);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(31);
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG3HOFS = 0;
    REG_BUF_BG3VOFS = 0;
    REG_BUF_WININ = WIN_ALL_LAYERS | (WIN_ALL_LAYERS << 8);
    REG_BUF_WINOUT = WIN_ALL_LAYERS | (WIN_ALL_LAYERS << 8);
    REG_BUF_WIN0H = WIN_RANGE(0, SCREEN_WIDTH);
    REG_BUF_WIN0V = WIN_RANGE(0, SCREEN_HEIGHT);
    REG_BUF_WIN1H = WIN_RANGE(0, SCREEN_WIDTH);
    REG_BUF_WIN1V = WIN_RANGE(0, SCREEN_HEIGHT);
    dma_fill_or_queue(0, (void *)(VRAM + 0x8000), 0x5000, 0x20, 0);
    dma_fill_or_queue(0, (void *)(VRAM + 0xF800), 0x800, 0x20, 0);
}

/* Destructor of a tile window: the display is as before tile_window_show. */
void tile_window_destroy(struct TileWindow *win, u32 flags)
{
    REG_BUF_DISPCNT = gTileWindowSavedDispcnt;
    heap_free(win->tilemap);
    if (flags & 1)
    {
        heap_delete(win);
    }
}
