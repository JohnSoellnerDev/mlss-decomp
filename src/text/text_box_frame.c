/* agbcc: -fno-builtin */
/* The frames of the text boxes (speech, shout, plaque) and their pointers. */

#include "global.h"
#include "struct/text_obj.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "text/get_font.h"
#include "text/text_box_frame.h"
#include "text/text_box_tiles.h"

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

/* The sprite that points from the box to the speaker, as the flags say: at the upper edge (upside down) or
 * below tile row `row`, mirrored or not, small (8x16) or large (16x16). x is its place from the left edge of
 * the box. */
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
                    rec->vflip = 1;
                else
                    rec->ofsY = row << 3;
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

/* Empties a box for the next page: fills it, copies it to VRAM and puts the printer back to its first
 * line. */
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
