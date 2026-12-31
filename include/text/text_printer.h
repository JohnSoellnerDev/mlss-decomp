#ifndef GUARD_TEXT_TEXT_PRINTER_H
#define GUARD_TEXT_TEXT_PRINTER_H

#include "global.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"

/* A set of glyphs: a word with their size in units of 4 pixels, the width - 1 of each one that a proportional
 * text uses (4 bits) and from word 0x21 on the bitmaps. */
#define GLYPH_BITMAPS 0x21

u8 *text_printer_init(u8 *ramBuf, u32 **const *fonts);
u16 text_print_char(struct TextPrinter *printer);
void text_run_command(struct TextPrinter *printer, u32 measuring);
u32 text_measure_block(struct TextPrinter printer);
void *text_set_string(struct TextPrinter *printer, u8 x, u8 y, void *text);
s32 text_printer_setup(struct TextPrinter *printer, void *buf, u32 width, u8 leftMargin, u8 rightMargin,
                       u8 charGap, s8 lineGap, u8 spaceWidth, u8 colour, u8 font);
void text_draw_glyph(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, u8 ch, u32 color, u8 flags);
void text_set_control_handler(void (*fn)(struct TextPrinter *printer, u32 measuring));

#endif /* GUARD_TEXT_TEXT_PRINTER_H */
