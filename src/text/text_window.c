/* agbcc: -fno-builtin */
/* What the text boxes are made of: their frames and pointers, the text's length, the item names and numbers inserted
 * in it, and the heap for their tiles. Also the emotes (the balloons with "!", "?" ... over a character), and the
 * reader of the script commands with the flags and variables. */

#include <string.h>
#include "global.h"
#include "struct/screen_timer.h"
#include "system/ram_routines.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/text_printer.h"
#include "struct/text_obj.h"
#include "struct/sys.h"
#include "system/agb_main.h"
#include "effect/particle_points.h"
#include "gfx/sprite_parts.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "scene/obj_blocks.h"
#include "text/text_printer.h"
#include "agb/libagbsyscall.h"
#include "struct/items.h"
#include "system/driver_params.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "text/text_box.h"

extern u8 tile_shift_upload[];
extern u8 tile_column_copy[];
extern u8 tile_shift_column[];
extern u8 tile_shift_merge[];
extern u8 tile_shift_copy_wide[];
extern const u8 gHeapTagTiles[];

/* The tile drawing routines run from their copy in the heap (gTileShiftCodeRam). They draw 4bpp tiles
 * at any pixel position into a picture `stride` tiles wide. */
#define TILE_ROUTINE(type, name) ((type)(gTileShiftCodeRam + ((u32)name - (u32)tile_shift_copy)))
#define DRAW_TILE(dst, tiles, x, y, stride) \
    TILE_ROUTINE(void (*)(u32, const u8 *, u16, u16, u8), tile_shift_copy)(dst, tiles, x, y, stride)
/* `count` tiles side by side */
#define DRAW_TILES(dst, tiles, x, y, stride, count)                                                         \
    TILE_ROUTINE(void (*)(u32, const u8 *, u16, u16, u8, u16), tile_shift_upload)(dst, tiles, x, y, stride, \
                                                                                  count)
/* one tile `count` times, to the right or down */
#define REPEAT_TILE_RIGHT(dst, tiles, x, y, stride, count)                                                 \
    TILE_ROUTINE(void (*)(u32, const u8 *, u16, u16, u8, u16), tile_column_copy)(dst, tiles, x, y, stride, \
                                                                                 count)
#define REPEAT_TILE_DOWN(dst, tiles, x, y, stride, count)                                                   \
    TILE_ROUTINE(void (*)(u32, const u8 *, u16, u16, u8, u16), tile_shift_column)(dst, tiles, x, y, stride, \
                                                                                  count)
/* `n` tiles side by side, `count` times */
#define REPEAT_TILES_RIGHT(dst, tiles, x, y, stride, n, count)                        \
    TILE_ROUTINE(void (*)(u32, const u8 *, u16, u16, u8, u16, u16), tile_shift_merge) \
    (dst, tiles, x, y, stride, n, count)
#define REPEAT_TILES_DOWN(dst, tiles, x, y, stride, n, count)                             \
    TILE_ROUTINE(void (*)(u32, const u8 *, u16, u16, u8, u16, u16), tile_shift_copy_wide) \
    (dst, tiles, x, y, stride, n, count)

/* Loads a tile of the frame set as the i-th tile to draw */
#define LOAD_TILE(i, tile) DmaCopy32(3, src + (tile) * 0x20, buf + (i) * 0x20, 0x20)

/* The frame of a speech balloon: round corners, thin edges. w and h are the size of the box in tiles. */
void text_box_draw_speech_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    u8 *src;
    u8 *buf;
    u8 stride;

    src = layer->state->frameTiles;
    stride = w + 1;
    buf = heap_alloc_block(1, 0x80, gHeapTagTiles);

    LOAD_TILE(0, 6);
    LOAD_TILE(1, 7);
    LOAD_TILE(2, 2);
    DRAW_TILES(target, buf, x, y + 4, stride, 3);

    LOAD_TILE(0, 2);
    LOAD_TILE(1, 8);
    LOAD_TILE(2, 9);
    DRAW_TILES(target, buf, x + (w - 3) * 8, y + 4, stride, 3);

    REPEAT_TILE_RIGHT(target, buf, 0x18, y + 4, stride, w - 5);

    LOAD_TILE(0, 10);
    LOAD_TILE(1, 11);
    LOAD_TILE(2, 3);
    DRAW_TILES(target, buf, x, y + (h - 1) * 8 - 4, stride, 3);

    LOAD_TILE(0, 3);
    LOAD_TILE(1, 12);
    LOAD_TILE(2, 13);
    DRAW_TILES(target, buf, x + (w - 3) * 8, y + (h - 1) * 8 - 4, stride, 3);

    REPEAT_TILE_RIGHT(target, buf, 0x18, y + (h - 1) * 8 - 4, stride, w - 5);

    LOAD_TILE(0, 4);
    REPEAT_TILE_DOWN(target, buf, x, y + 0xC, stride, h - 3);

    LOAD_TILE(0, 5);
    REPEAT_TILE_DOWN(target, buf, x + (w - 1) * 8, y + 0xC, stride, h - 3);

    heap_free(buf);
}

/* The jagged frame of a shout. w is a multiple of 3, h is even: that is how the edges repeat. */
void text_box_draw_shout_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    u8 *src;
    u8 *buf;
    u8 stride;

    src = layer->state->frameTiles;
    stride = w + 1;
    buf = heap_alloc_block(1, 0x80, gHeapTagTiles);

    LOAD_TILE(0, 25);
    LOAD_TILE(1, 26);
    LOAD_TILE(2, 14);
    DRAW_TILES(target, buf, x, y, stride, 3);

    LOAD_TILE(0, 24);
    DRAW_TILE(target, buf, x, y + 8, stride);

    LOAD_TILE(0, 31);
    LOAD_TILE(1, 32);
    LOAD_TILE(2, 17);
    DRAW_TILES(target, buf, x, y + (h - 1) * 8, stride, 3);

    LOAD_TILE(0, 30);
    DRAW_TILE(target, buf, x, y + (h - 2) * 8, stride);

    LOAD_TILE(0, 16);
    LOAD_TILE(1, 27);
    LOAD_TILE(2, 28);
    DRAW_TILES(target, buf, x + (w - 3) * 8, y, stride, 3);

    LOAD_TILE(0, 29);
    DRAW_TILE(target, buf, x + (w - 1) * 8, y + 8, stride);

    LOAD_TILE(0, 19);
    LOAD_TILE(1, 33);
    LOAD_TILE(2, 34);
    DRAW_TILES(target, buf, x + (w - 3) * 8, y + (h - 1) * 8, stride, 3);

    LOAD_TILE(0, 35);
    DRAW_TILE(target, buf, x + (w - 1) * 8, y + (h - 2) * 8, stride);

    LOAD_TILE(0, 20);
    LOAD_TILE(1, 21);
    REPEAT_TILES_DOWN(target, buf, x, y + 0x10, stride, 2, (u32)(h - 3) >> 1);

    LOAD_TILE(0, 14);
    LOAD_TILE(1, 15);
    LOAD_TILE(2, 16);
    REPEAT_TILES_RIGHT(target, buf, x + 0x18, y, stride, 3, (w - 4) / 3);

    LOAD_TILE(0, 17);
    LOAD_TILE(1, 18);
    LOAD_TILE(2, 19);
    REPEAT_TILES_RIGHT(target, buf, x + 0x18, y + (h - 1) * 8, stride, 3, (w - 4) / 3);

    LOAD_TILE(0, 22);
    LOAD_TILE(1, 23);
    REPEAT_TILES_DOWN(target, buf, x + (w - 1) * 8, y + 0x10, stride, 2, (u32)(h - 3) >> 1);

    heap_free(buf);
}

/* The frame of a plaque, for messages nobody says. */
void text_box_draw_plaque_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    u8 *src;
    u8 *buf;
    u8 stride;

    src = layer->state->frameTiles;
    stride = w + 1;
    buf = heap_alloc_block(1, 0x80, gHeapTagTiles);

    LOAD_TILE(0, 36);
    LOAD_TILE(1, 37);
    DRAW_TILES(target, buf, x, y, stride, 2);

    LOAD_TILE(0, 37);
    LOAD_TILE(1, 38);
    DRAW_TILES(target, buf, x + (w - 2) * 8, y, stride, 2);

    REPEAT_TILE_RIGHT(target, buf, 0x10, y, stride, w - 3);

    LOAD_TILE(0, 42);
    LOAD_TILE(1, 43);
    DRAW_TILES(target, buf, x, y + (h - 1) * 8, stride, 2);

    LOAD_TILE(0, 43);
    LOAD_TILE(1, 44);
    DRAW_TILES(target, buf, x + (w - 2) * 8, y + (h - 1) * 8, stride, 2);

    REPEAT_TILE_RIGHT(target, buf, 0x10, y + (h - 1) * 8, stride, w - 3);

    LOAD_TILE(0, 39);
    REPEAT_TILE_DOWN(target, buf, x, y + 8, stride, h - 2);

    LOAD_TILE(0, 41);
    REPEAT_TILE_DOWN(target, buf, x + (w - 1) * 8, y + 8, stride, h - 2);

    heap_free(buf);
}

/* The sprite that points from the box to the speaker, as the flags say: at the upper edge (upside down) or below tile
 * row `row`, mirrored or not, small (8x16) or large (16x16). x is its place from the left edge of the box. */
void text_box_set_pointer(struct TextLayer *unused0, struct TextBox *rec, u32 unused2, u32 unused3, u8 row,
                          u16 x, u16 flags)
{
    s32 mode;
    s32 style;
    u32 hflip;

    if ((flags & 0x38) != 0)
    {
        mode = (flags & 0x700) >> 8;
        if (mode <= 1)
        {
            if (mode >= 0)
            {
                rec->ofsX = x;
                hflip = (flags & TEXT_BOX_POINTER_HFLIP) >> 7;
                rec->hflip = hflip;
                if (mode == 0)
                {
                    rec->vflip = 1;
                }
                else
                {
                    rec->ofsY = row << 3;
                }
                rec->ofsY -= 8;
                style = TEXT_BOX_POINTER(flags);
                switch (style)
                {
                case 1:
                case 3:
                    rec->tile = 5;
                    rec->tall = 1;
                    rec->ofsX -= 4;
                    break;
                case 9:
                case 11:
                    rec->tile = 9;
                    rec->size16 = 1;
                    rec->ofsX -= 8;
                    break;
                case 2:
                    rec->tile = 7;
                    rec->tall = 1;
                    rec->ofsX -= 4;
                    break;
                case 10:
                    rec->tile = 13;
                    rec->size16 = 1;
                    rec->ofsX -= 8;
                    break;
                default:
                    break;
                }
            }
        }
    }
}

/* Four pixels of each of the box colours, twice */
#define TEXT_FILL_WHITE 0x55555555
#define TEXT_FILL_BLUE 0x88888888

extern void (*gRectFillRoutinePtr)(u32, u32, u32, u32, u32, u32, u32);

/* The rectangle fills of this file (text_box_fill_white, text_box_fill_blue, text_box_clear),
 * inlined: fill the tile rectangle at (x, y), cols x rows tiles, with a pattern. */
static inline void fill_white(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        TEXT_FILL_WHITE);
}

static inline void fill_blue(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        TEXT_FILL_BLUE);
}

static inline void fill_none(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x, y, x + (cols << 3), y + (rows << 3), 0);
}

/* Empties a box for the next page: fills it, copies it to VRAM and puts the printer back to its first line. */
void text_box_new_page(struct TextLayer *layer, struct TextBox *slot)
{
    struct TextBox *printed;
    s32 yInTile;

    switch (TEXT_BOX_FRAME(slot->flags))
    {
    case TEXT_FRAME_SPEECH:
    case TEXT_FRAME_SHOUT:
        fill_white(slot->x % 8, slot->y % 8, slot->width, slot->height, slot->buffer);
        break;
    case TEXT_FRAME_PLAQUE:
        fill_blue(slot->x % 8, slot->y % 8, slot->width, slot->height, slot->buffer);
        break;
    default:
        fill_none(slot->x % 8, slot->y % 8, slot->width, slot->height, slot->buffer);
        break;
    }
    dma_copy_or_queue((void *)slot->buffer, (void *)(slot->buffer - layer->state->bufferOffset),
                      (slot->width + 1) * ((slot->height + 1) << 2) << 3, 0x20, 0);
    printed = slot;
    printed->printer.x = 0;
    yInTile = printed->y % 8;
    printed->printer.y = yInTile + 9 + TEXT_TOP_GAP(printed->height);
    printed->printer.inLine = 0;
    printed->printer.text++;
    printed->printer.tall = 0;
    printed->printer.wide = 0;
    printed->printer.align = 0;
    printed->printer.proportional = 1;
}

#define PARTY_HERO_COUNT 2

extern u32 (*gScriptReadBits)(u32 *pc, s16 *bits, u32 count);
extern u8 gHeapTagTextInsert[];
extern u8 gHeapTagGameVars[];
extern u8 gHeapTagScriptReader[];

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

/* Shows an emote (`record`: which one) at (x, y), or with `follow` at that place from the object, for `lifetime` frames
 * (0: until it is hidden). Returns its index, 0xFF if all are in use. */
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

/* Measures a text without drawing it: the width in the upper half of the result, the height in the lower one. With mode
 * bit 0 the text is measured page by page (the wait for a key starts a page) and the largest page counts, otherwise
 * it ends at the first wait for a key. */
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

/* The control codes of a text that inserts something, for a printer without a text box (text_set_control_handler). The
 * printer goes through the inserted string and then back to the text. While a text is only measured (advance 0)
 * nothing is inserted. */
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
    {
        return;
    }
    if (code > TEXT_CODE_RETURN)
    {
        printer->text = p + 1;
    }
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

/* Writes a number to dst, right-aligned in `width` places or, with 0, from the left. The minus sign stands before the first
 * digit. Ends with TEXT_CODE_RETURN. */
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

/* Prepares for text: the drawing routines, the text cursor and what the texts insert, and the tiles of the cursor and the
 * boxes' pointers, which go to the start of the sprite tiles. */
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

/* The number of a tile at a VRAM offset within the tile block of the text's background layer. */
u32 text_tile_number(struct TextLayer *layer, u32 addr)
{
    return ((addr - ((0xC & *layer->state->bgCnt) << 12)) << 16) >> 21;
}

/* The sound of the letters (index into gTextSounds, 0: none); mode: enum TextSoundMode. When the rest of the page comes
 * at once, it is the shorter sound of the second half of the table. */
void text_sound_update(struct TextLayer *unused, u32 sound, u32 mode)
{
    u16 index;
    u16 modeValue;

    index = sound;
    modeValue = mode;
    switch (modeValue)
    {
    case TEXT_SOUND_STOP:
        if (index != 0)
        {
            sound_stop_song(gTextSounds[index]);
        }
        break;
    case TEXT_SOUND_START:
        if (index != 0)
        {
            play_sound(gTextSounds[index], -1);
        }
        break;
    case TEXT_SOUND_HURRY:
        if (index != 0)
        {
            sound_stop_song(gTextSounds[index]);
            play_sound(gTextSounds[index + 7], -1);
        }
        break;
    }
}

/* Enters the tiles of a box into the tile map at (x, y), in pixels. The size is in tiles. */
void text_box_map_tiles(struct TextLayer *layer, struct TextBox *slot, u16 x, u16 y, u8 width, u8 height)
{
    u16 tile;
    u16 row;
    u16 col;

    tile = (layer->state->palette << 12) | text_tile_number(layer, slot->buffer - layer->state->bufferOffset);
    x >>= 3;
    y >>= 3;
    width += x;
    height += y;
    for (row = y; row < height; row++)
    {
        for (col = x; col < width; col++)
            layer->state->tileMap[row * 32 + col] = tile++;
    }
}

/* Marks the tiles from (left, top) to (right, bottom) of a box as changed, besides those marked already (not used). */
void text_box_mark_dirty(struct TextLayer *unused, struct TextBox *slot, s16 left, s16 top, s16 right,
                         s16 bottom)
{
    u16 oldStart = slot->dirtyStart;
    u16 oldLength = slot->dirtyLength;
    s32 columns = slot->width + 1;
    s32 offset = top * columns;
    s32 start = (left + offset) << 5;
    s32 length;

    slot->dirtyStart = start;
    columns *= bottom;
    length = (right + columns) * 32 - start;
    slot->dirtyLength = length;
    if (oldLength != 0)
    {
        if (oldStart < (u16)start)
        {
            slot->dirtyLength = length + (start - oldStart);
            slot->dirtyStart = oldStart;
        }
        else
        {
            slot->dirtyLength = oldLength + (oldStart - start);
        }
    }
}

/* Fills the inside of a box of cols x rows tiles with the colour of a plaque; the frame is one tile wide. */
void text_box_fill_blue(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        TEXT_FILL_BLUE);
}

/* The same as text_box_fill_white (not used). */
void text_box_fill_white_2(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        TEXT_FILL_WHITE);
}

/* Fills the inside of a box with the colour of a balloon. */
void text_box_fill_white(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        TEXT_FILL_WHITE);
}

/* Clears a box with its frame (not used). */
void text_box_clear(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x, y, x + (cols << 3), y + (rows << 3), 0);
}

/* Fills cols x rows tiles from the start of the buffer (not used). */
void text_box_fill_buffer(struct TextLayer *unused0, u32 tiles, u32 unused2, u32 unused3, u8 cols, u8 rows,
                          u32 pattern)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), 0, 0, cols << 3, rows << 3, pattern);
}

struct TileHeap *text_layer_heap(struct TextLayer *layer)
{
    return layer->heap;
}

/* The size of a text in the font of the text boxes, as text_measure_pages gives it. */
u32 text_box_text_size(struct TextLayer *layer, void *data, u32 mode)
{
    struct TextPrinter voice[2];

    text_printer_setup(&voice[0], NULL, 0x20, 0, 0, 0, 0, 6, 1, layer->state->fontGroup);
    text_set_string(&voice[0], 0, 0, data);
    memcpy(&voice[1], &voice[0], 0x14);
    return text_measure_pages(voice[1], mode);
}

/* The texts of the scripts start with their size: the width in tiles goes to the upper half of the result, the height
 * to the lower one. */
u32 lang_text_size(struct TextLayer *unused, u8 **table)
{
    u8 *entry = table[gSys.lang];

    return (entry[0] << 16) | entry[1];
}

/* Lets the text of an open box go on after a pause or, when it isn't at one yet, go through the next one. */
void text_box_unpause(struct TextLayer *layer, u16 k)
{
    struct TextLayerState *table;
    struct TextBox *slot;

    table = layer->state;
    if (text_box_closed(table, k))
        return;
    slot = &table->boxes[k];
    if (slot->paused)
        slot->paused = 0;
    else
        slot->skipPauses++;
}

/* Frees the block at blockStart and joins it with the free blocks before and behind it. The program hangs if there is no
 * such block. */
void tile_heap_free(struct TileHeap *heap, u32 blockStart)
{
    struct TileHeapBlock *prev;
    struct TileHeapBlock *block;
    struct TileHeapBlock *next;
    u32 size;

    prev = NULL;
    for (block = heap->used; block != NULL && block->start != blockStart; block = block->next)
        prev = block;
    if (block == NULL)
    {
        while (1)
        {
        }
    }
    if (prev != NULL)
    {
        prev->next = block->next;
    }
    else
    {
        heap->used = block->next;
    }
    prev = NULL;
    for (next = heap->free; next != NULL && next->start <= blockStart; next = next->next)
    {
        prev = next;
    }
    if (prev != NULL)
    {
        prev->next = block;
    }
    else
    {
        heap->free = block;
    }
    block->next = next;
    if (next != NULL)
    {
        size = block->size;
        if (block->start + size == next->start)
        {
            block->size = size + next->size;
            block->next = next->next;
            next->next = heap->spare;
            heap->spare = next;
        }
    }
    if (prev != NULL && prev->start + prev->size == block->start)
    {
        prev->size = prev->size + block->size;
        prev->next = block->next;
        block->next = heap->spare;
        heap->spare = block;
    }
}

/* Allocates `wanted` bytes: a free block of that size, otherwise the end of the first larger one. Returns the start of the
 * block, 0 if there is none. */
u32 tile_heap_alloc(struct TileHeap *heap, u32 wanted)
{
    struct TileHeapBlock *larger;
    struct TileHeapBlock *prev;
    struct TileHeapBlock *block;
    u32 blockSize;

    if (heap->spare == NULL)
        return 0;
    larger = NULL;
    prev = NULL;
    for (block = heap->free; block != NULL; block = block->next)
    {
        blockSize = block->size;
        if (blockSize > wanted)
        {
            if (larger == NULL)
                larger = block;
        }
        else if (blockSize == wanted)
        {
            if (prev != NULL)
                prev->next = block->next;
            else
                heap->free = block->next;
            block->next = heap->used;
            heap->used = block;
            return block->start;
        }
        prev = block;
    }
    if (larger != NULL)
    {
        block = heap->spare;
        block->size = wanted;
        larger->size -= wanted;
        block->start = larger->start + larger->size;
        heap->spare = block->next;
        block->next = heap->used;
        heap->used = block;
        return block->start;
    }
    return 0;
}

void tile_heap_destroy(struct TileHeap *heap, u32 flags)
{
    if (heap->records != NULL)
    {
        heap_free(heap->records);
        heap->records = NULL;
    }
    if (flags & 1)
    {
        heap_delete(heap);
    }
}

extern u8 gHeapTagTileHeapBlocks[];

/* Makes a heap of `size` bytes at `start` with records for `count` blocks. */
struct TileHeap *tile_heap_init(struct TileHeap *heap, u32 start, u32 size, u32 count)
{
    struct TileHeapBlock *desc;
    u32 bytes;

    heap->records = NULL;
    heap->used = NULL;
    if (size != 0 && count != 0)
    {
        bytes = count * sizeof(struct TileHeapBlock);
        heap->records = heap_alloc_block(1, bytes, gHeapTagTileHeapBlocks);
        MEM_FILL(0, heap->records, bytes);
        heap->free = heap->records;
        heap->records->next = NULL;
        heap->records->start = start;
        heap->records->size = size;
        count--;
        if (count == 0)
        {
            heap->spare = NULL;
        }
        else
        {
            count--;
            desc = &heap->records[count];
            heap->spare = desc;
            while (count != 0)
            {
                count--;
                desc->next = &heap->records[count];
                desc = desc->next;
            }
            desc->next = NULL;
        }
    }
    return heap;
}

/* The angle of a vector (0x10000: a full turn), counted from 5/16 of a turn. The BIOS takes only 16 bits per part. */
u16 vector_angle(s32 x, s32 y)
{
    s32 absX;
    s32 absY;
    s32 negX;
    s32 negY;

    absX = x;
    if (absX < 0)
    {
        negX = 1;
        absX = -absX;
    }
    else
    {
        negX = 0;
    }
    absY = y;
    if (absY < 0)
    {
        negY = 1;
        absY = -absY;
    }
    else
    {
        negY = 0;
    }
    while (((absX | absY) & 0xFFFF8000) != 0)
    {
        absX >>= 1;
        absY >>= 1;
    }
    if (negX)
    {
        absX = -absX;
    }
    if (negY)
    {
        absY = -absY;
    }
    return arc_tan2(absX, absY) + 0x5000;
}

enum
{
    BROS_ATTACK_JUMP,
    BROS_ATTACK_HAMMER,
    BROS_ATTACK_HAND
};

/* Lets a bro use one of the Bros. Attacks of a kind; not used. */
void bros_attack_enable(s16 index, s16 kind, u16 attack)
{
    struct BroStats *bro = &gParty->bros[index];

    switch (kind)
    {
    case BROS_ATTACK_JUMP:
        bro->brosJump |= 1 << (s16)attack;
        break;
    case BROS_ATTACK_HAMMER:
        bro->brosHammer |= 1 << (s16)attack;
        break;
    case BROS_ATTACK_HAND:
        bro->brosHand |= 1 << (s16)attack;
        break;
    }
}

/* The opposite of bros_attack_enable; not used. */
void bros_attack_disable(s16 index, s16 kind, u16 attack)
{
    struct BroStats *bro = &gParty->bros[index];

    switch (kind)
    {
    case BROS_ATTACK_JUMP:
        bro->brosJump &= ~(1 << (s16)attack);
        break;
    case BROS_ATTACK_HAMMER:
        bro->brosHammer &= ~(1 << (s16)attack);
        break;
    case BROS_ATTACK_HAND:
        bro->brosHand &= ~(1 << (s16)attack);
        break;
    }
}

/* Reads the next command of a script: its number into thread->command, its arguments into out. The command tables say
 * how many arguments it has, how many bits each takes (0x80: 4 whole bytes) and which are signed. An argument whose
 * bit is set in the mask before them is the number of a variable (get_var). Returns the new pc. */
u32 script_fetch_command(struct ScriptThread *thread, u32 *out, struct GameVars *unused, u32 *vars,
                         u32 *localFlags, u32 *threadFlags)
{
    struct ScriptThread *stream;
    s16 bits;
    u8 *p;
    u8 op;
    u8 count;
    u32 mask;
    u8 *widths;
    u8 *signs;
    s16 i;
    s32 v;

    stream = thread;
    bits = 8;
    p = (u8 *)stream->pc;
    if (p != NULL)
    {
        stream->cmdStart = (u32)p;
        op = *p;
        stream->command = op;
        stream->pc = (u32)(p + 1);
        count = gGameVars->cmdArgCount[stream->command];
        if (count != 0)
        {
            mask = gScriptReadBits(&stream->pc, &bits, count);
        }
        if (gGameVars->cmdHasExtraArg[stream->command] != 0)
        {
            *out++ = gScriptReadBits(&stream->pc, &bits, 13);
        }
        if (count != 0)
        {
            u16 first = gGameVars->cmdFirstArg[stream->command];

            widths = gGameVars->cmdArgWidth + first;
            signs = gGameVars->cmdArgSigned + first;
            for (i = 0; i < count; i++)
            {
                if ((*widths & 0x80) == 0)
                {
                    v = gScriptReadBits(&stream->pc, &bits, *widths);
                    *out = v;
                    if ((1 << i) & mask)
                    {
                        *out = get_var(vars, thread->vars, localFlags, threadFlags, v);
                    }
                    else if (*signs == 1 && ((v >> (*widths - 1)) & 1))
                    {
                        *out = v | (-1 << *widths);
                    }
                }
                else
                {
                    if (bits != 8)
                    {
                        stream->pc++;
                    }
                    *out = *(u8 *)stream->pc++;
                    *out |= *(u8 *)stream->pc++ << 8;
                    *out |= *(u8 *)stream->pc++ << 16;
                    *out |= *(u8 *)stream->pc++ << 24;
                    bits = 8;
                }
                widths++;
                signs++;
                out++;
            }
        }
        if (bits != 8)
        {
            stream->pc++;
        }
    }
    return stream->pc;
}

/* Whether a flag is set: one of the game, of the room (roomFlags), or of a thread, whose flags follow those of the room if
 * threadFlags is NULL. */
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag)
{
    u32 bit;

    if (flag <= FLAG_LAST)
    {
        bit = flag & 0x1F;
        flag = (gGameVars->flags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= ROOM_FLAG_LAST)
    {
        flag = flag - ROOM_FLAG_FIRST;
        bit = flag & 0x1F;
        flag = (localFlags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= THREAD_FLAG_LAST)
    {
        if (threadFlags != NULL)
        {
            flag = flag - THREAD_FLAG_FIRST;
            bit = flag & 0x1F;
            flag = (threadFlags[flag >> 5] >> bit) & 1;
        }
        else
        {
            flag = flag - ROOM_FLAG_FIRST;
            bit = flag & 0x1F;
            flag = (localFlags[flag >> 5] >> bit) & 1;
        }
    }
    else
    {
        return 0;
    }
    return flag;
}

/* Sets a flag to the lowest bit of value. */
void set_flag(u32 *localFlags, u32 *threadFlags, u16 flag, u8 value)
{
    u32 *word;
    u32 bit;

    if (flag <= FLAG_LAST)
    {
        word = &gGameVars->flags[flag >> 5];
    }
    else if (flag <= ROOM_FLAG_LAST)
    {
        flag = flag - ROOM_FLAG_FIRST;
        word = &localFlags[flag >> 5];
    }
    else
    {
        if (flag > THREAD_FLAG_LAST)
        {
            return;
        }
        if (threadFlags != NULL)
        {
            flag = flag - THREAD_FLAG_FIRST;
            word = &threadFlags[flag >> 5];
        }
        else
        {
            flag = flag - ROOM_FLAG_FIRST;
            word = &localFlags[flag >> 5];
        }
    }
    bit = flag & 0x1F;
    *word = (*word & ~(1 << bit)) | ((value & 1) << bit);
}

/* The value of a game variable (8 bits, 8 bits of the room, 16 bits). */
u16 read_var(u16 id)
{
    u32 value;

    if (id <= VAR8_LAST)
    {
        id = id - VAR8_FIRST;
        value = gGameVars->vars8[id];
    }
    else if (id <= ROOM_VAR8_LAST)
    {
        id = id - ROOM_VAR8_FIRST;
        value = gGameVars->roomVars8[id];
    }
    else if (id <= VAR16_LAST)
    {
        id = id - VAR16_FIRST;
        value = gGameVars->vars16[id];
    }
    else
    {
        value = 0;
    }
    return value;
}

void write_var(u16 id, u16 value)
{
    if (id <= VAR8_LAST)
    {
        id = id - VAR8_FIRST;
        gGameVars->vars8[id] = value;
    }
    else if (id <= ROOM_VAR8_LAST)
    {
        id = id - ROOM_VAR8_FIRST;
        gGameVars->roomVars8[id] = value;
    }
    else if (id <= VAR16_LAST)
    {
        id = id - VAR16_FIRST;
        gGameVars->vars16[id] = value;
    }
}

void script_reader_free(void)
{
    heap_free(gScriptReadBits);
}

/* Copies the routine that reads the bits of the script commands into the RAM. */
void script_reader_alloc(void)
{
    void **dst = (void **)&gScriptReadBits;
    void *block;
    u32 size;

    size = (u32)tile_shift_copy;
    size -= (u32)var_block_routine;
    block = heap_alloc_block(0, size, gHeapTagScriptReader);
    *dst = block;
    CpuCopy16(var_block_routine, block, size);
}

/* Counts a 16-bit game variable down to 0 and returns it (not used). */
u32 var_count_down(u16 id)
{
    u16 *counter;
    u16 value;

    if (id <= VAR16_LAST)
    {
        id -= VAR16_FIRST;
        value = gGameVars->vars16[id];
        if (value != 0)
            value--;
        gGameVars->vars16[id] = value;
        return value;
    }
    return 0;
}

/* Counts a 16-bit game variable up to 0xFFFF and returns it. */
u16 var_count_up(u16 id)
{
    u16 value;

    if (id <= VAR16_LAST)
    {
        id -= VAR16_FIRST;
        value = gGameVars->vars16[id];
        if (value < 0xFFFF)
            value++;
        gGameVars->vars16[id] = value;
        return value;
    }
    return 0;
}

/* Sets a script variable: one of the thread, of the script or of the game. */
void set_script_var(u32 *vars, u32 *threadVars, s16 index, u32 value)
{
    if (index <= VAR_THREAD_LAST)
    {
        threadVars[index] = value;
    }
    else if (index <= VAR_SCRIPT_LAST)
    {
        vars[index - (VAR_THREAD_LAST + 1)] = value;
    }
    else
    {
        gGameVars->words[index - (VAR_SCRIPT_LAST + 1)] = value;
    }
}

u32 get_script_var(u32 *vars, u32 *threadVars, s16 index)
{
    u32 value;

    if (index <= VAR_THREAD_LAST)
    {
        value = threadVars[index];
    }
    else if (index > VAR_SCRIPT_LAST)
    {
        value = gGameVars->words[index - (VAR_SCRIPT_LAST + 1)];
    }
    else
    {
        value = vars[index - (VAR_THREAD_LAST + 1)];
    }
    return value;
}

/* Sets a variable of a script command: a script variable, a flag or a game variable. */
void set_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, u32 value)
{
    s16 flagId;

    if (id <= VAR_GAME_LAST)
    {
        set_script_var(vars, threadVars, id, value);
        return;
    }
    flagId = id - (VAR_GAME_LAST + 1);
    if (flagId <= THREAD_FLAG_LAST)
    {
        set_flag(localFlags, threadFlags, flagId, value);
        return;
    }
    if (flagId <= VAR16_LAST)
    {
        write_var(flagId, value);
    }
}

u32 get_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id)
{
    s16 offset;
    u32 value;

    if (id <= VAR_GAME_LAST)
    {
        return get_script_var(vars, threadVars, id);
    }
    offset = id - (VAR_GAME_LAST + 1);
    if (offset <= THREAD_FLAG_LAST)
    {
        return test_flag(localFlags, threadFlags, offset);
    }
    if (offset > VAR16_LAST)
    {
        value = 0;
    }
    else
    {
        value = read_var(offset);
    }
    return value;
}

void game_vars_free(void)
{
    heap_free(gGameVars);
    gGameVars = NULL;
}

/* Allocates the flags and variables of the game, all 0. */
void game_vars_alloc(void)
{
    struct GameVars **dst = &gGameVars;
    u32 size = sizeof(struct GameVars);
    void *block = heap_alloc_block(1, size, gHeapTagGameVars);

    *dst = block;
    MEM_FILL(0, block, size);
}

/* Script command: opens a text box. Arguments: the box, its top, the size (low byte: one of four heights, high byte: the
 * width in tiles, 0: that of the text), the frame and whether the box closes by itself, the sound, the texts. The box
 * stands in the middle and is kept on the screen. */
u32 cmd_text_box(void *ctx, struct TextLayer *text, void *unused, s32 *args)
{
    s32 top = args[1];
    u32 flags = args[3];
    u16 drawFlags = ((flags << 8) & 0x800) | (flags & 3);
    u16 height = gTextBoxHeights[(u8)args[2]];
    u16 width = (args[2] >> 8) & 0xFF;
    s32 left;

    if (width == 0)
        width = (lang_text_size(text, (u8 **)args[5]) >> 16) & 0xFF;
    left = 0x70 - (width + 2) * 4;
    if (left < 0)
        left = 10;
    else if (left > 0xE8 - width * 8)
        left = 0xE8 - width * 8;
    if (top < 0)
        top = 10;
    else if (top > 0x94 - height * 8)
        top = 0x94 - height * 8;
    text_box_open(text, (u8)args[0], (s16)left, (s16)top, width, (u8)height, 0, drawFlags, (u8)args[4],
                  (u8 **)args[5]);
    return 1;
}

enum
{
    SCREEN_TIMER_HIDE,
    SCREEN_TIMER_SHOW,
    SCREEN_TIMER_RUN,
    SCREEN_TIMER_STOP
};

/* Script command for the timer on the screen: hides it, shows it, lets it run or stops it. Its task sleeps while
 * it is hidden and runs neither. */
u32 cmd_screen_timer(void *unused0, void *unused1, s32 *args)
{
    switch (*args)
    {
    case SCREEN_TIMER_HIDE:
        gScreenTimer->shown = 0;
        if (!(gScreenTimer->shown | gScreenTimer->stopped))
            task_pause(&gScreenTimer->task);
        break;
    case SCREEN_TIMER_SHOW:
        gScreenTimer->shown = 1;
        screen_timer_set_gfx(gScreenTimer, gScreenTimer->tile, gScreenTimer->palette);
        task_resume(&gScreenTimer->task);
        break;
    case SCREEN_TIMER_RUN:
        gScreenTimer->stopped = 0;
        task_resume(&gScreenTimer->task);
        break;
    case SCREEN_TIMER_STOP:
        gScreenTimer->stopped = 1;
        if (!(gScreenTimer->shown | gScreenTimer->stopped))
            task_pause(&gScreenTimer->task);
        break;
    }
    return 1;
}

/* The arguments of cmd_change_bro_stats */
enum
{
    CHANGE_HP,
    CHANGE_BP
};

enum
{
    CHANGE_ADD,
    CHANGE_TAKE
};

/* Script command: adds to or takes from the HP or BP of a bro or of both. Arguments: the bro (2: both), HP or BP, add or
 * take, the amount. The HP stay above 0. */
u32 cmd_change_bro_stats(void *unused0, void *unused1, s32 *args)
{
    struct BroStats *hero;
    u32 stat;
    u32 op;
    s16 n;
    s16 value;

    if ((*args & 2) == 0)
    {
        hero = &gParty->bros[*args];
        args++;
        stat = *args++;
        switch (stat)
        {
        case CHANGE_HP:
            value = hero->hp;
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                value += *args;
                if (value > hero->maxHp)
                    value = hero->maxHp;
                break;
            case CHANGE_TAKE:
                value -= *args;
                if (value <= 0)
                    value = 1;
                break;
            }
            hero->hp = value;
            break;

        case CHANGE_BP:
            value = hero->bp;
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                value += *args;
                if (value > hero->maxBp)
                    value = hero->maxBp;
                break;
            case CHANGE_TAKE:
                value -= *args;
                if (value < 0)
                    value = 0;
                break;
            }
            hero->bp = value;
            break;
        }
    }
    else
    {
        hero = gParty->bros;
        args++;
        stat = *args++;
        switch (stat)
        {
        case CHANGE_HP:
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->hp + *args;
                    if (value > hero->maxHp)
                        value = hero->maxHp;
                    hero->hp = value;
                }
                break;
            case CHANGE_TAKE:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->hp - *args;
                    if (value <= 0)
                        value = 1;
                    hero->hp = value;
                }
                break;
            }
            break;

        case CHANGE_BP:
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->bp + *args;
                    if (value > hero->maxBp)
                        value = hero->maxBp;
                    hero->bp = value;
                }
                break;
            case CHANGE_TAKE:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->bp - *args;
                    if (value < 0)
                        value = 0;
                    hero->bp = value;
                }
                break;
            }
            break;
        }
    }
    return 1;
}
