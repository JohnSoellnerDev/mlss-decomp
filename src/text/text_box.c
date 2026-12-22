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

extern const u8 gTextObjTag[];
extern const u8 gTextTableTag[];
extern const u8 gTextBlockTag[];
extern u8 gTextFrameTiles[];

/* gTextInsertState: what the text's insert codes print (flags_vars_setup_bg_layer sets them). */
struct TextVars
{
    u32 *number;        /* code 0x0F, 0x10: the number */
    u16 *itemId;        /* code 0x0E: the item whose name */
    u32 *compare;       /* code 0x0D: compared with the code's argument */
};

#define TEXT_VARS ((struct TextVars *)gTextInsertState)

/* Sets up a text object: clears both 0x34-byte text states (gTextBoxState gets its defaults),
   allocates and clears the TextObj, builds a chain of recordCount records over the region
   [regionBase, regionBase + regionSize), and allocates textBlock, a 32-byte aligned buffer of
   regionSize bytes that mirrors the region (bufferOffset converts region addresses to it). */
struct TextHolder *init_text_obj(struct TextHolder *holder, u32 regionBase, u32 regionSize, u32 recordCount)
{
    struct TextCursor *state;
    void *table;
    u32 block;
    u32 aligned;

    ((void (*)(u32, void *, u32))gMemRoutines)(0, gTextBoxState, 0x34);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gTextInsertState, 0x34);
    state = gTextBoxState;
    state->nextKeys = 1;
    state->chooseKeys = 1;
    state->cancelKeys = 2;
    state->skipKeys = 1;
    state->cancelChoice = 1;
    holder->obj = heap_alloc_raw(1, 0x1BC, gTextObjTag);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, holder->obj, 0x1BC);
    table = heap_alloc2(0x10, 1, gTextTableTag, 0);
    holder->records = build_record_chain(table, regionBase, regionSize, recordCount);
    block = (u32)heap_alloc_raw(1, regionSize + 0x20, gTextBlockTag);
    holder->obj->textBlock = (u8 *)block;
    aligned = (block + 0x1F) & 0xFFFFFFE0;
    holder->obj->bufferOffset = aligned - regionBase;
    holder->obj->frameTiles = gTextFrameTiles;
    return holder;
}

/* Releases a text holder: frees its records, stops the song of each of the object's text
   boxes that is marked in visibleSlots (the song is picked by its mode in gTextModeTable), then
   frees the object and its text block. keep bit 0 also frees the holder itself. */
void release_obj_parts(struct TextHolder *holder, u32 keep)
{
    struct TextObj *obj;
    u8 *base;
    s32 index;
    if (holder->records != NULL)
    {
        free_text_pair(holder->records, 3);
    }
    holder->records = NULL;
    obj = holder->obj;
    if (obj != NULL)
    {
        index = 0;
        base = (u8 *)obj;
        for (; index < TEXT_SLOT_COUNT; index++, base += 0x4C)
        {
            if (((((u8)(holder->obj->visibleSlots >> index)) ^ 1) & 1) == 0)
            {
                const u16 *songTable = gTextModeTable;
                u8 *partMode = base + 0x41;
                do
                {
                    if ((u8)sound_is_playing(songTable[(*partMode) >> 5]))
                    {
                        sound_stop_song(songTable[(*partMode) >> 5]);
                    }
                } while (0);
            }
        }

        if (holder->obj->textBlock != NULL)
        {
            heap_free(holder->obj->textBlock);
        }
        heap_free(holder->obj);
        holder->obj = NULL;
    }
    if (keep & 1)
    {
        heap_free_b(holder);
    }
}

/* Binds the text object to background layer `layer`: points bgCnt/bgHofs/bgVofs at that layer's
   shadow registers (plain EWRAM addresses), stores the layer, palette row, a3, a5 and the a4 flags,
   clears the counters at 0x1B2-0x1B4 and hands a6..a8 to the insert-code variables. A palette row
   below 16 is copied from ROM to the palette shadow and marked dirty in gSys + 2. */
void flags_vars_setup_bg_layer(struct TextHolder *holder, u8 layer, u8 palette, u16 *tileMap, u8 a4, u16 a5,
                               u32 a6, u32 a7, u32 a8)
{
    const u8 *src;
    u32 *vars;

    {
        struct TextObj *obj = holder->obj;

        obj->bgCnt = (u16 *)0x02000008 + layer;
        obj->bgHofs = (u16 *)0x02000010 + layer * 2;
        obj->bgVofs = (u16 *)0x02000012 + layer * 2;
        obj->bgLayer = layer;
    }
    holder->obj->palette = palette;
    {
        struct TextObj *obj = holder->obj;

        obj->tileMap = tileMap;
        obj->blankTile = a5;
    }
    {
        struct TextObj *obj = holder->obj;

        obj->mappedSlots = 0;
        obj->visibleSlots = 0;
    }
    holder->obj->busySlots = 0;
    holder->obj->fontGroup = a4;
    vars = gTextInsertState;
    vars[0] = a6;
    vars[1] = a7;
    vars[2] = a8;
    if (palette < 16)
    {
        src = gRomPaletteStatus;
        if (gSys.linkMode)
            src += 0x20;
        cpu_fast_set(src, (u16 *)0x02000080 + palette * 16, 8);
        gSys.bgPalDirty |= 1 << palette;
    }
}

/* Draws one text box into a slot of the text holder: sizes the box (w/h are in tiles, 0 w = measure the
 * text from the language table), clears the slot's old box, allocates and clears its tile buffer,
 * draws the frame in the style given by TEXT_SLOT_FRAME(flags), and DMAs the buffer to VRAM (or queues the DMA
 * when the slot is in the queue mask). */
void draw_text_prim(holder, slotIndex, left, top, width, height, a6, flags, sound,
                    langTable) struct TextHolder *holder;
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
    struct TextSlot *slot;
    struct TextObj *obj;
    u8 *text;
    u32 tileBuf;
    u32 size;
    s16 sx;
    s16 sy;
    vu32 *dma;

    if (width == 0)
        width = lang_table_pair(holder, langTable) >> 16;
    text = langTable[gSys.lang];
    if ((TEXT_SLOT_FRAME(flags)) == 2)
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
        clear_slot_rect(holder, 4);
        copy_map_rects(holder, 0x10);
    }
    slot = &holder->obj->slots[slotIndex];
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
    tileBuf = slot->buffer = free_list_alloc(holder->records, size) + holder->obj->bufferOffset;
    ((void (*)(u32, u32, u32))gMemRoutines)(0, tileBuf, size);
    sx = left;
    sy = top;
    fill_tile_map_rect(holder, slot, sx, sy, width + 1, height + 1);
    set_obj_fields((u32)holder, slot, slotIndex, width, height, a6, flags);
    text += 2;
    left = sx % 8;
    top = sy % 8;
    text_printer_setup(&slot->printer, (void *)tileBuf, width + 1, left + 16, 24 - left, 0, 0, 6, 1,
                       holder->obj->fontGroup);
    text_set_string(&slot->printer, 0, (s16)top + 9 + (height - 4 <= 5 ? gHeightTable[height - 4] : 3), text);
    holder->obj->busySlots |= holder->obj->visibleSlots |= 1 << slotIndex;
    switch (TEXT_SLOT_FRAME(flags))
    {
    case 1:
        draw_obj_dma_tiles(holder, tileBuf, left, top, width, height);
        fill_rect_55((u32)holder, tileBuf, left, top, width, height);
        break;
    case 2:
        upload_box_frame(holder, tileBuf, left, top, width, height);
        fill_rect_55((u32)holder, tileBuf, left, top, width, height);
        break;
    case 3:
        dma_tile_upload(holder, tileBuf, left, top, width, height);
        fill_rect_88((u32)holder, tileBuf, left, top, width, height);
        break;
    default:
        ((void (*)(u32, u32, u32))gMemRoutines)(0, tileBuf, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->obj;
    if ((obj->mappedSlots >> slotIndex) & 1)
    {
        dma_copy_or_queue((const void *)tileBuf, (void *)(tileBuf - obj->bufferOffset),
                          (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = tileBuf;
        dma[1] = tileBuf - obj->bufferOffset;
        dma[2] = (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | 0x84000000;
        dma[2];
    }
}

/*
 * Sets up text box `index` of the holder at (x, y), sized in 8x8 tiles (width, height): fills in the
 * slot's geometry, flags and sound, clears its tile buffer, lays the text out, draws the box frame for
 * its style (TEXT_SLOT_FRAME(flags)) and queues the tiles for DMA upload.
 */
void draw_text_box(struct TextHolder *holder, u8 index, s16 x, s16 y, u8 width, u8 height, u16 a6, u16 flags,
                   u8 sound, u8 *text)
{
    struct TextSlot *slot;
    struct TextObj *obj;
    u32 tiles;
    u32 byteSize;
    s32 row;
    s32 pos;
    u8 line;
    s16 sx;
    s16 sy;
    vu32 *dma;

    if (width == 0)
        width = text_run_layout(holder, text, 0) >> 16;
    if ((TEXT_SLOT_FRAME(flags)) == 2)
    {
        if (height < 4)
            height = 4;
        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }
    width += 4;
    height += 2;
    slot = &holder->obj->slots[index];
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
    tiles = slot->buffer = free_list_alloc(holder->records, byteSize) + holder->obj->bufferOffset;
    ((void (*)(u32, u32, u32))gMemRoutines)(0, tiles, byteSize);
    sx = x;
    sy = y;
    fill_tile_map_rect(holder, slot, sx, sy, width + 1, height + 1);
    set_obj_fields((u32)holder, slot, index, width, height, a6, flags);
    text += 2;
    x = sx % 8;
    y = sy % 8;
    text_printer_setup(&slot->printer, (void *)tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1,
                       holder->obj->fontGroup);
    row = y + 9;
    if (height - 4 <= 5)
    {
        pos = row + gHeightTable[height - 4];
        line = pos;
    }
    else
    {
        pos = row + 3;
        line = pos;
    }
    text_set_string(&slot->printer, 0, line, text);
    holder->obj->busySlots |= holder->obj->visibleSlots |= 1 << index;
    switch (TEXT_SLOT_FRAME(flags))
    {
    case 1:
        draw_obj_dma_tiles(holder, tiles, x, y, width, height);
        fill_rect_55((u32)holder, tiles, x, y, width, height);
        break;
    case 2:
        upload_box_frame(holder, tiles, x, y, width, height);
        fill_rect_55((u32)holder, tiles, x, y, width, height);
        break;
    case 3:
        dma_tile_upload(holder, tiles, x, y, width, height);
        fill_rect_88((u32)holder, tiles, x, y, width, height);
        break;
    default:
        ((void (*)(u32, u32, u32))gMemRoutines)(0, tiles, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->obj;
    if ((obj->mappedSlots >> index) & 1)
    {
        dma_copy_or_queue((const void *)tiles, (void *)(tiles - obj->bufferOffset),
                          (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = tiles;
        dma[1] = tiles - obj->bufferOffset;
        dma[2] = (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | 0x84000000;
        dma[2];
    }
}

extern u8 *gStrEqual;
extern u8 *gStrNotEqual;

u16 text_layer_step(struct TextHolder *holder)
{
    struct TextCursor *st;
    struct TextSlot *slot;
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

    if (holder->obj->visibleSlots == 0)
        return 0;
    holder->obj->frame++;
    if (holder->obj->cursorOff)
    {
        gTextBoxState->kind = 0;
        gTextBoxState->on = 0;
        holder->obj->cursorOff = 0;
    }
    else if (holder->obj->waitsForKey)
    {
        st = gTextBoxState;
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
                    set_slot_value(0x4E, -1);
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
                    set_slot_value(0x4E, -1);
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
                    set_slot_value(0x4E, -1);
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
                    set_slot_value(0x4E, -1);
                }
            }
            st->x = gTextBoxState->choiceX[gTextBoxState->choice];
            st->y = gTextBoxState->choiceY[gTextBoxState->choice];
        }
        else if (st->count == 0)
        {
            slot = &holder->obj->slots[holder->obj->choiceSlot];
            st->x = slot->width * 8 + slot->x - 0x11;
            st->y = slot->height * 8 + slot->y - 0x14;
            holder->obj->cursorNew++;
            gTextBoxState->count++;
        }
        if (holder->obj->cursorNew)
        {
            st->on = 1;
            st->frame = 0;
            st->timer = 1;
            holder->obj->cursorNew = 0;
        }
        else if (gTextBoxState->count > 1)
        {
            if (gTextBoxState->chooseKeys & gSys.keys[0].pressed)
            {
                set_slot_value(0x60, -1);
                holder->obj->waitsForKey = 0;
                holder->obj->cursorOff = 1;
                gTextBoxState->cancelChoice = 1;
                gTextBoxState->count = 0;
            }
            else if (gTextBoxState->cancelChoice < gTextBoxState->count &&
                     (gTextBoxState->cancelKeys & gSys.keys[0].pressed))
            {
                set_slot_value(0x61, -1);
                holder->obj->waitsForKey = 0;
                holder->obj->cursorOff = 1;
                gTextBoxState->choice = gTextBoxState->cancelChoice;
                gTextBoxState->cancelChoice = 1;
                gTextBoxState->count = 0;
            }
        }
        else if (gTextBoxState->nextKeys & gSys.keys[0].pressed)
        {
            holder->obj->waitsForKey = 0;
            holder->obj->cursorOff = 1;
            gTextBoxState->count = 0;
        }
        emit_box_oam(holder, st);
    }
    else if (gTextBoxState->skipKeys & gSys.keys[0].pressed)
    {
        holder->obj->skip = 1;
    }

    cleared = 0;
    drawn = 0;
    tmp = 0;
    holder->obj->busySlots = 0x7F;
    if (!holder->obj->skip)
        tmp = holder->obj->frame != 1;
    for (i = 0, slot = holder->obj->slots; i < TEXT_SLOT_COUNT; i++, slot++)
    {
        if ((((u8)(holder->obj->visibleSlots >> i)) ^ 1) & 1)
            continue;
        if (tmp)
        {
            emit_oam_entry(holder, slot, i);
            drawn |= 1 << i;
            continue;
        }
        if (slot->cleared)
        {
            emit_oam_entry(holder, slot, i);
            holder->obj->visibleSlots &= ~(1 << i);
            holder->obj->mappedSlots |= 1 << i;
            slot->soundMode = 0;
            slot->cleared = 0;
            cleared |= 1 << i;
            drawn |= 1 << i;
            continue;
        }
        if (slot->paused)
        {
            emit_oam_entry(holder, slot, i);
            slot->soundMode = 0;
            drawn |= 1 << i;
            continue;
        }
        if (holder->obj->waitsForKey && holder->obj->choiceSlot == i)
        {
            emit_oam_entry(holder, slot, i);
            slot->soundMode = 0;
            drawn |= 1 << i;
            continue;
        }
        if (slot->waitFrames != 0)
        {
            emit_oam_entry(holder, slot, i);
            slot->soundMode = 0;
            slot->waitFrames--;
            drawn |= 1 << i;
            continue;
        }
        printer = &slot->printer;
        slot->dirty = 0;
        mode = slot->soundMode;
    loop:
        c = (u16)text_print_char(printer);
        if (c == 0)
            continue;
        if (c == 0xFF00)
            goto flush;
        switch ((c & 0xFFE0) == 0xFF00 ? c & 0x1F : 0)
        {
        case 0:
            slot->fast = slot->fast | holder->obj->skip;
            if (mode != 0)
            {
                if (slot->fast)
                    mode = 2;
            }
            else
            {
                mode = 1;
            }
            slot->dirty = 1;
            if (slot->fast || c == 0xFF)
                goto loop;
            break;
        case 1:
            slot_tile_upload_draw_obj_tiles(holder, slot);
            slot->cleared = 1;
            slot->fast = 0;
            mode = 0;
            snd = slot->sound;
            if (snd > 4)
            {
                sound_stop_song(gTextModeTable[snd]);
                slot->sound = 1;
            }
            goto loop;
        case 3:
            slot->fast = 1;
            mode = 2;
            goto loop;
        case 4:
            if (gTextBoxState->count == 0)
            {
                if (slot->fast && (mode & 1))
                    mode = 2;
                gTextBoxState->kind = 2;
                gTextBoxState->choice = 0;
                holder->obj->cursorOff = 0;
                holder->obj->cursorNew++;
            }
            gTextBoxState->choiceX[gTextBoxState->count] = ((slot->x & ~7) + printer->x) + 11;
            gTextBoxState->choiceY[gTextBoxState->count] = (u16)((slot->y & ~7) + printer->y) + -7;
            gTextBoxState->count++;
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
            w = layout_text_run(copy, 0) & 0xFFFF;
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
            if (*TEXT_VARS->compare != c)
                printer->text = gStrNotEqual;
            else
                printer->text = gStrEqual;
            goto loop;
        case 14:
            printer->text++;
            slot->resumeText = printer->text;
            printer->text = text_copy_entry(slot->insert, *TEXT_VARS->itemId);
            goto loop;
        case 15:
            printer->text++;
            slot->resumeText = printer->text;
            printer->text = format_decimal(slot->insert, 0, *TEXT_VARS->number);
            goto loop;
        case 16:
            c = *printer->text++;
            slot->resumeText = printer->text;
            printer->text = format_decimal(slot->insert, c, *TEXT_VARS->number);
            goto loop;
        case 17:
            if (gTextBoxState->count == 0)
            {
                u32 kind;

                gTextBoxState->kind = (kind = *printer->text++) & 3;
            }
            else
                printer->text++;
            if (mode & 1)
                mode = 0;
            slot->fast = 0;
            holder->obj->waitsForKey = 1;
            holder->obj->choiceSlot = i;
            break;
        case 10:
            if (mode & 1)
                mode = 0;
            if (slot->resumeText == NULL)
            {
                if (slot->flags & TEXT_SLOT_AUTO_CLOSE)
                {
                    if (!holder->obj->cursorOff && !holder->obj->waitsForKey)
                    {
                        holder->obj->visibleSlots |= cleared;
                        clear_slot_rect(holder, i);
                        holder->obj->visibleSlots &= ~cleared;
                        cleared = 0;
                        text_mode_update((u32)holder, slot->sound, mode);
                        slot->soundMode = 0;
                        continue;
                    }
                }
                else
                {
                    holder->obj->busySlots &= ~(1 << i);
                }
                printer->text -= 2;
                if (!(slot->fast | slot->cleared))
                {
                    emit_oam_entry(holder, slot, i);
                    drawn |= 1 << i;
                    text_mode_update((u32)holder, slot->sound, mode);
                    slot->soundMode = 0;
                    continue;
                }
                break;
            }
            printer->text = slot->resumeText;
            slot->resumeText = NULL;
            goto loop;
        }
    flush:
        if (slot->dirty)
        {
            dma_copy_or_queue((const void *)slot->buffer, (void *)(slot->buffer - holder->obj->bufferOffset),
                              (slot->width + 1) * (slot->height + 1) * 32, 0x20, 0);
            slot->dirty = 0;
        }
        emit_oam_entry(holder, slot, i);
        drawn |= 1 << i;
        text_mode_update((u32)holder, slot->sound, mode);
        slot->soundMode = (mode == 0 || mode == 2) ? 0 : 3;
    }
    if (drawn == 0 || holder->obj->frame > 1)
        holder->obj->frame = 0;
    if (!(holder->obj->flags.byte & 2))
        copy_map_rects(holder, holder->obj->visibleSlots ^ holder->obj->mappedSlots);
    holder->obj->mappedSlots = holder->obj->visibleSlots;
    holder->obj->busySlots &= drawn;
    do
    {
        holder->obj->skip = 0;
    } while (0);
    return drawn;
}

#define OAM_ATTR1_SIZE_1 0x4000 // 16x16 for a square sprite
#define OAM_ATTR2_PALETTE(n) ((n) << 12)

/* Fills row y of the slot map, columns x to xEnd - 1, with the fill tile. */
static inline void fill_map_row(struct TextHolder *holder, u16 y, u16 x, u8 xEnd)
{
    for (; x < xEnd; x++)
        holder->obj->tileMap[(y << 5) + x] = holder->obj->blankTile;
}

void clear_active_slot_rects(struct TextHolder *holder)
{
    struct TextObj *st;
    struct TextObj *curState;
    u16 i;
    u8 inactive;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    struct TextSlot *slot;

    for (i = 0, slot = holder->obj->slots; i < TEXT_SLOT_COUNT; i++, slot++)
    {
        inactive = ((holder->obj->visibleSlots >> i) ^ 1) & 1;
        st = holder->obj;
        if (inactive == 0)
        {
            col = slot->x >> 3;
            row = slot->y >> 3;
            colEnd = slot->width + col + 1;
            rowEnd = slot->height + row + 1;
            free_list_move(holder->records, slot->buffer - st->bufferOffset);
            slot->buffer = 0;
            for (y = row; y < rowEnd; y++)
                fill_map_row(holder, y, col, colEnd);
            slot->printer.text = NULL;
            st = holder->obj;
        }
    }
    st->busySlots = 0;
    st->visibleSlots = 0;
    curState = holder->obj;
    if (curState->flags.byte & 4)
    {
        *(u16 *)0x02000000 ^= 0x2000;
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
void clear_slot_rect(struct TextHolder *holder, u16 slot)
{
    struct TextObj *state;
    struct TextObj *curState;
    struct TextSlot *slotRec;
    u8 inactive;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    u32 one;

    state = holder->obj;
    inactive = ((state->visibleSlots >> slot) ^ 1) & 1;
    if (inactive == 0)
    {
        slotRec = &state->slots[slot];
        col = (s16)slotRec->x >> 3;
        row = (s16)slotRec->y >> 3;
        colEnd = slotRec->width + col + 1;
        rowEnd = slotRec->height + row + 1;
        free_list_move(holder->records, slotRec->buffer - state->bufferOffset);
        slotRec->buffer = 0;
        for (y = row; y < rowEnd; y++)
            fill_map_row(holder, y, col, colEnd);
        holder->obj->visibleSlots &= ~((one = 1) << slot);
        holder->obj->busySlots &= holder->obj->visibleSlots;
        slotRec->printer.text = NULL;
        curState = holder->obj;
        if (curState->visibleSlots == 0)
        {
            if (curState->flags.bits.scrolling & one)
            {
                *(u16 *)0x02000000 ^= 0x2000;
                *curState->bgHofs = 0;
                *curState->bgVofs = 0;
                curState->scrollY = 0;
                curState->scrollX = 0;
                curState->flags.bits.scrolling = 0;
            }
        }
    }
}

/*
 * Copies the map rectangles of the object's state to VRAM by DMA. Bit i of mask selects slot i (5 slots): a set
 * bit copies now, a clear bit is passed on as deferred. The rectangle starts at the slot's tile (x, y) in the
 * 32-tile-wide map, and its byte size runs from there to its last row and column.
 */
void copy_map_rects(struct TextHolder *holder, u8 mask)
{
    struct TextObj *state;
    struct TextSlot *slot;
    u8 *vram;
    s16 i;

    if (mask != 0)
    {
        state = holder->obj;
        vram = (u8 *)(((*state->bgCnt & 0x1F00) << 3) + 0x06000000);
        for (i = 0, slot = state->slots; i < TEXT_SLOT_COUNT; i++, slot++)
        {
            u8 deferred = ((mask >> i) ^ 1) & 1;
            if (deferred == 0)
            {
                u16 tileX = slot->x >> 3;
                u16 tileY = slot->y >> 3;
                register u32 row asm("r0") = tileY << 5;
                register u32 cell asm("r1") = row + tileX;
                u8 **pmap = (u8 **)&holder->obj->tileMap;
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
void set_box_and_flags(struct TextHolder *holder, u8 mode, s16 x, s16 y, s16 speed)
{
    struct TextObj *state;
    struct TextSlot *slot;
    s16 i;
    u8 inactive;

    if (mode & 1)
    {
        x <<= 4;
        y <<= 4;
    }
    if (((mode >> 1) & 3) == 1)
    {
        s32 dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)((x * x + y * y) << 4);
        s16 speedCode = speed;

        if (speedCode & 0x40)
            speed = (speedCode & 0xF) << 2;
        else
            speed = speedCode << 6;
        holder->obj->velX = speed * x / dist;
        holder->obj->velY = speed * y / dist;
    }
    else
    {
        holder->obj->velX = (x << 4) / speed;
        holder->obj->velY = (y << 4) / speed;
    }
    holder->obj->targetX = (x << 16) >> 12;
    holder->obj->targetY = (y << 16) >> 12;
    if ((holder->obj->flags.byte & 4) == 0)
    {
        holder->obj->boxX1 = holder->obj->boxY1 = holder->obj->posX = holder->obj->posY = 0;
        holder->obj->boxX0 = 0xF0;
        holder->obj->boxY0 = 0xA0;
        holder->obj->flags.bits.scrolling = 1;
        /* the box is the bounding rectangle of the active slots */
        for (i = 0, slot = holder->obj->slots; i < TEXT_SLOT_COUNT; i++, slot++)
        {
            state = holder->obj;
            inactive = ((state->visibleSlots >> i) ^ 1) & 1;
            if (inactive == 0)
            {
                if (slot->x < state->boxX0)
                    state->boxX0 = slot->x;
                if (slot->y < holder->obj->boxY0)
                    holder->obj->boxY0 = slot->y;
                if (slot->x + slot->width * 8 > holder->obj->boxX1)
                    holder->obj->boxX1 = slot->x + slot->width * 8;
                if (slot->y + slot->height * 8 > holder->obj->boxY1)
                    holder->obj->boxY1 = slot->y + slot->height * 8;
            }
        }
        state = holder->obj;
        *state->bgHofs = 0;
        *state->bgVofs = 0;
        /* DISPCNT: enable window 0; WIN0H/WIN0V, WININ and WINOUT are shadowed at 0x02000040+ */
        *(u16 *)0x02000000 |= 0x2000;
        *(u16 *)0x02000040 = (state->boxX0 << 8) | state->boxX1;
        *(u16 *)0x02000044 = (state->boxY0 << 8) | state->boxY1;
        *(vu16 *)0x02000048 = 0x3F;
        *(vu16 *)0x0200004A = 0x3E;
    }
}

/* While the box is moving (flag 4): advances its position and velocity, stops each axis at its wall,
   keeps the box edges on screen (240x160), and sets the scroll registers and the box window registers
   to follow the box. */
void update_box_and_scroll(struct TextHolder *holder)
{
    s16 dx;
    s16 dy;
    s32 scrollX;
    s32 scrollY;
    vu16 *boxWin;

    if (holder->obj->flags.byte & 4)
    {
        holder->obj->posX += holder->obj->velX;
        holder->obj->posY += holder->obj->velY;
        dx = (s16)holder->obj->posX / 16 - holder->obj->scrollX;
        dy = (s16)holder->obj->posY / 16 - holder->obj->scrollY;
        holder->obj->boxX0 += dx;
        holder->obj->boxY0 += dy;
        holder->obj->boxX1 += dx;
        holder->obj->boxY1 += dy;
        if ((s16)holder->obj->velX >= 0)
        {
            if ((s16)holder->obj->posX >= (s16)holder->obj->targetX)
            {
                holder->obj->posX = holder->obj->targetX;
                holder->obj->velX = 0;
            }
            if (holder->obj->boxX0 > 0xF0)
                holder->obj->boxX0 = 0xF0;
            if (holder->obj->boxX1 > 0xF0)
                holder->obj->boxX1 = 0xF0;
        }
        else
        {
            if ((s16)holder->obj->posX <= (s16)holder->obj->targetX)
            {
                holder->obj->posX = holder->obj->targetX;
                holder->obj->velX = 0;
            }
            if (holder->obj->boxX0 < 0)
                holder->obj->boxX0 = 0;
            if (holder->obj->boxX1 < 0)
                holder->obj->boxX1 = 0;
        }
        if ((s16)holder->obj->velY >= 0)
        {
            if ((s16)holder->obj->posY >= (s16)holder->obj->targetY)
            {
                holder->obj->posY = holder->obj->targetY;
                holder->obj->velY = 0;
            }
            if (holder->obj->boxY0 > 0xA0)
                holder->obj->boxY0 = 0xA0;
            if (holder->obj->boxY1 > 0xA0)
                holder->obj->boxY1 = 0xA0;
        }
        else
        {
            if ((s16)holder->obj->posY <= (s16)holder->obj->targetY)
            {
                holder->obj->posY = holder->obj->targetY;
                holder->obj->velY = 0;
            }
            if (holder->obj->boxY0 < 0)
                holder->obj->boxY0 = 0;
            if (holder->obj->boxY1 < 0)
                holder->obj->boxY1 = 0;
        }
        scrollX = (s16)holder->obj->posX / 16;
        holder->obj->scrollX = scrollX;
        scrollX = -scrollX;
        gBg0HOfsShadow = scrollX;
        scrollY = (s16)holder->obj->posY / 16;
        holder->obj->scrollY = scrollY;
        scrollY = -scrollY;
        gBg0VOfsShadow = scrollY;
        boxWin = &gWin0HShadow;
        *boxWin = (holder->obj->boxX0 << 8) | holder->obj->boxX1;
        boxWin += 2;
        *boxWin = (holder->obj->boxY0 << 8) | holder->obj->boxY1;
    }
}

/*
 * Writes the OAM entry of one animated box sprite (palette 15) at its position in the scrolled
 * box, skipping it when it is off screen, and steps its animation: kind 0 bobs up and down
 * (tile 4), kind 1 blinks between tiles 0x11 and 0x12, kind 2 is a 16x16 sprite that sways
 * left and right (tile 0).
 */
void emit_box_oam(struct TextHolder *holder, struct TextCursor *box)
{
    struct TextObj *st;
    u16 *oam;
    s16 x;
    u16 y;
    s16 screenY;

    oam = gSys.oamCur;
    st = holder->obj;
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
void emit_oam_entry(struct TextHolder *holder, struct TextSlot *ent, u16 index)
{
    struct TextObj *st;
    struct Sys *sys;
    u16 **oamCursor;
    u16 *oam;
    s32 xSum;
    s16 x;
    u16 y;
    s16 screenY;

    if ((ent->flags & TEXT_SLOT_STYLE_SHOWN) != 0)
    {
        s32 ofsX = ent->ofsX;
        xSum = (u16)ent->x + ofsX;
        st = holder->obj;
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
                    sys = &gSys;
                    oamCursor = &sys->oamCur;
                    oam = *oamCursor;
                    /* attr0: y, tall shape */
                    *oam = (ent->tall << 15) | (screenY & 0xFF);
                    oam++;
                    /* attr1: x, 16x16 size, vertical and horizontal flip */
                    *oam = (ent->size16 << 14) | (x & 0x1FF) | (ent->vflip << 13) | (ent->hflip << 12);
                    oam++;
                    /* attr2: tile, palette 15 */
                    *oam = ent->tile | OAM_ATTR2_PALETTE(15);
                    oam += 2;
                    *oamCursor = oam;
                }
            }
        }
    }
}
