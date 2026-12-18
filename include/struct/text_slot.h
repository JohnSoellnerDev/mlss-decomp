#ifndef GUARD_STRUCT_TEXT_SLOT_H
#define GUARD_STRUCT_TEXT_SLOT_H

#include "global.h"
#include "struct/text_printer.h"

/* One of the 5 text boxes of a TextObj (draw_text_box sets it up); starts with its text printer. */
struct TextSlot
{
    struct TextPrinter printer;
    u8 insert[0x14];    /* an inserted string (item name, number) */
    u8 *unk28;          /* where the text goes on after the inserted string; 0: none */
    u32 buffer;         /* tile buffer (in textBlock) the box is drawn into */
    u8 filler30[2];
    u16 dirty;          /* buffer changed: copy it to VRAM */
    u16 x;
    u16 y;
    u8 width;           /* in tiles */
    u8 height;
    u16 unk3A;
    u16 flags;          /* bits 0-2: frame style; bits 3-6 the pointer sprite's style (none when bits 3-5
                           are clear), bit 7 flips it horizontally, bits 8-10 place it (set_obj_fields) */
    u8 filler3E[3];
    u8 unk41_lo : 3;
    u8 unk41_b3 : 2;
    u8 sound : 3;       /* index into gTextModeTable */
    u16 unk42_b0 : 1;
    u16 unk42_b1 : 1;
    u16 unk42_b2 : 1;
    u16 unk42_b3 : 4;
    u8 vflip : 1;       /* the pointer sprite: OAM attr1 vertical flip */
    u8 hflip : 1;       /* attr1 horizontal flip */
    u8 size16 : 1;      /* attr1 size 1: 16x16 for a square sprite */
    u8 tall : 1;        /* attr0 vertical shape, 8x16 at size 0 */
    u8 tile : 5;        /* attr2 tile number (palette 15) */
    s32 ofsX;           /* the pointer sprite's offset from x, y */
    s32 ofsY;
};

#endif // GUARD_STRUCT_TEXT_SLOT_H
