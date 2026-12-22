#ifndef GUARD_STRUCT_TEXT_PRINTER_H
#define GUARD_STRUCT_TEXT_PRINTER_H

#include "global.h"

/* TextPrinter.unk10: extra pixels after each character and after each line (signed). */
struct TextSpacing
{
    u8 charGap : 4;
    s8 lineGap : 4;
} __attribute__((packed));

/* TextPrinter.levels: command 0x2n sets cur = base + n (at most 14). */
struct TextLevels
{
    u8 base : 4;
    u8 cur : 4;
} __attribute__((packed));

/* TextPrinter.flags */
struct TextFlags
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 align : 2;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

#define TEXT_FLAGS(p) ((struct TextFlags *)&(p)->flags)

/* A text printer (the "voice"/"track" names here are an older guess at sound code): reads a byte
 *    string from `text` and draws it glyph by glyph; command bytes are handled by text_run_command, and
 *    control codes 0x01-0x1F by the handler text_set_control_handler installs (text_stream_step). */
struct TextPrinter
{
    u32 unk0;
    u32 font; /* set by command 0x4n: entry n of the table text_printer_init was given */
    u8 *text; /* the next byte to read */
    u8 x; /* cursor, in pixels */
    u8 y;
    u8 leftMargin; /* pixels */
    u8 rightMargin; /* pixels */
    u8 unk10; /* struct TextSpacing */
    u8 levels; /* struct TextLevels */
    u8 flags; /* struct TextFlags */
    u8 width; /* bits 2-7: line width in tiles */
};

#endif // GUARD_STRUCT_TEXT_PRINTER_H
