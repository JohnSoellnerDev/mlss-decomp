/* agbcc: -fno-builtin */
/* The text window and the tile canvas of the minigames, and two games: "Border Jump" at the border to the Beanbean
   Kingdom, and "Chuckola Bounce" in Winkle Colosseum. */

#include <string.h>
#include "global.h"
#include "struct/vec.h"
#include "struct/text_printer.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/vtable.h"
#include "struct/lang_text.h"
#include "struct/mini_obj.h"
#include "struct/dialog_window.h"
#include "struct/obj_list.h"
#include "gfx/sprite_parts.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "struct/stack_arg.h"
#include "struct/rope_jump.h"
#include "math/vec3_lerp.h"
#include "scene/scene_setup.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "scene/sprite_nodes.h"
#include "actor/tween_groups.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/task.h"

#define TEXT_GAME_OVER 0x11C1BC /* said in both games */

/* The colors of the canvas the rope is drawn on */
#define ROPE_COLOR_SHADOW 1
#define ROPE_COLOR_DARK 2
#define ROPE_COLOR_LIGHT 3

/* What text_print_char returns for a text code: DLG_CODE | code, with the code in the lower five bits */
#define DLG_CODE_MASK 0xFFE0
#define DLG_CODE 0xFF00
#define DLG_CHAR 0 /* no code: a character was printed */
#define DLG_PAGE 1 /* clear the window and start again at the top */
#define DLG_FAST 3 /* print the rest up to the next stop at once */
#define DLG_CHOICE 4 /* a choice starts here */
#define DLG_END 10
#define DLG_ALIGN 11 /* + byte: the line is left-aligned (0), centred (1) or right-aligned (2) */
#define DLG_WAIT 12 /* + byte: frames to wait */
#define DLG_BRANCH 13 /* + byte: goes to one of two texts (by whether the byte is 0), then back */
#define DLG_STOP 17 /* + byte: wait for A (byte 1: another arrow), or let the player choose */

extern const u8 gHeapTagTileCanvasTiles[];
extern const u8 gHeapTagTileCanvasSpans[];
extern const u8 gHeapTagTileCanvasCode[];
extern const u32 gDialogEmptyTile[];
extern u8 fill_rect_4bpp_clip[];

#define CANVAS_SIZE (16 * 16 * 0x20)
#define CANVAS_EMPTY_TILE 0x100

#define ALIGN_UP(address, n) (((u32)(address) + (n) - 1) & ~((n) - 1))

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
    case 1:                                                                                             \
        REG_BUF_BG1CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(1); \
        (obj)->hofs = (scrollType *)&REG_BUF_BG1HOFS;                                                   \
        (obj)->vofs = (scrollType *)&REG_BUF_BG1VOFS;                                                   \
        break;                                                                                          \
    case 2:                                                                                             \
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(2); \
        (obj)->hofs = (scrollType *)&REG_BUF_BG2HOFS;                                                   \
        (obj)->vofs = (scrollType *)&REG_BUF_BG2VOFS;                                                   \
        break;                                                                                          \
    case 3:                                                                                             \
        REG_BUF_BG3CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(3); \
        (obj)->hofs = (scrollType *)&REG_BUF_BG3HOFS;                                                   \
        (obj)->vofs = (scrollType *)&REG_BUF_BG3VOFS;                                                   \
        break;                                                                                          \
    }

/* Makes a canvas of 16x16 tiles on a BG layer, with a palette that goes from black to white. Its tiles are
   in the heap `heap`; with hasSpans it can fill polygons. */
struct TileCanvas *tile_canvas_init(struct TileCanvas *canvas, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 heap, ByteArg hasSpans)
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
        canvas->spansBlock = heap_alloc_block(0, 0x400 + 3, gHeapTagTileCanvasSpans);
        canvas->spans = (u32 *)ALIGN_UP(canvas->spansBlock, 4);
    }
    charBlock = CLAMP_U16(charBlock, 3);
    screenBlock = CLAMP_U16(screenBlock, 31);
    palette = CLAMP_U16(palette, 15);
    canvas->charBase = (u8 *)VRAM + charBlock * 0x4000;
    canvas->mapBase = (u16 *)(VRAM + screenBlock * 0x800);
    canvas->palette = BG_PALETTE(palette);
    map = canvas->mapBase;
    for (i = 0; i < 32 * 32; i++)
        map[i] = (palette << 12) | CANVAS_EMPTY_TILE;
    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            map[i * 32 + j] = (i * 16 + j) | (palette << 12);
    }
    tile_canvas_ramp_palette(canvas, 31, 31, 31);
    CpuFastCopy(gDialogEmptyTile, canvas->charBase + CANVAS_SIZE, 0x20);
    CpuFastCopy(canvas->tiles, canvas->charBase, CANVAS_SIZE);
    canvas->scrollX = -56;
    canvas->scrollY = -16;
    SET_UP_LAYER(canvas, layer, screenBlock, charBlock, vu16);
    size = (u32)frame_9slice_tiles - (u32)fill_rect_4bpp_clip;
    canvas->codeBlock = heap_alloc_block(0, size + 3, gHeapTagTileCanvasCode);
    code = (u8 *)ALIGN_UP(canvas->codeBlock, 4);
    CpuCopy32(fill_rect_4bpp_clip, code, size);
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
    win->frame.frameTiles = heap_alloc_block(1, 0x120, gHeapTagDialogFrame);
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
    win->charBase = (u8 *)VRAM + charBlock * 0x4000;
    win->mapBase = (u16 *)(VRAM + screenBlock * 0x800);
    win->palette = BG_PALETTE(palette);
    src = gTextPalettes;
    if (gSys.gbPlayer)
        src += 0x20; /* the brighter one */
    CpuFastCopy(src, win->palette, 0x20);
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
        map[i] = (palette << 12) | DIALOG_EMPTY_TILE;
    for (i = 0; i < 12; i++)
    {
        for (j = 0; j < 32; j++)
            map[i * 32 + j] = (i * 32 + j) | (palette << 12);
    }
    CpuFastCopy(win->frame.tiles, win->charBase, DIALOG_TILES_SIZE);
    CpuFastCopy(gDialogEmptyTile, win->charBase + DIALOG_TILES_SIZE, 0x20);
    SET_UP_LAYER(win, layer, screenBlock, charBlock, s16);
    size = (u32)umull_high - (u32)iwram_overlay;
    win->printerBlock = heap_alloc_block(0, size, gHeapTagDialogPrinter);
    zero = 0;
    cpu_fast_set(&zero, win->printerBlock, CPU_SET_SRC_FIXED | (size / 4 & 0x1FFFFF));
    text_printer_init(win->printerBlock, gFonts);
    text_set_control_handler(text_insert_command);
    codeSize = (u32)gCartTilesPack - (u32)frame_9slice_tiles;
    win->codeBlock = heap_alloc_block(0, codeSize + 3, gHeapTagDialogTiles);
    if (win->codeBlock == NULL)
        return win;
    code = (u8 *)ALIGN_UP(win->codeBlock, 4);
    CpuCopy32(frame_9slice_tiles, code, codeSize);
    win->code = code;
    LOAD_SPRITE(2, SPRITE_DIALOG);
    obj_palettes_load(2, 0x8001, 0, 0, 0, (u16 *)&slot, -1);
    prio = layer & 3;
    win->cursor = sprite_new(2, SPRITE_DIALOG, 0, -1, -1, -1, -1);
    win->cursor->priority.bits.prio0 = prio;
    win->cursor->depth = 0xFFFF;
    win->tail = sprite_new(2, SPRITE_DIALOG, 0, -1, -1, -1, -1);
    win->tail->priority.bits.prio0 = prio;
    win->tail->depth = 0xFFFF;
    return win;
}

/* Makes the nine tiles of a window's frame from three: gfx[0] is the middle (tile 8), gfx[1] a side (tile 0) and
   gfx[2] a corner (tile 4). The other sides and corners are these two mirrored and turned. */
void dialog_build_frame_tiles(struct DialogWindow *win, u32 (*gfx)[8])
{
    u32(*dst)[8];
    s32 i;
    s32 j;

    CpuFill32(0, win->frame.frameTiles, 0x120);
    CpuFastCopy(gfx[1], win->frame.frameTiles, 0x20);
    CpuFastCopy(gfx[2], win->frame.frameTiles[4], 0x20);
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
    CpuFastCopy(gfx[0], dst[8], 0x20);
}

/* dialog_text_width and dialog_text_height, inline: the size of the window for a text, in tiles. */
static inline s32 text_width(struct DialogWindow *win, u8 *text)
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

static inline s32 text_height(struct DialogWindow *win, u8 *text)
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

/* Calls the RAM copy of frame_9slice_tiles_routine: empties the window and draws its frame. */
#define DRAW_DIALOG_FRAME(win)                                                                           \
    ((void (*)(struct DialogFrame *))((win)->code + (frame_9slice_tiles_routine - frame_9slice_tiles)))( \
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
#define TAIL_HEIGHT 12
#define WIN_MAX_RIGHT (240 - WIN_MARGIN)
#define WIN_MAX_BOTTOM (160 - WIN_MARGIN)

/* Opens a window without a frame for a text, at (x, y) but inside the screen. A text starts with its width and its
   height in tiles. */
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
    win->frame.width = text_width(win, text);
    win->frame.height = text_height(win, text);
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

/* Opens a window for what somebody at (x, y) says: above them or, if there is no room, below, with the tail pointing
   at them. */
void dialog_say(struct DialogWindow *win, u8 *text, s32 x, s32 y, u32 flags)
{
    s32 widthPx;
    s32 heightPx;
    s32 boxX;
    s32 boxY;

    widthPx = text_width(win, text) << 3;
    heightPx = text_height(win, text) << 3;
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
    if ((boxX + widthPx) > WIN_MAX_RIGHT)
        boxX = WIN_MAX_RIGHT - widthPx;
    if ((boxY + heightPx) > WIN_MAX_BOTTOM)
        boxY = WIN_MAX_BOTTOM - heightPx;
    if ((boxX + 16) > x)
        boxX = x - 16;
    else if (((boxX + widthPx) - 16) < x)
        boxX = (x - widthPx) + 16;
    if (((boxY - TAIL_HEIGHT) < y) && (((boxY + heightPx) + TAIL_HEIGHT) > y))
    {
        if ((y - boxY) < (heightPx / 2))
        {
            boxY = y + TAIL_HEIGHT;
            if ((boxY + heightPx) > WIN_MAX_BOTTOM)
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
        win->tail->oam.flip.x = 1;
    sprite_turn_on(win->tail);
    if ((win->frame.y + ((win->frame.height / 2) * 8)) >= y)
    {
        win->tail->y = win->frame.y + 4;
        win->tail->oam.flip.y = 1;
    }
    else
    {
        win->tail->y = (win->frame.y + ((win->frame.height - 1) * 8)) + 4;
        win->tail->oam.flip.y = 0;
    }
    win->tail->x = (x <= (win->frame.x + 16)) ? (win->frame.x + 16)
                                              : ((x >= (win->frame.x + ((win->frame.width - 2) * 8)))
                                                     ? (win->frame.x + ((win->frame.width - 2) * 8))
                                                     : x);
}

#define DLG_KEYS_PREVIOUS (DPAD_LEFT | DPAD_UP)
#define DLG_KEYS_NEXT (DPAD_RIGHT | DPAD_DOWN)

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

/* One frame of a text window: prints the next character (all of them up to the next stop once A is pressed), with the
   typing sound, and runs the text codes. Returns DIALOG_BUSY while it runs, 0 once the text has ended, and after a
   choice the chosen one (1 for the first) or DIALOG_CANCEL for B. */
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
                {
                    continue;
                }
                if (input->pressed & A_BUTTON)
                {
                    win->state = DIALOG_FAST;
                }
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
            case DLG_ALIGN:
            {
                struct TextPrinter run;
                s32 x;
                s32 width;

                c = *win->printer.text;
                win->printer.text++;
                memcpy(&run, &win->printer, sizeof(run));
                width = text_measure_pages(run, 0) & 0xFFFF;
                x = 0;
                switch (c)
                {
                case 0:
                    x = 9;
                    break;
                case 1:
                    x = ((s16)((win->frame.height - 1) * 8) - width + 10) >> 1;
                    break;
                case 2:
                    x = (s16)(win->frame.height - 1) * 8 - width - 4;
                    break;
                }
                text_set_string(&win->printer, 0, x, win->printer.text);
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
                {
                    win->printer.text = gDialogJumpTargetFlagNonzero;
                }
                else
                {
                    win->printer.text = gDialogJumpTargetFlagZero;
                }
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
                {
                    sprite_set_anim(win->cursor, DIALOG_ANIM_OTHER_ARROW, -1, NULL, 0);
                }
                else
                {
                    sprite_set_anim(win->cursor, DIALOG_ANIM_ARROW, -1, NULL, 0);
                }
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
                {
                    win->choice = win->choiceCount - 1;
                }
                play_sound(SE_DIALOG_CURSOR, -1);
            }
            else if (input->pressed & DLG_KEYS_NEXT)
            {
                if (++win->choice >= win->choiceCount)
                {
                    win->choice = 0;
                }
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

extern u8 span_fill_rows[];
extern u8 span_extents_line[];
extern u8 span_clear_rows[];
extern u8 dot2x2_4bpp_clip[];
extern u8 pixel_4bpp_clip[];
extern u8 dot3x3_4bpp_clip[];
extern u8 line_3px_4bpp[];
extern u8 line_1px_4bpp[];
struct MiniObj;
extern const struct TaskClass gClassBorderJump[];
struct Timer;
struct Scroller;
extern const struct MiniObjClass gClassBorderFlagpole[];
extern const u8 gHeapTagBorderFlag[];
extern const u8 gHeapTagBorderPole[];
extern const u8 gHeapTagBorderFireworks[];
extern const u8 gHeapTagBorderScore[];
extern const u8 gBorderFlagPlaceScript[];
extern const u8 gBorderPolePlaceScript[];
extern const u8 gBorderFireworksHideScript[];
extern const u8 gBorderScoreHideScript[];

extern const u8 gBorderBroRecords[];
extern const u8 gBorderTurnerRecords[];

/* The first animation of each way to face */
#define BORDER_DIRECTION_ANIMS (gBorderBroRecords + 4)

/* The animations of the turners' states, for the first way to face */
#define BORDER_TURNER_ANIMS (gBorderTurnerRecords + 1)

/* One frame of a slide. Returns 1 once it is over. */
u8 dialog_slide_step(struct DialogWindow *win)
{
    if (win->slideTime > win->slideLength)
        return 1;
    *win->hofs = -smoothstep_lerp(win->frame.x, win->slideX, win->slideLength, win->slideTime);
    *win->vofs = -smoothstep_lerp(win->frame.y, win->slideY, win->slideLength, win->slideTime);
    win->slideTime += 1;
    return 0;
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
    dma_copy_or_queue(win->frame.tiles, win->charBase, DIALOG_TILES_SIZE, 0x20, 0);
}

/* One frame of a text window (dialog_step), then its tiles go to VRAM. */
s32 dialog_update(struct DialogWindow *win)
{
    u32 status;

    status = dialog_step(win);
    dialog_upload(win);
    return status;
}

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
    dma_copy_or_queue(win->frame.tiles, win->charBase, DIALOG_TILES_SIZE, 0x20, 0);
}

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
    return text_width(win, text);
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

/* A drawing routine in the canvas' RAM copy of the code */
#define CANVAS_ROUTINE(type, canvas, routine) \
    ((type)((canvas)->code + ((u8 *)(routine) - fill_rect_4bpp_clip)))

/* Fills the polygon whose edges have been added, when the canvas has a row buffer. */
void tile_canvas_fill_spans(struct TileCanvas *canvas, u16 color)
{
    if (canvas->hasSpans)
        CANVAS_ROUTINE(void (*)(u32 *, u32 *, u32), canvas, span_fill_rows)(canvas->tiles, canvas->spans,
                                                                            color);
}

/* Adds the edges of a triangle to the rows to fill. corners has four entries, the last is the first again. */
void tile_canvas_add_triangle(struct TileCanvas *canvas, const struct Vec2 *corners)
{
    if (canvas->hasSpans)
    {
        CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *), canvas, span_extents_line)(canvas->spans,
                                                                                        &corners[0]);
        CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *), canvas, span_extents_line)(canvas->spans,
                                                                                        &corners[1]);
        CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *), canvas, span_extents_line)(canvas->spans,
                                                                                        &corners[2]);
    }
}

/* Empties the rows to fill: each starts at 10000 and ends at -10000. */
void tile_canvas_clear_spans(struct TileCanvas *canvas)
{
    if (canvas->hasSpans)
        CANVAS_ROUTINE(void (*)(u32 *, u32, s32), canvas, span_clear_rows)(canvas->spans, 10000, -10000);
}

/* Sets a color of the canvas' palette. */
void tile_canvas_set_color(struct TileCanvas *canvas, u32 index, u16 red, u16 green, u16 blue)
{
    canvas->palette[index] = red | (green << 5) | (blue << 10);
}

/* Fills the canvas' palette with 16 steps from black to the given color. */
void tile_canvas_ramp_palette(struct TileCanvas *canvas, u16 red, u16 green, u16 blue)
{
    u16 colors[16];
    s32 i;

    for (i = 0; i < 16; i++)
    {
        colors[i] =
            lerp_step(0, red, 16, i) | (lerp_step(0, green, 16, i) << 5) | (lerp_step(0, blue, 16, i) << 10);
    }
    CpuFastCopy(colors, canvas->palette, 0x20);
}

/* Draws a line of one pixel between two points. */
void tile_canvas_draw_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *, u32), canvas, line_1px_4bpp)(canvas->tiles, line,
                                                                                     color);
}

/* Draws a line of three pixels between two points. */
void tile_canvas_draw_thick_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *, u32), canvas, line_3px_4bpp)(canvas->tiles, line,
                                                                                     color);
}

/* Draws a dot of 2x2 pixels. */
void tile_canvas_draw_dot2(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot2x2_4bpp_clip)(canvas->tiles, x, y, color);
}

void tile_canvas_draw_pixel(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, pixel_4bpp_clip)(canvas->tiles, x, y, color);
}

/* Draws a dot of 3x3 pixels. */
void tile_canvas_draw_dot3(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot3x3_4bpp_clip)(canvas->tiles, x, y, color);
}

/* Fills a rectangle. */
void tile_canvas_fill_rect(struct TileCanvas *canvas, const s32 *rect, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, const s32 *, u32), canvas, fill_rect_4bpp_clip_routine)(canvas->tiles,
                                                                                           rect, color);
}

void tile_canvas_clear(struct TileCanvas *canvas)
{
    CpuFastFill(0, canvas->tiles, CANVAS_SIZE);
}

/* The canvas' tiles go to VRAM, and its scroll position to the layer. */
void tile_canvas_upload(struct TileCanvas *canvas)
{
    dma_copy_or_queue(canvas->tiles, canvas->charBase, CANVAS_SIZE, 0x20, 0);
    *canvas->hofs = canvas->scrollX;
    *canvas->vofs = canvas->scrollY;
}

void tile_canvas_scroll(struct TileCanvas *canvas, s32 scrollX, s32 scrollY)
{
    canvas->scrollX = scrollX;
    canvas->scrollY = scrollY;
}

void tile_canvas_destroy(struct TileCanvas *canvas, u32 flag)
{
    heap_free(canvas->codeBlock);
    if (canvas->spansBlock != NULL)
        heap_free(canvas->spansBlock);
    heap_free(canvas->tilesBlock);
    if ((flag & 1) != 0)
        heap_delete(canvas);
}

/* Shows a brother (he flickers after a hit), behind the rope or in front of it, by the height of its middle. */
void border_bro_draw(struct BorderBro *bro, s32 ropeY)
{
    if (bro->hitTime != 0)
    {
        if ((bro->hitTime >> 1) & 1)
            mini_obj_hide(&bro->base);
        else
            mini_obj_show(&bro->base);
    }
    else
    {
        mini_obj_show(&bro->base);
    }
    mini_obj_update_frame(&bro->base);
    if (ropeY < bro->base.jumpY - 0x800)
        bro->base.sprite->priority.bits.prio0 = bro->base.sprite->priority.bits.prio1 =
            bro->base.sprite->priority.bits.prio2 = bro->base.sprite->priority.bits.prio3 = 3;
    else
        bro->base.sprite->priority.bits.prio0 = bro->base.sprite->priority.bits.prio1 =
            bro->base.sprite->priority.bits.prio2 = bro->base.sprite->priority.bits.prio3 = 2;
}

/* Shows a turner: the animation for what he does and where he faces, behind the rope or in front of it. */
void border_turner_draw(struct MiniObj *turner)
{
    struct Sprite *sprite;
    const u8 *directionAnims;

    if (turner->anim != turner->prevAnim || turner->frame != turner->prevFrame)
    {
        switch (turner->anim)
        {
        case BORDER_TURNER_STAND:
        case BORDER_TURNER_WALK:
        case BORDER_TURNER_TALK:
        case BORDER_TURNER_SWING:
            sprite = turner->sprite;
            directionAnims = BORDER_DIRECTION_ANIMS;
            sprite_set_anim(sprite, directionAnims[turner->frame] + BORDER_TURNER_ANIMS[turner->anim], 0,
                            NULL, 0);
            if (turner->anim == BORDER_TURNER_STAND)
                turner->sprite->flags.bits.hold = 1;
            break;
        }
    }
    if (turner->pos.z < 0x8800)
        turner->sprite->priority.bits.prio0 = 3;
    else
        turner->sprite->priority.bits.prio0 = 2;
    mini_obj_update_shadow(turner);
}

/* Makes the flagpole with its flag, the fireworks and the score. */
struct BorderFlagpole *border_flagpole_init(struct BorderFlagpole *flagpole, struct MiniObjList *list)
{
    flagpole->vtable = gClassBorderFlagpole;
    flagpole->flag =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderFlag, 0), BORDER_OBJ_FLAG);
    mini_obj_list_append(list, flagpole->flag);
    flagpole->pole =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderPole, 0), BORDER_OBJ_POLE);
    mini_obj_list_append(list, flagpole->pole);
    flagpole->fireworks =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderFireworks, 0), BORDER_OBJ_FIREWORKS);
    mini_obj_list_append(list, flagpole->fireworks);
    flagpole->score =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderScore, 0), BORDER_OBJ_SCORE);
    mini_obj_list_append(list, flagpole->score);
    mini_obj_create_sprite(flagpole->flag, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FLAG, 3);
    mini_obj_create_sprite(flagpole->pole, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_POLE, 3);
    mini_obj_create_sprite(flagpole->fireworks, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FIREWORKS, 1);
    mini_obj_create_sprite(flagpole->score, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FIREWORKS, 1);
    mini_obj_run_new_script(flagpole->flag, gBorderFlagPlaceScript);
    mini_obj_run_new_script(flagpole->pole, gBorderPolePlaceScript);
    mini_obj_run_new_script(flagpole->fireworks, gBorderFireworksHideScript);
    mini_obj_run_new_script(flagpole->score, gBorderScoreHideScript);
    return flagpole;
}

extern const struct TaskClass gClassBorderDrawTask[];
extern const struct MiniObjClass gClassBorderTurner[];
extern const struct MiniObjClass gClassBorderBro[];
extern const u8 gHeapTagBorderFade[];
extern const u8 gHeapTagRopeCode[];

/* A routine in the rope's RAM copy of the code */
#define ROPE_ROUTINE(type, rope, routine) ((type)((rope)->code + ((u8 *)(routine) - (u8 *)path_step_main)))

/* border_turner_init, inline */
static inline struct MiniObj *turner_init(struct MiniObj *turner, const void *script)
{
    mini_obj_init(turner, BORDER_OBJ_TURNER);
    turner->vtable = gClassBorderTurner;
    mini_obj_create_sprite(turner, 4, SPRITE_BORDER_BRO, 0, 0, 3);
    mini_obj_create_shadow(turner, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(turner, script);
    border_turner_draw(turner);
    return turner;
}

/* border_bro_init, inline */
static inline struct BorderBro *bro_init(struct BorderBro *bro, u32 sprite, const void *script)
{
    mini_obj_init(&bro->base, BORDER_OBJ_BRO);
    bro->base.vtable = gClassBorderBro;
    border_bro_reset(bro);
    mini_obj_create_sprite(&bro->base, 0, sprite, 1, 0, 2);
    mini_obj_create_shadow(&bro->base, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(&bro->base, script);
    mini_obj_set_records(&bro->base, gBorderBroRecords);
    border_bro_draw(bro, 0);
    return bro;
}

/* rope_init, inline */
static inline struct Rope *rope_make(struct Rope *rope, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *block;
    u8 *code;
    s32 i;

    block = heap_alloc_block(0, size + 3, gHeapTagRopeCode);
    rope->codeBlock = block;
    code = (u8 *)ALIGN_UP(block, 4);
    CpuCopy32(path_step_main, code, size);
    rope->code = code;
    for (i = 0; i < ROPE_POINTS; i++)
    {
        triple_set(&rope->points[i], 0, 0, 0);
        triple_set(&rope->velocities[i], 0, 0, 0);
        triple_set(&rope->prevPoints[i], 0, 0, 0);
    }
    rope->gravity = gravity;
    rope->damping = damping;
    rope->segmentLength = segmentLength;
    return rope;
}

/* border_draw_task_init, inline */
static inline struct MiniDrawTask *draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassBorderDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}

static inline s32 clamp_level(s32 level)
{
    if (level > 1)
    {
        if (level > BORDER_JUMP_LEVELS)
            level = BORDER_JUMP_LEVELS;
    }
    else
    {
        level = 1;
    }
    return level;
}

static inline void rope_delete(struct Rope *rope)
{
    heap_free(rope->codeBlock);
    heap_delete(rope);
}

#define ADD_OBJ(game, obj)                       \
    {                                            \
        struct MiniObjList *list = (game)->objs; \
                                                 \
        mini_obj_list_append(list, obj);         \
    }

/* Puts an end of the rope into the hands of a turner. */
#define PUT_ROPE_END(game, point, turner)          \
    {                                              \
        s32 x = (turner)->pos.x;                   \
        s32 y = (turner)->pos.y + (turner)->jumpY; \
        s32 z = (turner)->pos.z;                   \
        struct Rope *rope = (game)->rope;          \
                                                   \
        y -= ROPE_HAND_HEIGHT;                     \
        rope->points[point].x = x;                 \
        rope->points[point].y = y;                 \
        rope->points[point].z = z;                 \
    }

extern const u8 gBorderTiles[];
extern const u8 gBorderMap[];
extern const u8 gBorderPalettesBright[];
extern const u8 gBorderPalettes[];
extern const u8 gHeapTagBorderObjs[];
extern const u8 gHeapTagBorderWindow[];
extern const u8 gHeapTagBorderCanvas[];
extern const u8 gHeapTagBorderDrawTask[];
extern const u8 gHeapTagBorderBanner[];
extern const u8 gHeapTagBorderScroller[];
extern const u8 gHeapTagBorderFlagpole[];
extern const u8 gHeapTagBorderMissMarks[];
extern const u8 gHeapTagBorderTurner0[];
extern const u8 gHeapTagBorderTurner1[];
extern const u8 gHeapTagBorderMario[];
extern const u8 gHeapTagBorderLuigi[];
extern const u8 gHeapTagRope[];
extern const u8 gBorderTurner0PlaceLeftScript[];
extern const u8 gBorderTurner1PlaceLeftScript[];
extern const u8 gBorderMarioPlaceRightScript[];
extern const u8 gBorderLuigiPlaceRightScript[];
extern const u8 gBorderMarioEnterRightScript[];
extern const u8 gBorderLuigiEnterRightScript[];
extern const u8 gBorderTurner0PlaceRightScript[];
extern const u8 gBorderTurner1PlaceRightScript[];
extern const u8 gBorderMarioPlaceLeftScript[];
extern const u8 gBorderLuigiPlaceLeftScript[];
extern const u8 gBorderMarioEnterLeftScript[];
extern const u8 gBorderLuigiEnterLeftScript[];

/* Makes the game. The first time the brothers stand at the right of the turners, once they have passed at the left. */
struct BorderJump *border_jump_init(struct BorderJump *game, u8 prio, const u8 *tag)
{
    s32 i;
    s32 *coords;
    struct Rope *rope;
    s32 x1;
    s32 z1;
    u16 slots;
    struct MiniDrawTask *drawTask;
    s32 x0;
    s32 z0;
    s32 level;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassBorderJump;
    timer_init_default(&game->wait);
    timer_set(&game->wait, 0x20);
    fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagBorderFade, 0), 8, gHeapTagBorderFade,
                     FADE_FROM_BLACK, 0x20);
    game->phase = BORDER_JUMP_START;
    game->step = 0;
    write_var(VAR_BORDER_JUMP_LEVEL, 0);
    game_var_write(GAME_VAR_BORDER_JUMP_SCORE, 0);
    game->openLevels = read_var(VAR_BORDER_JUMP_OPEN_LEVELS);
    game->openLevels = level = clamp_level(game->openLevels);
    game->level = level;
    game->score = 0;
    game->flags = 0;
    if (!game_flag_get(FLAG_BORDER_JUMP_CLEARED))
        game->flags |= BORDER_JUMP_NOT_PASSED;
    if (!game_flag_get(FLAG_BORDER_JUMP_VISITED))
    {
        game_flag_set(FLAG_BORDER_JUMP_VISITED, 1);
        game->flags |= BORDER_JUMP_GREETING | BORDER_JUMP_OFFER_PRACTICE;
    }
    game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS;
    script_gates_open_all();
    vram_load_packed(gBorderTiles, (void *)VRAM);
    vram_load_packed(gBorderMap, (void *)(VRAM + 0x7000));
    if (gSys.gbPlayer == 1)
        vram_load_packed(gBorderPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gBorderPalettes, BG_PALETTE(0));
    game->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagBorderObjs, 0));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagBorderWindow, 0), 1, 2, 0x17, 0xD);
    dialog_set_sound(game->window, SE_BORDER_TALK);
    game->canvas = tile_canvas_init(heap_new(sizeof(struct TileCanvas), 0, gHeapTagBorderCanvas, 0), 2, 3,
                                    0x1D, 0xE, 0, (u8)0);
    tile_canvas_set_color(game->canvas, ROPE_COLOR_SHADOW, 4, 4, 4);
    tile_canvas_set_color(game->canvas, ROPE_COLOR_DARK, 16, 6, 0);
    tile_canvas_set_color(game->canvas, ROPE_COLOR_LIGHT, 31, 26, 0);
    tile_canvas_set_color(game->canvas, 4, 0, 0, 31);
    drawTask = draw_task_init(heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagBorderDrawTask, 0), 8,
                              gHeapTagBorderDrawTask);
    game->drawTask = drawTask;
    drawTask->task.parent = &game->task;
    game->banner = banner_init(heap_new(sizeof(struct Banner), 0, gHeapTagBorderBanner, 0));
    game->view = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagBorderScroller, 0), 8);
    scroller_set_pos(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
    scroller_step(game->view);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(14);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    LOAD_SPRITE(0, SPRITE_MINI_MARIO);
    obj_palettes_load(0, SPRITE_MINI_MARIO, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI);
    obj_palettes_load(0, SPRITE_MINI_LUIGI, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_YES);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_YES);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_NOD);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_NOD);
    LOAD_SPRITE(0, SPRITE_MINI_SHADOW);
    obj_palettes_load(0, SPRITE_MINI_SHADOW, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(4, SPRITE_BORDER_JUMP);
    obj_palettes_load(4, SPRITE_BORDER_JUMP, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(4, SPRITE_BORDER_BRO);
    obj_palettes_load(4, SPRITE_BORDER_BRO, 0, 0, 0, &slots, -1);
    game->flagpole = border_flagpole_init(
        heap_new(sizeof(struct BorderFlagpole), 0, gHeapTagBorderFlagpole, 0), game->objs);
    game->missMarks = miss_marks_init(heap_new(sizeof(struct MissMarks), 0, gHeapTagBorderMissMarks, 0));
    if (game->flags & BORDER_JUMP_NOT_PASSED)
    {
        ADD_OBJ(game,
                game->turners[0] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner0, 0),
                                               gBorderTurner0PlaceLeftScript));
        ADD_OBJ(game,
                game->turners[1] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner1, 0),
                                               gBorderTurner1PlaceLeftScript));
        ADD_OBJ(game,
                &(game->bros[0] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderMario, 0),
                                           SPRITE_MINI_MARIO, gBorderMarioPlaceRightScript))
                     ->base);
        ADD_OBJ(game,
                &(game->bros[1] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderLuigi, 0),
                                           SPRITE_MINI_LUIGI, gBorderLuigiPlaceRightScript))
                     ->base);
        border_jump_start_bros(game, gBorderMarioEnterRightScript, gBorderLuigiEnterRightScript);
    }
    else
    {
        ADD_OBJ(game,
                game->turners[0] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner0, 0),
                                               gBorderTurner0PlaceRightScript));
        ADD_OBJ(game,
                game->turners[1] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner1, 0),
                                               gBorderTurner1PlaceRightScript));
        ADD_OBJ(game,
                &(game->bros[0] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderMario, 0),
                                           SPRITE_MINI_MARIO, gBorderMarioPlaceLeftScript))
                     ->base);
        ADD_OBJ(game,
                &(game->bros[1] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderLuigi, 0),
                                           SPRITE_MINI_LUIGI, gBorderLuigiPlaceLeftScript))
                     ->base);
        border_jump_start_bros(game, gBorderMarioEnterLeftScript, gBorderLuigiEnterLeftScript);
    }
    rope = rope_make(heap_new(sizeof(struct Rope), 0, gHeapTagRope, 0), 0x20, 0xE8, 0x600);
    game->rope = rope;
    coords = &rope->points[0].x;
    x0 = game->turners[0]->pos.x;
    z0 = game->turners[0]->pos.z;
    x1 = game->turners[1]->pos.x;
    z1 = game->turners[1]->pos.z;
    i = 0;
    {
        s32 *points;
        s32 *pointY;
        u32 y;
        s32 offset;
        struct MiniObjList *objs;
        struct Scroller *view;
        struct MiniObj *turner;

        view = game->view;
        objs = game->objs;
        points = &rope->points[0].x;
        turner = game->turners[0];
        for (; i < ROPE_POINTS; i++)
        {
            coords[i * 3] = (x1 - x0) * i / (ROPE_POINTS - 1) + x0;
            y = turner->pos.y + turner->jumpY;
            /* the y of point i */
            pointY = points + 1;
            offset = i * sizeof(struct Vec3);
            *(s32 *)((u8 *)pointY + offset) = y - ROPE_HAND_HEIGHT;
            coords[i * 3 + 2] = (z1 - z0) * i / (ROPE_POINTS - 1) + z0;
        }
        mini_obj_list_place_sprites(objs, 0, view->pixelY);
    }
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF;
    return game;
}

/* Destroys the game and saves how many levels are open. */
void border_jump_destroy(struct BorderJump *game, u32 flags)
{
    game->task.vtable = gClassBorderJump;
    write_var(VAR_BORDER_JUMP_OPEN_LEVELS, game->openLevels);
    if (game->openLevels > 1)
        game_flag_set(FLAG_BORDER_JUMP_CLEARED, 1);
    if (game->rope != NULL)
        rope_delete(game->rope);
    if (game->missMarks != NULL)
        miss_marks_destroy(game->missMarks, 3);
    if (game->flagpole != NULL)
        MINI_OBJ_DELETE(game->flagpole);
    if (game->view != NULL)
        scroller_destroy(game->view, 3);
    if (game->banner != NULL)
        banner_destroy(game->banner, 3);
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->canvas != NULL)
        tile_canvas_destroy(game->canvas, 3);
    if (game->window != NULL)
        dialog_destroy(game->window, 3);
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->wait, 2);
    task_remove(&game->task, flags);
}

void border_jump_step(struct BorderJump *game)
{
    switch (game->phase)
    {
    case BORDER_JUMP_START:
        gSys.palMask = -1;
        music_play(0, SONG_BORDER_JUMP, -1);
        game->phase = BORDER_JUMP_FADE_IN;
        break;
    case BORDER_JUMP_FADE_IN:
        if (timer_tick(&game->wait))
            game->phase = BORDER_JUMP_MENU;
        else
            border_jump_move_rope(game);
        break;
    case BORDER_JUMP_MENU:
        border_jump_menu(game);
        break;
    case BORDER_JUMP_TUTORIAL:
        border_jump_tutorial(game);
        break;
    case BORDER_JUMP_PLAY:
        border_jump_play(game);
        break;
    case BORDER_JUMP_PAUSED:
        border_jump_paused(game);
        break;
    case BORDER_JUMP_FADE_OUT:
        if (timer_tick(&game->wait))
            game->phase = BORDER_JUMP_EXIT;
        break;
    case BORDER_JUMP_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (game != NULL)
            task_delete(&game->task);
        return;
    default:
        break;
    }
    game->turners[1]->sprite->palMask = game->turners[0]->sprite->palMask << 1;
    scroller_apply(game->view);
}

extern const u8 gBorderJumpScript[];

extern const struct MiniObjClass gClassBorderEmote[];

/* border_emote_init, inline */
static inline struct MiniObj *emote_init(struct MiniObj *emote, u32 anim, u32 x, s32 y, u32 z)
{
    mini_obj_init(emote, BORDER_OBJ_EMOTE);
    emote->vtable = gClassBorderEmote;
    mini_obj_create_sprite(emote, 2, SPRITE_EMOTE, 0, anim, 1);
    emote->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(emote, x, y, z);
    mini_obj_wait(emote, 30);
    return emote;
}

/* border_jump_start_bros and border_jump_start_turners, inline */
static inline void start_bros(struct BorderJump *game, const void *marioScript, const void *luigiScript)
{
    mini_obj_start_script(&game->bros[0]->base, marioScript);
    mini_obj_start_script(&game->bros[1]->base, luigiScript);
}

static inline void start_turners(struct BorderJump *game, const void *script0, const void *script1)
{
    mini_obj_start_script(game->turners[0], script0);
    mini_obj_start_script(game->turners[1], script1);
}

/* rope_middle_x and rope_middle_z, inline */
static inline s32 rope_center_x(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].x;
    return sum / ROPE_POINTS;
}

static inline s32 rope_center_z(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].z;
    return sum / ROPE_POINTS;
}

/* rope_touches, inline */
static inline u32 rope_near(struct BorderJump *game, u32 x, u32 y, u32 z, u32 dist)
{
    struct Rope *rope = game->rope;
    u32 point[3];
    u8 hit;

    point[0] = x;
    point[1] = y;
    point[2] = z;
    hit =
        ROPE_ROUTINE(u32 (*)(struct Rope *, u32 *, u32), rope, path_step_loop)(rope, point, dist * dist) != 0;
    return hit;
}

/* border_emote_step, inline */
static inline void emote_step(struct MiniObj *emote, struct MiniObjList *list)
{
    mini_obj_run_script(emote);
    if (emote->sprite->flags.bits.hold)
    {
        if (mini_obj_is_done(emote))
            mini_obj_list_delete(list, emote);
    }
}

/* One frame of everything but the talking: the turners, the rope, the brothers (with BORDER_JUMP_JUMP_INPUT Mario
   jumps with A, Luigi with B), whether the rope hits them, and the other objects. */
void border_jump_step_objs(struct BorderJump *game)
{
    s32 ropeX;
    s32 ropeZ;
    s32 i;
    struct MiniObj *node;
    struct MiniObj *next;

    ropeX = rope_center_x(game->rope);
    ropeZ = rope_center_z(game->rope);
    scroller_step(game->view);

    for (i = 0; i < 2; i++)
    {
        struct MiniObj *turner = game->turners[i];

        mini_obj_keep_frame(turner);
        if (game->flags & BORDER_JUMP_FACE_ROPE)
            border_jump_face(game, turner, ropeX, ropeZ);
        mini_obj_run_script(turner);
        border_turner_draw(turner);
    }

    border_jump_move_rope(game);

    for (i = 0; i < 2; i++)
    {
        struct BorderBro *bro = game->bros[i];

        mini_obj_keep_frame(&bro->base);
        if (game->flags & BORDER_JUMP_FACE_ROPE)
            border_jump_face(game, &bro->base, ropeX, ropeZ);
        if (!(game->flags & BORDER_JUMP_NO_HITS) &&
            rope_near(game, bro->base.pos.x, bro->base.pos.y + bro->base.jumpY, bro->base.pos.z, 0x800) &&
            bro->hitTime == 0)
        {
            play_sound(SE_BORDER_HIT, -1);
            bro->hitTime = BORDER_HIT_TIME;
            bro->misses++;
            if (!(game->flags & BORDER_JUMP_NO_MISS_MARKS))
                miss_marks_take(game->missMarks, i, bro->misses);
        }
        if (bro->hitTime != 0)
            bro->hitTime--;
        if (game->flags & BORDER_JUMP_JUMP_INPUT)
        {
            struct KeyRecord *keys = &gSys.keys[0];

            if ((((keys->pressed & A_BUTTON) && i == 0) || ((keys->pressed & B_BUTTON) && i == 1)) &&
                mini_obj_is_done(&bro->base))
                mini_obj_start_script(&bro->base, gBorderJumpScript);
        }
        mini_obj_run_script(&bro->base);
        border_bro_draw(bro, game->rope->points[ROPE_POINTS / 2].y);
    }

    for (node = game->objs->head; node != NULL; node = next)
    {
        next = node->next;
        switch (node->kind)
        {
        case BORDER_OBJ_FLAG:
        case BORDER_OBJ_POLE:
        case BORDER_OBJ_FIREWORKS:
        case BORDER_OBJ_SCORE:
            mini_obj_run_script(node);
            break;
        case BORDER_OBJ_EMOTE:
            emote_step(node, game->objs);
            break;
        }
    }
    miss_marks_update(game->missMarks);
    banner_update(game->banner);
    mini_obj_list_place_sprites(game->objs, 0, game->view->pixelY);
}

extern const u8 gHeapTagBorderEmote[];
extern const u8 gBorderTurnerTalkScript[];
extern const u8 gBorderMarioYesScript[];
extern const u8 gBorderLuigiYesScript[];
extern const u8 gBorderMarioNoScript[];
extern const u8 gBorderLuigiNoScript[];
extern const u8 gBorderMarioPracticeScript[];
extern const u8 gBorderLuigiPracticeScript[];
extern const u8 gBorderMarioToRopeFromRightScript[];
extern const u8 gBorderLuigiToRopeFromRightScript[];
extern const u8 gBorderMarioToRopeFromLeftScript[];
extern const u8 gBorderLuigiToRopeFromLeftScript[];
extern const u8 gBorderTurner0ToRopeScript[];
extern const u8 gBorderTurner1ToRopeScript[];
extern const u8 gBorderMarioLeaveRightScript[];
extern const u8 gBorderLuigiLeaveRightScript[];
extern const u8 gBorderMarioLeaveLeftScript[];
extern const u8 gBorderLuigiLeaveLeftScript[];

/* One of the turners says a text. */
#define TURNER_SAYS(game, turner, text, spot, flags)                        \
    dialog_say((game)->window, LANG_TEXT(text), (spot).x, (spot).y, flags); \
    mini_obj_start_script((game)->turners[turner], gBorderTurnerTalkScript)

/* A brother is surprised. */
#define ADD_EMOTE(game, bro, anim)                                                                     \
    mini_obj_list_append((game)->objs,                                                                 \
                         emote_init(heap_new(sizeof(struct MiniObj), 1, gHeapTagBorderEmote, 0), anim, \
                                    (bro)->base.pos.x, (bro)->base.pos.y - 0x2000, (bro)->base.pos.z))

/* The turners greet the brothers and ask whether they want to jump, and which level; then everyone goes to the rope,
   or the brothers leave. */
void border_jump_menu(struct BorderJump *game)
{
    s32 i;
    struct DialogSpot spot0;
    u32 flags0;
    struct DialogSpot spot1;
    u32 flags1;

    border_jump_step_objs(game);
    if (game->flags & BORDER_JUMP_NOT_PASSED)
    {
        spot0.x = game->turners[0]->sprite->x + 0x10;
        flags0 = DIALOG_SIDE_TAIL;
    }
    else
    {
        spot0.x = game->turners[0]->sprite->x - 0x10;
        flags0 = DIALOG_SIDE_TAIL | DIALOG_MIRROR_TAIL;
    }
    spot0.y = game->turners[0]->sprite->y - 0x18;
    spot1.x = game->turners[1]->sprite->x;
    spot1.y = game->turners[1]->sprite->y - 0x20;
    flags1 = 0;

    switch (game->step)
    {
    case MENU_ASK:
    {
        s32 busy = dialog_update(game->window);

        if (busy != 0)
            break;
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        game->flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        if (game->flags & BORDER_JUMP_GREETING)
        {
            ADD_EMOTE(game, game->bros[0], busy);
            ADD_EMOTE(game, game->bros[1], busy);
            mini_obj_wait(&game->bros[0]->base, 60);
            game->step = MENU_GREETING;
            break;
        }
        switch (game->openLevels)
        {
        case 1:
            dialog_say(game->window, LANG_TEXT(TEXT_BORDER_ASK_LEVEL1), spot1.x, spot1.y, flags1);
            if (game->flags & BORDER_JUMP_OFFER_PRACTICE)
            {
                game->flags &= ~BORDER_JUMP_OFFER_PRACTICE;
                game->window->choice = game->window->startChoice = ANSWER_PRACTICE - 1;
            }
            mini_obj_start_script(game->turners[1], gBorderTurnerTalkScript);
            game->step = MENU_ANSWER;
            break;
        case 2:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL2, spot1, flags1);
            game->step = MENU_ANSWER;
            break;
        case 3:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL3, spot1, flags1);
            game->step = MENU_ANSWER;
            break;
        case 4:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL4, spot1, flags1);
            game->step = MENU_ANSWER;
            break;
        case 5:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_WHICH, spot1, flags1);
            game->step = MENU_WHICH_LEVEL;
            break;
        default:
            game->step = MENU_SAY_LATER;
            break;
        }
        break;
    }
    case MENU_GREETING:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_SURPRISE, spot1, flags1);
        game->step = MENU_GREETING_2;
        break;
    case MENU_GREETING_2:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_MEMORIES, spot0, flags0);
        game->step = MENU_GREETING_3;
        break;
    case MENU_GREETING_3:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_LET_YOU_PASS, spot1, flags1);
        for (i = 0; i < 2; i++)
            mini_obj_wait(&game->bros[i]->base, 60);
        mini_obj_set_script(&game->bros[0]->base, gBorderMarioYesScript);
        mini_obj_set_script(&game->bros[1]->base, gBorderLuigiYesScript);
        game->step = MENU_GREETING_4;
        break;
    case MENU_GREETING_4:
    {
        s32 busy = dialog_update(game->window);

        if (busy != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_CANT_LET_YOU_IN, spot0, flags0);
        game->flags &= ~BORDER_JUMP_GREETING;
        game->step = busy;
        break;
    }
    case MENU_ANSWER:
    {
        s32 answer = dialog_update(game->window);

        switch (answer)
        {
        case ANSWER_YES:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioYesScript, gBorderLuigiYesScript);
            game->step = answer;
            break;
        case ANSWER_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioNoScript, gBorderLuigiNoScript);
            game->step = MENU_SAY_LATER;
            break;
        case ANSWER_PRACTICE:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioPracticeScript, gBorderLuigiPracticeScript);
            game->flags |= BORDER_JUMP_NO_MISS_MARKS;
            game->step = MENU_RULES;
            break;
        }
        break;
    }
    case MENU_RULES:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_RULES, spot0, flags0);
        game->step = MENU_RULES_FLAG;
        break;
    case MENU_RULES_FLAG:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_RULES_FLAG, spot1, flags1);
        game->step = MENU_RULES_PRACTICE;
        break;
    case MENU_RULES_PRACTICE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_PRACTICE_FIRST, spot0, flags0);
        game->step = MENU_GO_TO_ROPE;
        break;
    case MENU_GO_TO_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        if (game->flags & BORDER_JUMP_NOT_PASSED)
        {
            start_bros(game, gBorderMarioToRopeFromRightScript, gBorderLuigiToRopeFromRightScript);
            start_turners(game, gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }
        else
        {
            start_bros(game, gBorderMarioToRopeFromLeftScript, gBorderLuigiToRopeFromLeftScript);
            start_turners(game, gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_ROPE);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS;
        dialog_close(game->window, 0);
        if (game->flags & BORDER_JUMP_NO_MISS_MARKS)
            game->phase = BORDER_JUMP_TUTORIAL;
        else
            game->phase = BORDER_JUMP_PLAY;
        game->step = MENU_ASK;
        break;
    case MENU_SAY_LATER:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_LATER, spot0, flags0);
        game->step = MENU_LEAVE;
        break;
    case MENU_LEAVE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        if (game->flags & BORDER_JUMP_NOT_PASSED)
            start_bros(game, gBorderMarioLeaveRightScript, gBorderLuigiLeaveRightScript);
        else
            start_bros(game, gBorderMarioLeaveLeftScript, gBorderLuigiLeaveLeftScript);
        game->step = MENU_LEAVING;
        break;
    case MENU_LEAVING:
        if (mini_obj_is_done(&game->bros[0]->base))
        {
            timer_set(&game->wait, 0x20);
            fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagBorderFade, 0), 8,
                             gHeapTagBorderFade, FADE_TO_BLACK, 0x20);
            game->phase = BORDER_JUMP_FADE_OUT;
        }
        break;
    case MENU_WHICH_LEVEL:
        switch (game->level = dialog_update(game->window))
        {
        case 1:
        case 2:
        case 3:
        case 4:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioYesScript, gBorderLuigiYesScript);
            game->step = MENU_GO_TO_ROPE;
            break;
        case BORDER_JUMP_LEVELS:
        case DIALOG_CANCEL:
            game->level = BORDER_JUMP_LEVELS;
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioNoScript, gBorderLuigiNoScript);
            game->step = MENU_ASK_LEVEL5;
            break;
        }
        break;
    case MENU_ASK_LEVEL5:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL5, spot1, flags0);
        game->step = MENU_ANSWER;
        break;
    }
    sprites_step_anims();
}

extern const s8 gBorderSectorFrames[];
extern const u8 gBorderScoreRecords[];
extern const u8 gBorderScoreRiseScript[];
extern const void *const gBorderFireworksScripts[];

extern const void *const gBorderTurner0Patterns[];
extern const void *const gBorderTurner1Patterns[];

/* border_bro_reset, inline */
static inline void bro_reset(struct BorderBro *bro)
{
    bro->hitTime = 0;
    bro->misses = 0;
}

/* border_flagpole_show_score, inline */
static inline void flagpole_show_score(struct BorderFlagpole *flagpole, u32 score)
{
    mini_obj_start_script(flagpole->fireworks, gBorderFireworksScripts[score - 2]);
    sprite_set_anim(flagpole->score->sprite, gBorderScoreRecords[score - 2], -1, NULL, 0);
    mini_obj_show(flagpole->score);
    mini_obj_start_script(flagpole->score, gBorderScoreRiseScript);
}

extern const u8 gBorderTurner0ReadyScript[];
extern const u8 gBorderTurner1ReadyScript[];
extern const u8 gBorderFlagLowerScript[];
extern const u8 gBorderTurner0Pattern1[];
extern const u8 gBorderTurner1Pattern1[];
extern const u8 gBorderFlagRiseSlowScript[];
extern const u8 gBorderFlagRiseScript[];
extern const u8 gBorderMarioBackRightScript[];
extern const u8 gBorderLuigiBackRightScript[];
extern const u8 gBorderTurner0BackLeftScript[];
extern const u8 gBorderTurner1BackLeftScript[];
extern const u8 gBorderMarioBackLeftScript[];
extern const u8 gBorderLuigiBackLeftScript[];
extern const u8 gBorderTurner0BackRightScript[];
extern const u8 gBorderTurner1BackRightScript[];
extern const u8 gBorderLookUpScript[];
extern const u8 gBorderPracticeRightScript[];
extern const u8 gBorderPracticeLeftScript[];
extern const u8 gBorderPracticeBothScript[];

/* The practice: Mario jumps, Luigi jumps, then each over the rope and both together, again and again until they
   make it. */
void border_jump_tutorial(struct BorderJump *game)
{
    struct KeyRecord *keys = &gSys.keys[0];
    struct DialogSpot spot0;
    struct DialogSpot spot1;

    border_jump_step_objs(game);
    spot0.x = game->turners[0]->sprite->x;
    spot0.y = game->turners[0]->sprite->y - 0x20;
    spot1.x = game->turners[1]->sprite->x;
    spot1.y = game->turners[1]->sprite->y - 0x10;
    switch (game->step)
    {
    case PRACTICE_GET_READY:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->step = PRACTICE_MARIO;
        game->flags &= ~(BORDER_JUMP_NO_MISS_MARKS | BORDER_JUMP_NO_HITS);
        break;
    case PRACTICE_MARIO:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_MARIO_JUMP, spot0, DIALOG_AT_LEFT);
        game->flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        game->step = PRACTICE_MARIO_SLIDE;
        break;
    case PRACTICE_MARIO_SLIDE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_slide_to(game->window, 0, 0, 10);
        game->step = PRACTICE_MARIO_KEY;
        break;
    case PRACTICE_MARIO_KEY:
        if (!dialog_slide_step(game->window))
            break;
        if (keys->pressed & A_BUTTON)
        {
            mini_obj_start_script(&game->bros[0]->base, gBorderJumpScript);
            game->step = PRACTICE_MARIO_RIGHT;
        }
        else if (keys->pressed & B_BUTTON)
        {
            mini_obj_start_script(&game->bros[1]->base, gBorderJumpScript);
            game->step = PRACTICE_MARIO_WRONG;
        }
        break;
    case PRACTICE_MARIO_RIGHT:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_OK, spot1, DIALOG_AT_LEFT);
        game->step = PRACTICE_LUIGI;
        break;
    case PRACTICE_MARIO_WRONG:
        if (!mini_obj_is_done(&game->bros[1]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_NOT_YOUR_TURN, spot1, DIALOG_AT_RIGHT);
        game->step = PRACTICE_MARIO;
        break;
    case PRACTICE_LUIGI:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_LUIGI_JUMP, spot0, DIALOG_AT_RIGHT);
        game->step = PRACTICE_LUIGI_SLIDE;
        break;
    case PRACTICE_LUIGI_SLIDE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_slide_to(game->window, 240, 0, 10);
        game->step = PRACTICE_LUIGI_KEY;
        break;
    case PRACTICE_LUIGI_KEY:
        if (!dialog_slide_step(game->window))
            break;
        if (keys->pressed & B_BUTTON)
        {
            mini_obj_start_script(&game->bros[1]->base, gBorderJumpScript);
            game->step = PRACTICE_LUIGI_RIGHT;
        }
        else if (keys->pressed & A_BUTTON)
        {
            mini_obj_start_script(&game->bros[0]->base, gBorderJumpScript);
            game->step = PRACTICE_LUIGI_WRONG;
        }
        break;
    case PRACTICE_LUIGI_RIGHT:
        if (!mini_obj_is_done(&game->bros[1]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_OK, spot1, DIALOG_AT_RIGHT);
        game->step = PRACTICE_MARIO_ROPE;
        break;
    case PRACTICE_LUIGI_WRONG:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_TAKE_A_BREAK, spot1, DIALOG_AT_LEFT);
        game->step = PRACTICE_LUIGI;
        break;
    case PRACTICE_MARIO_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_MARIO_ROPE, spot0, DIALOG_AT_LEFT);
        game->step = PRACTICE_MARIO_SWING;
        break;
    case PRACTICE_MARIO_SWING:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        start_turners(game, gBorderPracticeRightScript, gBorderPracticeRightScript);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE;
        game->step = PRACTICE_MARIO_RESULT;
        break;
    case PRACTICE_MARIO_RESULT:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT);
        if (game->bros[0]->misses != 0)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_FAILURE, spot1, DIALOG_AT_LEFT);
            game->step = PRACTICE_MARIO_SWING;
        }
        else
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_INCREDIBLE, spot1, DIALOG_AT_LEFT);
            game->step = PRACTICE_LUIGI_ROPE;
        }
        bro_reset(game->bros[0]);
        break;
    case PRACTICE_LUIGI_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_LUIGI_ROPE, spot0, DIALOG_AT_RIGHT);
        game->step = PRACTICE_LUIGI_SWING;
        break;
    case PRACTICE_LUIGI_SWING:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        start_turners(game, gBorderPracticeLeftScript, gBorderPracticeLeftScript);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT;
        game->step = PRACTICE_LUIGI_RESULT;
        break;
    case PRACTICE_LUIGI_RESULT:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT);
        if (game->bros[1]->misses != 0)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_FAILURE, spot1, DIALOG_AT_RIGHT);
            game->step = PRACTICE_LUIGI_SWING;
        }
        else
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_INCREDIBLE, spot1, DIALOG_AT_RIGHT);
            game->step = PRACTICE_BOTH_ROPE;
        }
        bro_reset(game->bros[1]);
        break;
    case PRACTICE_BOTH_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_BOTH_ROPE, spot0, 0);
        game->step = PRACTICE_BOTH_SWING;
        break;
    case PRACTICE_BOTH_SWING:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        start_turners(game, gBorderPracticeBothScript, gBorderPracticeBothScript);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT;
        game->step = PRACTICE_BOTH_RESULT;
        break;
    case PRACTICE_BOTH_RESULT:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
        if (game->bros[0]->misses != 0 || game->bros[1]->misses != 0)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_FAILURE, spot1, 0);
            game->step = PRACTICE_BOTH_SWING;
        }
        else
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_INCREDIBLE, spot1, 0);
            game->step = PRACTICE_OVER;
        }
        bro_reset(game->bros[0]);
        bro_reset(game->bros[1]);
        break;
    case PRACTICE_OVER:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_PRACTICE_OVER, spot0, 0);
        game->step = PRACTICE_WALK_BACK;
        break;
    case PRACTICE_WALK_BACK:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
        game->flags =
            (game->flags | BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS) & ~BORDER_JUMP_NO_MISS_MARKS;
        start_bros(game, gBorderMarioBackRightScript, gBorderLuigiBackRightScript);
        start_turners(game, gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);
        game->step = PRACTICE_DONE;
        break;
    case PRACTICE_DONE:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->phase = BORDER_JUMP_MENU;
        game->step = MENU_ASK;
        break;
    }
    sprites_step_anims();
}

/* Plays the chosen level until its pattern is over or a brother has missed three times; then the score or the question
   whether to try again, and back to the menu. */
void border_jump_play(struct BorderJump *game)
{
    struct DialogSpot spot0;
    struct DialogSpot spot1;

    spot0.x = game->turners[0]->sprite->x;
    spot0.y = game->turners[0]->sprite->y - 0x18;
    spot1.x = game->turners[1]->sprite->x;
    spot1.y = game->turners[1]->sprite->y - 0x10;
    border_jump_step_objs(game);

    if (!(game->flags & BORDER_JUMP_NO_HITS) &&
        (game->bros[0]->misses > BORDER_JUMP_MAX_MISSES || game->bros[1]->misses > BORDER_JUMP_MAX_MISSES))
    {
        play_sound(SE_BORDER_GAME_OVER, -1);
        start_turners(game, gBorderTurner0ReadyScript, gBorderTurner1ReadyScript);
        mini_obj_start_script(game->flagpole->flag, gBorderFlagLowerScript);
        game->flags = (game->flags & ~BORDER_JUMP_JUMP_INPUT) | BORDER_JUMP_NO_HITS;
        game->step = PLAY_GAME_OVER;
    }

    switch (game->step)
    {
    case PLAY_GET_READY:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~BORDER_JUMP_NO_HITS;
        banner_show_level(game->banner, game->level);
        miss_marks_show(game->missMarks);
        game->step = PLAY_START;
        break;
    case PLAY_START:
        if (!miss_marks_are_done(game->missMarks))
            break;
        if (game->level == BORDER_JUMP_LEVELS)
        {
            start_turners(game, gBorderTurner0Pattern1, gBorderTurner1Pattern1);
            mini_obj_start_script(game->flagpole->flag, gBorderFlagRiseSlowScript);
            game->pattern = 0;
        }
        else
        {
            start_turners(game, gBorderTurner0Patterns[game->level - 1],
                          gBorderTurner1Patterns[game->level - 1]);
            mini_obj_start_script(game->flagpole->flag, gBorderFlagRiseScript);
        }
        game->flags |= BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE;
        game->step = PLAY_SWING;
        break;
    case PLAY_SWING:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        if (game->level == BORDER_JUMP_LEVELS)
        {
            if (++game->pattern >= BORDER_JUMP_FINAL_PATTERNS)
            {
                TURNER_SAYS(game, 0, TEXT_BORDER_COOL, spot0, 0);
                game->flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
                game->step = PLAY_CLEARED;
            }
            else
            {
                start_turners(game, gBorderTurner0Patterns[game->pattern],
                              gBorderTurner1Patterns[game->pattern]);
                game->step = PLAY_SWING;
            }
        }
        else
        {
            TURNER_SAYS(game, 0, TEXT_BORDER_COOL, spot0, 0);
            game->openLevels = clamp_level(game->openLevels + 1);
            game->flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
            game->step = PLAY_CLEARED;
        }
        break;
    case PLAY_GAME_OVER:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        TURNER_SAYS(game, 1, TEXT_GAME_OVER, spot1, 0);
        bro_reset(game->bros[0]);
        bro_reset(game->bros[1]);
        game->step = PLAY_ASK_AGAIN;
        break;
    case PLAY_ASK_AGAIN:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_ASK_AGAIN, spot0, 0);
        game->step = PLAY_ANSWER;
        break;
    case PLAY_ANSWER:
        switch (dialog_update(game->window))
        {
        case ANSWER_YES:
            dialog_close(game->window, 0);
            miss_marks_hide(game->missMarks);
            start_bros(game, gBorderMarioYesScript, gBorderLuigiYesScript);
            game->step = PLAY_AGAIN;
            break;
        case ANSWER_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            miss_marks_hide(game->missMarks);
            start_bros(game, gBorderMarioNoScript, gBorderLuigiNoScript);
            game->step = PLAY_GIVE_UP;
            break;
        }
        break;
    case PLAY_AGAIN:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        game->step = PLAY_GET_READY;
        break;
    case PLAY_GIVE_UP:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        if (game->flags & BORDER_JUMP_NOT_PASSED)
        {
            start_bros(game, gBorderMarioBackRightScript, gBorderLuigiBackRightScript);
            start_turners(game, gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);
        }
        else
        {
            start_bros(game, gBorderMarioBackLeftScript, gBorderLuigiBackLeftScript);
            start_turners(game, gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        }
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
        game->flags &= ~BORDER_JUMP_FACE_ROPE;
        game->step = PLAY_GAVE_UP;
        break;
    case PLAY_GAVE_UP:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_TRY_AGAIN, spot1, 0);
        game->flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        game->phase = BORDER_JUMP_MENU;
        game->step = MENU_LEAVE;
        break;
    case PLAY_CLEARED:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        banner_show_clear(game->banner);
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_FLAG);
        game->step = PLAY_SCORE;
        break;
    case PLAY_SCORE:
    {
        if (!banner_is_done(game->banner))
            break;
        start_bros(game, gBorderLookUpScript, gBorderLookUpScript);
        game->score = 2 * (BORDER_JUMP_MAX_MISSES + 1) - game->bros[0]->misses - game->bros[1]->misses;
        flagpole_show_score(game->flagpole, game->score);
        write_var(VAR_BORDER_JUMP_LEVEL, game->level);
        game_var_write(GAME_VAR_BORDER_JUMP_SCORE, game->score);
        game->step = PLAY_WALK_BACK;
        break;
    }
    case PLAY_WALK_BACK:
        if (!mini_obj_is_done(game->flagpole->fireworks))
            break;
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS;
        start_bros(game, gBorderMarioBackLeftScript, gBorderLuigiBackLeftScript);
        start_turners(game, gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        game->step = PLAY_LAST_WORDS;
        break;
    case PLAY_LAST_WORDS:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        if (game->flags & BORDER_JUMP_NOT_PASSED)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_BE_CAREFUL, spot1, 0);
            game->step = PLAY_DONE;
        }
        else
        {
            game->phase = BORDER_JUMP_MENU;
            game->step = MENU_LEAVE;
        }
        game->flags &= ~BORDER_JUMP_NOT_PASSED;
        break;
    case PLAY_DONE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->phase = BORDER_JUMP_MENU;
        game->step = MENU_LEAVE;
        break;
    }
    sprites_step_anims();
}

/* Draws the rope and its shadow on the canvas, with the middle of the rope in the middle of the canvas. */
void border_jump_draw_rope(struct BorderJump *game)
{
    struct Rope *rope;
    s32 camY;
    s32 x;
    s32 y;
    s32 i;
    struct Vec2 line[2];

    camY = game->view->y;
    if (game->flags & BORDER_JUMP_ROPE_FOLLOWS)
    {
        tile_canvas_clear(game->canvas);
        y = 0;
        x = 0;
        rope = game->rope;
        for (i = 0; i < ROPE_POINTS; i++)
        {
            x += rope->points[i].x;
            y += rope->points[i].y + rope->points[i].z;
        }
        x = (-DIV(x, ROPE_POINTS) >> 8) + 64;
        y = ((camY - DIV(y, ROPE_POINTS)) >> 8) + 64;
        tile_canvas_scroll(game->canvas, x, y);
        for (i = 0; i < ROPE_POINTS - 1; i++)
        {
            struct Rope *rope = game->rope;

            line[0].x = x + (rope->points[i].x >> 8);
            line[0].y = ((rope->points[i].z - camY) >> 8) + y;
            line[1].x = x + (rope->points[i + 1].x >> 8);
            line[1].y = ((rope->points[i + 1].z - camY) >> 8) + y;
            tile_canvas_draw_thick_line(game->canvas, line, ROPE_COLOR_SHADOW);
        }
        for (i = 0; i < ROPE_POINTS - 1; i++)
        {
            struct Rope *rope = game->rope;

            line[0].x = x + (rope->points[i].x >> 8);
            line[0].y = ((rope->points[i].y + rope->points[i].z - camY) >> 8) + y;
            line[1].x = x + (rope->points[i + 1].x >> 8);
            line[1].y = ((rope->points[i + 1].y + rope->points[i + 1].z - camY) >> 8) + y;
            tile_canvas_draw_thick_line(game->canvas, line, (i & 2) ? ROPE_COLOR_DARK : ROPE_COLOR_LIGHT);
        }
        tile_canvas_upload(game->canvas);
    }
}

/* Draws the sprites of the frame, then the rope. */
void border_draw_task_step(struct MiniDrawTask *drawTask)
{
    struct BorderJump *game = (struct BorderJump *)drawTask->task.parent;

    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
    border_jump_draw_rope(game);
}

/* Turns somebody towards a point. */
void border_jump_face(struct BorderJump *game, struct MiniObj *obj, s32 x, s32 z)
{
    u32 angle = arc_tan2((obj->pos.x - x) >> 8, (obj->pos.z - z) >> 8);
    u32 sector = (angle + 0x1000) >> 13;

    obj->frame = gBorderSectorFrames[sector];
}

/* Puts the rope's two ends into the hands of the turners and moves the rope by a frame. */
void border_jump_move_rope(struct BorderJump *game)
{
    if (game->flags & BORDER_JUMP_ROPE_FOLLOWS)
    {
        PUT_ROPE_END(game, 0, game->turners[0]);
        PUT_ROPE_END(game, ROPE_POINTS - 1, game->turners[1]);
        ROPE_ROUTINE(void (*)(struct Rope *), game->rope, path_step_main_routine)(game->rope);
    }
}

void border_jump_paused(struct BorderJump *game)
{
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        game->phase = BORDER_JUMP_PLAY;
    }
}

void border_jump_start_turners(struct BorderJump *game, const void *script0, const void *script1)
{
    mini_obj_start_script(game->turners[0], script0);
    mini_obj_start_script(game->turners[1], script1);
}

void border_jump_start_bros(struct BorderJump *game, const void *marioScript, const void *luigiScript)
{
    mini_obj_start_script(&game->bros[0]->base, marioScript);
    mini_obj_start_script(&game->bros[1]->base, luigiScript);
}

/* Shows the score of a level (2 to 6) on its way up, with the fireworks for it. */
void border_flagpole_show_score(struct BorderFlagpole *flagpole, u32 score)
{
    mini_obj_start_script(flagpole->fireworks, gBorderFireworksScripts[score - 2]);
    sprite_set_anim(flagpole->score->sprite, gBorderScoreRecords[score - 2], -1, NULL, 0);
    mini_obj_show(flagpole->score);
    mini_obj_start_script(flagpole->score, gBorderScoreRiseScript);
}

void border_flagpole_destroy(struct BorderFlagpole *flagpole, u32 flags)
{
    flagpole->vtable = gClassBorderFlagpole;
    if (flags & 1)
    {
        heap_delete(flagpole);
    }
}

void border_turner_destroy(struct MiniObj *turner, u32 flags)
{
    turner->vtable = gClassBorderTurner;
    mini_obj_destroy(turner, flags);
}

struct MiniObj *border_turner_init(struct MiniObj *turner, const void *script)
{
    mini_obj_init(turner, BORDER_OBJ_TURNER);
    turner->vtable = gClassBorderTurner;
    mini_obj_create_sprite(turner, 4, SPRITE_BORDER_BRO, 0, 0, 3);
    mini_obj_create_shadow(turner, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(turner, script);
    border_turner_draw(turner);
    return turner;
}

void border_bro_reset(struct BorderBro *bro)
{
    bro->hitTime = 0;
    bro->misses = 0;
}

void border_bro_destroy(struct BorderBro *bro, u32 flags)
{
    bro->base.vtable = gClassBorderBro;
    mini_obj_destroy(&bro->base, flags);
}

struct BorderBro *border_bro_init(struct BorderBro *bro, u32 sprite, const void *script)
{
    mini_obj_init(&bro->base, BORDER_OBJ_BRO);
    bro->base.vtable = gClassBorderBro;
    border_bro_reset(bro);
    mini_obj_create_sprite(&bro->base, 0, sprite, 1, 0, 2);
    mini_obj_create_shadow(&bro->base, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(&bro->base, script);
    mini_obj_set_records(&bro->base, gBorderBroRecords);
    border_bro_draw(bro, 0);
    return bro;
}

/* One frame of an emote: it goes once its animation is over and its time is up. */
void border_emote_step(struct MiniObj *emote, struct MiniObjList *list)
{
    mini_obj_run_script(emote);
    if (emote->sprite->flags.bits.hold && mini_obj_is_done(emote))
    {
        mini_obj_list_delete(list, emote);
    }
}

void border_emote_destroy(struct MiniObj *emote, u32 flags)
{
    emote->vtable = gClassBorderEmote;
    mini_obj_destroy(emote, flags);
}

struct MiniObj *border_emote_init(struct MiniObj *emote, u32 anim, u32 x, u32 y, u32 z)
{
    mini_obj_init(emote, BORDER_OBJ_EMOTE);
    emote->vtable = gClassBorderEmote;
    mini_obj_create_sprite(emote, 2, SPRITE_EMOTE, 0, anim, 1);
    emote->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(emote, x, y, z);
    mini_obj_wait(emote, 30);
    return emote;
}

/* The mean z of the points */
s32 rope_middle_z(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].z;
    return sum / ROPE_POINTS;
}

/* The mean x of the points */
s32 rope_middle_x(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].x;
    return sum / ROPE_POINTS;
}

/* Whether the rope comes within dist of the point (x, y, z) */
u32 rope_touches(struct Rope *rope, u32 x, u32 y, u32 z, u32 dist)
{
    u32 point[3];
    u8 hit;

    point[0] = x;
    point[1] = y;
    point[2] = z;
    hit =
        ROPE_ROUTINE(u32 (*)(struct Rope *, u32 *, u32), rope, path_step_loop)(rope, point, dist * dist) != 0;
    return hit;
}

/* Moves the rope by a frame. */
void rope_step(struct Rope *rope)
{
    ROPE_ROUTINE(void (*)(struct Rope *), rope, path_step_main_routine)(rope);
}

void rope_destroy(struct Rope *rope, u32 flags)
{
    heap_free(rope->codeBlock);
    if (flags & 1)
        heap_delete(rope);
}

struct Rope *rope_init(struct Rope *rope, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *block;
    u8 *code;
    s32 i;

    block = heap_alloc_block(0, size + 3, gHeapTagRopeCode);
    rope->codeBlock = block;
    code = (u8 *)ALIGN_UP(block, 4);
    CpuCopy32(path_step_main, code, size);
    rope->code = code;
    for (i = 0; i < ROPE_POINTS; i++)
    {
        triple_set(&rope->points[i], 0, 0, 0);
        triple_set(&rope->velocities[i], 0, 0, 0);
        triple_set(&rope->prevPoints[i], 0, 0, 0);
    }
    rope->gravity = gravity;
    rope->damping = damping;
    rope->segmentLength = segmentLength;
    return rope;
}

void border_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gClassBorderDrawTask;
    task_remove(&drawTask->task, flags);
}

struct MiniDrawTask *border_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassBorderDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}

/* The second minigame of this file: enemies circle around a pair of parts with a line between them, which
 * the player moves and turns. A part that caught a shot fires it back, and shots bounce off the line. */

/* ChuckolaBro.flags */
/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_CHUCKOLA_WELCOME 0x11C6F8 /* "Welcome to Winkle Colosseum." */
#define TEXT_CHUCKOLA_RULES 0x11C734
#define TEXT_CHUCKOLA_CHUCKOROKS 0x11C748 /* "These are Chuckoroks." */
#define TEXT_CHUCKOLA_ROCK 0x11C75C /* "One shot out a rock." */
#define TEXT_CHUCKOLA_COLOR 0x11C770 /* "Chuckola Rocks change color." */
#define TEXT_CHUCKOLA_MUSHROOM 0x11C784 /* "This is a Barrier Mushroom." */
#define TEXT_CHUCKOLA_BARRIER 0x11C798 /* "You're wrapped in a barrier." */
#define TEXT_CHUCKOLA_BARRIER_OFF 0x11C7AC /* the buttons that turn it off */
#define TEXT_CHUCKOLA_HOW_MANY 0x11C7C0 /* "how many Chuckoroks can you beat" */
#define TEXT_CHUCKOLA_GOODBYE 0x11C7E8
#define TEXT_CHUCKOLA_FIRST_RECORD 0x11C7FC /* "Incredible! You did it!" */
#define TEXT_CHUCKOLA_RECORD 0x11C810
#define TEXT_CHUCKOLA_FIRST_ASK 0x11C964 /* "Ready to try Chuckola Bounce?" */
#define TEXT_CHUCKOLA_ASK 0x11C978
#define TEXT_CHUCKOLA_ASK_AGAIN 0x11C98C

#define CHUCKOLA_BRO_BARRIER 1 /* caught a shot and can fire it */
#define CHUCKOLA_BRO_NO_HITS 2
#define CHUCKOLA_BRO_HIT 8 /* was hit: the clock runs faster for a while */

/* One of the two parts of the player's pair */
struct ChuckolaBro
{
    struct MiniObj base;
    u16 flags; /* PART_* */
    s16 hitTime; /* frames left of the hit animation */
    u16 index;
    s32 sine; /* of the pair's angle */
    s32 cosine;
    s32 distance; /* from the middle of the pair, in pixels, negative for the first part */
};

/* ChuckolaPair.mode */
enum ChuckolaPairMode
{
    PAIR_PLAY,
    PAIR_NO_INPUT,
    PAIR_ENDING, /* no input, and the enemies fade out or vanish */
    PAIR_ENEMIES_STOP /* no input, and the enemies stop moving */
};

/* The player's pair (chuckola_pair_step): the d-pad moves it, A/B turn it, R/L fire from the
   first/second part. */
struct ChuckolaPair
{
    struct ChuckolaBro *bros[2];
    struct MiniObj *line; /* flashes when a shot bounces off the line */
    struct MiniObj *barriers[2]; /* shown at a part while it is loaded */
    struct Vec3 pos;
    struct Vec3 step; /* this frame's d-pad step */
    s32 angle; /* 0-255 */
    s32 sine;
    s32 cosine;
    struct Vec3 lineStart; /* the line shots bounce off */
    struct Vec3 lineEnd;
    u32 mode; /* enum ChuckolaPairMode */
    s32 score; /* enemies hit */
    s32 catchable; /* goes up with each enemy hit, 4 of them make an enemy fire a shot that can be caught */
    s32 turnSpeed; /* of the ring of enemies, reversed each time one is hit */
};

/* ChuckolaRock.state */
enum ChuckolaRockState
{
    ROCK_BARRIER_MUSHROOM, /* a part it touches catches it */
    ROCK_THROWN, /* hits the parts, bounces off the line */
    ROCK_BOUNCED, /* bounced: hits enemies within 10 (18) px */
    ROCK_FIRED, /* fired by a part: hits enemies within 12 (24) px */
    ROCK_VANISH, /* missed: sets up the fade */
    ROCK_FADE, /* shrinks away */
    ROCK_HIT, /* stops moving, then fades */
    ROCK_HIT_FADE
};

#define ROCK_LIFETIME 120

/* A shot (chuckola_rock_init, stepped by chuckola_rock_step). */
struct ChuckolaRock
{
    struct MiniObj base;
    u32 state; /* enum ChuckolaRockState */
    struct Vec3 velocity;
    u32 angle; /* direction, 0-255 */
    s32 time; /* frames left before it vanishes, then those of the fade */
};

/* Chuckorok.state */
enum ChuckorokState
{
    CHUCKOROK_APPEAR, /* grows in while it moves onto its orbit */
    CHUCKOROK_ORBIT,
    CHUCKOROK_HIT, /* set from outside when it gets hit */
    CHUCKOROK_KNOCKED, /* flies outward, leaving a trail */
    CHUCKOROK_CHARGE, /* set by chuckorok_start_throw: fires after 30 frames */
    CHUCKOROK_THROWN, /* waits for the firing animation to end */
    CHUCKOROK_FADE_OUT, /* the game is over: shrinks away */
    CHUCKOROK_GONE, /* hidden for 120 frames */
    CHUCKOROK_REAPPEAR
};

/* An enemy circling the screen's middle on an ellipse (built by chuckorok_init). */
struct Chuckorok
{
    struct MiniObj base;
    struct Vec3 center;
    s32 baseAngle;
    u32 angle; /* baseAngle plus the turn of the ring */
    s32 radiusX;
    s32 radiusZ;
    u16 idleTime; /* frames spent orbiting; the one that waited longest fires next */
    s16 hitTimer;
    s16 state; /* enum ChuckorokState */
    s16 stateTimer;
    u16 flags;
    u16 shotKind; /* ROCK_BARRIER_MUSHROOM or ROCK_THROWN */
    struct Vec3 *shotTarget;
    u16 hits; /* after the first hit, the damaged animations are used */
};

#define CHUCKOROKS 11

/* The kinds of objects in the ring game's list (MiniObj.kind) */
enum ChuckolaObjKind
{
    CHUCKOLA_OBJ_MARIO,
    CHUCKOLA_OBJ_LUIGI,
    CHUCKOLA_OBJ_LINE,
    CHUCKOLA_OBJ_CHUCKOROK, /* on its orbit */
    CHUCKOLA_OBJ_CHUCKOROK_AWAY, /* hit or fading */
    CHUCKOLA_OBJ_ROCK,
    CHUCKOLA_OBJ_TRAIL,
    CHUCKOLA_OBJ_BARRIER
};

/* The time bar (time_bar_init): an icon that crosses the screen towards a label as time runs. */
struct TimeBar
{
    s32 limit; /* frames the bar takes to fill: 0x1C20 (2 minutes) */
    s32 elapsed; /* frames counted so far */
    s32 boostFrames; /* while nonzero, time runs 4 times as fast */
    struct MiniObj *icon;
    struct MiniObj *label;
};

/* ChuckolaGame.stage */
enum ChuckolaGameStage
{
    CHUCKOLA_GAME_START, /* reload the palettes, start the music */
    CHUCKOLA_GAME_FADE_IN,
    CHUCKOLA_GAME_MENU, /* chuckola_game_menu */
    CHUCKOLA_GAME_TUTORIAL, /* chuckola_game_tutorial */
    CHUCKOLA_GAME_PLAY, /* chuckola_game_play */
    CHUCKOLA_GAME_PAUSED, /* START goes back to playing */
    CHUCKOLA_GAME_FADE_OUT,
    CHUCKOLA_GAME_EXIT
};

/* ChuckolaGame.flags */
#define CHUCKOLA_GAME_FIRST_TIME 0x01 /* one more text before the menu */
#define CHUCKOLA_GAME_RECORD_SET 0x02 /* the player has beaten the first record before: the short menu */
#define CHUCKOLA_GAME_HOLD 0x04 /* the tutorial holds the objects still */
#define CHUCKOLA_GAME_SHOW_SCORE 0x08
#define CHUCKOLA_GAME_OFFER_TUTORIAL 0x10 /* the menu's cursor starts on the tutorial */

/* The task of the ring game (chuckola_game_init, chuckola_game_step, chuckola_game_destroy). */
struct ChuckolaGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct ChuckolaPair *pair;
    void *field; /* argument of chuckola_pair_step, not used */
    struct Banner *banner;
    struct MiniDrawTask *drawTask;
    struct Scroller *view;
    u8 filler34[0x38 - 0x34];
    struct DialogWindow *window;
    struct TimeBar *timeBar;
    struct Chuckorok *chuckoroks[CHUCKOROKS]; /* of the tutorial */
    struct NumberLabel *scoreLabel;
    struct Timer wait; /* of the fades and of the score label */
    s16 scroll[0x100][2]; /* BG3 HBlank scroll rows (x, y) for start_hblank_scroll_dma (gHBlankScrollRows) */
    u32 stage; /* enum ChuckolaGameStage */
    u32 step; /* within the stage */
    s32 stepTime; /* frames counted in the current step */
    s32 turn; /* of the ring of enemies, 1/256 */
    s32 record; /* at least 20; kept in var 0x1CE1 */
    s32 bestScore; /* of this visit, at least 20; kept in var 0x1CDB */
    u32 wavePhase; /* advanced by chuckola_game_draw */
    u32 flags; /* RING_GAME_* */
};

extern const struct MiniObjClass gClassChuckolaBro[];

static inline struct ChuckolaBro *chuckola_bro_init_inline(struct ChuckolaBro *obj, u32 kind, s32 distance,
                                                           u32 index)
{
    mini_obj_init(&obj->base, kind);
    obj->base.vtable = gClassChuckolaBro;
    obj->flags = 0;
    obj->hitTime = 0;
    obj->index = index;
    obj->sine = 0;
    obj->cosine = 0x100;
    obj->distance = distance;
    return obj;
}

/* Places one child of an object group: at the group's center (x, y, z) moved by the child's
   (-offX, +offY) times its scale, with its sprite turned to angle (a byte, stored as angle << 8).
   While the child's counter runs down it plays animation anim + 1 (mode 4) and blinks, hidden
   every other 2 frames, and is shown again once the counter ends. Otherwise, when mode differs
   from mode58, it plays animation anim (in mode 0 with bit 4 of the sprite's attr12 set). */
void chuckola_bro_place(struct ChuckolaBro *obj, u32 mode, u32 angle, struct Vec3 *center, u32 anim)
{
    s32 distance = obj->distance;
    s32 left;
    u32 angle_byte;

    obj->base.pos.x = center->x - distance * obj->cosine;
    obj->base.pos.z = center->z + distance * obj->sine;
    angle_byte = angle & 0xFF;
    obj->base.sprite->rotation = angle_byte << 8;
    if (obj->hitTime != 0)
    {
        if (obj->base.anim != 4)
        {
            obj->base.anim = 4;
            sprite_set_anim(obj->base.sprite, anim + 1, 0, NULL, 0);
        }
        // blink: hidden while bit 1 of the hitTime is set
        if ((obj->hitTime >> 1) & 1)
        {
            mini_obj_hide(&obj->base);
        }
        else
        {
            mini_obj_show(&obj->base);
        }
        left = (u16)obj->hitTime - 1;
        obj->hitTime = left;
        if ((left << 16) <= 0)
        {
            obj->hitTime = 0;
            mini_obj_show(&obj->base);
        }
    }
    else if (mode != obj->base.prevAnim)
    {
        sprite_set_anim(obj->base.sprite, anim, 0, NULL, 0);
        obj->base.anim = mode;
        if (mode == 0)
        {
            u8 attr = obj->base.sprite->flags.byte;

            obj->base.sprite->flags.byte = attr | 0x10;
        }
    }
}

extern const u8 gHeapTagChuckolaMario[];
extern const u8 gHeapTagChuckolaLuigi[];
extern const u8 gHeapTagChuckolaLine[];
extern const u8 gHeapTagChuckolaBarrier[];

/* Sets up an object group at (x, y, z) facing +X: its ends are zeroed, objA..objC are the three
 * sprites (objA and objB are the ends, objC the middle), and objD and objE are the two followers,
 * each released until chuckola_pair_place shows it. */
struct ChuckolaPair *chuckola_pair_init(struct ChuckolaPair *group, struct MiniObjList *objList, s32 x, s32 y,
                                        s32 z)
{
    const u8 *followerTag = gHeapTagChuckolaBarrier;

    group->mode = PAIR_NO_INPUT;
    group->sine = 0;
    group->angle = 0;
    group->cosine = 0x100;
    triple_set(&group->pos, x, y, z);
    triple_set(&group->step, 0, 0, 0);
    triple_set(&group->lineStart, 0, 0, 0);
    triple_set(&group->lineEnd, 0, 0, 0);
    group->score = 0;
    group->catchable = 0;
    group->turnSpeed = 0x10;
    group->bros[0] = chuckola_bro_init_inline(
        heap_new(sizeof(struct ChuckolaBro), 0, gHeapTagChuckolaMario, 0), 0, -18, 0);
    mini_obj_list_append(objList, &group->bros[0]->base);
    group->bros[1] =
        chuckola_bro_init_inline(heap_new(sizeof(struct ChuckolaBro), 0, gHeapTagChuckolaLuigi, 0), 1, 18, 1);
    mini_obj_list_append(objList, &group->bros[1]->base);
    group->line = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagChuckolaLine, 0), 2);
    mini_obj_list_append(objList, group->line);
    mini_obj_create_sprite(group->line, 4, 0x5006, 0, 0, 2);
    group->line->sprite->flags.bits.hold = 1;
    mini_obj_create_sprite(&group->bros[0]->base, 4, 0x5006, 0, 1, 2);
    group->bros[0]->base.sprite->flags.bits.hold = 1;
    do
    {
        group->barriers[0] = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, followerTag, 0), 7);
        mini_obj_list_append(objList, group->barriers[0]);
        mini_obj_create_sprite(group->barriers[0], 4, 0x5006, 0, 10, 2);
        mini_obj_hide(group->barriers[0]);
        mini_obj_create_sprite(&group->bros[1]->base, 4, 0x5006, 0, 3, 2);
        group->bros[1]->base.sprite->flags.bits.hold = 1;
        group->barriers[1] = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, followerTag, 0), 7);
        mini_obj_list_append(objList, group->barriers[1]);
        mini_obj_create_sprite(group->barriers[1], 4, 0x5006, 0, 10, 2);
        mini_obj_hide(group->barriers[1]);
    } while (0);
    chuckola_pair_place(group, 0);
    return group;
}

/* Lays out the pair around its middle: places the two players with chuckola_bro_place, puts each
 * loadedMarks sprite on its player and shows it only while he has a shot to fire, turns the
 * middle object to the pair's angle, and stores the two end points of the line between them. */
void chuckola_pair_place(struct ChuckolaPair *group, u32 mode)
{
    u32 loadedBit = CHUCKOLA_BRO_BARRIER;
    s32 side;
    s32 offX;
    s32 offZ;
    s32 centerX;
    s32 centerZ;

    for (side = 0; side < 2; side++)
    {
        chuckola_bro_place(group->bros[side], mode, group->angle + 0x80, &group->pos, side * 2 + 1);
        triple_copy(&group->barriers[side]->pos, &group->bros[side]->base.pos);
        if ((group->bros[side]->flags & loadedBit) != 0)
            mini_obj_show(group->barriers[side]);
        else
            mini_obj_hide(group->barriers[side]);
    }
    triple_copy(&group->line->pos, &group->pos);
    group->line->sprite->rotation = group->angle << 8;
    offX = group->cosine * 18;
    centerX = group->pos.x;
    group->lineStart.x = centerX - offX;
    offZ = group->sine * 18;
    centerZ = group->pos.z;
    group->lineStart.z = centerZ + offZ;
    group->lineEnd.x = centerX + offX;
    group->lineEnd.z = centerZ - offZ;
}

extern const struct MiniObjClass gClassChuckolaRock[];
extern const struct MiniObjClass gClassChuckorok[];
extern const u8 gChuckorokWaitScript[];
extern const s16 gChuckolaDirectionSteps[];
extern const u8 gHeapTagChuckolaRock[];

extern const struct TaskClass gClassChuckolaGame[];
extern const u8 gHeapTagTimeBarGoal[];
extern const s16 gCounterSpriteRecordByLang[];

extern const u8 gHeapTagChuckolaTrail[];

/* Tests a flag bit of a part's flag halfword. */
static inline u32 bro_has_flag(struct ChuckolaBro *p, u16 mask)
{
    return p->flags & mask;
}

/* Sets flag bits of a part's flag halfword. */
static inline void bro_set_flag(struct ChuckolaBro *p, u16 mask)
{
    p->flags |= mask;
}

/* Plays sound `id` at the current volume. */
static inline void play_sound_default(u32 id)
{
    play_sound(id, -1);
}

/* Clears flag bits of a part's flag halfword. */
static inline void bro_clear_flag(struct ChuckolaBro *p, u32 mask)
{
    p->flags &= ~mask;
}

/* One frame of the player-steered part pair: unless input is locked (unk50), the d-pad gives this
   frame's step (gChuckolaDirectionSteps), A/B turn the pair (by 2, or by 4 on their own while a part's
   counter runs), and a new R or L press fires a projectile from the first or second part when it
   is active. Then the angle's sine/cosine go to both parts, the pair is moved and clamped to the
   region, the parts' scripts run and chuckola_pair_place lays them out (moved: anything changed). */
void chuckola_pair_step(struct ChuckolaPair *obj, void *region, struct MiniObjList *list)
{
    s32 i;
    struct KeyRecord *keys = &gSys.keys[0];
    u32 moved;
    s32 stepY;
    u32 turn;
    s32 stepX;
    u32 dpad;
    struct ChuckolaRock *proj;
    struct ChuckolaBro *partA;
    struct ChuckolaBro *partB;
    s32 sinValue;
    s32 cosValue;

    moved = 0;
    turn = 0;
    stepY = 0;
    stepX = 0;
    if (obj->mode == PAIR_PLAY)
    {
        if ((keys->held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) != 0)
        {
            dpad = (keys->held >> 4) & 0xF;
            stepX = gChuckolaDirectionSteps[dpad << 1];
            stepY = (gChuckolaDirectionSteps + 1)[dpad << 1];
        }
        if (obj->bros[0]->hitTime + obj->bros[1]->hitTime > 0)
        {
            if (obj->bros[0]->hitTime != 0)
            {
                turn = 4;
            }
            if (obj->bros[1]->hitTime != 0)
            {
                turn -= 4;
            }
        }
        else
        {
            if ((keys->held & B_BUTTON) != 0)
            {
                turn = 2;
            }
            if ((keys->held & A_BUTTON) != 0)
            {
                turn -= 2;
            }
        }
        if (stepX != 0 || stepY != 0 || turn != 0)
        {
            moved = 1;
        }
        if ((keys->pressed & R_BUTTON) && bro_has_flag(obj->bros[0], CHUCKOLA_BRO_BARRIER))
        {
            proj = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &obj->bros[0]->base.pos, &obj->pos, ROCK_THROWN);
            mini_obj_list_append(list, &proj->base);
            chuckola_rock_fire(proj, obj->bros[0]);
        }
        else if ((keys->pressed & L_BUTTON) && bro_has_flag(obj->bros[1], CHUCKOLA_BRO_BARRIER))
        {
            proj = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &obj->bros[1]->base.pos, &obj->pos, ROCK_THROWN);
            mini_obj_list_append(list, &proj->base);
            chuckola_rock_fire(proj, obj->bros[1]);
        }
    }
    obj->angle = (obj->angle + turn) & 0xFF;
    partA = obj->bros[0];
    partB = obj->bros[1];
    sinValue = gSineTable[obj->angle & 0xFF] / 0x40;
    obj->sine = sinValue;
    partB->sine = sinValue;
    partA->sine = sinValue;
    cosValue = gCosineTable[obj->angle & 0xFF] / 0x40;
    obj->cosine = cosValue;
    partB->cosine = cosValue;
    partA->cosine = cosValue;
    obj->step.x = stepX;
    obj->step.z = stepY;
    chuckola_field_keep_inside(region, &obj->pos, &obj->step);
    for (i = 0; i < 2; i++)
    {
        mini_obj_keep_frame(&obj->bros[i]->base);
        mini_obj_run_script(&obj->bros[i]->base);
    }
    chuckola_pair_place(obj, moved);
}

/* Sets up a shot (class Ebb8) at src aimed at dst, with 120 frames to live. A player shot
 * (fromPlayer != 0) uses sprite 7, flies at 9/8 of a unit per frame and starts one step ahead
 * of src; an enemy shot uses sprite 9 and flies at 13/16 of a unit. Returns obj. */
struct ChuckolaRock *chuckola_rock_init(struct ChuckolaRock *obj, struct Vec3 *src, struct Vec3 *dst,
                                        u32 kind)
{
    u32 angle;
    s32 sinValue;
    s32 cosValue;

    mini_obj_init(&obj->base, CHUCKOLA_OBJ_ROCK);
    obj->base.vtable = gClassChuckolaRock;
    angle = arc_tan2((dst->x - src->x) >> 8, (dst->z - src->z) >> 8) >> 8;
    obj->angle = angle;
    sinValue = gSineTable[angle] / 0x40;
    cosValue = gCosineTable[angle] / 0x40;
    obj->velocity.y = 0;
    obj->time = ROCK_LIFETIME;
    if (kind != ROCK_BARRIER_MUSHROOM)
    {
        mini_obj_create_sprite(&obj->base, 4, 0x5006, 0, 7, 2);
        obj->state = ROCK_THROWN;
        obj->velocity.x = (cosValue * 9) >> 3;
        obj->velocity.z = (sinValue * 9) >> 3;
        mini_obj_set_pos(&obj->base, src->x + obj->velocity.x, 0, src->z + obj->velocity.z);
    }
    else
    {
        mini_obj_create_sprite(&obj->base, 4, 0x5006, 0, 9, 2);
        obj->state = ROCK_BARRIER_MUSHROOM;
        obj->velocity.x = (cosValue * 0xD0) >> 8;
        obj->velocity.z = (sinValue * 0xD0) >> 8;
    }
    return obj;
}

/* One frame of a shot: moves it, then by state. Enemy shots (ROCK_BARRIER_MUSHROOM) check the pair's two parts;
   player shots (ROCK_THROWN) bounce off the pair's line and turn into ROCK_BOUNCED, which hits orbiters
   (ROCK_FIRED uses a wider hit radius). The shot then fades (ROCK_VANISH, ROCK_FADE) or stops on a
   hit (ROCK_HIT, ROCK_HIT_FADE), and is unlinked from the orbiter list when it is done. */
void chuckola_rock_step(struct ChuckolaRock *shot, struct ChuckolaPair *pair, struct MiniObjList *objs)
{
    struct Chuckorok *orbiter;
    s32 dx;
    s32 dy;
    s32 distSq;
    s32 relX;
    s32 relY;
    s32 proj;
    s32 cross;
    s32 dist;
    s32 insideSegment;

    triple_add(&shot->base.pos, &shot->velocity);
    switch (shot->state)
    {
    case ROCK_BARRIER_MUSHROOM:
        if (!chuckola_rock_try_catch(shot, pair->bros[0]))
            chuckola_rock_try_catch(shot, pair->bros[1]);
        if (--shot->time <= 0)
            shot->state = ROCK_VANISH;
        break;
    case ROCK_THROWN:
        dx = (pair->lineEnd.x - pair->lineStart.x) >> 8;
        dy = (pair->lineEnd.z - pair->lineStart.z) >> 8;
        distSq = dx * dx + dy * dy;
        relX = (shot->base.pos.x - pair->lineStart.x) >> 8;
        relY = (shot->base.pos.z - pair->lineStart.z) >> 8;
        proj = relX * dx + relY * dy;
        if (distSq < proj)
        {
            relX = (pair->lineEnd.x - shot->base.pos.x) >> 8;
            relY = (pair->lineEnd.z - shot->base.pos.z) >> 8;
            proj = relX * dx + relY * dy;
        }
        if (proj < 0)
        {
            dist = SQRT(relX * relX + relY * relY);
            insideSegment = 0;
        }
        else
        {
            dist = DIV((cross = relX * dy - relY * dx) < 0 ? -cross : cross, SQRT(distSq));
            insideSegment = 1;
        }
        if (dist <= 3)
        {
            play_sound(0x36, -1);
            shot->time = ROCK_LIFETIME;
            sprite_set_anim(shot->base.sprite, 8, 0, NULL, 0);
            sprite_set_anim(pair->line->sprite, 0, 0, NULL, 0);
            pair->line->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            dx = pair->lineEnd.x - pair->lineStart.x;
            dy = pair->lineEnd.z - pair->lineStart.z;
            proj = DIV((shot->velocity.x * dx + shot->velocity.z * dy) << 4, (dx * dx + dy * dy) >> 8);
            dx = (((dx * proj) >> 12) - shot->velocity.x) << 1;
            dy = (((dy * proj) >> 12) - shot->velocity.z) << 1;
            if (insideSegment)
            {
                shot->velocity.x += dx;
                shot->velocity.z += dy;
            }
            else
            {
                shot->velocity.x = -shot->velocity.x;
                shot->velocity.z = -shot->velocity.z;
            }
            shot->velocity.x += pair->step.x >> 1;
            shot->velocity.z += pair->step.z >> 1;
            shot->state = ROCK_BOUNCED;
        }
        else if (dist <= 6)
        {
            if (!chuckola_rock_touches(shot, pair->bros[0]))
                chuckola_rock_touches(shot, pair->bros[1]);
        }
        if (--shot->time <= 0)
            shot->state = ROCK_VANISH;
        break;
    case ROCK_BOUNCED:
        for (orbiter = (struct Chuckorok *)objs->head; orbiter != NULL;
             orbiter = (struct Chuckorok *)orbiter->base.next)
        {
            if (orbiter->base.kind == CHUCKOLA_OBJ_CHUCKOROK)
            {
                dx = (shot->base.pos.x - orbiter->base.pos.x) >> 8;
                dy = (shot->base.pos.z - orbiter->base.pos.z) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 10 * 10)
                    {
                        orbiter->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                        orbiter->state = CHUCKOROK_HIT;
                        shot->time = ROCK_LIFETIME;
                        shot->state = ROCK_HIT;
                        break;
                    }
                }
                else if (distSq < 18 * 18)
                {
                    orbiter->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                    orbiter->state = CHUCKOROK_HIT;
                    shot->time = ROCK_LIFETIME;
                    shot->state = ROCK_HIT;
                    break;
                }
            }
        }
        if (--shot->time <= 0)
            shot->state = ROCK_VANISH;
        break;
    case ROCK_FIRED:
        for (orbiter = (struct Chuckorok *)objs->head; orbiter != NULL;
             orbiter = (struct Chuckorok *)orbiter->base.next)
        {
            if (orbiter->base.kind == CHUCKOLA_OBJ_CHUCKOROK)
            {
                dx = (shot->base.pos.x - orbiter->base.pos.x) >> 8;
                dy = (shot->base.pos.z - orbiter->base.pos.z) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 12 * 12)
                    {
                        orbiter->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                        orbiter->state = CHUCKOROK_HIT;
                        shot->time = ROCK_LIFETIME;
                        shot->state = ROCK_HIT;
                        break;
                    }
                }
                else if (distSq < 24 * 24)
                {
                    orbiter->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                    orbiter->state = CHUCKOROK_HIT;
                    shot->time = ROCK_LIFETIME;
                    shot->state = ROCK_HIT;
                    break;
                }
            }
        }
        if (--shot->time <= 0)
            shot->state = ROCK_VANISH;
        break;
    case ROCK_VANISH:
        shot->time = 0;
        shot->state = ROCK_FADE;
    case ROCK_FADE:
        if (++shot->time > 9)
        {
            mini_obj_list_unlink(objs, &shot->base);
            if (shot != NULL)
                MINI_OBJ_DELETE(&shot->base);
            return;
        }
        shot->base.sprite->scaleX = shot->base.sprite->scaleY = smoothstep_lerp(0x100, 0x10, 10, shot->time);
        break;
    case ROCK_HIT:
        shot->velocity.z = 0;
        shot->velocity.x = 0;
        shot->time = 0;
        shot->state = ROCK_HIT_FADE;
    case ROCK_HIT_FADE:
        if (++shot->time > 19)
        {
            mini_obj_list_unlink(objs, &shot->base);
            if (shot != NULL)
                MINI_OBJ_DELETE(&shot->base);
            return;
        }
        shot->base.sprite->scaleX = shot->base.sprite->scaleY = smoothstep_lerp(0x200, 0x10, 20, shot->time);
        break;
    }
}

/*
 * A shot against a grid part. If the part is not cooling down (ctr6E == 0) and the shot is within range, the
 * contact counts: flag 1 on the part reflects the shot (sound 0x4C, it flies off at the part's angle, state 3);
 * with neither flag 1 nor 2 the part is hit (slot 0x50, cooldown 0x3C, flag 8, state 6). Returns 1 on contact.
 */
u8 chuckola_rock_touches(struct ChuckolaRock *shot, struct ChuckolaBro *target)
{
    s32 dx;
    s32 dy;
    s32 distance;

    if (target->hitTime == 0)
    {
        dx = shot->base.pos.x - target->base.pos.x;
        dy = shot->base.pos.z - target->base.pos.z;
        if ((dx * dx + dy * dy) >> 8 <= 0x30FF)
        {
            if (!bro_has_flag(target, CHUCKOLA_BRO_BARRIER))
            {
                if (!bro_has_flag(target, CHUCKOLA_BRO_NO_HITS))
                {
                    play_sound(0x50, -1);
                    target->hitTime = 0x3C;
                    bro_set_flag(target, CHUCKOLA_BRO_HIT);
                    shot->state = ROCK_HIT;
                }
            }
            else
            {
                bro_clear_flag(target, CHUCKOLA_BRO_BARRIER);
                play_sound_default(0x4C);
                shot->time = ROCK_LIFETIME;
                sprite_set_anim(shot->base.sprite, 0xB, 0, NULL, 0);
                distance = target->distance;
                shot->velocity.x = -distance * (target->cosine >> 3);
                shot->velocity.z = distance * (target->sine >> 3);
                shot->state = ROCK_FIRED;
            }
            return 1;
        }
    }
    return 0;
}

// Sets up an orbiter (class Eba8) circling (centerX, centerY) on an ellipse with radii radiusX,
// radiusY at the given angle: it starts at twice the radius and moves onto its orbit over
// moveTime + 60 frames, at double size, in the CHUCKOROK_APPEAR state.
struct Chuckorok *chuckorok_init(struct Chuckorok *obj, s32 centerX, s32 centerZ, s32 angle, u32 radiusX,
                                 u32 radiusZ, s32 moveTime)
{
    u8 one = 1;
    s32 orbitX;
    s32 orbitY;
    s32 startX;
    s32 startY;
    struct Sprite *sprite;

    mini_obj_init(&obj->base, CHUCKOLA_OBJ_CHUCKOROK);
    obj->base.vtable = gClassChuckorok;
    mini_obj_create_sprite(&obj->base, 4, 0x5006, 0, 5, 2);
    obj->base.sprite->flags.bits.hold = 1;
    sprite = obj->base.sprite;
    sprite->scaleY = 0x200;
    sprite->scaleX = 0x200;
    obj->stateTimer = 0;
    obj->hitTimer = 0;
    obj->angle = angle;
    obj->baseAngle = angle;
    obj->radiusX = radiusX;
    obj->radiusZ = radiusZ;
    obj->flags = 0;
    obj->hits = 0;
    obj->idleTime = rand_scaled(0, 0x80);
    triple_set(&obj->center, centerX, 0, centerZ);
    startX = centerX + (((gSineTable[angle & 0xFF] / 0x40) * radiusX) << 1);
    startY = (((gCosineTable[angle & 0xFF] / 0x40) * radiusZ) << 1) + centerZ;
    mini_obj_set_pos(&obj->base, startX, 0, startY);
    orbitX = centerX + (gSineTable[angle & 0xFF] / 0x40) * radiusX;
    orbitY = (gCosineTable[angle & 0xFF] / 0x40) * radiusZ + centerZ;
    mini_obj_move_to(&obj->base, orbitX, 0, orbitY, moveTime + 60, one);
    mini_obj_set_script(&obj->base, gChuckorokWaitScript);
    obj->state = CHUCKOROK_APPEAR;
    return obj;
}

// Per-frame update of an orbiter: runs its state machine (appear, orbit, charge and
// fire at shotTarget, get hit and knocked out, reappear, fade out when the hub ends)
// and turns its sprite to face the hub. Returns 1 while it is orbiting, 0 otherwise
// (also when it destroyed itself).
u8 chuckorok_step(struct Chuckorok *obj, struct ChuckolaPair *pair, u32 turn, struct MiniObjList *list)
{
    struct ChuckolaRock *proj;
    struct Sprite *sprite;
    struct MiniObj *trail;
    u32 pairMode;
    s32 scale;
    u8 zeroFlag = 0;
    u8 oneFlag = 1;

    obj->angle = (turn + obj->baseAngle) & 0xFF;
    mini_obj_keep_frame(&obj->base);
    mini_obj_run_script(&obj->base);
    switch (obj->state)
    {
    case CHUCKOROK_APPEAR:
        if (mini_obj_is_done(&obj->base))
        {
            play_sound(0x120, -1);
            obj->base.kind = CHUCKOLA_OBJ_CHUCKOROK;
            obj->state = CHUCKOROK_ORBIT;
            sprite = obj->base.sprite;
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
        }
        else
        {
            scale = smoothstep_lerp(0x200, 0x100, 60, obj->stateTimer);
            sprite = obj->base.sprite;
            sprite->scaleY = scale;
            sprite->scaleX = scale;
            obj->stateTimer++;
        }
        break;
    case CHUCKOROK_ORBIT:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            obj->state = CHUCKOROK_FADE_OUT;
            obj->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
        }
        else if (pairMode != PAIR_ENEMIES_STOP)
        {
            obj->idleTime++;
            chuckorok_orbit(obj);
        }
        break;
    case CHUCKOROK_CHARGE:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            mini_obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        if (pairMode != PAIR_ENEMIES_STOP)
            chuckorok_orbit(obj);
        if (++obj->stateTimer > 29)
        {
            proj = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &obj->base.pos, obj->shotTarget, obj->shotKind);
            mini_obj_list_append(list, &proj->base);
            if (obj->hits > 1)
            {
                mini_obj_set_pos(&proj->base, obj->base.pos.x + (proj->velocity.x << 3), 0,
                                 obj->base.pos.z + (proj->velocity.z << 3));
                sprite_set_anim(obj->base.sprite, 0x11, 0, NULL, 0);
            }
            else
            {
                mini_obj_set_pos(&proj->base, obj->base.pos.x + (proj->velocity.x << 4), 0,
                                 obj->base.pos.z + (proj->velocity.z << 4));
                sprite_set_anim(obj->base.sprite, 5, 0, NULL, 0);
            }
            obj->base.sprite->flags.bits.mode = ANIM_HOLD_LAST;
            obj->state = CHUCKOROK_THROWN;
        }
        break;
    case CHUCKOROK_THROWN:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            mini_obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        if (pairMode != PAIR_ENEMIES_STOP)
            chuckorok_orbit(obj);
        if (obj->base.sprite->flags.byte & 0x10)
        {
            obj->idleTime = rand_scaled(0, 0x80);
            if (obj->hits > 1)
                sprite_set_anim(obj->base.sprite, 0x11, 0, NULL, 0);
            else
                sprite_set_anim(obj->base.sprite, 5, 0, NULL, 0);
            obj->base.sprite->flags.bits.hold = 1;
            obj->state = CHUCKOROK_ORBIT;
        }
        break;
    case CHUCKOROK_HIT:
        play_sound(0x40, -1);
        pair->turnSpeed = -pair->turnSpeed;
        pair->score++;
        pair->catchable++;
        if (obj->hits > 1)
            sprite_set_anim(obj->base.sprite, 0x12, 0, NULL, 0);
        else
            sprite_set_anim(obj->base.sprite, 6, 0, NULL, 0);
        // Fly out to twice the orbit's radius over 60 frames.
        mini_obj_move_to(
            &obj->base, obj->center.x + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
            obj->center.z + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusZ) << 1), 60, zeroFlag);
        obj->state = CHUCKOROK_KNOCKED;
        obj->hits++;
        /* fall through */
    case CHUCKOROK_KNOCKED:
        if (++obj->hitTimer > 59)
        {
            obj->stateTimer = 0;
            mini_obj_hide(&obj->base);
            obj->state = CHUCKOROK_GONE;
        }
        else if ((obj->hitTimer & 7) == 1)
        {
            trail = heap_new(sizeof(struct MiniObj), 1, gHeapTagChuckolaTrail, 0);
            mini_obj_list_append(list, chuckola_trail_init(trail, &obj->base.pos,
                                                           (gSineTable[obj->angle & 0xFF] / 0x40) << 3,
                                                           (gCosineTable[obj->angle & 0xFF] / 0x40) << 3));
        }
        break;
    case CHUCKOROK_FADE_OUT:
        if (++obj->hitTimer > 59)
        {
            mini_obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        scale = smoothstep_lerp(0x100, 0x10, 60, obj->hitTimer);
        sprite = obj->base.sprite;
        sprite->scaleY = scale;
        sprite->scaleX = scale;
        break;
    case CHUCKOROK_GONE:
        if (pair->mode == PAIR_ENDING)
        {
            mini_obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        if (++obj->stateTimer > 119)
        {
            obj->hitTimer = 0;
            obj->stateTimer = 0;
            obj->state = CHUCKOROK_REAPPEAR;
        }
        break;
    case CHUCKOROK_REAPPEAR:
        if (pair->mode == PAIR_ENDING)
        {
            mini_obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        obj->idleTime = rand_scaled(0, 0x80);
        mini_obj_show(&obj->base);
        if (obj->hits > 1)
            sprite_set_anim(obj->base.sprite, 0x11, 0, NULL, 0);
        else
            sprite_set_anim(obj->base.sprite, 5, 0, NULL, 0);
        obj->base.sprite->flags.bits.hold = 1;
        // Start at twice the orbit's radius and move back onto it over 60 frames.
        mini_obj_set_pos(&obj->base,
                         obj->center.x + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
                         obj->center.z + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusZ) << 1));
        mini_obj_move_to(&obj->base, obj->center.x + (gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX, 0,
                         obj->center.z + (gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusZ, 60,
                         oneFlag);
        obj->state = CHUCKOROK_APPEAR;
        break;
    }
    obj->base.sprite->rotation =
        arc_tan2(((pair->pos.z - obj->base.pos.z) << 8) >> 16, ((pair->pos.x - obj->base.pos.x) << 8) >> 16);
    if (obj->state == CHUCKOROK_ORBIT)
        return 1;
    return 0;
}

/* Creates the time bar: its icon (animation 0xE) at y 0xA0 and the current language's label at
   x 0xE0, y 0xA0 (positions in 8.8 fixed point), with 0x1C20 frames to fill, and places them. */
struct TimeBar *time_bar_init(struct TimeBar *bar)
{
    bar->icon = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagChuckolaRock, 0), 0);
    mini_obj_create_sprite(bar->icon, 4, 0x5006, 0, 0xE, 2);
    bar->icon->pos.y = 0xA0 << 8;
    bar->label = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagTimeBarGoal, 0), 0);
    mini_obj_create_sprite(bar->label, 4, 0x5006, 0, gCounterSpriteRecordByLang[gSys.lang], 2);
    bar->label->pos.x = 0xE0 << 8;
    bar->label->pos.y = 0xA0 << 8;
    bar->boostFrames = 0;
    bar->elapsed = 0;
    bar->limit = 0x1C20; /* 2 minutes at 60 frames a second */
    time_bar_step(bar);
    return bar;
}

/* One frame of the time bar (see time_bar_init): until it is full, time runs on by 4 frames
   while boostFrames last (the icon on its fast animation 0x14), else by 1 (animation 0xE), and the
   icon moves from x 0x10 to 0xE0 with it. Then the icon and the label are placed. */
void time_bar_step(struct TimeBar *bar)
{
    s32 boost;
    s32 elapsed;
    u16 *animMode;
    u16 mode;

    mini_obj_keep_frame(bar->icon);
    elapsed = bar->elapsed;
    if (elapsed < bar->limit)
    {
        boost = bar->boostFrames;
        if (boost != 0)
        {
            bar->boostFrames = boost - 1;
            bar->elapsed = elapsed + 4;
            animMode = &bar->icon->anim;
            boost = 1;
        }
        else
        {
            bar->elapsed = elapsed + 1;
            animMode = &bar->icon->anim;
        }
        // 1 while boosted, else 0
        *animMode = boost;
        bar->icon->pos.x = lerp_step(0x1000, 0xE000, bar->limit, bar->elapsed);
    }
    else
    {
        bar->icon->anim = 0;
    }
    if (bar->icon->anim != bar->icon->prevAnim)
    {
        mode = bar->icon->anim;
        switch (mode)
        {
        case 0:
            sprite_set_anim(bar->icon->sprite, 0xE, 0, NULL, mode);
            break;
        case 1:
            sprite_set_anim(bar->icon->sprite, 0x14, 0, NULL, 0);
            break;
        }
    }
    mini_obj_place_sprites(bar->icon, 0, 0);
    bar->icon->sprite->depth = 0;
    mini_obj_place_sprites(bar->label, 0, 0);
    bar->label->sprite->depth = 4;
}

void chuckola_field_keep_inside(void *unused, struct Vec3 *pos, struct Vec3 *vel)
{
    s32 retried;
    s32 x, y;
    s32 dx, dy;
    s32 d;

    retried = 0;
    for (;;)
    {
        x = pos->x + vel->x;
        y = pos->z + vel->z;
        if (vel->x < 0 && vel->z == 0)
        {
            if (y <= 0x6FFF)
            {
                if (x <= 0x6FFF)
                {
                    dx = x - 0x5800;
                    dy = pos->z - 0x5800;
                    if (dx + dy <= 0x17FE)
                    {
                        if (retried != 0)
                        {
                            x = 0x6FFF - dy;
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[20];
                            vel->z = gChuckolaDirectionSteps[21];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y > 0x8FFF && x <= 0x6FFF)
            {
                dx = x - 0x5800;
                d = 0x9000;
                dy = pos->z - d;
                if (pos->z < -0x9000)
                    d = 0;
                if (dx < dy)
                {
                    if (retried != 0)
                    {
                        x = pos->z - 0x3800;
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[12];
                        vel->z = gChuckolaDirectionSteps[13];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x > 0 && vel->z == 0)
        {
            if (y <= 0x6FFF)
            {
                if (x > 0x8FFF)
                {
                    dx = x - 0x9000;
                    dy = y - 0x5800;
                    if (dx > dy)
                    {
                        if (retried != 0)
                        {
                            x = y + 0x3800;
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[18];
                            vel->z = gChuckolaDirectionSteps[19];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y > 0x8FFF && x > 0x8FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x9000;
                if (dx + dy > 0x17FF)
                {
                    if (retried != 0)
                    {
                        x = 0xA7FF - dy;
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[10];
                        vel->z = gChuckolaDirectionSteps[11];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z < 0 && vel->x == 0)
        {
            if (x <= 0x6FFF)
            {
                if (y <= 0x6FFF)
                {
                    dx = x - 0x5800;
                    dy = y - 0x5800;
                    if (dx + dy <= 0x17FE)
                    {
                        if (retried != 0)
                        {
                            y = 0x6FFF - dx;
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[10];
                            vel->z = gChuckolaDirectionSteps[11];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x > 0x8FFF && y <= 0x6FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x5800;
                if (dx > dy)
                {
                    if (retried != 0)
                    {
                        y = x - 0x3800;
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[12];
                        vel->z = gChuckolaDirectionSteps[13];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z > 0 && vel->x == 0)
        {
            if (x <= 0x6FFF)
            {
                if (y > 0x8FFF)
                {
                    dx = x - 0x5800;
                    dy = y - 0x9000;
                    if (dx < dy)
                    {
                        if (retried != 0)
                        {
                            y = x + 0x3800;
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[18];
                            vel->z = gChuckolaDirectionSteps[19];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x > 0x8FFF && y > 0x8FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x9000;
                if (dx + dy > 0x17FF)
                {
                    if (retried != 0)
                    {
                        y = 0xA7FF - dx;
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[20];
                        vel->z = gChuckolaDirectionSteps[21];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x < 0 && vel->z < 0)
        {
            if (x <= 0x6FFF && y <= 0x6FFF)
            {
                dx = x - 0x5800;
                dy = y - 0x5800;
                if (dx + dy <= 0x17FE)
                {
                    d = ((0x17FF - dy - dx) >> 1) + 0x5800;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x > 0 && vel->z > 0)
        {
            if (x > 0x8FFF && y > 0x8FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x9000;
                if (dx + dy > 0x17FF)
                {
                    d = ((0x17FF - dy - dx) >> 1) + 0x9000;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x < 0 && vel->z > 0)
        {
            if (x <= 0x6FFF && y > 0x8FFF)
            {
                dx = x - 0x5800;
                dy = y - 0x9000;
                if (dx < dy)
                {
                    d = ((dy - dx) >> 1) + dx;
                    x = d + 0x5800;
                    y = d + 0x9000;
                }
            }
        }
        else if (vel->x > 0 && vel->z < 0)
        {
            if (x > 0x8FFF && y <= 0x6FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x5800;
                if (dx > dy)
                {
                    d = ((dx - dy) >> 1) + dy;
                    x = d + 0x9000;
                    y = d + 0x5800;
                }
            }
        }
        break;
    }
    if (x < 0x5800)
        x = 0x5800;
    if (x > 0xA7FF)
        x = 0xA7FF;
    if (y < 0x5800)
        y = 0x5800;
    if (y > 0xA7FF)
        y = 0xA7FF;
    pos->x = x;
    pos->z = y;
}

extern const u8 gHeapTagChuckolaFade[];
extern const u8 gHeapTagChuckolaObjs[];
extern const u8 gHeapTagChuckolaWindow[];
extern const u8 gHeapTagChuckolaDrawTask[];
extern const struct TaskClass gClassChuckolaDrawTask[];
extern const u8 gHeapTagChuckolaBanner[];
extern const u8 gHeapTagChuckolaField[];
extern const u8 gHeapTagChuckolaTimeBar[];
extern const u8 gHeapTagChuckolaScore[];
extern const u8 gHeapTagChuckolaPair[];
extern const u8 gChuckolaTiles[];
extern const u8 gChuckolaFieldMap[];
extern const u8 gChuckolaFloorMap[];
extern const u8 gChuckolaPalettesBright[];
extern const u8 gChuckolaPalettes[];
extern void *gHBlankScrollRows;

struct ChuckolaGame *chuckola_game_init(struct ChuckolaGame *screen, u8 prio, const u8 *tag)
{
    u16 slots;
    struct MiniDrawTask *task;
    vu16 *reg;
    u16 winPrio;
    s32 i;

    task_insert(&screen->task, prio, tag);
    screen->task.vtable = gClassChuckolaGame;
    timer_init_default(&screen->wait);
    timer_set(&screen->wait, 0x20);
    fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagChuckolaFade, 0), 8, gHeapTagChuckolaFade,
                     FADE_FROM_BLACK, 0x20);
    screen->stage = CHUCKOLA_GAME_START;
    screen->step = 0;
    screen->stepTime = 0;
    screen->record = 0;
    screen->flags = 0;
    screen->wavePhase = 0;
    screen->turn = 0;
    screen->bestScore = 20;
    game_flag_set(0x1EB, 0);
    write_var(0x1CDB, 0);
    screen->record = read_var(0x1CE1);
    if (screen->record < 20)
        screen->record = 20;
    if (!game_flag_get(0x1EE))
    {
        game_flag_set(0x1EE, 1);
        screen->flags |= CHUCKOLA_GAME_OFFER_TUTORIAL | CHUCKOLA_GAME_FIRST_TIME;
    }
    if (game_flag_get(0x1EF))
        screen->flags |= CHUCKOLA_GAME_RECORD_SET;
    sprite_load_tiles(4, 0x5006, -1, 1);
    sprite_load_tile_map(4, 0x5006, -1, 1);
    obj_palettes_load(4, 0x5006, 0, 0, 0, &slots, -1);
    sprite_load_tiles(3, 0x415A, -1, 1);
    sprite_load_tile_map(3, 0x415A, -1, 1);
    obj_palettes_load(3, 0x40CF, 0, 0, 0, &slots, -1);
    screen->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagChuckolaObjs, 0));
    {
        struct DialogWindow *window =
            dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagChuckolaWindow, 0), 1, 2, 0x17, 0xD);
        screen->window = window;
        winPrio = 0x6F;
        window->soundId = winPrio;
    }
    task = heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagChuckolaDrawTask, 0);
    task_insert(&task->task, 8, gHeapTagChuckolaDrawTask);
    task->task.vtable = gClassChuckolaDrawTask;
    task->scrollY = 0;
    task->scrollX = 0;
    screen->drawTask = task;
    task->task.parent = &screen->task;
    screen->banner = banner_init(heap_new(sizeof(struct Banner), 0, gHeapTagChuckolaBanner, 0));
    screen->field = heap_new(4, 0, gHeapTagChuckolaField, 0);
    screen->timeBar = time_bar_init(heap_new(sizeof(struct TimeBar), 0, gHeapTagChuckolaTimeBar, 0));
    screen->scoreLabel = number_label_init(heap_new(sizeof(struct NumberLabel), 0, gHeapTagChuckolaScore, 0));
    vram_load_packed(gChuckolaTiles, (void *)0x06000000);
    vram_load_packed(gChuckolaFieldMap, (void *)0x06007000);
    vram_load_packed(gChuckolaFloorMap, (void *)0x06007800);
    if (gSys.gbPlayer == 1)
        vram_load_packed(gChuckolaPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gChuckolaPalettes, BG_PALETTE(0));
    REG_BUF_BG2CNT = 0x2E02;
    REG_BUF_BG3CNT = 0x2F03;
    REG_BUF_DISPCNT = 0x1E40;
    screen->pair = chuckola_pair_init(heap_new(sizeof(struct ChuckolaPair), 0, gHeapTagChuckolaPair, 0),
                                      screen->objs, 0x8000, 0, 0x8000);
    screen->view = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagChuckolaScore, 0), 4);
    chuckola_game_draw(screen);
    for (i = 0; i < 0x100; i++)
    {
        s32 value;
        s32 sinValue;

        value = gSineTable[(i * 8) & 0xFF];
        if (value < 0)
            value += 0x3F;
        sinValue = value >> 6;
        value = gCosineTable[(i * 8) & 0xFF] / 0x40;
        screen->scroll[i][0] = (value >> 6) + 8;
        screen->scroll[i][1] = (sinValue >> 7) + 0x30;
    }
    gHBlankScrollRows = screen->scroll;
    set_irq_callback(2, start_hblank_scroll_dma);
    reg = BG_PALETTE(0);
    *reg = 0;
    gSys.bgPalDirty = 0xFFFF;
    return screen;
}

/* Destructor of the screen task (chuckola_game_init): stops the HBlank scroll DMA, destroys or frees
 * everything the screen made (tween, controls, groups, counter, region, child task, window, list),
 * then its timer, and removes the task (freeing it when freeMem says so). */
void chuckola_game_destroy(struct ChuckolaGame *screen, u32 freeMem)
{
    struct TimeBar *timeBar;
    struct MiniObjList *objs;
    struct MiniDrawTask *drawTask;

    screen->task.vtable = gClassChuckolaGame;
    set_irq_callback(2, NULL);
    REG_DMA0CNT_H = 0;
    if (screen->view != NULL)
    {
        scroller_destroy(screen->view, 3);
    }
    if (screen->pair != NULL)
    {
        heap_delete(screen->pair);
    }
    if (screen->scoreLabel != NULL)
    {
        number_label_destroy(screen->scoreLabel, 3);
    }
    timeBar = screen->timeBar;
    if (timeBar != NULL)
    {
        if (timeBar->label != NULL)
        {
            MINI_OBJ_DELETE(timeBar->label);
        }
        if (timeBar->icon != NULL)
        {
            MINI_OBJ_DELETE(timeBar->icon);
        }
        heap_delete(timeBar);
    }
    if (screen->field != NULL)
    {
        heap_delete(screen->field);
    }
    if (screen->banner != NULL)
    {
        banner_destroy(screen->banner, 3);
    }
    drawTask = screen->drawTask;
    if (drawTask != NULL)
    {
        task_delete(&drawTask->task);
    }
    if (screen->window != NULL)
    {
        dialog_destroy(screen->window, 3);
    }
    objs = screen->objs;
    if (objs != NULL)
    {
        MINI_OBJ_DELETE(objs);
    }
    minigame_free_sprites();
    task_resume(screen->task.parent);
    timer_destroy(&screen->wait, 2);
    task_remove(&screen->task, freeMem);
}

/* Runs the screen's state machine for a frame: 0 reloads every palette and starts fading in,
 * 1 lets the player steer until the fade-in timer runs out, 2-5 are the screen's stages, 6 waits
 * for the fade-out timer, and 7 ends the screen: clears palettes, the fade and the blend shadow
 * registers, stores the result in var 0x1CE1 and destroys the task. */
void chuckola_game_step(struct ChuckolaGame *screen)
{
    rand_scaled(0, 2);
    switch (screen->stage)
    {
    case CHUCKOLA_GAME_START:
        gSys.palMask = -1; /* reload every palette */
        music_play(0, 3, -1);
        screen->stage = CHUCKOLA_GAME_FADE_IN;
    case CHUCKOLA_GAME_FADE_IN:
        if (timer_tick(&screen->wait))
        {
            screen->stage = CHUCKOLA_GAME_MENU;
        }
        else
        {
            chuckola_pair_step(screen->pair, screen->field, screen->objs);
        }
        break;
    case CHUCKOLA_GAME_MENU:
        chuckola_game_menu(screen);
        break;
    case CHUCKOLA_GAME_TUTORIAL:
        chuckola_game_tutorial(screen);
        break;
    case CHUCKOLA_GAME_PLAY:
        chuckola_game_play(screen);
        break;
    case CHUCKOLA_GAME_PAUSED:
        chuckola_game_paused(screen);
        break;
    case CHUCKOLA_GAME_FADE_OUT:
        if (timer_tick(&screen->wait))
        {
            screen->stage = CHUCKOLA_GAME_EXIT;
        }
        break;
    case CHUCKOLA_GAME_EXIT:
        palette_fill(0);
        music_stop(0);
        write_var(0x1CE1, screen->record);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (screen != NULL)
        {
            task_delete(&screen->task);
        }
        return;
    }
    scroller_apply(screen->view);
    chuckola_game_draw(screen);
}

extern const struct MiniObjClass gClassChuckolaTrail[];

// Inlined copy of chuckola_bro_has_flag's test: the bits of mask set in field 0x6C.
static inline u32 bro_test_flag(struct ChuckolaBro *part, u32 mask)
{
    return part->flags & mask;
}

/* Makes an orbiter fire a shot at target: it charges first. */
static inline void chuckorok_throw(struct Chuckorok *obj, struct Vec3 *target, u16 shotKind)
{
    obj->shotTarget = target;
    obj->shotKind = shotKind;
    obj->stateTimer = 0;
    obj->state = CHUCKOROK_CHARGE;
    if (obj->hits > 1)
        sprite_set_anim(obj->base.sprite, 0x13, 0, NULL, 0);
    else
        sprite_set_anim(obj->base.sprite, 0x10, 0, NULL, 0);
}

/* One step of the screen's stage script, next to chuckola_game_tutorial: phase is the step of the script
   (0 waits 60 frames, then shows a line picked by the screen's flags; 1 waits for the window to clear;
   2 waits for the player's answer and picks the next step; 3 and 4 finish a step and wait),
   and state is the stage to move to next. Then the shots and the object list step. */
void chuckola_game_menu(struct ChuckolaGame *s)
{
    s32 pos[2];
    u32 flag;
    u32 *flags;
    s32 result;

    pos[0] = s->timeBar->icon->sprite->x;
    pos[1] = s->timeBar->icon->sprite->y - 0x18;
    flag = 0;
    switch (s->step)
    {
    case 0:
        if (++s->stepTime < 0x3C)
            break;
        s->pair->mode = PAIR_NO_INPUT;
        flags = &s->flags;
        if (*flags & CHUCKOLA_GAME_FIRST_TIME)
        {
            dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_WELCOME), pos[0], pos[1], flag);
            s->step = 1;
            break;
        }
        if (*flags & CHUCKOLA_GAME_RECORD_SET)
        {
            dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_ASK), pos[0], pos[1], flag);
        }
        else
        {
            dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_FIRST_ASK), pos[0], pos[1], flag);
            if (*flags & CHUCKOLA_GAME_OFFER_TUTORIAL)
            {
                *flags &= ~CHUCKOLA_GAME_OFFER_TUTORIAL;
                s->window->startChoice = 2;
                s->window->choice = 2;
            }
        }
        s->step = 2;
        break;
    case 1:
        if (dialog_update(s->window) != 0)
            break;
        s->flags &= ~CHUCKOLA_GAME_FIRST_TIME;
        s->step = 0;
        break;
    case 2:
        result = dialog_update(s->window);
        switch (result)
        {
        case 1:
            dialog_close(s->window, 0);
            s->step = 3;
            break;
        case 2:
        case DIALOG_CANCEL:
            dialog_close(s->window, 0);
            dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_GOODBYE), pos[0], pos[1], flag);
            s->step = 4;
            break;
        case 3:
            dialog_close(s->window, 0);
            dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_RULES), pos[0], pos[1], flag);
            s->pair->mode = PAIR_ENEMIES_STOP;
            s->step = 3;
            break;
        }
        break;
    case 3:
        result = dialog_update(s->window);
        if (result != 0)
            break;
        dialog_close(s->window, 0);
        if (s->pair->mode == PAIR_ENEMIES_STOP)
        {
            s->stage = CHUCKOLA_GAME_TUTORIAL;
            s->stepTime = 0;
        }
        else
        {
            s->stage = CHUCKOLA_GAME_PLAY;
        }
        s->step = 0;
        break;
    case 4:
        if (dialog_update(s->window) != 0)
            break;
        dialog_close(s->window, 0);
        timer_set(&s->wait, 0x20);
        fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagChuckolaFade, 0), 8,
                         gHeapTagChuckolaFade, FADE_TO_BLACK, 0x20);
        s->stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }
    chuckola_pair_step(s->pair, s->field, s->objs);
    sprites_step_anims();
}

extern const u8 gHeapTagChuckorok[];

/* One frame of the screen's phase script: fills the ring with shots, then steps through the
   messages and the orbiter record targets (phase 0-15), and runs the shots, orbiters and
   children on the list unless the script holds them still (flags bit 2). */
void chuckola_game_tutorial(struct ChuckolaGame *s)
{
    s32 x;
    s32 y;
    u32 textFlag;
    struct MiniObjList *list;
    struct Chuckorok **slot;
    s32 ofs;
    struct MiniObj *node;
    struct MiniObj *next;

    x = s->timeBar->icon->sprite->x;
    y = s->timeBar->icon->sprite->y - 0x18;
    textFlag = 0;
    switch (s->step)
    {
    case 0:
        s->turn = 0;
        if (mini_obj_list_count_kind(s->objs, CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            if (++s->stepTime <= 0x46)
                break;
            s->stepTime = 0;
            dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_CHUCKOROKS), x, y, textFlag);
            s->step = 1;
        }
        else
        {
            list = s->objs;
            ofs = s->stepTime * 4;
            slot = s->chuckoroks;
            slot = (struct Chuckorok **)((u8 *)slot + ofs);
            *slot =
                chuckorok_init(heap_new(sizeof(struct Chuckorok), 0, gHeapTagChuckorok, 0), 0x8000, 0x8000,
                               (s->stepTime << 8) / CHUCKOROKS, 0x5A, 0x50, CHUCKOROKS - s->stepTime);
            mini_obj_list_append(list, &(*slot)->base);
            s->stepTime = s->stepTime + 1;
        }
        break;
    case 1:
        if (dialog_update(s->window) != 0)
            break;
        s->stepTime = 0;
        dialog_close(s->window, 0);
        chuckorok_throw(s->chuckoroks[5], &s->pair->pos, 1);
        s->step = 2;
        break;
    case 2:
        if (++s->stepTime <= 0x3C)
            break;
        s->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_ROCK), x, y, textFlag);
        s->step = 3;
        break;
    case 3:
        if (dialog_update(s->window) != 0)
            break;
        dialog_close(s->window, 0);
        s->flags &= ~CHUCKOLA_GAME_HOLD;
        s->step = 4;
        break;
    case 4:
        if (++s->stepTime <= 0x78)
            break;
        s->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_COLOR), x, y, textFlag);
        s->step = 5;
        break;
    case 5:
        if (dialog_update(s->window) != 0)
            break;
        dialog_close(s->window, 0);
        s->flags &= ~CHUCKOLA_GAME_HOLD;
        s->step = 6;
        break;
    case 6:
        if (mini_obj_list_count_kind(s->objs, CHUCKOLA_OBJ_CHUCKOROK) > 10)
            break;
        s->stepTime = 0;
        s->step = 7;
        break;
    case 7:
        if (++s->stepTime <= 0x3C)
            break;
        s->stepTime = 0;
        chuckorok_throw(s->chuckoroks[4], &s->pair->bros[0]->base.pos, 0);
        s->step = 8;
        break;
    case 8:
        if (++s->stepTime <= 0x3C)
            break;
        s->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_MUSHROOM), x, y, textFlag);
        s->step = 9;
        break;
    case 9:
        if (dialog_update(s->window) != 0)
            break;
        dialog_close(s->window, 0);
        s->flags &= ~CHUCKOLA_GAME_HOLD;
        s->step = 10;
        s->stepTime = 0;
        break;
    case 10:
        if (!bro_test_flag(s->pair->bros[0], CHUCKOLA_BRO_BARRIER))
            break;
        if (++s->stepTime < 0x3C)
            break;
        dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_BARRIER), x, y, textFlag);
        s->step = 11;
        break;
    case 11:
        if (dialog_update(s->window) != 0)
            break;
        dialog_close(s->window, 0);
        chuckorok_throw(s->chuckoroks[1], &s->pair->bros[0]->base.pos, 1);
        s->step = 12;
        break;
    case 12:
        if (mini_obj_list_count_kind(s->objs, CHUCKOLA_OBJ_CHUCKOROK) > 10)
            break;
        s->stepTime = 0;
        s->step = 13;
        break;
    case 13:
        if (++s->stepTime <= 0x3C)
            break;
        s->stepTime = 0;
        dialog_close(s->window, 0);
        dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_BARRIER_OFF), x, y, textFlag);
        s->step = 14;
        break;
    case 14:
        if (dialog_update(s->window) != 0)
            break;
        dialog_close(s->window, 0);
        dialog_say(s->window, LANG_TEXT(TEXT_CHUCKOLA_HOW_MANY), x, y, textFlag);
        s->pair->mode = PAIR_ENDING;
        s->step = 15;
        break;
    case 15:
        if (dialog_update(s->window) != 0)
            break;
        if (mini_obj_list_count_kind(s->objs, CHUCKOLA_OBJ_CHUCKOROK_AWAY) != 0)
            break;
        s->pair->score = 0;
        dialog_close(s->window, 0);
        s->step = 0;
        s->stage = CHUCKOLA_GAME_MENU;
        break;
    }
    if (!(s->flags & CHUCKOLA_GAME_HOLD))
    {
        node = s->objs->head;
        while (node != NULL)
        {
            next = node->next;
            switch (node->kind)
            {
            case CHUCKOLA_OBJ_CHUCKOROK:
            case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
                chuckorok_step((struct Chuckorok *)node, s->pair, 0, s->objs);
                break;
            case CHUCKOLA_OBJ_ROCK:
                chuckola_rock_step((struct ChuckolaRock *)node, s->pair, s->objs);
                break;
            case CHUCKOLA_OBJ_TRAIL:
            {
                struct MiniObjList *objs = s->objs;

                if (node->sprite->flags.bits.hold)
                {
                    mini_obj_list_unlink(objs, node);
                    MINI_OBJ_DELETE(node);
                }
                break;
            }
            }
            node = next;
        }
    }
    chuckola_pair_step(s->pair, s->field, s->objs);
    sprites_step_anims();
}

void chuckola_game_play(struct ChuckolaGame *obj)
{
    s32 count;
    s32 bestKey;
    struct Chuckorok *best;
    struct MiniObj *node;
    struct MiniObj *next;
    struct ChuckolaPair *pair;
    u32 done;
    u16 low;
    s32 cur;
    s32 max;

    switch (obj->step)
    {
    case 0:
        obj->turn = 0;
        obj->stepTime = 0;
        obj->pair->mode = PAIR_NO_INPUT;
        number_label_show(obj->scoreLabel, 1);
        obj->step = 1;
    case 1:
        number_label_set_value(obj->scoreLabel, obj->record);
        if (!number_label_is_done(obj->scoreLabel))
            break;
        timer_set(&obj->wait, 0x1E);
        obj->step = 2;
        break;
    case 2:
        if (!timer_tick(&obj->wait))
            break;
        number_label_hide(obj->scoreLabel);
        obj->step = 3;
        break;
    case 3:
        if (!number_label_is_done(obj->scoreLabel))
            break;
        chuckola_game_show_score(obj);
        number_label_set_value(obj->scoreLabel, 0);
        number_label_show(obj->scoreLabel, 0);
        obj->step = 4;
        break;
    case 4:
        if (mini_obj_list_count_kind(obj->objs, CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            obj->pair->mode = PAIR_PLAY;
            if (++obj->stepTime <= 0x28)
                break;
            obj->stepTime = 0;
            banner_show_level(obj->banner, 0);
            obj->step = 5;
        }
        else
        {
            mini_obj_list_append(obj->objs,
                                 &chuckorok_init(heap_new(sizeof(struct Chuckorok), 0, gHeapTagChuckorok, 0),
                                                 0x8000, 0x8000, (obj->stepTime << 8) / CHUCKOROKS, 0x5A,
                                                 0x50, CHUCKOROKS - obj->stepTime)
                                      ->base);
            obj->stepTime = obj->stepTime + 1;
        }
        break;
    case 5:
        obj->turn = (obj->turn + obj->pair->turnSpeed) & 0xFFFF;
        cur = obj->timeBar->elapsed;
        max = obj->timeBar->limit;

        done = 0;
        if (cur >= max)
            done = 1;
        if (done)
        {
            obj->pair->mode = PAIR_ENDING;
            obj->step = 6;
            obj->stepTime = 0;
        }
        break;
    case 6:
        if (++obj->stepTime > 0x78)
        {
            if (obj->pair->score > obj->bestScore)
            {
                obj->bestScore = obj->pair->score;
                write_var(0x1CDB, obj->bestScore);
                game_flag_set(0x1EB, 1);
            }
            if (obj->pair->score > obj->record)
            {
                number_label_flash_text(obj->scoreLabel);
                obj->record = obj->pair->score;
                if (!game_flag_get(0x1EF))
                {
                    game_flag_set(0x1EF, 1);
                    dialog_say(obj->window, LANG_TEXT(TEXT_CHUCKOLA_FIRST_RECORD),
                               obj->timeBar->icon->sprite->x + 8, obj->timeBar->icon->sprite->y - 0x10, 0);
                    obj->step = 11;
                }
                else
                {
                    dialog_say(obj->window, LANG_TEXT(TEXT_CHUCKOLA_RECORD),
                               obj->timeBar->icon->sprite->x + 8, obj->timeBar->icon->sprite->y - 0x10, 0);
                    obj->step = 7;
                }
            }
            else
            {
                dialog_say(obj->window, LANG_TEXT(TEXT_GAME_OVER), obj->timeBar->icon->sprite->x + 8,
                           obj->timeBar->icon->sprite->y - 0x10, 0);
                obj->step = 7;
            }
        }
        pair = obj->pair;
        pair->turnSpeed = 0x10;
        pair->catchable = 0;
        {
            u16 *f = &pair->bros[0]->flags;
            s32 m = ~9;

            *f &= m;
            pair->bros[1]->flags &= m;
        }
        break;
    case 7:
        if (dialog_update(obj->window) == 0 && number_label_is_done(obj->scoreLabel))
        {
            dialog_say(obj->window, LANG_TEXT(TEXT_CHUCKOLA_ASK_AGAIN), obj->timeBar->icon->sprite->x + 8,
                       obj->timeBar->icon->sprite->y - 0x10, 0);
            obj->step = 8;
        }
        pair = obj->pair;
        pair->turnSpeed = 0x10;
        pair->catchable = 0;
        {
            u16 *f = &pair->bros[0]->flags;
            s32 m = ~9;

            *f &= m;
            pair->bros[1]->flags &= m;
        }
        break;
    case 8:
        switch (dialog_update(obj->window))
        {
        case 1:
            dialog_close(obj->window, 0);
            number_label_hide(obj->scoreLabel);
            obj->step = 9;
            break;
        case 2:
        case DIALOG_CANCEL:
            dialog_close(obj->window, 0);
            number_label_hide(obj->scoreLabel);
            obj->step = 10;
            break;
        }
        break;
    case 9:
        if (!number_label_is_done(obj->scoreLabel))
            break;
        chuckola_game_hide_score(obj);
        obj->step = 0;
        obj->timeBar->elapsed = 0;
        obj->timeBar->boostFrames = 0;
        obj->pair->score = 0;
        obj->pair->catchable = 0;
        break;
    case 10:
        if (!number_label_is_done(obj->scoreLabel))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_CHUCKOLA_GOODBYE), obj->timeBar->icon->sprite->x + 8,
                   obj->timeBar->icon->sprite->y - 0x10, 0);
        chuckola_game_hide_score(obj);
        obj->step = 11;
        break;
    case 11:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        timer_set(&obj->wait, 0x20);
        fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagChuckolaFade, 0), 8,
                         gHeapTagChuckolaFade, FADE_TO_BLACK, 0x20);
        obj->stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }

    count = 0;
    bestKey = 0;
    best = NULL;
    node = obj->objs->head;
    while (node != NULL)
    {
        next = node->next;
        switch (node->kind)
        {
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
            if (chuckorok_step((struct Chuckorok *)node, obj->pair, obj->turn >> 8, obj->objs))
            {
                if (bestKey < ((struct Chuckorok *)node)->idleTime)
                {
                    best = (struct Chuckorok *)node;
                    bestKey = ((struct Chuckorok *)node)->idleTime;
                }
            }
            else if (((struct Chuckorok *)node)->state == CHUCKOROK_CHARGE)
            {
                count++;
            }
            break;
        case CHUCKOLA_OBJ_ROCK:
            chuckola_rock_step((struct ChuckolaRock *)node, obj->pair, obj->objs);
            count++;
            break;
        case CHUCKOLA_OBJ_TRAIL:
        {
            struct MiniObjList *objs = obj->objs;

            if (node->sprite->flags.bits.hold)
            {
                mini_obj_list_unlink(objs, node);
                MINI_OBJ_DELETE(node);
            }
            break;
        }
        }
        node = next;
    }

    if (best != NULL && count < 3 && rand_scaled(0, 8) == 0)
    {
        if (obj->pair->catchable > 3)
        {
            obj->pair->catchable -= 4;
            low = 0;
        }
        else
        {
            low = 1;
        }
        if (rand_scaled(0, 1) == 0)
            chuckorok_throw(best, &obj->pair->bros[0]->base.pos, low);
        else
            chuckorok_throw(best, &obj->pair->bros[1]->base.pos, low);
    }

    chuckola_pair_step(obj->pair, obj->field, obj->objs);
    banner_update(obj->banner);
    number_label_update(obj->scoreLabel);
    if (obj->pair->mode == PAIR_PLAY)
    {
        if (bro_has_flag(obj->pair->bros[0], CHUCKOLA_BRO_HIT))
        {
            bro_clear_flag(obj->pair->bros[0], CHUCKOLA_BRO_HIT);
            obj->timeBar->boostFrames += 0x1E;
        }
        else if (bro_has_flag(obj->pair->bros[1], CHUCKOLA_BRO_HIT))
        {
            bro_clear_flag(obj->pair->bros[1], CHUCKOLA_BRO_HIT);
            obj->timeBar->boostFrames += 0x1E;
        }
        time_bar_step(*&obj->timeBar);
    }
    else if (obj->pair->mode == PAIR_ENDING)
    {
        obj->timeBar->boostFrames = 0;
        time_bar_step(obj->timeBar);
    }
    sprites_step_anims();
}

/* Per-frame scene update: the view follows the pair of players, halved and
 * clamped to 0..0x1000 / 0..0x6000; every child in the list (objs) is drawn relative to it with a
 * depth by its state; CHUCKOLA_GAME_SHOW_SCORE reloads the score's sprites.
 * Last, wavePhase advances and the BG3 HBlank scroll table that
 * start_hblank_scroll_dma reads (gHBlankScrollRows) starts at row 2..0x1F of scroll, by its sine. */
void chuckola_game_draw(struct ChuckolaGame *obj)
{
    struct ChuckolaPair *tracked;
    struct Scroller *camera;
    s32 x;
    s32 y;
    s32 clamped;
    struct MiniObj *child;
    u32 idx;
    s32 row;
    s16 *rows;
    s16(*waveRows)[2];
    s16 **scrollTable;
    const s16 *sineTab;

    tracked = obj->pair;
    x = (tracked->pos.x + 0x8000) / 2 - 0x7800;
    y = (tracked->pos.z + 0x8000) / 2 - 0x5000;
    if (x > 0)
    {
        clamped = x;
        if (clamped > 0x1000)
            clamped = 0x1000;
    }
    else
        clamped = 0;
    x = clamped;
    if (y > 0)
    {
        if (y > 0x6000)
            y = 0x6000;
    }
    else
        y = 0;
    camera = obj->view;
    scroller_set_pos(camera, x, y);
    child = obj->objs->head;
    waveRows = obj->scroll;
    while (child != NULL)
    {
        camera = obj->view;
        mini_obj_place_sprites(child, camera->pixelX, camera->pixelY);
        switch (child->kind)
        {
        case CHUCKOLA_OBJ_MARIO:
        case CHUCKOLA_OBJ_LUIGI:
            child->sprite->depth = 0x40;
            break;
        case CHUCKOLA_OBJ_BARRIER:
            child->sprite->depth = 0x20;
            break;
        case CHUCKOLA_OBJ_LINE:
            child->sprite->depth = 0x80;
            break;
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
            child->sprite->depth = 0x80;
            break;
        case CHUCKOLA_OBJ_ROCK:
        case CHUCKOLA_OBJ_TRAIL:
            child->sprite->depth = 0x10;
            break;
        }
        child = child->next;
    }
    if (obj->flags & CHUCKOLA_GAME_SHOW_SCORE)
        number_label_set_value(obj->scoreLabel, obj->pair->score);
    obj->wavePhase = (obj->wavePhase + 1) & 0xFF;
    sineTab = gSineTable;
    idx = obj->wavePhase & 0xFF;
    row = sineTab[idx];
    if (row < 0)
        row += 0x3F;
    row = (row >> 10) + 0x10;
    scrollTable = (s16 **)&gHBlankScrollRows;
    if (row > 1)
    {
        if (row > 0x1F)
            row = 0x1F;
        rows = waveRows[row];
    }
    else
        rows = obj->scroll[1];
    *scrollTable = rows;
}

/* Sorts the object list with the copied sort routine (gSortOamNodes), then has the copied emit
 * routine (gWriteOamNodes) write its sprites into the OAM buffer, and keeps its result in gSys.oamCur. */
void chuckola_draw_task_step(void)
{
    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
}

/* Clears bit 3 (value 8) of the object's flag word at 0x490. */
void chuckola_game_hide_score(struct ChuckolaGame *obj)
{
    obj->flags &= ~CHUCKOLA_GAME_SHOW_SCORE;
}

/* Sets bit 3 (value 8) of the screen's flags word (0x490): the scaled anims get reloaded. */
void chuckola_game_show_score(struct ChuckolaGame *obj)
{
    obj->flags |= CHUCKOLA_GAME_SHOW_SCORE;
}

/* While the held-keys bit 3 (Start on the GBA) is down, sets this object's state word (obj + 0x474) to 4. */
void chuckola_game_paused(struct ChuckolaGame *obj)
{
    if (gSys.keys[0].pressed & START_BUTTON)
        obj->stage = CHUCKOLA_GAME_PLAY;
}

/* Frees obj when bit 0 of flags is set, as the destructors' free flag asks. */
void chuckola_field_destroy(u8 *obj, u32 flags)
{
    if (flags & 1)
        heap_delete(obj);
}

/* Empty callback: does nothing. */
void chuckola_field_init(void)
{
}

/* Adds delta to the 32-bit counter at obj+8. */
void time_bar_boost(struct TimeBar *bar, s32 frames)
{
    bar->boostFrames += frames;
}

/* Returns 1 once the count at obj+4 has reached the limit at obj+0, else 0. */
s32 time_bar_is_over(struct TimeBar *bar)
{
    if (bar->elapsed >= bar->limit)
        return 1;
    else
        return 0;
}

/* Resets the count at obj+4 and the running total at obj+8 to zero, starting a new count. */
void time_bar_reset(struct TimeBar *bar)
{
    bar->elapsed = 0;
    bar->boostFrames = 0;
}

/* Destroys the object's two child objects (each through its vtable's destroy slot, mode 3), then
   frees obj itself when freeObj bit 0 is set. Called as the destructor of an TimeBar. */
void time_bar_destroy(struct TimeBar *bar, u32 freeObj)
{
    struct MiniObj *child;

    child = bar->label;
    if (child != NULL)
        MINI_OBJ_DELETE(child);
    child = bar->icon;
    if (child != NULL)
        MINI_OBJ_DELETE(child);
    if (freeObj & 1)
        heap_delete(bar);
}

/* If obj's sprite holds (flags bit 4), takes obj out of the list and calls its vtable's
 * slot 8 handler with message 3. */
void chuckola_trail_step(struct MiniObj *obj, struct MiniObjList *list)
{
    if (obj->sprite->flags.bits.hold)
    {
        mini_obj_list_unlink(list, obj);
        if (obj != NULL)
            MINI_OBJ_DELETE(obj);
    }
}

/* Gives obj the gClassChuckolaTrail class (stored at offset 0xC) and destroys its sprites (flags as in
 * mini_obj_destroy). */
void chuckola_trail_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassChuckolaTrail;
    mini_obj_destroy(obj, flags);
}

/* Sets up obj as a sprite-carrying object of kind 6 with class gClassChuckolaTrail: it gets sprite 0x415A
 * from bank 3 (mode 1) and is placed at pos, moved back by offX in x and offZ in z. Returns obj. */
struct MiniObj *chuckola_trail_init(struct MiniObj *obj, struct Vec3 *pos, s32 offX, s32 offZ)
{
    mini_obj_init(obj, CHUCKOLA_OBJ_TRAIL);
    obj->vtable = gClassChuckolaTrail;
    mini_obj_create_sprite(obj, 3, 0x415A, 0, 0, 2);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(obj, pos->x - offX, pos->y, pos->z - offZ);
    return obj;
}

/* Makes an orbiter fire a shot at target (chuckorok_throw). */
void chuckorok_start_throw(struct Chuckorok *obj, struct Vec3 *target, u16 shotKind)
{
    chuckorok_throw(obj, target, shotKind);
}

/* Moves an orbiting object around its centre once its current motion is done: the
   angle at +0x7C (0-255) picks a point on the sine and cosine tables, scaled by the
   X and Y radii at +0x80 and +0x84 and added to the centre at +0x6C and +0x74. The
   object is then placed there with slot 0x16. */
void chuckorok_orbit(struct Chuckorok *obj)
{
    u8 zero = 0;
    s32 posX;
    s32 posZ;
    u32 angle;
    const s16 *sineTab;

    if (mini_obj_is_done(&obj->base))
    {
        sineTab = gSineTable;
        angle = obj->angle & 0xFF;
        posX = obj->center.x + (sineTab[angle] / 0x40) * obj->radiusX;
        posZ = obj->center.z + (gCosineTable[angle] / 0x40) * obj->radiusZ;
        mini_obj_move_to(&obj->base, posX, 0, posZ, 0x16, zero);
    }
}

/* Sets the object's class (its +0xC behaviour pointer) to gClassChuckorok, then destroys its sprites with
   mini_obj_destroy; bit 0 of flags frees the object. */
void chuckorok_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassChuckorok;
    mini_obj_destroy(obj, flags);
}

/* If other isn't marked yet and lies within about 0x8FFF (distance squared, scaled by 1/256) of obj,
   marks other (bit 0 of its flags at 0x6C), sets obj's state at 0x6C to 6 and returns 1. */
u8 chuckola_rock_try_catch(struct ChuckolaRock *shot, struct ChuckolaBro *part)
{
    u16 markBit;
    u16 *flags;
    s32 dx;
    s32 dy;

    markBit = CHUCKOLA_BRO_BARRIER;
    flags = &part->flags;
    if ((*flags & markBit) != 0)
        return 0;
    dx = shot->base.pos.x - part->base.pos.x;
    dy = shot->base.pos.z - part->base.pos.z;
    if (((dx * dx + dy * dy) >> 8) > 0x8FFF)
        return 0;
    play_sound(0x37, -1);
    *flags |= markBit;
    shot->state = ROCK_HIT;
    return 1;
}

/* Launches proj from src: clears bit 0 of src's flags, starts proj's 0x78-frame timer, loads record 0xB
 * for proj, sets its velocity from src's speed values (scaled by 1/8) and switches proj to state 3. */
void chuckola_rock_fire(struct ChuckolaRock *shot, struct ChuckolaBro *part)
{
    u16 *flags;
    s32 mask;
    u16 cleared;
    s32 zero;
    s32 distance;

    flags = &part->flags;
    mask = ~CHUCKOLA_BRO_BARRIER;
    cleared = mask & *flags;
    zero = 0;
    *flags = cleared;
    play_sound(0x4C, -1);
    shot->time = ROCK_LIFETIME;
    sprite_set_anim(shot->base.sprite, 0xB, 0, NULL, zero);
    distance = part->distance;
    shot->velocity.x = -distance * (part->cosine >> 3);
    shot->velocity.z = distance * (part->sine >> 3);
    shot->state = ROCK_FIRED;
}

/* Switches the object's class (+0x0C) to gClassChuckolaRock, then destroys its sprites. flags go to
 * mini_obj_destroy. */
void chuckola_rock_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassChuckolaRock;
    mini_obj_destroy(obj, flags);
}

/* Sets the pair's field 0x5C to 0x10 and its field 0x58 to 0, then clears bits 0 and 3
 * (mask ~9) of the flags word at 0x6C in both of the pair's objects. */
void chuckola_pair_reset(struct ChuckolaPair *pair)
{
    s32 mask;
    u16 *flags;

    pair->turnSpeed = 0x10;
    pair->catchable = 0;
    flags = &pair->bros[0]->flags;

    mask = ~(CHUCKOLA_BRO_HIT | CHUCKOLA_BRO_BARRIER);
    *flags = mask & *flags;
    pair->bros[1]->flags = mask & pair->bros[1]->flags;
}

/* Frees obj only when bit 0 of flag is set. */
void chuckola_pair_destroy(u8 *obj, u32 flag)
{
    if (flag & 1)
        heap_delete(obj);
}

/* Destroys a big object of the gClassChuckolaBro class: switches its class, then mini_obj_destroy (which frees
 * it when flags bit 0 is set). */
void chuckola_bro_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassChuckolaBro;
    mini_obj_destroy(obj, flags);
}

/* Sets up a part of the player's pair. Returns it. */
struct ChuckolaBro *chuckola_bro_init(struct ChuckolaBro *obj, u32 kind, s32 distance, u32 index)
{
    mini_obj_init(&obj->base, kind);
    obj->base.vtable = gClassChuckolaBro;
    obj->flags = 0;
    obj->hitTime = 0;
    obj->index = index;
    obj->sine = 0;
    obj->cosine = 0x100;
    obj->distance = distance;
    return obj;
}

/* HBlank IRQ handler: copies the first row of the BG3 scroll table (gHBlankScrollRows, rows of x, y) into
 * BG3HOFS/BG3VOFS, then starts DMA channel 0 to feed the remaining rows to BG3HOFS on each scanline. */
void start_hblank_scroll_dma(void)
{
    REG_BG3HOFS = ((u16 *)gHBlankScrollRows)[0];
    REG_BG3VOFS = ((u16 *)gHBlankScrollRows)[1];
    DMA_START(0, (u16 *)gHBlankScrollRows + 2, REG_ADDR_BG3HOFS,
              DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
}

/* Points the task's class (offset 0x18) at gClassChuckolaDrawTask, then removes it from the task list. flags as for
 * task_remove: bit 0 also frees the task's memory. */
void chuckola_draw_task_destroy(struct MiniDrawTask *task, u32 flags)
{
    task->task.vtable = gClassChuckolaDrawTask;
    task_remove(&task->task, flags);
}

/* Initialises a freshly allocated object of class gClassChuckolaDrawTask: inserts it into the task list with
 * priority `kind`, sets its class pointer (+0x18) and clears the two words at +0x1C and +0x20. */
struct MiniDrawTask *chuckola_draw_task_init(struct MiniDrawTask *obj, u8 kind, const u8 *tag)
{
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gClassChuckolaDrawTask;
    obj->scrollY = 0;
    obj->scrollX = 0;
    return obj;
}

/* Returns 1 when any bit of mask is set in the object's u16 flags at 0x90, else 0. */
u32 chuckorok_has_flag(struct Chuckorok *obj, u32 mask)
{
    u32 bits = obj->flags & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void chuckorok_clear_flag(struct Chuckorok *obj, u16 mask)
{
    obj->flags &= ~mask;
}

/* Sets the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void chuckorok_set_flag(struct Chuckorok *obj, u16 mask)
{
    obj->flags |= mask;
}

/* Returns 1 if any bit of mask is set in the u16 flags at offset 0x6C of the object, otherwise 0 (the test
 * of bro_test_flag). */
u32 chuckola_bro_has_flag(struct ChuckolaBro *part, u32 mask)
{
    u32 bits = part->flags & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x6C of the object. */
void chuckola_bro_clear_flag(struct ChuckolaBro *part, u16 mask)
{
    part->flags &= ~mask;
}

/* Sets the bits of mask in the object's flags word at 0x6C (the counterpart of bro_test_flag). */
void chuckola_bro_set_flag(struct ChuckolaBro *part, u16 mask)
{
    part->flags |= mask;
}
