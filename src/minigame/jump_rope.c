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
#include "scene/cart_common.h"
#include "struct/text_obj.h"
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

/* "Chuckola Bounce" in Winkle Colosseum: Chuckoroks circle around the bros and throw rocks at them, which bounce off
   the line between the two. A Barrier Mushroom wraps a bro in a barrier, which he can fire. */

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

/* Variables and flags of the game */
#define VAR_CHUCKOLA_BEST_SCORE 0x1CDB /* of this visit */
#define VAR_CHUCKOLA_RECORD 0x1CE1
#define FLAG_CHUCKOLA_NEW_BEST 0x1EB
#define FLAG_CHUCKOLA_VISITED 0x1EE
#define FLAG_CHUCKOLA_RECORD_SET 0x1EF /* the first record has been beaten */

#define CHUCKOLA_FIRST_RECORD 20
#define SONG_CHUCKOLA_BOUNCE 3

#define SE_CHUCKOLA_BOUNCE 0x36 /* a rock bounces off the line */
#define SE_CHUCKOLA_BARRIER 0x37 /* a brother gets a barrier */
#define SE_CHUCKOROK_HIT 0x40
#define SE_CHUCKOLA_FIRE 0x4C /* a brother fires a rock */
#define SE_CHUCKOLA_HIT 0x50 /* a brother is hit */
#define SE_CHUCKOLA_TALK 0x6F
#define SE_CHUCKOROK_IN_PLACE 0x120

#define SPRITE_CHUCKOLA_TRAIL 0x415A
#define SPRITE_CHUCKOLA_TRAIL_COLORS 0x40CF /* the sprite whose palettes the trail uses */
#define SPRITE_CHUCKOLA_BOUNCE 0x5006

/* The animations of SPRITE_CHUCKOLA_BOUNCE */
enum ChuckolaAnim
{
    CHUCKOLA_ANIM_LINE,
    CHUCKOLA_ANIM_MARIO, /* + 1: hit */
    CHUCKOLA_ANIM_LUIGI = 3, /* + 1: hit */
    CHUCKOROK_ANIM_THROW = 5,
    CHUCKOROK_ANIM_HIT,
    CHUCKOLA_ANIM_ROCK,
    CHUCKOLA_ANIM_ROCK_BOUNCED,
    CHUCKOLA_ANIM_MUSHROOM,
    CHUCKOLA_ANIM_BARRIER,
    CHUCKOLA_ANIM_ROCK_FIRED,
    CHUCKOLA_ANIM_HOST_WALK = 14,
    CHUCKOROK_ANIM_CHARGE = 16,
    CHUCKOROK_ANIM_HURT_THROW,
    CHUCKOROK_ANIM_HURT_HIT,
    CHUCKOROK_ANIM_HURT_CHARGE,
    CHUCKOLA_ANIM_HOST_RUN
};

/* The field: a square with its corners cut off */
#define FIELD_LOW 0x5800
#define FIELD_HIGH 0xA800
#define FIELD_CENTER 0x8000
#define CORNER_SIZE 0x1800
#define CORNER_LOW (FIELD_LOW + CORNER_SIZE)
#define CORNER_HIGH (FIELD_HIGH - CORNER_SIZE)

#define SINE(angle) (gSineTable[(angle) & 0xFF] / 64)
#define COSINE(angle) (gCosineTable[(angle) & 0xFF] / 64)
#define CLAMP_FROM_0(x, max) ((x) > 0 ? ((x) > (max) ? (max) : (x)) : 0)

/* Takes an object out of the list and destroys it. */
#define DELETE_OBJ(list, obj)                 \
    mini_obj_list_unlink(list, &(obj)->base); \
    if ((obj) != NULL)                        \
    MINI_OBJ_DELETE(&(obj)->base)

/* ChuckolaBro.flags */
#define CHUCKOLA_BRO_BARRIER 1 /* wrapped in a barrier: R or L, or a rock that hits him, fires it */
#define CHUCKOLA_BRO_NO_HITS 2
#define CHUCKOLA_BRO_HIT 8 /* was hit: the clock runs faster for a while */

/* ChuckolaBro.base.anim while he blinks after a hit; otherwise whether he moves */
#define CHUCKOLA_BRO_ANIM_HIT 4

#define PAIR_HALF_LENGTH 18

/* Mario or Luigi, at one end of the line */
struct ChuckolaBro
{
    struct MiniObj base;
    u16 flags; /* CHUCKOLA_BRO_... */
    s16 hitTime; /* frames left of the hit animation */
    u16 index;
    s32 sine; /* of the pair's angle */
    s32 cosine;
    s32 distance; /* from the middle of the pair, in pixels, negative for Mario */
};

/* ChuckolaPair.mode */
enum ChuckolaPairMode
{
    PAIR_PLAY,
    PAIR_NO_INPUT,
    PAIR_ENDING, /* no input, and the Chuckoroks fade out or vanish */
    PAIR_CHUCKOROKS_STOP /* no input, and the Chuckoroks stop moving */
};

/* The two brothers with the line between them: the d-pad moves them, A and B turn them, R fires Mario's barrier and L
   Luigi's. */
struct ChuckolaPair
{
    struct ChuckolaBro *bros[2];
    struct MiniObj *line; /* flashes when a rock bounces off it */
    struct MiniObj *barriers[2]; /* shown around a brother while he has one */
    struct Vec3 pos;
    struct Vec3 step; /* this frame's d-pad step */
    s32 angle; /* 0-255 */
    s32 sine;
    s32 cosine;
    struct Vec3 lineStart; /* the line rocks bounce off */
    struct Vec3 lineEnd;
    u32 mode; /* enum ChuckolaPairMode */
    s32 score; /* Chuckoroks hit */
    s32 catchable; /* goes up with each hit, for 4 of them a Barrier Mushroom is thrown */
    s32 turnSpeed; /* of the ring of Chuckoroks, reversed each time one is hit */
};

/* ChuckolaRock.state */
enum ChuckolaRockState
{
    ROCK_BARRIER_MUSHROOM, /* wraps the brother it touches in a barrier */
    ROCK_THROWN, /* hits the brothers, bounces off the line */
    ROCK_BOUNCED, /* hits Chuckoroks within 18 px (hurt ones: 10) */
    ROCK_FIRED, /* fired by a brother: hits Chuckoroks within 24 px (hurt ones: 12) */
    ROCK_VANISH, /* missed: sets up the fade */
    ROCK_FADE, /* shrinks away */
    ROCK_HIT, /* stops moving, then fades */
    ROCK_HIT_FADE
};

#define ROCK_LIFETIME 120

/* What the Chuckoroks throw: a rock or a Barrier Mushroom */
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
    CHUCKOROK_CHARGE, /* throws after 30 frames */
    CHUCKOROK_THROWN, /* waits for the animation to end */
    CHUCKOROK_FADE_OUT, /* the game is over: shrinks away */
    CHUCKOROK_GONE, /* hidden for 120 frames */
    CHUCKOROK_REAPPEAR
};

/* A Chuckorok circling the middle of the field on an ellipse */
struct Chuckorok
{
    struct MiniObj base;
    struct Vec3 center;
    s32 baseAngle;
    u32 angle; /* baseAngle plus the turn of the ring */
    s32 radiusX;
    s32 radiusZ;
    u16 idleTime; /* frames spent orbiting; the one that waited longest throws next */
    s16 hitTimer;
    s16 state; /* enum ChuckorokState */
    s16 stateTimer;
    u16 flags;
    u16 rockKind; /* ROCK_BARRIER_MUSHROOM or ROCK_THROWN */
    struct Vec3 *target;
    u16 hits; /* from the second hit on it looks hurt */
};

#define CHUCKOROKS 11
#define CHUCKOROKS_TURN_SPEED 16
#define ORBIT_RADIUS_X 90
#define ORBIT_RADIUS_Z 80
#define CHUCKOLA_MAX_ROCKS 3
#define CHUCKOLA_HIT_BOOST 30 /* frames for which a hit makes the clock run faster */

#define IS_HURT(chuckorok) ((chuckorok)->hits > 1)

/* Its place on the orbit, or on one that is `size` times as large */
#define ORBIT_X(chuckorok, size) \
    ((chuckorok)->center.x + SINE((chuckorok)->angle) * (chuckorok)->radiusX * (size))
#define ORBIT_Z(chuckorok, size) \
    ((chuckorok)->center.z + COSINE((chuckorok)->angle) * (chuckorok)->radiusZ * (size))

#define SHOW_CHUCKOROK(chuckorok, anim, hurtAnim)                        \
    if (IS_HURT(chuckorok))                                              \
        sprite_set_anim((chuckorok)->base.sprite, hurtAnim, 0, NULL, 0); \
    else                                                                 \
        sprite_set_anim((chuckorok)->base.sprite, anim, 0, NULL, 0)

/* Number i of the ring: they come in one after the other. */
#define NEW_CHUCKOROK(i)                                                                                    \
    chuckorok_init(heap_new(sizeof(struct Chuckorok), 0, gHeapTagChuckorok, 0), FIELD_CENTER, FIELD_CENTER, \
                   ((i) << 8) / CHUCKOROKS, ORBIT_RADIUS_X, ORBIT_RADIUS_Z, CHUCKOROKS - (i))

/* MiniObj.kind in Chuckola Bounce */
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

/* The clock: the host walks across the screen to the goal and arrives when the time is over. */
#define TIME_BAR_START (16 << 8)
#define TIME_BAR_END (224 << 8)

struct TimeBar
{
    s32 limit; /* frames he takes: two minutes */
    s32 elapsed; /* frames counted so far */
    s32 boostFrames; /* while nonzero, time runs 4 times as fast */
    struct MiniObj *icon; /* the host */
    struct MiniObj *label;
};

/* TimeBar.icon->anim */
#define TIME_BAR_ANIM_WALK 0
#define TIME_BAR_ANIM_RUN 1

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
#define CHUCKOLA_GAME_OFFER_TUTORIAL 0x10 /* the cursor starts on "practice" */

/* ChuckolaGame.step in CHUCKOLA_GAME_MENU */
enum ChuckolaMenuStep
{
    CHUCKOLA_MENU_ASK,
    CHUCKOLA_MENU_WELCOME,
    CHUCKOLA_MENU_ANSWER,
    CHUCKOLA_MENU_START, /* the game or the tutorial */
    CHUCKOLA_MENU_LEAVE
};

/* ChuckolaGame.step in CHUCKOLA_GAME_TUTORIAL */
enum ChuckolaTutorialStep
{
    LESSON_CHUCKOROKS_ENTER,
    LESSON_ROCK_THROWN,
    LESSON_ROCK_STOPS,
    LESSON_ROCK_TEXT,
    LESSON_ROCK_BOUNCES,
    LESSON_COLOR_TEXT,
    LESSON_WAIT_FOR_HIT,
    LESSON_MUSHROOM_THROWN,
    LESSON_MUSHROOM_STOPS,
    LESSON_MUSHROOM_TEXT,
    LESSON_CATCH_MUSHROOM,
    LESSON_BARRIER_TEXT,
    LESSON_WAIT_FOR_FIRE,
    LESSON_BARRIER_OFF,
    LESSON_BARRIER_OFF_TEXT,
    LESSON_OVER
};

/* ChuckolaGame.step in CHUCKOLA_GAME_PLAY */
enum ChuckolaPlayStep
{
    ROUND_SHOW_RECORD,
    ROUND_RECORD_SHOWN,
    ROUND_HIDE_RECORD,
    ROUND_SHOW_SCORE,
    ROUND_CHUCKOROKS_ENTER,
    ROUND_PLAY,
    ROUND_TIME_OVER,
    ROUND_SAY_SCORE,
    ROUND_ANSWER,
    ROUND_AGAIN,
    ROUND_SAY_GOODBYE,
    ROUND_LEAVE
};

/* The task of Chuckola Bounce */
struct ChuckolaGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct ChuckolaPair *pair;
    void *field; /* an object without contents */
    struct Banner *banner;
    struct MiniDrawTask *drawTask;
    struct Scroller *view;
    u8 filler34[0x38 - 0x34];
    struct DialogWindow *window;
    struct TimeBar *timeBar;
    struct Chuckorok *chuckoroks[CHUCKOROKS]; /* of the tutorial */
    struct NumberLabel *scoreLabel;
    struct Timer wait; /* of the fades and of the score label */
    s16 scroll[0x100][2]; /* of BG3 in each line (x, y) */
    u32 stage; /* enum ChuckolaGameStage */
    u32 step; /* within the stage */
    s32 stepTime; /* frames counted in the current step */
    s32 turn; /* of the ring of Chuckoroks, 1/256 */
    s32 record; /* at least CHUCKOLA_FIRST_RECORD */
    s32 bestScore; /* of this visit */
    u32 wavePhase; /* of the waves of BG3 */
    u32 flags; /* CHUCKOLA_GAME_... */
};

extern const struct MiniObjClass gClassChuckolaBro[];

/* The step a direction of the d-pad makes */
#define STEP_ALONG(vel, keys)                           \
    (vel)->x = gChuckolaDirectionSteps[(keys) >> 4][0]; \
    (vel)->z = gChuckolaDirectionSteps[(keys) >> 4][1]

static inline struct ChuckolaBro *bro_init_at(struct ChuckolaBro *bro, u32 kind, s32 distance, u32 index)
{
    mini_obj_init(&bro->base, kind);
    bro->base.vtable = gClassChuckolaBro;
    bro->flags = 0;
    bro->hitTime = 0;
    bro->index = index;
    bro->sine = 0;
    bro->cosine = 0x100;
    bro->distance = distance;
    return bro;
}

/* Places a brother at his end of the line, and turns him. After a hit he blinks and shows animation anim + 1 until
   hitTime is over. */
void chuckola_bro_place(struct ChuckolaBro *bro, u32 mode, u32 angle, struct Vec3 *center, u32 anim)
{
    s32 distance = bro->distance;

    bro->base.pos.x = center->x - distance * bro->cosine;
    bro->base.pos.z = center->z + distance * bro->sine;
    angle &= 0xFF;
    bro->base.sprite->rotation = angle << 8;
    if (bro->hitTime != 0)
    {
        if (bro->base.anim != CHUCKOLA_BRO_ANIM_HIT)
        {
            bro->base.anim = CHUCKOLA_BRO_ANIM_HIT;
            sprite_set_anim(bro->base.sprite, anim + 1, 0, NULL, 0);
        }
        if ((bro->hitTime >> 1) & 1)
        {
            mini_obj_hide(&bro->base);
        }
        else
        {
            mini_obj_show(&bro->base);
        }
        if (--bro->hitTime <= 0)
        {
            bro->hitTime = 0;
            mini_obj_show(&bro->base);
        }
    }
    else if (mode != bro->base.prevAnim)
    {
        sprite_set_anim(bro->base.sprite, anim, 0, NULL, 0);
        bro->base.anim = mode;
        if (mode == 0)
        {
            bro->base.sprite->flags.bits.hold = 1;
        }
    }
}

extern const u8 gHeapTagChuckolaMario[];
extern const u8 gHeapTagChuckolaLuigi[];
extern const u8 gHeapTagChuckolaLine[];
extern const u8 gHeapTagChuckolaBarrier[];

/* Sets up the two brothers, the line between them and their barriers, hidden at first. */
struct ChuckolaPair *chuckola_pair_init(struct ChuckolaPair *pair, struct MiniObjList *objList, s32 x, s32 y,
                                        s32 z)
{
    const u8 *followerTag = gHeapTagChuckolaBarrier;

    pair->mode = PAIR_NO_INPUT;
    pair->sine = 0;
    pair->angle = 0;
    pair->cosine = 0x100;
    triple_set(&pair->pos, x, y, z);
    triple_set(&pair->step, 0, 0, 0);
    triple_set(&pair->lineStart, 0, 0, 0);
    triple_set(&pair->lineEnd, 0, 0, 0);
    pair->score = 0;
    pair->catchable = 0;
    pair->turnSpeed = CHUCKOROKS_TURN_SPEED;
    pair->bros[0] = bro_init_at(heap_new(sizeof(struct ChuckolaBro), 0, gHeapTagChuckolaMario, 0),
                                CHUCKOLA_OBJ_MARIO, -PAIR_HALF_LENGTH, 0);
    mini_obj_list_append(objList, &pair->bros[0]->base);
    pair->bros[1] = bro_init_at(heap_new(sizeof(struct ChuckolaBro), 0, gHeapTagChuckolaLuigi, 0),
                                CHUCKOLA_OBJ_LUIGI, PAIR_HALF_LENGTH, 1);
    mini_obj_list_append(objList, &pair->bros[1]->base);
    pair->line =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagChuckolaLine, 0), CHUCKOLA_OBJ_LINE);
    mini_obj_list_append(objList, pair->line);
    mini_obj_create_sprite(pair->line, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_LINE, 2);
    pair->line->sprite->flags.bits.hold = 1;
    mini_obj_create_sprite(&pair->bros[0]->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_MARIO, 2);
    pair->bros[0]->base.sprite->flags.bits.hold = 1;
    do
    {
        pair->barriers[0] =
            mini_obj_init(heap_new(sizeof(struct MiniObj), 0, followerTag, 0), CHUCKOLA_OBJ_BARRIER);
        mini_obj_list_append(objList, pair->barriers[0]);
        mini_obj_create_sprite(pair->barriers[0], 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_BARRIER, 2);
        mini_obj_hide(pair->barriers[0]);
        mini_obj_create_sprite(&pair->bros[1]->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_LUIGI, 2);
        pair->bros[1]->base.sprite->flags.bits.hold = 1;
        pair->barriers[1] =
            mini_obj_init(heap_new(sizeof(struct MiniObj), 0, followerTag, 0), CHUCKOLA_OBJ_BARRIER);
        mini_obj_list_append(objList, pair->barriers[1]);
        mini_obj_create_sprite(pair->barriers[1], 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_BARRIER, 2);
        mini_obj_hide(pair->barriers[1]);
    } while (0);
    chuckola_pair_place(pair, 0);
    return pair;
}

/* Places the brothers, their barriers and the line around the middle of the pair. */
void chuckola_pair_place(struct ChuckolaPair *pair, u32 mode)
{
    u32 barrier = CHUCKOLA_BRO_BARRIER;
    s32 side;
    s32 offX;
    s32 offZ;
    s32 centerX;
    s32 centerZ;

    for (side = 0; side < 2; side++)
    {
        chuckola_bro_place(pair->bros[side], mode, pair->angle + 0x80, &pair->pos,
                           CHUCKOLA_ANIM_MARIO + side * 2);
        triple_copy(&pair->barriers[side]->pos, &pair->bros[side]->base.pos);
        if (pair->bros[side]->flags & barrier)
            mini_obj_show(pair->barriers[side]);
        else
            mini_obj_hide(pair->barriers[side]);
    }
    triple_copy(&pair->line->pos, &pair->pos);
    pair->line->sprite->rotation = pair->angle << 8;
    offX = pair->cosine * PAIR_HALF_LENGTH;
    centerX = pair->pos.x;
    pair->lineStart.x = centerX - offX;
    offZ = pair->sine * PAIR_HALF_LENGTH;
    centerZ = pair->pos.z;
    pair->lineStart.z = centerZ + offZ;
    pair->lineEnd.x = centerX + offX;
    pair->lineEnd.z = centerZ - offZ;
}

extern const struct MiniObjClass gClassChuckolaRock[];
extern const struct MiniObjClass gClassChuckorok[];
extern const u8 gChuckorokWaitScript[];
/* The step (x, z) of a frame for each combination of the d-pad's keys, DPAD_... >> 4 */
extern const s16 gChuckolaDirectionSteps[][2];
extern const u8 gHeapTagChuckolaRock[];

extern const struct TaskClass gClassChuckolaGame[];
extern const u8 gHeapTagTimeBarGoal[];
extern const s16 gCounterSpriteRecordByLang[];

extern const u8 gHeapTagChuckolaTrail[];

static inline u32 bro_has_flag(struct ChuckolaBro *bro, u16 mask)
{
    return bro->flags & mask;
}

static inline void bro_set_flag(struct ChuckolaBro *bro, u16 mask)
{
    bro->flags |= mask;
}

static inline void play_sound_default(u32 id)
{
    play_sound(id, -1);
}

static inline void bro_clear_flag(struct ChuckolaBro *bro, u32 mask)
{
    bro->flags &= ~mask;
}

/* Fires the barrier of a brother: the rock flies away from the middle of the pair. */
static inline void fire_rock(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 distance;

    bro_clear_flag(bro, CHUCKOLA_BRO_BARRIER);
    play_sound_default(SE_CHUCKOLA_FIRE);
    rock->time = ROCK_LIFETIME;
    sprite_set_anim(rock->base.sprite, CHUCKOLA_ANIM_ROCK_FIRED, 0, NULL, 0);
    distance = bro->distance;
    rock->velocity.x = -distance * (bro->cosine >> 3);
    rock->velocity.z = distance * (bro->sine >> 3);
    rock->state = ROCK_FIRED;
}

static inline void pair_reset(struct ChuckolaPair *pair)
{
    pair->turnSpeed = CHUCKOROKS_TURN_SPEED;
    pair->catchable = 0;
    bro_clear_flag(pair->bros[0], CHUCKOLA_BRO_HIT | CHUCKOLA_BRO_BARRIER);
    bro_clear_flag(pair->bros[1], CHUCKOLA_BRO_HIT | CHUCKOLA_BRO_BARRIER);
}

static inline void trail_step(struct MiniObj *trail, struct MiniObjList *list)
{
    if (trail->sprite->flags.bits.hold)
    {
        mini_obj_list_unlink(list, trail);
        if (trail != NULL)
            MINI_OBJ_DELETE(trail);
    }
}

static inline void time_reset(struct TimeBar *bar)
{
    bar->elapsed = 0;
    bar->boostFrames = 0;
}

static inline void time_boost(struct TimeBar *bar, s32 frames)
{
    bar->boostFrames += frames;
}

static inline u32 time_is_over(struct TimeBar *bar)
{
    if (bar->elapsed >= bar->limit)
        return 1;
    else
        return 0;
}

static inline void time_bar_delete(struct TimeBar *bar)
{
    if (bar->label != NULL)
        MINI_OBJ_DELETE(bar->label);
    if (bar->icon != NULL)
        MINI_OBJ_DELETE(bar->icon);
    heap_delete(bar);
}

/* One frame of the pair: the d-pad moves it, A and B turn it (a hit of one brother turns it too), R and L fire the
   barriers. */
void chuckola_pair_step(struct ChuckolaPair *pair, void *region, struct MiniObjList *list)
{
    s32 i;
    struct KeyRecord *keys = &gSys.keys[0];
    u32 moved;
    s32 stepZ;
    u32 turn;
    s32 stepX;
    u32 dpad;
    struct ChuckolaRock *rock;

    moved = 0;
    turn = 0;
    stepZ = 0;
    stepX = 0;
    if (pair->mode == PAIR_PLAY)
    {
        if (keys->held & DPAD_ANY)
        {
            dpad = (keys->held >> 4) & 0xF;
            stepX = gChuckolaDirectionSteps[dpad][0];
            stepZ = gChuckolaDirectionSteps[dpad][1];
        }
        if (pair->bros[0]->hitTime + pair->bros[1]->hitTime > 0)
        {
            if (pair->bros[0]->hitTime != 0)
                turn = 4;
            if (pair->bros[1]->hitTime != 0)
                turn -= 4;
        }
        else
        {
            if (keys->held & B_BUTTON)
                turn = 2;
            if (keys->held & A_BUTTON)
                turn -= 2;
        }
        if (stepX != 0 || stepZ != 0 || turn != 0)
            moved = 1;
        if ((keys->pressed & R_BUTTON) && bro_has_flag(pair->bros[0], CHUCKOLA_BRO_BARRIER))
        {
            rock = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &pair->bros[0]->base.pos, &pair->pos, ROCK_THROWN);
            mini_obj_list_append(list, &rock->base);
            chuckola_rock_fire(rock, pair->bros[0]);
        }
        else if ((keys->pressed & L_BUTTON) && bro_has_flag(pair->bros[1], CHUCKOLA_BRO_BARRIER))
        {
            rock = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &pair->bros[1]->base.pos, &pair->pos, ROCK_THROWN);
            mini_obj_list_append(list, &rock->base);
            chuckola_rock_fire(rock, pair->bros[1]);
        }
    }
    pair->angle = (pair->angle + turn) & 0xFF;
    pair->bros[0]->sine = pair->bros[1]->sine = pair->sine = SINE(pair->angle);
    pair->bros[0]->cosine = pair->bros[1]->cosine = pair->cosine = COSINE(pair->angle);
    pair->step.x = stepX;
    pair->step.z = stepZ;
    chuckola_field_keep_inside(region, &pair->pos, &pair->step);
    for (i = 0; i < 2; i++)
    {
        mini_obj_keep_frame(&pair->bros[i]->base);
        mini_obj_run_script(&pair->bros[i]->base);
    }
    chuckola_pair_place(pair, moved);
}

/* Sets up a rock or a Barrier Mushroom that flies from src towards dst. */
struct ChuckolaRock *chuckola_rock_init(struct ChuckolaRock *rock, struct Vec3 *src, struct Vec3 *dst,
                                        u32 kind)
{
    u32 angle;
    s32 sinValue;
    s32 cosValue;

    mini_obj_init(&rock->base, CHUCKOLA_OBJ_ROCK);
    rock->base.vtable = gClassChuckolaRock;
    angle = arc_tan2((dst->x - src->x) >> 8, (dst->z - src->z) >> 8) >> 8;
    rock->angle = angle;
    sinValue = gSineTable[angle] / 64;
    cosValue = gCosineTable[angle] / 64;
    rock->velocity.y = 0;
    rock->time = ROCK_LIFETIME;
    if (kind != ROCK_BARRIER_MUSHROOM)
    {
        mini_obj_create_sprite(&rock->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_ROCK, 2);
        rock->state = ROCK_THROWN;
        rock->velocity.x = (cosValue * 9) >> 3;
        rock->velocity.z = (sinValue * 9) >> 3;
        mini_obj_set_pos(&rock->base, src->x + rock->velocity.x, 0, src->z + rock->velocity.z);
    }
    else
    {
        mini_obj_create_sprite(&rock->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_MUSHROOM, 2);
        rock->state = ROCK_BARRIER_MUSHROOM;
        rock->velocity.x = (cosValue * 208) >> 8;
        rock->velocity.z = (sinValue * 208) >> 8;
    }
    return rock;
}

/* A rock that comes near a Chuckorok on its orbit hits it: within `small` px of a hurt one, `big` px of another. */
#define HIT_CHUCKOROKS(small, big)                                      \
    for (chuckorok = (struct Chuckorok *)objs->head; chuckorok != NULL; \
         chuckorok = (struct Chuckorok *)chuckorok->base.next)          \
    {                                                                   \
        if (chuckorok->base.kind == CHUCKOLA_OBJ_CHUCKOROK)             \
        {                                                               \
            dx = (rock->base.pos.x - chuckorok->base.pos.x) >> 8;       \
            dy = (rock->base.pos.z - chuckorok->base.pos.z) >> 8;       \
            distSq = dx * dx + dy * dy;                                 \
            if (IS_HURT(chuckorok))                                     \
            {                                                           \
                if (distSq < (small) * (small))                         \
                {                                                       \
                    HIT_CHUCKOROK(rock, chuckorok);                     \
                    break;                                              \
                }                                                       \
            }                                                           \
            else if (distSq < (big) * (big))                            \
            {                                                           \
                HIT_CHUCKOROK(rock, chuckorok);                         \
                break;                                                  \
            }                                                           \
        }                                                               \
    }

#define HIT_CHUCKOROK(rock, chuckorok)                    \
    (chuckorok)->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY; \
    (chuckorok)->state = CHUCKOROK_HIT;                   \
    (rock)->time = ROCK_LIFETIME;                         \
    (rock)->state = ROCK_HIT

/* One frame of a rock: it flies on and hits whatever its state says, then fades away. */
void chuckola_rock_step(struct ChuckolaRock *rock, struct ChuckolaPair *pair, struct MiniObjList *objs)
{
    struct Chuckorok *chuckorok;
    s32 dx;
    s32 dy;
    s32 distSq;
    s32 relX;
    s32 relY;
    s32 proj;
    s32 cross;
    s32 dist;
    s32 insideSegment;

    triple_add(&rock->base.pos, &rock->velocity);
    switch (rock->state)
    {
    case ROCK_BARRIER_MUSHROOM:
        if (!chuckola_rock_try_catch(rock, pair->bros[0]))
            chuckola_rock_try_catch(rock, pair->bros[1]);
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_THROWN:
        dx = (pair->lineEnd.x - pair->lineStart.x) >> 8;
        dy = (pair->lineEnd.z - pair->lineStart.z) >> 8;
        distSq = dx * dx + dy * dy;
        relX = (rock->base.pos.x - pair->lineStart.x) >> 8;
        relY = (rock->base.pos.z - pair->lineStart.z) >> 8;
        proj = relX * dx + relY * dy;
        if (distSq < proj)
        {
            relX = (pair->lineEnd.x - rock->base.pos.x) >> 8;
            relY = (pair->lineEnd.z - rock->base.pos.z) >> 8;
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
            play_sound(SE_CHUCKOLA_BOUNCE, -1);
            rock->time = ROCK_LIFETIME;
            sprite_set_anim(rock->base.sprite, CHUCKOLA_ANIM_ROCK_BOUNCED, 0, NULL, 0);
            sprite_set_anim(pair->line->sprite, CHUCKOLA_ANIM_LINE, 0, NULL, 0);
            pair->line->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            dx = pair->lineEnd.x - pair->lineStart.x;
            dy = pair->lineEnd.z - pair->lineStart.z;
            proj = DIV((rock->velocity.x * dx + rock->velocity.z * dy) << 4, (dx * dx + dy * dy) >> 8);
            dx = (((dx * proj) >> 12) - rock->velocity.x) << 1;
            dy = (((dy * proj) >> 12) - rock->velocity.z) << 1;
            if (insideSegment)
            {
                rock->velocity.x += dx;
                rock->velocity.z += dy;
            }
            else
            {
                rock->velocity.x = -rock->velocity.x;
                rock->velocity.z = -rock->velocity.z;
            }
            rock->velocity.x += pair->step.x >> 1;
            rock->velocity.z += pair->step.z >> 1;
            rock->state = ROCK_BOUNCED;
        }
        else if (dist <= 6)
        {
            if (!chuckola_rock_touches(rock, pair->bros[0]))
                chuckola_rock_touches(rock, pair->bros[1]);
        }
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_BOUNCED:
        HIT_CHUCKOROKS(10, 18);
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_FIRED:
        HIT_CHUCKOROKS(12, 24);
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_VANISH:
        rock->time = 0;
        rock->state = ROCK_FADE;
    case ROCK_FADE:
        if (++rock->time > 9)
        {
            DELETE_OBJ(objs, rock);
            return;
        }
        rock->base.sprite->scaleX = rock->base.sprite->scaleY = smoothstep_lerp(0x100, 0x10, 10, rock->time);
        break;
    case ROCK_HIT:
        rock->velocity.z = 0;
        rock->velocity.x = 0;
        rock->time = 0;
        rock->state = ROCK_HIT_FADE;
    case ROCK_HIT_FADE:
        if (++rock->time > 19)
        {
            DELETE_OBJ(objs, rock);
            return;
        }
        rock->base.sprite->scaleX = rock->base.sprite->scaleY = smoothstep_lerp(0x200, 0x10, 20, rock->time);
        break;
    }
}

/* A rock against a brother: within 7 px it hits him, or fires his barrier. Returns whether it touched him. */
u8 chuckola_rock_touches(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 dx;
    s32 dz;

    if (bro->hitTime == 0)
    {
        dx = rock->base.pos.x - bro->base.pos.x;
        dz = rock->base.pos.z - bro->base.pos.z;
        if (((dx * dx + dz * dz) >> 8) < ((7 * 7) << 8))
        {
            if (!bro_has_flag(bro, CHUCKOLA_BRO_BARRIER))
            {
                if (!bro_has_flag(bro, CHUCKOLA_BRO_NO_HITS))
                {
                    play_sound(SE_CHUCKOLA_HIT, -1);
                    bro->hitTime = 60;
                    bro_set_flag(bro, CHUCKOLA_BRO_HIT);
                    rock->state = ROCK_HIT;
                }
            }
            else
            {
                fire_rock(rock, bro);
            }
            return 1;
        }
    }
    return 0;
}

/* Sets up a Chuckorok: it comes in from twice the radius of its orbit, over moveTime + 60 frames. */
struct Chuckorok *chuckorok_init(struct Chuckorok *chuckorok, s32 centerX, s32 centerZ, s32 angle,
                                 u32 radiusX, u32 radiusZ, s32 moveTime)
{
    s32 orbitX;
    s32 orbitZ;
    s32 startX;
    s32 startZ;
    struct Sprite *sprite;

    mini_obj_init(&chuckorok->base, CHUCKOLA_OBJ_CHUCKOROK);
    chuckorok->base.vtable = gClassChuckorok;
    mini_obj_create_sprite(&chuckorok->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOROK_ANIM_THROW, 2);
    chuckorok->base.sprite->flags.bits.hold = 1;
    sprite = chuckorok->base.sprite;
    sprite->scaleY = 0x200;
    sprite->scaleX = 0x200;
    chuckorok->stateTimer = 0;
    chuckorok->hitTimer = 0;
    chuckorok->angle = angle;
    chuckorok->baseAngle = angle;
    chuckorok->radiusX = radiusX;
    chuckorok->radiusZ = radiusZ;
    chuckorok->flags = 0;
    chuckorok->hits = 0;
    chuckorok->idleTime = rand_scaled(0, 128);
    triple_set(&chuckorok->center, centerX, 0, centerZ);
    startX = centerX + (((SINE(angle)) * radiusX) << 1);
    startZ = (((COSINE(angle)) * radiusZ) << 1) + centerZ;
    mini_obj_set_pos(&chuckorok->base, startX, 0, startZ);
    orbitX = centerX + (SINE(angle)) * radiusX;
    orbitZ = (COSINE(angle)) * radiusZ + centerZ;
    mini_obj_move_to(&chuckorok->base, orbitX, 0, orbitZ, moveTime + 60, MOVE_EASED);
    mini_obj_set_script(&chuckorok->base, gChuckorokWaitScript);
    chuckorok->state = CHUCKOROK_APPEAR;
    return chuckorok;
}

/* One frame of a Chuckorok, which always looks at the pair. Returns whether it is free to throw something. */
u8 chuckorok_step(struct Chuckorok *chuckorok, struct ChuckolaPair *pair, u32 turn, struct MiniObjList *list)
{
    struct ChuckolaRock *rock;
    struct Sprite *sprite;
    struct MiniObj *trail;
    u32 pairMode;
    s32 scale;

    chuckorok->angle = (turn + chuckorok->baseAngle) & 0xFF;
    mini_obj_keep_frame(&chuckorok->base);
    mini_obj_run_script(&chuckorok->base);
    switch (chuckorok->state)
    {
    case CHUCKOROK_APPEAR:
        if (mini_obj_is_done(&chuckorok->base))
        {
            play_sound(SE_CHUCKOROK_IN_PLACE, -1);
            chuckorok->base.kind = CHUCKOLA_OBJ_CHUCKOROK;
            chuckorok->state = CHUCKOROK_ORBIT;
            sprite = chuckorok->base.sprite;
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
        }
        else
        {
            scale = smoothstep_lerp(0x200, 0x100, 60, chuckorok->stateTimer);
            sprite = chuckorok->base.sprite;
            sprite->scaleY = scale;
            sprite->scaleX = scale;
            chuckorok->stateTimer++;
        }
        break;
    case CHUCKOROK_ORBIT:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            chuckorok->state = CHUCKOROK_FADE_OUT;
            chuckorok->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
        }
        else if (pairMode != PAIR_CHUCKOROKS_STOP)
        {
            chuckorok->idleTime++;
            chuckorok_orbit(chuckorok);
        }
        break;
    case CHUCKOROK_CHARGE:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        if (pairMode != PAIR_CHUCKOROKS_STOP)
            chuckorok_orbit(chuckorok);
        if (++chuckorok->stateTimer >= 30)
        {
            rock = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &chuckorok->base.pos, chuckorok->target, chuckorok->rockKind);
            mini_obj_list_append(list, &rock->base);
            if (IS_HURT(chuckorok))
            {
                mini_obj_set_pos(&rock->base, chuckorok->base.pos.x + (rock->velocity.x << 3), 0,
                                 chuckorok->base.pos.z + (rock->velocity.z << 3));
                sprite_set_anim(chuckorok->base.sprite, CHUCKOROK_ANIM_HURT_THROW, 0, NULL, 0);
            }
            else
            {
                mini_obj_set_pos(&rock->base, chuckorok->base.pos.x + (rock->velocity.x << 4), 0,
                                 chuckorok->base.pos.z + (rock->velocity.z << 4));
                sprite_set_anim(chuckorok->base.sprite, CHUCKOROK_ANIM_THROW, 0, NULL, 0);
            }
            chuckorok->base.sprite->flags.bits.mode = ANIM_HOLD_LAST;
            chuckorok->state = CHUCKOROK_THROWN;
        }
        break;
    case CHUCKOROK_THROWN:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        if (pairMode != PAIR_CHUCKOROKS_STOP)
            chuckorok_orbit(chuckorok);
        if (chuckorok->base.sprite->flags.bits.hold)
        {
            chuckorok->idleTime = rand_scaled(0, 128);
            SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_THROW, CHUCKOROK_ANIM_HURT_THROW);
            chuckorok->base.sprite->flags.bits.hold = 1;
            chuckorok->state = CHUCKOROK_ORBIT;
        }
        break;
    case CHUCKOROK_HIT:
        play_sound(SE_CHUCKOROK_HIT, -1);
        pair->turnSpeed = -pair->turnSpeed;
        pair->score++;
        pair->catchable++;
        SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_HIT, CHUCKOROK_ANIM_HURT_HIT);
        mini_obj_move_to(&chuckorok->base, ORBIT_X(chuckorok, 2), 0, ORBIT_Z(chuckorok, 2), 60, MOVE_STEADY);
        chuckorok->state = CHUCKOROK_KNOCKED;
        chuckorok->hits++;
        /* fall through */
    case CHUCKOROK_KNOCKED:
        if (++chuckorok->hitTimer >= 60)
        {
            chuckorok->stateTimer = 0;
            mini_obj_hide(&chuckorok->base);
            chuckorok->state = CHUCKOROK_GONE;
        }
        else if ((chuckorok->hitTimer & 7) == 1)
        {
            trail = heap_new(sizeof(struct MiniObj), 1, gHeapTagChuckolaTrail, 0);
            mini_obj_list_append(list,
                                 chuckola_trail_init(trail, &chuckorok->base.pos, SINE(chuckorok->angle) << 3,
                                                     COSINE(chuckorok->angle) << 3));
        }
        break;
    case CHUCKOROK_FADE_OUT:
        if (++chuckorok->hitTimer >= 60)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        scale = smoothstep_lerp(0x100, 0x10, 60, chuckorok->hitTimer);
        sprite = chuckorok->base.sprite;
        sprite->scaleY = scale;
        sprite->scaleX = scale;
        break;
    case CHUCKOROK_GONE:
        if (pair->mode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        if (++chuckorok->stateTimer >= 120)
        {
            chuckorok->hitTimer = 0;
            chuckorok->stateTimer = 0;
            chuckorok->state = CHUCKOROK_REAPPEAR;
        }
        break;
    case CHUCKOROK_REAPPEAR:
        if (pair->mode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        chuckorok->idleTime = rand_scaled(0, 128);
        mini_obj_show(&chuckorok->base);
        SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_THROW, CHUCKOROK_ANIM_HURT_THROW);
        chuckorok->base.sprite->flags.bits.hold = 1;
        mini_obj_set_pos(&chuckorok->base, ORBIT_X(chuckorok, 2), 0, ORBIT_Z(chuckorok, 2));
        mini_obj_move_to(&chuckorok->base, ORBIT_X(chuckorok, 1), 0, ORBIT_Z(chuckorok, 1), 60, MOVE_EASED);
        chuckorok->state = CHUCKOROK_APPEAR;
        break;
    }
    chuckorok->base.sprite->rotation = arc_tan2(((pair->pos.z - chuckorok->base.pos.z) << 8) >> 16,
                                                ((pair->pos.x - chuckorok->base.pos.x) << 8) >> 16);
    if (chuckorok->state == CHUCKOROK_ORBIT)
        return 1;
    return 0;
}

struct TimeBar *time_bar_init(struct TimeBar *bar)
{
    bar->icon = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagChuckolaRock, 0), 0);
    mini_obj_create_sprite(bar->icon, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_HOST_WALK, 2);
    bar->icon->pos.y = 160 << 8;
    bar->label = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagTimeBarGoal, 0), 0);
    mini_obj_create_sprite(bar->label, 4, SPRITE_CHUCKOLA_BOUNCE, 0, gCounterSpriteRecordByLang[gSys.lang],
                           2);
    bar->label->pos.x = TIME_BAR_END;
    bar->label->pos.y = 160 << 8;
    bar->boostFrames = 0;
    bar->elapsed = 0;
    bar->limit = 2 * 60 * 60;
    time_bar_step(bar);
    return bar;
}

/* One frame of the clock: the host walks on, or runs at four times the speed while boostFrames last. */
void time_bar_step(struct TimeBar *bar)
{
    mini_obj_keep_frame(bar->icon);
    if (bar->elapsed < bar->limit)
    {
        if (bar->boostFrames != 0)
        {
            bar->boostFrames--;
            bar->elapsed += 4;
            bar->icon->anim = TIME_BAR_ANIM_RUN;
        }
        else
        {
            bar->elapsed++;
            bar->icon->anim = TIME_BAR_ANIM_WALK;
        }
        bar->icon->pos.x = lerp_step(TIME_BAR_START, TIME_BAR_END, bar->limit, bar->elapsed);
    }
    else
    {
        bar->icon->anim = TIME_BAR_ANIM_WALK;
    }
    if (bar->icon->anim != bar->icon->prevAnim)
    {
        switch (bar->icon->anim)
        {
        case TIME_BAR_ANIM_WALK:
            sprite_set_anim(bar->icon->sprite, CHUCKOLA_ANIM_HOST_WALK, 0, NULL, 0);
            break;
        case TIME_BAR_ANIM_RUN:
            sprite_set_anim(bar->icon->sprite, CHUCKOLA_ANIM_HOST_RUN, 0, NULL, 0);
            break;
        }
    }
    mini_obj_place_sprites(bar->icon, 0, 0);
    bar->icon->sprite->depth = 0;
    mini_obj_place_sprites(bar->label, 0, 0);
    bar->label->sprite->depth = 4;
}

/* Moves pos by vel but not over the edge of the field. A step straight against a cut corner turns to go along it; if
   that does not work either, the edge stops it. */
void chuckola_field_keep_inside(void *unused, struct Vec3 *pos, struct Vec3 *vel)
{
    s32 turned;
    s32 x, y;
    s32 dx, dy;
    s32 d;

    turned = 0;
    for (;;)
    {
        x = pos->x + vel->x;
        y = pos->z + vel->z;
        if (vel->x < 0 && vel->z == 0)
        {
            if (y < CORNER_LOW)
            {
                if (x < CORNER_LOW)
                {
                    dx = x - FIELD_LOW;
                    dy = pos->z - FIELD_LOW;
                    if (dx + dy < CORNER_SIZE - 1)
                    {
                        if (turned != 0)
                            x = CORNER_LOW - 1 - dy;
                        else
                        {
                            STEP_ALONG(vel, DPAD_LEFT | DPAD_DOWN);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y >= CORNER_HIGH && x < CORNER_LOW)
            {
                dx = x - FIELD_LOW;
                d = CORNER_HIGH;
                dy = pos->z - d;
                if (pos->z < -CORNER_HIGH)
                    d = 0;
                if (dx < dy)
                {
                    if (turned != 0)
                        x = pos->z - (CORNER_HIGH - FIELD_LOW);
                    else
                    {
                        STEP_ALONG(vel, DPAD_LEFT | DPAD_UP);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x > 0 && vel->z == 0)
        {
            if (y < CORNER_LOW)
            {
                if (x >= CORNER_HIGH)
                {
                    dx = x - CORNER_HIGH;
                    dy = y - FIELD_LOW;
                    if (dx > dy)
                    {
                        if (turned != 0)
                            x = y + (CORNER_HIGH - FIELD_LOW);
                        else
                        {
                            STEP_ALONG(vel, DPAD_RIGHT | DPAD_DOWN);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y >= CORNER_HIGH && x >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;
                if (dx + dy >= CORNER_SIZE)
                {
                    if (turned != 0)
                        x = FIELD_HIGH - 1 - dy;
                    else
                    {
                        STEP_ALONG(vel, DPAD_RIGHT | DPAD_UP);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z < 0 && vel->x == 0)
        {
            if (x < CORNER_LOW)
            {
                if (y < CORNER_LOW)
                {
                    dx = x - FIELD_LOW;
                    dy = y - FIELD_LOW;
                    if (dx + dy < CORNER_SIZE - 1)
                    {
                        if (turned != 0)
                            y = CORNER_LOW - 1 - dx;
                        else
                        {
                            STEP_ALONG(vel, DPAD_RIGHT | DPAD_UP);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x >= CORNER_HIGH && y < CORNER_LOW)
            {
                dx = x - CORNER_HIGH;
                dy = y - FIELD_LOW;
                if (dx > dy)
                {
                    if (turned != 0)
                        y = x - (CORNER_HIGH - FIELD_LOW);
                    else
                    {
                        STEP_ALONG(vel, DPAD_LEFT | DPAD_UP);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z > 0 && vel->x == 0)
        {
            if (x < CORNER_LOW)
            {
                if (y >= CORNER_HIGH)
                {
                    dx = x - FIELD_LOW;
                    dy = y - CORNER_HIGH;
                    if (dx < dy)
                    {
                        if (turned != 0)
                            y = x + (CORNER_HIGH - FIELD_LOW);
                        else
                        {
                            STEP_ALONG(vel, DPAD_RIGHT | DPAD_DOWN);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x >= CORNER_HIGH && y >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;
                if (dx + dy >= CORNER_SIZE)
                {
                    if (turned != 0)
                        y = FIELD_HIGH - 1 - dx;
                    else
                    {
                        STEP_ALONG(vel, DPAD_LEFT | DPAD_DOWN);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x < 0 && vel->z < 0)
        {
            if (x < CORNER_LOW && y < CORNER_LOW)
            {
                dx = x - FIELD_LOW;
                dy = y - FIELD_LOW;
                if (dx + dy < CORNER_SIZE - 1)
                {
                    d = ((CORNER_SIZE - 1 - dy - dx) >> 1) + FIELD_LOW;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x > 0 && vel->z > 0)
        {
            if (x >= CORNER_HIGH && y >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;
                if (dx + dy >= CORNER_SIZE)
                {
                    d = ((CORNER_SIZE - 1 - dy - dx) >> 1) + CORNER_HIGH;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x < 0 && vel->z > 0)
        {
            if (x < CORNER_LOW && y >= CORNER_HIGH)
            {
                dx = x - FIELD_LOW;
                dy = y - CORNER_HIGH;
                if (dx < dy)
                {
                    d = ((dy - dx) >> 1) + dx;
                    x = d + FIELD_LOW;
                    y = d + CORNER_HIGH;
                }
            }
        }
        else if (vel->x > 0 && vel->z < 0)
        {
            if (x >= CORNER_HIGH && y < CORNER_LOW)
            {
                dx = x - CORNER_HIGH;
                dy = y - FIELD_LOW;
                if (dx > dy)
                {
                    d = ((dx - dy) >> 1) + dy;
                    x = d + CORNER_HIGH;
                    y = d + FIELD_LOW;
                }
            }
        }
        break;
    }
    if (x < FIELD_LOW)
        x = FIELD_LOW;
    if (x >= FIELD_HIGH)
        x = FIELD_HIGH - 1;
    if (y < FIELD_LOW)
        y = FIELD_LOW;
    if (y >= FIELD_HIGH)
        y = FIELD_HIGH - 1;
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

/* chuckola_draw_task_init, inline */
static inline struct MiniDrawTask *chuckola_draw_task(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassChuckolaDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}

/* What the host says, from his place on the clock */
#define CHUCKOLA_HOST_SAYS(game, text)                                                \
    dialog_say((game)->window, LANG_TEXT(text), (game)->timeBar->icon->sprite->x + 8, \
               (game)->timeBar->icon->sprite->y - 16, 0)

struct ChuckolaGame *chuckola_game_init(struct ChuckolaGame *game, u8 prio, const u8 *tag)
{
    u16 slots;
    struct MiniDrawTask *task;
    s32 i;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassChuckolaGame;
    timer_init_default(&game->wait);
    timer_set(&game->wait, 0x20);
    fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagChuckolaFade, 0), 8, gHeapTagChuckolaFade,
                     FADE_FROM_BLACK, 0x20);
    game->stage = CHUCKOLA_GAME_START;
    game->step = 0;
    game->stepTime = 0;
    game->record = 0;
    game->flags = 0;
    game->wavePhase = 0;
    game->turn = 0;
    game->bestScore = CHUCKOLA_FIRST_RECORD;
    game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 0);
    write_var(VAR_CHUCKOLA_BEST_SCORE, 0);
    game->record = read_var(VAR_CHUCKOLA_RECORD);
    if (game->record < CHUCKOLA_FIRST_RECORD)
        game->record = CHUCKOLA_FIRST_RECORD;
    if (!game_flag_get(FLAG_CHUCKOLA_VISITED))
    {
        game_flag_set(FLAG_CHUCKOLA_VISITED, 1);
        game->flags |= CHUCKOLA_GAME_OFFER_TUTORIAL | CHUCKOLA_GAME_FIRST_TIME;
    }
    if (game_flag_get(FLAG_CHUCKOLA_RECORD_SET))
        game->flags |= CHUCKOLA_GAME_RECORD_SET;
    LOAD_SPRITE(4, SPRITE_CHUCKOLA_BOUNCE);
    obj_palettes_load(4, SPRITE_CHUCKOLA_BOUNCE, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(3, SPRITE_CHUCKOLA_TRAIL);
    obj_palettes_load(3, SPRITE_CHUCKOLA_TRAIL_COLORS, 0, 0, 0, &slots, -1);
    game->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagChuckolaObjs, 0));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagChuckolaWindow, 0), 1, 2, 0x17, 0xD);
    dialog_set_sound(game->window, SE_CHUCKOLA_TALK);
    task = chuckola_draw_task(heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagChuckolaDrawTask, 0), 8,
                              gHeapTagChuckolaDrawTask);
    game->drawTask = task;
    task->task.parent = &game->task;
    game->banner = banner_init(heap_new(sizeof(struct Banner), 0, gHeapTagChuckolaBanner, 0));
    game->field = heap_new(4, 0, gHeapTagChuckolaField, 0);
    game->timeBar = time_bar_init(heap_new(sizeof(struct TimeBar), 0, gHeapTagChuckolaTimeBar, 0));
    game->scoreLabel = number_label_init(heap_new(sizeof(struct NumberLabel), 0, gHeapTagChuckolaScore, 0));
    vram_load_packed(gChuckolaTiles, (void *)VRAM);
    vram_load_packed(gChuckolaFieldMap, (void *)(VRAM + 0x7000));
    vram_load_packed(gChuckolaFloorMap, (void *)(VRAM + 0x7800));
    if (gSys.gbPlayer == 1)
        vram_load_packed(gChuckolaPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gChuckolaPalettes, BG_PALETTE(0));
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14) | BGCNT_WRAP;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(15) | BGCNT_WRAP;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    game->pair = chuckola_pair_init(heap_new(sizeof(struct ChuckolaPair), 0, gHeapTagChuckolaPair, 0),
                                    game->objs, FIELD_CENTER, 0, FIELD_CENTER);
    game->view = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagChuckolaScore, 0), 4);
    chuckola_game_draw(game);
    for (i = 0; i < 256; i++)
    {
        s32 value = gSineTable[(i * 8) & 0xFF];
        s32 sine;

        if (value < 0)
            value += 63;
        sine = value >> 6;
        value = COSINE(i * 8);
        game->scroll[i][0] = (value >> 6) + 8;
        game->scroll[i][1] = (sine >> 7) + 48;
    }
    gHBlankScrollRows = game->scroll;
    set_irq_callback(IRQ_SLOT_VBLANK, start_hblank_scroll_dma);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF;
    return game;
}

void chuckola_game_destroy(struct ChuckolaGame *game, u32 flags)
{
    game->task.vtable = gClassChuckolaGame;
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    REG_DMA0CNT_H = 0;
    if (game->view != NULL)
        scroller_destroy(game->view, 3);
    if (game->pair != NULL)
        heap_delete(game->pair);
    if (game->scoreLabel != NULL)
        number_label_destroy(game->scoreLabel, 3);
    if (game->timeBar != NULL)
        time_bar_delete(game->timeBar);
    if (game->field != NULL)
        heap_delete(game->field);
    if (game->banner != NULL)
        banner_destroy(game->banner, 3);
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->window != NULL)
        dialog_destroy(game->window, 3);
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->wait, 2);
    task_remove(&game->task, flags);
}

/* One frame of Chuckola Bounce. */
void chuckola_game_step(struct ChuckolaGame *game)
{
    rand_scaled(0, 2);
    switch (game->stage)
    {
    case CHUCKOLA_GAME_START:
        gSys.palMask = -1;
        music_play(0, SONG_CHUCKOLA_BOUNCE, -1);
        game->stage = CHUCKOLA_GAME_FADE_IN;
    case CHUCKOLA_GAME_FADE_IN:
        if (timer_tick(&game->wait))
            game->stage = CHUCKOLA_GAME_MENU;
        else
            chuckola_pair_step(game->pair, game->field, game->objs);
        break;
    case CHUCKOLA_GAME_MENU:
        chuckola_game_menu(game);
        break;
    case CHUCKOLA_GAME_TUTORIAL:
        chuckola_game_tutorial(game);
        break;
    case CHUCKOLA_GAME_PLAY:
        chuckola_game_play(game);
        break;
    case CHUCKOLA_GAME_PAUSED:
        chuckola_game_paused(game);
        break;
    case CHUCKOLA_GAME_FADE_OUT:
        if (timer_tick(&game->wait))
            game->stage = CHUCKOLA_GAME_EXIT;
        break;
    case CHUCKOLA_GAME_EXIT:
        palette_fill(0);
        music_stop(0);
        write_var(VAR_CHUCKOLA_RECORD, game->record);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (game != NULL)
            task_delete(&game->task);
        return;
    }
    scroller_apply(game->view);
    chuckola_game_draw(game);
}

extern const struct MiniObjClass gClassChuckolaTrail[];

/* Makes a Chuckorok throw something at target: it charges first. */
static inline void chuckorok_throw(struct Chuckorok *chuckorok, struct Vec3 *target, u16 rockKind)
{
    chuckorok->target = target;
    chuckorok->rockKind = rockKind;
    chuckorok->stateTimer = 0;
    chuckorok->state = CHUCKOROK_CHARGE;
    SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_CHARGE, CHUCKOROK_ANIM_HURT_CHARGE);
}

/* The talk before the game: welcome, then the question whether to play, to practice or to leave. */
void chuckola_game_menu(struct ChuckolaGame *game)
{
    struct DialogSpot spot;
    u32 flags;

    spot.x = game->timeBar->icon->sprite->x;
    spot.y = game->timeBar->icon->sprite->y - 24;
    flags = 0;
    switch (game->step)
    {
    case CHUCKOLA_MENU_ASK:
        if (++game->stepTime < 60)
            break;
        game->pair->mode = PAIR_NO_INPUT;
        if (game->flags & CHUCKOLA_GAME_FIRST_TIME)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_WELCOME), spot.x, spot.y, flags);
            game->step = CHUCKOLA_MENU_WELCOME;
            break;
        }
        if (game->flags & CHUCKOLA_GAME_RECORD_SET)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_ASK), spot.x, spot.y, flags);
        }
        else
        {
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_FIRST_ASK), spot.x, spot.y, flags);
            if (game->flags & CHUCKOLA_GAME_OFFER_TUTORIAL)
            {
                game->flags &= ~CHUCKOLA_GAME_OFFER_TUTORIAL;
                game->window->startChoice = ANSWER_PRACTICE - 1;
                game->window->choice = ANSWER_PRACTICE - 1;
            }
        }
        game->step = CHUCKOLA_MENU_ANSWER;
        break;
    case CHUCKOLA_MENU_WELCOME:
        if (dialog_update(game->window) != 0)
            break;
        game->flags &= ~CHUCKOLA_GAME_FIRST_TIME;
        game->step = CHUCKOLA_MENU_ASK;
        break;
    case CHUCKOLA_MENU_ANSWER:
        switch (dialog_update(game->window))
        {
        case ANSWER_YES:
            dialog_close(game->window, 0);
            game->step = CHUCKOLA_MENU_START;
            break;
        case ANSWER_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_GOODBYE), spot.x, spot.y, flags);
            game->step = CHUCKOLA_MENU_LEAVE;
            break;
        case ANSWER_PRACTICE:
            dialog_close(game->window, 0);
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_RULES), spot.x, spot.y, flags);
            game->pair->mode = PAIR_CHUCKOROKS_STOP;
            game->step = CHUCKOLA_MENU_START;
            break;
        }
        break;
    case CHUCKOLA_MENU_START:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        if (game->pair->mode == PAIR_CHUCKOROKS_STOP)
        {
            game->stage = CHUCKOLA_GAME_TUTORIAL;
            game->stepTime = 0;
        }
        else
        {
            game->stage = CHUCKOLA_GAME_PLAY;
        }
        game->step = 0;
        break;
    case CHUCKOLA_MENU_LEAVE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        timer_set(&game->wait, 0x20);
        fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagChuckolaFade, 0), 8,
                         gHeapTagChuckolaFade, FADE_TO_BLACK, 0x20);
        game->stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }
    chuckola_pair_step(game->pair, game->field, game->objs);
    sprites_step_anims();
}

extern const u8 gHeapTagChuckorok[];

/* The tutorial: the host explains the rocks, the Barrier Mushroom and the barrier, one after the other. */
void chuckola_game_tutorial(struct ChuckolaGame *game)
{
    struct DialogSpot spot;
    u32 flags;
    struct MiniObj *node;
    struct MiniObj *next;

    spot.x = game->timeBar->icon->sprite->x;
    spot.y = game->timeBar->icon->sprite->y - 24;
    flags = 0;
    switch (game->step)
    {
    case LESSON_CHUCKOROKS_ENTER:
        game->turn = 0;
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            if (++game->stepTime <= 70)
                break;
            game->stepTime = 0;
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_CHUCKOROKS), spot.x, spot.y, flags);
            game->step = LESSON_ROCK_THROWN;
        }
        else
        {
            struct MiniObjList *list = game->objs;
            s32 offset = game->stepTime * sizeof(struct Chuckorok *);
            struct Chuckorok **slot = game->chuckoroks;

            slot = (struct Chuckorok **)((u8 *)slot + offset);
            *slot = NEW_CHUCKOROK(game->stepTime);
            mini_obj_list_append(list, &(*slot)->base);
            game->stepTime++;
        }
        break;
    case LESSON_ROCK_THROWN:
        if (dialog_update(game->window) != 0)
            break;
        game->stepTime = 0;
        dialog_close(game->window, 0);
        chuckorok_throw(game->chuckoroks[5], &game->pair->pos, ROCK_THROWN);
        game->step = LESSON_ROCK_STOPS;
        break;
    case LESSON_ROCK_STOPS:
        if (++game->stepTime <= 60)
            break;
        game->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_ROCK), spot.x, spot.y, flags);
        game->step = LESSON_ROCK_TEXT;
        break;
    case LESSON_ROCK_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->flags &= ~CHUCKOLA_GAME_HOLD;
        game->step = LESSON_ROCK_BOUNCES;
        break;
    case LESSON_ROCK_BOUNCES:
        if (++game->stepTime <= 120)
            break;
        game->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_COLOR), spot.x, spot.y, flags);
        game->step = LESSON_COLOR_TEXT;
        break;
    case LESSON_COLOR_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->flags &= ~CHUCKOLA_GAME_HOLD;
        game->step = LESSON_WAIT_FOR_HIT;
        break;
    case LESSON_WAIT_FOR_HIT:
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) >= CHUCKOROKS)
            break;
        game->stepTime = 0;
        game->step = LESSON_MUSHROOM_THROWN;
        break;
    case LESSON_MUSHROOM_THROWN:
        if (++game->stepTime <= 60)
            break;
        game->stepTime = 0;
        chuckorok_throw(game->chuckoroks[4], &game->pair->bros[0]->base.pos, ROCK_BARRIER_MUSHROOM);
        game->step = LESSON_MUSHROOM_STOPS;
        break;
    case LESSON_MUSHROOM_STOPS:
        if (++game->stepTime <= 60)
            break;
        game->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_MUSHROOM), spot.x, spot.y, flags);
        game->step = LESSON_MUSHROOM_TEXT;
        break;
    case LESSON_MUSHROOM_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->flags &= ~CHUCKOLA_GAME_HOLD;
        game->step = LESSON_CATCH_MUSHROOM;
        game->stepTime = 0;
        break;
    case LESSON_CATCH_MUSHROOM:
        if (!bro_has_flag(game->pair->bros[0], CHUCKOLA_BRO_BARRIER))
            break;
        if (++game->stepTime < 60)
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_BARRIER), spot.x, spot.y, flags);
        game->step = LESSON_BARRIER_TEXT;
        break;
    case LESSON_BARRIER_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        chuckorok_throw(game->chuckoroks[1], &game->pair->bros[0]->base.pos, ROCK_THROWN);
        game->step = LESSON_WAIT_FOR_FIRE;
        break;
    case LESSON_WAIT_FOR_FIRE:
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) >= CHUCKOROKS)
            break;
        game->stepTime = 0;
        game->step = LESSON_BARRIER_OFF;
        break;
    case LESSON_BARRIER_OFF:
        if (++game->stepTime <= 60)
            break;
        game->stepTime = 0;
        dialog_close(game->window, 0);
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_BARRIER_OFF), spot.x, spot.y, flags);
        game->step = LESSON_BARRIER_OFF_TEXT;
        break;
    case LESSON_BARRIER_OFF_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_HOW_MANY), spot.x, spot.y, flags);
        game->pair->mode = PAIR_ENDING;
        game->step = LESSON_OVER;
        break;
    case LESSON_OVER:
        if (dialog_update(game->window) != 0)
            break;
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK_AWAY) != 0)
            break;
        game->pair->score = 0;
        dialog_close(game->window, 0);
        game->step = CHUCKOLA_MENU_ASK;
        game->stage = CHUCKOLA_GAME_MENU;
        break;
    }
    if (!(game->flags & CHUCKOLA_GAME_HOLD))
    {
        node = game->objs->head;
        while (node != NULL)
        {
            next = node->next;
            switch (node->kind)
            {
            case CHUCKOLA_OBJ_CHUCKOROK:
            case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
                chuckorok_step((struct Chuckorok *)node, game->pair, 0, game->objs);
                break;
            case CHUCKOLA_OBJ_ROCK:
                chuckola_rock_step((struct ChuckolaRock *)node, game->pair, game->objs);
                break;
            case CHUCKOLA_OBJ_TRAIL:
                trail_step(node, game->objs);
                break;
            }
            node = next;
        }
    }
    chuckola_pair_step(game->pair, game->field, game->objs);
    sprites_step_anims();
}

/* One round: first the record is shown, then the Chuckoroks come in and throw until the time is over. At the end the
   host tells the result and asks whether to play again. */
void chuckola_game_play(struct ChuckolaGame *game)
{
    s32 rocks;
    s32 longestWait;
    struct Chuckorok *thrower;
    struct MiniObj *node;
    struct MiniObj *next;
    u16 kind;

    switch (game->step)
    {
    case ROUND_SHOW_RECORD:
        game->turn = 0;
        game->stepTime = 0;
        game->pair->mode = PAIR_NO_INPUT;
        number_label_show(game->scoreLabel, 1);
        game->step = ROUND_RECORD_SHOWN;
    case ROUND_RECORD_SHOWN:
        number_label_set_value(game->scoreLabel, game->record);
        if (!number_label_is_done(game->scoreLabel))
            break;
        timer_set(&game->wait, 30);
        game->step = ROUND_HIDE_RECORD;
        break;
    case ROUND_HIDE_RECORD:
        if (!timer_tick(&game->wait))
            break;
        number_label_hide(game->scoreLabel);
        game->step = ROUND_SHOW_SCORE;
        break;
    case ROUND_SHOW_SCORE:
        if (!number_label_is_done(game->scoreLabel))
            break;
        chuckola_game_show_score(game);
        number_label_set_value(game->scoreLabel, 0);
        number_label_show(game->scoreLabel, 0);
        game->step = ROUND_CHUCKOROKS_ENTER;
        break;
    case ROUND_CHUCKOROKS_ENTER:
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            game->pair->mode = PAIR_PLAY;
            if (++game->stepTime <= 40)
                break;
            game->stepTime = 0;
            banner_show_level(game->banner, 0);
            game->step = ROUND_PLAY;
        }
        else
        {
            mini_obj_list_append(game->objs, &NEW_CHUCKOROK(game->stepTime)->base);
            game->stepTime++;
        }
        break;
    case ROUND_PLAY:
        game->turn = (game->turn + game->pair->turnSpeed) & 0xFFFF;
        if (time_is_over(game->timeBar))
        {
            game->pair->mode = PAIR_ENDING;
            game->step = ROUND_TIME_OVER;
            game->stepTime = 0;
        }
        break;
    case ROUND_TIME_OVER:
        if (++game->stepTime > 120)
        {
            if (game->pair->score > game->bestScore)
            {
                game->bestScore = game->pair->score;
                write_var(VAR_CHUCKOLA_BEST_SCORE, game->bestScore);
                game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 1);
            }
            if (game->pair->score > game->record)
            {
                number_label_flash_text(game->scoreLabel);
                game->record = game->pair->score;
                if (!game_flag_get(FLAG_CHUCKOLA_RECORD_SET))
                {
                    game_flag_set(FLAG_CHUCKOLA_RECORD_SET, 1);
                    CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_FIRST_RECORD);
                    game->step = ROUND_LEAVE;
                }
                else
                {
                    CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_RECORD);
                    game->step = ROUND_SAY_SCORE;
                }
            }
            else
            {
                CHUCKOLA_HOST_SAYS(game, TEXT_GAME_OVER);
                game->step = ROUND_SAY_SCORE;
            }
        }
        pair_reset(game->pair);
        break;
    case ROUND_SAY_SCORE:
        if (dialog_update(game->window) == 0 && number_label_is_done(game->scoreLabel))
        {
            CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_ASK_AGAIN);
            game->step = ROUND_ANSWER;
        }
        pair_reset(game->pair);
        break;
    case ROUND_ANSWER:
        switch (dialog_update(game->window))
        {
        case ANSWER_YES:
            dialog_close(game->window, 0);
            number_label_hide(game->scoreLabel);
            game->step = ROUND_AGAIN;
            break;
        case ANSWER_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            number_label_hide(game->scoreLabel);
            game->step = ROUND_SAY_GOODBYE;
            break;
        }
        break;
    case ROUND_AGAIN:
        if (!number_label_is_done(game->scoreLabel))
            break;
        chuckola_game_hide_score(game);
        game->step = ROUND_SHOW_RECORD;
        time_reset(game->timeBar);
        game->pair->score = 0;
        game->pair->catchable = 0;
        break;
    case ROUND_SAY_GOODBYE:
        if (!number_label_is_done(game->scoreLabel))
            break;
        CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_GOODBYE);
        chuckola_game_hide_score(game);
        game->step = ROUND_LEAVE;
        break;
    case ROUND_LEAVE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        timer_set(&game->wait, 0x20);
        fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagChuckolaFade, 0), 8,
                         gHeapTagChuckolaFade, FADE_TO_BLACK, 0x20);
        game->stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }

    rocks = 0;
    longestWait = 0;
    thrower = NULL;
    node = game->objs->head;
    while (node != NULL)
    {
        next = node->next;
        switch (node->kind)
        {
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
            if (chuckorok_step((struct Chuckorok *)node, game->pair, game->turn >> 8, game->objs))
            {
                if (longestWait < ((struct Chuckorok *)node)->idleTime)
                {
                    thrower = (struct Chuckorok *)node;
                    longestWait = ((struct Chuckorok *)node)->idleTime;
                }
            }
            else if (((struct Chuckorok *)node)->state == CHUCKOROK_CHARGE)
            {
                rocks++;
            }
            break;
        case CHUCKOLA_OBJ_ROCK:
            chuckola_rock_step((struct ChuckolaRock *)node, game->pair, game->objs);
            rocks++;
            break;
        case CHUCKOLA_OBJ_TRAIL:
            trail_step(node, game->objs);
            break;
        }
        node = next;
    }

    if (thrower != NULL && rocks < CHUCKOLA_MAX_ROCKS && rand_scaled(0, 8) == 0)
    {
        if (game->pair->catchable > 3)
        {
            game->pair->catchable -= 4;
            kind = ROCK_BARRIER_MUSHROOM;
        }
        else
        {
            kind = ROCK_THROWN;
        }
        if (rand_scaled(0, 1) == 0)
            chuckorok_throw(thrower, &game->pair->bros[0]->base.pos, kind);
        else
            chuckorok_throw(thrower, &game->pair->bros[1]->base.pos, kind);
    }

    chuckola_pair_step(game->pair, game->field, game->objs);
    banner_update(game->banner);
    number_label_update(game->scoreLabel);
    if (game->pair->mode == PAIR_PLAY)
    {
        if (bro_has_flag(game->pair->bros[0], CHUCKOLA_BRO_HIT))
        {
            bro_clear_flag(game->pair->bros[0], CHUCKOLA_BRO_HIT);
            time_boost(game->timeBar, CHUCKOLA_HIT_BOOST);
        }
        else if (bro_has_flag(game->pair->bros[1], CHUCKOLA_BRO_HIT))
        {
            bro_clear_flag(game->pair->bros[1], CHUCKOLA_BRO_HIT);
            time_boost(game->timeBar, CHUCKOLA_HIT_BOOST);
        }
        time_bar_step(game->timeBar);
    }
    else if (game->pair->mode == PAIR_ENDING)
    {
        game->timeBar->boostFrames = 0;
        time_bar_step(game->timeBar);
    }
    sprites_step_anims();
}

/* Places everything for the frame. The view follows the pair at half its speed; BG3 waves, by a scroll table whose
   first row moves on. */
void chuckola_game_draw(struct ChuckolaGame *game)
{
    struct ChuckolaPair *pair = game->pair;
    s32 x = (pair->pos.x + FIELD_CENTER) / 2 - (120 << 8);
    s32 z = (pair->pos.z + FIELD_CENTER) / 2 - (80 << 8);
    struct MiniObj *obj;
    s32 row;

    x = CLAMP_FROM_0(x, 16 << 8);
    z = CLAMP_FROM_0(z, 96 << 8);
    scroller_set_pos(game->view, x, z);
    for (obj = game->objs->head; obj != NULL; obj = obj->next)
    {
        mini_obj_place_sprites(obj, game->view->pixelX, game->view->pixelY);
        switch (obj->kind)
        {
        case CHUCKOLA_OBJ_MARIO:
        case CHUCKOLA_OBJ_LUIGI:
            obj->sprite->depth = 0x40;
            break;
        case CHUCKOLA_OBJ_BARRIER:
            obj->sprite->depth = 0x20;
            break;
        case CHUCKOLA_OBJ_LINE:
            obj->sprite->depth = 0x80;
            break;
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
            obj->sprite->depth = 0x80;
            break;
        case CHUCKOLA_OBJ_ROCK:
        case CHUCKOLA_OBJ_TRAIL:
            obj->sprite->depth = 0x10;
            break;
        }
    }
    if (game->flags & CHUCKOLA_GAME_SHOW_SCORE)
        number_label_set_value(game->scoreLabel, game->pair->score);
    game->wavePhase = (game->wavePhase + 1) & 0xFF;
    row = (SINE(game->wavePhase) >> 4) + 16;
    gHBlankScrollRows = game->scroll[row > 1 ? (row > 31 ? 31 : row) : 1];
}

/* Draws the sprites of the frame: sorts them, then writes them to the OAM buffer. */
void chuckola_draw_task_step(void)
{
    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
}

void chuckola_game_hide_score(struct ChuckolaGame *game)
{
    game->flags &= ~CHUCKOLA_GAME_SHOW_SCORE;
}

void chuckola_game_show_score(struct ChuckolaGame *game)
{
    game->flags |= CHUCKOLA_GAME_SHOW_SCORE;
}

/* START goes on with the game. */
void chuckola_game_paused(struct ChuckolaGame *game)
{
    if (gSys.keys[0].pressed & START_BUTTON)
        game->stage = CHUCKOLA_GAME_PLAY;
}

void chuckola_field_destroy(void *field, u32 flags)
{
    if (flags & 1)
        heap_delete(field);
}

void chuckola_field_init(void)
{
}

void time_bar_boost(struct TimeBar *bar, s32 frames)
{
    time_boost(bar, frames);
}

s32 time_bar_is_over(struct TimeBar *bar)
{
    if (bar->elapsed >= bar->limit)
        return 1;
    else
        return 0;
}

void time_bar_reset(struct TimeBar *bar)
{
    time_reset(bar);
}

void time_bar_destroy(struct TimeBar *bar, u32 flags)
{
    if (bar->label != NULL)
        MINI_OBJ_DELETE(bar->label);
    if (bar->icon != NULL)
        MINI_OBJ_DELETE(bar->icon);
    if (flags & 1)
        heap_delete(bar);
}

/* The trail vanishes once its animation is over. */
void chuckola_trail_step(struct MiniObj *trail, struct MiniObjList *list)
{
    trail_step(trail, list);
}

void chuckola_trail_destroy(struct MiniObj *trail, u32 flags)
{
    trail->vtable = gClassChuckolaTrail;
    mini_obj_destroy(trail, flags);
}

struct MiniObj *chuckola_trail_init(struct MiniObj *trail, struct Vec3 *pos, s32 offX, s32 offZ)
{
    mini_obj_init(trail, CHUCKOLA_OBJ_TRAIL);
    trail->vtable = gClassChuckolaTrail;
    mini_obj_create_sprite(trail, 3, SPRITE_CHUCKOLA_TRAIL, 0, 0, 2);
    trail->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(trail, pos->x - offX, pos->y, pos->z - offZ);
    return trail;
}

void chuckorok_start_throw(struct Chuckorok *chuckorok, struct Vec3 *target, u16 rockKind)
{
    chuckorok_throw(chuckorok, target, rockKind);
}

/* Moves a Chuckorok on along its orbit once it has got where it was going. */
void chuckorok_orbit(struct Chuckorok *chuckorok)
{
    if (mini_obj_is_done(&chuckorok->base))
        mini_obj_move_to(&chuckorok->base, ORBIT_X(chuckorok, 1), 0, ORBIT_Z(chuckorok, 1), 22, MOVE_STEADY);
}

void chuckorok_destroy(struct MiniObj *chuckorok, u32 flags)
{
    chuckorok->vtable = gClassChuckorok;
    mini_obj_destroy(chuckorok, flags);
}

/* A Barrier Mushroom against a brother: within 12 px it wraps him in a barrier. Returns whether it did. */
u8 chuckola_rock_try_catch(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 dx;
    s32 dz;

    if (bro_has_flag(bro, CHUCKOLA_BRO_BARRIER))
        return 0;
    dx = rock->base.pos.x - bro->base.pos.x;
    dz = rock->base.pos.z - bro->base.pos.z;
    if (((dx * dx + dz * dz) >> 8) >= ((12 * 12) << 8))
        return 0;
    play_sound(SE_CHUCKOLA_BARRIER, -1);
    bro_set_flag(bro, CHUCKOLA_BRO_BARRIER);
    rock->state = ROCK_HIT;
    return 1;
}

void chuckola_rock_fire(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 distance;

    bro_clear_flag(bro, CHUCKOLA_BRO_BARRIER);
    play_sound(SE_CHUCKOLA_FIRE, -1);
    rock->time = ROCK_LIFETIME;
    sprite_set_anim(rock->base.sprite, CHUCKOLA_ANIM_ROCK_FIRED, 0, NULL, 0);
    distance = bro->distance;
    rock->velocity.x = -distance * (bro->cosine >> 3);
    rock->velocity.z = distance * (bro->sine >> 3);
    rock->state = ROCK_FIRED;
}

void chuckola_rock_destroy(struct MiniObj *rock, u32 flags)
{
    rock->vtable = gClassChuckolaRock;
    mini_obj_destroy(rock, flags);
}

void chuckola_pair_reset(struct ChuckolaPair *pair)
{
    pair_reset(pair);
}

void chuckola_pair_destroy(struct ChuckolaPair *pair, u32 flags)
{
    if (flags & 1)
        heap_delete(pair);
}

void chuckola_bro_destroy(struct MiniObj *bro, u32 flags)
{
    bro->vtable = gClassChuckolaBro;
    mini_obj_destroy(bro, flags);
}

struct ChuckolaBro *chuckola_bro_init(struct ChuckolaBro *bro, u32 kind, s32 distance, u32 index)
{
    return bro_init_at(bro, kind, distance, index);
}

/* At each VBlank: the first row of the scroll table goes to BG3, and DMA 0 copies one more at each HBlank. */
void start_hblank_scroll_dma(void)
{
    REG_BG3HOFS = ((u16 *)gHBlankScrollRows)[0];
    REG_BG3VOFS = ((u16 *)gHBlankScrollRows)[1];
    DMA_START(0, (u16 *)gHBlankScrollRows + 2, REG_ADDR_BG3HOFS,
              DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
}

void chuckola_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gClassChuckolaDrawTask;
    task_remove(&drawTask->task, flags);
}

struct MiniDrawTask *chuckola_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    return chuckola_draw_task(drawTask, prio, tag);
}

u32 chuckorok_has_flag(struct Chuckorok *chuckorok, u32 mask)
{
    u8 has = (chuckorok->flags & mask) != 0;

    return has;
}

void chuckorok_clear_flag(struct Chuckorok *chuckorok, u16 mask)
{
    chuckorok->flags &= ~mask;
}

void chuckorok_set_flag(struct Chuckorok *chuckorok, u16 mask)
{
    chuckorok->flags |= mask;
}

u32 chuckola_bro_has_flag(struct ChuckolaBro *bro, u32 mask)
{
    u8 has = (bro->flags & mask) != 0;

    return has;
}

void chuckola_bro_clear_flag(struct ChuckolaBro *bro, u16 mask)
{
    bro->flags &= ~mask;
}

void chuckola_bro_set_flag(struct ChuckolaBro *bro, u16 mask)
{
    bro->flags |= mask;
}
