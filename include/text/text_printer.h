#ifndef GUARD_TEXT_TEXT_PRINTER_H
#define GUARD_TEXT_TEXT_PRINTER_H

#include "global.h"
#include "struct/text_printer.h"

/* The text printer: draws strings glyph by glyph into tile buffers through the ARM routines of the
   IWRAM overlay, runs the text control codes and measures strings for alignment. */

u8 *text_printer_init(u8 *ramBuf, u32 **const *fonts);
u16 text_print_char(struct TextPrinter *printer);
void text_run_command(struct TextPrinter *printer, u32 noScan);
u32 text_measure_line(struct TextPrinter printer);
u32 text_measure_block(struct TextPrinter printer);
u32 text_set_font(struct TextPrinter *printer, u32 font);
void *text_set_string(struct TextPrinter *printer, u8 x, u8 y, void *text);
s32 text_printer_setup(struct TextPrinter *printer, void *buf, u32 width, u8 leftMargin, u8 rightMargin,
                       u8 charGap, u8 lineGap, u8 spaceWidth, u8 colour, u8 font);
/* Old-style definition: callers pass the arguments as full words. */
void text_draw_glyph(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, s32 chArg, u32 color, s32 flagsArg);
void text_set_control_handler(void (*fn)(struct TextPrinter *printer, u32 noScan));

/* Prints a whole text. The command 0B 01 (FF is the prefix of a command) belongs to the speech boxes and is left out;
   so is the line break FF 00 with TEXT_PRINT_IN_LINE. */
#define TEXT_PRINT_ALL(printer)                                                                  \
    do                                                                                           \
    {                                                                                            \
        if ((printer)->text[0] == 0xFF && (printer)->text[1] == 0x0B && (printer)->text[2] == 1) \
            (printer)->text += 3;                                                                \
    } while (text_print_char(printer) != 0)

#define TEXT_PRINT_IN_LINE(printer)                                         \
    do                                                                      \
    {                                                                       \
        if ((printer)->text[0] == 0xFF)                                     \
        {                                                                   \
            if ((printer)->text[1] == 0)                                    \
                (printer)->text += 2;                                       \
            else if ((printer)->text[1] == 0x0B && (printer)->text[2] == 1) \
                (printer)->text += 3;                                       \
        }                                                                   \
    } while (text_print_char(printer) != 0)

#endif /* GUARD_TEXT_TEXT_PRINTER_H */
