/* agbcc: -fno-builtin */
/* The text printer: draws texts glyph by glyph into a buffer of tiles with the ARM routines in text_blit.s, runs the
 * commands in them and measures them. */

#include <string.h>
#include "global.h"
#include "struct/text_printer.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "agb/libagbsyscall.h"
#include "globals.h"

extern void (*gTextControlHandler)(struct TextPrinter *printer, u32 measuring);
extern u32 **const *gTextFonts;

/* The routines that draw a glyph: for the widths of 8, 12 and 16 pixels each a plain, a tall, a wide and a big one */
extern u32 gTextRoutines[];

typedef void (*GlyphRoutine)(u32 *dst, u32 height, u32 color, u32 shift, u32 nextRow, u32 *bitmap, u32 mask);

#define GLYPH_ROUTINE(header, flags) \
    ((GlyphRoutine)gTextRoutines[(((flags) << 2) | (((header) & 0xF0) - 0x20)) >> 2])

/* A set of glyphs: a word with their size in units of 4 pixels, the width - 1 of each one that a proportional text
 * uses (4 bits) and from word 0x21 on the bitmaps. */
#define GLYPH_HEIGHT(header) (((header) & 0xF) << 2)
#define GLYPH_WIDTH(header) (((header) >> 4) << 2)
#define GLYPH_ADVANCE(glyphs, ch) ((((glyphs)[((ch) >> 3) + 1] >> (((ch) & 7) << 2)) & 0xF) + 1)
#define GLYPH_BITMAPS 0x21

/* The bytes 0xFA-0xFE stand for a glyph of set 5-1, whose number is the next byte. */
#define NEXT_GLYPH_SET(glyphs, printer, ch)                \
    if (0xFF - ch <= 5 && printer.font[0xFF - ch] != NULL) \
    {                                                      \
        printer.text = printer.text + 1;                   \
        glyphs = printer.font[0xFF - ch];                  \
    }                                                      \
    else                                                   \
    {                                                      \
        glyphs = printer.font[0];                          \
    }

/* Puts the cursor where a line that is `width` pixels wide starts */
#define ALIGN_LINE(printer, width)                                                                   \
    switch ((u32)printer->align)                                                                     \
    {                                                                                                \
    case TEXT_ALIGN_LEFT:                                                                            \
        printer->x = printer->leftMargin;                                                            \
        break;                                                                                       \
    case TEXT_ALIGN_CENTER:                                                                          \
        printer->x =                                                                                 \
            ((printer->lineTiles << 3) + printer->leftMargin - printer->rightMargin - (width)) >> 1; \
        break;                                                                                       \
    case TEXT_ALIGN_RIGHT:                                                                           \
        printer->x = (printer->lineTiles << 3) - printer->rightMargin - (width);                     \
        break;                                                                                       \
    }

/* Where a routine lies in the copy at ramBuf */
#define COPIED_ROUTINE(routine) ((u32)ramBuf - (romBase - (u32)routine))

/* Sets the fonts and prepares the routines that draw glyphs. With a buffer they are copied there (it lies in the fast
 * RAM), and the end of the copy is returned; without one they run in the ROM. */
u8 *text_printer_init(u8 *ramBuf, u32 **const *fonts)
{
    u32 romBase;
    u32 size;

    gTextFonts = fonts;
    gTextControlHandler = NULL;
    if (ramBuf == NULL)
    {
        gTextRoutines[0] = (u32)iwram_overlay;
        gTextRoutines[1] = (u32)iwram_text_routine_1;
        gTextRoutines[2] = (u32)iwram_text_routine_2;
        gTextRoutines[3] = (u32)iwram_text_routine_3;
        gTextRoutines[4] = (u32)iwram_text_routine_4;
        gTextRoutines[5] = (u32)iwram_text_routine_5;
        gTextRoutines[6] = (u32)iwram_text_routine_6;
        gTextRoutines[7] = (u32)iwram_text_routine_7;
        gTextRoutines[8] = (u32)iwram_text_routine_8;
        gTextRoutines[9] = (u32)iwram_text_routine_9;
        gTextRoutines[10] = (u32)iwram_text_routine_10;
        gTextRoutines[11] = (u32)iwram_text_routine_11;
        return NULL;
    }
    romBase = (u32)iwram_overlay;
    size = (u32)umull_high - romBase;
    CpuCopy16((void *)romBase, ramBuf, size);
    gTextRoutines[0] = (u32)ramBuf;
    gTextRoutines[1] = COPIED_ROUTINE(iwram_text_routine_1);
    gTextRoutines[2] = COPIED_ROUTINE(iwram_text_routine_2);
    gTextRoutines[3] = COPIED_ROUTINE(iwram_text_routine_3);
    gTextRoutines[4] = COPIED_ROUTINE(iwram_text_routine_4);
    gTextRoutines[5] = COPIED_ROUTINE(iwram_text_routine_5);
    gTextRoutines[6] = COPIED_ROUTINE(iwram_text_routine_6);
    gTextRoutines[7] = COPIED_ROUTINE(iwram_text_routine_7);
    gTextRoutines[8] = COPIED_ROUTINE(iwram_text_routine_8);
    gTextRoutines[9] = COPIED_ROUTINE(iwram_text_routine_9);
    gTextRoutines[10] = COPIED_ROUTINE(iwram_text_routine_10);
    gTextRoutines[11] = COPIED_ROUTINE(iwram_text_routine_11);
    return ramBuf + size;
}

/* The code of text_draw_glyph, which text_print_char contains. */
static inline void glyph_draw(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, u8 ch, u32 color, u8 flags)
{
    u8 hdr;
    u32 w;
    register u32 width asm("r10");
    u32 shift;

    hdr = (u8)*font;
    w = hdr & 0xF;
    width = w << 2;
    font += GLYPH_BITMAPS + ch * (hdr >> 4) * w;
    y -= width;
    if (flags & 1)
        y -= width;
    dst += x & ~7;
    dst += y & 7;
    dst += pitch * (y & ~7);
    pitch = (pitch - 1) << 5;
    shift = x & 7;
    if (color > 13)
        color = 14;
    color *= 0x11111111;
    GLYPH_ROUTINE(hdr, flags)(dst, width, color, shift << 2, pitch, font, 0x11111111);
}

/* Prints the next character or runs the next command and returns it (a command as 0xFF00 | command, 0 at the end). At the
 * start of a line it is measured and aligned; y is where its glyphs end. */
u16 text_print_char(struct TextPrinter *printer)
{
    u16 c;

    if (printer->text == NULL || (c = *printer->text) == 0)
        return 0;
    if (!printer->inLine)
    {
        struct TextPrinter copy;
        u32 measure;

        printer->inLine = 1;
        memcpy(&copy, printer, 0x14);
        measure = text_measure_line(copy);
        printer->y += measure + printer->spacing.bits.lineGap;
        ALIGN_LINE(printer, measure >> 16);
    }
    if (c == 0xFF)
    {
        c = printer->text[1] | 0xFF00;
        printer->text = printer->text + 2;
        text_run_command(printer, 0);
        return c;
    }
    if (c == 0x20)
    {
        printer->x += printer->spaceWidth;
    }
    else
    {
        u32 *glyphs;
        u32 *g;
        u8 ch;
        u8 wadv;
        u8 adv;
        u8 hdr;
        register u32 x asm("r9");

        if (0xFF - c <= 5 && (g = printer->font[0xFF - c]) != NULL)
        {
            c = ((u8)c << 8) | *++printer->text;
            glyphs = g;
        }
        else
            glyphs = printer->font[0];
        ch = c;
        hdr = glyphs[0];
        wadv = GLYPH_WIDTH(hdr);
        adv = GLYPH_ADVANCE(glyphs, ch);
        x = printer->x;
        if (!printer->proportional)
            x = (u8)(x + (wadv - adv) / 2);
        glyph_draw(printer->tiles, printer->lineTiles, x, printer->y, glyphs, ch, printer->colour.bits.cur,
                   printer->tall | (printer->wide << 1));
        printer->x += printer->spacing.bits.charGap;
        if (printer->proportional)
            printer->x += adv << printer->wide;
        else
            printer->x += wadv << printer->wide;
    }
    printer->text = printer->text + 1;
    return c;
}

/* Runs a command of a text, whose byte (enum TextCommand) has just been read. measuring: nothing gets aligned. */
void text_run_command(struct TextPrinter *printer, u32 measuring)
{
    u8 cmd = printer->text[-1];

    if (cmd < TEXT_CMD_COLOUR)
    {
        if ((cmd & 0x1F) == TEXT_CMD_END_LINE)
            printer->inLine = 0;
        else if (gTextControlHandler != NULL)
            gTextControlHandler(printer, measuring);
    }
    else if (cmd < TEXT_CMD_SIZE)
    {
        printer->colour.bits.cur = printer->colour.bits.base + (cmd & 0xF);
        if (printer->colour.bits.cur > 14)
            printer->colour.bits.cur = 14;
    }
    else if (cmd < TEXT_CMD_FONT)
    {
        u8 arg = cmd & 0xF;

        if (arg < TEXT_CMD_ALIGN - TEXT_CMD_SIZE)
        {
            printer->tall = arg % 2;
            printer->wide = arg / 2;
        }
        else if (arg < TEXT_CMD_PROPORTIONAL - TEXT_CMD_SIZE)
        {
            if (!measuring)
            {
                struct TextPrinter copy;
                u32 measure;

                memcpy(&copy, printer, 0x14);
                measure = text_measure_line(copy);
                if (printer->align != arg - 4)
                {
                    printer->align = arg - 4;
                    ALIGN_LINE(printer, measure >> 16);
                }
            }
        }
        else if (arg < 9)
        {
            printer->proportional = arg;
        }
    }
    else if (cmd < TEXT_CMD_SPACE)
    {
        text_set_font(printer, cmd & 0xF);
    }
    else if (cmd < TEXT_CMD_RIGHT)
    {
        printer->spaceWidth = cmd & 0xF;
    }
    else if (cmd < TEXT_CMD_LEFT)
    {
        printer->x += cmd - TEXT_CMD_RIGHT + 1;
    }
    else if (cmd < TEXT_CMD_DOWN)
    {
        printer->x -= cmd - TEXT_CMD_LEFT + 1;
    }
    else if (cmd < TEXT_CMD_UP)
    {
        printer->y += cmd - TEXT_CMD_DOWN + 1;
    }
    else if (cmd < TEXT_CMD_COUNT)
    {
        printer->y -= cmd - TEXT_CMD_UP + 1;
    }
}

/* Measures the rest of a line: its height, and in the upper half its width. The printer is a copy, so the original one
 * keeps its place. */
u32 text_measure_line(struct TextPrinter printer)
{
    u32 *glyphs;
    u8 glyphHeader;
    u8 ch;
    u32 glyphH;
    u32 lineHeight;
    u32 maxRight;

    if (printer.text == NULL)
        return 0;
    printer.x = 0;
    maxRight = 0;
    lineHeight = GLYPH_HEIGHT(**printer.font);
    printer.inLine = 1;
    for (;;)
    {
        ch = *printer.text;
        if (ch == 0 || !printer.inLine)
            return (lineHeight & 0xFFFF) | (maxRight << 16);
        if (ch == 0xFF)
        {
            printer.text = printer.text + 2;
            text_run_command(&printer, 1);
            continue;
        }
        if (ch == 0x20)
        {
            printer.x += printer.spaceWidth;
        }
        else
        {
            NEXT_GLYPH_SET(glyphs, printer, ch);
            glyphHeader = glyphs[0];
            ch = *printer.text;
            glyphH = GLYPH_HEIGHT(glyphHeader);
            if (printer.tall)
                glyphH = GLYPH_HEIGHT(glyphHeader) * 2;
            if (lineHeight < glyphH)
                lineHeight = glyphH;
            printer.x += printer.spacing.bits.charGap;
            if (printer.proportional)
            {
                u32 adv = GLYPH_ADVANCE(glyphs, ch);
                printer.x += adv << printer.wide;
            }
            else
            {
                u32 adv = GLYPH_WIDTH(glyphHeader);
                printer.x += adv << printer.wide;
            }
        }
        printer.text = printer.text + 1;
        if (maxRight < printer.x)
            maxRight = printer.x;
    }
}

/* Measures a text of several lines: the y of its end, and in the upper half its width with the right margin. (0x20 is added to
 * y meanwhile, so that it does not get negative.) */
u32 text_measure_block(struct TextPrinter printer)
{
    u32 *glyphs;
    u8 hdr;
    u8 ch;
    u32 glyphH;
    u32 lineHeight;
    u32 bottom;
    u32 right;

    if (printer.text == NULL)
        return 0;
    printer.y += 0x20;
    right = 0;
    bottom = 0;
    lineHeight = GLYPH_HEIGHT(**printer.font);
    if (printer.inLine)
    {
        struct TextPrinter copy;

        memcpy(&copy, &printer, 0x14);
        printer.y -= text_measure_line(copy);
    }
    else
    {
        printer.inLine = 1;
    }
    for (;;)
    {
        ch = *printer.text;
        if (right < printer.x)
            right = printer.x;
        if (!printer.inLine)
        {
            printer.x = 0;
            printer.y += printer.spacing.bits.lineGap + lineHeight;
            lineHeight = GLYPH_HEIGHT(**printer.font);
            printer.inLine = 1;
        }
        if (bottom < printer.y + lineHeight)
            bottom = printer.y + lineHeight;
        if (ch == 0)
        {
            right += printer.rightMargin;
            bottom -= 0x20;
            return (bottom & 0xFFFF) | (right << 16);
        }
        if (ch == 0xFF)
        {
            printer.text = printer.text + 2;
            text_run_command(&printer, 1);
            continue;
        }
        if (ch == 0x20)
        {
            printer.x += printer.spaceWidth;
        }
        else
        {
            NEXT_GLYPH_SET(glyphs, printer, ch);
            hdr = glyphs[0];
            ch = *printer.text;
            glyphH = GLYPH_HEIGHT(hdr);
            if (printer.tall)
                glyphH = GLYPH_HEIGHT(hdr) * 2;
            if (lineHeight < glyphH)
                lineHeight = glyphH;
            printer.x += printer.spacing.bits.charGap;
            if (printer.proportional)
                printer.x += GLYPH_ADVANCE(glyphs, ch) << printer.wide;
            else
                printer.x += (hdr >> 4) * ((printer.wide + 1) << 2);
        }
        printer.text = printer.text + 1;
    }
}

u32 text_set_font(struct TextPrinter *printer, u32 font)
{
    printer->font = gTextFonts[font];
    return 0;
}

/* Starts a text at (x, y) and returns the previous one. */
void *text_set_string(struct TextPrinter *printer, u8 x, u8 y, void *text)
{
    void *oldText = printer->text;
    printer->x = x;
    printer->y = y;
    printer->text = text;
    printer->inLine = 0;
    return oldText;
}

static inline u8 pack_nibbles(u32 lo, u32 hi, u32 mask)
{
    u32 upper = hi << 4;

    return (lo & mask) | upper;
}

static inline void set_spacing(struct TextPrinter *printer, s16 dx, u8 dy, u32 mask)
{
    printer->spacing.byte = pack_nibbles(dx, (s8)dy, mask);
}

static inline void set_font(struct TextPrinter *printer, s16 dx, u8 dy, u8 spaceWidth, u8 font, u32 mask)
{
    set_spacing(printer, dx, dy, mask);
    printer->spaceWidth = spaceWidth;
    text_set_font(printer, font);
}

/* Prepares a printer for a buffer of tiles, which has to be aligned to a tile (-1 if it is not). width: of a line, in
 * tiles. */
s32 text_printer_setup(struct TextPrinter *printer, void *buf, u32 width, u8 leftMargin, u8 rightMargin,
                       u8 charGap, u8 lineGap, u8 spaceWidth, u8 colour, u8 font)
{
    s32 ret;
    u32 mask;

    if (((u32)buf & 0x1F) == 0)
    {
        printer->tiles = buf;
        printer->lineTiles = width;
        printer->leftMargin = leftMargin;
        printer->rightMargin = rightMargin;
        mask = 0xF;
        set_font(printer, charGap, lineGap, spaceWidth, font, mask);
        printer->colour.byte = pack_nibbles(colour, colour, mask);
        printer->tall = 0;
        printer->wide = 0;
        printer->align = TEXT_ALIGN_LEFT;
        printer->proportional = 1;
        ret = 0;
    }
    else
    {
        ret = -1;
    }
    return ret;
}

/* Draws glyph `chArg` of a set, its lower left corner at (x, y), into a buffer that is `pitch` tiles wide. flags bit 0: twice as high,
 * bit 1: twice as wide. */
void text_draw_glyph(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, s32 chArg, u32 color, s32 flagsArg)
{
    u8 ch = chArg;
    u8 flags = flagsArg;
    u8 hdr;
    u8 w;
    u32 shift;
    u8 wb;

    hdr = *font;
    w = hdr & 0xF;
    wb = w << 2;
    font += GLYPH_BITMAPS + ch * (hdr >> 4) * w;
    y -= wb;
    if (flags & 1)
        y -= wb;
    dst += x & ~7;
    dst += y & 7;
    dst += pitch * (y & ~7);
    pitch = (pitch - 1) << 5;
    shift = x & 7;
    if (color > 13)
        color = 14;
    color *= 0x11111111;
    GLYPH_ROUTINE(hdr, flags)(dst, wb, color, shift << 2, pitch, font, 0x11111111);
}

/* Sets what runs the commands 0x01-0x1F. */
void text_set_control_handler(void (*fn)(struct TextPrinter *printer, u32 measuring))
{
    gTextControlHandler = fn;
}
