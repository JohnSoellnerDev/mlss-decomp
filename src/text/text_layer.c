/* agbcc: -fno-builtin */
/* The text layer (struct TextLayer): its boxes from opening to closing, the text that runs in them,
 * scrolling, the cursor and the pointers of speech boxes. */

#include <string.h>

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/tile_heap.h"
#include "struct/menu_sound.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "text/text_box_frame.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_printer.h"
#include "text/text_system.h"

/* What the text cursor looks like (TextCursor.kind) */
#define TEXT_CURSOR_ARROW 0 /* there is more text */
#define TEXT_CURSOR_END   1
#define TEXT_CURSOR_HAND  2 /* at a choice */

/* Whether box i is closed, from TextLayerState.openBoxes */
#define TEXT_BOX_IS_CLOSED(openBoxes, i) BIT_IS_CLEAR(openBoxes, i)

extern const u8 gHeapTagTextLayer[];
extern const u8 gHeapTagTextTileHeap[];
extern const u8 gHeapTagTextTileBuffer[];
extern u8 gTextFrameTiles[];

/* ==========================================================================
 * The layer
 * ========================================================================== */

/* Makes a text layer whose tiles lie in VRAM from regionBase on; recordCount: how many blocks they may be
 * divided into. The boxes are drawn in a copy of that region in the RAM (tileBlock, bufferOffset). */
struct TextLayer *text_layer_init(struct TextLayer *layer, u32 regionBase, u32 regionSize, u32 recordCount)
{
    void *table;
    u32 block;
    u32 aligned;

    MEM_FILL(0, gTextCursor, sizeof(struct TextCursor));
    MEM_FILL(0, gTextInsert, sizeof(struct TextInsert));

    gTextCursor->nextKeys = A_BUTTON;
    gTextCursor->chooseKeys = A_BUTTON;
    gTextCursor->cancelKeys = B_BUTTON;
    gTextCursor->skipKeys = A_BUTTON;
    gTextCursor->cancelChoice = 1;

    layer->state = heap_alloc_block(1, sizeof(struct TextLayerState), gHeapTagTextLayer);
    MEM_FILL(0, layer->state, sizeof(struct TextLayerState));
    table = heap_new(sizeof(struct TileHeap), 1, gHeapTagTextTileHeap, 0);
    layer->heap = tile_heap_init(table, regionBase, regionSize, recordCount);

    block = (u32)heap_alloc_block(1, regionSize + 32, gHeapTagTextTileBuffer);
    layer->state->tileBlock = (u8 *)block;
    aligned = (block + 31) & ~31;
    layer->state->bufferOffset = aligned - regionBase;
    layer->state->frameTiles = gTextFrameTiles;

    return layer;
}

/* Frees a text layer and stops the sounds of its open boxes. */
void text_layer_destroy(struct TextLayer *layer, u32 flags)
{
    struct TextLayerState *state;
    struct TextBox *box;
    s32 i;

    if (layer->heap != NULL)
        tile_heap_destroy(layer->heap, 3);

    layer->heap = NULL;
    state = layer->state;
    if (state != NULL)
    {
        for (i = 0, box = state->boxes; i < TEXT_BOX_COUNT; i++, box++)
        {
            if (!TEXT_BOX_IS_CLOSED(text_open_boxes(layer->state), i))
            {
                if (sound_is_playing(gTextSounds[box->sound]))
                    sound_stop_song(gTextSounds[box->sound]);
            }
        }

        if (layer->state->tileBlock != NULL)
            heap_free(layer->state->tileBlock);
        heap_free(layer->state);
        layer->state = NULL;
    }

    if (flags & 1)
        heap_delete(layer);
}

/* Shows the text layer on a background layer, with its tile map and palette (loaded, if it is one of the 16).
 * number, itemId and compare are what the texts insert. */
void text_layer_set_bg(struct TextLayer *layer, u8 bg, u8 palette, u16 *tileMap, u8 fontGroup, u16 blankTile,
                       u32 *number, u16 *itemId, u32 *compare)
{
    const u8 *src;

    {
        layer->state->bgCnt = (u16 *)&REG_BUF_BG0CNT + bg;
        layer->state->bgHofs = (u16 *)&REG_BUF_BG0HOFS + bg * 2;
        layer->state->bgVofs = (u16 *)&REG_BUF_BG0VOFS + bg * 2;
        layer->state->bgLayer = bg;
    }

    layer->state->palette = palette;

    {
        layer->state->tileMap = tileMap;
        layer->state->blankTile = blankTile;
    }

    {
        struct TextLayerState *obj = layer->state;

        obj->mappedBoxes = 0;
        obj->openBoxes = 0;
    }

    layer->state->busyBoxes = 0;
    layer->state->fontGroup = fontGroup;
    gTextInsert->number = number;
    gTextInsert->itemId = itemId;
    gTextInsert->compare = compare;

    if (palette < 16)
    {
        src = gTextPalettes;
        if (gSys.gbPlayer)
            src += 32;
        CpuFastCopy(src, BG_PALETTE(palette), PALETTE_SIZE);
        gSys.bgPalDirty |= 1 << palette;
    }
}

/* ==========================================================================
 * Opening a box
 * ========================================================================== */

/* The size of a box with its frame. A shout's frame repeats in steps of 3 x 2 tiles. */
#define TEXT_BOX_ADD_FRAME(width, height, flags)       \
    {                                                  \
        if (TEXT_BOX_FRAME(flags) == TEXT_FRAME_SHOUT) \
        {                                              \
            if (height < 4)                            \
                height = 4;                            \
            width = (width + 2) / 3 * 3;               \
            height = (height + 1) & ~1;                \
        }                                              \
                                                       \
        width += 4;                                    \
        height += 2;                                   \
    }

/* A new box: nothing printed, no pointer */
#define TEXT_BOX_SET(slot, posX, posY, w, h, boxFlags, boxSound) \
    {                                                            \
        (slot)->x = (posX);                                      \
        (slot)->y = (posY);                                      \
        (slot)->width = (w);                                     \
        (slot)->height = (h);                                    \
        (slot)->flags = (boxFlags);                              \
        (slot)->sound = (boxSound);                              \
        (slot)->soundMode = TEXT_SOUND_STOP;                     \
        (slot)->fast = 0;                                        \
        (slot)->cleared = 1;                                     \
        (slot)->paused = 0;                                      \
        (slot)->skipPauses = 0;                                  \
        (slot)->resumeText = NULL;                               \
        (slot)->waitFrames = 0;                                  \
        (slot)->tall = 0;                                        \
        (slot)->size16 = 0;                                      \
        (slot)->hflip = 0;                                       \
        (slot)->vflip = 0;                                       \
        (slot)->ofsY = 0;                                        \
        (slot)->ofsX = 0;                                        \
    }

/* Draws the frame and copies the box to VRAM, with the next frame's copies if it is already on the screen */
#define TEXT_BOX_DRAW(layer, index, tiles, x, y, width, height, flags)                                 \
    {                                                                                                  \
        switch (TEXT_BOX_FRAME(flags))                                                                 \
        {                                                                                              \
        case TEXT_FRAME_SPEECH:                                                                        \
            text_box_draw_speech_frame(layer, tiles, x, y, width, height);                             \
            text_box_fill_white(layer, tiles, x, y, width, height);                                    \
            break;                                                                                     \
                                                                                                       \
        case TEXT_FRAME_SHOUT:                                                                         \
            text_box_draw_shout_frame(layer, tiles, x, y, width, height);                              \
            text_box_fill_white(layer, tiles, x, y, width, height);                                    \
            break;                                                                                     \
                                                                                                       \
        case TEXT_FRAME_PLAQUE:                                                                        \
            text_box_draw_plaque_frame(layer, tiles, x, y, width, height);                             \
            text_box_fill_blue(layer, tiles, x, y, width, height);                                     \
            break;                                                                                     \
                                                                                                       \
        default:                                                                                       \
            MEM_FILL(0, (void *)tiles, (width + 1) * 4 * (height + 1) * 8);                            \
            break;                                                                                     \
        }                                                                                              \
                                                                                                       \
        obj = layer->state;                                                                            \
        if ((obj->mappedBoxes >> index) & 1)                                                           \
        {                                                                                              \
            dma_copy_or_queue((const void *)tiles, (void *)(tiles - obj->bufferOffset),                \
                              (width + 1) * 4 * (height + 1) * 8, 32, DMA_NEXT_VBLANK);                \
        }                                                                                              \
        else                                                                                           \
        {                                                                                              \
            DmaSet(3, tiles, tiles - obj->bufferOffset,                                                \
                   (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | ((DMA_ENABLE | DMA_32BIT) << 16)); \
        }                                                                                              \
    }

/* Opens a text box at (x, y) with the text of the current language. The size is in tiles without the frame;
 * width 0: that of the text. pointerX is where the pointer to the speaker stands. The last box closes when
 * another one opens. */
void text_box_open(struct TextLayer *layer, u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX,
                   u16 flags, u8 sound, u8 **langTable)
{
    struct TextBox *box;
    struct TextLayerState *obj;
    u8 *text;
    u32 tiles;
    u32 size;

    if (width == 0)
        width = TEXT_WIDTH(lang_text_size(layer, langTable));

    text = langTable[gSys.lang];
    TEXT_BOX_ADD_FRAME(width, height, flags);

    if (index != 4)
    {
        text_box_close(layer, 4);
        text_layer_copy_maps(layer, 16);
    }

    box = &layer->state->boxes[index];
    TEXT_BOX_SET(box, x, y, width, height, flags, sound);
    size = (width + 1) * (height + 1) * 32;
    tiles = box->buffer = tile_heap_alloc(layer->heap, size) + layer->state->bufferOffset;
    MEM_FILL(0, (void *)tiles, size);
    text_box_map_tiles(layer, box, x, y, width + 1, height + 1);
    text_box_set_pointer(layer, box, index, width, height, pointerX, flags);

    text += 2;
    x = x % 8;
    y = y % 8;
    text_printer_setup(&box->printer, (void *)tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1,
                       layer->state->fontGroup);
    text_set_string(&box->printer, 0, y + 9 + TEXT_TOP_GAP(height), text);

    layer->state->busyBoxes |= layer->state->openBoxes |= 1 << index;
    TEXT_BOX_DRAW(layer, index, tiles, x, y, width, height, flags);
}

/* The same for a text of its own: without a width the text is measured. */
void text_box_open_text(struct TextLayer *layer, u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX,
                        u16 flags, u8 sound, u8 *text)
{
    struct TextBox *box;
    struct TextLayerState *obj;
    u32 tiles;
    u32 size;

    if (width == 0)
        width = text_box_text_size(layer, text, 0) >> 16;

    TEXT_BOX_ADD_FRAME(width, height, flags);
    box = &layer->state->boxes[index];
    TEXT_BOX_SET(box, x, y, width, height, flags, sound);
    size = (width + 1) * (height + 1) * 32;
    tiles = box->buffer = tile_heap_alloc(layer->heap, size) + layer->state->bufferOffset;
    MEM_FILL(0, (void *)tiles, size);
    text_box_map_tiles(layer, box, x, y, width + 1, height + 1);
    text_box_set_pointer(layer, box, index, width, height, pointerX, flags);

    text += 2;
    x = x % 8;
    y = y % 8;
    text_printer_setup(&box->printer, (void *)tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1,
                       layer->state->fontGroup);
    text_set_string(&box->printer, 0, y + 9 + TEXT_TOP_GAP(height), text);

    layer->state->busyBoxes |= layer->state->openBoxes |= 1 << index;
    TEXT_BOX_DRAW(layer, index, tiles, x, y, width, height, flags);
}

/* ==========================================================================
 * Updating and closing
 * ========================================================================== */

extern u8 *gTextMarkSelected;
extern u8 *gTextMarkOther;

/* What text_print_char returns: a character, or 0xFF00 | the command. TEXT_CODE is the control code (enum
 * TextCode), 0 for a character. */
#define TEXT_CODE(c)  (((c) & 0xFFE0) == 0xFF00 ? (c) & 0x1F : 0)
#define TEXT_LINE_END 0xFF00

/* Where the hand points from, seen from the start of the choice's text */
#define CHOICE_CURSOR_X 11
#define CHOICE_CURSOR_Y -7

/* The cursor goes to the choice before or after; from one end of the list to the other */
#define CHOICE_PREVIOUS(cursor)                 \
    {                                           \
        if (cursor->choice != 0)                \
            cursor->choice--;                   \
        else                                    \
            cursor->choice = cursor->count - 1; \
        play_sound(SE_CHOICE_MOVE, -1);         \
    }

#define CHOICE_NEXT(cursor)                     \
    {                                           \
        if (cursor->choice < cursor->count - 1) \
            cursor->choice++;                   \
        else                                    \
            cursor->choice = 0;                 \
        play_sound(SE_CHOICE_MOVE, -1);         \
    }

/* One frame of the text layer: the cursor and the keys, then the boxes, each of which prints a letter every
 * other frame, or the rest of its page at once. Returns the boxes that are still there, bit i for box i. */
u16 text_layer_update(struct TextLayer *layer)
{
    struct TextCursor *cursor;
    struct TextBox *box;
    struct TextPrinter *printer;
    struct TextPrinter copy;
    u16 lineY;
    u16 drawn;
    u16 idle;
    u16 cleared;
    s16 i;
    s32 code;
    u8 soundMode;
    u32 textHeight;
    u32 sound;

    if (layer->state->openBoxes == 0)
        return 0;

    layer->state->frame++;

    if (layer->state->cursorOff)
    {
        gTextCursor->kind = 0;
        gTextCursor->on = 0;
        layer->state->cursorOff = 0;
    }
    else if (layer->state->waitsForKey)
    {
        cursor = gTextCursor;
        if (cursor->count > 1)
        {
            if (gSys.keys[0].held & DPAD_UP)
            {
                if (gSys.keys[0].fired & DPAD_UP)
                {
                    CHOICE_PREVIOUS(cursor)
                }
            }
            else if (gSys.keys[0].held & DPAD_LEFT)
            {
                if (gSys.keys[0].fired & DPAD_LEFT)
                {
                    CHOICE_PREVIOUS(cursor)
                }
            }
            else if (gSys.keys[0].held & DPAD_DOWN)
            {
                if (gSys.keys[0].fired & DPAD_DOWN)
                {
                    CHOICE_NEXT(cursor)
                }
            }
            else if (gSys.keys[0].held & DPAD_RIGHT)
            {
                if (gSys.keys[0].fired & DPAD_RIGHT)
                {
                    CHOICE_NEXT(cursor)
                }
            }

            cursor->x = gTextCursor->choiceX[gTextCursor->choice];
            cursor->y = gTextCursor->choiceY[gTextCursor->choice];
        }
        else if (cursor->count == 0)
        {
            box = &layer->state->boxes[layer->state->choiceBox];
            cursor->x = box->x + box->width * 8 - 17;
            cursor->y = box->y + box->height * 8 - 20;
            layer->state->cursorNew++;
            gTextCursor->count++;
        }

        if (layer->state->cursorNew)
        {
            cursor->on = 1;
            cursor->frame = 0;
            cursor->timer = 1;
            layer->state->cursorNew = 0;
        }
        else if (gTextCursor->count > 1)
        {
            if (gTextCursor->chooseKeys & gSys.keys[0].pressed)
            {
                play_sound(SE_MENU_CONFIRM, -1);
                layer->state->waitsForKey = 0;
                layer->state->cursorOff = 1;
                gTextCursor->cancelChoice = 1;
                gTextCursor->count = 0;
            }
            else if (gTextCursor->cancelChoice < gTextCursor->count &&
                     (gTextCursor->cancelKeys & gSys.keys[0].pressed))
            {
                play_sound(SE_MENU_BACK, -1);
                layer->state->waitsForKey = 0;
                layer->state->cursorOff = 1;
                gTextCursor->choice = gTextCursor->cancelChoice;
                gTextCursor->cancelChoice = 1;
                gTextCursor->count = 0;
            }
        }
        else if (gTextCursor->nextKeys & gSys.keys[0].pressed)
        {
            layer->state->waitsForKey = 0;
            layer->state->cursorOff = 1;
            gTextCursor->count = 0;
        }

        text_cursor_draw(layer, cursor);
    }
    else if (gTextCursor->skipKeys & gSys.keys[0].pressed)
    {
        layer->state->skip = 1;
    }

    cleared = 0;
    drawn = 0;
    idle = 0;
    layer->state->busyBoxes = (1 << 7) - 1;

    if (!layer->state->skip)
        idle = layer->state->frame != 1;
    for (i = 0, box = layer->state->boxes; i < TEXT_BOX_COUNT; i++, box++)
    {
        if (TEXT_BOX_IS_CLOSED(layer->state->openBoxes, i))
            continue;

        if (idle)
        {
            text_box_draw_pointer(layer, box, i);
            drawn |= 1 << i;
            continue;
        }

        if (box->cleared)
        {
            text_box_draw_pointer(layer, box, i);
            layer->state->openBoxes &= ~(1 << i);
            layer->state->mappedBoxes |= 1 << i;
            box->soundMode = TEXT_SOUND_STOP;
            box->cleared = 0;
            cleared |= 1 << i;
            drawn |= 1 << i;
            continue;
        }

        if (box->paused)
        {
            text_box_draw_pointer(layer, box, i);
            box->soundMode = TEXT_SOUND_STOP;
            drawn |= 1 << i;
            continue;
        }

        if (layer->state->waitsForKey && layer->state->choiceBox == i)
        {
            text_box_draw_pointer(layer, box, i);
            box->soundMode = TEXT_SOUND_STOP;
            drawn |= 1 << i;
            continue;
        }

        if (box->waitFrames != 0)
        {
            text_box_draw_pointer(layer, box, i);
            box->soundMode = TEXT_SOUND_STOP;
            box->waitFrames--;
            drawn |= 1 << i;
            continue;
        }

        printer = &box->printer;
        box->dirtyLength = 0;
        soundMode = box->soundMode;
    next_char: /* a loop up to the end of the switch; written as one, it gets other registers */
        code = text_print_char(printer);
        if (code == 0)
            continue;

        if (code != TEXT_LINE_END)
        {
            switch (TEXT_CODE(code))
            {
            case 0:
                box->fast |= layer->state->skip;

                if (soundMode != TEXT_SOUND_STOP)
                {
                    if (box->fast)
                        soundMode = TEXT_SOUND_HURRY;
                }
                else
                {
                    soundMode = TEXT_SOUND_START;
                }

                box->dirtyLength = 1;
                if (box->fast || code == 0xFF)
                    goto next_char;
                break;

            case TEXT_CODE_NEW_PAGE:
                text_box_new_page(layer, box);
                box->cleared = 1;
                box->fast = 0;
                soundMode = TEXT_SOUND_STOP;

                sound = box->sound;
                if (sound > 4)
                {
                    sound_stop_song(gTextSounds[sound]);
                    box->sound = 1;
                }
                goto next_char;

            case TEXT_CODE_FAST:
                box->fast = 1;
                soundMode = TEXT_SOUND_HURRY;
                goto next_char;

            case TEXT_CODE_CHOICE:
                if (gTextCursor->count == 0)
                {
                    if (box->fast && (soundMode & TEXT_SOUND_START))
                        soundMode = TEXT_SOUND_HURRY;

                    gTextCursor->kind = TEXT_CURSOR_HAND;
                    gTextCursor->choice = 0;
                    layer->state->cursorOff = 0;
                    layer->state->cursorNew++;
                }

                gTextCursor->choiceX[gTextCursor->count] = (box->x & ~7) + printer->x + CHOICE_CURSOR_X;
                gTextCursor->choiceY[gTextCursor->count] =
                    (u16)((box->y & ~7) + printer->y) + CHOICE_CURSOR_Y;
                gTextCursor->count++;
                goto next_char;

            case TEXT_CODE_PAUSE:
                if (box->skipPauses)
                {
                    box->skipPauses--;
                    goto next_char;
                }

                if (soundMode & TEXT_SOUND_START)
                    soundMode = TEXT_SOUND_STOP;
                box->paused = 1;
                break;

            case TEXT_CODE_PLACE:
                code = *printer->text++;

                /* A bug: unless this is 0, the boxes after this one do nothing in this frame. */
                idle = box->y % 8;
                memcpy(&copy, printer, sizeof(struct TextPrinter));
                textHeight = TEXT_HEIGHT(text_measure_pages(copy, 0));

                switch (code)
                {
                case TEXT_PLACE_TOP:
                    lineY = 9;
                    break;
                case TEXT_PLACE_MIDDLE:
                    lineY = (u16)((box->height - 1) * 8 - textHeight + 10) / 2;
                    break;
                case TEXT_PLACE_BOTTOM:
                    lineY = (box->height - 1) * 8 - textHeight - 4;
                    break;
                }

                text_set_string(printer, 0, idle + lineY, printer->text);
                goto next_char;

            case TEXT_CODE_WAIT:
                if (soundMode & TEXT_SOUND_START)
                    soundMode = TEXT_SOUND_STOP;
                box->waitFrames = *printer->text++;
                break;

            case TEXT_CODE_MARK:
                code = *printer->text++;
                box->resumeText = printer->text;

                if (*gTextInsert->compare != code)
                    printer->text = gTextMarkOther;
                else
                    printer->text = gTextMarkSelected;
                goto next_char;

            case TEXT_CODE_ITEM_NAME:
                printer->text++;
                box->resumeText = printer->text;
                printer->text = copy_item_name(box->insert, *gTextInsert->itemId);
                goto next_char;

            case TEXT_CODE_NUMBER:
                printer->text++;
                box->resumeText = printer->text;
                printer->text = format_decimal(box->insert, 0, *gTextInsert->number);
                goto next_char;

            case TEXT_CODE_NUMBER_WIDTH:
                code = *printer->text++;
                box->resumeText = printer->text;
                printer->text = format_decimal(box->insert, code, *gTextInsert->number);
                goto next_char;

            case TEXT_CODE_KEY:
                if (gTextCursor->count == 0)
                {
                    u32 kind;

                    gTextCursor->kind = (kind = *printer->text++) & 3;
                }
                else
                {
                    printer->text++;
                }

                if (soundMode & TEXT_SOUND_START)
                    soundMode = TEXT_SOUND_STOP;

                box->fast = 0;
                layer->state->waitsForKey = 1;
                layer->state->choiceBox = i;
                break;

            case TEXT_CODE_RETURN:
                if (soundMode & TEXT_SOUND_START)
                    soundMode = TEXT_SOUND_STOP;

                if (box->resumeText == NULL)
                {
                    if (box->flags & TEXT_BOX_AUTO_CLOSE)
                    {
                        if (!layer->state->cursorOff && !layer->state->waitsForKey)
                        {
                            layer->state->openBoxes |= cleared;
                            text_box_close(layer, i);
                            layer->state->openBoxes &= ~cleared;
                            cleared = 0;
                            text_sound_update(layer, box->sound, soundMode);
                            box->soundMode = TEXT_SOUND_STOP;
                            continue;
                        }
                    }
                    else
                    {
                        layer->state->busyBoxes &= ~(1 << i);
                    }

                    printer->text -= 2;

                    if (!(box->fast | box->cleared))
                    {
                        text_box_draw_pointer(layer, box, i);
                        drawn |= 1 << i;
                        text_sound_update(layer, box->sound, soundMode);
                        box->soundMode = TEXT_SOUND_STOP;
                        continue;
                    }
                    break;
                }

                printer->text = box->resumeText;
                box->resumeText = NULL;
                goto next_char;
            }
        }

        if (box->dirtyLength)
        {
            dma_copy_or_queue((const void *)box->buffer, (void *)(box->buffer - layer->state->bufferOffset),
                              (box->width + 1) * (box->height + 1) * 32, 32, DMA_NEXT_VBLANK);
            box->dirtyLength = 0;
        }

        text_box_draw_pointer(layer, box, i);
        drawn |= 1 << i;
        text_sound_update(layer, box->sound, soundMode);
        box->soundMode = (soundMode == TEXT_SOUND_STOP || soundMode == TEXT_SOUND_HURRY) ? TEXT_SOUND_STOP
                                                                                         : TEXT_SOUND_PLAYS;
    }

    if (drawn == 0 || layer->state->frame > 1)
        layer->state->frame = 0;
    if (!layer->state->flags.keepMap)
        text_layer_copy_maps(layer, layer->state->openBoxes ^ layer->state->mappedBoxes);

    layer->state->mappedBoxes = layer->state->openBoxes;
    layer->state->busyBoxes &= drawn;
    layer->state->skip = 0;

    return drawn;
}

#define CURSOR_NEXT_FRAME(condition) \
    if (condition)                   \
    {                                \
        cursor->frame++;             \
        cursor->timer = 0;           \
    }

/* Clears the tiles x to xEnd - 1 of row y of the tile map. */
static inline void fill_map_row(struct TextLayer *layer, u16 y, u16 x, u8 xEnd)
{
    for (; x < xEnd; x++)
        layer->state->tileMap[(y << 5) + x] = layer->state->blankTile;
}

/* Closes all boxes. */
void text_layer_close_boxes(struct TextLayer *layer)
{
    struct TextLayerState *state;
    struct TextLayerState *curState;
    u16 i;
    u8 closed;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    struct TextBox *box;

    for (i = 0, box = layer->state->boxes; i < TEXT_BOX_COUNT; i++, box++)
    {
        closed = BIT_IS_CLEAR(layer->state->openBoxes, i);
        state = layer->state;

        if (closed == 0)
        {
            col = box->x >> 3;
            row = box->y >> 3;
            colEnd = box->width + col + 1;
            rowEnd = box->height + row + 1;
            tile_heap_free(layer->heap, box->buffer - state->bufferOffset);
            box->buffer = 0;

            for (y = row; y < rowEnd; y++)
                fill_map_row(layer, y, col, colEnd);

            box->printer.text = NULL;
            state = layer->state;
        }
    }

    state->busyBoxes = 0;
    state->openBoxes = 0;

    curState = layer->state;
    if (curState->flags.scrolling)
    {
        REG_BUF_DISPCNT ^= DISPCNT_WIN0_ON;
        *curState->bgHofs = 0;
        *curState->bgVofs = 0;
        curState->scrollY = 0;
        curState->scrollX = 0;
        curState->flags.scrolling = 0;
    }
}

/* Closes a box, if it is open. */
void text_box_close(struct TextLayer *layer, u16 index)
{
    struct TextLayerState *state;
    struct TextLayerState *curState;
    struct TextBox *box;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    u32 one;

    state = layer->state;
    if (!text_box_closed(state, index))
    {
        box = &state->boxes[index];
        col = box->x >> 3;
        row = box->y >> 3;
        colEnd = box->width + col + 1;
        rowEnd = box->height + row + 1;
        tile_heap_free(layer->heap, box->buffer - state->bufferOffset);
        box->buffer = 0;

        for (y = row; y < rowEnd; y++)
            fill_map_row(layer, y, col, colEnd);

        layer->state->openBoxes &= ~((one = 1) << index);
        layer->state->busyBoxes &= layer->state->openBoxes;
        box->printer.text = NULL;

        curState = layer->state;
        if (curState->openBoxes == 0 && curState->flags.scrolling & one)
        {
            REG_BUF_DISPCNT ^= DISPCNT_WIN0_ON;
            *curState->bgHofs = 0;
            *curState->bgVofs = 0;
            curState->scrollY = 0;
            curState->scrollX = 0;
            curState->flags.scrolling = 0;
        }
    }
}

/* Copies the parts of the tile map under the boxes in mask to VRAM. */
void text_layer_copy_maps(struct TextLayer *layer, u8 mask)
{
    struct TextLayerState *state;
    struct TextBox *box;
    u16 *vram;
    s16 i;

    if (mask != 0)
    {
        state = layer->state;
        vram = BG_MAP((*state->bgCnt & 0x1F00) >> 8);
        for (i = 0, box = state->boxes; i < TEXT_BOX_COUNT; i++, box++)
        {
            if (!BIT_IS_CLEAR(mask, i))
            {
                u16 tileX = box->x >> 3;
                u16 tileY = box->y >> 3;
                u32 place = tileY * 32 + tileX; /* in the map, then in VRAM */
                u16 *map = &layer->state->tileMap[place];
                u16 *end = layer->state->tileMap + (box->height + tileY + 1) * 32 + (box->width + tileX + 2);
                u32 size = (u32)end - (u32)map;

                place = (u32)(vram + place);
                dma_copy_or_queue(map, (void *)place, size, 32, DMA_NEXT_VBLANK);
            }
        }
    }
}

/* ==========================================================================
 * Scrolling
 * ========================================================================== */

/* The mode of text_layer_scroll_start */
#define SCROLL_IN_MAP_TILES     1
#define SCROLL_SPEED_KIND(mode) (((mode) >> 1) & 3)
#define SCROLL_BY_SPEED         1
#define SCROLL_SPEED_SLOW       0x40 /* in the speed: it is in 1/16 pixels */

/* Starts to move the boxes by (x, y), in pixels, or in map tiles (16 pixels) if mode bit 0 is set. The way
 * takes `speed` frames; if mode bits 1-2 are 1, `speed` is the pixels per frame, or with bit 6 set in it,
 * 1/16 pixels. A window around the boxes hides what the layer repeats beside them. */
void text_layer_scroll_start(struct TextLayer *layer, u8 mode, s16 x, s16 y, s16 speed)
{
    struct TextLayerState *state;
    struct TextBox *box;
    s16 i;

    if (mode & SCROLL_IN_MAP_TILES)
    {
        x <<= 4;
        y <<= 4;
    }

    if (SCROLL_SPEED_KIND(mode) == SCROLL_BY_SPEED)
    {
        s32 dist = SQRT((x * x + y * y) << 4);

        if (speed & SCROLL_SPEED_SLOW)
            speed = (speed & 0xF) << 2;
        else
            speed = speed << 6;

        layer->state->velX = speed * x / dist;
        layer->state->velY = speed * y / dist;
    }
    else
    {
        layer->state->velX = (x << 4) / speed;
        layer->state->velY = (y << 4) / speed;
    }

    layer->state->targetX = x * 16;
    layer->state->targetY = y * 16;

    if (!layer->state->flags.scrolling)
    {
        layer->state->boxX1 = layer->state->boxY1 = layer->state->posX = layer->state->posY = 0;
        layer->state->boxX0 = SCREEN_WIDTH;
        layer->state->boxY0 = SCREEN_HEIGHT;
        layer->state->flags.scrolling = 1;

        for (i = 0, box = layer->state->boxes; i < TEXT_BOX_COUNT; i++, box++)
        {
            state = layer->state;
            if (!BIT_IS_CLEAR(state->openBoxes, i))
            {
                if (box->x < state->boxX0)
                    state->boxX0 = box->x;
                if (box->y < layer->state->boxY0)
                    layer->state->boxY0 = box->y;
                if (box->x + box->width * 8 > layer->state->boxX1)
                    layer->state->boxX1 = box->x + box->width * 8;
                if (box->y + box->height * 8 > layer->state->boxY1)
                    layer->state->boxY1 = box->y + box->height * 8;
            }
        }

        state = layer->state;
        *state->bgHofs = 0;
        *state->bgVofs = 0;
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BUF_WIN0H = (state->boxX0 << 8) | state->boxX1;
        REG_BUF_WIN0V = (state->boxY0 << 8) | state->boxY1;
        REG_BUF_WININ = WIN_ALL_LAYERS;
        REG_BUF_WINOUT = WIN_BG1 | WIN_BG2 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS;
    }
}

/* Moves the boxes one step, with the window around them, which stays on the screen (240 x 160). */
void text_layer_scroll_step(struct TextLayer *layer)
{
    s16 dx;
    s16 dy;
    s32 scrollX;
    s32 scrollY;

    if (layer->state->flags.scrolling)
    {
        layer->state->posX += layer->state->velX;
        layer->state->posY += layer->state->velY;
        dx = layer->state->posX / 16 - layer->state->scrollX;
        dy = layer->state->posY / 16 - layer->state->scrollY;
        layer->state->boxX0 += dx;
        layer->state->boxY0 += dy;
        layer->state->boxX1 += dx;
        layer->state->boxY1 += dy;

        if (layer->state->velX >= 0)
        {
            if (layer->state->posX >= layer->state->targetX)
            {
                layer->state->posX = layer->state->targetX;
                layer->state->velX = 0;
            }

            if (layer->state->boxX0 > SCREEN_WIDTH)
                layer->state->boxX0 = SCREEN_WIDTH;
            if (layer->state->boxX1 > SCREEN_WIDTH)
                layer->state->boxX1 = SCREEN_WIDTH;
        }
        else
        {
            if (layer->state->posX <= layer->state->targetX)
            {
                layer->state->posX = layer->state->targetX;
                layer->state->velX = 0;
            }

            if (layer->state->boxX0 < 0)
                layer->state->boxX0 = 0;
            if (layer->state->boxX1 < 0)
                layer->state->boxX1 = 0;
        }

        if (layer->state->velY >= 0)
        {
            if (layer->state->posY >= layer->state->targetY)
            {
                layer->state->posY = layer->state->targetY;
                layer->state->velY = 0;
            }

            if (layer->state->boxY0 > SCREEN_HEIGHT)
                layer->state->boxY0 = SCREEN_HEIGHT;
            if (layer->state->boxY1 > SCREEN_HEIGHT)
                layer->state->boxY1 = SCREEN_HEIGHT;
        }
        else
        {
            if (layer->state->posY <= layer->state->targetY)
            {
                layer->state->posY = layer->state->targetY;
                layer->state->velY = 0;
            }

            if (layer->state->boxY0 < 0)
                layer->state->boxY0 = 0;
            if (layer->state->boxY1 < 0)
                layer->state->boxY1 = 0;
        }

        scrollX = layer->state->posX / 16;
        layer->state->scrollX = scrollX;
        scrollX = -scrollX;
        REG_BUF_BG0HOFS = scrollX;
        scrollY = layer->state->posY / 16;
        layer->state->scrollY = scrollY;
        scrollY = -scrollY;
        REG_BUF_BG0VOFS = scrollY;

        REG_BUF_WIN0H = (layer->state->boxX0 << 8) | layer->state->boxX1;
        REG_BUF_WIN0V = (layer->state->boxY0 << 8) | layer->state->boxY1;
    }
}

/* ==========================================================================
 * The cursor and the pointer
 * ========================================================================== */

/* Draws the cursor of the texts at its place in the scrolled layer, if that is on the screen: an arrow that
 * goes up and down, the sign for the end of a text, or a hand that points to a choice. */
void text_cursor_draw(struct TextLayer *layer, struct TextCursor *cursor)
{
    struct TextLayerState *state;
    u16 *oam;
    s16 x;
    u16 y;
    s16 screenY;

    oam = gSys.oamCur;
    state = layer->state;
    x = cursor->x + state->scrollX;
    y = cursor->y + state->scrollY;

    if (x >= -12 && x <= 252)
    {
        screenY = y;
        if (screenY >= -12)
        {
            if (screenY <= 172)
            {
                switch ((u32)cursor->kind)
                {
                case TEXT_CURSOR_ARROW:
                    /* goes up and down by 3 pixels every 20 frames */
                    switch (cursor->frame)
                    {
                    case 0:
                        *oam++ = OAM_Y(screenY + 3);
                        break;
                    case 1:
                        *oam++ = OAM_Y(screenY + 6);
                        break;
                    }

                    *oam++ = OAM_X(x + 1);

                    if (cursor->timer > 20)
                    {
                        cursor->frame ^= 1;
                        cursor->timer = 0;
                    }

                    *oam++ = OAM_PALETTE(15) | 4;
                    break;

                case TEXT_CURSOR_END:
                    /* BUG: the masks for x and y are swapped */
                    *oam++ = (screenY + 3) & 0x1FF;
                    *oam++ = (cursor->x + state->scrollX + 1) & 0xFF;

                    /* blinks */
                    switch (cursor->frame)
                    {
                    case 0:
                        if (cursor->timer > 40)
                        {
                            cursor->frame = 1;
                            cursor->timer = 0;
                        }
                        break;

                    case 1:
                        if (cursor->timer > 20)
                        {
                            cursor->frame = 0;
                            cursor->timer = 0;
                        }
                        break;
                    }

                    *oam++ = (cursor->frame + 17) | (u32)OAM_PALETTE(15);
                    break;

                case TEXT_CURSOR_HAND:
                    *oam++ = OAM_Y(screenY - 8);

                    /* moves 4 pixels to the right and back, slower at the end */
                    switch (cursor->frame)
                    {
                    case 0:
                        *oam++ = OAM_X(x - 16) | OAM_SIZE(1);
                        CURSOR_NEXT_FRAME(cursor->timer != 0);
                        break;

                    case 1:
                        *oam++ = OAM_X(x - 15) | OAM_SIZE(1);
                        CURSOR_NEXT_FRAME(cursor->timer != 0);
                        break;

                    case 2:
                        *oam++ = OAM_X(x - 14) | OAM_SIZE(1);
                        CURSOR_NEXT_FRAME(cursor->timer > 2);
                        break;

                    case 3:
                        *oam++ = OAM_X(x - 13) | OAM_SIZE(1);
                        CURSOR_NEXT_FRAME(cursor->timer > 4);
                        break;

                    case 4:
                        *oam++ = OAM_X(x - 12) | OAM_SIZE(1);
                        CURSOR_NEXT_FRAME(cursor->timer > 6);
                        break;

                    case 5:
                        *oam++ = OAM_X(x - 13) | OAM_SIZE(1);
                        CURSOR_NEXT_FRAME(cursor->timer > 4);
                        break;

                    case 6:
                        *oam++ = OAM_X(x - 14) | OAM_SIZE(1);
                        CURSOR_NEXT_FRAME(cursor->timer > 2);
                        break;

                    case 7:
                        *oam++ = OAM_X(x - 15) | OAM_SIZE(1);
                        if (cursor->timer != 0)
                        {
                            cursor->frame = 0;
                            cursor->timer = 0;
                        }
                        break;
                    }

                    *oam++ = OAM_PALETTE(15);
                    break;
                }

                cursor->timer++;
                oam++; /* attr3 is left alone */
                gSys.oamCur = oam;
            }
        }
    }
}

/* Draws a box's pointer to the speaker, if it has one that is on the screen. */
void text_box_draw_pointer(struct TextLayer *layer, struct TextBox *box, u16 index)
{
    u16 *oam;
    s16 x;
    s16 y;

    if ((box->flags & TEXT_BOX_POINTER_SHOWN) != 0)
    {
        x = box->x + box->ofsX + layer->state->scrollX;
        y = box->y + box->ofsY + layer->state->scrollY;
        if (x >= -12 && x <= 252 && y >= -12 && y <= 172)
        {
            oam = gSys.oamCur;
            *oam++ = (box->tall << 15) | OAM_Y(y);
            *oam++ = OAM_SIZE(box->size16) | OAM_X(x) | (box->vflip << 13) | (box->hflip << 12);
            *oam = box->tile | OAM_PALETTE(15);
            oam += 2;
            gSys.oamCur = oam;
        }
    }
}
