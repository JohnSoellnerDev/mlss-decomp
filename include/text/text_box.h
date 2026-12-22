#ifndef GUARD_TEXT_TEXT_BOX_H
#define GUARD_TEXT_TEXT_BOX_H

#include "global.h"

struct TextCursor;
struct TextBox;
struct TextLayer;

/* The text layer with its boxes */

struct TextLayer *text_layer_init(struct TextLayer *layer, u32 regionBase, u32 regionSize, u32 recordCount);
void text_layer_destroy(struct TextLayer *layer, u32 keep);
void text_layer_set_bg(struct TextLayer *layer, u8 bg, u8 palette, u16 *tileMap, u8 fontGroup, u16 blankTile,
                       u32 *number, u16 *itemId, u32 *compare);
void text_box_open(struct TextLayer *layer, u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX,
                   u16 flags, u8 sound, u8 **langTable);
void text_box_open_text(struct TextLayer *layer, u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX,
                        u16 flags, u8 sound, u8 *text);
u16 text_layer_update(struct TextLayer *layer);
void text_layer_close_boxes(struct TextLayer *layer);
void text_box_close(struct TextLayer *layer, u16 slot);
void text_layer_copy_maps(struct TextLayer *layer, u8 mask);
void text_layer_scroll_start(struct TextLayer *layer, u8 mode, s16 x, s16 y, s16 speed);
void text_layer_scroll_step(struct TextLayer *layer);
void text_cursor_draw(struct TextLayer *layer, struct TextCursor *cursor);
void text_box_draw_pointer(struct TextLayer *layer, struct TextBox *box, u16 index);

#endif /* GUARD_TEXT_TEXT_BOX_H */
