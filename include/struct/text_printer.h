#ifndef GUARD_STRUCT_TEXT_PRINTER_H
#define GUARD_STRUCT_TEXT_PRINTER_H

#include "global.h"

#define TEXT_COLOUR_MAX 14u /* the last colour of a palette that glyphs can have */

enum TextAlign
{
    TEXT_ALIGN_LEFT,
    TEXT_ALIGN_CENTER,
    TEXT_ALIGN_RIGHT
};

/* Where a page of text goes in its box */
enum TextPlace
{
    TEXT_PLACE_TOP,
    TEXT_PLACE_MIDDLE,
    TEXT_PLACE_BOTTOM
};

/* The byte after 0xFF in a text. 0x01-0x1F go to the control handler (enum TextCode); most of the others
 * contain a number. */
enum TextCommand
{
    TEXT_CMD_END_LINE = 0,
    TEXT_CMD_COLOUR = 0x20,       /* + n: colour base + n */
    TEXT_CMD_SIZE = 0x30,         /* + 0-3: bit 0 tall, bit 1 wide */
    TEXT_CMD_ALIGN = 0x34,        /* + enum TextAlign */
    TEXT_CMD_PROPORTIONAL = 0x37, /* each glyph takes its own width; 0x38: all the same */

    TEXT_CMD_FONT = 0x40,  /* + entry of gTextFonts */
    TEXT_CMD_SPACE = 0x50, /* + pixels a blank takes */
    TEXT_CMD_RIGHT = 0x60, /* + pixels - 1: moves the cursor */
    TEXT_CMD_LEFT = 0x80,
    TEXT_CMD_DOWN = 0xA0,
    TEXT_CMD_UP = 0xC0,
    TEXT_CMD_COUNT = 0xE0
};

/* A text printer: reads a byte string from `text` and draws it glyph by glyph into a block of 4bpp tiles.
 * Command bytes are handled by text_run_command, control codes 0x01-0x1F by the handler
 * text_set_control_handler installs (text_insert_command). */
struct TextPrinter
{
    u32 *tiles;
    u32 **font; /* its glyph sets: the first is the usual one, bytes 0xFA-0xFE take a glyph of set 1-5 */
    u8 *text;   /* the next byte to read */
    u8 x;       /* cursor, in pixels */
    u8 y;
    u8 leftMargin; /* pixels */
    u8 rightMargin;

    u32 charGap    : 4; /* extra pixels after each character */
    s32 lineGap    : 4; /* the same after each line */
    u32 baseColour : 4; /* the colour of the text in its palette */
    u32 colour     : 4; /* of the glyphs: baseColour + n after command 0x2n */
    u8 tall        : 1; /* glyphs are drawn twice as high */
    u8 wide        : 1;
    enum TextAlign align : 2;
    u8 proportional : 1; /* each glyph takes its own width */
    u8 inLine       : 1; /* the cursor stands in a line that has been measured and aligned */
    u16 spaceWidth  : 4; /* pixels a blank takes */
    u32 lineTiles   : 6; /* tiles a line is wide */
};

extern u32 **const gFonts[]; /* the fonts of the text printer */

/* The routines that draw a glyph (text/glyph_routines.s), by its width in pixels. The block starts with that
 * for plain glyphs of 8 pixels. */
extern u8 glyph_routines[];
extern u8 glyph_draw_8_tall[];
extern u8 glyph_draw_8_wide[];
extern u8 glyph_draw_8_big[];

extern u8 glyph_draw_12[];
extern u8 glyph_draw_12_tall[];
extern u8 glyph_draw_12_wide[];
extern u8 glyph_draw_12_big[];

extern u8 glyph_draw_16[];
extern u8 glyph_draw_16_tall[];
extern u8 glyph_draw_16_wide[];
extern u8 glyph_draw_16_big[];
extern u8 glyph_routines_end[];

/* The room text_printer_init needs for its copy of them */
#define GLYPH_ROUTINES_SIZE ((u32)glyph_routines_end - (u32)glyph_routines)

#endif /* GUARD_STRUCT_TEXT_PRINTER_H */
