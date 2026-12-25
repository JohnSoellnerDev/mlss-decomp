#ifndef GUARD_TEXT_TEXT_PRINTER_H
#define GUARD_TEXT_TEXT_PRINTER_H

#include "global.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"

/* A set of glyphs: a word with their size in units of 4 pixels, the width - 1 of each one that a proportional
 * text uses (4 bits) and from word 0x21 on the bitmaps. */
#define GLYPH_HEIGHT(header)      (((header) & 0xF) << 2)
#define GLYPH_WIDTH(header)       (((header) >> 4) << 2)
#define GLYPH_ADVANCE(glyphs, ch) ((((glyphs)[((ch) >> 3) + 1] >> (((ch) & 7) << 2)) & 0xF) + 1)
#define GLYPH_BITMAPS             0x21

/* Bytes above 0xF9 stand for a glyph of another set, whose number is the next byte. */
#define NEXT_GLYPH_SET(glyphs, printer, ch)                                     \
    if (GLYPH_SET(ch) <= GLYPH_SET_LAST && printer.font[GLYPH_SET(ch)] != NULL) \
    {                                                                           \
        printer.text = printer.text + 1;                                        \
        glyphs = printer.font[GLYPH_SET(ch)];                                   \
    }                                                                           \
    else                                                                        \
    {                                                                           \
        glyphs = printer.font[0];                                               \
    }

/* The size of a text as the text_measure functions return it, in pixels */
#define TEXT_MEASURED(width, height) (((height) & 0xFFFF) | ((width) << 16))
#define TEXT_WIDTH(size)             ((size) >> 16)
#define TEXT_HEIGHT(size)            ((size) & 0xFFFF)

u8 *text_printer_init(u8 *ramBuf, u32 **const *fonts);
u16 text_print_char(struct TextPrinter *printer);
void text_run_command(struct TextPrinter *printer, u32 measuring);
u32 text_measure_line(struct TextPrinter printer);
u32 text_measure_block(struct TextPrinter printer);
u32 text_set_font(struct TextPrinter *printer, u32 font);
void *text_set_string(struct TextPrinter *printer, u8 x, u8 y, void *text);
s32 text_printer_setup(struct TextPrinter *printer, void *buf, u32 width, u8 leftMargin, u8 rightMargin,
                       u8 charGap, s8 lineGap, u8 spaceWidth, u8 colour, u8 font);
void text_draw_glyph(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, u8 ch, u32 color, u8 flags);
void text_set_control_handler(void (*fn)(struct TextPrinter *printer, u32 measuring));

/* Prints a whole text. TEXT_CODE_PLACE with the argument 1 belongs to the speech boxes and is
 * left out; so is the line break FF 00 with TEXT_PRINT_IN_LINE. */
#define TEXT_PRINT_ALL(printer)                                                            \
    do                                                                                     \
    {                                                                                      \
        if ((printer)->text[0] == TEXT_COMMAND && (printer)->text[1] == TEXT_CODE_PLACE && \
            (printer)->text[2] == 1)                                                       \
        {                                                                                  \
            (printer)->text += 3;                                                          \
        }                                                                                  \
    } while (text_print_char(printer) != 0)

#define TEXT_PRINT_IN_LINE(printer)                                                    \
    do                                                                                 \
    {                                                                                  \
        if ((printer)->text[0] == TEXT_COMMAND)                                        \
        {                                                                              \
            if ((printer)->text[1] == 0)                                               \
                (printer)->text += 2;                                                  \
            else if ((printer)->text[1] == TEXT_CODE_PLACE && (printer)->text[2] == 1) \
                (printer)->text += 3;                                                  \
        }                                                                              \
    } while (text_print_char(printer) != 0)

#endif /* GUARD_TEXT_TEXT_PRINTER_H */
