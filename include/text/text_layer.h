#ifndef GUARD_TEXT_TEXT_LAYER_H
#define GUARD_TEXT_TEXT_LAYER_H

#include "global.h"

struct TextBox;
struct TextCursor;
struct TextLayer;

void text_box_open(struct TextLayer *layer, u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX,
                   u16 flags, u8 sound, u8 **langTable);

#endif /* GUARD_TEXT_TEXT_LAYER_H */
