#ifndef GUARD_TEXT_TEXT_BOX_H
#define GUARD_TEXT_TEXT_BOX_H

#include "global.h"

struct TextCursor;
struct TextBox;
struct TextLayer;

/* Text object and text box setup, drawing, and the animated box sprites. */

struct TextLayer *text_layer_init(struct TextLayer *holder, u32 regionBase, u32 regionSize, u32 recordCount);
void text_layer_destroy(struct TextLayer *holder, u32 keep);
void text_layer_set_bg(struct TextLayer *holder, u8 layer, u8 palette, u16 *tileMap, u8 fontGroup,
                       u16 blankTile, u32 *number, u16 *itemId, u32 *compare);
/* Old-style definition: callers pass the arguments as full words. */
void text_box_open(struct TextLayer *holder, s32 slotIndex, s32 left, s32 top, s32 width, s32 height, s32 a6,
                   s32 flags, s32 sound, u8 **langTable);
void text_box_open_text(struct TextLayer *holder, u8 index, s16 x, s16 y, u8 width, u8 height, u16 a6,
                        u16 flags, u8 sound, u8 *text);
u16 text_layer_update(struct TextLayer *holder);
void text_layer_close_boxes(struct TextLayer *holder);
void text_box_close(struct TextLayer *holder, u16 slot);
void text_layer_copy_maps(struct TextLayer *holder, u8 mask);
void text_layer_scroll_start(struct TextLayer *holder, u8 mode, s16 x, s16 y, s16 speed);
void text_layer_scroll_step(struct TextLayer *holder);
void text_cursor_draw(struct TextLayer *holder, struct TextCursor *box);
void text_box_draw_pointer(struct TextLayer *holder, struct TextBox *ent, u16 index);

#endif /* GUARD_TEXT_TEXT_BOX_H */
