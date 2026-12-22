#ifndef GUARD_GFX_TILE_SLOTS_H
#define GUARD_GFX_TILE_SLOTS_H

#include "global.h"

struct TileWindow;

/* Window tilemap manager: VRAM tile slots and span lists, tile loading, and display reset and restore. */

/* Clears tile `n` of `tiles` (u32 *, 8 words a tile). */
#define CLEAR_TILE(tiles, n)      \
    {                             \
        (tiles)[(n) * 8 + 0] = 0; \
        (tiles)[(n) * 8 + 1] = 0; \
        (tiles)[(n) * 8 + 2] = 0; \
        (tiles)[(n) * 8 + 3] = 0; \
        (tiles)[(n) * 8 + 4] = 0; \
        (tiles)[(n) * 8 + 5] = 0; \
        (tiles)[(n) * 8 + 6] = 0; \
        (tiles)[(n) * 8 + 7] = 0; \
    }

struct TileWindow *init_sprite_object(struct TileWindow *win);
void load_vram_tiles(struct TileWindow *win);
void set_tile_slot(struct TileWindow *win, u8 idx, u32 tilemap, u32 column, u32 row, u32 width, u32 height);
void insert_span(struct TileWindow *win, s32 start, s32 len);
void alloc_tile_slot(struct TileWindow *win, u8 idx, u8 palette);
void draw_slot_frame(struct TileWindow *win, u8 slot, u8 rect_index, u32 kind);
void *slot_block_ptr(struct TileWindow *win, u8 idx);
void clear_map_rect(struct TileWindow *win, u32 map, u32 x, u32 y, s32 width, s32 height);
void copy_map_rect_add(struct TileWindow *win, u32 map, u32 x, u32 y, s32 w, s32 h, u16 *src, u32 add);
void fill_map_rect(struct TileWindow *win, u32 map, u16 *src, u32 rows, u32 value);
void copy_slot_tiles(struct TileWindow *win, u8 idx, void *tiles, u32 firstTile, u32 tileCount);
void copy_into_slot(struct TileWindow *win, u8 slotIdx, u8 *src, u8 palette);
void fill_slot(struct TileWindow *win, u8 idx, u32 colors);
void draw_slot_number(struct TileWindow *win, u8 idx, u32 x, u32 y, u32 value, u8 palette, u32 align);
void draw_slot_text(struct TileWindow *win, u8 slotIdx, u32 x, u32 y, u8 *text, u8 color);
void release_tile_slot(struct TileWindow *win, u8 idx);
void flush_copy_queue(struct TileWindow *win);
void free_slot_blocks(struct TileWindow *win);
void reset_display(struct TileWindow *win);
void restore_display(struct TileWindow *win, u32 flags);

#endif /* GUARD_GFX_TILE_SLOTS_H */
