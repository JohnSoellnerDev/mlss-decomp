#ifndef GUARD_STRUCT_TEXT_PRINTER_H
#define GUARD_STRUCT_TEXT_PRINTER_H

#include "global.h"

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
    u8 unk10; /* struct TextLevels */
    u8 levels; /* struct TextLevels */
    u8 flags; /* struct TextFlags */
    u8 width; /* bits 2-7: line width in tiles */
};

#endif // GUARD_STRUCT_TEXT_PRINTER_H
