#ifndef GUARD_TEXT_TEXT_BOX_TILES_H
#define GUARD_TEXT_TEXT_BOX_TILES_H

#include "global.h"

struct TextBox;
struct TextLayer;
struct TileHeap;

/* Four pixels of each of the box colours, twice */
#define TEXT_FILL_WHITE 0x55555555
#define TEXT_FILL_BLUE 0x88888888

extern void (*gRectFillRoutinePtr)(u32, u32, u32, u32, u32, u32, u32);

u32 text_tile_number(struct TextLayer *layer, u32 addr);
void text_sound_update(struct TextLayer *unused, u32 sound, u32 mode);
void text_box_map_tiles(struct TextLayer *layer, struct TextBox *slot, u16 x, u16 y, u8 width, u8 height);
void text_box_mark_dirty(struct TextLayer *unused, struct TextBox *slot, s16 left, s16 top, s16 right,
                         s16 bottom);
void text_box_fill_blue(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_fill_white_2(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_fill_white(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_clear(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_fill_buffer(struct TextLayer *unused0, u32 tiles, u32 unused2, u32 unused3, u8 cols, u8 rows,
                          u32 pattern);
struct TileHeap *text_layer_heap(struct TextLayer *layer);
u32 text_box_text_size(struct TextLayer *layer, void *data, u32 mode);
u32 lang_text_size(struct TextLayer *unused, u8 **table);
void text_box_unpause(struct TextLayer *layer, u16 k);

#endif /* GUARD_TEXT_TEXT_BOX_TILES_H */
