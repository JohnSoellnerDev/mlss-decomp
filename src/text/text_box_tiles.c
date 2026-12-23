/* agbcc: -fno-builtin */
/* The tiles of a text box: where they are, filling and clearing them, pausing. */

#include <string.h>
#include "global.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "system/sound.h"
#include "text/text_box_tiles.h"
#include "text/text_printer.h"
#include "text/text_system.h"

/* The number of a tile at a VRAM offset within the tile block of the text's background layer. */
u32 text_tile_number(struct TextLayer *layer, u32 addr)
{
    return ((addr - ((0xC & *layer->state->bgCnt) << 12)) << 16) >> 21;
}

/* The sound of the letters (index into gTextSounds, 0: none); mode: enum TextSoundMode. When the rest of the
 * page comes at once, it is the shorter sound of the second half of the table. */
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
            sound_stop_song(gTextSounds[index]);
        break;
    case TEXT_SOUND_START:
        if (index != 0)
            play_sound(gTextSounds[index], -1);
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

/* Marks the tiles from (left, top) to (right, bottom) of a box as changed, besides those marked already (not
 * used). */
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

/* The texts of the scripts start with their size: the width in tiles goes to the upper half of the result,
 * the height to the lower one. */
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
