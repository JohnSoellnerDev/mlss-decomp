/* agbcc: -fno-builtin */
/* The texts of the game (class TextLayer): boxes from opening to closing, their frames, pointers and tiles,
 * the text that runs in them, emotes, and names and numbers put into a text. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/anim_set.h"
#include "struct/emote.h"
#include "struct/items.h"
#include "struct/menu_sound.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/unpack.h"
#include "text/get_font.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_printer.h"
#include "text/text_routines.h"
#include "text/text_system.h"

TextCursor *gTextCursor;
TextInsert *gTextInsert;

/* What the text cursor looks like (TextCursor.kind) */
#define TEXT_CURSOR_ARROW 0 /* there is more text */

#define TEXT_CURSOR_END  1
#define TEXT_CURSOR_HAND 2 /* at a choice */

u8 gTextPalettes[] = {
#include "data/text/text_system/gTextPalettes.inc"
};

u8 gTextFrameTiles[] = {
#include "data/text/text_system/gTextFrameTiles.inc"
};

/* The signs that show whether an entry of a list is the chosen one */
u8 *gTextMarkOther = (u8 *)"\xFF-\xFF\n";

u8 *gTextMarkSelected = (u8 *)"\xFF)\xFF\n";

u8 gEmoteDurations[] = {
#include "data/text/text_system/gEmoteDurations.inc"
};

u16 gTextSounds[] = {
#include "data/text/text_system/gTextSounds.inc"
};

u8 gTextBoxTopGaps[] = {
#include "data/text/text_system/gTextBoxTopGaps.inc"
};

/* What text_print_char returns: a character, or 0xFF00 | the command (enum TextCode). */
#define TEXT_LINE_END 0xFF00

/* Where the hand points from, seen from the start of the choice's text */
#define CHOICE_CURSOR_X 11

#define CHOICE_CURSOR_Y -7

/* The mode of TextLayer::scroll_start */
#define SCROLL_IN_MAP_TILES 1

#define SCROLL_BY_SPEED   1
#define SCROLL_SPEED_SLOW 0x40 /* in the speed: it is in 1/16 pixels */

/* The tile drawing routines run from their copy in the heap (gTileDrawRoutines). They draw 4bpp tiles
 * at any pixel position into a picture `stride` tiles wide. */
typedef void (*TileRoutine)(u8 *tiles, const u8 *src, u16 x, u16 y, u8 stride);
typedef void (*TileRowRoutine)(u8 *tiles, const u8 *src, u16 x, u16 y, u8 stride, u16 count);
typedef void (*TileRepeatRoutine)(u8 *tiles, const u8 *src, u16 x, u16 y, u8 stride, u16 count, u16 times);

/* A routine in the copy. Like DIV and MOD a macro: as a function none of the frames matches. */
#define TILE_ROUTINE(type, routine) ((type)(gTileDrawRoutines + (routine - tile_draw)))

u32 gDecPowers[6] = {
#include "data/text/text_system/gDecPowers.inc"
};

static void *format_decimal(void *dst, u16 width, s32 value);
static u8 *copy_item_name(u8 *dst, u16 idx);

/* ==========================================================================
 * Text layers: making and freeing them
 * ========================================================================== */

/* Makes a text layer whose tiles lie in VRAM from regionBase on; recordCount: how many blocks they may be
 * divided into. The boxes are drawn in a copy of that region in the RAM (tileBlock, bufferOffset). */
TextLayer::TextLayer(u32 regionBase, u32 regionSize, u32 recordCount)
{
    gMemFill(0, gTextCursor, sizeof(TextCursor));
    gMemFill(0, gTextInsert, sizeof(TextInsert));

    gTextCursor->nextKeys = A_BUTTON;
    gTextCursor->chooseKeys = A_BUTTON;
    gTextCursor->cancelKeys = B_BUTTON;
    gTextCursor->skipKeys = A_BUTTON;
    gTextCursor->cancelChoice = 1;

    state = heap_alloc_block(HEAP_EWRAM, sizeof(TextLayerState), "AMSI");
    gMemFill(0, state, sizeof(TextLayerState));
    heap = new (HEAP_EWRAM, "AMCW", false) TileHeap(regionBase, regionSize, recordCount);
    void *block = heap_alloc_block(HEAP_EWRAM, regionSize + 32, "AERW");
    state->tileBlock = block;

    u32 aligned = ((u32)block + 31) & ~31;
    state->bufferOffset = aligned - regionBase;
    state->frameTiles = gTextFrameTiles;
}

/* Frees a text layer and stops the sounds of its open boxes. */
TextLayer::~TextLayer()
{
    delete heap;
    heap = NULL;

    if (this->state != NULL)
    {
        s32 i;
        TextBox *box;

        for (i = 0, box = this->state->boxes; i < TEXT_BOX_COUNT; i++, box++)
        {
            bool closed = !(this->state->openBoxes & (1 << i));

            if (!closed)
            {
                if (sound_is_playing(gTextSounds[box->sound]))
                    sound_stop_song(gTextSounds[box->sound]);
            }
        }

        if (this->state->tileBlock != NULL)
            heap_free(this->state->tileBlock);

        heap_free(this->state);
        this->state = NULL;
    }
}

/* ==========================================================================
 * Showing a text layer on a background
 * ========================================================================== */

/* Shows the text layer on a background layer, with its tile map and palette (loaded, if it is one of the 16).
 * number, itemId and compare are what the texts insert. */
void TextLayer::set_bg(u8 bg, u8 palette, u16 *tileMap, u8 fontGroup, u16 blankTile, s32 *number, u16 *itemId,
                       s32 *compare)
{
    state->bgCnt = &REG_BUF_BG0CNT + bg;
    state->bgHofs = &REG_BUF_BG0HOFS + bg * 2;
    state->bgVofs = &REG_BUF_BG0VOFS + bg * 2;
    state->bgLayer = bg;
    state->palette = palette;
    state->tileMap = tileMap;
    state->blankTile = blankTile;

    TextLayerState *obj = state;
    obj->mappedBoxes = 0;
    obj->openBoxes = 0;
    state->busyBoxes = 0;
    state->fontGroup = fontGroup;

    gTextInsert->number = number;
    gTextInsert->itemId = itemId;
    gTextInsert->compare = compare;

    if (palette < 16)
    {
        const u8 *src = gTextPalettes;

        if (gSys.gbPlayer)
            src += 32;
        CpuFastCopy(src, BG_PALETTE(palette), PALETTE_SIZE);
        gSys.bgPalDirty |= 1 << palette;
    }
}

/* Copies the tiles of a box: later, if it is on the screen */
static void text_layer_send_box(TextLayerState *layer, u8 index, u8 *tiles, u8 width, u8 height)
{
    if (layer->mappedBoxes & (1 << index))
    {
        dma_copy_or_queue(tiles, tiles - layer->bufferOffset, (width + 1) * 4 * (height + 1) * 8, 32,
                          DMA_NEXT_VBLANK);
    }
    else
    {
        DmaSet(3, tiles, tiles - layer->bufferOffset,
               (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | ((DMA_ENABLE | DMA_32BIT) << 16));
    }
}

/* ==========================================================================
 * Opening text boxes
 * ========================================================================== */

/* Opens a text box at (x, y) with the text of the current language. The size is in tiles without the frame;
 * width 0: that of the text. pointerX is where the pointer to the speaker stands. The last box closes when
 * another one opens. */
void text_box_open(TextLayer *layer, u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX, u16 flags,
                   u8 sound, u32 texts)
{
    u8 *tiles;

    /* width 0: the box is as wide as its text */
    if (width == 0)
        width = layer->lang_text_size(texts) >> 16;

    u8 *text = ((u8 **)texts)[gSys.lang];

    /* The size of a box with its frame. A shout's frame repeats in steps of 3 x 2 tiles. */
    if ((flags & 7) == TEXT_FRAME_SHOUT)
    {
        if (height < 4)
            height = 4;

        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }

    /* the frame adds room around the text */
    width += 4;
    height += 2;

    /* box 4 closes when another box opens, as the last box does */
    if (index != 4)
    {
        layer->box_close(4);
        layer->copy_maps(16);
    }

    TextBox *box = &layer->state->boxes[index];

    /* A new box: nothing printed, no pointer */
    box->x = x;
    box->y = y;
    box->width = width;
    box->height = height;
    box->flags = flags;
    box->sound = sound;
    box->soundMode = TEXT_SOUND_STOP;
    box->fast = 0;
    box->cleared = 1;
    box->paused = 0;
    box->skipPauses = 0;
    box->resumeText = NULL;

    box->waitFrames = 0;
    box->tall = 0;
    box->size16 = 0;
    box->hflip = 0;
    box->vflip = 0;
    box->ofsY = 0;
    box->ofsX = 0;

    /* the box's tiles come from the heap and are cleared */
    u32 size = (width + 1) * (height + 1) * 32;
    tiles = box->buffer = layer->heap->alloc(size) + layer->state->bufferOffset;
    gMemFill(0, tiles, size);

    /* the box's tiles go into the tile map */
    layer->box_map_tiles(box, x, y, width + 1, height + 1);
    layer->box_set_pointer(box, index, width, height, pointerX, flags);

    text += 2;
    x = x % 8;
    y = y % 8;

    /* the printer draws the text into the box */
    text_printer_setup(&box->printer, tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1, layer->state->fontGroup);
    text_set_string(&box->printer, 0, y + 9 + (height - 4 <= 5 ? gTextBoxTopGaps[height - 4] : 3), text);

    /* the box is open and busy */
    layer->state->busyBoxes |= layer->state->openBoxes |= 1 << index;

    /* Draws the frame and copies the box to VRAM, with the next frame's copies if it is already on the
     * screen */
    switch (flags & 7)
    {
    case TEXT_FRAME_SPEECH:
        layer->box_draw_speech_frame(tiles, x, y, width, height);
        layer->box_fill_white(tiles, x, y, width, height);
        break;

    case TEXT_FRAME_SHOUT:
        layer->box_draw_shout_frame(tiles, x, y, width, height);
        layer->box_fill_white(tiles, x, y, width, height);
        break;

    case TEXT_FRAME_PLAQUE:
        layer->box_draw_plaque_frame(tiles, x, y, width, height);
        layer->box_fill_blue(tiles, x, y, width, height);
        break;

    default:
        gMemFill(0, tiles, (width + 1) * 4 * (height + 1) * 8);
        break;
    }

    TextLayerState *obj = layer->state;
    text_layer_send_box(obj, index, tiles, width, height);
}

/* The same for a text of its own: without a width the text is measured. */
void TextLayer::box_open_text(u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX, u16 flags, u8 sound,
                              u8 *text)
{
    u8 *tiles;

    if (width == 0)
        width = box_text_size(text, 0) >> 16;

    /* The size of a box with its frame. A shout's frame repeats in steps of 3 x 2 tiles. */
    if ((flags & 7) == TEXT_FRAME_SHOUT)
    {
        if (height < 4)
            height = 4;

        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }

    width += 4;
    height += 2;
    TextBox *box = &state->boxes[index];

    /* A new box: nothing printed, no pointer */
    box->x = x;
    box->y = y;
    box->width = width;
    box->height = height;
    box->flags = flags;
    box->sound = sound;
    box->soundMode = TEXT_SOUND_STOP;
    box->fast = 0;
    box->cleared = 1;
    box->paused = 0;
    box->skipPauses = 0;
    box->resumeText = NULL;

    box->waitFrames = 0;
    box->tall = 0;
    box->size16 = 0;
    box->hflip = 0;
    box->vflip = 0;
    box->ofsY = 0;
    box->ofsX = 0;

    /* the box's tiles come from the heap and are cleared */
    u32 size = (width + 1) * (height + 1) * 32;
    tiles = box->buffer = heap->alloc(size) + state->bufferOffset;
    gMemFill(0, tiles, size);
    box_map_tiles(box, x, y, width + 1, height + 1);
    box_set_pointer(box, index, width, height, pointerX, flags);

    text += 2;
    x = x % 8;
    y = y % 8;
    text_printer_setup(&box->printer, tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1, state->fontGroup);
    text_set_string(&box->printer, 0, y + 9 + (height - 4 <= 5 ? gTextBoxTopGaps[height - 4] : 3), text);
    state->busyBoxes |= state->openBoxes |= 1 << index;

    /* Draws the frame and copies the box to VRAM, with the next frame's copies if it is already on the
     * screen */
    switch (flags & 7)
    {
    case TEXT_FRAME_SPEECH:
        box_draw_speech_frame(tiles, x, y, width, height);
        box_fill_white(tiles, x, y, width, height);
        break;

    case TEXT_FRAME_SHOUT:
        box_draw_shout_frame(tiles, x, y, width, height);
        box_fill_white(tiles, x, y, width, height);
        break;

    case TEXT_FRAME_PLAQUE:
        box_draw_plaque_frame(tiles, x, y, width, height);
        box_fill_blue(tiles, x, y, width, height);
        break;

    default:
        gMemFill(0, tiles, (width + 1) * 4 * (height + 1) * 8);
        break;
    }

    TextLayerState *obj = state;
    text_layer_send_box(obj, index, tiles, width, height);
}

/* ==========================================================================
 * Pauses and the size of texts
 * ========================================================================== */

/* Lets the text of an open box go on after a pause or, when it isn't at one yet, go through the next one. */
void TextLayer::box_unpause(u16 k)
{
    TextLayerState *table = state;

    if (!(table->openBoxes & (1 << k)))
        return;

    TextBox *slot = &table->boxes[k];
    if (slot->paused)
        slot->paused = 0;
    else
        slot->skipPauses++;
}

/* The texts of the scripts start with their size: the width in tiles goes to the upper half of the result,
 * the height to the lower one. */
u32 TextLayer::lang_text_size(u32 texts)
{
    u8 *entry = ((u8 **)texts)[gSys.lang];

    return (entry[0] << 16) | entry[1];
}

/* The size of a text in the font of the text boxes, as text_measure_pages gives it. */
u32 TextLayer::box_text_size(void *text, u32 mode)
{
    TextPrinter printer;

    text_printer_setup(&printer, NULL, 32, 0, 0, 0, 0, 6, 1, state->fontGroup);
    text_set_string(&printer, 0, 0, text);
    return text_measure_pages(printer, mode);
}

/* ==========================================================================
 * One frame of the text layer
 * ========================================================================== */

/* One frame of the text layer: the cursor and the keys, then the boxes, each of which prints a letter every
 * other frame, or the rest of its page at once. Returns the boxes that are still there, bit i for box i. */
u16 TextLayer::update()
{
    TextCursor *cursor;
    TextBox *box;
    TextPrinter *printer;
    u16 lineY;
    u16 drawn;
    u16 idle;
    u16 cleared;
    s16 i;
    s32 code;
    u8 soundMode;
    u32 textHeight;

    /* no open box: nothing to do */
    if (state->openBoxes == 0)
        return 0;

    state->frame++;

    /* the cursor goes off once after a choice or a key */
    if (state->cursorOff)
    {
        gTextCursor->kind = 0;
        gTextCursor->on = 0;
        state->cursorOff = 0;
    }
    else if (state->waitsForKey)
    {
        /* waiting for a key or a choice: the cursor works */
        cursor = gTextCursor;

        /* several choices: the d-pad moves the cursor between them */
        if (cursor->count > 1)
        {
            if (gSys.keys[KEY_SLOT_PAD].held & DPAD_UP)
            {
                if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_UP)
                {
                    /* The cursor goes to the choice before or after; from one end of the list to the other */
                    if (cursor->choice != 0)
                        cursor->choice--;
                    else
                        cursor->choice = cursor->count - 1;

                    play_sound(SE_CHOICE_MOVE, -1);
                }
            }
            else if (gSys.keys[KEY_SLOT_PAD].held & DPAD_LEFT)
            {
                if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_LEFT)
                {
                    if (cursor->choice != 0)
                        cursor->choice--;
                    else
                        cursor->choice = cursor->count - 1;

                    play_sound(SE_CHOICE_MOVE, -1);
                }
            }
            else if (gSys.keys[KEY_SLOT_PAD].held & DPAD_DOWN)
            {
                if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_DOWN)
                {
                    if (cursor->choice < cursor->count - 1)
                        cursor->choice++;
                    else
                        cursor->choice = 0;

                    play_sound(SE_CHOICE_MOVE, -1);
                }
            }
            else if (gSys.keys[KEY_SLOT_PAD].held & DPAD_RIGHT)
            {
                if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_RIGHT)
                {
                    if (cursor->choice < cursor->count - 1)
                        cursor->choice++;
                    else
                        cursor->choice = 0;

                    play_sound(SE_CHOICE_MOVE, -1);
                }
            }

            cursor->x = gTextCursor->choiceX[gTextCursor->choice];
            cursor->y = gTextCursor->choiceY[gTextCursor->choice];
        }
        else if (cursor->count == 0)
        {
            /* without choices the cursor sits at the lower right corner of the box */
            box = &state->boxes[state->choiceBox];
            cursor->x = box->x + box->width * 8 - 17;
            cursor->y = box->y + box->height * 8 - 20;
            state->cursorNew++;
            gTextCursor->count++;
        }

        /* a new cursor starts its animation */
        if (state->cursorNew)
        {
            cursor->on = 1;
            cursor->frame = 0;
            cursor->timer = 1;
            state->cursorNew = 0;
        }
        else if (gTextCursor->count > 1)
        {
            /* the confirm keys pick the choice */
            if (gTextCursor->chooseKeys & gSys.keys[KEY_SLOT_PAD].pressed)
            {
                play_sound(SE_MENU_CONFIRM, -1);
                state->waitsForKey = 0;
                state->cursorOff = 1;
                gTextCursor->cancelChoice = 1;
                gTextCursor->count = 0;
            }
            else if (gTextCursor->cancelChoice < gTextCursor->count &&
                     (gTextCursor->cancelKeys & gSys.keys[KEY_SLOT_PAD].pressed))
            {
                /* the cancel keys pick the cancel choice, if there is one */
                play_sound(SE_MENU_BACK, -1);
                state->waitsForKey = 0;
                state->cursorOff = 1;

                gTextCursor->choice = gTextCursor->cancelChoice;
                gTextCursor->cancelChoice = 1;
                gTextCursor->count = 0;
            }
        }
        else if (gTextCursor->nextKeys & gSys.keys[KEY_SLOT_PAD].pressed)
        {
            state->waitsForKey = 0;
            state->cursorOff = 1;
            gTextCursor->count = 0;
        }

        /* the cursor is drawn at its place */
        cursor_draw(cursor);
    }
    else if (gTextCursor->skipKeys & gSys.keys[KEY_SLOT_PAD].pressed)
    {
        state->skip = 1;
    }

    cleared = 0;
    drawn = 0;
    idle = 0;
    state->busyBoxes = 0x7F;

    if (!state->skip)
        idle = state->frame != 1;

    /* each open box in turn */
    for (i = 0, box = state->boxes; i < TEXT_BOX_COUNT; i++, box++)
    {
        if (!(state->openBoxes & (1 << i)))
            continue;

        /* the boxes only get their pointers drawn for now */
        if (idle)
        {
            box_draw_pointer(box, i);
            drawn |= 1 << i;
            continue;
        }

        /* a box that was cleared is closed now */
        if (box->cleared)
        {
            box_draw_pointer(box, i);
            state->openBoxes &= ~(1 << i);
            state->mappedBoxes |= 1 << i;
            box->soundMode = TEXT_SOUND_STOP;
            box->cleared = 0;

            cleared |= 1 << i;
            drawn |= 1 << i;
            continue;
        }

        /* a box at a pause waits until it is let go on */
        if (box->paused)
        {
            box_draw_pointer(box, i);
            box->soundMode = TEXT_SOUND_STOP;
            drawn |= 1 << i;
            continue;
        }

        /* the box with the choice waits for the key */
        if (state->waitsForKey && state->choiceBox == i)
        {
            box_draw_pointer(box, i);
            box->soundMode = TEXT_SOUND_STOP;
            drawn |= 1 << i;
            continue;
        }

        /* a wait: the frames count down */
        if (box->waitFrames != 0)
        {
            box_draw_pointer(box, i);
            box->soundMode = TEXT_SOUND_STOP;
            box->waitFrames--;
            drawn |= 1 << i;
            continue;
        }

        /* the box prints one character, unless a command says otherwise */
        printer = &box->printer;
        box->dirtyLength = 0;
        soundMode = box->soundMode;
    next_char:
        code = text_print_char(printer);
        if (code == 0)
            continue;

        if (code != TEXT_LINE_END)
        {
            switch ((code & 0xFFE0) == 0xFF00 ? code & 0x1F : 0)
            {
            case 0:
                /* a letter: when the text is fast or skipped, the sound is hurried */
                box->fast = box->fast | state->skip;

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

            /* a new page: the box is emptied and its sound stops */
            case TEXT_CODE_NEW_PAGE:
                box_new_page(box);
                box->cleared = 1;
                box->fast = 0;
                soundMode = TEXT_SOUND_STOP;

                /* a sound that is still playing is stopped */
                if (box->sound > 4)
                {
                    sound_stop_song(gTextSounds[box->sound]);
                    box->sound = 1;
                }

                goto next_char;

            /* the rest of the text is fast */
            case TEXT_CODE_FAST:
                box->fast = 1;
                soundMode = TEXT_SOUND_HURRY;
                goto next_char;

            case TEXT_CODE_CHOICE:
                /* the first choice turns the cursor into a hand */
                if (gTextCursor->count == 0)
                {
                    if (box->fast && (soundMode & TEXT_SOUND_START))
                        soundMode = TEXT_SOUND_HURRY;

                    gTextCursor->kind = TEXT_CURSOR_HAND;
                    gTextCursor->choice = 0;
                    state->cursorOff = 0;
                    state->cursorNew++;
                }

                /* each choice gets its place for the cursor */
                gTextCursor->choiceX[gTextCursor->count] = (box->x & ~7) + printer->x + CHOICE_CURSOR_X;
                gTextCursor->choiceY[gTextCursor->count] =
                    (u16)((box->y & ~7) + printer->y) + CHOICE_CURSOR_Y;
                gTextCursor->count++;
                goto next_char;

            case TEXT_CODE_PAUSE:
                /* pauses that are skipped are counted down */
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

                /* the height of the text, for the placing */
                textHeight = text_measure_pages(*printer, 0) & 0xFFFF;

                switch (code)
                {
                case TEXT_PLACE_TOP:
                    lineY = 9;
                    break;

                case TEXT_PLACE_MIDDLE:
                    lineY = (box->height - 1) * 8 - textHeight + 10;
                    lineY /= 2;
                    break;

                case TEXT_PLACE_BOTTOM:
                    lineY = (box->height - 1) * 8 - textHeight - 4;
                    break;
                }

                text_set_string(printer, 0, idle + lineY, printer->text);
                goto next_char;

            /* a wait: the box stops for some frames */
            case TEXT_CODE_WAIT:
                if (soundMode & TEXT_SOUND_START)
                    soundMode = TEXT_SOUND_STOP;

                box->waitFrames = *printer->text++;
                break;

            /* a mark picks one of two texts, by the value compared */
            case TEXT_CODE_MARK:
                code = *printer->text++;
                box->resumeText = printer->text;

                if (*gTextInsert->compare != code)
                    printer->text = gTextMarkOther;
                else
                    printer->text = gTextMarkSelected;

                goto next_char;

            /* an item's name is inserted, in the current language */
            case TEXT_CODE_ITEM_NAME:
                printer->text++;
                box->resumeText = printer->text;
                printer->text = copy_item_name(box->insert, *gTextInsert->itemId);
                goto next_char;

            /* a number is inserted */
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

            /* the text waits for a key */
            case TEXT_CODE_KEY:
                if (gTextCursor->count == 0)
                {
                    gTextCursor->kind = *printer->text++;
                }
                else
                {
                    printer->text++;
                }

                if (soundMode & TEXT_SOUND_START)
                    soundMode = TEXT_SOUND_STOP;

                box->fast = 0;
                state->waitsForKey = 1;
                state->choiceBox = i;
                break;

            /* the end of a text: the box closes if it is set to, or waits */
            case TEXT_CODE_RETURN:
                if (soundMode & TEXT_SOUND_START)
                    soundMode = TEXT_SOUND_STOP;

                if (box->resumeText == NULL)
                {
                    if (box->flags & TEXT_BOX_AUTO_CLOSE)
                    {
                        if (!state->cursorOff && !state->waitsForKey)
                        {
                            state->openBoxes |= cleared;
                            box_close(i);
                            state->openBoxes &= ~cleared;

                            cleared = 0;
                            sound_update(box->sound, soundMode);
                            box->soundMode = TEXT_SOUND_STOP;
                            continue;
                        }
                    }
                    else
                    {
                        state->busyBoxes &= ~(1 << i);
                    }

                    printer->text -= 2;

                    if (!(box->fast | box->cleared))
                    {
                        box_draw_pointer(box, i);
                        drawn |= 1 << i;
                        sound_update(box->sound, soundMode);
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

        /* the changed tiles are copied to VRAM */
        if (box->dirtyLength)
        {
            dma_copy_or_queue(box->buffer, box->buffer - state->bufferOffset,
                              (box->width + 1) * (box->height + 1) * 32, 32, DMA_NEXT_VBLANK);
            box->dirtyLength = 0;
        }

        /* the pointer is drawn, and the letter's sound plays */
        box_draw_pointer(box, i);
        drawn |= 1 << i;
        sound_update(box->sound, soundMode);
        box->soundMode = (soundMode == TEXT_SOUND_STOP || soundMode == TEXT_SOUND_HURRY) ? TEXT_SOUND_STOP
                                                                                         : TEXT_SOUND_PLAYS;
    }

    /* nothing drawn: the frame count starts again */
    if (drawn == 0 || state->frame > 1)
        state->frame = 0;

    /* the map is copied to VRAM, unless it is kept */
    if (!state->keepMap)
        copy_maps(state->openBoxes ^ state->mappedBoxes);

    state->mappedBoxes = state->openBoxes;
    state->busyBoxes &= drawn;
    state->skip = 0;
    return drawn;
}

/* ==========================================================================
 * Closing the boxes
 * ========================================================================== */

/* Closes all boxes. */
void TextLayer::close_boxes()
{
    TextLayerState *state;
    u16 i;
    TextBox *box;

    for (i = 0, box = this->state->boxes; i < TEXT_BOX_COUNT; i++, box++)
    {
        u8 closed = !(this->state->openBoxes & (1 << i));

        state = this->state;

        if (closed == 0)
        {
            /* the box's place in cells */
            u16 col = box->x >> 3;
            u16 row = box->y >> 3;
            u8 colEnd = box->width + col + 1;
            u8 rowEnd = box->height + row + 1;

            /* its tiles go back to the heap */
            heap->release(box->buffer - state->bufferOffset);
            box->buffer = NULL;

            /* its cells are blanked in the map */
            for (u16 y = row; y < rowEnd; y++)
            {
                u16 x = col;

                for (; x < colEnd; x++)
                    this->state->tileMap[y * 32 + x] = this->state->blankTile;
            }

            /* the box has no text any more */
            box->printer.text = NULL;
            state = this->state;
        }
    }

    /* no box is open or busy now */
    state->busyBoxes = 0;
    state->openBoxes = 0;

    TextLayerState *curState = this->state;

    /* a scroll is running: the window and the offsets go back */
    if (curState->scrolling)
    {
        REG_BUF_DISPCNT ^= DISPCNT_WIN0_ON;
        *curState->bgHofs = 0;
        *curState->bgVofs = 0;
        curState->scrollY = 0;
        curState->scrollX = 0;
        curState->scrolling = 0;
    }
}

/* Closes a box, if it is open. */
void TextLayer::box_close(u16 index)
{
    bool closed = !(this->state->openBoxes & (1 << index));

    if (!closed)
    {
        TextBox *box = &this->state->boxes[index];
        u16 col = box->x >> 3;
        u16 row = box->y >> 3;
        u8 colEnd = box->width + col + 1;
        u8 rowEnd = box->height + row + 1;
        heap->release(box->buffer - this->state->bufferOffset);
        box->buffer = NULL;

        /* its tiles are blanked on the map */
        for (u16 y = row; y < rowEnd; y++)
        {
            u16 x = col;

            for (; x < colEnd; x++)
                this->state->tileMap[y * 32 + x] = this->state->blankTile;
        }

        /* the box is no longer open or busy */
        this->state->openBoxes &= ~(1 << index);
        this->state->busyBoxes &= this->state->openBoxes;
        box->printer.text = NULL;

        TextLayerState *curState = this->state;

        /* the last open box is gone: the scroll window is switched off and the scroll is reset */
        if (curState->openBoxes == 0 && curState->scrolling & 1)
        {
            REG_BUF_DISPCNT ^= DISPCNT_WIN0_ON;
            *curState->bgHofs = 0;
            *curState->bgVofs = 0;
            curState->scrollY = 0;
            curState->scrollX = 0;
            curState->scrolling = 0;
        }
    }
}

/* Copies the parts of the tile map under the boxes in mask to VRAM. */
void TextLayer::copy_maps(u8 mask)
{
    if (mask != 0)
    {
        s16 i;
        TextBox *box;
        u16 *vram = BG_MAP((*this->state->bgCnt & 0x1F00) >> 8);

        for (i = 0, box = this->state->boxes; i < TEXT_BOX_COUNT; i++, box++)
        {
            bool skipped = !(mask & (1 << i));

            if (!skipped)
            {
                u16 tileX = box->x >> 3;
                u16 tileY = box->y >> 3;
                u32 place = tileY * 32 + tileX; /* in the map, then in VRAM */
                u16 *map = &this->state->tileMap[place];
                u16 *end = this->state->tileMap + (box->height + tileY + 1) * 32 + (box->width + tileX + 2);
                u32 size = (u32)end - (u32)map;

                place = (u32)(vram + place);
                dma_copy_or_queue(map, (void *)place, size, 32, DMA_NEXT_VBLANK);
            }
        }
    }
}

/* ==========================================================================
 * Scrolling the boxes
 * ========================================================================== */

/* Starts to move the boxes by (x, y), in pixels, or in map tiles (16 pixels) if mode bit 0 is set. The way
 * takes `speed` frames; if mode bits 1-2 are 1, `speed` is the pixels per frame, or with bit 6 set in it,
 * 1/16 pixels. A window around the boxes hides what the layer repeats beside them. */
void TextLayer::scroll_start(u8 mode, s16 x, s16 y, s16 speed)
{
    if (mode & SCROLL_IN_MAP_TILES)
    {
        x <<= 4;
        y <<= 4;
    }

    /* at a speed: the steps point the way to the target */
    if (((mode >> 1) & 3) == SCROLL_BY_SPEED)
    {
        s32 dist = gSqrt((x * x + y * y) << 4);

        if (speed & SCROLL_SPEED_SLOW)
            speed = (speed & 0xF) << 2;
        else
            speed <<= 6;

        state->velX = speed * x / dist;
        state->velY = speed * y / dist;
    }
    else
    {
        /* in frames: the whole way takes speed frames */
        state->velX = (x << 4) / speed;
        state->velY = (y << 4) / speed;
    }

    /* the target in 1/16 pixels */
    state->targetX = x * 16;
    state->targetY = y * 16;

    /* a new scroll: the window is set round the open boxes */
    if (!state->scrolling)
    {
        s16 i;
        TextBox *box;

        state->boxX1 = state->boxY1 = state->posX = state->posY = 0;
        state->boxX0 = SCREEN_WIDTH;
        state->boxY0 = SCREEN_HEIGHT;
        state->scrolling = 1;

        /* the window covers all open boxes */
        for (i = 0, box = state->boxes; i < TEXT_BOX_COUNT; i++, box++)
        {
            bool closed = !(state->openBoxes & (1 << i));

            if (!closed)
            {
                if (box->x < state->boxX0)
                    state->boxX0 = box->x;
                if (box->y < state->boxY0)
                    state->boxY0 = box->y;
                if (box->x + box->width * 8 > state->boxX1)
                    state->boxX1 = box->x + box->width * 8;
                if (box->y + box->height * 8 > state->boxY1)
                    state->boxY1 = box->y + box->height * 8;
            }
        }

        *state->bgHofs = 0;
        *state->bgVofs = 0;

        /* the background is reset, and the window is turned on */
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BUF_WIN0H = WIN_RANGE(state->boxX0, state->boxX1);
        REG_BUF_WIN0V = WIN_RANGE(state->boxY0, state->boxY1);
        REG_BUF_WININ = WIN_ALL_LAYERS;
        REG_BUF_WINOUT = WIN_BG1 | WIN_BG2 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS;
    }
}

/* Moves the boxes one step, with the window around them, which stays on the screen (240 x 160). */
void TextLayer::scroll_step()
{
    if (state->scrolling)
    {
        /* the scroll moves one step */
        state->posX += state->velX;
        state->posY += state->velY;
        s16 dx = state->posX / 16 - state->scrollX;
        s16 dy = state->posY / 16 - state->scrollY;

        /* the window moves with the scroll */
        state->boxX0 += dx;
        state->boxY0 += dy;
        state->boxX1 += dx;
        state->boxY1 += dy;

        if (state->velX >= 0)
        {
            /* the scroll stops at its target */
            if (state->posX >= state->targetX)
            {
                state->posX = state->targetX;
                state->velX = 0;
            }

            /* the window stays on the screen */
            if (state->boxX0 > SCREEN_WIDTH)
                state->boxX0 = SCREEN_WIDTH;
            if (state->boxX1 > SCREEN_WIDTH)
                state->boxX1 = SCREEN_WIDTH;
        }
        else
        {
            if (state->posX <= state->targetX)
            {
                state->posX = state->targetX;
                state->velX = 0;
            }

            if (state->boxX0 < 0)
                state->boxX0 = 0;
            if (state->boxX1 < 0)
                state->boxX1 = 0;
        }

        /* the same steps for the height */
        if (state->velY >= 0)
        {
            if (state->posY >= state->targetY)
            {
                state->posY = state->targetY;
                state->velY = 0;
            }

            if (state->boxY0 > SCREEN_HEIGHT)
                state->boxY0 = SCREEN_HEIGHT;
            if (state->boxY1 > SCREEN_HEIGHT)
                state->boxY1 = SCREEN_HEIGHT;
        }
        else
        {
            if (state->posY <= state->targetY)
            {
                state->posY = state->targetY;
                state->velY = 0;
            }

            if (state->boxY0 < 0)
                state->boxY0 = 0;
            if (state->boxY1 < 0)
                state->boxY1 = 0;
        }

        s32 scrollX = state->posX / 16;
        state->scrollX = scrollX;
        scrollX = -scrollX;
        REG_BUF_BG0HOFS = scrollX;
        s32 scrollY = state->posY / 16;
        state->scrollY = scrollY;

        scrollY = -scrollY;
        REG_BUF_BG0VOFS = scrollY;
        REG_BUF_WIN0H = WIN_RANGE(state->boxX0, state->boxX1);
        REG_BUF_WIN0V = WIN_RANGE(state->boxY0, state->boxY1);
    }
}

/* ==========================================================================
 * The cursor of the texts
 * ========================================================================== */

/* Draws the cursor of the texts at its place in the scrolled layer, if that is on the screen: an arrow that
 * goes up and down, the sign for the end of a text, or a hand that points to a choice. */
void TextLayer::cursor_draw(TextCursor *cursor)
{
    u16 *oam = gSys.oamCur;
    TextLayerState *state = this->state;
    s16 x = cursor->x + state->scrollX;
    u16 y = cursor->y + state->scrollY;

    /* the cursor is drawn only while it is on the screen */
    if (x >= -12 && x <= 252)
    {
        s16 screenY = y;

        if (screenY >= -12)
        {
            if (screenY <= 172)
            {
                /* the kind of cursor: an arrow, the end sign or a hand */
                switch (cursor->kind)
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

                /* the end sign of a text, which blinks */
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

                    *oam++ = (cursor->frame + 17) | OAM_PALETTE(15);
                    break;

                /* a hand points at a choice */
                case TEXT_CURSOR_HAND:
                    *oam++ = OAM_Y(screenY - 8);

                    /* moves 4 pixels to the right and back, slower at the end */
                    switch (cursor->frame)
                    {
                    case 0:
                        *oam++ = OAM_X(x - 16) | OAM_SIZE(1);

                        if (cursor->timer != 0)
                        {
                            cursor->frame++;
                            cursor->timer = 0;
                        }

                        break;

                    case 1:
                        *oam++ = OAM_X(x - 15) | OAM_SIZE(1);

                        if (cursor->timer != 0)
                        {
                            cursor->frame++;
                            cursor->timer = 0;
                        }

                        break;

                    case 2:
                        *oam++ = OAM_X(x - 14) | OAM_SIZE(1);

                        if (cursor->timer > 2)
                        {
                            cursor->frame++;
                            cursor->timer = 0;
                        }

                        break;

                    case 3:
                        *oam++ = OAM_X(x - 13) | OAM_SIZE(1);

                        if (cursor->timer > 4)
                        {
                            cursor->frame++;
                            cursor->timer = 0;
                        }

                        break;

                    case 4:
                        *oam++ = OAM_X(x - 12) | OAM_SIZE(1);

                        if (cursor->timer > 6)
                        {
                            cursor->frame++;
                            cursor->timer = 0;
                        }

                        break;

                    case 5:
                        *oam++ = OAM_X(x - 13) | OAM_SIZE(1);

                        if (cursor->timer > 4)
                        {
                            cursor->frame++;
                            cursor->timer = 0;
                        }

                        break;

                    case 6:
                        *oam++ = OAM_X(x - 14) | OAM_SIZE(1);

                        if (cursor->timer > 2)
                        {
                            cursor->frame++;
                            cursor->timer = 0;
                        }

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

                /* the cursor's animation time counts up */
                cursor->timer++;
                oam++; /* attr3 is left alone */
                gSys.oamCur = oam;
            }
        }
    }
}

/* ==========================================================================
 * The frames and pointers of the boxes
 * ========================================================================== */

/* Draws a box's pointer to the speaker, if it has one that is on the screen. */
void TextLayer::box_draw_pointer(TextBox *box, u16 index)
{
    if ((box->flags & TEXT_BOX_POINTER_SHOWN) != 0)
    {
        s16 x = box->x + box->ofsX + state->scrollX;
        s16 y = box->y + box->ofsY + state->scrollY;

        if (x >= -12 && x <= 252 && y >= -12 && y <= 172)
        {
            u16 *oam = gSys.oamCur;

            *oam++ = (box->tall << 15) | OAM_Y(y);
            *oam++ = OAM_SIZE(box->size16) | OAM_X(x) | (box->vflip << 13) | (box->hflip << 12);
            *oam = box->tile | OAM_PALETTE(15);
            oam += 2;
            gSys.oamCur = oam;
        }
    }
}

/* The frame of a speech balloon: round corners, thin edges. w and h are the size of the box in tiles. */
void TextLayer::box_draw_speech_frame(u8 *tiles, s16 x, s16 y, u8 w, u8 h)
{
    u8 *src;
    u8 *buf;
    u8 stride;

    /* the pieces of the frame are copied one by one into a buffer and drawn */
    src = state->frameTiles;
    stride = w + 1;
    buf = heap_alloc_block(HEAP_EWRAM, 4 * TILE_SIZE_4BPP, "AMCG");
    DmaCopy32(3, src + 6 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 7 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 2 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x, y + 4, stride, 3);

    /* the top: its right corner, and the middle pieces are repeated to the width */
    DmaCopy32(3, src + 2 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 8 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 9 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x + (w - 3) * 8, y + 4, stride, 3);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_right)(tiles, buf, 24, y + 4, stride, w - 5);

    DmaCopy32(3, src + 10 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 11 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 3 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x, y + (h - 1) * 8 - 4, stride, 3);

    DmaCopy32(3, src + 3 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 12 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 13 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x + (w - 3) * 8, y + (h - 1) * 8 - 4, stride, 3);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_right)(tiles, buf, 24, y + (h - 1) * 8 - 4, stride, w - 5);

    /* the left and right edges are repeated downwards */
    DmaCopy32(3, src + 4 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_down)(tiles, buf, x, y + 12, stride, h - 3);
    DmaCopy32(3, src + 5 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_down)(tiles, buf, x + (w - 1) * 8, y + 12, stride, h - 3);
    heap_free(buf);
}

/* ==========================================================================
 * The jagged frame of a shout
 * ========================================================================== */

/* The jagged frame of a shout. w is a multiple of 3, h is even: that is how the edges repeat. */
void TextLayer::box_draw_shout_frame(u8 *tiles, s16 x, s16 y, u8 w, u8 h)
{
    u8 *src = state->frameTiles;
    u8 stride = w + 1;
    u8 *buf = heap_alloc_block(HEAP_EWRAM, 4 * TILE_SIZE_4BPP, "AMCG");

    /* the top edge: its left corner and edge tiles */
    DmaCopy32(3, src + 25 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 26 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 14 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x, y, stride, 3);

    /* the left edge, going down */
    DmaCopy32(3, src + 24 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRoutine, tile_draw)(tiles, buf, x, y + 8, stride);

    /* the bottom edge */
    DmaCopy32(3, src + 31 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 32 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 17 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x, y + (h - 1) * 8, stride, 3);

    /* the bottom left corner */
    DmaCopy32(3, src + 30 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRoutine, tile_draw)(tiles, buf, x, y + (h - 2) * 8, stride);

    /* the top right corner */
    DmaCopy32(3, src + 16 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 27 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 28 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x + (w - 3) * 8, y, stride, 3);

    /* the right edge, going down */
    DmaCopy32(3, src + 29 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRoutine, tile_draw)(tiles, buf, x + (w - 1) * 8, y + 8, stride);

    /* the bottom right corner */
    DmaCopy32(3, src + 19 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 33 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 34 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x + (w - 3) * 8, y + (h - 1) * 8, stride, 3);

    /* the right edge, near the bottom */
    DmaCopy32(3, src + 35 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRoutine, tile_draw)(tiles, buf, x + (w - 1) * 8, y + (h - 2) * 8, stride);

    /* the left edge repeats down to the bottom corner */
    DmaCopy32(3, src + 20 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 21 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRepeatRoutine, tile_column_repeat_down)(tiles, buf, x, y + 16, stride, 2, (h - 3) >> 1);

    /* the top edge repeats to the right */
    DmaCopy32(3, src + 14 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 15 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 16 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRepeatRoutine, tile_row_repeat_right)(tiles, buf, x + 24, y, stride, 3, (w - 4) / 3);

    /* the bottom edge repeats to the right */
    DmaCopy32(3, src + 17 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 18 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 19 * TILE_SIZE_4BPP, buf + 2 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRepeatRoutine, tile_row_repeat_right)(tiles, buf, x + 24, y + (h - 1) * 8, stride, 3,
                                                           (w - 4) / 3);

    /* the right edge repeats down */
    DmaCopy32(3, src + 22 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 23 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRepeatRoutine, tile_column_repeat_down)(tiles, buf, x + (w - 1) * 8, y + 16, stride, 2,
                                                             (h - 3) >> 1);
    heap_free(buf);
}

/* The frame of a plaque, for messages nobody says. */
void TextLayer::box_draw_plaque_frame(u8 *tiles, s16 x, s16 y, u8 w, u8 h)
{
    u8 *src;
    u8 *buf;
    u8 stride;

    /* the frame is drawn in pieces: top row, bottom row, then the sides */
    src = state->frameTiles;
    stride = w + 1;
    buf = heap_alloc_block(HEAP_EWRAM, 4 * TILE_SIZE_4BPP, "AMCG");
    DmaCopy32(3, src + 36 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 37 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x, y, stride, 2);

    DmaCopy32(3, src + 37 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 38 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x + (w - 2) * 8, y, stride, 2);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_right)(tiles, buf, 16, y, stride, w - 3);

    /* the bottom row: its corners, and the middle repeated */
    DmaCopy32(3, src + 42 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 43 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x, y + (h - 1) * 8, stride, 2);

    DmaCopy32(3, src + 43 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    DmaCopy32(3, src + 44 * TILE_SIZE_4BPP, buf + 1 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_draw_row)(tiles, buf, x + (w - 2) * 8, y + (h - 1) * 8, stride, 2);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_right)(tiles, buf, 16, y + (h - 1) * 8, stride, w - 3);

    /* the sides: the left and right edges are repeated downwards */
    DmaCopy32(3, src + 39 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_down)(tiles, buf, x, y + 8, stride, h - 2);
    DmaCopy32(3, src + 41 * TILE_SIZE_4BPP, buf + 0 * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    TILE_ROUTINE(TileRowRoutine, tile_repeat_down)(tiles, buf, x + (w - 1) * 8, y + 8, stride, h - 2);
    heap_free(buf);
}

/* ==========================================================================
 * Pointers from boxes to speakers
 * ========================================================================== */

/* The sprite that points from the box to the speaker, as the flags say: at the upper edge (upside down) or
 * below tile row `row`, mirrored or not, small (8x16) or large (16x16). x is its place from the left edge of
 * the box. */
void TextLayer::box_set_pointer(TextBox *rec, u32 unused2, u32 unused3, u8 row, u16 x, u16 flags)
{
    /* the box has a pointer only when the flag says so */
    if ((flags & TEXT_BOX_POINTER_SHOWN) != 0)
    {
        s32 mode = (flags & 0x700) >> 8;

        /* the pointer is above or below the box, as the mode says */
        if (mode <= TEXT_POINTER_BELOW)
        {
            if (mode >= TEXT_POINTER_ABOVE)
            {
                /* the pointer's place along the box */
                rec->ofsX = x;
                u32 hflip = (flags & TEXT_BOX_POINTER_HFLIP) >> 7;
                rec->hflip = hflip;

                if (mode == TEXT_POINTER_ABOVE)
                    rec->vflip = 1;
                else
                    rec->ofsY = row << 3;

                /* the pointer is moved up one tile */
                rec->ofsY -= 8;

                s32 style = (flags & 0x78) >> 3;

                /* the style: speech, shout, and whether the pointer is large */
                switch (style)
                {
                case TEXT_POINTER_SPEECH:
                case TEXT_POINTER_SPEECH_TOO:
                    /* a small speech pointer: tile 5, tall */
                    rec->tile = 5;
                    rec->tall = 1;
                    rec->ofsX -= 4;
                    break;

                case TEXT_POINTER_LARGE | TEXT_POINTER_SPEECH:
                case TEXT_POINTER_LARGE | TEXT_POINTER_SPEECH_TOO:
                    /* a large speech pointer: 16 by 16 */
                    rec->tile = 9;
                    rec->size16 = 1;
                    rec->ofsX -= 8;
                    break;

                case TEXT_POINTER_SHOUT:
                    /* a small shout pointer */
                    rec->tile = 7;
                    rec->tall = 1;
                    rec->ofsX -= 4;
                    break;

                case TEXT_POINTER_LARGE | TEXT_POINTER_SHOUT:
                    /* a large shout pointer */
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

/* ==========================================================================
 * Box tiles: filling, new pages and sounds
 * ========================================================================== */

TileHeap *TextLayer::get_heap()
{
    return heap;
}

/* Fills cols x rows tiles from the start of the buffer (not used). */
void TextLayer::box_fill_buffer(u8 *tiles, u32 unused2, u32 unused3, u8 cols, u8 rows, u32 pattern)
{
    gTileRectFill(tiles, cols + 1, 0, 0, cols << 3, rows << 3, pattern);
}

/* Clears a box with its frame (not used). */
void TextLayer::box_clear(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gTileRectFill(tiles, cols + 1, x, y, x + cols * 8, y + rows * 8, 0);
}

/* Fills the inside of a box with the colour of a balloon. */
void TextLayer::box_fill_white(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gTileRectFill(tiles, cols + 1, x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                  TEXT_FILL_WHITE);
}

/* The same as TextLayer::box_fill_white (not used). */
void TextLayer::box_fill_white_2(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gTileRectFill(tiles, cols + 1, x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                  TEXT_FILL_WHITE);
}

/* Fills the inside of a box of cols x rows tiles with the colour of a plaque; the frame is one tile wide. */
void TextLayer::box_fill_blue(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gTileRectFill(tiles, cols + 1, x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                  TEXT_FILL_BLUE);
}

/* Empties a box for the next page: fills it, copies it to VRAM and puts the printer back to its first
 * line. */
void TextLayer::box_new_page(TextBox *slot)
{
    /* the frame kind decides the colour the box is emptied with */
    switch (slot->flags & 7)
    {
    case TEXT_FRAME_SPEECH:
    case TEXT_FRAME_SHOUT:
        box_fill_white(slot->buffer, slot->x % 8, slot->y % 8, slot->width, slot->height);
        break;

    case TEXT_FRAME_PLAQUE:
        box_fill_blue(slot->buffer, slot->x % 8, slot->y % 8, slot->width, slot->height);
        break;

    default:
        box_clear(slot->buffer, slot->x % 8, slot->y % 8, slot->width, slot->height);
        break;
    }

    /* the box is copied to VRAM at the next VBlank */
    dma_copy_or_queue(slot->buffer, slot->buffer - state->bufferOffset,
                      (slot->width + 1) * ((slot->height + 1) << 2) << 3, 32, DMA_NEXT_VBLANK);

    /* the printer goes back to the first line, below the top of the frame */
    TextBox *printed = slot;
    printed->printer.x = 0;
    s32 yInTile = printed->y % 8;
    printed->printer.y = yInTile + 9 + (printed->height - 4 <= 5 ? gTextBoxTopGaps[printed->height - 4] : 3);
    printed->printer.inLine = 0;

    printed->printer.text++;
    printed->printer.tall = 0;
    printed->printer.wide = 0;
    printed->printer.align = TEXT_ALIGN_LEFT;
    printed->printer.proportional = 1;
}

/* Marks the tiles from (left, top) to (right, bottom) of a box as changed, besides those marked already (not
 * used). */
void TextLayer::box_mark_dirty(TextBox *slot, s16 left, s16 top, s16 right, s16 bottom)
{
    u16 oldStart = slot->dirtyStart;
    u16 oldLength = slot->dirtyLength;
    s32 columns = slot->width + 1;
    s32 offset = top * columns;

    slot->dirtyStart = (left + offset) << 5;
    columns *= bottom;
    slot->dirtyLength = (right + columns) * 32 - slot->dirtyStart;

    if (oldLength != 0)
    {
        if (oldStart < slot->dirtyStart)
        {
            slot->dirtyLength += slot->dirtyStart - oldStart;
            slot->dirtyStart = oldStart;
        }
        else
        {
            slot->dirtyLength = oldLength + (oldStart - slot->dirtyStart);
        }
    }
}

/* Enters the tiles of a box into the tile map at (x, y), in pixels. The size is in tiles. */
void TextLayer::box_map_tiles(TextBox *slot, u16 x, u16 y, u8 width, u8 height)
{
    u16 tile = (state->palette << 12) | tile_number(slot->buffer - state->bufferOffset);

    x >>= 3;
    y >>= 3;
    width += x;

    height += y;
    for (u16 row = y; row < height; row++)
    {
        for (u16 col = x; col < width; col++)
            state->tileMap[row * 32 + col] = tile++;
    }
}

/* The sound of the letters (index into gTextSounds, 0: none); mode: enum TextSoundMode. When the rest of the
 * page comes at once, it is the shorter sound of the second half of the table. */
void TextLayer::sound_update(u16 sound, u16 mode)
{
    switch (mode)
    {
    case TEXT_SOUND_STOP:
        if (sound != 0)
            sound_stop_song(gTextSounds[sound]);

        break;

    case TEXT_SOUND_START:
        if (sound != 0)
            play_sound(gTextSounds[sound], -1);

        break;

    case TEXT_SOUND_HURRY:
        if (sound != 0)
        {
            sound_stop_song(gTextSounds[sound]);
            play_sound(gTextSounds[sound + 7], -1);
        }

        break;
    }
}

/* The number of a tile at a VRAM offset within the tile block of the text's background layer. */
u32 TextLayer::tile_number(u8 *addr)
{
    return ((u32)(addr - ((*state->bgCnt & 0xC) << 12)) & 0xFFFF) / TILE_SIZE_4BPP;
}

/* ==========================================================================
 * Emotes: the small pictures over objects
 * ========================================================================== */

/* Allocates the emotes with their sprites; none is shown yet. */
Emotes::Emotes()
{
    Emote *emote;
    u16 slotMask;

    emote = entries = heap_alloc_block(HEAP_EWRAM, EMOTE_COUNT * sizeof(Emote), "ABPW");
    gMemFill(0, emote, EMOTE_COUNT * sizeof(Emote));
    obj_palettes_load(7, PALETTES_BUBBLES, 1, 0, 0, &slotMask, 15);

    for (s16 i = EMOTE_COUNT; i > 0; i--, emote++)
    {
        Sprite *sprite;

        emote->object = NO_EMOTE_OBJECT;
        emote->sprite = sprite = sprite_new(0, SPRITE_EMOTES, 1, -1, -1, -1, -1);

        sprite->prio0 = 0;
        sprite->prio1 = 0;
        sprite->prio2 = 0;
        sprite->prio3 = 0;
        sprite_set_anim(sprite, 0, -1, NULL, 0);
    }
}

Emotes::~Emotes()
{
    heap_free(entries);
}

/* Shows an emote (`record`: which one) at (x, y), or with `follow` at that place from the object, for
 * `lifetime` frames (0: until it is hidden). Returns its index, NO_EMOTE if all are in use. */
u8 Emotes::show(u8 objIndex, u8 record, u8 follow, s16 x, s16 y, u8 lifetime)
{
    s16 i;

    i = 0;
    Emote *emote = entries;
    for (; i < EMOTE_COUNT; i++, emote++)
    {
        if (emote->inUse == 0)
        {
            Sprite *sprite = emote->sprite;

            sprite_set_anim(sprite, record, -1, NULL, 0);
            emote->object = objIndex;
            emote->follow = follow;
            emote->baseX = x;
            emote->baseY = y;
            emote->offsetX = 0;
            emote->offsetY = 0;
            emote->lifetime = lifetime;
            emote->inUse = 1;

            sprite->prio0 = sprite->prio1 = sprite->prio2 = sprite->prio3 = 1;
            sprite->depth = 0;
            sprite_turn_on(sprite);
            return i;
        }
    }

    return NO_EMOTE;
}

/* ==========================================================================
 * Measuring and inserting text
 * ========================================================================== */

/* Measures a text without drawing it.
 * With mode bit 0 the text is measured page by page (the wait for a key starts a page) and the largest page
 * counts, otherwise it ends at the first wait for a key. */
u32 text_measure_pages(TextPrinter printer, u32 mode)
{
    u32 maxRight;
    u32 width;

    if (printer.text == NULL)
        return 0;

    u8 *savedText = NULL;
    u32 maxBottom = 0;
    maxRight = 0;
    u32 height = 0;
    width = 0;
    u32 lineHeight = (**printer.font & 0xF) << 2;

    /* the measure starts 32 lower, so the y stays positive */
    printer.y = 32;
    u8 lineStartX = printer.x;
    u8 lineStartY = printer.y;
    printer.inLine = 1;
    u8 ch = *printer.text;

    /* walks the text; with mode 0 it stops at the first wait for a key */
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

        /* the end of the text: the largest page counts */
        if (ch == 0)
        {
            maxBottom -= 32;
            if (width < maxRight)
                width = maxRight;
            if (height < maxBottom)
                height = maxBottom;
            return (height & 0xFFFF) | (width << 16);
        }

        /* a command: its code is read, and the command runs */
        if (ch == TEXT_COMMAND)
        {
            u8 code;
            u8 command = printer.text[1];

            /* the code is the low five bits of the command, if it has no high bits */
            if ((command & 0xE0) == 0)
                code = command & 0x1F;
            else
                code = 0;

            ch = printer.text[2];
            printer.text += 2;
            text_run_command(&printer, 1);

            /* a wait for a key: with mode bit 0 a new page starts here */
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

                u8 glyphHeader = glyphs[0];
                ch = *printer.text;
                u32 glyphH = (glyphHeader & 0xF) << 2;

                if (printer.tall)
                    glyphH = ((glyphHeader & 0xF) << 2) * 2;
                if (lineHeight < glyphH)
                    lineHeight = glyphH;

                printer.x += printer.charGap;

                if (printer.proportional)
                    printer.x += (((glyphs[(ch >> 3) + 1] >> ((ch & 7) << 2)) & 0xF) + 1) << printer.wide;
                else
                    printer.x += ((glyphHeader >> 2) & 0xFC) << printer.wide;
            }

            printer.text++;
        }

        if (savedText != NULL && *printer.text == 0)
            printer.text = savedText;

        ch = *printer.text;
    }
}

/* The control codes of a text that inserts something, for a printer without a text box
 * (text_set_control_handler). While a text is measured the printer goes through the inserted string and then
 * back to the text; while it is printed TextLayer::update does that. */
void text_insert_command(TextPrinter *printer, u32 measuring)
{
    u8 code = printer->text[-1];
    u8 arg = printer->text[0];

    if (measuring == 0)
        return;

    /* the codes above the return code have an argument byte, which is skipped */
    if (code > TEXT_CODE_RETURN)
        printer->text++;

    switch (code)
    {
    case TEXT_CODE_ITEM_NAME:
        /* the place in the text is kept, and the printer goes into the inserted string */
        gTextInsert->resumeText = printer->text;
        printer->text = copy_item_name(gTextInsert->string, *gTextInsert->itemId);
        break;

    case TEXT_CODE_NUMBER:
        gTextInsert->resumeText = printer->text;
        printer->text = format_decimal(gTextInsert->string, 0, *gTextInsert->number);
        break;

    case TEXT_CODE_NUMBER_WIDTH:
        gTextInsert->resumeText = printer->text;
        printer->text = format_decimal(gTextInsert->string, arg, *gTextInsert->number);
        break;

    /* the end of the inserted text: the printer goes back to the text */
    case TEXT_CODE_RETURN:
        if (gTextInsert->resumeText != NULL)
        {
            printer->text = gTextInsert->resumeText;
            gTextInsert->resumeText = NULL;
        }

        break;
    }
}

/* Writes a number to dst, right-aligned in `width` places or, with 0, from the left. The minus sign stands
 * before the first digit. Ends with TEXT_CODE_RETURN. */
static void *format_decimal(void *dst, u16 width, s32 value)
{
    s16 pad = width;
    u8 *p = dst;
    bool signLast = false;

    /* a minus sign: with a width it goes before the first digit, else it is written now */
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

    /* six digits at most */
    value %= 1000000;
    bool started = false;

    /* the width sets how many places are printed */
    for (s16 i = pad ? 6 - pad : 0; i < sizeof(gDecPowers) / sizeof(gDecPowers[0]); i++)
    {
        u16 digit = 0;
        u32 power = gDecPowers[i];

        /* the last digit is always written, even a zero */
        if (i == sizeof(gDecPowers) / sizeof(gDecPowers[0]) - 1)
            started = true;

        /* the digit is how often the power fits into the rest */
        while (value >= power)
        {
            value -= power;
            digit++;
        }

        /* the digits, without leading zeros */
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

    /* the text ends with a return command */
    p[0] = TEXT_COMMAND;
    p[1] = TEXT_CODE_RETURN;
    p[2] = 0;

    /* the minus goes right before the first digit */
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

/* ==========================================================================
 * Emotes: hiding and counting down
 * ========================================================================== */

void Emotes::hide(u8 index)
{
    Emote *emote = &entries[index];

    sprite_turn_off(emote->sprite);
    emote->inUse = 0;
}

/* Counts an emote's frames down and hides it at the end. Returns whether it is still shown. */
bool Emotes::countdown(u8 index)
{
    Emote *emote = &entries[index];

    if (emote->inUse == 0)
        return false;
    if (emote->lifetime == 0)
        return true;
    if (--emote->lifetime != 0)
        return true;

    Emotes *table = this;
    table->hide(index);
    return false;
}

/* Puts an emote to its place, drawn over what stands higher on the screen. */
void Emotes::place(u8 index)
{
    Emote *emote = &entries[index];
    Sprite *sprite = emote->sprite;

    sprite->x = emote->baseX + emote->offsetX;
    sprite->y = emote->baseY + emote->offsetY;
    sprite->depth = 0x7FFF - sprite->y;
}

/* ==========================================================================
 * Starting and closing text, inserting items
 * ========================================================================== */

/* Prepares for text: the drawing routines, the text cursor and what the texts insert, and the tiles of the
 * cursor and the boxes' pointers, which go to the start of the sprite tiles. */
void text_system_open(void)
{
    load_text_routines();
    text_set_control_handler(text_insert_command);
    gTextCursor = heap_alloc_block(HEAP_EWRAM, sizeof(TextCursor), "AMS1");
    gMemFill(0, gTextCursor, sizeof(TextCursor));
    text_insert_alloc();

    const TileArchive *archive = gTileArchives[7];
    const u8 *gfxRecord = archive->data + archive->offsets[3];
    u8 *gfxBuf = heap_alloc_block(HEAP_EWRAM, read_packed_length(gfxRecord), "AMOC");
    gRamDecompressRoutine(gfxRecord, gfxBuf);
    DmaCopy32(3, gfxBuf, OBJ_TILES(0), 20 * TILE_SIZE_4BPP);
    heap_free(gfxBuf);
}

/* Frees what text_system_open allocated. */
void text_system_close(void)
{
    free_text_routines();

    if (gTextCursor != NULL)
    {
        heap_free(gTextCursor);
        gTextCursor = NULL;
    }

    text_insert_free();
}

void text_insert_alloc(void)
{
    gTextInsert = heap_alloc_block(HEAP_EWRAM, sizeof(TextInsert), "AMS2");
    gMemFill(0, gTextInsert, sizeof(TextInsert));
}

void text_insert_free(void)
{
    if (gTextInsert != NULL)
    {
        heap_free(gTextInsert);
        gTextInsert = NULL;
    }
}

/* Writes the name of an item in the current language to dst, ended by TEXT_CODE_RETURN. */
static u8 *copy_item_name(u8 *dst, u16 idx)
{
    u8 *src = gItemTable[idx & 0xFF].names[gSys.lang][0];
    u8 *out = dst;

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
