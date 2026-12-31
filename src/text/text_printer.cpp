/* agbcc: -fno-builtin */
/* The text printer: draws texts glyph by glyph into a buffer of tiles with the routines in
 * text/glyph_routines.s, runs the commands in them and measures them. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "text/text_printer.h"

extern void (*gTextControlHandler)(struct TextPrinter *printer, u32 measuring);
extern u32 **const *gTextFonts;

/* The routines that draw a glyph: for the widths of 8, 12 and 16 pixels each a plain, a tall, a wide and a
 * big one */
extern u32 gTextRoutines[];

typedef void (*GlyphRoutine)(u32 *dst, u32 height, u32 color, u32 shift, u32 nextRow, u32 *bitmap, u32 mask);

static u32 glyph_width(const u32 *font)
{
    u8 size = *font;

    return (size >> 4) << 2;
}

static u32 text_measure_line(struct TextPrinter printer);
static u32 text_set_font(struct TextPrinter *printer, u32 font);

/* Sets the fonts and prepares the routines that draw glyphs. With a buffer they are copied there (it lies in
 * the fast RAM), and the end of the copy is returned; without one they run in the ROM. */
u8 *text_printer_init(u8 *ramBuf, u32 **const *fonts)
{
    u32 romBase;
    u32 size;

    gTextFonts = fonts;
    gTextControlHandler = NULL;

    if (ramBuf == NULL)
    {
        gTextRoutines[0] = (u32)glyph_routines; /* glyph_draw_8 */
        gTextRoutines[1] = (u32)glyph_draw_8_tall;
        gTextRoutines[2] = (u32)glyph_draw_8_wide;
        gTextRoutines[3] = (u32)glyph_draw_8_big;

        gTextRoutines[4] = (u32)glyph_draw_12;
        gTextRoutines[5] = (u32)glyph_draw_12_tall;
        gTextRoutines[6] = (u32)glyph_draw_12_wide;
        gTextRoutines[7] = (u32)glyph_draw_12_big;

        gTextRoutines[8] = (u32)glyph_draw_16;
        gTextRoutines[9] = (u32)glyph_draw_16_tall;
        gTextRoutines[10] = (u32)glyph_draw_16_wide;
        gTextRoutines[11] = (u32)glyph_draw_16_big;
        return NULL;
    }

    romBase = glyph_routines;
    size = glyph_routines_end - romBase;
    CpuCopy16((void *)romBase, ramBuf, size);

    gTextRoutines[0] = (u32)ramBuf;
    gTextRoutines[1] = (u32)ramBuf - (romBase - (u32)glyph_draw_8_tall);
    gTextRoutines[2] = (u32)ramBuf - (romBase - (u32)glyph_draw_8_wide);
    gTextRoutines[3] = (u32)ramBuf - (romBase - (u32)glyph_draw_8_big);

    gTextRoutines[4] = (u32)ramBuf - (romBase - (u32)glyph_draw_12);
    gTextRoutines[5] = (u32)ramBuf - (romBase - (u32)glyph_draw_12_tall);
    gTextRoutines[6] = (u32)ramBuf - (romBase - (u32)glyph_draw_12_wide);
    gTextRoutines[7] = (u32)ramBuf - (romBase - (u32)glyph_draw_12_big);

    gTextRoutines[8] = (u32)ramBuf - (romBase - (u32)glyph_draw_16);
    gTextRoutines[9] = (u32)ramBuf - (romBase - (u32)glyph_draw_16_tall);
    gTextRoutines[10] = (u32)ramBuf - (romBase - (u32)glyph_draw_16_wide);
    gTextRoutines[11] = (u32)ramBuf - (romBase - (u32)glyph_draw_16_big);

    return ramBuf + size;
}

/* Sets what runs the commands 0x01-0x1F. */
void text_set_control_handler(void (*fn)(struct TextPrinter *printer, u32 measuring))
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
static void printer_start_line(struct TextPrinter *printer, u32 textWidth)
{
    switch ((u32)printer->align)
    {
    case TEXT_ALIGN_LEFT:
        printer->x = printer->leftMargin;
        break;
    case TEXT_ALIGN_CENTER:
        printer->x =
            ((printer->lineTiles << 3) + printer->leftMargin - printer->rightMargin - (textWidth >> 16)) >> 1;
        break;
    case TEXT_ALIGN_RIGHT:
        printer->x = (printer->lineTiles << 3) - printer->rightMargin - (textWidth >> 16);
        break;
    }
}

/* Prints the next character or runs the next command and returns it (a command as 0xFF00 | command, 0 at the
 * end). At the start of a line it is measured and aligned; y is where its glyphs end. */
u16 text_print_char(struct TextPrinter *printer)
{
    u16 c;

    if (printer->text == NULL || (c = *printer->text) == 0)
        return 0;

    if (!printer->inLine)
    {
        u32 measure;

        printer->inLine = 1;
        measure = text_measure_line(*printer);
        printer->y += measure + printer->lineGap;

        printer_start_line(printer, measure);
    }

    if (c == TEXT_COMMAND)
    {
        c = printer->text[1] | 0xFF00;
        printer->text = printer->text + 2;
        text_run_command(printer, 0);
        return c;
    }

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
        u8 x;

        if (0xFF - c <= GLYPH_SET_LAST && (set = printer->font[0xFF - c]) != NULL)
        {
            c = ((u8)c << 8) | *++printer->text;
            glyphs = set;
        }
        else
        {
            glyphs = printer->font[0];
        }

        glyph = c;
        width = glyph_width(glyphs);
        advance = (glyphs[(glyph >> 3) + 1] >> ((glyph & 7) << 2)) & 0xF;
        advance = advance + 1;

        x = printer->x;

        if (!printer->proportional)
            x += (width - advance) / 2;
        text_draw_glyph(printer->tiles, printer->lineTiles, x, printer->y, glyphs, glyph, printer->colour,
                        printer->tall | (printer->wide << 1));
        printer->x += printer->charGap;

        if (printer->proportional)
            printer->x += advance << printer->wide;
        else
            printer->x += width << printer->wide;
    }

    printer->text = printer->text + 1;
    return c;
}

/* Runs a command of a text, whose byte (enum TextCommand) has just been read. measuring: nothing gets
 * aligned. */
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
        printer->colour = printer->baseColour + (cmd & 0xF);
        if (printer->colour > TEXT_COLOUR_MAX)
            printer->colour = TEXT_COLOUR_MAX;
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
                u32 measure;

                measure = text_measure_line(*printer);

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
        printer->spaceWidth = cmd;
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

/* Measures the rest of a line: its size. The printer is a copy, so the
 * original one keeps its place. */
static u32 text_measure_line(struct TextPrinter printer)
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
    lineHeight = (**printer.font & 0xF) << 2;
    printer.inLine = 1;

    for (;;)
    {
        ch = *printer.text;
        if (ch == 0 || !printer.inLine)
            return (lineHeight & 0xFFFF) | (maxRight << 16);
        if (ch == TEXT_COMMAND)
        {
            printer.text = printer.text + 2;
            text_run_command(&printer, 1);
            continue;
        }

        if (ch == ' ')
        {
            printer.x += printer.spaceWidth;
        }
        else
        {
            if (0xFF - ch <= GLYPH_SET_LAST && printer.font[0xFF - ch] != NULL)
            {
                printer.text = printer.text + 1;
                glyphs = printer.font[0xFF - ch];
            }
            else
            {
                glyphs = printer.font[0];
            }

            glyphHeader = glyphs[0];
            ch = *printer.text;
            glyphH = (glyphHeader & 0xF) << 2;

            if (printer.tall)
                glyphH = ((glyphHeader & 0xF) << 2) * 2;
            if (lineHeight < glyphH)
                lineHeight = glyphH;

            printer.x += printer.charGap;

            if (printer.proportional)
            {
                u32 adv = ((glyphs[(ch >> 3) + 1] >> ((ch & 7) << 2)) & 0xF) + 1;

                printer.x += adv << printer.wide;
            }
            else
            {
                u32 adv = (glyphHeader >> 4) << 2;

                printer.x += adv << printer.wide;
            }
        }

        printer.text = printer.text + 1;
        if (maxRight < printer.x)
            maxRight = printer.x;
    }
}

/* Measures a text of several lines: the y of its end, and in the upper half its width with the right margin.
 * (0x20 is added to y meanwhile, so that it does not get negative.) */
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

    printer.y += 32;
    right = 0;
    bottom = 0;
    lineHeight = (**printer.font & 0xF) << 2;

    if (printer.inLine)
    {
        printer.y -= text_measure_line(printer);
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
            printer.y += printer.lineGap + lineHeight;
            lineHeight = (**printer.font & 0xF) << 2;
            printer.inLine = 1;
        }

        if (bottom < printer.y + lineHeight)
            bottom = printer.y + lineHeight;

        if (ch == 0)
        {
            right += printer.rightMargin;
            bottom -= 32;
            return (bottom & 0xFFFF) | (right << 16);
        }

        if (ch == TEXT_COMMAND)
        {
            printer.text = printer.text + 2;
            text_run_command(&printer, 1);
            continue;
        }

        if (ch == ' ')
        {
            printer.x += printer.spaceWidth;
        }
        else
        {
            if (0xFF - ch <= GLYPH_SET_LAST && printer.font[0xFF - ch] != NULL)
            {
                printer.text = printer.text + 1;
                glyphs = printer.font[0xFF - ch];
            }
            else
            {
                glyphs = printer.font[0];
            }

            hdr = glyphs[0];
            ch = *printer.text;
            glyphH = (hdr & 0xF) << 2;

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

        printer.text = printer.text + 1;
    }
}

/* Prepares a printer for a buffer of tiles, which has to be aligned to a tile (-1 if it is not). width: of a
 * line, in tiles. */
s32 text_printer_setup(struct TextPrinter *printer, void *buf, u32 width, u8 leftMargin, u8 rightMargin,
                       u8 charGap, s8 lineGap, u8 spaceWidth, u8 colour, u8 font)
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
void *text_set_string(struct TextPrinter *printer, u8 x, u8 y, void *text)
{
    void *oldText = printer->text;

    printer->x = x;
    printer->y = y;
    printer->text = text;
    printer->inLine = 0;

    return oldText;
}

static u32 text_set_font(struct TextPrinter *printer, u32 font)
{
    printer->font = gTextFonts[font];
    return 0;
}
