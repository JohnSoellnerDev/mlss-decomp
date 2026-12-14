/* agbcc: -funroll-loops -fno-builtin */
#include "global.h"
#include "ram_routines.h"

extern void *gUnk_03001074;
extern u32 *gUnk_03001070;
u32 arc_tan2(s32 x, s32 y);
void cpu_set(const void *src, void *dst, u32 ctl);
void thunk_set_r0_91_jump(void);

/* A text printer (the "voice"/"track" names here are an older guess at sound code): reads a byte
   string from `text` and draws it glyph by glyph; command bytes are handled by track_command, and
   control codes 0x01-0x1F by the handler set_03001074 installs (text_stream_step). */
struct TextPrinter
{
    u32 unk0;
    u32 font;       // set by command 0x4n: entry n of the table driver_tables_init was given
    void *text;     // the next byte to read
    u8 x;           // cursor, in pixels
    u8 y;
    u8 leftMargin;  // pixels
    u8 rightMargin; // pixels
    u8 unk10;
    u8 levels;      // struct TextLevels
    u8 flags;       // struct TextFlags
    u8 width;       // bits 2-7: line width in tiles
};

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

/* TextPrinter.flags */
struct TextFlags
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 align : 2; // TEXT_ALIGN_*
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi2 : 2;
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
u32 track_scan(struct TextPrinter printer);
u32 load_table_03001070(u32 *p, u32 i);

/* Copies the RAM routine block (iwram_fill up to iwram_sqrt) into the heap block at buf, 4-byte aligned, and
 * points gMemRoutines at the copy. Returns the first byte after the copy. Without a block, gMemRoutines is
 * set to the original iwram_fill and it returns 0. */
u8 *mem_routines_init(u8 *buf)
{
    u8 *copy;
    u32 routineSize;
    u32 routineStart;

    if (buf == 0)
    {
        gMemRoutines = iwram_fill;
        return 0;
    }
    copy = (u8 *)(((u32)buf + 3) & -4);
    routineStart = (u32)iwram_fill;
    routineSize = (u32)iwram_sqrt - routineStart;
    cpu_set(iwram_fill, copy, (routineSize << 10) >> 11);
    gMemRoutines = copy;
    copy += routineSize;
    return copy;
}

/* Reads the current scanline (REG_VCOUNT, 0-159 are drawn lines) into *scanline and returns it. */
u8 vcount_store(u8 *scanline)
{
    *scanline = REG_VCOUNT;
    return *scanline;
}

/* Angle from (dx, dy) as one byte: 0-255 is a full turn, from arc_tan2 shifted down to its top 8 bits. */
u32 atan2_angle(s16 dx, s16 dy)
{
    return (arc_tan2(dx, dy) << 16) >> 24;
}

/* Copies the math routines (sqrt through the sine tables) from ROM into IWRAM at buf, 4-byte aligned,
 * and points gMathRoutines at the copy. Returns the first byte after the copy, or 0 when buf is NULL
 * (then the routines stay in ROM). */
u8 *math_routines_init(u8 *buf)
{
    u8 *dst;
    u32 blockSize;
    u32 sqrtStart;

    if (buf == 0)
    {
        gMathRoutines = iwram_sqrt;
        return 0;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    sqrtStart = (u32)iwram_sqrt;
    blockSize = (u32)gSineTable - sqrtStart;
    cpu_set(iwram_sqrt, dst, ((blockSize << 9) >> 11) | 0x04000000);
    gMathRoutines = dst;
    dst += blockSize;
    return dst;
}

extern u8 iwram_overlay[];
extern u32 gUnk_03001040[];
/* Sets up the text printer: `fonts` becomes the font table (gUnk_03001070, command 0x4n picks
 * entry n) and the control-code handler (gUnk_03001074) is cleared. Without a buffer the 12
 * routines of the gUnk_03001040 table run from ROM (iwram_overlay); with one, the code from
 * iwram_overlay up to the end of this code (thunk_set_r0_91_jump) is copied there and the table points at the copies.
 * Returns the end of the copy in the buffer, or NULL. */
u8 *driver_tables_init(u8 *ramBuf, u32 *fonts)
{
    register u32 romBase asm("r4");
    register u32 routine asm("r0");
    u32 size;

    gUnk_03001070 = fonts;
    gUnk_03001074 = 0;
    if (ramBuf == 0)
    {
        gUnk_03001040[0] = routine = (u32)iwram_overlay;
        gUnk_03001040[1] = routine = (u32)(iwram_overlay + 0x1D4);
        gUnk_03001040[2] = routine = (u32)(iwram_overlay + 0x45C);
        gUnk_03001040[3] = routine = (u32)(iwram_overlay + 0x4F4);
        gUnk_03001040[4] = routine = (u32)(iwram_overlay + 0x70);
        gUnk_03001040[5] = routine = (u32)(iwram_overlay + 0x270);
        gUnk_03001040[6] = routine = (u32)(iwram_overlay + 0x5D4);
        gUnk_03001040[7] = routine = (u32)(iwram_overlay + 0x6D0);
        gUnk_03001040[8] = routine = (u32)(iwram_overlay + 0x124);
        gUnk_03001040[9] = routine = (u32)(iwram_overlay + 0x368);
        gUnk_03001040[10] = routine = (u32)(iwram_overlay + 0x840);
        gUnk_03001040[11] = routine = (u32)(iwram_overlay + 0x968);
        return 0;
    }
    romBase = (u32)iwram_overlay;
    size = (u32)thunk_set_r0_91_jump - romBase;
    cpu_set((void *)romBase, ramBuf, (size << 10) >> 11);
    gUnk_03001040[0] = (u32)ramBuf;
    routine = (u32)(iwram_overlay + 0x1D4);
    gUnk_03001040[1] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x45C);
    gUnk_03001040[2] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x4F4);
    gUnk_03001040[3] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x70);
    gUnk_03001040[4] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x270);
    gUnk_03001040[5] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x5D4);
    gUnk_03001040[6] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x6D0);
    gUnk_03001040[7] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x124);
    gUnk_03001040[8] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x368);
    gUnk_03001040[9] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x840);
    gUnk_03001040[10] = (u32)ramBuf - (romBase - routine);
    routine = (u32)(iwram_overlay + 0x968);
    romBase -= routine;
    romBase = (u32)ramBuf - romBase;
    gUnk_03001040[11] = romBase;
    return ramBuf + size;
}

/* Draws glyph `ch` of `font` at (x, y - height) into the tile buffer `dst` (pitch in tiles), as
   psg_wave_setup does; track_run has it inlined. */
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
    ((void (*)(u32 *, u32, u32, u32, u32, u32 *, u32))gUnk_03001040[((flags << 2) | ((hdr & 0xF0) - 0x20)) >> 2])(dst, width, color, shift << 2, pitch, font, 0x11111111);
}

void track_command(struct TextPrinter *printer, u32 noScan);
u32 track_run(struct TextPrinter *printer)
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
        measure = ((u32 (*)(struct TextPrinter))track_scan)(copy);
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
        track_command(printer, 0);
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
     0x34-0x36  align the line left/center/right (measures it with track_scan unless noScan)
     0x37-0x38  flags bit 4 = n & 1         0x4n       use font n
     0x5n       flags16.table = n           0x60-0xDF  move the cursor right/left/down/up by 1-32 */
void track_command(struct TextPrinter *printer, u32 noScan)
{
    u8 cmd = ((u8 *)printer->text)[-1];

    if (cmd < 0x20)
    {
        if ((cmd & 0x1F) == 0)
            TEXT_FLAGS(printer)->bit5 = 0;
        else if (gUnk_03001074 != NULL)
            ((void (*)(struct TextPrinter *, u32))gUnk_03001074)(printer, noScan);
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
                measure = ((u32 (*)(struct TextPrinter))track_scan)(copy);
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
        load_table_03001070((u32 *)printer, cmd & 0xF);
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
u32 track_scan(struct TextPrinter printer)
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
            track_command(&printer, 1);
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

/* Measures a text block the way track_scan does, but across line breaks: each new line starts at
 * x 0 below the previous one (the line spacing comes from the printer's levels). Returns the
 * block's bottom in the low 16 bits and its right edge (plus the right margin) in the high 16,
 * with the 0x20 of the first line removed again. */
u32 track_voice_step(struct TextPrinter printer)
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
        printer.y -= track_scan(copy);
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
            track_command(&printer, 1);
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

/* Stores font table entry `font` (from gUnk_03001070) in the text printer's font word (printer[1]). Returns 0. */
u32 load_table_03001070(u32 *printer, u32 font)
{
    printer[1] = gUnk_03001070[font];
    return 0;
}

/* Starts a new string in a text printer: sets its cursor to (x, y), points it at text, clears the
 * flag bit 5 and returns the previous string pointer. */
void *voice_set_data_ptr(struct TextPrinter *printer, u8 x, u8 y, void *text)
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
    load_table_03001070((u32 *)printer, font);
}

/* Sets up a text printer on a 32-byte aligned buffer: line width, margins, spacing, flag table,
 * font and levels. Returns 0, or -1 when buf is not aligned. */
s32 voice_setup_params(struct TextPrinter *printer, u32 buf, u32 width, u8 leftMargin, u8 rightMargin, u8 lo, u8 hi, u8 table, u8 level, u8 font)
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

void psg_wave_setup(u32 *dst, s32 pitch, u32 x, u32 y, u32 *font, u8 ch, u32 color, u8 flags)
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
    ((void (*)(u32 *, u32, u32, u32, u32, u32 *, u32))gUnk_03001040[((flags << 2) | ((hdr & 0xF0) - 0x20)) >> 2])(dst, wb, color, shift << 2, pitch, font, 0x11111111);
}

/* Installs fn as the text printer's control-code handler (gUnk_03001074, called for bytes 0x01-0x1F). */
void set_03001074(void *fn)
{
    gUnk_03001074 = fn;
}

#define MT_N 624
#define MT_M 397
#define MT_MATRIX_A 0x9908B0DF
#define MT_UPPER_MASK 0x80000000
#define MT_LOWER_MASK 0x7FFFFFFF
#define MT_MIXBITS(u, v) (((u) & MT_UPPER_MASK) | ((v) & MT_LOWER_MASK))
#define MT_TWIST(u, v) ((MT_MIXBITS(u, v) >> 1) ^ ((v) & 1 ? MT_MATRIX_A : 0))
#define MT_TEMPERING_MASK_B 0x9D2C5680
#define MT_TEMPERING_MASK_C 0xEFC60000

/* Mersenne Twister (MT19937) generator state. */
struct Mt19937
{
    u32 state[MT_N];
    s32 left;               /* words left before the state is regenerated */
    u32 *next;              /* next state word to temper and return */
};

/* The game's random number generator. */
extern struct Mt19937 *gUnk_03001078;


/*
 * Returns the next 32-bit random number of the Mersenne Twister (MT19937),
 * regenerating all MT_N state words first once they are used up.
 * (The dead "= 0" initializers keep each mask inside its loop.)
 */
u32 mt19937_next(void)
{
    u32 y;
    u32 *word = gUnk_03001078->state;

    if (--gUnk_03001078->left == 0)
    {
        s32 count;
        u32 upperBits;

        gUnk_03001078->left = MT_N;
        gUnk_03001078->next = gUnk_03001078->state;

        /* words 0 .. N-M-1 twist with the word M ahead */
        for (count = MT_N - MT_M + 1; --count; word++)
        {
            u32 upper = 0;
            u32 lower = 0;
            s32 offset = 0;
            u32 bit = 0;
            u32 mixed;
            register u32 nextWord asm("r2");
            u32 partner;
            register u32 result asm("r2");

            upperBits = word[0];
            upper = MT_UPPER_MASK;
            upperBits &= upper;
            nextWord = word[1];
            lower = MT_LOWER_MASK;
            mixed = (upperBits | (nextWord & lower)) >> 1;
            offset = MT_M * 4;
            partner = *(u32 *)((u8 *)word + offset);
            bit = 1;
            nextWord &= bit;
            if (nextWord)
            {
                result = MT_MATRIX_A;
                result ^= partner;
            }
            else
                result = partner;
            result ^= mixed;
            *word = result;
        }

        /* words N-M .. N-2 wrap around to the start of the state */
        for (count = MT_M; --count; word++)
        {
            u32 upper = 0;
            u32 lower = 0;
            s32 offset = 0;
            u32 bit = 0;
            u32 mixed;
            register u32 nextWord asm("r2");
            u32 partner;
            register u32 result asm("r0");

            upperBits = word[0];
            upper = MT_UPPER_MASK;
            upperBits &= upper;
            nextWord = word[1];
            lower = MT_LOWER_MASK;
            mixed = (upperBits | (nextWord & lower)) >> 1;
            offset = (MT_M - MT_N) * 4;
            partner = *(u32 *)((u8 *)word + offset);
            bit = 1;
            nextWord &= bit;
            if (nextWord)
            {
                result = MT_MATRIX_A;
                result ^= partner;
            }
            else
                result = partner;
            result ^= mixed;
            *word = result;
        }

        /* the last word twists with state[0] */
        *word = word[MT_M - MT_N] ^ MT_TWIST(word[0], gUnk_03001078->state[0]);
    }

    /* tempering */
    y = *gUnk_03001078->next++;
    y ^= y >> 11;
    y ^= (y << 7) & MT_TEMPERING_MASK_B;
    y ^= (y << 15) & MT_TEMPERING_MASK_C;
    y ^= y >> 18;
    return y;
}

/* Seeds the Mersenne Twister state mt from seed (Knuth's initialisation, multiplier 0x6C078965) and makes
   it the game's generator. */
void mt19937_seed(struct Mt19937 *mt, u32 seed)
{
    s32 i;

    gUnk_03001078 = mt;
    mt->state[0] = seed;
    for (i = 1; i < MT_N; i++)
        gUnk_03001078->state[i] = 0x6C078965 * (gUnk_03001078->state[i - 1] ^ (gUnk_03001078->state[i - 1] >> 30)) + i;
    gUnk_03001078->left = 1;
}
