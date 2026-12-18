/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "struct/text_printer.h"

/* The text printer: draws strings glyph by glyph into tile buffers through the ARM routines of the
   IWRAM overlay (iwram_overlay), runs the text control codes and measures strings for alignment. */

extern void *gTextControlHandler;
extern u32 *gTextFonts;
u32 arc_tan2(s32 x, s32 y);
void cpu_set(const void *src, void *dst, u32 ctl);
void umull_high(void);

struct SoundVoiceFlags
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

/* TextPrinter.levels: command 0x2n sets cur = base + n (at most 14). */
struct TextLevels
{
    u8 base : 4;
    u8 cur : 4;
} __attribute__((packed));

/* TextPrinter.flags and .width as one u16 */
struct TextFlags16
{
    u16 lo6 : 6;
    u16 table : 4; // set by command 0x5n
    u16 hi6 : 6;
};

/* TextPrinter.width */
struct TextWidth
{
    u8 lo2 : 2;
    u8 tiles : 6; // line width in tiles
};

#define TEXT_ALIGN_LEFT   0
#define TEXT_ALIGN_CENTER 1
#define TEXT_ALIGN_RIGHT  2

#define TEXT_LEVELS(p) ((struct TextLevels *)&(p)->levels)
#define TEXT_FLAGS(p) ((struct TextFlags *)&(p)->flags)

void *memcpy(void *dst, const void *src, unsigned long n);
u32 text_measure_line(struct TextPrinter printer);
u32 text_set_font(u32 *p, u32 i);

extern u8 iwram_overlay[];
extern u32 gTextRoutines[];
/* Sets up the text printer: `fonts` becomes the font table (gTextFonts, command 0x4n picks
 * entry n) and the control-code handler (gTextControlHandler) is cleared. Without a buffer the 12
 * routines of the gTextRoutines table run from ROM (iwram_overlay); with one, the code from
 * iwram_overlay up to the end of this code (umull_high) is copied there and the table points at the copies.
 * Returns the end of the copy in the buffer, or NULL. */
u8 *text_printer_init(u8 *ramBuf, u32 *fonts)
{
    register u32 romBase asm("r4");
    register u32 routine asm("r0");
    u32 size;

    gTextFonts = fonts;
    gTextControlHandler = 0;
    if (ramBuf == 0)
    {
        gTextRoutines[0] = routine = (u32)iwram_overlay;
        gTextRoutines[1] = routine = (u32)(iwram_overlay + 0x1D4);
        gTextRoutines[2] = routine = (u32)(iwram_overlay + 0x45C);
        gTextRoutines[3] = routine = (u32)(iwram_overlay + 0x4F4);
        gTextRoutines[4] = routine = (u32)(iwram_overlay + 0x70);
        gTextRoutines[5] = routine = (u32)(iwram_overlay + 0x270);
        gTextRoutines[6] = routine = (u32)(iwram_overlay + 0x5D4);
        gTextRoutines[7] = routine = (u32)(iwram_overlay + 0x6D0);
        gTextRoutines[8] = routine = (u32)(iwram_overlay + 0x124);
        gTextRoutines[9] = routine = (u32)(iwram_overlay + 0x368);
        gTextRoutines[10] = routine = (u32)(iwram_overlay + 0x840);
        gTextRoutines[11] = routine = (u32)(iwram_overlay + 0x968);
        return 0;
    }
    romBase = (u32)iwram_overlay;
    size = (u32)umull_high - romBase;
    cpu_set((void *)romBase, ramBuf, (size << 10) >> 11);
    gTextRoutines[0] = (u32)ramBuf;
    routine = (u32)(iwram_overlay + 0x1D4);
    gTextRoutines[1] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x45C);
    gTextRoutines[2] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x4F4);
    gTextRoutines[3] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x70);
    gTextRoutines[4] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x270);
    gTextRoutines[5] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x5D4);
    gTextRoutines[6] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x6D0);
    gTextRoutines[7] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x124);
    gTextRoutines[8] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x368);
    gTextRoutines[9] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x840);
    gTextRoutines[10] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x968);
    romBase -= routine;
    romBase = (u32)ramBuf - romBase;
    gTextRoutines[11] = romBase;
    return ramBuf + size;
}

/* Draws glyph `ch` of `font` at (x, y - height) into the tile buffer `dst` (pitch in tiles), as
   text_draw_glyph does; text_print_char has it inlined. */
static inline void glyph_draw(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, u8 ch, u32 color, u8 flags)
{
    u8 hdr;
    u32 w;
    register u32 width asm("r10");
    u32 shift;

    hdr = (u8)*font;
    w = hdr & 0xF;
    width = w << 2;
    font += 0x21 + ch * (hdr >> 4) * w;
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
    ((void (*)(u32 *, u32, u32, u32, u32, u32 *, u32))gTextRoutines[((flags << 2) | ((hdr & 0xF0) - 0x20)) >> 2])(dst, width, color, shift << 2, pitch, font, 0x11111111);
}

void text_run_command(struct TextPrinter *printer, u32 noScan);
u32 text_print_char(struct TextPrinter *printer)
{
    u16 c;

    if (printer->text == NULL || (c = *(u8 *)printer->text) == 0)
        return 0;
    if (!TEXT_FLAGS(printer)->bit5)
    {
        struct TextPrinter copy;
        u32 measure;

        TEXT_FLAGS(printer)->bit5 = 1;
        memcpy(&copy, printer, 0x14);
        measure = ((u32 (*)(struct TextPrinter))text_measure_line)(copy);
        printer->y += measure + ((struct { s8 lo : 4; s8 hi : 4; } *)&printer->unk10)->hi;
        switch ((u32)TEXT_FLAGS(printer)->align)
        {
        case TEXT_ALIGN_LEFT:
            printer->x = printer->leftMargin;
            break;
        case TEXT_ALIGN_CENTER:
            printer->x = (((printer->width >> 2) << 3) + printer->leftMargin - printer->rightMargin - (measure >> 16)) >> 1;
            break;
        case TEXT_ALIGN_RIGHT:
            printer->x = ((printer->width >> 2) << 3) - printer->rightMargin - (measure >> 16);
            break;
        }
    }
    if (c == 0xFF)
    {
        c = ((u8 *)printer->text)[1] | 0xFF00;
        printer->text = (u8 *)printer->text + 2;
        text_run_command(printer, 0);
        return c;
    }
    if (c == 0x20)
    {
        printer->x += (u32)(*(u16 *)&printer->flags << 22) >> 28;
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

        if (0xFF - c <= 5 && (g = ((u32 **)printer->font)[0xFF - c]) != NULL)
        {
            c = ((u8)c << 8) | *(u8 *)++printer->text;
            glyphs = g;
        }
        else
            glyphs = ((u32 **)printer->font)[0];
        ch = c;
        hdr = (u8)glyphs[0];
        wadv = (hdr >> 4) << 2;
        adv = ((u8)(glyphs[(ch >> 3) + 1] >> ((ch & 7) << 2)) & 0xF) + 1;
        x = printer->x;
        if (!TEXT_FLAGS(printer)->bit4)
            x = (u8)(x + (wadv - adv) / 2);
        glyph_draw((u32 *)printer->unk0, printer->width >> 2, x, printer->y, glyphs, ch, printer->levels >> 4,
                   TEXT_FLAGS(printer)->bit0 | (TEXT_FLAGS(printer)->bit1 << 1));
        printer->x += ((struct TextLevels *)&printer->unk10)->base;
        if (TEXT_FLAGS(printer)->bit4)
            printer->x += adv << TEXT_FLAGS(printer)->bit1;
        else
            printer->x += wadv << TEXT_FLAGS(printer)->bit1;
    }
    printer->text = (u8 *)printer->text + 1;
    return c;
}

/* Runs the text command byte just read (text[-1]):
     0x00       end: clear flags bit 5      0x01-0x1F  control code for the installed handler
     0x2n       levels.cur = base + n       0x30-0x33  flags bits 0-1 = n
     0x34-0x36  align the line left/center/right (measures it with text_measure_line unless noScan)
     0x37-0x38  flags bit 4 = n & 1         0x4n       use font n
     0x5n       flags16.table = n           0x60-0xDF  move the cursor right/left/down/up by 1-32 */
void text_run_command(struct TextPrinter *printer, u32 noScan)
{
    u8 cmd = ((u8 *)printer->text)[-1];

    if (cmd < 0x20)
    {
        if ((cmd & 0x1F) == 0)
            TEXT_FLAGS(printer)->bit5 = 0;
        else if (gTextControlHandler != NULL)
            ((void (*)(struct TextPrinter *, u32))gTextControlHandler)(printer, noScan);
    }
    else if (cmd < 0x30)
    {
        TEXT_LEVELS(printer)->cur = TEXT_LEVELS(printer)->base + (cmd & 0xF);
        if (TEXT_LEVELS(printer)->cur > 14)
            TEXT_LEVELS(printer)->cur = 14;
    }
    else if (cmd < 0x40)
    {
        u8 arg = cmd & 0xF;

        if (arg < 4)
        {
            u32 bit = 1;

            TEXT_FLAGS(printer)->bit0 = arg & bit;
            bit = arg;
            TEXT_FLAGS(printer)->bit1 = bit >> 1;
        }
        else if (arg < 7)
        {
            if (noScan == 0)
            {
                struct TextPrinter copy;
                u32 measure;

                // Measure the rest of the line on a copy; its width in pixels is the upper half.
                memcpy(&copy, printer, 0x14);
                measure = ((u32 (*)(struct TextPrinter))text_measure_line)(copy);
                if (TEXT_FLAGS(printer)->align != arg - 4)
                {
                    TEXT_FLAGS(printer)->align = arg - 4;
                    switch ((u32)TEXT_FLAGS(printer)->align)
                    {
                    case TEXT_ALIGN_LEFT:
                        printer->x = printer->leftMargin;
                        break;
                    case TEXT_ALIGN_CENTER:
                        printer->x = (((printer->width >> 2) << 3) + printer->leftMargin - printer->rightMargin - (measure >> 16)) >> 1;
                        break;
                    case TEXT_ALIGN_RIGHT:
                        printer->x = ((printer->width >> 2) << 3) - printer->rightMargin - (measure >> 16);
                        break;
                    }
                }
            }
        }
        else if (arg < 9)
        {
            TEXT_FLAGS(printer)->bit4 = arg;
        }
    }
    else if (cmd < 0x50)
    {
        text_set_font((u32 *)printer, cmd & 0xF);
    }
    else if (cmd < 0x60)
    {
        ((struct TextFlags16 *)&printer->flags)->table = cmd & 0xF;
    }
    else if (cmd < 0x80)
    {
        printer->x += cmd - 0x5F;
    }
    else if (cmd < 0xA0)
    {
        printer->x -= cmd - 0x7F;
    }
    else if (cmd < 0xC0)
    {
        printer->y += cmd - 0x9F;
    }
    else if (cmd < 0xE0)
    {
        printer->y -= cmd - 0xBF;
    }
}

/* Measures a text run without drawing it, for alignment: returns the tallest glyph height in the low 16 bits and
 * the widest x reached in the high 16 bits. Stops at the 0 terminator, or when a command clears bit5 (the line
 * ends). Works on a copy of the printer, so the caller's position is left alone. */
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
    lineHeight = (**(u32 **)printer.font & 0xF) << 2;
    TEXT_FLAGS(&printer)->bit5 = 1;
    for (;;)
    {
        ch = *(u8 *)printer.text;
        if (ch == 0 || !TEXT_FLAGS(&printer)->bit5)
            return (lineHeight & 0xFFFF) | (maxRight << 16);
        if (ch == 0xFF)
        {
            printer.text = (u8 *)printer.text + 2;
            text_run_command(&printer, 1);
            continue;
        }
        if (ch == 0x20)
        {
            printer.x += (u32)(*(u16 *)&printer.flags << 22) >> 28;
        }
        else
        {
            if (0xFF - ch <= 5 && ((u32 **)printer.font)[0xFF - ch] != NULL)
            {
                printer.text = (u8 *)printer.text + 1;
                glyphs = ((u32 **)printer.font)[0xFF - ch];
            }
            else
            {
                glyphs = ((u32 **)printer.font)[0];
            }
            glyphHeader = glyphs[0];
            ch = *(u8 *)printer.text;
            glyphH = (glyphHeader & 0xF) << 2;
            if (TEXT_FLAGS(&printer)->bit0)
                glyphH = (glyphHeader & 0xF) << 3;
            if (lineHeight < glyphH)
                lineHeight = glyphH;
            printer.x += ((struct TextLevels *)&printer.unk10)->base;
            if (TEXT_FLAGS(&printer)->bit4)
            {
                u32 adv = ((glyphs[(ch >> 3) + 1] >> ((ch & 7) * 4)) & 0xF) + 1;
                printer.x += adv << TEXT_FLAGS(&printer)->bit1;
            }
            else
            {
                u32 adv = (glyphHeader >> 4) << 2;
                printer.x += adv << TEXT_FLAGS(&printer)->bit1;
            }
        }
        printer.text = (u8 *)printer.text + 1;
        if (maxRight < printer.x)
            maxRight = printer.x;
    }
}

/* Measures a text block the way text_measure_line does, but across line breaks: each new line starts at
 * x 0 below the previous one (the line spacing comes from the printer's levels). Returns the
 * block's bottom in the low 16 bits and its right edge (plus the right margin) in the high 16,
 * with the 0x20 of the first line removed again. */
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
    lineHeight = (**(u32 **)printer.font & 0xF) << 2;
    if (TEXT_FLAGS(&printer)->bit5)
    {
        struct TextPrinter copy;

        memcpy(&copy, &printer, 0x14);
        printer.y -= text_measure_line(copy);
    }
    else
    {
        TEXT_FLAGS(&printer)->bit5 = 1;
    }
    for (;;)
    {
        ch = *(u8 *)printer.text;
        if (right < printer.x)
            right = printer.x;
        if (!TEXT_FLAGS(&printer)->bit5)
        {
            printer.x = 0;
            printer.y += ((struct { s8 lo : 4; s8 hi : 4; } *)&printer.unk10)->hi + lineHeight;
            lineHeight = (**(u32 **)printer.font & 0xF) << 2;
            TEXT_FLAGS(&printer)->bit5 = 1;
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
            printer.text = (u8 *)printer.text + 2;
            text_run_command(&printer, 1);
            continue;
        }
        if (ch == 0x20)
        {
            printer.x += (u32)(*(u16 *)&printer.flags << 22) >> 28;
        }
        else
        {
            if (0xFF - ch <= 5 && ((u32 **)printer.font)[0xFF - ch] != NULL)
            {
                printer.text = (u8 *)printer.text + 1;
                glyphs = ((u32 **)printer.font)[0xFF - ch];
            }
            else
            {
                glyphs = ((u32 **)printer.font)[0];
            }
            hdr = glyphs[0];
            ch = *(u8 *)printer.text;
            glyphH = (hdr & 0xF) << 2;
            if (TEXT_FLAGS(&printer)->bit0)
                glyphH = (hdr & 0xF) << 3;
            if (lineHeight < glyphH)
                lineHeight = glyphH;
            printer.x += ((struct TextLevels *)&printer.unk10)->base;
            if (TEXT_FLAGS(&printer)->bit4)
                printer.x += (((glyphs[(ch >> 3) + 1] >> ((ch & 7) * 4)) & 0xF) + 1) << TEXT_FLAGS(&printer)->bit1;
            else
                printer.x += (hdr >> 4) * ((TEXT_FLAGS(&printer)->bit1 + 1) << 2);
        }
        printer.text = (u8 *)printer.text + 1;
    }
}

/* Stores font table entry `font` (from gTextFonts) in the text printer's font word (printer[1]). Returns 0. */
u32 text_set_font(u32 *printer, u32 font)
{
    printer[1] = gTextFonts[font];
    return 0;
}

/* Starts a new string in a text printer: sets its cursor to (x, y), points it at text, clears the
 * flag bit 5 and returns the previous string pointer. */
void *text_set_string(struct TextPrinter *printer, u8 x, u8 y, void *text)
{
    void *oldText = printer->text;
    printer->x = x;
    printer->y = y;
    printer->text = text;
    ((struct SoundVoiceFlags *)&printer->flags)->bit5 = 0;
    return oldText;
}

/* Packs lo into bits 0-3 and hi into bits 4-7 of a byte. */
static inline u8 pack_nibbles(u32 lo, u32 hi, u32 mask)
{
    u32 upper = hi << 4;

    return (lo & mask) | upper;
}

/* Sets the spacing byte unk10: dx (pixels added after each glyph) in the low nibble and the
 * signed line spacing dy in the high one. */
static inline void set_spacing(struct TextPrinter *printer, s16 dx, u8 dy, u32 mask)
{
    printer->unk10 = pack_nibbles(dx, (s8)dy, mask);
}

/* Sets the spacing, the glyph table and the font of a text printer. */
static inline void set_font(struct TextPrinter *printer, s16 dx, u8 dy, u8 table, u8 font, u32 mask)
{
    set_spacing(printer, dx, dy, mask);
    ((struct TextFlags16 *)&printer->flags)->table = table;
    text_set_font((u32 *)printer, font);
}

/* Sets up a text printer on a 32-byte aligned buffer: line width, margins, spacing, flag table,
 * font and levels. Returns 0, or -1 when buf is not aligned. */
s32 text_printer_setup(struct TextPrinter *printer, u32 buf, u32 width, u8 leftMargin, u8 rightMargin, u8 lo, u8 hi, u8 table, u8 level, u8 font)
{
    s32 ret;
    u32 mask;

    if ((buf & 0x1F) == 0)
    {
        printer->unk0 = buf;
        ((struct TextWidth *)&printer->width)->tiles = width;
        printer->leftMargin = leftMargin;
        printer->rightMargin = rightMargin;
        mask = 0xF;
        set_font(printer, lo, hi, table, font, mask);
        printer->levels = pack_nibbles(level, level, mask);
        TEXT_FLAGS(printer)->bit0 = 0;
        TEXT_FLAGS(printer)->bit1 = 0;
        TEXT_FLAGS(printer)->align = TEXT_ALIGN_LEFT;
        TEXT_FLAGS(printer)->bit4 = 1;
        ret = 0;
    }
    else
    {
        ret = -1;
    }
    return ret;
}

void text_draw_glyph(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, u8 ch, u32 color, u8 flags)
{
    u8 hdr;
    u8 w;
    u32 shift;
    u8 wb;

    hdr = *font;
    w = hdr & 0xF;
    wb = w << 2;
    font += 0x21 + ch * (hdr >> 4) * w;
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
    ((void (*)(u32 *, u32, u32, u32, u32, u32 *, u32))gTextRoutines[((flags << 2) | ((hdr & 0xF0) - 0x20)) >> 2])(dst, wb, color, shift << 2, pitch, font, 0x11111111);
}

/* Installs fn as the text printer's control-code handler (gTextControlHandler, called for bytes 0x01-0x1F). */
void text_set_control_handler(void *fn)
{
    gTextControlHandler = fn;
}
