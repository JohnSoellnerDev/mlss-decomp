#ifndef GUARD_TEXT_TEXT_BOX_TILES_H
#define GUARD_TEXT_TEXT_BOX_TILES_H

#include "global.h"

struct TextBox;
struct TextLayer;
struct TileHeap;

/* Four pixels of each of the box colours, twice */
#define TEXT_FILL_WHITE 0x55555555
#define TEXT_FILL_BLUE  0x88888888

extern void (*gTileRectFill)(u8 *tiles, u8 stride, s32 left, s32 top, s32 right, s32 bottom, u32 pattern);

u32 lang_text_size(struct TextLayer *unused, u8 **table);

#endif /* GUARD_TEXT_TEXT_BOX_TILES_H */
