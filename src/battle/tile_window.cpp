/* The battle's text layer (class TileWindow): two tile maps with slots for texts, numbers and window
 * frames. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/tile_window.h"
#include "gfx/archive.h"
#include "gfx/tile_heap.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/tile_window.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"

static u32 gTileWindowSavedDispcnt;
static u32 sUnused; /* nothing uses it */

/* ==========================================================================
 * Tile windows: setup and display
 * ========================================================================== */

/* Constructor of a tile window: an empty tile map in RAM, and no slot in use. */
TileWindow::TileWindow()
{
    SpanNode *spans;

    tilemap = heap_alloc_block(1, TILE_WINDOW_MAP_SIZE, "yScr");
    gMemFill(0, tilemap, TILE_WINDOW_MAP_SIZE);
    gMemFill(0, this, sizeof slots);
    dirtySpans = NULL;
    spans = freeSpans = spanPool;

    for (s32 i = TILE_WINDOW_SPAN_COUNT - 2; i >= 0; i--)
        spanPool[i].next = &spanPool[i + 1];

    spans[TILE_WINDOW_SPAN_COUNT - 1].next = NULL;
    usedNodes = NULL;
    freeNodes = nodePool;
    for (s32 i = TILE_WINDOW_NODE_COUNT - 2; i >= 0; i--)
        nodePool[i].next = &nodePool[i + 1];

    nodePool[TILE_WINDOW_NODE_COUNT - 1].next = NULL;
}

/* Clears the VRAM of the text layer and loads the tiles and palettes of the window frames. */
void TileWindow::load_frames()
{
    gMemFill(0, BG_TILES(1, 0), 1152 * TILE_SIZE_4BPP);
    gMemFill(0, BG_MAP(30), 2 * BG_MAP_SIZE);
    queue_tile_upload(2, ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_RESULT_TILES]),
                      BG_TILES(2, 0), 22 * TILE_SIZE_4BPP, NULL, 0);
    MEM_COPY(
        ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_RESULT_PALETTES + (gSys.gbPlayer != 0)]),
        BG_PALETTE(8), 6 * PALETTE_SIZE);
    gSys.bgPalDirty |= 0x3F00; /* BG palette banks 8-13 */
}

/* Destructor of a tile window: the display is as before TileWindow::show. */
TileWindow::~TileWindow()
{
    REG_BUF_DISPCNT = gTileWindowSavedDispcnt;
    heap_free(tilemap);
}

/* Sets the display up for the window: all layers on, half transparent, with the text on BG2 and BG3. */
void TileWindow::show()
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

    dma_fill_or_queue(0, BG_TILES(2, 0), 640 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
    dma_fill_or_queue(0, BG_MAP(31), BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Frees the tiles TileWindow::slot_release has put aside. */
void TileWindow::free_blocks()
{
    for (s32 i = 0; i < TILE_WINDOW_SLOT_COUNT; i++)
    {
        TileSlot *slot = &slots[i];

        slot->allocated = 0;

        if (slot->spare != NULL)
        {
            tileHeaps[slot->map]->release(slot->spare);
            slot->spare = NULL;
        }
    }
}

/* Copies the cells that have changed to VRAM. */
void TileWindow::flush()
{
    SpanNode *span;

    while ((span = dirtySpans) != NULL)
    {
        u16 *map;

        if (span->start < TILE_WINDOW_MAP_CELLS)
            map = BG_MAP(30);
        else
            map = (u16 *)BG_MAP(31) - TILE_WINDOW_MAP_CELLS;

        cpu_set(tilemap + span->start, map + span->start, span->len & 0x1FFFFF);
        dirtySpans = span->next;
        span->next = freeSpans;
        freeSpans = span;
    }
}

/* ==========================================================================
 * Slots: rectangles of the tile maps
 * ========================================================================== */

/* Gives a slot its rectangle on tile map 0 or 1. It has no tiles until TileWindow::slot_alloc. */
void TileWindow::slot_set(u8 idx, u32 tilemap, u32 column, u32 row, u32 width, u32 height)
{
    TileSlot *slot = &slots[idx];

    if (slot->width != 0)
        slot_release(idx);

    slot->map = tilemap;
    slot->allocated = 0;
    slot->tiles = width * height;
    slot->column = column;
    slot->row = row;
    slot->width = width;
    slot->height = height;

    slot->pos = slot->map * TILE_WINDOW_MAP_CELLS + row * TILE_WINDOW_MAP_WIDTH + column;
    slot->len = (height - 1) * 32 + width;
    slot->block = NULL;
}

/* Takes a slot off the screen. Its first tiles are only put aside (spare) until TileWindow::free_blocks,
 * as they are still on the screen for this frame. */
void TileWindow::slot_release(u8 idx)
{
    TileSlot *slot = &slots[idx];

    if (slot->width != 0)
    {
        /* if a block is already set aside, this one is freed now */
        if (slot->spare != NULL)
        {
            if (slot->block == NULL)
                return;

            tileHeaps[slot->map]->release(slot->block);
        }
        else
        {
            slot->spare = slot->block;
        }

        /* the slot has no tiles any more */
        slot->block = NULL;
        s32 rows = slot->height;
        u16 *row = tilemap + slot->pos;

        while (--rows >= 0)
        {
            s32 col = slot->width;

            while (--col >= 0)
                row[col] = 0;

            row += TILE_WINDOW_MAP_WIDTH;
        }

        /* the cleared cells go to VRAM with the next copy */
        mark_changed(slot->pos, slot->len);
    }
}

/* Marks cells of the tile maps for the next copy to VRAM. Spans of cells that touch become one. */
void TileWindow::mark_changed(s32 start, s32 len)
{
    s32 end = start + len;
    SpanNode *prev = NULL;
    SpanNode *node;

    /* the spans are kept in order; a span that touches is grown instead */
    for (node = dirtySpans; node != NULL; node = node->next)
    {
        if (end < node->start)
            break;

        if (node->start + node->len < start)
        {
            prev = node;
            continue;
        }

        /* the new part starts before this span: the span grows to the front */
        if (start < node->start)
        {
            node->len += node->start - start;
            node->start = start;
        }

        if (node->start + node->len < end)
            node->len = end - node->start;

        return;
    }

    /* nothing touches: a free span is taken and put in the list */
    SpanNode *span = freeSpans;
    freeSpans = span->next;

    if (prev != NULL)
        prev->next = span;
    else
        dirtySpans = span;

    span->next = node;
    span->start = start;
    span->len = len;
}

/* Gives a slot tiles of its own, all empty, and shows them in its rectangle with the palette. Nothing
 * happens when it has some already. */
void TileWindow::slot_alloc(u8 idx, u8 palette)
{
    TileSlot *slot = &slots[idx];

    if (!slot->allocated)
    {
        slot->allocated = 1;
        u32 sel = slot->map;
        u32 size = slot->tiles;
        if (slot->spare == NULL)
            slot->spare = slot->block;

        /* the slot gets a block from the heap of its map */
        TileHeap *list = tileHeaps[sel];
        u32 bytes = size << 5;
        slot->block = list->alloc(bytes);
        u16 tile = ((u32)slot->block - (VRAM + BG_CHAR_SIZE)) / 32;
        gMemFill(0, slot->block, bytes);
        u32 width = slot->width;

        s32 rows = slot->height;
        u16 *cell = tilemap + slot->pos;
        u32 attr = ((palette & 0xF) << 12) | tile;

        /* each row of the slot's cells gets the next tiles, left to right */
        while (--rows >= 0)
        {
            if (width != 0)
            {
                u16 *p = cell;
                u32 left = width;

                do
                {
                    *p++ = attr++;
                } while (--left != 0);
            }

            cell += 32;
        }

        /* the new cells go to VRAM with the next copy */
        mark_changed(slot->pos, slot->len);
    }
}

/* ==========================================================================
 * Window frames drawn around a slot
 * ========================================================================== */

/* Draws the frame (kind: enum WindowFrame) of a window around the rectangle of slot rect_index, on tile map
 * 1. */
void TileWindow::slot_draw_frame(u8 slot, u8 rect_index, u32 kind)
{
    s32 x, y;
    s32 w, h;
    s32 mid_rows;
    s32 col;
    u32 palette;
    TileSlot *rect = &slots[rect_index];

    /* the frame's size depends on its kind */
    switch (kind)
    {
    case WINDOW_FRAME_OPEN_RIGHT:
        x = rect->column;
        y = rect->row;
        w = rect->width;
        h = rect->height;
        break;

    case WINDOW_FRAME_OPEN_LEFT:
        x = rect->column;
        y = rect->row;
        w = rect->width - 1;
        h = rect->height;
        break;

    case WINDOW_FRAME_WHOLE:
    case WINDOW_FRAME_WHOLE_TOO:
        x = rect->column - 1;
        y = rect->row - 1;
        w = rect->width + 2;
        h = rect->height;
        break;

    case WINDOW_FRAME_PANEL:
        x = rect->column;
        y = rect->row;
        w = rect->width;
        h = rect->height + 1;
        break;

    default:
        break;
    }

    /* the slot takes the frame's rectangle on tile map 1 */
    slot_set(slot, 1, x, y, w, h);
    u16 first_cell = y * 32 + 20 * TILE_WINDOW_MAP_WIDTH + x;
    u16 *cell = tilemap + first_cell;
    mark_changed(first_cell, (h - 1) * 32 + w);

    /* the frame tiles are set row by row, for each kind */
    switch (kind)
    {
    case WINDOW_FRAME_OPEN_RIGHT:
        /* the frame uses palette 8 */
        palette = 8;
        cell[0] = TILEMAP_PALETTE(palette) | 1;
        for (col = 1; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 2;

        h -= 2;
        while (--h >= 0)
        {
            cell += 32;
            cell[0] = TILEMAP_PALETTE(palette) | 3;
            for (col = 1; col < w; col++)
                cell[col] = TILEMAP_PALETTE(palette) | 4;
        }

        cell += 32;
        cell[0] = TILEMAP_PALETTE(palette) | 5;
        for (col = 1; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 6;

        break;

    case WINDOW_FRAME_OPEN_LEFT:
        palette = 8;
        w--;
        col = 0;
        for (; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 2;

        /* the end tile of the row is mirrored */
        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 1;

        h -= 2;
        while (--h >= 0)
        {
            cell += 32;
            for (col = 0; col < w; col++)
                cell[col] = TILEMAP_PALETTE(palette) | 4;

            cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 3;
        }

        cell += 32;
        for (col = 0; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 6;

        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 5;
        break;

    case WINDOW_FRAME_WHOLE:
    case WINDOW_FRAME_WHOLE_TOO:
        palette = 8;
        cell[0] = TILEMAP_PALETTE(palette) | 0x12;
        cell[1] = TILEMAP_PALETTE(palette) | 0xD;
        w -= 2;
        col = 2;
        mid_rows = h - 4;

        /* the top edge is filled with one tile between the corners */
        for (; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 0xE;

        /* the right corners are mirrored tiles */
        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 0xD;
        col++;
        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 0x12;

        w++;
        cell += 32;
        cell[0] = TILEMAP_PALETTE(palette) | 0x13;
        for (col = 1; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 4;

        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 0x13;

        /* the sides: one row of tiles per row of the window */
        h = mid_rows;
        while (--h >= 0)
        {
            cell += 32;
            cell[0] = TILEMAP_PALETTE(palette) | 0xF;
            for (col = 1; col < w; col++)
                cell[col] = TILEMAP_PALETTE(palette) | 4;

            cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 0xF;
        }

        /* the bottom edge and its corners */
        cell += 32;
        cell[0] = TILEMAP_PALETTE(palette) | 0x14;
        for (col = 1; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 4;

        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 0x14;
        cell += 32;
        cell[0] = TILEMAP_PALETTE(palette) | 0x15;
        cell[1] = TILEMAP_PALETTE(palette) | 0x10;
        w--;
        for (col = 2; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 0x11;

        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 0x10;
        col++;
        cell[col] = TILEMAP_PALETTE(palette) | TILEMAP_HFLIP | 0x15;
        break;

    case WINDOW_FRAME_PANEL:
        palette = 8;

        /* a panel: a top row, the sides, and a bottom row */
        cell[0] = TILEMAP_PALETTE(palette) | 7;
        for (col = 1; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 8;

        h -= 2;
        while (--h >= 0)
        {
            cell += 32;
            cell[0] = TILEMAP_PALETTE(palette) | 9;
            for (col = 1; col < w; col++)
                cell[col] = TILEMAP_PALETTE(palette) | 0xA;
        }

        /* the bottom row of the panel */
        cell += 32;
        cell[0] = TILEMAP_PALETTE(palette) | 0xB;
        for (col = 1; col < w; col++)
            cell[col] = TILEMAP_PALETTE(palette) | 0xC;

        break;

    default:
        break;
    }
}

/* ==========================================================================
 * Text and numbers drawn into a slot
 * ========================================================================== */

/* Draws a text into a slot at pixel (x, y). The high nibble of color is the palette of the slot. */
void TileWindow::slot_draw_text(u8 slotIdx, u32 x, u32 y, u8 *text, u8 color)
{
    if (text != NULL)
    {
        TileSlot *slot = &slots[slotIdx];

        slot_alloc(slotIdx, color >> 4);
        draw_text(slot->block, slot->width, x, y, text, color);
    }
}

/* Draws a number into a slot at pixel (x, y); see draw_text_number for align. The high nibble of palette
 * is the palette of the slot. */
void TileWindow::slot_draw_number(u8 idx, u32 x, u32 y, u32 value, u8 palette, u32 align)
{
    TileSlot *slot = &slots[idx];

    slot_alloc(idx, palette >> 4);
    draw_text_number(slot->block, slot->width, x, y, value, palette, align, NULL);
}

/* Fills a slot with one colour. The high nibble of colors is the palette, the low one the colour. */
void TileWindow::slot_fill(u8 idx, u32 colors)
{
    TileSlot *slot = &slots[idx];

    slot_alloc(idx, colors >> 4);
    u32 nibble = colors & 0xF;
    u32 pattern = nibble * 17;
    pattern += pattern << 8;
    pattern += pattern << 16;
    gMemFill(pattern, slot->block, slot->tiles << 5);
}

/* Fills a slot with tiles. */
void TileWindow::slot_set_tiles(u8 slotIdx, u8 *src, u8 palette)
{
    TileSlot *slot = &slots[slotIdx];

    slot_alloc(slotIdx, palette);
    MEM_COPY(src, slot->block, slot->tiles << 5);
}

/* Copies tiles into a slot, from its tile firstTile on, at the next VBlank. */
void TileWindow::slot_queue_tiles(u8 idx, void *tiles, u32 firstTile, u32 tileCount)
{
    TileSlot *slot = &slots[idx];
    u32 byteOffset = firstTile << 5;

    dma_copy_or_queue(tiles, slot->block + byteOffset, tileCount << 5, 32, DMA_NEXT_VBLANK);
}

/* ==========================================================================
 * Copying and clearing cells of a tile map
 * ========================================================================== */

/* Copies the first rows of tile map `map` from src and adds `value` to each cell; without src all of them
 * become `value`. */
void TileWindow::fill_rows(u32 map, u16 *src, u32 rows, u32 value)
{
    u16 *dst = tilemap + map * TILE_WINDOW_MAP_CELLS;

    if (src != NULL)
    {
        MEM_COPY(src, dst, rows * TILE_WINDOW_MAP_WIDTH * sizeof(u16));
    }
    else
    {
        gMemFill((value << 16) | value, dst, rows * TILE_WINDOW_MAP_WIDTH * sizeof(u16));
    }

    mark_changed(map * TILE_WINDOW_MAP_CELLS, rows * TILE_WINDOW_MAP_WIDTH);

    if (value != 0 && src != NULL)
    {
        s32 cells = rows * TILE_WINDOW_MAP_WIDTH;

        for (s32 i = 0; i < cells; i++)
            dst[i] += value;
    }
}

/* Copies a rectangle of cells to (x, y) of tile map `map` and adds `add` to each of them, for example a
 * palette. The rows of src are as long as those of the tile map. */
void TileWindow::copy_rect(u32 map, u32 x, u32 y, s32 w, s32 h, u16 *src, u32 add)
{
    if (src != NULL)
    {
        u16 start = map * TILE_WINDOW_MAP_CELLS + y * TILE_WINDOW_MAP_WIDTH + x;
        u16 *row = tilemap + start;

        mark_changed(start, (h - 1) * 32 + w);

        while (--h >= 0)
        {
            s32 i = w;

            while (--i >= 0)
                row[i] = src[i] + add;

            row += TILE_WINDOW_MAP_WIDTH;
            src += TILE_WINDOW_MAP_WIDTH;
        }
    }
}

/* Clears a rectangle of tile map `map`. */
void TileWindow::clear_rect(u32 map, u32 x, u32 y, s32 width, s32 height)
{
    u16 start = map * TILE_WINDOW_MAP_CELLS + y * TILE_WINDOW_MAP_WIDTH + x;
    u16 *dst = tilemap + start;

    mark_changed(start, (height - 1) * 32 + width);

    while (--height >= 0)
    {
        s32 j = width;

        while (--j >= 0)
            dst[j] = 0;

        dst += TILE_WINDOW_MAP_WIDTH;
    }
}

/* Returns the tiles of a slot. */
void *TileWindow::slot_tiles(u8 idx)
{
    return slots[idx].block;
}
