#ifndef GUARD_BATTLE_TILE_WINDOW_H
#define GUARD_BATTLE_TILE_WINDOW_H

#include "global.h"

struct TileWindow;

/* Clears tile `n` of `tiles` (u32 *, 8 words a tile). */
/* The colour of a text or of the ground of a slot, and the palette the slot gets */
#define SLOT_COLOR(palette, color) ((palette) << 4 | (color))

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

struct TileWindow *tile_window_init(struct TileWindow *win);
void tile_window_load_frames(struct TileWindow *win);
void tile_slot_set(struct TileWindow *win, u8 idx, u32 tilemap, u32 column, u32 row, u32 width, u32 height);
void tile_window_mark_changed(struct TileWindow *win, s32 start, s32 len);
void tile_slot_alloc(struct TileWindow *win, u8 idx, u8 palette);

/* The frames of the battle's windows */
enum WindowFrame
{
    WINDOW_FRAME_OPEN_RIGHT, /* up to the right edge of the screen */
    WINDOW_FRAME_OPEN_LEFT,
    WINDOW_FRAME_WHOLE, /* one tile larger than the rectangle */
    WINDOW_FRAME_WHOLE_TOO,
    WINDOW_FRAME_PANEL /* at the bottom of the screen */
};

void tile_slot_draw_frame(struct TileWindow *win, u8 slot, u8 rect_index, u32 kind);
void *tile_slot_tiles(struct TileWindow *win, u8 idx);
void tile_window_clear_rect(struct TileWindow *win, u32 map, u32 x, u32 y, s32 width, s32 height);
void tile_window_copy_rect(struct TileWindow *win, u32 map, u32 x, u32 y, s32 w, s32 h, u16 *src, u32 add);
void tile_window_fill_rows(struct TileWindow *win, u32 map, u16 *src, u32 rows, u32 value);
void tile_slot_queue_tiles(struct TileWindow *win, u8 idx, void *tiles, u32 firstTile, u32 tileCount);

void tile_slot_set_tiles(struct TileWindow *win, u8 slotIdx, u8 *src, u8 palette);
void tile_slot_fill(struct TileWindow *win, u8 idx, u32 colors);
void tile_slot_draw_number(struct TileWindow *win, u8 idx, u32 x, u32 y, u32 value, u8 palette, u32 align);
void tile_slot_draw_text(struct TileWindow *win, u8 slotIdx, u32 x, u32 y, u8 *text, u8 color);

void tile_slot_release(struct TileWindow *win, u8 idx);
void tile_window_flush(struct TileWindow *win);
void tile_window_free_blocks(struct TileWindow *win);
void tile_window_show(struct TileWindow *win);
void tile_window_destroy(struct TileWindow *win, u32 flags);

#endif /* GUARD_BATTLE_TILE_WINDOW_H */
