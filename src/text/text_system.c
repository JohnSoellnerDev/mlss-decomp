/* agbcc: -fno-builtin */
/* What comes with the texts: emotes, names and numbers put into a text, how large a text is, the sound of
 * typing, and opening and closing it all. */

#include "global.h"
#include "effect/line_window.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/anim_set.h"
#include "struct/items.h"
#include "struct/slot_entry.h"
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

    emote = emotes->entries = heap_alloc_block(1, 0x40, gHeapTagEmotes);
    MEM_FILL(0, emote, 0x40);
    obj_palettes_load(7, 0x8001, 1, 0, 0, &slotMask, 0xF);
    for (i = EMOTE_COUNT; i > 0; i--, emote++)
    {
        emote->object = 0xFF;
        emote->sprite = sprite = sprite_new(0, 0x8004, 1, -1, -1, -1, -1);
        sprite->priority.byte = 0;
        sprite_set_anim(sprite, 0, -1, NULL, 0);
    }
    return emotes;
}

/* Shows an emote (`record`: which one) at (x, y), or with `follow` at that place from the object, for
 * `lifetime` frames (0: until it is hidden). Returns its index, 0xFF if all are in use. */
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
    return 0xFF;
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
    printer.y = 0x20;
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
            printer.y += printer.spacing.bits.lineGap + lineHeight;
            lineHeight = (**printer.font & 0xF) << 2;
            printer.inLine = 1;
        }
        if (maxBottom < printer.y + lineHeight)
            maxBottom = printer.y + lineHeight;
        if (ch == 0)
        {
            maxBottom -= 0x20;
            if (width < maxRight)
                width = maxRight;
            if (height < maxBottom)
                height = maxBottom;
            return (height & 0xFFFF) | (width << 16);
        }
        if (ch == 0xFF)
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
                    maxBottom -= 0x20;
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
            if (ch == 0x20)
            {
                printer.x += printer.spaceWidth;
            }
            else
            {
                if (0xFF - ch <= 5 && printer.font[0xFF - ch] != NULL)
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
                    glyphH = (glyphHeader & 0xF) << 3;
                if (lineHeight < glyphH)
                    lineHeight = glyphH;
                printer.x += printer.spacing.bits.charGap;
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

/* Writes a number to dst, right-aligned in `width` places or, with 0, from the left. The minus sign stands
 * before the first digit. Ends with TEXT_CODE_RETURN. */
void *format_decimal(void *dst, u16 width, s32 value)
{
    s16 pad = width;
    u8 *p = dst;
    u32 signLast = FALSE;
    u32 started;
    u32 i;
    u16 first;
    u16 digit;
    u32 pow;

    if (value < 0)
    {
        if (pad != 0)
        {
            signLast = TRUE;
        }
        else
        {
            *(u8 *)dst = '-';
            p = dst + 1;
        }
        value = -value;
    }
    value %= 1000000;
    started = FALSE;
    first = pad ? 6 - pad : 0;
    for (i = first; (u16)i < 6; i = ((i << 16) + 0x10000) >> 16)
    {
        digit = 0;
        pow = gDecPowers[(s16)i];
        if ((u16)i == 5)
            started = TRUE;
        while (value >= pow)
        {
            value -= pow;
            digit++;
        }
        if (digit != 0 || started)
        {
            *p = digit + '0';
            started = TRUE;
            p++;
        }
        else
        {
            *p = ' ';
            if (pad != 0)
                p++;
        }
    }
    p[0] = 0xFF;
    p[1] = '\n';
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
    *out = 0xFF;
    out[1] = 0x0A;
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
    struct TextInsert **statePtr = &gTextInsert;
    struct TextInsert *state = heap_alloc_block(1, sizeof(struct TextInsert), gHeapTagTextInsert);

    *statePtr = state;
    MEM_FILL(0, state, sizeof(struct TextInsert));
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
    u8 **boxSlot;
    void *box;
    const u8 *gfxRecord;
    const union TileArchive *archive;
    u32 bufSize;
    u8 *gfxBuf;

    load_engine_block();
    text_set_control_handler(text_insert_command);
    boxSlot = (u8 **)&gTextCursor;
    box = heap_alloc_block(1, 0x34, gHeapTagTextCursor);
    *boxSlot = box;
    MEM_FILL(0, box, 0x34);
    text_insert_alloc();
    archive = gTileArchives[7];
    gfxRecord = archive->data + archive->offsets[3];
    bufSize = read_packed_length(gfxRecord);
    gfxBuf = heap_alloc_block(1, bufSize, gHeapTagTextGfx);
    gRamDecompressRoutine(gfxRecord, gfxBuf);
    DmaCopy32(3, gfxBuf, 0x06010000, 0x280);
    heap_free(gfxBuf);
}

/* Puts an emote to its place, drawn over what stands higher on the screen. */
void emote_place(struct Emotes *emotes, u8 index)
{
    struct Emote *emote = &emotes->entries[index];
    struct Sprite *sprite = emote->sprite;

    sprite->x = emote->baseX + emote->offsetX;
    sprite->y = emote->baseY + emote->offsetY;
    sprite->depth = 0x7FFF - sprite->y;
}

/* Counts an emote's frames down and hides it at the end. Returns whether it is still shown. */
u8 emote_countdown(struct Emotes *emotes, u8 index)
{
    struct Emote *emote = &emotes->entries[index];

    if (emote->inUse == 0)
        return 0;
    if (emote->lifetime == 0)
        return 1;
    if (--emote->lifetime != 0)
        return 1;
    emote_turn_off(emotes, index);
    return 0;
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
