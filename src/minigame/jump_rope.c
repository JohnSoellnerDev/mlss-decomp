/* agbcc: -fno-builtin */
/* Jump-rope minigame: its text windows and tiles, rope and grid lines, the turners and
 * brothers, shots and orbiters, and the screen state machine. */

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

// Text codes: 0xFF00 | code (any other character prints).
#define DLG_CODE_MASK 0xFFE0
#define DLG_CODE 0xFF00
#define DLG_CHAR 0  // (not a code)
#define DLG_PAGE 1  // clear the window and start again at the top
#define DLG_FAST 3  // print the rest up to the next stop at once
#define DLG_CHOICE 4  // a choice starts here
#define DLG_END 10
#define DLG_ALIGN 11 // + byte: the line is left-aligned (0), centred (1) or right-aligned (2)
#define DLG_WAIT 12 // + byte: frames to wait
#define DLG_BRANCH 13 // + byte: goes to one of two texts (by whether the byte is 0), then back
#define DLG_STOP 17 // + byte: wait for A (byte 1: another arrow), or let the player choose

extern const u8 gHeapTagTileCanvasTiles[];
extern const u8 gHeapTagTileCanvasSpans[];
extern const u8 gHeapTagTileCanvasCode[];
extern const u32 gJumpRopeFillTile[];
extern u8 fill_rect_4bpp_clip[];

struct TileCanvas *tile_canvas_init(struct TileCanvas *obj, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 pool, ByteArg hasSpans)
{
    u32 spans = hasSpans.value;
    s32 i;
    s32 j;
    u16 *map;
    u32 size;
    u8 *code;

    obj->tilesBlock = NULL;
    obj->tiles = NULL;
    obj->spansBlock = NULL;
    obj->spans = NULL;
    obj->charBase = NULL;
    obj->mapBase = NULL;
    obj->palette = NULL;
    obj->codeBlock = NULL;
    obj->code = NULL;
    if (pool == 0)
        obj->tilesBlock = heap_alloc_block(0, 0x201F, gHeapTagTileCanvasTiles);
    else
        obj->tilesBlock = heap_alloc_block(1, 0x201F, gHeapTagTileCanvasTiles);
    obj->tiles = (u32 *)(((u32)obj->tilesBlock + 0x1F) & ~0x1F);
    CpuFastFill(0, obj->tiles, 0x2000);
    obj->hasSpans = spans;
    if (spans != 0)
    {
        obj->spansBlock = heap_alloc_block(0, 0x403, gHeapTagTileCanvasSpans);
        obj->spans = (u32 *)(((u32)obj->spansBlock + 3) & ~3);
    }
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    obj->charBase = (u8 *)0x06000000 + charBlock * 0x4000;
    obj->mapBase = (u16 *)(0x06000000 + screenBlock * 0x800);
    obj->palette = BG_PALETTE(palette);
    map = obj->mapBase;
    for (i = 0; i < 0x400; i++)
        map[i] = (palette << 12) | 0x100;
    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            map[i * 32 + j] = (i * 16 + j) | (palette << 12);
    }
    tile_canvas_ramp_palette(obj, 0x1F, 0x1F, 0x1F);
    CpuFastCopy(gJumpRopeFillTile, obj->charBase + 0x2000, 0x20);
    CpuFastCopy(obj->tiles, obj->charBase, 0x2000);
    obj->scrollX = -0x38;
    obj->scrollY = -0x10;
    switch (layer)
    {
    case 0:
        REG_BUF_BG0CNT = (screenBlock << 8) | (charBlock << 2);
        obj->hofs = &REG_BUF_BG0HOFS;
        obj->vofs = &REG_BUF_BG0HOFS + 1;
        break;
    case 1:
        REG_BUF_BG1CNT = (screenBlock << 8) | (charBlock << 2) | 1;
        obj->hofs = &REG_BUF_BG1HOFS;
        obj->vofs = &REG_BUF_BG1HOFS + 1;
        break;
    case 2:
        REG_BUF_BG2CNT = (screenBlock << 8) | (charBlock << 2) | 2;
        obj->hofs = &REG_BUF_BG2HOFS;
        obj->vofs = &REG_BUF_BG2HOFS + 1;
        break;
    case 3:
        REG_BUF_BG3CNT = (screenBlock << 8) | (charBlock << 2) | 3;
        obj->hofs = &REG_BUF_BG3HOFS;
        obj->vofs = &REG_BUF_BG3HOFS + 1;
        break;
    }
    size = (u32)frame_9slice_tiles - (u32)fill_rect_4bpp_clip;
    obj->codeBlock = heap_alloc_block(0, size + 3, gHeapTagTileCanvasCode);
    code = (u8 *)(((u32)obj->codeBlock + 3) & ~3);
    CpuCopy32(fill_rect_4bpp_clip, code, size);
    obj->code = code;
    return obj;
}

extern const u8 gHeapTagDialogFrame[];
extern u32 gWindowTileGraphics[][8];
extern const u8 gHeapTagDialogTiles[];
extern const u8 gHeapTagDialogPrinter[];

struct DialogWindow *dialog_init(struct DialogWindow *win, u16 layer, u16 charBlock, u16 screenBlock,
                                 u16 palette)
{
    u32 zero;
    s32 i;
    s32 j;
    u16 *map;
    u32 attr;
    u32 size;
    u32 codeSize;
    const u8 *src;
    u8 *code;
    void *tiles;
    u8 *charBase;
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
    win->state = 1;
    win->wait = 0;
    win->returnText = NULL;
    win->choiceCount = 0;
    win->choice = 0;
    win->startChoice = 0;
    win->soundOn = 0;
    win->soundId = 0;
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    win->charBase = (u8 *)0x06000000 + charBlock * 0x4000;
    win->mapBase = (u16 *)(0x06000000 + screenBlock * 0x800);
    win->palette = BG_PALETTE(palette);
    src = gTextPalettes;
    if (gSys.gbPlayer)
        src += 0x20;
    CpuFastCopy(src, win->palette, 0x20);
    win->tilesBlock = heap_alloc_block(1, 0x301F, gHeapTagDialogTiles);
    if (win->tilesBlock == NULL)
        return win;
    win->frame.tiles = (u8 *)(((u32)win->tilesBlock + 0x1F) & ~0x1F);
    zero = 0;
    cpu_fast_set(&zero, win->frame.tiles, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_set(&zero, &win->printer, CPU_SET_SRC_FIXED | CPU_SET_32BIT | 0x14 / 4);
    map = win->mapBase;
    attr = palette << 12;
    for (i = 0; i < 0x400; i++)
        map[i] = attr | 0x180;
    for (i = 0, tiles = win->frame.tiles, charBase = win->charBase; i < 12; i++)
    {
        for (j = 0; j < 32; j++)
            map[i * 32 + j] = (i * 32 + j) | (palette << 12);
    }
    CpuFastCopy(tiles, charBase, 0x3000);
    CpuFastCopy(gJumpRopeFillTile, win->charBase + 0x3000, 0x20);
    switch (layer)
    {
    case 0:
        REG_BUF_BG0CNT = (screenBlock << 8) | (charBlock << 2);
        win->hofs = (s16 *)&REG_BUF_BG0HOFS;
        win->vofs = (s16 *)&REG_BUF_BG0HOFS + 1;
        break;
    case 1:
        REG_BUF_BG1CNT = (screenBlock << 8) | (charBlock << 2) | 1;
        win->hofs = (s16 *)&REG_BUF_BG1HOFS;
        win->vofs = (s16 *)&REG_BUF_BG1HOFS + 1;
        break;
    case 2:
        REG_BUF_BG2CNT = (screenBlock << 8) | (charBlock << 2) | 2;
        win->hofs = (s16 *)&REG_BUF_BG2HOFS;
        win->vofs = (s16 *)&REG_BUF_BG2HOFS + 1;
        break;
    case 3:
        REG_BUF_BG3CNT = (screenBlock << 8) | (charBlock << 2) | 3;
        win->hofs = (s16 *)&REG_BUF_BG3HOFS;
        win->vofs = (s16 *)&REG_BUF_BG3HOFS + 1;
        break;
    }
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
    code = (u8 *)(((u32)win->codeBlock + 3) & ~3);
    CpuCopy32(frame_9slice_tiles, code, codeSize);
    win->code = code;
    sprite_load_tiles(2, 0x8003, -1, 1);
    sprite_load_tile_map(2, 0x8003, -1, 1);
    obj_palettes_load(2, 0x8001, 0, 0, 0, (u16 *)&slot, -1);
    prio = layer & 3;
    win->cursor = sprite_new(2, 0x8003, 0, -1, -1, -1, -1);
    win->cursor->priority.bits.prio0 = prio;
    win->cursor->depth = 0xFFFF;
    win->tail = sprite_new(2, 0x8003, 0, -1, -1, -1, -1);
    win->tail->priority.bits.prio0 = prio;
    win->tail->depth = -1;
    return win;
}

/*
 * Fills the window's nine 4bpp tiles (0x120 bytes, cleared first) from three
 * source tiles: gfx[0] goes to tile 8, gfx[1] to tile 0 and gfx[2] to tile 4. Tiles 1 and
 * 5 are those two flipped vertically, tiles 2 and 3 are gfx[1] transposed, and tiles 6
 * and 7 are gfx[2] mirrored sideways and flipped again.
 */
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

/* Windows stay 4 px inside the 240x160 screen. */
#define WIN_MARGIN 4
#define WIN_MAX_RIGHT (240 - WIN_MARGIN)
#define WIN_MAX_BOTTOM (160 - WIN_MARGIN)

/*
 * Lays a frameless window out for a text block: src[0] is the width and src[1] the height in
 * tiles, the text follows at src + 2. The window is kept on screen, the dialog state is reset
 * and the BG is scrolled so the window shows at (x, y). Unlike dialog_open, no frame is drawn.
 */
void dialog_open_plain(struct DialogWindow *win, u8 *src, s32 x, s32 y)
{
    dialog_clear(win);
    win->frame.x = x;
    if (x < WIN_MARGIN)
    {
        win->frame.x = WIN_MARGIN;
    }
    win->frame.y = y;
    if (y < WIN_MARGIN)
    {
        win->frame.y = WIN_MARGIN;
    }
    win->frame.width = src[0];
    win->frame.height = src[1];
    if (win->frame.x + (win->frame.width << 3) > WIN_MAX_RIGHT)
    {
        win->frame.x = WIN_MAX_RIGHT - (win->frame.width << 3);
    }
    if (win->frame.y + (win->frame.height << 3) > WIN_MAX_BOTTOM)
    {
        win->frame.y = WIN_MAX_BOTTOM - (win->frame.height << 3);
    }
    text_printer_setup(&win->printer, win->frame.tiles, 0x20, 0xC,
                       (((0x20 - win->frame.width) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 0);
    text_set_string(&win->printer, 0, 6, src + 2);
    win->wait = 0;
    win->returnText = NULL;
    win->choiceCount = 0;
    win->choice = 0;
    win->startChoice = 0;
    win->state = DIALOG_PRINTING;
    sprite_turn_off(win->cursor);
    *win->hofs = -win->frame.x;
    *win->vofs = -win->frame.y;
    dialog_upload_tiles(win);
}

/*
 * Lays a text window out for a text block: src[0] is the text width (the window gets 4 tiles
 * more, 3-30 tiles), src[1] the line height (+2, 3-12 tiles), the text follows at src + 2.
 * The window is kept on screen, its frame is redrawn, the dialog state is reset and the BG
 * is scrolled so the window shows at (x, y).
 */
void dialog_open(struct DialogWindow *win, u8 *src, s32 x, s32 y)
{
    s32 w;
    s32 h;
    s32 lines;

    dialog_clear(win);
    win->frame.x = x;
    if (x < WIN_MARGIN)
    {
        win->frame.x = WIN_MARGIN;
    }
    win->frame.y = y;
    if (y < WIN_MARGIN)
    {
        win->frame.y = WIN_MARGIN;
    }
    w = src[0] + 4;
    if (w > 3)
    {
        if (w > 30)
        {
            w = 30;
        }
    }
    else
    {
        w = 3;
    }
    win->frame.width = w;
    lines = src[1];
    // Both branches are the same; the original has the test.
    if (lines == 2 || lines == 4 || lines == 5 || lines + 1 > 12)
    {
        h = lines + 2;
    }
    else
    {
        h = lines + 2;
    }
    if (h > 3)
    {
        if (h > 12)
        {
            h = 12;
        }
    }
    else
    {
        h = 3;
    }
    win->frame.height = h;
    if (win->frame.x + (win->frame.width << 3) > WIN_MAX_RIGHT)
    {
        win->frame.x = WIN_MAX_RIGHT - (win->frame.width << 3);
    }
    if (win->frame.y + (win->frame.height << 3) > WIN_MAX_BOTTOM)
    {
        win->frame.y = WIN_MAX_BOTTOM - (win->frame.height << 3);
    }
    text_printer_setup(&win->printer, win->frame.tiles, 0x20, 0xC,
                       (((0x20 - win->frame.width) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 2);
    text_set_string(&win->printer, 0, 6, src + 2);
    // Calls the RAM copy of frame_9slice_tiles_routine.
    ((void (*)(void *))(win->code + (frame_9slice_tiles_routine - frame_9slice_tiles)))(&win->frame);
    win->wait = 0;
    win->returnText = NULL;
    win->choiceCount = 0;
    win->choice = 0;
    win->startChoice = 0;
    win->state = DIALOG_PRINTING;
    sprite_turn_off(win->cursor);
    *win->hofs = -win->frame.x;
    *win->vofs = -win->frame.y;
    dialog_upload_tiles(win);
}

/* Opens a text window for a message at the anchor (x, y) and places it beside the anchor
 * so it doesn't cover the anchor: the size comes from the message's header bytes (columns, lines),
 * flags & 0xF picks the horizontal position (1: left margin, 2: right edge, else centred on x),
 * flags & 0xF0 == 0x10 picks the 4-tile sprite load, and flags & 0xF00 == 0x100 sets the cursor bit. */
void dialog_say(struct DialogWindow *win, u8 *src, s32 x, s32 y, u32 flags)
{
    s32 cols;
    s32 rows;
    s32 textLines;
    s32 widthPx;
    s32 heightPx;
    s32 boxX;
    s32 boxY;
    cols = src[0] + 4;
    if (cols > 3)
    {
        if (cols > 30)
        {
            cols = 30;
        }
    }
    else
    {
        cols = 3;
    }
    widthPx = cols << 3;
    textLines = src[1];
    if ((((textLines == 2) || (textLines == 4)) || (textLines == 5)) || ((textLines + 1) > 12))
    {
        rows = textLines + 2;
    }
    else
    {
        rows = textLines + 2;
    }
    if (rows > 3)
    {
        if (rows > 12)
        {
            rows = 12;
        }
    }
    else
    {
        rows = 3;
    }
    heightPx = rows << 3;
    switch (flags & 0xF)
    {
    case 1:
        boxX = WIN_MARGIN;
        break;

    case 2:
        boxX = WIN_MAX_RIGHT;
        break;

    default:
        boxX = x - (widthPx / 2);
        break;
    }

    boxY = (y - heightPx) - 12;
    if (boxY < WIN_MARGIN)
    {
        if (boxY)
        {
            boxY = y + 12;
        }
        else
        {
            boxY = y + 12;
        }
    }
    if (boxX < WIN_MARGIN)
    {
        boxX = WIN_MARGIN;
    }
    if (boxY < WIN_MARGIN)
    {
        boxY = WIN_MARGIN;
    }
    if ((boxX + widthPx) > WIN_MAX_RIGHT)
    {
        boxX = WIN_MAX_RIGHT - widthPx;
    }
    if ((boxY + heightPx) > WIN_MAX_BOTTOM)
    {
        boxY = WIN_MAX_BOTTOM - heightPx;
    }
    if ((boxX + 16) > x)
    {
        boxX = x - 16;
    }
    else if (((boxX + widthPx) - 16) < x)
    {
        boxX = (x - widthPx) + 16;
    }
    if (((boxY - 12) < y) && (((boxY + heightPx) + 12) > y))
    {
        if ((y - boxY) < (heightPx / 2))
        {
            boxY = y + 12;
            if ((boxY + heightPx) > WIN_MAX_BOTTOM)
            {
                boxY = (y - heightPx) - 12;
            }
        }
        else
        {
            boxY = (y - heightPx) - 12;
            if (boxY < WIN_MARGIN)
            {
                boxY = y + 12;
            }
        }
    }
    dialog_open(win, src, boxX, boxY);
    if ((flags & 0xF0) == 0x10)
    {
        sprite_set_anim(win->tail, 4, -1, NULL, 0);
    }
    else
    {
        sprite_set_anim(win->tail, 2, -1, NULL, 0);
    }
    if ((flags & 0xF00) == 0x100)
    {
        win->tail->oam.flip.x = 1;
    }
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

#define DLG_KEYS_PREVIOUS 0x60 // left, up
#define DLG_KEYS_NEXT 0x90 // right, down

extern u8 *gDialogJumpTargetFlagNonzero;
extern u8 *gDialogJumpTargetFlagZero;

/* One frame of a text window: prints the next character (all of them up to the next stop once
   A is pressed), with the typing sound, and runs the text codes (DLG_*). Returns DIALOG_BUSY
   while it runs, 0 once the text has ended, and after a choice the chosen one (1 for the
   first) or DIALOG_CANCEL for B. */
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
                ((void (*)(void *))(win->code + (frame_9slice_tiles_routine - frame_9slice_tiles)))(
                    &win->frame);
                win->printer.x = 0xC;
                win->printer.y = 0x14;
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
                win->choicePos[win->choiceCount][0] = win->frame.x + win->printer.x + 0xB;
                win->choicePos[win->choiceCount][1] = win->frame.y + win->printer.y - 7;
                if (win->choiceCount == 0 && win->soundOn != 0)
                {
                    sound_stop_song(win->soundId);
                    win->soundOn = 0;
                }
                if (win->choiceCount == win->startChoice)
                {
                    sprite_set_anim(win->cursor, 0, -1, NULL, 0);
                    sprite_turn_on(win->cursor);
                    win->cursor->x = win->choicePos[win->choiceCount][0];
                    win->cursor->y = win->choicePos[win->choiceCount][1];
                }
                win->choiceCount++;
                continue;
            case DLG_END:
                if (win->soundOn != 0)
                {
                    sound_stop_song(win->soundId);
                    win->soundOn = 0;
                }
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
                    x = ((((win->frame.height - 1) << 19) >> 16) - width + 0xA) >> 1;
                    break;
                case 2:
                    x = (((win->frame.height - 1) << 16) >> 13) - width - 4;
                    break;
                }
                text_set_string(&win->printer, 0, x, win->printer.text);
                continue;
            }
            case DLG_WAIT:
                win->wait = *win->printer.text;
                win->printer.text++;
                if (win->soundOn != 0)
                {
                    sound_stop_song(win->soundId);
                    win->soundOn = 0;
                }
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
                if (win->soundOn != 0)
                {
                    sound_stop_song(win->soundId);
                    win->soundOn = 0;
                }
                if (*win->printer.text == 1)
                {
                    sprite_set_anim(win->cursor, 6, -1, NULL, 0);
                }
                else
                {
                    sprite_set_anim(win->cursor, 1, -1, NULL, 0);
                }
                sprite_turn_on(win->cursor);
                // the arrow goes in the window's bottom right corner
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
                play_sound(0x4E, -1);
            }
            else if (input->pressed & DLG_KEYS_NEXT)
            {
                if (++win->choice >= win->choiceCount)
                {
                    win->choice = 0;
                }
                play_sound(0x4E, -1);
            }
            win->cursor->x = win->choicePos[win->choice][0];
            win->cursor->y = win->choicePos[win->choice][1];
            if (input->pressed & A_BUTTON)
            {
                play_sound(0x60, -1);
                sprite_turn_off(win->cursor);
                win->state = DIALOG_PRINTING;
                return win->choice + 1;
            }
            if (input->pressed & B_BUTTON)
            {
                play_sound(0x60, -1);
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

/* One frame of a slide: eases the window from its place to (slideX, slideY). Returns 1 once the slide
 * is over. */
u8 dialog_slide_step(struct DialogWindow *win)
{
    if (win->slideTime > win->slideLength)
        return 1;
    *win->hofs = -smoothstep_lerp(win->frame.x, win->slideX, win->slideLength, win->slideTime);
    *win->vofs = -smoothstep_lerp(win->frame.y, win->slideY, win->slideLength, win->slideTime);
    win->slideTime += 1;
    return 0;
}

/* Starts sliding the window to (x, y), kept inside the screen, over `steps` frames; hides the
 * cursor and the tail. */
void dialog_slide_to(struct DialogWindow *win, s32 x, s32 y, s32 steps)
{
    s32 width;
    s32 height;

    win->slideTime = 0;
    win->slideLength = steps;
    if (x <= 3)
        x = 4;
    if (y <= 3)
        y = 4;
    width = win->frame.width << 3;
    if (x + width > 0xEC)
        x = 0xEC - width;
    height = win->frame.height << 3;
    if (y + height > 0x9C)
        y = 0x9C - height;
    win->slideX = x;
    win->slideY = y;
    sprite_turn_off(win->cursor);
    sprite_turn_off(win->tail);
}

static inline void dialog_upload(struct DialogWindow *win)
{
    dma_cancel_request((u32)win->charBase);
    dma_copy_or_queue(win->frame.tiles, win->charBase, 0x3000, 0x20, 0);
}

/* Runs one dialog step, then copies the window's tiles to VRAM. Returns the step's status. */
s32 dialog_update(struct DialogWindow *win)
{
    u32 status;

    status = dialog_step(win);
    dialog_upload(win);
    return status;
}

/* Clears the window's tile buffer and hides the cursor and the tail. */
void dialog_clear(struct DialogWindow *win)
{
    CpuFastFill(0, win->frame.tiles, 0x3000);
    sprite_turn_off(win->cursor);
    sprite_turn_off(win->tail);
}

/* Clears the window (dialog_clear), with flush nonzero in VRAM too. */
void dialog_close(struct DialogWindow *win, u8 flush)
{
    dialog_clear(win);
    if (flush != 0)
        dialog_upload(win);
}

/* Copies the window's tiles to VRAM, in place of a copy that is still pending. */
void dialog_upload_tiles(struct DialogWindow *win)
{
    dma_cancel_request((u32)win->charBase);
    dma_copy_or_queue(win->frame.tiles, win->charBase, 0x3000, 0x20, 0);
}

/* Returns p[1] + 2 kept within 3..12: the level of a state pair. The branch on p[1] is part of the
 * original's code and has no effect on the result. */
s32 dialog_text_height(u32 unused, u8 *p)
{
    s32 kind;
    s32 level;

    kind = p[1];
    if (kind == 2 || kind == 4 || kind == 5 || ++kind > 0xC)
    {
        level = p[1] + 2;
    }
    else
    {
        level = p[1] + 2;
    }
    if (level > 3)
    {
        if (level > 0xC)
            level = 0xC;
    }
    else
    {
        level = 3;
    }
    return level;
}

/* Returns state[0] + 4 kept within 3..30: the level of a state byte. The first argument is unused. */
s32 dialog_text_width(u32 unused, u8 *state)
{
    s32 level;

    level = state[0] + 4;
    if (level > 3)
    {
        if (level > 0x1E)
            level = 0x1E;
    }
    else
    {
        level = 3;
    }
    return level;
}

/* Frees a text window: resets the layer's scroll position, frees its sprites, its buffers and the
 * shared text state, with flags bit 0 the window too. */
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

/* Fills the collected rows (spans) of a polygon with a color, when the canvas has a row buffer. */
void tile_canvas_fill_spans(struct TileCanvas *canvas, u32 color)
{
    void (*draw)(u32 *, u32 *, u32);
    u16 colorIndex;

    colorIndex = color;
    if (canvas->hasSpans)
    {
        draw = CANVAS_ROUTINE(void (*)(u32 *, u32 *, u32), canvas, span_fill_rows);
        draw(canvas->tiles, canvas->spans, colorIndex);
    }
}

/* Adds the three edges of a triangle to the rows, `edges` being 8 bytes each, when the canvas has a row
 * buffer. */
void tile_canvas_add_triangle(struct TileCanvas *canvas, u32 edges)
{
    u32 routineOffset;

    if (canvas->hasSpans)
    {
        routineOffset = span_extents_line - fill_rect_4bpp_clip;
        ((void (*)(u32 *, u32))(canvas->code + routineOffset))(canvas->spans, edges);
        ((void (*)(u32 *, u32))(canvas->code + routineOffset))(canvas->spans, edges + 8);
        ((void (*)(u32 *, u32))(canvas->code + routineOffset))(canvas->spans, edges + 0x10);
    }
}

/* Empties the rows (from 10000 to -10000), when the canvas has a row buffer. */
void tile_canvas_clear_spans(struct TileCanvas *canvas)
{
    void (*fn)(u32 *, u32, s32);

    if (canvas->hasSpans)
    {
        fn = CANVAS_ROUTINE(void (*)(u32 *, u32, s32), canvas, span_clear_rows);
        fn(canvas->spans, 10000, -10000);
    }
}

/* Sets color `index` of the canvas' palette. */
void tile_canvas_set_color(struct TileCanvas *canvas, u32 index, u32 red, u32 green, u32 blue)
{
    u32 value;
    u16 *table;
    u16 *dst;

    value = (u16)red;
    green <<= 16;
    blue <<= 16;
    table = canvas->palette;
    dst = (u16 *)((index << 1) + (u32)table);
    value |= green >> 11;
    value |= blue >> 6;
    *dst = value;
}

/* Fills the canvas' 16-color palette with a ramp from black (color 0) toward (red, green, blue)
   in 16 steps, each color an RGB555 value from lerp_step; built two colors per loop pass
   on the stack and copied with one CpuFastSet of 8 words. */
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

/* Draws a line one pixel wide on the canvas; `line` is its two end points. */
void tile_canvas_draw_line(struct TileCanvas *canvas, u32 line, u16 color)
{
    void (*draw)(u32 *, u32, u32);

    draw = CANVAS_ROUTINE(void (*)(u32 *, u32, u32), canvas, line_1px_4bpp);
    draw(canvas->tiles, line, color);
}

/* Draws a line three pixels wide on the canvas; `line` is its two end points. */
void tile_canvas_draw_thick_line(struct TileCanvas *canvas, u32 line, u16 color)
{
    void (*fn)(u32 *, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32), canvas, line_3px_4bpp);
    fn(canvas->tiles, line, color);
}

/* Draws a dot of 2x2 pixels on the canvas. */
void tile_canvas_draw_dot2(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    void (*fn)(u32 *, u32, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot2x2_4bpp_clip);
    fn(canvas->tiles, x, y, color);
}

/* Draws a dot with pixel_4bpp_clip on the canvas. */
void tile_canvas_draw_pixel(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    void (*fn)(u32 *, u32, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, pixel_4bpp_clip);
    fn(canvas->tiles, x, y, color);
}

/* Draws a dot of 3x3 pixels on the canvas. */
void tile_canvas_draw_dot3(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    void (*fn)(u32 *, u32, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot3x3_4bpp_clip);
    fn(canvas->tiles, x, y, color);
}

/* Fills a rectangle of the canvas. */
void tile_canvas_fill_rect(struct TileCanvas *canvas, u32 rect, u16 color)
{
    void (*draw)(u32 *, u32, u32);

    draw = CANVAS_ROUTINE(void (*)(u32 *, u32, u32), canvas, fill_rect_4bpp_clip_routine);
    draw(canvas->tiles, rect, color);
}

/* Clears the canvas' tile buffer. */
void tile_canvas_clear(struct TileCanvas *canvas)
{
    CpuFastFill(0, canvas->tiles, 0x2000);
}

/* Copies the canvas' tiles to VRAM and sets the scroll position of its layer. */
void tile_canvas_upload(struct TileCanvas *canvas)
{
    dma_copy_or_queue(canvas->tiles, canvas->charBase, 0x2000, 0x20, 0);
    *canvas->hofs = canvas->scrollX;
    *canvas->vofs = canvas->scrollY;
}

/* Sets the canvas' scroll position, written by tile_canvas_upload. */
void tile_canvas_scroll(struct TileCanvas *canvas, s32 scrollX, s32 scrollY)
{
    canvas->scrollX = scrollX;
    canvas->scrollY = scrollY;
}

/* Frees the canvas' buffers, with flag bit 0 the canvas too. */
void tile_canvas_destroy(struct TileCanvas *canvas, u32 flag)
{
    heap_free(canvas->codeBlock);
    if (canvas->spansBlock != NULL)
        heap_free(canvas->spansBlock);
    heap_free(canvas->tilesBlock);
    if ((flag & 1) != 0)
        heap_delete(canvas);
}

/* Refreshes an object after its flags change: releases or updates its sprites (bit 0x2 of the halfword at
 * 0x6C picks release), updates its frame flags, then sets the sprite's four 2-bit priority fields to 3 when
 * value is more than 0x800 below the object's stored height at 0x3C, otherwise to 2. */
void border_bro_draw(struct BorderBro *obj, s32 value)
{
    u32 flags;
    struct Sprite *sprite;

    flags = obj->hitTime << 16;
    if (flags != 0)
    {
        if (((flags >> 17) & 1) != 0)
            mini_obj_hide(&obj->base);
        else
            mini_obj_show(&obj->base);
    }
    else
    {
        mini_obj_show(&obj->base);
    }
    mini_obj_update_frame(&obj->base);
    if (value < obj->base.jumpY - 0x800)
    {
        sprite = obj->base.sprite;
        sprite->priority.bits.prio3 = 3;
        sprite->priority.bits.prio2 = 3;
        sprite->priority.bits.prio1 = 3;
        sprite->priority.bits.prio0 = 3;
    }
    else
    {
        sprite = obj->base.sprite;
        sprite->priority.bits.prio3 = 2;
        sprite->priority.bits.prio2 = 2;
        sprite->priority.bits.prio1 = 2;
        sprite->priority.bits.prio0 = 2;
    }
}

/*
 * Jump-rope figure: when its animation mode or facing has changed, loads the sprite record for
 * the pair (modes 0-3; mode 0 also sets bit 4 of the sprite's attr12). Draws the sprite behind the
 * rope (priority 3) while the figure is at y <= 0x87FF and in front of it (2) otherwise, then
 * updates its shadow for the jump height (mini_obj_update_shadow).
 */
void border_turner_draw(struct MiniObj *obj)
{
    s32 mode;
    const u8 *dirRecords;
    void *sprite;

    if (!(obj->anim == obj->prevAnim && obj->frame == obj->prevFrame))
    {
        mode = obj->anim;
        if (mode <= 3)
        {
            if (mode >= 0)
            {
                sprite = obj->sprite;
                dirRecords = gBorderBroRecords + 4;
                sprite_set_anim(sprite, dirRecords[obj->frame] + (gBorderTurnerRecords + 1)[mode], 0, NULL,
                                0);
                if (obj->anim == 0)
                    *&obj->sprite->flags.byte |= 0x10;
            }
        };
    }
    if (obj->pos.z <= 0x87FF)
    {
        *&obj->sprite->priority.byte |= 3;
    }
    else
    {
        s32 bits;
        s32 prio;

        bits = obj->sprite->priority.byte;
        prio = -4;
        prio &= bits;
        prio |= 2;
        obj->sprite->priority.byte = prio;
    }
    mini_obj_update_shadow(obj);
}

/* Sets obj's class to gClassBorderFlagpole and gives it four 0x6C-byte children (kinds 3-6), each put in
 * list, with a sprite of art 0x5002 (A: anim 1, B: anim 2, both priority 3; C and D: anim 10,
 * priority 1) and its own object script. Returns obj. */
struct BorderFlagpole *border_flagpole_init(struct BorderFlagpole *obj, struct MiniObjList *list)
{
    obj->vtable = gClassBorderFlagpole;
    obj->flag = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderFlag, 0), 3);
    mini_obj_list_append(list, obj->flag);
    obj->pole = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderPole, 0), 4);
    mini_obj_list_append(list, obj->pole);
    obj->fireworks = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderFireworks, 0), 5);
    mini_obj_list_append(list, obj->fireworks);
    obj->score = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderScore, 0), 6);
    mini_obj_list_append(list, obj->score);
    mini_obj_create_sprite(obj->flag, 4, 0x5002, 0, 1, 3);
    mini_obj_create_sprite(obj->pole, 4, 0x5002, 0, 2, 3);
    mini_obj_create_sprite(obj->fireworks, 4, 0x5002, 0, 0xA, 1);
    mini_obj_create_sprite(obj->score, 4, 0x5002, 0, 0xA, 1);
    mini_obj_run_new_script(obj->flag, gBorderFlagPlaceScript);
    mini_obj_run_new_script(obj->pole, gBorderPolePlaceScript);
    mini_obj_run_new_script(obj->fireworks, gBorderFireworksHideScript);
    mini_obj_run_new_script(obj->score, gBorderScoreHideScript);
    return obj;
}

extern const struct TaskClass gClassBorderDrawTask[];
extern const struct MiniObjClass gClassBorderTurner[];
extern const struct MiniObjClass gClassBorderBro[];
extern const u8 gHeapTagBorderFade[];
extern const u8 gHeapTagRopeCode[];

// border_turner_init, inlined: a rope turner.
static inline struct MiniObj *rope_turner_init(struct MiniObj *obj, const void *table)
{
    mini_obj_init(obj, 1);
    obj->vtable = gClassBorderTurner;
    mini_obj_create_sprite(obj, 4, 0x5001, 0, 0, 3);
    mini_obj_create_shadow(obj, 0, 0x1000, 0, 0, 3);
    mini_obj_run_new_script(obj, table);
    border_turner_draw(obj);
    return obj;
}

// border_bro_init, inlined: one of the brothers.
static inline struct BorderBro *rope_brother_init(struct BorderBro *obj, u32 sprite, const void *table)
{
    mini_obj_init(&obj->base, 0);
    obj->base.vtable = gClassBorderBro;
    border_bro_reset(obj);
    mini_obj_create_sprite(&obj->base, 0, sprite, 1, 0, 2);
    mini_obj_create_shadow(&obj->base, 0, 0x1000, 0, 0, 3);
    mini_obj_run_new_script(&obj->base, table);
    mini_obj_set_records(&obj->base, gBorderBroRecords);
    border_bro_draw(obj, 0);
    return obj;
}

// rope_init, inlined: copies the path routines to RAM and clears the points.
static inline struct Rope *rope_init_inline(struct Rope *obj, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *p;
    u32 code;
    s32 i;

    p = heap_alloc_block(0, size + 3, gHeapTagRopeCode);
    obj->codeBlock = p;
    code = ((u32)p + 3) & ~3;
    CpuCopy32(path_step_main, (void *)code, size);
    obj->code = (void *)code;
    for (i = 0; i < ROPE_POINTS; i++)
    {
        triple_set(&obj->points[i], 0, 0, 0);
        triple_set(&obj->velocities[i], 0, 0, 0);
        triple_set(&obj->prevPoints[i], 0, 0, 0);
    }
    obj->gravity = gravity;
    obj->damping = damping;
    obj->segmentLength = segmentLength;
    return obj;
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

struct BorderJump *border_jump_init(struct BorderJump *obj, u8 prio, const u8 *tag)
{
    s32 i;
    s32 bx;
    s32 bz;
    u16 slots;
    struct MiniDrawTask *drawTask;
    s32 ax;
    s32 az;
    s32 *p;
    s32 level;

    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gClassBorderJump;
    timer_init_default(&obj->wait);
    timer_set(&obj->wait, 0x20);
    fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagBorderFade, 0), 8, gHeapTagBorderFade,
                     FADE_FROM_BLACK, 0x20);
    obj->phase = 0;
    obj->step = 0;
    write_var(0x1CD8, 0);
    game_var_write(0x11, 0);
    obj->openLevels = read_var(0x1CDE);
    level = obj->openLevels;
    if (level > 1)
    {
        if (level > 5)
            level = 5;
    }
    else
    {
        level = 1;
    }
    obj->openLevels = level;
    obj->level = level;
    obj->score = 0;
    obj->flags = 0;
    if (!game_flag_get(0x1F4))
        obj->flags |= 0x20;
    if (!game_flag_get(0x1F5))
    {
        game_flag_set(0x1F5, 1);
        obj->flags |= 0xC0;
    }
    obj->flags |= 0x11;
    script_gates_open_all();
    vram_load_packed(gBorderTiles, (void *)0x06000000);
    vram_load_packed(gBorderMap, (void *)0x06007000);
    if (gSys.gbPlayer == 1)
        vram_load_packed(gBorderPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gBorderPalettes, BG_PALETTE(0));
    obj->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagBorderObjs, 0));
    {
        u16 soundId;
        struct DialogWindow *window =
            dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagBorderWindow, 0), 1, 2, 0x17, 0xD);

        obj->window = window;
        soundId = 0x6E;
        window->soundId = 0;
        window->soundId = soundId;
    }
    obj->canvas = tile_canvas_init(heap_new(sizeof(struct TileCanvas), 0, gHeapTagBorderCanvas, 0), 2, 3,
                                   0x1D, 0xE, 0, (u8)0);
    tile_canvas_set_color(obj->canvas, 1, 4, 4, 4);
    tile_canvas_set_color(obj->canvas, 2, 0x10, 6, 0);
    tile_canvas_set_color(obj->canvas, 3, 0x1F, 0x1A, 0);
    tile_canvas_set_color(obj->canvas, 4, 0, 0, 0x1F);
    drawTask = heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagBorderDrawTask, 0);
    task_insert(&drawTask->task, 8, gHeapTagBorderDrawTask);
    drawTask->task.vtable = gClassBorderDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    obj->drawTask = drawTask;
    drawTask->task.parent = &obj->task;
    obj->banner = banner_init(heap_new(sizeof(struct Banner), 0, gHeapTagBorderBanner, 0));
    obj->view = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagBorderScroller, 0), 8);
    scroller_set_pos(obj->view, 0x800, 0x2000);
    scroller_step(obj->view);
    REG_BUF_BG3CNT = 0xE03;
    REG_BUF_DISPCNT = 0x1E40;
    sprite_load_tiles(0, 0x1001, -1, 1);
    sprite_load_tile_map(0, 0x1001, -1, 1);
    obj_palettes_load(0, 0x1001, 0, 0, 0, &slots, -1);
    sprite_load_tiles(0, 0x1002, -1, 1);
    sprite_load_tile_map(0, 0x1002, -1, 1);
    obj_palettes_load(0, 0x1002, 0, 0, 0, &slots, -1);
    sprite_load_tiles(0, 0x105F, -1, 1);
    sprite_load_tile_map(0, 0x105F, -1, 1);
    sprite_load_tiles(0, 0x107D, -1, 1);
    sprite_load_tile_map(0, 0x107D, -1, 1);
    sprite_load_tiles(0, 0x105D, -1, 1);
    sprite_load_tile_map(0, 0x105D, -1, 1);
    sprite_load_tiles(0, 0x107B, -1, 1);
    sprite_load_tile_map(0, 0x107B, -1, 1);
    sprite_load_tiles(0, 0x1000, -1, 1);
    sprite_load_tile_map(0, 0x1000, -1, 1);
    obj_palettes_load(0, 0x1000, 0, 0, 0, &slots, -1);
    sprite_load_tiles(4, 0x5002, -1, 1);
    sprite_load_tile_map(4, 0x5002, -1, 1);
    obj_palettes_load(4, 0x5002, 0, 0, 0, &slots, -1);
    sprite_load_tiles(4, 0x5001, -1, 1);
    sprite_load_tile_map(4, 0x5001, -1, 1);
    obj_palettes_load(4, 0x5001, 0, 0, 0, &slots, -1);
    obj->flagpole = border_flagpole_init(
        heap_new(sizeof(struct BorderFlagpole), 0, gHeapTagBorderFlagpole, 0), obj->objs);
    obj->missMarks = miss_marks_init(heap_new(sizeof(struct MissMarks), 0, gHeapTagBorderMissMarks, 0));
    if (obj->flags & 0x20)
    {
        {
            struct MiniObjList *list1 = obj->objs;
            mini_obj_list_append(list1, obj->turners[0] = rope_turner_init(
                                            heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner0, 0),
                                            gBorderTurner0PlaceLeftScript));
        }
        {
            struct MiniObjList *list2 = obj->objs;
            mini_obj_list_append(list2, obj->turners[1] = rope_turner_init(
                                            heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner1, 0),
                                            gBorderTurner1PlaceLeftScript));
        }
        {
            struct MiniObjList *list3 = obj->objs;
            mini_obj_list_append(list3, &(obj->bros[0] = rope_brother_init(
                                              heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderMario, 0),
                                              0x1001, gBorderMarioPlaceRightScript))
                                             ->base);
        }
        {
            struct MiniObjList *list4 = obj->objs;
            mini_obj_list_append(list4, &(obj->bros[1] = rope_brother_init(
                                              heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderLuigi, 0),
                                              0x1002, gBorderLuigiPlaceRightScript))
                                             ->base);
        }
        border_jump_start_bros(obj, gBorderMarioEnterRightScript, gBorderLuigiEnterRightScript);
    }
    else
    {
        {
            struct MiniObjList *list1 = obj->objs;
            mini_obj_list_append(list1, obj->turners[0] = rope_turner_init(
                                            heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner0, 0),
                                            gBorderTurner0PlaceRightScript));
        }
        {
            struct MiniObjList *list2 = obj->objs;
            mini_obj_list_append(list2, obj->turners[1] = rope_turner_init(
                                            heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner1, 0),
                                            gBorderTurner1PlaceRightScript));
        }
        {
            struct MiniObjList *list3 = obj->objs;
            mini_obj_list_append(list3, &(obj->bros[0] = rope_brother_init(
                                              heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderMario, 0),
                                              0x1001, gBorderMarioPlaceLeftScript))
                                             ->base);
        }
        {
            struct MiniObjList *list4 = obj->objs;
            mini_obj_list_append(list4, &(obj->bros[1] = rope_brother_init(
                                              heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderLuigi, 0),
                                              0x1002, gBorderLuigiPlaceLeftScript))
                                             ->base);
        }
        border_jump_start_bros(obj, gBorderMarioEnterLeftScript, gBorderLuigiEnterLeftScript);
    }
    p = (s32 *)rope_init_inline(heap_new(sizeof(struct Rope), 0, gHeapTagRope, 0), 0x20, 0xE8, 0x600);
    obj->rope = (struct Rope *)p;
    ax = obj->turners[0]->pos.x;
    az = obj->turners[0]->pos.z;
    bx = obj->turners[1]->pos.x;
    bz = obj->turners[1]->pos.z;
    i = 0;
    {
        s32 *pts;
        struct MiniObjList *list;
        struct Scroller *cam;
        struct MiniObj *a;

        cam = obj->view;
        list = obj->objs;
        pts = p;
        a = obj->turners[0];
        for (; i < 15; i++)
        {
            s32 *py;
            u32 y;
            s32 off;

            p[i * 3] = (bx - ax) * i / 14 + ax;
            y = a->pos.y + a->jumpY;
            // the y word of point i: +4, then the point's byte offset
            py = pts + 1;
            off = i * 12;
            *(s32 *)((u8 *)py + off) = y - 0x800;
            p[i * 3 + 2] = (bz - az) * i / 14 + az;
        }
        mini_obj_list_place_sprites(list, 0, cam->pixelY);
    }
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF;
    return obj;
}

/* Destructor of the jump-rope minigame: saves the levels cleared to var 0x1CDE (and sets tween
 * flag 0x1F4 after more than one), destroys and frees every child object, the windows and the
 * timer, then removes the task (flags bit 0: free it too). */
void border_jump_destroy(struct BorderJump *obj, u32 flags)
{
    struct Rope *path;
    struct BorderFlagpole *children;
    struct MiniDrawTask *drawTask;
    struct MiniObjList *objs;

    obj->task.vtable = gClassBorderJump;
    write_var(0x1CDE, obj->openLevels);
    if (obj->openLevels > 1)
        game_flag_set(0x1F4, 1);
    path = obj->rope;
    if (path != NULL)
    {
        heap_free(path->codeBlock);
        heap_delete(path);
    }
    if (obj->missMarks != NULL)
        miss_marks_destroy(obj->missMarks, 3);
    children = obj->flagpole;
    if (children != NULL)
        MINI_OBJ_DELETE(children);
    if (obj->view != NULL)
        scroller_destroy(obj->view, 3);
    if (obj->banner != NULL)
        banner_destroy(obj->banner, 3);
    drawTask = obj->drawTask;
    if (drawTask != NULL)
        task_delete(&drawTask->task);
    if (obj->canvas != NULL)
        tile_canvas_destroy(obj->canvas, 3);
    if (obj->window != NULL)
        dialog_destroy(obj->window, 3);
    objs = obj->objs;
    if (objs != NULL)
        MINI_OBJ_DELETE(objs);
    minigame_free_sprites();
    task_resume(obj->task.parent);
    timer_destroy(&obj->wait, 2);
    task_remove(&obj->task, flags);
}

// The jump-rope minigame, one frame: runs the current phase (ROPE_JUMP_PHASE_*), then keeps
// turner B's sprite word 0x14 at twice turner A's and moves the scroll tween's shadow.
void border_jump_step(struct BorderJump *obj)
{
    switch (obj->phase)
    {
    case BORDER_JUMP_START:
        gSys.palMask = -1;
        music_play(0, 4, -1); // song 4 on player slot 0
        obj->phase = BORDER_JUMP_FADE_IN;
        break;
    case BORDER_JUMP_FADE_IN:
        if (timer_tick(&obj->wait) != 0)
            obj->phase = BORDER_JUMP_MENU;
        else
            border_jump_move_rope(obj);
        break;
    case BORDER_JUMP_MENU:
        border_jump_menu(obj);
        break;
    case BORDER_JUMP_TUTORIAL:
        border_jump_tutorial(obj);
        break;
    case BORDER_JUMP_PLAY:
        border_jump_play(obj);
        break;
    case BORDER_JUMP_PAUSED:
        border_jump_paused(obj);
        break;
    case BORDER_JUMP_FADE_OUT:
        if (timer_tick(&obj->wait) != 0)
            obj->phase = BORDER_JUMP_EXIT;
        break;
    case BORDER_JUMP_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (obj != NULL)
            task_delete(&obj->task);
        return;
    default:
        break;
    }
    obj->turners[1]->sprite->palMask = obj->turners[0]->sprite->palMask << 1;
    scroller_apply(obj->view);
}

extern const u8 gBorderJumpScript[];

extern const struct MiniObjClass gClassBorderEmote[];

// Like border_emote_init: a class-Eb58 sprite object at (x, y, z).
static inline struct MiniObj *emote_init(struct MiniObj *obj, u32 arg, u32 x, s32 y, u32 z)
{
    mini_obj_init(obj, 2);
    obj->vtable = gClassBorderEmote;
    mini_obj_create_sprite(obj, 2, 0x8004, 0, arg, 1);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(obj, x, y, z);
    mini_obj_wait(obj, 0x1E);
    return obj;
}

static inline void start_bros(struct BorderJump *obj, const void *table_a, const void *table_b)
{
    mini_obj_start_script(&obj->bros[0]->base, table_a);
    mini_obj_start_script(&obj->bros[1]->base, table_b);
}

static inline void start_turners(struct BorderJump *obj, const void *table_a, const void *table_b)
{
    mini_obj_start_script(obj->turners[0], table_a);
    mini_obj_start_script(obj->turners[1], table_b);
}

// rope_middle_z and _a, inline
static inline s32 rope_mean_x(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].x;
    return sum / ROPE_POINTS;
}

static inline s32 rope_mean_z(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].z;
    return sum / ROPE_POINTS;
}

// rope_touches on the minigame's rope: nonzero if it comes within `dist` of the point.
static inline u32 border_rope_touches(struct BorderJump *obj, u32 x, u32 y, u32 z, u32 dist)
{
    struct Rope *rope = obj->rope;
    u32 args[3];
    u32 r;

    args[0] = x;
    args[1] = y;
    args[2] = z;
    r = ((u32 (*)(void *, u32 *, u32))(rope->code + (path_step_loop - path_step_main)))(rope, args,
                                                                                        dist * dist);
    return (-r | r) >> 31;
}

// border_emote_step
static inline void emote_step(struct MiniObj *obj, struct MiniObjList *list)
{
    mini_obj_run_script(obj);
    if (obj->sprite->flags.byte & 0x10)
    {
        if (mini_obj_is_done(obj))
            mini_obj_list_delete(list, obj);
    }
}

// One frame of the jump-rope minigame: the rope's ends follow the two turners, the two brothers (Mario
// with A, Luigi with B) are checked against the rope, and the other child objects on the list step.
void border_jump_step_objs(struct BorderJump *obj)
{
    s32 mean_x;
    s32 mean_z;
    struct MiniObj **turners;
    s32 brother;
    s32 turner;
    struct MiniObj *node;
    struct MiniObj *next;

    mean_x = rope_mean_x(obj->rope);
    mean_z = rope_mean_z(obj->rope);
    scroller_step(obj->view);

    turners = obj->turners;
    for (turner = 0; turner < 2; turner++)
    {
        struct MiniObj *child = *turners++;

        mini_obj_keep_frame(child);
        if (obj->flags & BORDER_JUMP_FACE_ROPE)
            border_jump_face(obj, child, mean_x, mean_z);
        mini_obj_run_script(child);
        border_turner_draw(child);
    }

    border_jump_move_rope(obj);

    for (brother = 0; brother < 2; brother++)
    {
        struct BorderBro *child = obj->bros[brother];

        mini_obj_keep_frame(&child->base);
        if (obj->flags & BORDER_JUMP_FACE_ROPE)
            border_jump_face(obj, &child->base, mean_x, mean_z);
        if (!(obj->flags & BORDER_JUMP_NO_HITS) &&
            border_rope_touches(obj, child->base.pos.x, child->base.pos.y + child->base.jumpY,
                                child->base.pos.z, 0x800) &&
            child->hitTime == 0)
        {
            play_sound(0x50, -1);
            child->hitTime = 90;
            child->misses++;
            if (!(obj->flags & BORDER_JUMP_NO_MISS_MARKS))
                miss_marks_take(obj->missMarks, brother, child->misses);
        }
        if (child->hitTime != 0)
            child->hitTime--;
        if (obj->flags & BORDER_JUMP_JUMP_INPUT)
        {
            struct KeyRecord *keys = &gSys.keys[0];

            if ((((keys->pressed & A_BUTTON) && brother == 0) ||
                 ((keys->pressed & B_BUTTON) && brother == 1)) &&
                mini_obj_is_done(&child->base))
                mini_obj_start_script(&child->base, gBorderJumpScript);
        }
        mini_obj_run_script(&child->base);
        border_bro_draw(child, obj->rope->points[7].y);
    }

    for (node = obj->objs->head; node != NULL; node = next)
    {
        next = node->next;
        switch (node->kind)
        {
        case 3:
        case 4:
        case 5:
        case 6:
            mini_obj_run_script(node);
            break;
        case 2:
            emote_step(node, obj->objs);
            break;
        }
    }
    miss_marks_update(obj->missMarks);
    banner_update(obj->banner);
    mini_obj_list_place_sprites(obj->objs, 0, obj->view->pixelY);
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

/* Panel text sequence: each state draws one line of the panel text at its position (A or B side),
   starts the tweens and sprite fades for that line, and waits for them before the next state.
   Case 0 spawns the two panel sprites when the flag asks for them. */
void border_jump_menu(struct BorderJump *obj)
{
    s32 i;
    s32 textA[2];
    u32 flagA;
    s32 textB[2];
    u32 flagB;

    border_jump_step_objs(obj);
    if (obj->flags & 0x20)
    {
        textA[0] = obj->turners[0]->sprite->x + 0x10;
        flagA = 0x10;
    }
    else
    {
        textA[0] = obj->turners[0]->sprite->x - 0x10;
        flagA = 0x110;
    }
    textA[1] = obj->turners[0]->sprite->y - 0x18;
    textB[0] = obj->turners[1]->sprite->x;
    textB[1] = obj->turners[1]->sprite->y - 0x20;
    flagB = 0;

    switch (obj->step)
    {
    case 0:
    {
        s32 busy = dialog_update(obj->window);

        if (busy != 0)
            break;
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        obj->flags &= ~1;
        if (obj->flags & 0x40)
        {
            mini_obj_list_append(obj->objs,
                                 emote_init(heap_new(sizeof(struct MiniObj), 1, gHeapTagBorderEmote, 0), busy,
                                            obj->bros[0]->base.pos.x, obj->bros[0]->base.pos.y - 0x2000,
                                            obj->bros[0]->base.pos.z));
            mini_obj_list_append(obj->objs,
                                 emote_init(heap_new(sizeof(struct MiniObj), 1, gHeapTagBorderEmote, 0), busy,
                                            obj->bros[1]->base.pos.x, obj->bros[1]->base.pos.y - 0x2000,
                                            obj->bros[1]->base.pos.z));
            mini_obj_wait(&obj->bros[0]->base, 0x3C);
            obj->step = 8;
            break;
        }
        switch (obj->openLevels)
        {
        case 1:
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_ASK_LEVEL1), textB[0], textB[1], flagB);
            if (obj->flags & 0x80)
            {
                obj->flags &= ~0x80;
                obj->window->choice = obj->window->startChoice = 2;
            }
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 0xC;
            break;
        case 2:
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_ASK_LEVEL2), textB[0], textB[1], flagB);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 0xC;
            break;
        case 3:
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_ASK_LEVEL3), textB[0], textB[1], flagB);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 0xC;
            break;
        case 4:
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_ASK_LEVEL4), textB[0], textB[1], flagB);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 0xC;
            break;
        case 5:
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_ASK_WHICH), textB[0], textB[1], flagB);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 0xE;
            break;
        default:
            obj->step = 5;
            break;
        }
        break;
    }
    case 8:
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_SURPRISE), textB[0], textB[1], flagB);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->step = 9;
        break;
    case 9:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_MEMORIES), textA[0], textA[1], flagA);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 10;
        break;
    case 10:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_LET_YOU_PASS), textB[0], textB[1], flagB);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        for (i = 0; i < 2; i++)
            mini_obj_wait(&obj->bros[i]->base, 0x3C);
        mini_obj_set_script(&obj->bros[0]->base, gBorderMarioYesScript);
        mini_obj_set_script(&obj->bros[1]->base, gBorderLuigiYesScript);
        obj->step = 0xB;
        break;
    case 0xB:
    {
        s32 busy = dialog_update(obj->window);

        if (busy != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_CANT_LET_YOU_IN), textA[0], textA[1], flagA);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->flags &= ~0x40;
        obj->step = busy;
        break;
    }
    case 0xC:
    {
        s32 answer = dialog_update(obj->window);

        switch (answer)
        {
        case 1:
            dialog_close(obj->window, 0);
            start_bros(obj, gBorderMarioYesScript, gBorderLuigiYesScript);
            obj->step = answer;
            break;
        case 2:
        case 999:
            dialog_close(obj->window, 0);
            start_bros(obj, gBorderMarioNoScript, gBorderLuigiNoScript);
            obj->step = 5;
            break;
        case 3:
            dialog_close(obj->window, 0);
            start_bros(obj, gBorderMarioPracticeScript, gBorderLuigiPracticeScript);
            obj->flags |= 2;
            obj->step = 2;
            break;
        }
        break;
    }
    case 2:
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_RULES), textA[0], textA[1], flagA);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 3;
        break;
    case 3:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_RULES_FLAG), textB[0], textB[1], flagB);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->step = 4;
        break;
    case 4:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_PRACTICE_FIRST), textA[0], textA[1], flagA);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 1;
        break;
    case 1:
        if (dialog_update(obj->window) != 0)
            break;
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        if (obj->flags & 0x20)
        {
            start_bros(obj, gBorderMarioToRopeFromRightScript, gBorderLuigiToRopeFromRightScript);
            start_turners(obj, gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }
        else
        {
            start_bros(obj, gBorderMarioToRopeFromLeftScript, gBorderLuigiToRopeFromLeftScript);
            start_turners(obj, gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }
        scroller_glide_to(obj->view, 0x800, 0x3400);
        obj->flags |= 1;
        dialog_close(obj->window, 0);
        if (obj->flags & 2)
            obj->phase = 3;
        else
            obj->phase = 4;
        obj->step = 0;
        break;
    case 5:
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_LATER), textA[0], textA[1], flagA);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 6;
        break;
    case 6:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        if (obj->flags & 0x20)
            start_bros(obj, gBorderMarioLeaveRightScript, gBorderLuigiLeaveRightScript);
        else
            start_bros(obj, gBorderMarioLeaveLeftScript, gBorderLuigiLeaveLeftScript);
        obj->step = 7;
        break;
    case 7:
        if (mini_obj_is_done(&obj->bros[0]->base))
        {
            timer_set(&obj->wait, 0x20);
            fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagBorderFade, 0), 8,
                             gHeapTagBorderFade, FADE_TO_BLACK, 0x20);
            obj->phase = 6;
        }
        break;
    case 0xE:
        switch (obj->level = dialog_update(obj->window))
        {
        case 1:
        case 2:
        case 3:
        case 4:
            dialog_close(obj->window, 0);
            start_bros(obj, gBorderMarioYesScript, gBorderLuigiYesScript);
            obj->step = 1;
            break;
        case 5:
        case 999:
            obj->level = 5;
            dialog_close(obj->window, 0);
            start_bros(obj, gBorderMarioNoScript, gBorderLuigiNoScript);
            obj->step = 0xF;
            break;
        }
        break;
    case 0xF:
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_ASK_LEVEL5), textB[0], textB[1], flagA);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->step = 0xC;
        break;
    }
    sprites_step_anims();
}

extern const s8 gBorderSectorFrames[];
extern const u8 gBorderScoreRecords[];
extern const u8 gBorderScoreRiseScript[];
extern const void *const gBorderFireworksScripts[];

// What dialog_update returns once the player has answered the yes/no question.
#define ANSWER_YES 1
#define ANSWER_NO 2
#define ANSWER_CANCEL 999

extern const void *const gBorderTurner0Patterns[];
extern const void *const gBorderTurner1Patterns[];

#define PHASE4_TABLE(off) ((const struct LangText *)(gText + (off)))

// Draws the current language's entry of a text table at pos.
static inline void win_draw_lang_text_pos(struct DialogWindow *win, const struct LangText *text,
                                          struct Vec2 pos)
{
    dialog_say(win, text->text[gSys.lang], pos.x, pos.y, 0);
}

static inline void border_bro_reset_inline(struct BorderBro *obj)
{
    obj->hitTime = 0;
    obj->misses = 0;
}

static inline void flagpole_show_score(struct BorderFlagpole *sub, u32 arg)
{
    u32 idx = arg;

    mini_obj_start_script(sub->fireworks, gBorderFireworksScripts[idx - 2]);
    idx -= 2;
    sprite_set_anim(sub->score->sprite, gBorderScoreRecords[idx], -1, 0, 0);
    mini_obj_show(sub->score);
    mini_obj_start_script(sub->score, gBorderScoreRiseScript);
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

/* Jump-rope tutorial (BORDER_JUMP_TUTORIAL), one step per frame. Two text bubbles above the turners
 * explain the controls: press A and Mario (unk20) jumps, press B and Luigi (unk24) jumps. The steps
 * show the bubble, slide the text window in and out, wait for the key, and show the misses (the
 * counter of the brother who jumped) before the tutorial ends with obj->phase = 2 (BORDER_JUMP_MENU).
 * Each text is drawn at the turner it belongs to. */
void border_jump_tutorial(struct BorderJump *obj)
{
    struct KeyRecord *keys = &gSys.keys[0];
    s32 turner_a_pos[2];
    s32 turner_b_pos[2];

    border_jump_step_objs(obj);
    turner_a_pos[0] = obj->turners[0]->sprite->x;
    turner_a_pos[1] = obj->turners[0]->sprite->y - 0x20;
    turner_b_pos[0] = obj->turners[1]->sprite->x;
    turner_b_pos[1] = obj->turners[1]->sprite->y - 0x10;
    switch (obj->step)
    {
    case 0:
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        obj->step = 1;
        obj->flags &= ~0x12;
        break;
    case 1:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_MARIO_JUMP), turner_a_pos[0], turner_a_pos[1], 1);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->flags &= ~1;
        obj->step = 2;
        break;
    case 2:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_slide_to(obj->window, 0, 0, 10);
        obj->step = 3;
        break;
    case 3:
        if (!dialog_slide_step(obj->window))
            break;
        if (keys->pressed & 1)
        {
            mini_obj_start_script(&obj->bros[0]->base, gBorderJumpScript);
            obj->step = 4;
        }
        else if (keys->pressed & 2)
        {
            mini_obj_start_script(&obj->bros[1]->base, gBorderJumpScript);
            obj->step = 5;
        }
        break;
    case 4:
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_OK), turner_b_pos[0], turner_b_pos[1], 1);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->step = 6;
        break;
    case 5:
        if (!mini_obj_is_done(&obj->bros[1]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_NOT_YOUR_TURN), turner_b_pos[0], turner_b_pos[1], 2);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->step = 1;
        break;
    case 6:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_LUIGI_JUMP), turner_a_pos[0], turner_a_pos[1], 2);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 7;
        break;
    case 7:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_slide_to(obj->window, 0xF0, 0, 10);
        obj->step = 8;
        break;
    case 8:
        if (!dialog_slide_step(obj->window))
            break;
        if (keys->pressed & 2)
        {
            mini_obj_start_script(&obj->bros[1]->base, gBorderJumpScript);
            obj->step = 9;
        }
        else if (keys->pressed & 1)
        {
            mini_obj_start_script(&obj->bros[0]->base, gBorderJumpScript);
            obj->step = 10;
        }
        break;
    case 9:
        if (!mini_obj_is_done(&obj->bros[1]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_OK), turner_b_pos[0], turner_b_pos[1], 2);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->step = 11;
        break;
    case 10:
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_TAKE_A_BREAK), turner_b_pos[0], turner_b_pos[1], 1);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->step = 6;
        break;
    case 11:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_MARIO_ROPE), turner_a_pos[0], turner_a_pos[1], 1);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 12;
        break;
    case 12:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        start_turners(obj, gBorderPracticeRightScript, gBorderPracticeRightScript);
        obj->flags |= 0xD;
        obj->step = 13;
        break;
    case 13:
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~5;
        if (obj->bros[0]->misses != 0)
        {
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_FAILURE), turner_b_pos[0], turner_b_pos[1], 1);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 12;
        }
        else
        {
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_INCREDIBLE), turner_b_pos[0], turner_b_pos[1], 1);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 14;
        }
        border_bro_reset_inline(obj->bros[0]);
        break;
    case 14:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_LUIGI_ROPE), turner_a_pos[0], turner_a_pos[1], 2);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 15;
        break;
    case 15:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        start_turners(obj, gBorderPracticeLeftScript, gBorderPracticeLeftScript);
        obj->flags |= 5;
        obj->step = 16;
        break;
    case 16:
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~5;
        if (obj->bros[1]->misses != 0)
        {
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_FAILURE), turner_b_pos[0], turner_b_pos[1], 2);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 15;
        }
        else
        {
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_INCREDIBLE), turner_b_pos[0], turner_b_pos[1], 2);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 17;
        }
        border_bro_reset_inline(obj->bros[1]);
        break;
    case 17:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_BOTH_ROPE), turner_a_pos[0], turner_a_pos[1], 0);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 18;
        break;
    case 18:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        start_turners(obj, gBorderPracticeBothScript, gBorderPracticeBothScript);
        obj->flags |= 5;
        obj->step = 19;
        break;
    case 19:
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~0xD;
        if (obj->bros[0]->misses != 0 || obj->bros[1]->misses != 0)
        {
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_FAILURE), turner_b_pos[0], turner_b_pos[1], 0);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 18;
        }
        else
        {
            dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_INCREDIBLE), turner_b_pos[0], turner_b_pos[1], 0);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 20;
        }
        border_bro_reset_inline(obj->bros[0]);
        border_bro_reset_inline(obj->bros[1]);
        break;
    case 20:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_say(obj->window, LANG_TEXT(TEXT_BORDER_PRACTICE_OVER), turner_a_pos[0], turner_a_pos[1], 0);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 21;
        break;
    case 21:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        scroller_glide_to(obj->view, 0x800, 0x2000);
        obj->flags = (obj->flags | 0x11) & ~2;
        start_bros(obj, gBorderMarioBackRightScript, gBorderLuigiBackRightScript);
        start_turners(obj, gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);
        obj->step = 22;
        break;
    case 22:
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        obj->phase = 2;
        obj->step = 0;
        break;
    }
    sprites_step_anims();
}

// Phase 4 of the jump-rope minigame, one frame: plays the chosen level (unk60) until the
// brothers clear it or one of them misses three times, then shows the result or asks whether
// to try again, and goes back to the menu (phase 2).
void border_jump_play(struct BorderJump *obj)
{
    struct Vec2 aboveTurnerA;
    struct Vec2 aboveTurnerB;

    aboveTurnerA.x = obj->turners[0]->sprite->x;
    aboveTurnerA.y = obj->turners[0]->sprite->y - 0x18;
    aboveTurnerB.x = obj->turners[1]->sprite->x;
    aboveTurnerB.y = obj->turners[1]->sprite->y - 0x10;
    border_jump_step_objs(obj);

    // A third miss by either brother stops the rope.
    if (!(obj->flags & BORDER_JUMP_NO_HITS) &&
        (obj->bros[0]->misses > BORDER_JUMP_MAX_MISSES || obj->bros[1]->misses > BORDER_JUMP_MAX_MISSES))
    {
        play_sound(0x76, -1);
        start_turners(obj, gBorderTurner0ReadyScript, gBorderTurner1ReadyScript);
        mini_obj_start_script(obj->flagpole->flag, gBorderFlagLowerScript);
        obj->flags = (obj->flags & ~BORDER_JUMP_JUMP_INPUT) | BORDER_JUMP_NO_HITS;
        obj->step = 3;
    }

    switch (obj->step)
    {
    case 0: // turners ready: show the level banner and the miss marks
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~BORDER_JUMP_NO_HITS;
        banner_show_level(obj->banner, obj->level);
        miss_marks_show(obj->missMarks);
        obj->step = 1;
        break;
    case 1: // start swinging the level's rope pattern
        if (!miss_marks_are_done(obj->missMarks))
            break;
        if (obj->level == BORDER_JUMP_LEVELS)
        {
            start_turners(obj, gBorderTurner0Pattern1, gBorderTurner1Pattern1);
            mini_obj_start_script(obj->flagpole->flag, gBorderFlagRiseSlowScript);
            obj->pattern = 0;
        }
        else
        {
            start_turners(obj, gBorderTurner0Patterns[obj->level - 1],
                          gBorderTurner1Patterns[obj->level - 1]);
            mini_obj_start_script(obj->flagpole->flag, gBorderFlagRiseScript);
        }
        obj->flags |= BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE;
        obj->step = 2;
        break;
    case 2: // pattern over: level 5 goes on to its next pattern, otherwise the level is cleared
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        if (obj->level == BORDER_JUMP_LEVELS)
        {
            if (++obj->pattern >= BORDER_JUMP_FINAL_PATTERNS)
            {
                win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
                mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
                obj->flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
                obj->step = 9;
            }
            else
            {
                start_turners(obj, gBorderTurner0Patterns[obj->pattern],
                              gBorderTurner1Patterns[obj->pattern]);
                obj->step = 2;
            }
        }
        else
        {
            s32 cleared;

            win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
            mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
            cleared = obj->openLevels + 1;
            if (cleared > 1)
            {
                if (cleared > BORDER_JUMP_LEVELS)
                    cleared = BORDER_JUMP_LEVELS;
            }
            else
            {
                cleared = 1;
            }
            obj->openLevels = cleared;
            obj->flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
            obj->step = 9;
        }
        break;
    case 3: // third miss: turner B comments, then the misses are reset
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C1BC), aboveTurnerB);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        border_bro_reset_inline(obj->bros[0]);
        border_bro_reset_inline(obj->bros[1]);
        obj->step = 4;
        break;
    case 4: // turner A asks whether to try again
        if (dialog_update(obj->window) != 0)
            break;
        win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C89C), aboveTurnerA);
        mini_obj_start_script(obj->turners[0], gBorderTurnerTalkScript);
        obj->step = 5;
        break;
    case 5: // the answer
        switch (dialog_update(obj->window))
        {
        case ANSWER_YES:
            dialog_close(obj->window, 0);
            miss_marks_hide(obj->missMarks);
            start_bros(obj, gBorderMarioYesScript, gBorderLuigiYesScript);
            obj->step = 6;
            break;
        case ANSWER_NO:
        case ANSWER_CANCEL:
            dialog_close(obj->window, 0);
            miss_marks_hide(obj->missMarks);
            start_bros(obj, gBorderMarioNoScript, gBorderLuigiNoScript);
            obj->step = 7;
            break;
        }
        break;
    case 6: // once the brothers are in place, the level starts over (unless the phase changed)
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        obj->step = 0;
        break;
    case 7: // gave up: everyone walks back and the view scrolls
        if (!mini_obj_is_done(&obj->bros[0]->base))
            break;
        if (obj->flags & BORDER_JUMP_ALT_ENDING)
        {
            start_bros(obj, gBorderMarioBackRightScript, gBorderLuigiBackRightScript);
            start_turners(obj, gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);
        }
        else
        {
            start_bros(obj, gBorderMarioBackLeftScript, gBorderLuigiBackLeftScript);
            start_turners(obj, gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        }
        scroller_glide_to(obj->view, 0x800, 0x2000);
        obj->flags &= ~BORDER_JUMP_FACE_ROPE;
        obj->step = 8;
        break;
    case 8: // turner B's parting words, then back to the menu
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C1F8), aboveTurnerB);
        mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
        obj->flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        obj->phase = 2;
        obj->step = 6;
        break;
    case 9: // cleared: show the clear banner
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        banner_show_clear(obj->banner);
        scroller_glide_to(obj->view, 0x800, 0);
        obj->step = 10;
        break;
    case 10: // score the try, then save the level and the score
    {
        s32 score;

        if (!banner_is_done(obj->banner))
            break;
        start_bros(obj, gBorderLookUpScript, gBorderLookUpScript);
        score = 6 - obj->bros[1]->misses;
        score -= obj->bros[0]->misses;
        obj->score = score;
        flagpole_show_score(obj->flagpole, obj->score);
        write_var(0x1CD8, obj->level);
        game_var_write(0x11, obj->score);
        obj->step = 11;
        break;
    }
    case 11: // everyone walks back while the rope swings on
        if (!mini_obj_is_done(obj->flagpole->fireworks))
            break;
        scroller_glide_to(obj->view, 0x800, 0x2000);
        obj->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS;
        start_bros(obj, gBorderMarioBackLeftScript, gBorderLuigiBackLeftScript);
        start_turners(obj, gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        obj->step = 12;
        break;
    case 12: // back to the menu, after one more text from turner B if flagged
        if (!mini_obj_is_done(obj->turners[0]))
            break;
        if (obj->flags & BORDER_JUMP_ALT_ENDING)
        {
            win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C2FC), aboveTurnerB);
            mini_obj_start_script(obj->turners[1], gBorderTurnerTalkScript);
            obj->step = 13;
        }
        else
        {
            obj->phase = 2;
            obj->step = 6;
        }
        obj->flags &= ~BORDER_JUMP_ALT_ENDING;
        break;
    case 13:
        if (dialog_update(obj->window) != 0)
            break;
        dialog_close(obj->window, 0);
        obj->phase = 2;
        obj->step = 6;
        break;
    }
    sprites_step_anims();
}

/* Redraws the rope's grid lines when the object's flag bit 0 is set: the rope's 14 segments in the x/z plane,
 * then in the x/(y+z) plane, all centred on the rope's average point. The grid child draws each line. */
void border_jump_draw_rope(struct BorderJump *obj)
{
    struct Rope *rope;
    s32 anchorZ;
    s32 sumX;
    s32 sumY;
    s32 i;
    s32 args[4];

    anchorZ = obj->view->y;
    if (obj->flags & BORDER_JUMP_ROPE_FOLLOWS)
    {
        tile_canvas_clear(obj->canvas);
        sumY = 0;
        sumX = 0;
        rope = obj->rope;
        for (i = 0; i < ROPE_POINTS; i++)
        {
            sumX += rope->points[i].x;
            sumY += rope->points[i].y + rope->points[i].z;
        }
        sumX = (-DIV(sumX, ROPE_POINTS) >> 8) + 0x40;
        sumY = ((anchorZ - DIV(sumY, ROPE_POINTS)) >> 8) + 0x40;
        tile_canvas_scroll(obj->canvas, sumX, sumY);
        for (i = 0; i < ROPE_POINTS - 1;)
        {
            struct Rope *line = obj->rope;
            s32 next;

            args[0] = sumX + (line->points[i].x >> 8);
            args[1] = ((line->points[i].z - anchorZ) >> 8) + sumY;
            next = i + 1;
            args[2] = sumX + (line->points[next].x >> 8);
            args[3] = ((line->points[next].z - anchorZ) >> 8) + sumY;
            tile_canvas_draw_thick_line(obj->canvas, (u32)args, 1);
            i = next;
        }
        for (i = 0; i < ROPE_POINTS - 1;)
        {
            struct Rope *line = obj->rope;
            s32 next;

            args[0] = sumX + (line->points[i].x >> 8);
            args[1] = ((line->points[i].y + line->points[i].z - anchorZ) >> 8) + sumY;
            next = i + 1;
            args[2] = sumX + (line->points[next].x >> 8);
            args[3] = ((line->points[next].y + line->points[next].z - anchorZ) >> 8) + sumY;
            tile_canvas_draw_thick_line(obj->canvas, (u32)args, (i & 2) ? 2 : 3);
            i = next;
        }
        tile_canvas_upload(obj->canvas);
    }
}

/* Per-frame update of the object lists: runs the list pass, sorts the OAM nodes, builds the OAM entries, and
 * draws the grid lines of obj's child. */
void border_draw_task_step(struct MiniDrawTask *obj)
{
    struct BorderJump *game = (struct BorderJump *)obj->task.parent;

    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
    border_jump_draw_rope(game);
}

/* Turns obj to face the point (x, y): the angle from obj's position to it, cut into eight
 * sectors, gives the direction in dir52 (gBorderSectorFrames maps the sector to a direction). */
void border_jump_face(struct BorderJump *unused, struct MiniObj *obj, s32 x, s32 y)
{
    u32 angle = arc_tan2((obj->pos.x - x) >> 8, (obj->pos.z - y) >> 8);
    u32 sector = (angle + 0x1000) >> 13;

    obj->frame = gBorderSectorFrames[sector];
}

// Puts the rope's two ends into the hands of the turners and moves the rope one step.
void border_jump_move_rope(struct BorderJump *obj)
{
    struct MiniObj *start;
    struct MiniObj *end;
    struct Rope *rope;
    u32 startX;
    u32 startY;
    u32 startZ;
    u32 endX;
    u32 endY;
    u32 endZ;

    if ((obj->flags & 1) != 0)
    {
        start = obj->turners[0];
        startX = start->pos.x;
        startY = start->pos.y + start->jumpY;
        startZ = start->pos.z;
        rope = obj->rope;
        startY -= 0x800;
        rope->points[0].x = startX;
        rope->points[0].y = startY;
        rope->points[0].z = startZ;
        end = obj->turners[1];
        endX = end->pos.x;
        endY = end->pos.y + end->jumpY;
        endZ = end->pos.z;
        endY -= 0x800;
        rope->points[ROPE_POINTS - 1].x = endX;
        rope->points[ROPE_POINTS - 1].y = endY;
        rope->points[ROPE_POINTS - 1].z = endZ;
        ((void (*)(void *))(rope->code + (path_step_main_routine - path_step_main)))(rope);
    }
}

/* Paused jump-rope game: START goes back to playing. */
void border_jump_paused(struct BorderJump *obj)
{
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        obj->phase = BORDER_JUMP_PLAY;
    }
}

/* Gives the two rope turners their scripts. */
void border_jump_start_turners(struct BorderJump *obj, const void *table_a, const void *table_b)
{
    mini_obj_start_script(obj->turners[0], table_a);
    mini_obj_start_script(obj->turners[1], table_b);
}

/* Gives the two brothers their script tables: Mario (jumps with A) and Luigi (jumps with B). */
void border_jump_start_bros(struct BorderJump *obj, const void *mario_table, const void *luigi_table)
{
    mini_obj_start_script(&obj->bros[0]->base, mario_table);
    mini_obj_start_script(&obj->bros[1]->base, luigi_table);
}

// Shows a try's score: sub->childC gets the score's table (gBorderFireworksScripts), sub->childD the score's sprite
// record
// (gBorderScoreRecords); both are indexed by score - 2. Then sub->childD gets its script.
void border_flagpole_show_score(struct BorderFlagpole *sub, u32 score)
{
    u32 idx = score;

    mini_obj_start_script(sub->fireworks, gBorderFireworksScripts[idx - 2]);
    idx -= 2;
    sprite_set_anim(sub->score->sprite, gBorderScoreRecords[idx], -1, NULL, 0);
    mini_obj_show(sub->score);
    mini_obj_start_script(sub->score, gBorderScoreRiseScript);
}

/* Sets the object's class (unk10) to gClassBorderFlagpole, then frees the object when free_flag bit 0 is set. */
void border_flagpole_destroy(struct BorderFlagpole *obj, u32 free_flag)
{
    obj->vtable = gClassBorderFlagpole;
    if (free_flag & 1)
    {
        heap_delete(obj);
    }
}

/* Destroy handler for the gClassBorderTurner class (the rope turner): sets the class again, then destroys the
 * object's sprites (flags as in mini_obj_destroy). */
void border_turner_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassBorderTurner;
    mini_obj_destroy(obj, flags);
}

/* Sets up a rope turner object at (x, y): a one-sprite big object with the gClassBorderTurner class, a
 * sprite from bank 4 and one from bank 0, its table script, and its first animation state. */
struct MiniObj *border_turner_init(struct MiniObj *obj, const void *table, u32 x, u32 y)
{
    mini_obj_init(obj, 1);
    obj->vtable = gClassBorderTurner;
    mini_obj_create_sprite(obj, 4, 0x5001, 0, 0, 3);
    mini_obj_create_shadow(obj, 0, 0x1000, 0, 0, 3);
    mini_obj_run_new_script(obj, table);
    border_turner_draw(obj);
    return obj;
}

/* Clears the object's flags and its counter, so it starts from an idle state. */
void border_bro_reset(struct BorderBro *obj)
{
    obj->hitTime = 0;
    obj->misses = 0;
}

/* Switches a grid object to the class-EB48 table, then destroys its sprites (flags as in
 * mini_obj_destroy). */
void border_bro_destroy(struct BorderBro *obj, u32 flags)
{
    obj->base.vtable = gClassBorderBro;
    mini_obj_destroy(&obj->base, flags);
}

/* Initialises a grid object as the one with class gClassBorderBro: base init, flags reset, two sprite components (the
   second with scale 0x1000), its table set up from a2, the shared frame-offset table attached, and flags refreshed. */
struct BorderBro *border_bro_init(struct BorderBro *obj, u32 a1, const void *a2, u32 a3)
{
    mini_obj_init(&obj->base, 0);
    obj->base.vtable = gClassBorderBro;
    border_bro_reset(obj);
    mini_obj_create_sprite(&obj->base, 0, a1, 1, 0, 2);
    mini_obj_create_shadow(&obj->base, 0, 0x1000, 0, 0, 3);
    mini_obj_run_new_script(&obj->base, a2);
    mini_obj_set_records(&obj->base, gBorderBroRecords);
    border_bro_draw(obj, 0);
    return obj;
}

/* Runs the object's script step. Once its sprite has flag 0x10 set and the object is done, removes it
   from `list`. */
void border_emote_step(struct MiniObj *obj, struct MiniObjList *list)
{
    mini_obj_run_script(obj);
    if (obj->sprite->flags.byte & 0x10 && mini_obj_is_done(obj))
    {
        mini_obj_list_delete(list, obj);
    }
}

/* Gives a grid object the gClassBorderEmote panel class and destroys its sprites (flags as in
 * mini_obj_destroy). */
void border_emote_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassBorderEmote;
    mini_obj_destroy(obj, flags);
}

/* Initialises a grid object as a panel sprite (class gClassBorderEmote): base init, a sprite with animation
   anim in bank 2 that is set to mode 1, its position x, y, z, and the 0x1E class setup. */
struct MiniObj *border_emote_init(struct MiniObj *obj, u32 anim, u32 x, u32 y, u32 z)
{
    mini_obj_init(obj, 2);
    obj->vtable = gClassBorderEmote;
    mini_obj_create_sprite(obj, 2, 0x8004, 0, anim, 1);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(obj, x, y, z);
    mini_obj_wait(obj, 0x1E);
    return obj;
}

/* The mean z of the rope's points */
s32 rope_middle_x(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].z;
    return sum / ROPE_POINTS;
}

/* The mean x of the rope's points */
s32 rope_middle_z(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].x;
    return sum / ROPE_POINTS;
}

/* Runs the path's copy of path_step_loop on the point (x, y, z), with the squared distance dist * dist
 * as its limit. Returns 1 if the loop reports a hit (nonzero), 0 otherwise. */
u32 rope_touches(struct Rope *obj, u32 x, u32 y, u32 z, u32 dist)
{
    u32 args[3];
    u32 r;

    args[0] = x;
    args[1] = y;
    args[2] = z;
    r = ((u32 (*)(void *, u32 *, u32))(obj->code + (path_step_loop - path_step_main)))(obj, args,
                                                                                       dist * dist);
    return (-r | r) >> 31;
}

/* Runs the path's step routine: path_step_main_routine, in the rope's RAM copy (code). */
void rope_step(struct Rope *obj)
{
    ((void (*)(void *))(obj->code + (path_step_main_routine - path_step_main)))(obj);
}

/* Frees the path's copied path_step_main block (codeBlock); when bit 0 of free_flag is set, also frees the
 * object itself. */
void rope_destroy(struct Rope *obj, u32 free_flag)
{
    heap_free(obj->codeBlock);
    if (free_flag & 1)
    {
        heap_delete(obj);
    }
}

/* Allocates the path's copy of path_step_main (4-byte aligned) and clears its points, their
 * speeds and the points of the frame before. */
struct Rope *rope_init(struct Rope *obj, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *block;
    u32 code_start;
    s32 i;

    block = heap_alloc_block(0, size + 3, gHeapTagRopeCode);
    obj->codeBlock = block;
    code_start = ((u32)block + 3) & ~3;
    CpuCopy32(path_step_main, (void *)code_start, size);
    obj->code = (void *)code_start;
    for (i = 0; i < ROPE_POINTS; i++)
    {
        triple_set(&obj->points[i], 0, 0, 0);
        triple_set(&obj->velocities[i], 0, 0, 0);
        triple_set(&obj->prevPoints[i], 0, 0, 0);
    }
    obj->gravity = gravity;
    obj->damping = damping;
    obj->segmentLength = segmentLength;
    return obj;
}

/* Sets the object's class to gClassBorderDrawTask and removes it from the task list (flags: the list kind
 * task_remove takes). */
void border_draw_task_destroy(struct MiniDrawTask *obj, u32 flags)
{
    obj->task.vtable = gClassBorderDrawTask;
    task_remove(&obj->task, flags);
}

/* Inserts obj as a task of the given kind, then sets its class to gClassBorderDrawTask and clears its scroll position. */
struct MiniDrawTask *border_draw_task_init(struct MiniDrawTask *obj, u8 kind, const u8 *tag)
{
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gClassBorderDrawTask;
    obj->scrollY = 0;
    obj->scrollX = 0;
    return obj;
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
    PAIR_ENDING,     /* no input, and the enemies fade out or vanish */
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
    ROCK_BARRIER_MUSHROOM,    /* a part it touches catches it */
    ROCK_THROWN,        /* hits the parts, bounces off the line */
    ROCK_BOUNCED,      /* bounced: hits enemies within 10 (18) px */
    ROCK_FIRED, /* fired by a part: hits enemies within 12 (24) px */
    ROCK_VANISH,       /* missed: sets up the fade */
    ROCK_FADE,         /* shrinks away */
    ROCK_HIT,          /* stops moving, then fades */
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
    CHUCKOROK_APPEAR,  /* grows in while it moves onto its orbit */
    CHUCKOROK_ORBIT,
    CHUCKOROK_HIT,     /* set from outside when it gets hit */
    CHUCKOROK_KNOCKED, /* flies outward, leaving a trail */
    CHUCKOROK_CHARGE,  /* set by chuckorok_start_throw: fires after 30 frames */
    CHUCKOROK_THROWN,   /* waits for the firing animation to end */
    CHUCKOROK_FADE_OUT, /* the game is over: shrinks away */
    CHUCKOROK_GONE,    /* hidden for 120 frames */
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
    CHUCKOLA_OBJ_CHUCKOROK,      /* on its orbit */
    CHUCKOLA_OBJ_CHUCKOROK_AWAY, /* hit or fading */
    CHUCKOLA_OBJ_ROCK,
    CHUCKOLA_OBJ_TRAIL,
    CHUCKOLA_OBJ_BARRIER
};

/* The time bar (time_bar_init): an icon that crosses the screen towards a label as time runs. */
struct TimeBar
{
    s32 limit;       /* frames the bar takes to fill: 0x1C20 (2 minutes) */
    s32 elapsed;     /* frames counted so far */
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
