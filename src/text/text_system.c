/* What comes with the texts: emotes, names and numbers put into a text, how large a text is, the sound of
 * typing, and opening and closing it all. */

#include "global.h"
#include "effect/line_window.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/anim_set.h"
#include "struct/emote.h"
#include "struct/items.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/unpack.h"
#include "text/text_printer.h"
#include "text/text_system.h"

extern u8 gHeapTagTextInsert[];

extern u8 gHeapTagEmotes[];
extern u32 gDecPowers[];

static inline void emote_turn_off(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];

    sprite_turn_off(entry->sprite);
    entry->inUse = 0;
}

/* Allocates the emotes with their sprites; none is shown yet. */
void *emotes_init(struct Emotes *emotes)
{
    struct Emote *emote;
    struct Sprite *sprite;
    u16 slotMask;
    s16 i;

    emote = emotes->entries = heap_alloc_block(1, EMOTE_COUNT * sizeof(struct Emote), gHeapTagEmotes);
    MEM_FILL(0, emote, EMOTE_COUNT * sizeof(struct Emote));
    obj_palettes_load(7, PALETTES_BUBBLES, 1, 0, 0, &slotMask, 0xF);
    for (i = EMOTE_COUNT; i > 0; i--, emote++)
    {
        emote->object = NO_EMOTE_OBJECT;
        emote->sprite = sprite = sprite_new(0, SPRITE_EMOTES, 1, -1, -1, -1, -1);
        SPRITE_SET_PRIORITIES(sprite, 0);
        sprite_set_anim(sprite, 0, -1, NULL, 0);
    }
    return emotes;
}

/* Shows an emote (`record`: which one) at (x, y), or with `follow` at that place from the object, for
 * `lifetime` frames (0: until it is hidden). Returns its index, NO_EMOTE if all are in use. */
u8 emote_show(struct Emotes *emotes, u8 objIndex, u8 record, u8 follow, s16 x, s16 y, u8 lifetime)
{
    struct Emote *emote;
    struct Sprite *sprite;
    s16 i;

    i = 0;
    emote = emotes->entries;
    for (; i < EMOTE_COUNT; i++, emote++)
    {
        if (emote->inUse == 0)
        {
            sprite = emote->sprite;
            sprite_set_anim(sprite, record, -1, NULL, 0);
            emote->object = objIndex;
            emote->follow = follow;
            emote->baseX = x;
            emote->baseY = y;
            emote->offsetX = 0;
            emote->offsetY = 0;
            emote->lifetime = lifetime;
            emote->inUse = 1;
            sprite_set_priorities(sprite, 1);
            sprite->depth = 0;
            sprite_turn_on(sprite);
            return i;
        }
    }
    return NO_EMOTE;
}

/* Measures a text without drawing it: the width in the upper half of the result, the height in the lower one.
 * With mode bit 0 the text is measured page by page (the wait for a key starts a page) and the largest page
 * counts, otherwise it ends at the first wait for a key. */
u32 text_measure_pages(struct TextPrinter printer, u32 mode)
{
    u32 *glyphs;
    u8 glyphHeader;
    u8 ch;
    u8 code;
    u8 command;
    u32 glyphH;
    u32 lineHeight;
    u32 maxRight;
    u32 maxBottom;
    u32 width;
    u32 height;
    u8 lineStartX;
    u8 lineStartY;
    u8 *savedText;

    if (printer.text == NULL)
        return 0;
    savedText = NULL;
    maxBottom = 0;
    maxRight = 0;
    height = 0;
    width = 0;
    lineHeight = (**printer.font & 0xF) << 2;
    printer.y = 32;
    lineStartX = printer.x;
    lineStartY = printer.y;
    printer.inLine = 1;
    ch = *printer.text;
    for (;;)
    {
        if (maxRight < printer.x)
            maxRight = printer.x;
        if (!printer.inLine)
        {
            printer.x = 0;
            printer.y += printer.lineGap + lineHeight;
            lineHeight = (**printer.font & 0xF) << 2;
            printer.inLine = 1;
        }
        if (maxBottom < printer.y + lineHeight)
            maxBottom = printer.y + lineHeight;
        if (ch == 0)
        {
            maxBottom -= 32;
            if (width < maxRight)
                width = maxRight;
            if (height < maxBottom)
                height = maxBottom;
            return (height & 0xFFFF) | (width << 16);
        }
        if (ch == TEXT_COMMAND)
        {
            command = printer.text[1];
            if ((command & 0xE0) == 0)
                code = command & 0x1F;
            else
                code = 0;
            ch = printer.text[2];
            printer.text = printer.text + 2;
            text_run_command(&printer, 1);
            if (code == TEXT_CODE_KEY && ch == 1)
            {
                if (ch & mode)
                {
                    printer.x = lineStartX;
                    printer.y = lineStartY;
                    printer.inLine = 1;
                    maxBottom -= 32;
                    if (width < maxRight)
                        width = maxRight;
                    if (height < maxBottom)
                        height = maxBottom;
                    maxBottom = 0;
                    maxRight = 0;
                }
                else
                {
                    ch = 0;
                    continue;
                }
            }
        }
        else
        {
            if (ch == ' ')
            {
                printer.x += printer.spaceWidth;
            }
            else
            {
                if (GLYPH_SET(ch) <= GLYPH_SET_LAST && printer.font[GLYPH_SET(ch)] != NULL)
                {
                    printer.text = printer.text + 1;
                    glyphs = printer.font[GLYPH_SET(ch)];
                }
                else
                {
                    glyphs = printer.font[0];
                }
                glyphHeader = glyphs[0];
                ch = *printer.text;
                glyphH = (glyphHeader & 0xF) << 2;
                if (printer.tall)
                    glyphH = (glyphHeader & 0xF) << 3;
                if (lineHeight < glyphH)
                    lineHeight = glyphH;
                printer.x += printer.charGap;
                if (printer.proportional)
                    printer.x += (((glyphs[(ch >> 3) + 1] >> ((ch & 7) * 4)) & 0xF) + 1) << printer.wide;
                else
                    printer.x += ((glyphHeader >> 2) & 0xFC) << printer.wide;
            }
            printer.text = printer.text + 1;
        }
        if (savedText != NULL && *printer.text == 0)
            printer.text = savedText;
        ch = *printer.text;
    }
}

/* The control codes of a text that inserts something, for a printer without a text box
 * (text_set_control_handler). The printer goes through the inserted string and then back to the text. While a
 * text is only measured (advance 0) nothing is inserted. */
void text_insert_command(struct TextPrinter *printer, u32 advance)
{
    u8 *p;
    u8 code;
    u8 arg;
    struct TextInsert *state;

    p = printer->text;
    code = p[-1];
    arg = *p;
    if (advance == 0)
        return;
    if (code > TEXT_CODE_RETURN)
        printer->text = p + 1;
    switch (code)
    {
    case TEXT_CODE_ITEM_NAME:
        state = gTextInsert;
        state->resumeText = printer->text;
        printer->text = copy_item_name(state->string, *state->itemId);
        break;
    case TEXT_CODE_NUMBER:
        state = gTextInsert;
        state->resumeText = printer->text;
        printer->text = format_decimal(state->string, 0, *state->number);
        break;
    case TEXT_CODE_NUMBER_WIDTH:
        state = gTextInsert;
        state->resumeText = printer->text;
        printer->text = format_decimal(state->string, arg, *state->number);
        break;
    case TEXT_CODE_RETURN:
        state = gTextInsert;
        if (state->resumeText != NULL)
        {
            printer->text = state->resumeText;
            state->resumeText = NULL;
        }
        break;
    }
}

#define NEXT_INDEX(i) ((((i) << 16) + 0x10000) >> 16) /* i + 1, cut to 16 bits */

/* Writes a number to dst, right-aligned in `width` places or, with 0, from the left. The minus sign stands
 * before the first digit. Ends with TEXT_CODE_RETURN. */
void *format_decimal(void *dst, u16 width, s32 value)
{
    s16 pad = width;
    u8 *p = dst;
    bool signLast = false;
    bool started;
    u32 i;
    u16 first;
    u16 digit;
    u32 power;

    if (value < 0)
    {
        if (pad != 0)
        {
            signLast = true;
        }
        else
        {
            *p++ = '-';
        }
        value = -value;
    }
    value %= 1000000;
    started = false;
    first = pad ? 6 - pad : 0;
    for (i = first; (u16)i < 6; i = NEXT_INDEX(i))
    {
        digit = 0;
        power = gDecPowers[(s16)i];
        if ((u16)i == 5)
            started = true;
        while (value >= power)
        {
            value -= power;
            digit++;
        }
        if (digit != 0 || started)
        {
            *p = digit + '0';
            started = true;
            p++;
        }
        else
        {
            *p = ' ';
            if (pad != 0)
                p++;
        }
    }
    p[0] = TEXT_COMMAND;
    p[1] = TEXT_CODE_RETURN;
    p[2] = 0;
    if (signLast)
    {
        do
        {
            p--;
            if (p == dst)
                break;
        } while (*p != ' ');
        *p = '-';
    }
    return dst;
}

/* Writes the name of an item in the current language to dst, ended by TEXT_CODE_RETURN. */
char *copy_item_name(char *dst, u16 idx)
{
    u8 *src;
    u8 *out;

    src = gItemTable[idx & 0xFF].names[gSys.lang][0];
    out = dst;
    while (*src != 0)
    {
        *out = *src;
        src++;
        out++;
    }
    *out = TEXT_COMMAND;
    out[1] = TEXT_CODE_RETURN;
    out[2] = 0;
    return dst;
}

void text_insert_free(void)
{
    if (gTextInsert != NULL)
    {
        heap_free(gTextInsert);
        gTextInsert = NULL;
    }
}

void text_insert_alloc(void)
{
    gTextInsert = heap_alloc_block(1, sizeof(struct TextInsert), gHeapTagTextInsert);
    MEM_FILL(0, gTextInsert, sizeof(struct TextInsert));
}

/* Frees what text_system_open allocated. */
void text_system_close(void)
{
    free_engine_block();
    if (gTextCursor != NULL)
    {
        heap_free(gTextCursor);
        gTextCursor = NULL;
    }
    text_insert_free();
}

extern u8 gHeapTagTextCursor[];
extern u8 gHeapTagTextGfx[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Prepares for text: the drawing routines, the text cursor and what the texts insert, and the tiles of the
 * cursor and the boxes' pointers, which go to the start of the sprite tiles. */
void text_system_open(void)
{
    const u8 *gfxRecord;
    const union TileArchive *archive;
    u8 *gfxBuf;

    load_engine_block();
    text_set_control_handler(text_insert_command);
    gTextCursor = heap_alloc_block(1, sizeof(struct TextCursor), gHeapTagTextCursor);
    MEM_FILL(0, gTextCursor, sizeof(struct TextCursor));
    text_insert_alloc();
    archive = gTileArchives[7];
    gfxRecord = archive->data + archive->offsets[3];
    gfxBuf = heap_alloc_block(1, read_packed_length(gfxRecord), gHeapTagTextGfx);
    gRamDecompressRoutine(gfxRecord, gfxBuf);
    DmaCopy32(3, gfxBuf, OBJ_TILES(0), 20 * TILE_SIZE_4BPP);
    heap_free(gfxBuf);
}

/* Puts an emote to its place, drawn over what stands higher on the screen. */
void emote_place(struct Emotes *emotes, u8 index)
{
    struct Emote *emote = &emotes->entries[index];
    struct Sprite *sprite = emote->sprite;

    sprite->x = emote->baseX + emote->offsetX;
    sprite->y = emote->baseY + emote->offsetY;
    sprite->depth = DEPTH_BY_Y(sprite->y);
}

/* Counts an emote's frames down and hides it at the end. Returns whether it is still shown. */
bool emote_countdown(struct Emotes *emotes, u8 index)
{
    struct Emote *emote = &emotes->entries[index];

    if (emote->inUse == 0)
        return false;
    if (emote->lifetime == 0)
        return true;
    if (--emote->lifetime != 0)
        return true;
    emote_turn_off(emotes, index);
    return false;
}

void emote_hide(struct Emotes *emotes, u8 index)
{
    struct Emote *emote = &emotes->entries[index];

    sprite_turn_off(emote->sprite);
    emote->inUse = 0;
}

void emotes_destroy(struct Emotes *emotes, u32 flags)
{
    heap_free(emotes->entries);
    if (flags & 1)
        heap_delete(emotes);
}
