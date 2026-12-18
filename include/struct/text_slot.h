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
    u16 flags;          /* bits 0-2: frame style */
    u8 filler3E[3];
    u8 unk41_lo : 3;
    u8 unk41_b3 : 2;
    u8 sound : 3;       /* index into gTextModeTable */
    u16 unk42_b0 : 1;
    u16 unk42_b1 : 1;
    u16 unk42_b2 : 1;
    u16 unk42_b3 : 4;
    u16 unk42_b7 : 1;
    u16 unk43_b0 : 1;
    u16 unk43_b1 : 1;
    u16 unk43_b2 : 1;
    u16 unk43_hi : 5;
    u32 unk44;
    u32 unk48;
};

#endif // GUARD_STRUCT_TEXT_SLOT_H
