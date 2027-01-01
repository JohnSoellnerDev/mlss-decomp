/* agbcc: -fno-builtin */
/* The text printer: draws texts glyph by glyph into a buffer of tiles with the routines in
 * text/glyph_routines.s, runs the commands in them and measures them. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "text/text_printer.h"

/* The routines that draw a glyph: for the widths of 8, 12 and 16 pixels each a plain, a tall, a wide and a
 * big one */
static u8 *gTextRoutines[12];
static u32 **const *gTextFonts;
static void (*gTextControlHandler)(TextPrinter *printer, u32 measuring);

typedef void (*GlyphRoutine)(u32 *dst, u32 height, u32 color, u32 shift, u32 nextRow, u32 *bitmap, u32 mask);

static u32 text_measure_line(TextPrinter printer);
static u32 text_set_font(TextPrinter *printer, u32 font);

/* ==========================================================================
 * Setting up the printer and its glyphs
 * ========================================================================== */

/* Sets the fonts and prepares the routines that draw glyphs. With a buffer they are copied there (it lies in
 * the fast RAM), and the end of the copy is returned; without one they run in the ROM. */
u8 *text_printer_init(u8 *ramBuf, u32 **const *fonts)
{
    gTextFonts = fonts;
    gTextControlHandler = NULL;

    if (ramBuf == NULL)
    {
        gTextRoutines[0] = glyph_routines; /* glyph_draw_8 */
        gTextRoutines[1] = glyph_draw_8_tall;
        gTextRoutines[2] = glyph_draw_8_wide;
        gTextRoutines[3] = glyph_draw_8_big;

        gTextRoutines[4] = glyph_draw_12;
        gTextRoutines[5] = glyph_draw_12_tall;
        gTextRoutines[6] = glyph_draw_12_wide;
        gTextRoutines[7] = glyph_draw_12_big;

        gTextRoutines[8] = glyph_draw_16;
        gTextRoutines[9] = glyph_draw_16_tall;
        gTextRoutines[10] = glyph_draw_16_wide;
        gTextRoutines[11] = glyph_draw_16_big;
        return NULL;
    }

    u8 *romBase = glyph_routines;
    u32 size = glyph_routines_end - romBase;
    CpuCopy16(romBase, ramBuf, size);

    gTextRoutines[0] = ramBuf;
    gTextRoutines[1] = ramBuf - (romBase - glyph_draw_8_tall);
    gTextRoutines[2] = ramBuf - (romBase - glyph_draw_8_wide);
    gTextRoutines[3] = ramBuf - (romBase - glyph_draw_8_big);

    gTextRoutines[4] = ramBuf - (romBase - glyph_draw_12);
    gTextRoutines[5] = ramBuf - (romBase - glyph_draw_12_tall);
    gTextRoutines[6] = ramBuf - (romBase - glyph_draw_12_wide);
    gTextRoutines[7] = ramBuf - (romBase - glyph_draw_12_big);

    gTextRoutines[8] = ramBuf - (romBase - glyph_draw_16);
    gTextRoutines[9] = ramBuf - (romBase - glyph_draw_16_tall);
    gTextRoutines[10] = ramBuf - (romBase - glyph_draw_16_wide);
    gTextRoutines[11] = ramBuf - (romBase - glyph_draw_16_big);
    return ramBuf + size;
}

/* Sets what runs the commands 0x01-0x1F. */
void text_set_control_handler(void (*fn)(TextPrinter *printer, u32 measuring))
{
    gTextControlHandler = fn;
}

/* Draws glyph `ch` of a set, its lower left corner at (x, y), into a buffer that is `pitch` tiles wide. flags
 * bit 0: twice as high, bit 1: twice as wide. */
void text_draw_glyph(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, u8 ch, u32 color, u8 flags)
{
    u8 size = *font;
    u8 units = size & 0xF;
    u8 height = units << 2;
    u32 shift;

    font += GLYPH_BITMAPS + ch * (size >> 4) * units;
    y -= height;
    if (flags & 1)
        y -= height;

    dst += x & ~7;
    dst += y & 7;
    dst += pitch * (y & ~7);
    pitch = (pitch - 1) << 5;
    shift = x & 7;

    if (color >= TEXT_COLOUR_MAX)
        color = TEXT_COLOUR_MAX;

    color = ALL_PIXELS(color);
    ((GlyphRoutine)gTextRoutines[((flags << 2) | ((size & 0xF0) - 0x20)) >> 2])(
        dst, height, color, shift << 2, pitch, font, ALL_PIXELS(1));
}

/* The place of a line of this width (16.16) */
static void printer_start_line(TextPrinter *printer, u32 textWidth)
{
    switch (printer->align)
    {
    case TEXT_ALIGN_LEFT:
        printer->x = printer->leftMargin;
        break;

    case TEXT_ALIGN_CENTER:
        printer->x =
            (printer->lineTiles * 8 + printer->leftMargin - printer->rightMargin - (textWidth >> 16)) >> 1;
        break;

    case TEXT_ALIGN_RIGHT:
        printer->x = printer->lineTiles * 8 - printer->rightMargin - (textWidth >> 16);
        break;
    }
}

/* ==========================================================================
 * Printing one character at a time
 * ========================================================================== */

/* Prints the next character or runs the next command and returns it (a command as 0xFF00 | command, 0 at the
 * end). At the start of a line it is measured and aligned; y is where its glyphs end. */
u16 text_print_char(TextPrinter *printer)
{
    u16 c;

    /* no text, or its end: nothing to print */
    if (printer->text == NULL || (c = *printer->text) == 0)
        return 0;

    /* the line starts: it is measured first, then its place is set */
    if (!printer->inLine)
    {
        printer->inLine = 1;
        u32 measure = text_measure_line(*printer);
        printer->y += measure + printer->lineGap;
        printer_start_line(printer, measure);
    }

    /* a command: its byte is the next one, and it runs at once */
    if (c == TEXT_COMMAND)
    {
        c = printer->text[1] | 0xFF00;
        printer->text += 2;
        text_run_command(printer, 0);
        return c;
    }

    /* a space moves on by the width of a space */
    if (c == ' ')
    {
        printer->x += printer->spaceWidth;
    }
    else
    {
        u32 *glyphs;
        u32 *set;
        u8 glyph;
        u8 width;
        u8 advance;

        /* a glyph from the second set takes two bytes */
        if (0xFF - c <= GLYPH_SET_LAST && (set = printer->font[0xFF - c]) != NULL)
        {
            c <<= 8;
            c |= *++printer->text;
            glyphs = set;
        }
        else
        {
            glyphs = printer->font[0];
        }

        /* the width is in the glyph's header; the advance is in its table */
        glyph = c;
        width = *glyphs;
        width >>= 4;
        width *= 4;
        advance = (glyphs[(glyph >> 3) + 1] >> ((glyph & 7) << 2)) & 0xF;
        advance++;

        u8 x = printer->x;

        /* in a fixed-width font the glyph is centred in its cell */
        if (!printer->proportional)
            x += (width - advance) / 2;

        text_draw_glyph(printer->tiles, printer->lineTiles, x, printer->y, glyphs, glyph, printer->colour,
                        printer->tall | (printer->wide << 1));

        /* the pen moves on by the gap, then by the advance or width */
        printer->x += printer->charGap;

        if (printer->proportional)
            printer->x += advance << printer->wide;
        else
            printer->x += width << printer->wide;
    }

    printer->text++;
    return c;
}

/* Runs a command of a text, whose byte (enum TextCommand) has just been read. measuring: nothing gets
 * aligned. */
void text_run_command(TextPrinter *printer, u32 measuring)
{
    u8 cmd = printer->text[-1];

    /* commands below the colours: the end of a line, or the game's own control codes */
    if (cmd < TEXT_CMD_COLOUR)
    {
        if ((cmd & 0x1F) == TEXT_CMD_END_LINE)
            printer->inLine = 0;
        else if (gTextControlHandler != NULL)
            gTextControlHandler(printer, measuring);
    }
    else if (cmd < TEXT_CMD_SIZE)
    {
        /* the colour is the base colour plus the command's number */
        printer->colour = printer->baseColour + (cmd & 0xF);
        if (printer->colour > TEXT_COLOUR_MAX)
            printer->colour = TEXT_COLOUR_MAX;
    }
    else if (cmd < TEXT_CMD_FONT)
    {
        u8 arg = cmd & 0xF;

        /* tall and wide letters, as the command's number says */
        if (arg < TEXT_CMD_ALIGN - TEXT_CMD_SIZE)
        {
            printer->tall = arg % 2;
            printer->wide = arg / 2;
        }
        else if (arg < TEXT_CMD_PROPORTIONAL - TEXT_CMD_SIZE)
        {
            /* the alignment only counts when the text is printed, not measured */
            if (!measuring)
            {
                u32 measure = text_measure_line(*printer);

                /* a new alignment: the line is placed again */
                if (printer->align != arg - 4)
                {
                    printer->align = arg - 4;
                    printer_start_line(printer, measure);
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
        /* the width of a space is the command's number */
        printer->spaceWidth = cmd;
    }
    else if (cmd < TEXT_CMD_LEFT)
    {
        /* the pen moves right, left, down or up by the command's number */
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

/* ==========================================================================
 * Measuring lines and blocks of text
 * ========================================================================== */

/* Measures the rest of a line: its size. The printer is a copy, so the
 * original one keeps its place. */
static u32 text_measure_line(TextPrinter printer)
{
    if (printer.text == NULL)
        return 0;

    /* the measure starts at the left edge */
    printer.x = 0;
    u32 maxRight = 0;
    u32 lineHeight = (**printer.font & 0xF) << 2;
    printer.inLine = 1;

    /* each character adds to the line; the line ends at its end code or at the end of the text */
    for (;;)
    {
        u8 ch = *printer.text;

        if (ch == 0 || !printer.inLine)
            return (lineHeight & 0xFFFF) | (maxRight << 16);

        /* commands run in the measure too, but print nothing */
        if (ch == TEXT_COMMAND)
        {
            printer.text += 2;
            text_run_command(&printer, 1);
            continue;
        }

        if (ch == ' ')
        {
            printer.x += printer.spaceWidth;
        }
        else
        {
            u32 *glyphs;

            /* a glyph of the second set takes two bytes */
            if (0xFF - ch <= GLYPH_SET_LAST && printer.font[0xFF - ch] != NULL)
            {
                printer.text++;
                glyphs = printer.font[0xFF - ch];
            }
            else
            {
                glyphs = printer.font[0];
            }

            u8 glyphHeader = glyphs[0];
            ch = *printer.text;
            u32 glyphH = (glyphHeader & 0xF) << 2;

            if (printer.tall)
                glyphH = ((glyphHeader & 0xF) << 2) * 2;

            /* the line is as high as its tallest glyph */
            if (lineHeight < glyphH)
                lineHeight = glyphH;

            printer.x += printer.charGap;

            /* a proportional font uses each glyph's own advance */
            if (printer.proportional)
            {
                u32 adv = ((glyphs[(ch >> 3) + 1] >> ((ch & 7) << 2)) & 0xF) + 1;

                printer.x += adv << printer.wide;
            }
            else
            {
                /* a fixed font: every glyph has the same width */
                u32 adv = (glyphHeader >> 4) << 2;

                printer.x += adv << printer.wide;
            }
        }

        printer.text++;

        /* the line's width is its rightmost point */
        if (maxRight < printer.x)
            maxRight = printer.x;
    }
}

/* Measures a text of several lines: the y of its end, and in the upper half its width with the right margin.
 * (0x20 is added to y meanwhile, so that it does not get negative.) */
u32 text_measure_block(TextPrinter printer)
{
    if (printer.text == NULL)
        return 0;

    printer.y += 32;
    u32 right = 0;
    u32 bottom = 0;
    u32 lineHeight = (**printer.font & 0xF) << 2;

    /* the rest of the first line comes first */
    if (printer.inLine)
    {
        printer.y -= text_measure_line(printer);
    }
    else
    {
        printer.inLine = 1;
    }

    /* each line adds its height; the end of the text ends the measure */
    for (;;)
    {
        u8 ch = *printer.text;

        if (right < printer.x)
            right = printer.x;

        /* a new line: below the last one, with the line gap */
        if (!printer.inLine)
        {
            printer.x = 0;
            printer.y += printer.lineGap + lineHeight;
            lineHeight = (**printer.font & 0xF) << 2;
            printer.inLine = 1;
        }

        if (bottom < printer.y + lineHeight)
            bottom = printer.y + lineHeight;

        /* the end of the text: the right margin is added to the width */
        if (ch == 0)
        {
            right += printer.rightMargin;
            bottom -= 32;
            return (bottom & 0xFFFF) | (right << 16);
        }

        if (ch == TEXT_COMMAND)
        {
            printer.text += 2;
            text_run_command(&printer, 1);
            continue;
        }

        if (ch == ' ')
        {
            printer.x += printer.spaceWidth;
        }
        else
        {
            u32 *glyphs;

            if (0xFF - ch <= GLYPH_SET_LAST && printer.font[0xFF - ch] != NULL)
            {
                printer.text++;
                glyphs = printer.font[0xFF - ch];
            }
            else
            {
                glyphs = printer.font[0];
            }

            u8 hdr = glyphs[0];
            ch = *printer.text;
            u32 glyphH = (hdr & 0xF) << 2;

            if (printer.tall)
                glyphH = ((hdr & 0xF) << 2) * 2;
            if (lineHeight < glyphH)
                lineHeight = glyphH;

            printer.x += printer.charGap;

            if (printer.proportional)
                printer.x += (((glyphs[(ch >> 3) + 1] >> ((ch & 7) << 2)) & 0xF) + 1) << printer.wide;
            else
                printer.x += (hdr >> 4) * ((printer.wide + 1) << 2);
        }

        printer.text++;
    }
}

/* ==========================================================================
 * Setting up a printer for a buffer
 * ========================================================================== */

/* Prepares a printer for a buffer of tiles, which has to be aligned to a tile (-1 if it is not). width: of a
 * line, in tiles. */
s32 text_printer_setup(TextPrinter *printer, void *buf, u32 width, u8 leftMargin, u8 rightMargin, u8 charGap,
                       s8 lineGap, u8 spaceWidth, u8 colour, u8 font)
{
    s32 ret;

    if (((u32)buf & 0x1F) == 0)
    {
        printer->tiles = buf;
        printer->lineTiles = width;
        printer->leftMargin = leftMargin;
        printer->rightMargin = rightMargin;
        printer->charGap = charGap;
        printer->lineGap = lineGap;
        printer->spaceWidth = spaceWidth;

        text_set_font(printer, font);
        printer->baseColour = colour;
        printer->colour = colour;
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

/* Starts a text at (x, y) and returns the previous one. */
void *text_set_string(TextPrinter *printer, u8 x, u8 y, void *text)
{
    void *oldText = printer->text;

    printer->x = x;
    printer->y = y;
    printer->text = text;
    printer->inLine = 0;
    return oldText;
}

static u32 text_set_font(TextPrinter *printer, u32 font)
{
    printer->font = gTextFonts[font];
    return 0;
}
