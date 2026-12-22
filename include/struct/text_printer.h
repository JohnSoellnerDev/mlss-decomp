#ifndef GUARD_STRUCT_TEXT_PRINTER_H
#define GUARD_STRUCT_TEXT_PRINTER_H

#include "global.h"

/* Extra pixels after each character and each line */
union TextSpacing
{
    u8 byte;

    struct
    {
        u8 charGap : 4;
        s8 lineGap : 4;
    } __attribute__((packed)) bits;
} __attribute__((packed));

/* The palette colour of the glyphs */
union TextColour
{
    u8 byte;

    struct
    {
        u8 base : 4;
        u8 cur : 4; /* base + n after command 0x2n, at most 14 */
    } __attribute__((packed)) bits;
} __attribute__((packed));

enum TextAlign
{
    TEXT_ALIGN_LEFT,
    TEXT_ALIGN_CENTER,
    TEXT_ALIGN_RIGHT
};

/* A text printer: reads a byte string from `text` and draws it glyph by glyph into a block of 4bpp tiles.
 * Command bytes are handled by text_run_command, control codes 0x01-0x1F by the handler
 * text_set_control_handler installs (text_insert_command). */
struct TextPrinter
{
    u32 *tiles;
    u32 **font; /* its glyph sets: the first is the usual one, bytes 0xFA-0xFE take a glyph of set 1-5 */
    u8 *text; /* the next byte to read */
    u8 x; /* cursor, in pixels */
    u8 y;
    u8 leftMargin; /* pixels */
    u8 rightMargin;
    union TextSpacing spacing;
    union TextColour colour;
    u8 tall : 1; /* glyphs are drawn twice as high */
    u8 wide : 1;
    u8 align : 2; /* enum TextAlign */
    u8 proportional : 1; /* each glyph takes its own width */
    u8 inLine : 1; /* the cursor stands in a line that has been measured and aligned */
    u16 spaceWidth : 4; /* pixels a blank takes */
    u8 lineTiles : 6; /* tiles a line is wide */
};

#endif // GUARD_STRUCT_TEXT_PRINTER_H
