#ifndef GUARD_TEXT_TEXT_BOX_FRAME_H
#define GUARD_TEXT_TEXT_BOX_FRAME_H

#include "global.h"

struct TextBox;
struct TextLayer;

void text_box_draw_speech_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h);
void text_box_draw_shout_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h);
void text_box_draw_plaque_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h);
void text_box_set_pointer(struct TextLayer *unused0, struct TextBox *rec, u32 unused2, u32 unused3, u8 row,
                          u16 x, u16 flags);
void text_box_new_page(struct TextLayer *layer, struct TextBox *slot);

#endif /* GUARD_TEXT_TEXT_BOX_FRAME_H */
