/* agbcc: -fno-builtin */
/* Text object and text box setup, drawing, and the animated box sprites. */

#include <string.h>
#include "global.h"
#include "struct/sys.h"
#include "struct/text_printer.h"
#include "struct/text_obj.h"
#include "system/agb_main.h"
#include "text/text_box.h"
#include "system/ram_routines.h"
#include "text/text_window.h"
#include "text/text_printer.h"
#include "agb/libagbsyscall.h"
#include "globals.h"

extern const u8 gHeapTagTextLayer[];
extern const u8 gHeapTagTextTileHeap[];
extern const u8 gHeapTagTextTileBuffer[];
extern u8 gTextFrameTiles[];

/* Sets up a text object: clears both 0x34-byte text states (gTextCursor gets its defaults),
   allocates and clears the TextLayerState, builds a chain of recordCount records over the region
   [regionBase, regionBase + regionSize), and allocates textBlock, a 32-byte aligned buffer of
   regionSize bytes that mirrors the region (bufferOffset converts region addresses to it). */
struct TextLayer *text_layer_init(struct TextLayer *holder, u32 regionBase, u32 regionSize, u32 recordCount)
{
    void *table;
    u32 block;
    u32 aligned;

    MEM_FILL(0, gTextCursor, 0x34);
    MEM_FILL(0, gTextInsert, 0x34);
    gTextCursor->nextKeys = 1;
    gTextCursor->chooseKeys = 1;
    gTextCursor->cancelKeys = 2;
    gTextCursor->skipKeys = 1;
    gTextCursor->cancelChoice = 1;
    holder->state = heap_alloc_block(1, 0x1BC, gHeapTagTextLayer);
    MEM_FILL(0, holder->state, 0x1BC);
    table = heap_new(0x10, 1, gHeapTagTextTileHeap, 0);
    holder->heap = tile_heap_init(table, regionBase, regionSize, recordCount);
    block = (u32)heap_alloc_block(1, regionSize + 0x20, gHeapTagTextTileBuffer);
    holder->state->tileBlock = (u8 *)block;
    aligned = (block + 0x1F) & 0xFFFFFFE0;
    holder->state->bufferOffset = aligned - regionBase;
    holder->state->frameTiles = gTextFrameTiles;
    return holder;
}

/* Releases a text holder: frees its records, stops the song of each of the object's text
   boxes that is marked in visibleSlots (the song is picked by its mode in gTextSounds), then
   frees the object and its text block. keep bit 0 also frees the holder itself. */
void text_layer_destroy(struct TextLayer *holder, u32 keep)
{
    struct TextLayerState *obj;
    u8 *base;
    s32 index;
    if (holder->heap != NULL)
    {
        tile_heap_destroy(holder->heap, 3);
    }
    holder->heap = NULL;
    obj = holder->state;
    if (obj != NULL)
    {
        index = 0;
        base = (u8 *)obj;
        for (; index < TEXT_BOX_COUNT; index++, base += 0x4C)
        {
            if (((((u8)(text_open_boxes(holder->state) >> index)) ^ 1) & 1) == 0)
            {
                const u16 *songTable = gTextSounds;
                u8 *partMode = base + 0x41;
                if (sound_is_playing(songTable[(*partMode) >> 5]))
                {
                    sound_stop_song(songTable[(*partMode) >> 5]);
                }
            }
        }

        if (holder->state->tileBlock != NULL)
        {
            heap_free(holder->state->tileBlock);
        }
        heap_free(holder->state);
        holder->state = NULL;
    }
    if (keep & 1)
    {
        heap_delete(holder);
    }
}

/* Shows the text object on background layer `layer`, with its tile map and palette row (below 16: that of the
 * text, which is loaded into it). number, itemId and compare are what the insert codes of the texts print. */
void text_layer_set_bg(struct TextLayer *holder, u8 layer, u8 palette, u16 *tileMap, u8 fontGroup,
                       u16 blankTile, u32 *number, u16 *itemId, u32 *compare)
{
    const u8 *src;
    {
        struct TextLayerState *obj = holder->state;

        obj->bgCnt = (u16 *)&REG_BUF_BG0CNT + layer;
        obj->bgHofs = (u16 *)&REG_BUF_BG0HOFS + layer * 2;
        obj->bgVofs = (u16 *)&REG_BUF_BG0VOFS + layer * 2;
        obj->bgLayer = layer;
    }
    holder->state->palette = palette;
    {
        struct TextLayerState *obj = holder->state;

        obj->tileMap = tileMap;
        obj->blankTile = blankTile;
    }
    {
        struct TextLayerState *obj = holder->state;

        obj->mappedBoxes = 0;
        obj->openBoxes = 0;
    }
    holder->state->busyBoxes = 0;
    holder->state->fontGroup = fontGroup;
    gTextInsert->number = number;
    gTextInsert->itemId = itemId;
    gTextInsert->compare = compare;
    if (palette < 16)
    {
        src = gTextPalettes;
        if (gSys.gbPlayer)
            src += 0x20;
        CpuFastCopy(src, BG_PALETTE(palette), 0x20);
        gSys.bgPalDirty |= 1 << palette;
    }
}

/* Draws one text box into a slot of the text holder: sizes the box (w/h are in tiles, 0 w = measure the
 * text from the language table), clears the slot's old box, allocates and clears its tile buffer,
 * draws the frame in the style given by TEXT_BOX_FRAME(flags), and DMAs the buffer to VRAM (or queues the DMA
 * when the slot is in the queue mask). */
void text_box_open(holder, slotIndex, left, top, width, height, a6, flags, sound,
                   langTable) struct TextLayer *holder;
u8 slotIndex;
u16 left;
u16 top;
u8 width;
u8 height;
u16 a6;
u16 flags;
u8 sound;
u8 **langTable;
{
    struct TextBox *slot;
    struct TextLayerState *obj;
    u8 *text;
    u32 tileBuf;
    u32 size;
    s16 sx;
    s16 sy;

    if (width == 0)
        width = lang_text_size(holder, langTable) >> 16;
    text = langTable[gSys.lang];
    if (TEXT_BOX_FRAME(flags) == 2)
    {
        if (height < 4)
            height = 4;
        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }
    width += 4;
    height += 2;
    if (slotIndex != 4)
    {
        text_box_close(holder, 4);
        text_layer_copy_maps(holder, 0x10);
    }
    slot = &holder->state->boxes[slotIndex];
    slot->x = left;
    slot->y = top;
    slot->width = width;
    slot->height = height;
    slot->flags = flags;
    slot->sound = sound;
    slot->soundMode = 0;
    slot->fast = 0;
    slot->cleared = 1;
    slot->paused = 0;
    slot->skipPauses = 0;
    slot->resumeText = NULL;
    slot->waitFrames = 0;
    slot->tall = 0;
    slot->size16 = 0;
    slot->hflip = 0;
    slot->vflip = 0;
    slot->ofsY = 0;
    slot->ofsX = 0;
    size = (width + 1) * (height + 1) * 32;
    tileBuf = slot->buffer = tile_heap_alloc(holder->heap, size) + holder->state->bufferOffset;
    MEM_FILL(0, (void *)tileBuf, size);
    sx = left;
    sy = top;
    text_box_map_tiles(holder, slot, sx, sy, width + 1, height + 1);
    text_box_set_pointer((u32)holder, slot, slotIndex, width, height, a6, flags);
    text += 2;
    left = sx % 8;
    top = sy % 8;
    text_printer_setup(&slot->printer, (void *)tileBuf, width + 1, left + 16, 24 - left, 0, 0, 6, 1,
                       holder->state->fontGroup);
    text_set_string(&slot->printer, 0, (s16)top + 9 + (height - 4 <= 5 ? gTextBoxTopGaps[height - 4] : 3),
                    text);
    holder->state->busyBoxes |= holder->state->openBoxes |= 1 << slotIndex;
    switch (TEXT_BOX_FRAME(flags))
    {
    case 1:
        text_box_draw_speech_frame(holder, tileBuf, left, top, width, height);
        text_box_fill_white((u32)holder, tileBuf, left, top, width, height);
        break;
    case 2:
        text_box_draw_shout_frame(holder, tileBuf, left, top, width, height);
        text_box_fill_white((u32)holder, tileBuf, left, top, width, height);
        break;
    case 3:
        text_box_draw_plaque_frame(holder, tileBuf, left, top, width, height);
        text_box_fill_blue((u32)holder, tileBuf, left, top, width, height);
        break;
    default:
        MEM_FILL(0, (void *)tileBuf, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->state;
    if ((obj->mappedBoxes >> slotIndex) & 1)
    {
        dma_copy_or_queue((const void *)tileBuf, (void *)(tileBuf - obj->bufferOffset),
                          (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        DmaSet(3, tileBuf, tileBuf - obj->bufferOffset,
               (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | ((DMA_ENABLE | DMA_32BIT) << 16));
    }
}

/*
 * Sets up text box `index` of the holder at (x, y), sized in 8x8 tiles (width, height): fills in the
 * slot's geometry, flags and sound, clears its tile buffer, lays the text out, draws the box frame for
 * its style (TEXT_BOX_FRAME(flags)) and queues the tiles for DMA upload.
 */
void text_box_open_text(struct TextLayer *holder, u8 index, s16 x, s16 y, u8 width, u8 height, u16 a6,
                        u16 flags, u8 sound, u8 *text)
{
    struct TextBox *slot;
    struct TextLayerState *obj;
    u32 tiles;
    u32 byteSize;
    s32 row;
    s32 pos;
    u8 line;

    if (width == 0)
        width = text_box_text_size(holder, text, 0) >> 16;
    if (TEXT_BOX_FRAME(flags) == 2)
    {
        if (height < 4)
            height = 4;
        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }
    width += 4;
    height += 2;
    slot = &holder->state->boxes[index];
    slot->x = x;
    slot->y = y;
    slot->width = width;
    slot->height = height;
    slot->flags = flags;
    slot->sound = sound;
    slot->soundMode = 0;
    slot->fast = 0;
    slot->cleared = 1;
    slot->paused = 0;
    slot->skipPauses = 0;
    slot->resumeText = NULL;
    slot->waitFrames = 0;
    slot->tall = 0;
    slot->size16 = 0;
    slot->hflip = 0;
    slot->vflip = 0;
    slot->ofsY = 0;
    slot->ofsX = 0;
    byteSize = (width + 1) * (height + 1) * 32;
    tiles = slot->buffer = tile_heap_alloc(holder->heap, byteSize) + holder->state->bufferOffset;
    MEM_FILL(0, (void *)tiles, byteSize);
    text_box_map_tiles(holder, slot, x, y, width + 1, height + 1);
    text_box_set_pointer((u32)holder, slot, index, width, height, a6, flags);
    text += 2;
    x = x % 8;
    y = y % 8;
    text_printer_setup(&slot->printer, (void *)tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1,
                       holder->state->fontGroup);
    row = y + 9;
    if (height - 4 <= 5)
    {
        pos = row + gTextBoxTopGaps[height - 4];
        line = pos;
    }
    else
    {
        pos = row + 3;
        line = pos;
    }
    text_set_string(&slot->printer, 0, line, text);
    holder->state->busyBoxes |= holder->state->openBoxes |= 1 << index;
    switch (TEXT_BOX_FRAME(flags))
    {
    case 1:
        text_box_draw_speech_frame(holder, tiles, x, y, width, height);
        text_box_fill_white((u32)holder, tiles, x, y, width, height);
        break;
    case 2:
        text_box_draw_shout_frame(holder, tiles, x, y, width, height);
        text_box_fill_white((u32)holder, tiles, x, y, width, height);
        break;
    case 3:
        text_box_draw_plaque_frame(holder, tiles, x, y, width, height);
        text_box_fill_blue((u32)holder, tiles, x, y, width, height);
        break;
    default:
        MEM_FILL(0, (void *)tiles, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->state;
    if ((obj->mappedBoxes >> index) & 1)
    {
        dma_copy_or_queue((const void *)tiles, (void *)(tiles - obj->bufferOffset),
                          (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        DmaSet(3, tiles, tiles - obj->bufferOffset,
               (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | ((DMA_ENABLE | DMA_32BIT) << 16));
    }
}

extern u8 *gTextMarkSelected;
extern u8 *gTextMarkOther;

u16 text_layer_update(struct TextLayer *holder)
{
    struct TextCursor *st;
    struct TextBox *slot;
    struct TextPrinter *printer;
    struct TextPrinter copy;
    u16 lineY;
    u16 drawn;
    u16 tmp;
    u16 cleared;
    s16 i;
    u8 count;
    s32 c;
    u32 mode;
    u32 w;
    u32 snd;

    if (holder->state->openBoxes == 0)
        return 0;
    holder->state->frame++;
    if (holder->state->cursorOff)
    {
        gTextCursor->kind = 0;
        gTextCursor->on = 0;
        holder->state->cursorOff = 0;
    }
    else if (holder->state->waitsForKey)
    {
        st = gTextCursor;
        if ((count = st->count) > 1)
        {
            if (gSys.keys[0].held & 0x40)
            {
                if (gSys.keys[0].fired & 0x40)
                {
                    if (st->choice != 0)
                        st->choice--;
                    else
                        st->choice = count - 1;
                    play_sound(0x4E, -1);
                }
            }
            else if (gSys.keys[0].held & 0x20)
            {
                if (gSys.keys[0].fired & 0x20)
                {
                    if (st->choice != 0)
                        st->choice--;
                    else
                        st->choice = count - 1;
                    play_sound(0x4E, -1);
                }
            }
            else if (gSys.keys[0].held & 0x80)
            {
                if (gSys.keys[0].fired & 0x80)
                {
                    if (st->choice < *(vu8 *)&st->count - 1)
                        st->choice++;
                    else
                        st->choice = 0;
                    play_sound(0x4E, -1);
                }
            }
            else if (gSys.keys[0].held & 0x10)
            {
                if (gSys.keys[0].fired & 0x10)
                {
                    if (st->choice < *(vu8 *)&st->count - 1)
                        st->choice++;
                    else
                        st->choice = 0;
                    play_sound(0x4E, -1);
                }
            }
            st->x = gTextCursor->choiceX[gTextCursor->choice];
            st->y = gTextCursor->choiceY[gTextCursor->choice];
        }
        else if (st->count == 0)
        {
            slot = &holder->state->boxes[holder->state->choiceBox];
            st->x = slot->width * 8 + slot->x - 0x11;
            st->y = slot->height * 8 + slot->y - 0x14;
            holder->state->cursorNew++;
            gTextCursor->count++;
        }
        if (holder->state->cursorNew)
        {
            st->on = 1;
            st->frame = 0;
            st->timer = 1;
            holder->state->cursorNew = 0;
        }
        else if (gTextCursor->count > 1)
        {
            if (gTextCursor->chooseKeys & gSys.keys[0].pressed)
            {
                play_sound(0x60, -1);
                holder->state->waitsForKey = 0;
                holder->state->cursorOff = 1;
                gTextCursor->cancelChoice = 1;
                gTextCursor->count = 0;
            }
            else if (gTextCursor->cancelChoice < gTextCursor->count &&
                     (gTextCursor->cancelKeys & gSys.keys[0].pressed))
            {
                play_sound(0x61, -1);
                holder->state->waitsForKey = 0;
                holder->state->cursorOff = 1;
                gTextCursor->choice = gTextCursor->cancelChoice;
                gTextCursor->cancelChoice = 1;
                gTextCursor->count = 0;
            }
        }
        else if (gTextCursor->nextKeys & gSys.keys[0].pressed)
        {
            holder->state->waitsForKey = 0;
            holder->state->cursorOff = 1;
            gTextCursor->count = 0;
        }
        text_cursor_draw(holder, st);
    }
    else if (gTextCursor->skipKeys & gSys.keys[0].pressed)
    {
        holder->state->skip = 1;
    }

    cleared = 0;
    drawn = 0;
    tmp = 0;
    holder->state->busyBoxes = 0x7F;
    if (!holder->state->skip)
        tmp = holder->state->frame != 1;
    for (i = 0, slot = holder->state->boxes; i < TEXT_BOX_COUNT; i++, slot++)
    {
        if ((((u8)(holder->state->openBoxes >> i)) ^ 1) & 1)
            continue;
        if (tmp)
        {
            text_box_draw_pointer(holder, slot, i);
            drawn |= 1 << i;
            continue;
        }
        if (slot->cleared)
        {
            text_box_draw_pointer(holder, slot, i);
            holder->state->openBoxes &= ~(1 << i);
            holder->state->mappedBoxes |= 1 << i;
            slot->soundMode = 0;
            slot->cleared = 0;
            cleared |= 1 << i;
            drawn |= 1 << i;
            continue;
        }
        if (slot->paused)
        {
            text_box_draw_pointer(holder, slot, i);
            slot->soundMode = 0;
            drawn |= 1 << i;
            continue;
        }
        if (holder->state->waitsForKey && holder->state->choiceBox == i)
        {
            text_box_draw_pointer(holder, slot, i);
            slot->soundMode = 0;
            drawn |= 1 << i;
            continue;
        }
        if (slot->waitFrames != 0)
        {
            text_box_draw_pointer(holder, slot, i);
            slot->soundMode = 0;
            slot->waitFrames--;
            drawn |= 1 << i;
            continue;
        }
        printer = &slot->printer;
        slot->dirtyLength = 0;
        mode = slot->soundMode;
    loop:
        c = text_print_char(printer);
        if (c == 0)
            continue;
        if (c != 0xFF00)
        {
            switch ((c & 0xFFE0) == 0xFF00 ? c & 0x1F : 0)
            {
            case 0:
                slot->fast = slot->fast | holder->state->skip;
                if (mode != 0)
                {
                    if (slot->fast)
                        mode = 2;
                }
                else
                {
                    mode = 1;
                }
                slot->dirtyLength = 1;
                if (slot->fast || c == 0xFF)
                    goto loop;
                break;
            case 1:
                text_box_new_page(holder, slot);
                slot->cleared = 1;
                slot->fast = 0;
                mode = 0;
                snd = slot->sound;
                if (snd > 4)
                {
                    sound_stop_song(gTextSounds[snd]);
                    slot->sound = 1;
                }
                goto loop;
            case 3:
                slot->fast = 1;
                mode = 2;
                goto loop;
            case 4:
                if (gTextCursor->count == 0)
                {
                    if (slot->fast && (mode & 1))
                        mode = 2;
                    gTextCursor->kind = 2;
                    gTextCursor->choice = 0;
                    holder->state->cursorOff = 0;
                    holder->state->cursorNew++;
                }
                gTextCursor->choiceX[gTextCursor->count] = ((slot->x & ~7) + printer->x) + 11;
                gTextCursor->choiceY[gTextCursor->count] = (u16)((slot->y & ~7) + printer->y) + -7;
                gTextCursor->count++;
                goto loop;
            case 5:
                if (slot->skipPauses)
                {
                    slot->skipPauses--;
                    goto loop;
                }
                if (mode & 1)
                    mode = 0;
                slot->paused = 1;
                break;
            case 11:
                c = *printer->text++;
                tmp = slot->y % 8;
                memcpy(&copy, printer, 0x14);
                w = text_measure_pages(copy, 0) & 0xFFFF;
                switch (c)
                {
                case 0:
                    lineY = 9;
                    break;
                case 1:
                    lineY = (u16)((slot->height - 1) * 8 - w + 10) >> 1;
                    break;
                case 2:
                    lineY = (slot->height - 1) * 8 - w - 4;
                    break;
                }
                text_set_string(printer, 0, tmp + lineY, printer->text);
                goto loop;
            case 12:
                if (mode & 1)
                    mode = 0;
                slot->waitFrames = *printer->text++;
                break;
            case 13:
                c = *printer->text++;
                slot->resumeText = printer->text;
                if (*gTextInsert->compare != c)
                    printer->text = gTextMarkOther;
                else
                    printer->text = gTextMarkSelected;
                goto loop;
            case 14:
                printer->text++;
                slot->resumeText = printer->text;
                printer->text = copy_item_name(slot->insert, *gTextInsert->itemId);
                goto loop;
            case 15:
                printer->text++;
                slot->resumeText = printer->text;
                printer->text = format_decimal(slot->insert, 0, *gTextInsert->number);
                goto loop;
            case 16:
                c = *printer->text++;
                slot->resumeText = printer->text;
                printer->text = format_decimal(slot->insert, c, *gTextInsert->number);
                goto loop;
            case 17:
                if (gTextCursor->count == 0)
                {
                    u32 kind;

                    gTextCursor->kind = (kind = *printer->text++) & 3;
                }
                else
                    printer->text++;
                if (mode & 1)
                    mode = 0;
                slot->fast = 0;
                holder->state->waitsForKey = 1;
                holder->state->choiceBox = i;
                break;
            case 10:
                if (mode & 1)
                    mode = 0;
                if (slot->resumeText == NULL)
                {
                    if (slot->flags & TEXT_BOX_AUTO_CLOSE)
                    {
                        if (!holder->state->cursorOff && !holder->state->waitsForKey)
                        {
                            holder->state->openBoxes |= cleared;
                            text_box_close(holder, i);
                            holder->state->openBoxes &= ~cleared;
                            cleared = 0;
                            text_sound_update((u32)holder, slot->sound, mode);
                            slot->soundMode = 0;
                            continue;
                        }
                    }
                    else
                    {
                        holder->state->busyBoxes &= ~(1 << i);
                    }
                    printer->text -= 2;
                    if (!(slot->fast | slot->cleared))
                    {
                        text_box_draw_pointer(holder, slot, i);
                        drawn |= 1 << i;
                        text_sound_update((u32)holder, slot->sound, mode);
                        slot->soundMode = 0;
                        continue;
                    }
                    break;
                }
                printer->text = slot->resumeText;
                slot->resumeText = NULL;
                goto loop;
            }
        }
        if (slot->dirtyLength)
        {
            dma_copy_or_queue((const void *)slot->buffer,
                              (void *)(slot->buffer - holder->state->bufferOffset),
                              (slot->width + 1) * (slot->height + 1) * 32, 0x20, 0);
            slot->dirtyLength = 0;
        }
        text_box_draw_pointer(holder, slot, i);
        drawn |= 1 << i;
        text_sound_update((u32)holder, slot->sound, mode);
        slot->soundMode = (mode == 0 || mode == 2) ? 0 : 3;
    }
    if (drawn == 0 || holder->state->frame > 1)
        holder->state->frame = 0;
    if (!(holder->state->flags.byte & 2))
        text_layer_copy_maps(holder, holder->state->openBoxes ^ holder->state->mappedBoxes);
    holder->state->mappedBoxes = holder->state->openBoxes;
    holder->state->busyBoxes &= drawn;
    do
    {
        holder->state->skip = 0;
    } while (0);
    return drawn;
}

#define OAM_ATTR1_SIZE_1 0x4000 // 16x16 for a square sprite
#define OAM_ATTR2_PALETTE(n) ((n) << 12)

/* Fills row y of the slot map, columns x to xEnd - 1, with the fill tile. */
static inline void fill_map_row(struct TextLayer *holder, u16 y, u16 x, u8 xEnd)
{
    for (; x < xEnd; x++)
        holder->state->tileMap[(y << 5) + x] = holder->state->blankTile;
}

void text_layer_close_boxes(struct TextLayer *holder)
{
    struct TextLayerState *st;
    struct TextLayerState *curState;
    u16 i;
    u8 inactive;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    struct TextBox *slot;

    for (i = 0, slot = holder->state->boxes; i < TEXT_BOX_COUNT; i++, slot++)
    {
        inactive = ((holder->state->openBoxes >> i) ^ 1) & 1;
        st = holder->state;
        if (inactive == 0)
        {
            col = slot->x >> 3;
            row = slot->y >> 3;
            colEnd = slot->width + col + 1;
            rowEnd = slot->height + row + 1;
            tile_heap_free(holder->heap, slot->buffer - st->bufferOffset);
            slot->buffer = 0;
            for (y = row; y < rowEnd; y++)
                fill_map_row(holder, y, col, colEnd);
            slot->printer.text = NULL;
            st = holder->state;
        }
    }
    st->busyBoxes = 0;
    st->openBoxes = 0;
    curState = holder->state;
    if (curState->flags.byte & 4)
    {
        REG_BUF_DISPCNT ^= DISPCNT_WIN0_ON;
        *curState->bgHofs = 0;
        *curState->bgVofs = 0;
        curState->scrollY = 0;
        curState->scrollX = 0;
        curState->flags.bits.scrolling = 0;
    }
}

/* Clears the map rectangle of an active slot: frees its heap block, blanks its cells, and clears
 * its bit in slotMask. When no slot is active any more, resets the scroll position if flag bit 2
 * is set. */
void text_box_close(struct TextLayer *holder, u16 slot)
{
    struct TextLayerState *state;
    struct TextLayerState *curState;
    struct TextBox *slotRec;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    u32 one;

    state = holder->state;
    if (!text_box_closed(state, slot))
    {
        slotRec = &state->boxes[slot];
        col = slotRec->x >> 3;
        row = slotRec->y >> 3;
        colEnd = slotRec->width + col + 1;
        rowEnd = slotRec->height + row + 1;
        tile_heap_free(holder->heap, slotRec->buffer - state->bufferOffset);
        slotRec->buffer = 0;
        for (y = row; y < rowEnd; y++)
            fill_map_row(holder, y, col, colEnd);
        holder->state->openBoxes &= ~((one = 1) << slot);
        holder->state->busyBoxes &= holder->state->openBoxes;
        slotRec->printer.text = NULL;
        curState = holder->state;
        if (curState->openBoxes == 0 && curState->flags.bits.scrolling & one)
        {
            REG_BUF_DISPCNT ^= DISPCNT_WIN0_ON;
            *curState->bgHofs = 0;
            *curState->bgVofs = 0;
            curState->scrollY = 0;
            curState->scrollX = 0;
            curState->flags.bits.scrolling = 0;
        }
    }
}

/*
 * Copies the map rectangles of the object's state to VRAM by DMA. Bit i of mask selects slot i (5 slots): a set
 * bit copies now, a clear bit is passed on as deferred. The rectangle starts at the slot's tile (x, y) in the
 * 32-tile-wide map, and its byte size runs from there to its last row and column.
 */
void text_layer_copy_maps(struct TextLayer *holder, u8 mask)
{
    struct TextLayerState *state;
    struct TextBox *slot;
    u8 *vram;
    s16 i;

    if (mask != 0)
    {
        state = holder->state;
        vram = (u8 *)(((*state->bgCnt & 0x1F00) << 3) + 0x06000000);
        for (i = 0, slot = state->boxes; i < TEXT_BOX_COUNT; i++, slot++)
        {
            u8 deferred = ((mask >> i) ^ 1) & 1;
            if (deferred == 0)
            {
                u16 tileX = slot->x >> 3;
                u16 tileY = slot->y >> 3;
                register u32 row asm("r0") = tileY << 5;
                register u32 cell asm("r1") = row + tileX;
                u8 **pmap = (u8 **)&holder->state->tileMap;
                register u32 index asm("r5") = cell << 1;
                u8 *dst = *pmap + index;
                u32 size =
                    *pmap + ((slot->height + tileY + 1) << 6) + (((slot->width + tileX) << 1) + 4) - dst;

                dma_copy_or_queue(dst, vram + index, size, 0x20, deferred);
            }
        }
    }
}

/* Sets the state's velocity and wall position from (x, y) and speed, and when the box is not
   set up yet, sizes the box to the active slot rectangles and turns on the window. mode bit 0:
   x and y are in tiles (shifted to 1/16 units); mode bits 1-2 == 1: (x, y) is a direction and
   speed is an encoded speed (bit 6 set: 4 * low nibble, else speed * 64), normalised by its length. */
void text_layer_scroll_start(struct TextLayer *holder, u8 mode, s16 x, s16 y, s16 speed)
{
    struct TextLayerState *state;
    struct TextBox *slot;
    s16 i;
    u8 inactive;

    if (mode & 1)
    {
        x <<= 4;
        y <<= 4;
    }
    if (((mode >> 1) & 3) == 1)
    {
        s32 dist = SQRT((x * x + y * y) << 4);

        if (speed & 0x40)
            speed = (speed & 0xF) << 2;
        else
            speed = speed << 6;
        holder->state->velX = speed * x / dist;
        holder->state->velY = speed * y / dist;
    }
    else
    {
        holder->state->velX = (x << 4) / speed;
        holder->state->velY = (y << 4) / speed;
    }
    holder->state->targetX = (x << 16) >> 12;
    holder->state->targetY = (y << 16) >> 12;
    if ((holder->state->flags.byte & 4) == 0)
    {
        holder->state->boxX1 = holder->state->boxY1 = holder->state->posX = holder->state->posY = 0;
        holder->state->boxX0 = 0xF0;
        holder->state->boxY0 = 0xA0;
        holder->state->flags.bits.scrolling = 1;
        /* the box is the bounding rectangle of the active slots */
        for (i = 0, slot = holder->state->boxes; i < TEXT_BOX_COUNT; i++, slot++)
        {
            state = holder->state;
            inactive = ((state->openBoxes >> i) ^ 1) & 1;
            if (inactive == 0)
            {
                if (slot->x < state->boxX0)
                    state->boxX0 = slot->x;
                if (slot->y < holder->state->boxY0)
                    holder->state->boxY0 = slot->y;
                if (slot->x + slot->width * 8 > holder->state->boxX1)
                    holder->state->boxX1 = slot->x + slot->width * 8;
                if (slot->y + slot->height * 8 > holder->state->boxY1)
                    holder->state->boxY1 = slot->y + slot->height * 8;
            }
        }
        state = holder->state;
        *state->bgHofs = 0;
        *state->bgVofs = 0;
        /* DISPCNT: enable window 0; WIN0H/WIN0V, WININ and WINOUT are shadowed at 0x02000040+ */
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BUF_WIN0H = (state->boxX0 << 8) | state->boxX1;
        REG_BUF_WIN0V = (state->boxY0 << 8) | state->boxY1;
        REG_BUF_WININ = WIN_ALL_LAYERS;
        REG_BUF_WINOUT = WIN_BG1 | WIN_BG2 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS;
    }
}

/* While the box is moving (flag 4): advances its position and velocity, stops each axis at its wall,
   keeps the box edges on screen (240x160), and sets the scroll registers and the box window registers
   to follow the box. */
void text_layer_scroll_step(struct TextLayer *holder)
{
    s16 dx;
    s16 dy;
    s32 scrollX;
    s32 scrollY;

    if (holder->state->flags.byte & 4)
    {
        holder->state->posX += holder->state->velX;
        holder->state->posY += holder->state->velY;
        dx = (s16)holder->state->posX / 16 - holder->state->scrollX;
        dy = (s16)holder->state->posY / 16 - holder->state->scrollY;
        holder->state->boxX0 += dx;
        holder->state->boxY0 += dy;
        holder->state->boxX1 += dx;
        holder->state->boxY1 += dy;
        if ((s16)holder->state->velX >= 0)
        {
            if ((s16)holder->state->posX >= (s16)holder->state->targetX)
            {
                holder->state->posX = holder->state->targetX;
                holder->state->velX = 0;
            }
            if (holder->state->boxX0 > 0xF0)
                holder->state->boxX0 = 0xF0;
            if (holder->state->boxX1 > 0xF0)
                holder->state->boxX1 = 0xF0;
        }
        else
        {
            if ((s16)holder->state->posX <= (s16)holder->state->targetX)
            {
                holder->state->posX = holder->state->targetX;
                holder->state->velX = 0;
            }
            if (holder->state->boxX0 < 0)
                holder->state->boxX0 = 0;
            if (holder->state->boxX1 < 0)
                holder->state->boxX1 = 0;
        }
        if ((s16)holder->state->velY >= 0)
        {
            if ((s16)holder->state->posY >= (s16)holder->state->targetY)
            {
                holder->state->posY = holder->state->targetY;
                holder->state->velY = 0;
            }
            if (holder->state->boxY0 > 0xA0)
                holder->state->boxY0 = 0xA0;
            if (holder->state->boxY1 > 0xA0)
                holder->state->boxY1 = 0xA0;
        }
        else
        {
            if ((s16)holder->state->posY <= (s16)holder->state->targetY)
            {
                holder->state->posY = holder->state->targetY;
                holder->state->velY = 0;
            }
            if (holder->state->boxY0 < 0)
                holder->state->boxY0 = 0;
            if (holder->state->boxY1 < 0)
                holder->state->boxY1 = 0;
        }
        scrollX = (s16)holder->state->posX / 16;
        holder->state->scrollX = scrollX;
        scrollX = -scrollX;
        REG_BUF_BG0HOFS = scrollX;
        scrollY = (s16)holder->state->posY / 16;
        holder->state->scrollY = scrollY;
        scrollY = -scrollY;
        REG_BUF_BG0VOFS = scrollY;
        REG_BUF_WIN0H = (holder->state->boxX0 << 8) | holder->state->boxX1;
        REG_BUF_WIN0V = (holder->state->boxY0 << 8) | holder->state->boxY1;
    }
}

/*
 * Writes the OAM entry of one animated box sprite (palette 15) at its position in the scrolled
 * box, skipping it when it is off screen, and steps its animation: kind 0 bobs up and down
 * (tile 4), kind 1 blinks between tiles 0x11 and 0x12, kind 2 is a 16x16 sprite that sways
 * left and right (tile 0).
 */
void text_cursor_draw(struct TextLayer *holder, struct TextCursor *box)
{
    struct TextLayerState *st;
    u16 *oam;
    s16 x;
    u16 y;
    s16 screenY;

    oam = gSys.oamCur;
    st = holder->state;
    x = box->x + st->scrollX;
    y = box->y + st->scrollY;
    if (x >= -12 && x <= 252)
    {
        screenY = y;
        if (screenY >= -12)
        {
            if (screenY <= 172)
            {
                switch ((u32)box->kind)
                {
                case 0:
                    /* attr0: bob 3 pixels every 20 frames */
                    switch (box->frame)
                    {
                    case 0:
                        *oam++ = (screenY + 3) & 0xFF;
                        break;
                    case 1:
                        *oam++ = (screenY + 6) & 0xFF;
                        break;
                    }
                    *oam++ = (x + 1) & 0x1FF;
                    if (box->timer > 20)
                    {
                        box->frame ^= 1;
                        box->timer = 0;
                    }
                    *oam++ = OAM_ATTR2_PALETTE(15) | 4;
                    break;
                case 1:
                    /* the original masks y with 0x1FF and x with 0xFF here */
                    *oam++ = (screenY + 3) & 0x1FF;
                    *oam++ = (box->x + st->scrollX + 1) & 0xFF;
                    /* tile 0x11 for 40 frames, then 0x12 for 20 */
                    switch (box->frame)
                    {
                    case 0:
                        if (box->timer > 40)
                        {
                            box->frame = 1;
                            box->timer = 0;
                        }
                        break;
                    case 1:
                        if (box->timer > 20)
                        {
                            box->frame = 0;
                            box->timer = 0;
                        }
                        break;
                    }
                    *oam++ = (box->frame + 0x11) | 0xF000U;
                    break;
                case 2:
                    *oam++ = (screenY - 8) & 0xFF;
                    /* attr1: sway from x-16 to x-12 and back, slower at the far end */
                    switch (box->frame)
                    {
                    case 0:
                        *oam++ = ((x - 16) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer != 0)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 1:
                        *oam++ = ((x - 15) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer != 0)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 2:
                        *oam++ = ((x - 14) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 2)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 3:
                        *oam++ = ((x - 13) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 4)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 4:
                        *oam++ = ((x - 12) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 6)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 5:
                        *oam++ = ((x - 13) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 4)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 6:
                        *oam++ = ((x - 14) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 2)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 7:
                        *oam++ = ((x - 15) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer != 0)
                        {
                            box->frame = 0;
                            box->timer = 0;
                        }
                        break;
                    }
                    *oam++ = OAM_ATTR2_PALETTE(15);
                    break;
                }
                box->timer++;
                oam++; /* attr3 is left alone */
                gSys.oamCur = oam;
            }
        }
    }
}

/* Writes one OAM entry (palette 15, attr3 left alone) for a text box's pointer sprite at its
 * position plus offsets and the object's scroll, unless it has no style or is off screen. */
void text_box_draw_pointer(struct TextLayer *holder, struct TextBox *ent, u16 index)
{
    struct TextLayerState *st;
    u16 *oam;
    s32 xSum;
    s16 x;
    u16 y;
    s16 screenY;

    if ((ent->flags & TEXT_BOX_POINTER_SHOWN) != 0)
    {
        s32 ofsX = ent->ofsX;
        xSum = (u16)ent->x + ofsX;
        st = holder->state;
        xSum += st->scrollX;
        y = ent->y + ent->ofsY + st->scrollY;
        x = xSum;
        if (x >= -12 && x <= 252)
        {
            screenY = y;
            if (screenY >= -12)
            {
                if (screenY <= 172)
                {
                    oam = gSys.oamCur;
                    /* attr0: y, tall shape */
                    *oam = (ent->tall << 15) | (screenY & 0xFF);
                    oam++;
                    /* attr1: x, 16x16 size, vertical and horizontal flip */
                    *oam = (ent->size16 << 14) | (x & 0x1FF) | (ent->vflip << 13) | (ent->hflip << 12);
                    oam++;
                    /* attr2: tile, palette 15 */
                    *oam = ent->tile | OAM_ATTR2_PALETTE(15);
                    oam += 2;
                    gSys.oamCur = oam;
                }
            }
        }
    }
}
