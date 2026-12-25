/* agbcc: -fno-builtin */
/* The text window of the minigames: its frame, typing, scrolling and questions. */

#include <string.h>

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/vec3_lerp.h"
#include "minigame/cart_common.h"
#include "minigame/dialog_window.h"
#include "minigame/tile_canvas.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "text/text_printer.h"
#include "text/text_system.h"

/* What text_print_char returns for a text code: DLG_CODE | code, with the code in the lower five bits */
#define DLG_CODE_MASK 0xFFE0
#define DLG_CODE      0xFF00
#define DLG_CHAR      0 /* no code: a character was printed */
#define DLG_PAGE      1 /* clear the window and start again at the top */
#define DLG_FAST      3 /* print the rest up to the next stop at once */
#define DLG_CHOICE    4 /* a choice starts here */
#define DLG_END       10
#define DLG_PLACE     11 /* + byte: the page goes to the top, the middle or the bottom (enum TextPlace) */
#define DLG_WAIT      12 /* + byte: frames to wait */
#define DLG_BRANCH    13 /* + byte: goes to one of two texts (by whether the byte is 0), then back */
#define DLG_STOP      17 /* + byte: wait for A (byte 1: another arrow), or let the player choose */

extern const u8 gHeapTagTileCanvasTiles[];
extern const u8 gHeapTagTileCanvasSpans[];
extern const u8 gHeapTagTileCanvasCode[];
extern const u32 gDialogEmptyTile[];

#define CANVAS_EMPTY_TILE 0x100

#define CLAMP_U16(x, max) ((x) <= 0 ? 0 : (x) > (max) ? (max) : (x))

/* Gives a canvas or a window its BG layer, with the layer's number as its priority. */
#define SET_UP_LAYER(obj, layer, screenBlock, charBlock, scrollType)                                    \
    switch (layer)                                                                                      \
    {                                                                                                   \
    case 0:                                                                                             \
        REG_BUF_BG0CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock);                     \
        (obj)->hofs = (scrollType *)&REG_BUF_BG0HOFS;                                                   \
        (obj)->vofs = (scrollType *)&REG_BUF_BG0VOFS;                                                   \
        break;                                                                                          \
                                                                                                        \
    case 1:                                                                                             \
        REG_BUF_BG1CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(1); \
        (obj)->hofs = (scrollType *)&REG_BUF_BG1HOFS;                                                   \
        (obj)->vofs = (scrollType *)&REG_BUF_BG1VOFS;                                                   \
        break;                                                                                          \
                                                                                                        \
    case 2:                                                                                             \
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(2); \
        (obj)->hofs = (scrollType *)&REG_BUF_BG2HOFS;                                                   \
        (obj)->vofs = (scrollType *)&REG_BUF_BG2VOFS;                                                   \
        break;                                                                                          \
                                                                                                        \
    case 3:                                                                                             \
        REG_BUF_BG3CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(3); \
        (obj)->hofs = (scrollType *)&REG_BUF_BG3HOFS;                                                   \
        (obj)->vofs = (scrollType *)&REG_BUF_BG3VOFS;                                                   \
        break;                                                                                          \
    }

/* ==========================================================================
 * Making the window
 * ========================================================================== */

/* Makes a canvas of 16x16 tiles on a BG layer, with a palette that goes from black to white. Its tiles are
   in the heap `heap`; with hasSpans it can fill polygons. */
struct TileCanvas *tile_canvas_init(struct TileCanvas *canvas, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 heap, BoolArg hasSpans)
{
    u32 spans = hasSpans.value;
    s32 i;
    s32 j;
    u16 *map;
    u32 size;
    u8 *code;

    canvas->tilesBlock = NULL;
    canvas->tiles = NULL;
    canvas->spansBlock = NULL;
    canvas->spans = NULL;
    canvas->charBase = NULL;
    canvas->mapBase = NULL;
    canvas->palette = NULL;
    canvas->codeBlock = NULL;
    canvas->code = NULL;

    if (heap == 0)
        canvas->tilesBlock = heap_alloc_block(0, CANVAS_SIZE + 31, gHeapTagTileCanvasTiles);
    else
        canvas->tilesBlock = heap_alloc_block(1, CANVAS_SIZE + 31, gHeapTagTileCanvasTiles);

    canvas->tiles = (u32 *)ALIGN_UP(canvas->tilesBlock, 32);
    CpuFastFill(0, canvas->tiles, CANVAS_SIZE);
    canvas->hasSpans = spans;

    if (spans != 0)
    {
        canvas->spansBlock = heap_alloc_block(0, CANVAS_SPANS_SIZE + 3, gHeapTagTileCanvasSpans);
        canvas->spans = (u32 *)ALIGN_UP(canvas->spansBlock, 4);
    }

    charBlock = CLAMP_U16(charBlock, 3);
    screenBlock = CLAMP_U16(screenBlock, 31);
    palette = CLAMP_U16(palette, 15);
    canvas->charBase = (u8 *)VRAM + charBlock * BG_CHAR_SIZE;
    canvas->mapBase = (u16 *)(VRAM + screenBlock * BG_MAP_SIZE);
    canvas->palette = BG_PALETTE(palette);

    map = canvas->mapBase;
    for (i = 0; i < 32 * 32; i++)
        map[i] = TILEMAP_PALETTE(palette) | CANVAS_EMPTY_TILE;

    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            map[i * 32 + j] = (i * 16 + j) | TILEMAP_PALETTE(palette);
    }

    tile_canvas_ramp_palette(canvas, 31, 31, 31);
    CpuFastCopy(gDialogEmptyTile, canvas->charBase + CANVAS_SIZE, TILE_SIZE_4BPP);
    CpuFastCopy(canvas->tiles, canvas->charBase, CANVAS_SIZE);
    canvas->scrollX = -56;
    canvas->scrollY = -16;
    SET_UP_LAYER(canvas, layer, screenBlock, charBlock, vu16);

    size = (u32)tile_canvas_routines_end - (u32)tile_canvas_routines;
    canvas->codeBlock = heap_alloc_block(0, size + 3, gHeapTagTileCanvasCode);
    code = (u8 *)ALIGN_UP(canvas->codeBlock, 4);
    CpuCopy32(tile_canvas_routines, code, size);
    canvas->code = code;

    return canvas;
}

extern const u8 gHeapTagDialogFrame[];
extern u32 gWindowTileGraphics[][8];
extern const u8 gHeapTagDialogTiles[];
extern const u8 gHeapTagDialogPrinter[];

/* Makes a text window on a BG layer. */
struct DialogWindow *dialog_init(struct DialogWindow *win, u16 layer, u16 charBlock, u16 screenBlock,
                                 u16 palette)
{
    u32 zero;
    s32 i;
    s32 j;
    u16 *map;
    u32 size;
    u32 codeSize;
    const u8 *src;
    u8 *code;
    u32 slot;
    u8 prio;

    text_insert_alloc();
    win->tilesBlock = NULL;
    win->frame.tiles = NULL;

    win->frame.frameTiles = heap_alloc_block(1, 9 * TILE_SIZE_4BPP, gHeapTagDialogFrame);
    dialog_build_frame_tiles(win, gWindowTileGraphics);
    win->frame.y = 0;
    win->frame.x = 0;
    win->frame.height = 2;
    win->frame.width = 2;

    win->charBase = NULL;
    win->mapBase = NULL;
    win->palette = NULL;
    win->printerBlock = NULL;
    win->codeBlock = NULL;
    win->code = NULL;

    win->state = DIALOG_DONE;
    win->wait = 0;
    win->returnText = NULL;
    win->choiceCount = 0;
    win->choice = 0;
    win->startChoice = 0;
    win->soundOn = 0;
    win->soundId = 0;

    charBlock = CLAMP_U16(charBlock, 3);
    screenBlock = CLAMP_U16(screenBlock, 31);
    palette = CLAMP_U16(palette, 15);
    win->charBase = (u8 *)VRAM + charBlock * BG_CHAR_SIZE;
    win->mapBase = (u16 *)(VRAM + screenBlock * BG_MAP_SIZE);
    win->palette = BG_PALETTE(palette);
    src = gTextPalettes;

    if (gSys.gbPlayer)
        src += 32; /* the brighter one */
    CpuFastCopy(src, win->palette, PALETTE_SIZE);
    win->tilesBlock = heap_alloc_block(1, DIALOG_TILES_SIZE + 31, gHeapTagDialogTiles);
    if (win->tilesBlock == NULL)
        return win;

    win->frame.tiles = (u8 *)ALIGN_UP(win->tilesBlock, 32);
    zero = 0;
    cpu_fast_set(&zero, win->frame.tiles, CPU_SET_SRC_FIXED | DIALOG_TILES_SIZE / 4);
    zero = 0;
    cpu_set(&zero, &win->printer, CPU_SET_SRC_FIXED | CPU_SET_32BIT | sizeof(win->printer) / 4);

    map = win->mapBase;
    for (i = 0; i < 32 * 32; i++)
        map[i] = TILEMAP_PALETTE(palette) | DIALOG_EMPTY_TILE;

    for (i = 0; i < 12; i++)
    {
        for (j = 0; j < 32; j++)
            map[i * 32 + j] = (i * 32 + j) | TILEMAP_PALETTE(palette);
    }

    CpuFastCopy(win->frame.tiles, win->charBase, DIALOG_TILES_SIZE);
    CpuFastCopy(gDialogEmptyTile, win->charBase + DIALOG_TILES_SIZE, TILE_SIZE_4BPP);
    SET_UP_LAYER(win, layer, screenBlock, charBlock, s16);
    size = GLYPH_ROUTINES_SIZE;
    win->printerBlock = heap_alloc_block(0, size, gHeapTagDialogPrinter);

    zero = 0;
    cpu_fast_set(&zero, win->printerBlock, CPU_SET_SRC_FIXED | (size / 4 & 0x1FFFFF));
    text_printer_init(win->printerBlock, gFonts);
    text_set_control_handler(text_insert_command);

    codeSize = (u32)dialog_frame_routine_end - (u32)dialog_frame_routine;
    win->codeBlock = heap_alloc_block(0, codeSize + 3, gHeapTagDialogTiles);
    if (win->codeBlock == NULL)
        return win;

    code = (u8 *)ALIGN_UP(win->codeBlock, 4);
    CpuCopy32(dialog_frame_routine, code, codeSize);
    win->code = code;

    LOAD_SPRITE(2, SPRITE_DIALOG);
    obj_palettes_load(2, PALETTES_BUBBLES, 0, 0, 0, (u16 *)&slot, -1);
    prio = layer & 3;

    win->cursor = sprite_new(2, SPRITE_DIALOG, 0, -1, -1, -1, -1);
    win->cursor->priority.prio0 = prio;
    win->cursor->depth = DEPTH_LAST;
    win->tail = sprite_new(2, SPRITE_DIALOG, 0, -1, -1, -1, -1);
    win->tail->priority.prio0 = prio;
    win->tail->depth = DEPTH_LAST;

    return win;
}

/* Makes the nine tiles of a window's frame from three: gfx[0] is the middle (tile 8), gfx[1] a side (tile 0)
 * and gfx[2] a corner (tile 4). The other sides and corners are these two mirrored and turned. */
void dialog_build_frame_tiles(struct DialogWindow *win, u32 (*gfx)[8])
{
    u32(*dst)[8];
    s32 i;
    s32 j;

    CpuFill32(0, win->frame.frameTiles, 9 * TILE_SIZE_4BPP);
    CpuFastCopy(gfx[1], win->frame.frameTiles, TILE_SIZE_4BPP);
    CpuFastCopy(gfx[2], win->frame.frameTiles[4], TILE_SIZE_4BPP);

    dst = win->frame.frameTiles;
    for (i = 0; i < 8; i++)
    {
        u32(*tileBuf)[8] = win->frame.frameTiles;

        tileBuf[1][i] = gfx[1][7 - i];
        tileBuf[5][i] = gfx[2][7 - i];

        for (j = 0; j < 8; j++)
        {
            dst[2][i] |= ((gfx[1][j] >> (i * 4)) & 0xF) << (j * 4);
            dst[3][i] |= ((gfx[1][j] >> (i * 4)) & 0xF) << ((7 - j) * 4);
            dst[6][i] |= ((gfx[2][i] >> (j * 4)) & 0xF) << ((7 - j) * 4);
        }
    }

    for (i = 0; i < 8; i++)
        dst[7][i] = dst[6][7 - i];

    CpuFastCopy(gfx[0], dst[8], TILE_SIZE_4BPP);
}

/* ==========================================================================
 * Opening it
 * ========================================================================== */

/* dialog_text_width and dialog_text_height, inline: the size of the window for a text, in tiles. */
static inline s32 text_width(u8 *text)
{
    s32 width = text[0] + 4;

    if (width > 3)
    {
        if (width > 30)
            width = 30;
    }
    else
    {
        width = 3;
    }

    return width;
}

static inline s32 text_height(u8 *text)
{
    s32 height;
    s32 lines = text[1];

    if (lines == 2 || lines == 4 || lines == 5 || lines + 1 > 12) /* makes no difference */
        height = lines + 2;
    else
        height = lines + 2;

    if (height > 3)
    {
        if (height > 12)
            height = 12;
    }
    else
    {
        height = 3;
    }

    return height;
}

/* Calls the RAM copy of dialog_frame_draw: empties the window and draws its frame. */
#define DRAW_DIALOG_FRAME(win)                                                                    \
    ((void (*)(struct DialogFrame *))((win)->code + (dialog_frame_draw - dialog_frame_routine)))( \
        &(win)->frame)

/* Goes to the start of a text. */
static inline void dialog_restart(struct DialogWindow *win)
{
    win->wait = 0;
    win->returnText = NULL;
    win->choiceCount = 0;
    win->choice = 0;
    win->startChoice = 0;

    win->state = DIALOG_PRINTING;
}

/* Windows stay 4 px inside the 240x160 screen. */
#define WIN_MARGIN 4

/* From the window to the point its tail shows at */
#define TAIL_HEIGHT    12
#define WIN_MAX_RIGHT  (240 - WIN_MARGIN)
#define WIN_MAX_BOTTOM (160 - WIN_MARGIN)

/* Opens a window without a frame for a text, at (x, y) but inside the screen. A text starts with its width
 * and its height in tiles. */
void dialog_open_plain(struct DialogWindow *win, u8 *text, s32 x, s32 y)
{
    dialog_clear(win);
    win->frame.x = x;
    if (x < WIN_MARGIN)
        win->frame.x = WIN_MARGIN;

    win->frame.y = y;
    if (y < WIN_MARGIN)
        win->frame.y = WIN_MARGIN;

    win->frame.width = text[0];
    win->frame.height = text[1];
    if (win->frame.x + (win->frame.width << 3) > WIN_MAX_RIGHT)
        win->frame.x = WIN_MAX_RIGHT - (win->frame.width << 3);
    if (win->frame.y + (win->frame.height << 3) > WIN_MAX_BOTTOM)
        win->frame.y = WIN_MAX_BOTTOM - (win->frame.height << 3);

    text_printer_setup(&win->printer, win->frame.tiles, 32, 12, (32 - win->frame.width) * 8 + 12, 0, 0, 6, 1,
                       0);
    text_set_string(&win->printer, 0, 6, text + 2);
    dialog_restart(win);
    sprite_turn_off(win->cursor);
    *win->hofs = -win->frame.x;
    *win->vofs = -win->frame.y;
    dialog_upload_tiles(win);
}

/* Opens a window with its frame for a text, at (x, y) but inside the screen. */
void dialog_open(struct DialogWindow *win, u8 *text, s32 x, s32 y)
{
    dialog_clear(win);
    win->frame.x = x;
    if (x < WIN_MARGIN)
        win->frame.x = WIN_MARGIN;

    win->frame.y = y;
    if (y < WIN_MARGIN)
        win->frame.y = WIN_MARGIN;

    win->frame.width = text_width(text);
    win->frame.height = text_height(text);
    if (win->frame.x + (win->frame.width << 3) > WIN_MAX_RIGHT)
        win->frame.x = WIN_MAX_RIGHT - (win->frame.width << 3);
    if (win->frame.y + (win->frame.height << 3) > WIN_MAX_BOTTOM)
        win->frame.y = WIN_MAX_BOTTOM - (win->frame.height << 3);

    text_printer_setup(&win->printer, win->frame.tiles, 32, 12, (32 - win->frame.width) * 8 + 12, 0, 0, 6, 1,
                       2);
    text_set_string(&win->printer, 0, 6, text + 2);
    DRAW_DIALOG_FRAME(win);
    dialog_restart(win);
    sprite_turn_off(win->cursor);
    *win->hofs = -win->frame.x;
    *win->vofs = -win->frame.y;
    dialog_upload_tiles(win);
}

/* Opens a window for what somebody at (x, y) says: above them or, if there is no room, below, with the tail
 * pointing at them. */
void dialog_say(struct DialogWindow *win, u8 *text, s32 x, s32 y, u32 flags)
{
    s32 widthPx;
    s32 heightPx;
    s32 boxX;
    s32 boxY;

    widthPx = text_width(text) << 3;
    heightPx = text_height(text) << 3;

    switch (flags & 0xF)
    {
    case DIALOG_AT_LEFT:
        boxX = WIN_MARGIN;
        break;

    case DIALOG_AT_RIGHT:
        boxX = WIN_MAX_RIGHT;
        break;

    default:
        boxX = x - (widthPx / 2);
        break;
    }

    boxY = (y - heightPx) - TAIL_HEIGHT;
    if (boxY < WIN_MARGIN)
    {
        if (boxY) /* makes no difference */
            boxY = y + TAIL_HEIGHT;
        else
            boxY = y + TAIL_HEIGHT;
    }

    if (boxX < WIN_MARGIN)
        boxX = WIN_MARGIN;
    if (boxY < WIN_MARGIN)
        boxY = WIN_MARGIN;
    if (boxX + widthPx > WIN_MAX_RIGHT)
        boxX = WIN_MAX_RIGHT - widthPx;
    if (boxY + heightPx > WIN_MAX_BOTTOM)
        boxY = WIN_MAX_BOTTOM - heightPx;

    if (boxX + 16 > x)
        boxX = x - 16;
    else if ((boxX + widthPx) - 16 < x)
        boxX = (x - widthPx) + 16;

    if (boxY - TAIL_HEIGHT < y && (boxY + heightPx) + TAIL_HEIGHT > y)
    {
        if (y - boxY < heightPx / 2)
        {
            boxY = y + TAIL_HEIGHT;
            if (boxY + heightPx > WIN_MAX_BOTTOM)
                boxY = (y - heightPx) - TAIL_HEIGHT;
        }
        else
        {
            boxY = (y - heightPx) - TAIL_HEIGHT;
            if (boxY < WIN_MARGIN)
                boxY = y + TAIL_HEIGHT;
        }
    }

    dialog_open(win, text, boxX, boxY);

    if ((flags & 0xF0) == DIALOG_SIDE_TAIL)
        sprite_set_anim(win->tail, DIALOG_ANIM_SIDE_TAIL, -1, NULL, 0);
    else
        sprite_set_anim(win->tail, DIALOG_ANIM_TAIL, -1, NULL, 0);

    if ((flags & 0xF00) == DIALOG_MIRROR_TAIL)
        win->tail->oam.flipX = 1;

    sprite_turn_on(win->tail);
    if (win->frame.y + ((win->frame.height / 2) * 8) >= y)
    {
        win->tail->y = win->frame.y + 4;
        win->tail->oam.flipY = 1;
    }
    else
    {
        win->tail->y = (win->frame.y + ((win->frame.height - 1) * 8)) + 4;
        win->tail->oam.flipY = 0;
    }

    win->tail->x = (x <= win->frame.x + 16) ? (win->frame.x + 16)
                                            : ((x >= win->frame.x + ((win->frame.width - 2) * 8))
                                                   ? (win->frame.x + ((win->frame.width - 2) * 8))
                                                   : x);
}

/* ==========================================================================
 * Text and sliding
 * ========================================================================== */

#define DLG_KEYS_PREVIOUS (DPAD_LEFT | DPAD_UP)
#define DLG_KEYS_NEXT     (DPAD_RIGHT | DPAD_DOWN)

#define SE_DIALOG_CURSOR 0x4E
#define SE_DIALOG_CHOOSE 0x60

static inline void dialog_stop_sound(struct DialogWindow *win)
{
    if (win->soundOn != 0)
    {
        sound_stop_song(win->soundId);
        win->soundOn = 0;
    }
}

extern u8 *gDialogJumpTargetFlagNonzero;
extern u8 *gDialogJumpTargetFlagZero;

/* One frame of a text window: prints the next character (all of them up to the next stop once A is pressed),
 * with the typing sound, and runs the text codes. Returns DIALOG_BUSY while it runs, 0 once the text has
 * ended, and after a choice the chosen one (1 for the first) or DIALOG_CANCEL for B. */
u32 dialog_step(struct DialogWindow *win)
{
    struct KeyRecord *input = &gSys.keys[0];
    s32 c; /* the character or text code, then a code's byte argument */
    u32 code;

    while (1)
    {
        switch (win->state)
        {
        case DIALOG_PRINTING:
        case DIALOG_FAST:
            if (win->wait != 0)
            {
                if ((input->pressed & A_BUTTON) == 0)
                {
                    win->wait--;
                    return DIALOG_BUSY;
                }

                win->wait = 0;
                win->state = DIALOG_FAST;
            }

            c = text_print_char(&win->printer);
            if (c == 0)
            {
                sprite_turn_off(win->cursor);
                win->state = DIALOG_DONE;
                continue;
            }

            code = ((c & DLG_CODE_MASK) == DLG_CODE) ? (c & 0x1F) : DLG_CHAR;
            switch (code)
            {
            case DLG_CHAR:
                if (win->state == DIALOG_FAST)
                    continue;

                if (input->pressed & A_BUTTON)
                    win->state = DIALOG_FAST;

                if (win->soundOn == 0)
                {
                    play_sound(win->soundId, -1);
                    win->soundOn = 1;
                }

                win->wait = 1;
                return DIALOG_BUSY;

            case DLG_PAGE:
                sprite_turn_off(win->cursor);
                DRAW_DIALOG_FRAME(win);

                win->printer.x = 12;
                win->printer.y = 20;
                win->wait = 0;
                win->returnText = NULL;
                win->choiceCount = 0;
                win->choice = win->startChoice;
                win->printer.text++;

                win->state = DIALOG_PRINTING;
                return DIALOG_BUSY;

            case DLG_FAST:
                win->state = DIALOG_FAST;
                continue;

            case DLG_CHOICE:
                win->choicePos[win->choiceCount][0] = win->frame.x + win->printer.x + 11;
                win->choicePos[win->choiceCount][1] = win->frame.y + win->printer.y - 7;

                if (win->choiceCount == 0 && win->soundOn != 0)
                {
                    sound_stop_song(win->soundId);
                    win->soundOn = 0;
                }

                if (win->choiceCount == win->startChoice)
                {
                    sprite_set_anim(win->cursor, DIALOG_ANIM_HAND, -1, NULL, 0);
                    sprite_turn_on(win->cursor);
                    win->cursor->x = win->choicePos[win->choiceCount][0];
                    win->cursor->y = win->choicePos[win->choiceCount][1];
                }

                win->choiceCount++;
                continue;

            case DLG_END:
                dialog_stop_sound(win);
                if (win->returnText == NULL)
                {
                    sprite_turn_off(win->cursor);
                    win->state = DIALOG_DONE;
                    return DIALOG_BUSY;
                }

                win->printer.text = win->returnText;
                win->returnText = NULL;
                continue;

            case DLG_PLACE:
            {
                struct TextPrinter run;
                s32 y;
                s32 height;

                c = *win->printer.text;
                win->printer.text++;
                memcpy(&run, &win->printer, sizeof(run));
                height = TEXT_HEIGHT(text_measure_pages(run, 0));
                y = 0;

                switch (c)
                {
                case TEXT_PLACE_TOP:
                    y = 9;
                    break;
                case TEXT_PLACE_MIDDLE:
                    y = ((s16)((win->frame.height - 1) * 8) - height + 10) >> 1;
                    break;
                case TEXT_PLACE_BOTTOM:
                    y = (s16)(win->frame.height - 1) * 8 - height - 4;
                    break;
                }

                text_set_string(&win->printer, 0, y, win->printer.text);
                continue;
            }

            case DLG_WAIT:
                win->wait = *win->printer.text;
                win->printer.text++;
                dialog_stop_sound(win);
                continue;

            case DLG_BRANCH:
                c = *win->printer.text;

                win->printer.text++;
                win->returnText = win->printer.text;

                if (c != 0)
                    win->printer.text = gDialogJumpTargetFlagNonzero;
                else
                    win->printer.text = gDialogJumpTargetFlagZero;
                continue;

            case DLG_STOP:
                if (win->choiceCount != 0)
                {
                    win->state = DIALOG_CHOOSE;
                    win->printer.text++;
                    return DIALOG_BUSY;
                }

                dialog_stop_sound(win);
                if (*win->printer.text == 1)
                    sprite_set_anim(win->cursor, DIALOG_ANIM_OTHER_ARROW, -1, NULL, 0);
                else
                    sprite_set_anim(win->cursor, DIALOG_ANIM_ARROW, -1, NULL, 0);

                sprite_turn_on(win->cursor);

                /* in the bottom right corner */
                win->cursor->x = win->frame.x + (win->frame.width << 3) - 8;
                win->cursor->y = win->frame.y + (win->frame.height << 3) - 8;
                win->state = DIALOG_WAIT_KEY;
                win->printer.text++;
                return DIALOG_BUSY;

            default:
                sprite_turn_off(win->cursor);
                win->state = DIALOG_DONE;
                return DIALOG_BUSY;
            }
            break;

        case DIALOG_WAIT_KEY:
            if (input->pressed & A_BUTTON)
            {
                sprite_turn_off(win->cursor);
                win->state = DIALOG_PRINTING;
                continue;
            }

            return DIALOG_BUSY;

        case DIALOG_CHOOSE:
            if (input->pressed & DLG_KEYS_PREVIOUS)
            {
                if (--win->choice < 0)
                    win->choice = win->choiceCount - 1;
                play_sound(SE_DIALOG_CURSOR, -1);
            }
            else if (input->pressed & DLG_KEYS_NEXT)
            {
                if (++win->choice >= win->choiceCount)
                    win->choice = 0;
                play_sound(SE_DIALOG_CURSOR, -1);
            }

            win->cursor->x = win->choicePos[win->choice][0];
            win->cursor->y = win->choicePos[win->choice][1];

            if (input->pressed & A_BUTTON)
            {
                play_sound(SE_DIALOG_CHOOSE, -1);
                sprite_turn_off(win->cursor);
                win->state = DIALOG_PRINTING;
                return win->choice + 1;
            }

            if (input->pressed & B_BUTTON)
            {
                play_sound(SE_DIALOG_CHOOSE, -1);
                sprite_turn_off(win->cursor);
                win->state = DIALOG_PRINTING;
                return DIALOG_CANCEL;
            }

            return DIALOG_BUSY;

        case DIALOG_DONE:
        default:
            return 0;
        }
    }
}

/* One frame of a slide. Returns 1 once it is over. */
bool dialog_slide_step(struct DialogWindow *win)
{
    if (win->slideTime > win->slideLength)
        return true;

    *win->hofs = -smoothstep_lerp(win->frame.x, win->slideX, win->slideLength, win->slideTime);
    *win->vofs = -smoothstep_lerp(win->frame.y, win->slideY, win->slideLength, win->slideTime);
    win->slideTime += 1;

    return false;
}

/* Starts sliding the window to (x, y), kept inside the screen; hides the cursor and the tail. */
void dialog_slide_to(struct DialogWindow *win, s32 x, s32 y, s32 frames)
{
    s32 width;
    s32 height;

    win->slideTime = 0;
    win->slideLength = frames;
    if (x < WIN_MARGIN)
        x = WIN_MARGIN;
    if (y < WIN_MARGIN)
        y = WIN_MARGIN;

    width = win->frame.width << 3;
    if (x + width > WIN_MAX_RIGHT)
        x = WIN_MAX_RIGHT - width;

    height = win->frame.height << 3;
    if (y + height > WIN_MAX_BOTTOM)
        y = WIN_MAX_BOTTOM - height;

    win->slideX = x;
    win->slideY = y;
    sprite_turn_off(win->cursor);
    sprite_turn_off(win->tail);
}

static inline void dialog_upload(struct DialogWindow *win)
{
    dma_cancel_request((u32)win->charBase);
    dma_copy_or_queue(win->frame.tiles, win->charBase, DIALOG_TILES_SIZE, 32, DMA_NEXT_VBLANK);
}

/* One frame of a text window (dialog_step), then its tiles go to VRAM. */
s32 dialog_update(struct DialogWindow *win)
{
    u32 status;

    status = dialog_step(win);
    dialog_upload(win);
    return status;
}

/* ==========================================================================
 * Clearing and closing
 * ========================================================================== */

/* Empties the window and hides the cursor and the tail. */
void dialog_clear(struct DialogWindow *win)
{
    CpuFastFill(0, win->frame.tiles, DIALOG_TILES_SIZE);
    sprite_turn_off(win->cursor);
    sprite_turn_off(win->tail);
}

/* Empties the window, with flush nonzero in VRAM too. */
void dialog_close(struct DialogWindow *win, u8 flush)
{
    dialog_clear(win);
    if (flush != 0)
        dialog_upload(win);
}

/* The window's tiles go to VRAM, in place of a copy that is still pending. */
void dialog_upload_tiles(struct DialogWindow *win)
{
    dma_cancel_request((u32)win->charBase);
    dma_copy_or_queue(win->frame.tiles, win->charBase, DIALOG_TILES_SIZE, 32, DMA_NEXT_VBLANK);
}

/* ==========================================================================
 * Its size, and the end
 * ========================================================================== */

/* The height of the window for a text, in tiles: its lines and the frame. */
s32 dialog_text_height(struct DialogWindow *win, u8 *text)
{
    s32 height;
    s32 lines = text[1];

    if (lines == 2 || lines == 4 || lines == 5 || ++lines > 12) /* makes no difference */
        height = text[1] + 2;
    else
        height = text[1] + 2;

    if (height > 3)
    {
        if (height > 12)
            height = 12;
    }
    else
    {
        height = 3;
    }

    return height;
}

/* The width of the window for a text, in tiles. */
s32 dialog_text_width(struct DialogWindow *win, u8 *text)
{
    return text_width(text);
}

/* Frees the window's sprites and buffers. */
void dialog_destroy(struct DialogWindow *win, u32 flags)
{
    *win->hofs = 0;
    *win->vofs = 0;
    sprite_delete(win->cursor);
    sprite_delete(win->tail);

    if (win->codeBlock != NULL)
        heap_free(win->codeBlock);
    if (win->printerBlock != NULL)
        heap_free(win->printerBlock);
    if (win->tilesBlock != NULL)
        heap_free(win->tilesBlock);
    if (win->frame.frameTiles != NULL)
        heap_free(win->frame.frameTiles);

    text_insert_free();
    if ((flags & 1) != 0)
        heap_delete(win);
}
