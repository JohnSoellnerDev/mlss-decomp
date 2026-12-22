/* agbcc: -fno-builtin */
/* Jump-rope minigame: its text windows and tiles, rope and grid lines, the turners and
 * brothers, shots and orbiters, and the screen state machine. */

#include <string.h>
#include "global.h"
#include "struct/vec2.h"
#include "struct/text_printer.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/vt_slot.h"
#include "struct/lang_text.h"
#include "struct/sprite_mode_bits.h"
#include "struct/mini_obj.h"
#include "struct/dialog_window.h"
#include "struct/tile_canvas.h"
#include "struct/obj_list.h"
#include "struct/child_obj.h"
#include "struct/obj_vtable.h"
#include "structs.h"
#include "gfx/sprite_parts.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "stack_arg.h"
#include "rope_jump.h"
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

extern const u8 gHeapTagTilemapBuf[];
extern const u8 gHeapTagTilemapExtra[];
extern const u8 gHeapTagTilemapTable[];
extern const u32 gJumpRopeFillTile[];
extern u8 fill_rect_4bpp_clip[];

struct TileCanvas *tilemap_obj_init(struct TileCanvas *obj, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 pool, ByteArg hasSpans)
{
    u32 spans = hasSpans.value;
    u32 zero;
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
        obj->tilesBlock = heap_alloc_raw(0, 0x201F, gHeapTagTilemapBuf);
    else
        obj->tilesBlock = heap_alloc_raw(1, 0x201F, gHeapTagTilemapBuf);
    obj->tiles = (u32 *)(((u32)obj->tilesBlock + 0x1F) & ~0x1F);
    zero = 0;
    cpu_fast_set(&zero, obj->tiles, 0x01000800);
    obj->hasSpans = spans;
    if (spans != 0)
    {
        obj->spansBlock = heap_alloc_raw(0, 0x403, gHeapTagTilemapExtra);
        obj->spans = (u32 *)(((u32)obj->spansBlock + 3) & ~3);
    }
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    obj->charBase = (u8 *)0x06000000 + charBlock * 0x4000;
    obj->mapBase = (u16 *)(0x06000000 + screenBlock * 0x800);
    obj->palette = (u16 *)((u8 *)0x02000080 + palette * 0x20);
    map = obj->mapBase;
    for (i = 0; i < 0x400; i++)
        map[i] = (palette << 12) | 0x100;
    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            map[i * 32 + j] = (i * 16 + j) | (palette << 12);
    }
    palette_fade16(obj, 0x1F, 0x1F, 0x1F);
    cpu_fast_set(gJumpRopeFillTile, obj->charBase + 0x2000, 8);
    cpu_fast_set(obj->tiles, obj->charBase, 0x800);
    obj->scrollX = -0x38;
    obj->scrollY = -0x10;
    switch (layer)
    {
    case 0:
        gBg0CntShadow = (screenBlock << 8) | (charBlock << 2);
        obj->hofs = &gBg0HOfsShadow;
        obj->vofs = &gBg0HOfsShadow + 1;
        break;
    case 1:
        gBg1CntShadow = (screenBlock << 8) | (charBlock << 2) | 1;
        obj->hofs = &gBg1HOfsShadow;
        obj->vofs = &gBg1HOfsShadow + 1;
        break;
    case 2:
        gBg2CntShadow = (screenBlock << 8) | (charBlock << 2) | 2;
        obj->hofs = &gBg2HOfsShadow;
        obj->vofs = &gBg2HOfsShadow + 1;
        break;
    case 3:
        gBg3CntShadow = (screenBlock << 8) | (charBlock << 2) | 3;
        obj->hofs = &gBg3HOfsShadow;
        obj->vofs = &gBg3HOfsShadow + 1;
        break;
    }
    size = (u32)frame_9slice_tiles - (u32)fill_rect_4bpp_clip;
    obj->codeBlock = heap_alloc_raw(0, size + 3, gHeapTagTilemapTable);
    code = (u8 *)(((u32)obj->codeBlock + 3) & ~3);
    cpu_set(fill_rect_4bpp_clip, code, 0x04000000 | ((size / 4) & 0x1FFFFF));
    obj->code = code;
    return obj;
}

extern const u8 gHeapTagWindowText[];
extern u32 gWindowTileGraphics[][8];
extern const u8 gHeapTagWindowTiles[];
extern const u8 gHeapTagWindowBig[];

struct DialogWindow *window_obj_setup(struct DialogWindow *win, u16 layer, u16 charBlock, u16 screenBlock,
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
    u8 *pal;
    u8 *code;
    void *tiles;
    u8 *charBase;
    u32 slot;
    u8 prio;

    text_state_alloc();
    win->tilesBlock = NULL;
    win->frame.tiles = NULL;
    win->frame.frameTiles = heap_alloc_raw(1, 0x120, gHeapTagWindowText);
    window_build_tiles(win, gWindowTileGraphics);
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
    win->palette = (pal = (u8 *)0x02000080 + palette * 0x20);
    src = gRomPaletteStatus;
    if (gSys.gbPlayer)
        src += 0x20;
    cpu_fast_set(src, pal, 8);
    win->tilesBlock = heap_alloc_raw(1, 0x301F, gHeapTagWindowTiles);
    if (win->tilesBlock == NULL)
        return win;
    win->frame.tiles = (u8 *)(((u32)win->tilesBlock + 0x1F) & ~0x1F);
    zero = 0;
    cpu_fast_set(&zero, win->frame.tiles, 0x01000C00);
    zero = 0;
    cpu_set(&zero, &win->printer, 0x05000005);
    map = win->mapBase;
    attr = palette << 12;
    for (i = 0; i < 0x400; i++)
        map[i] = attr | 0x180;
    for (i = 0, tiles = win->frame.tiles, charBase = win->charBase; i < 12; i++)
    {
        for (j = 0; j < 32; j++)
            map[i * 32 + j] = (i * 32 + j) | (palette << 12);
    }
    cpu_fast_set(tiles, charBase, 0xC00);
    cpu_fast_set(gJumpRopeFillTile, win->charBase + 0x3000, 8);
    switch (layer)
    {
    case 0:
        gBg0CntShadow = (screenBlock << 8) | (charBlock << 2);
        win->hofs = (s16 *)&gBg0HOfsShadow;
        win->vofs = (s16 *)&gBg0HOfsShadow + 1;
        break;
    case 1:
        gBg1CntShadow = (screenBlock << 8) | (charBlock << 2) | 1;
        win->hofs = (s16 *)&gBg1HOfsShadow;
        win->vofs = (s16 *)&gBg1HOfsShadow + 1;
        break;
    case 2:
        gBg2CntShadow = (screenBlock << 8) | (charBlock << 2) | 2;
        win->hofs = (s16 *)&gBg2HOfsShadow;
        win->vofs = (s16 *)&gBg2HOfsShadow + 1;
        break;
    case 3:
        gBg3CntShadow = (screenBlock << 8) | (charBlock << 2) | 3;
        win->hofs = (s16 *)&gBg3HOfsShadow;
        win->vofs = (s16 *)&gBg3HOfsShadow + 1;
        break;
    }
    size = (u32)umull_high - (u32)iwram_overlay;
    win->printerBlock = heap_alloc_raw(0, size, gHeapTagWindowBig);
    zero = 0;
    cpu_fast_set(&zero, win->printerBlock, 0x01000000 | ((size / 4) & 0x1FFFFF));
    text_printer_init(win->printerBlock, gDriverParams);
    text_set_control_handler(text_stream_step);
    codeSize = (u32)gSceneBgGfxPack - (u32)frame_9slice_tiles;
    win->codeBlock = heap_alloc_raw(0, codeSize + 3, gHeapTagWindowTiles);
    if (win->codeBlock == NULL)
        return win;
    code = (u8 *)(((u32)win->codeBlock + 3) & ~3);
    cpu_set(frame_9slice_tiles, code, 0x04000000 | ((codeSize / 4) & 0x1FFFFF));
    win->code = code;
    lookup_or_alloc_13b4(2, 0x8003, -1, 1);
    lookup_or_alloc_14b8(2, 0x8003, -1, 1);
    find_or_alloc_obj_slots(2, 0x8001, 0, 0, 0, &slot, -1);
    prio = layer & 3;
    win->cursor = create_obj_de4(2, 0x8003, 0, -1, -1, -1, -1);
    win->cursor->priority.bits.prio0 = prio;
    win->cursor->depth = 0xFFFF;
    win->tail = create_obj_de4(2, 0x8003, 0, -1, -1, -1, -1);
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
void window_build_tiles(struct DialogWindow *win, u32 (*gfx)[8])
{
    u32 zero = 0;
    u32(*dst)[8];
    s32 i;
    s32 j;

    cpu_set(&zero, win->frame.frameTiles, 0x05000048);
    cpu_fast_set(gfx[1], win->frame.frameTiles, 8);
    cpu_fast_set(gfx[2], win->frame.frameTiles[4], 8);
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
    cpu_fast_set(gfx[0], dst[8], 8);
}

/* Windows stay 4 px inside the 240x160 screen. */
#define WIN_MARGIN 4
#define WIN_MAX_RIGHT (240 - WIN_MARGIN)
#define WIN_MAX_BOTTOM (160 - WIN_MARGIN)

/*
 * Lays a frameless window out for a text block: src[0] is the width and src[1] the height in
 * tiles, the text follows at src + 2. The window is kept on screen, the dialog state is reset
 * and the BG is scrolled so the window shows at (x, y). Unlike win_set_layout, no frame is drawn.
 */
void window_layout_plain(struct DialogWindow *win, u8 *src, s32 x, s32 y)
{
    obj_release_tiles(win);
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
    obj_release_slots(win->cursor);
    *win->hofs = -win->frame.x;
    *win->vofs = -win->frame.y;
    obj_flush_tiles(win);
}

/*
 * Lays a text window out for a text block: src[0] is the text width (the window gets 4 tiles
 * more, 3-30 tiles), src[1] the line height (+2, 3-12 tiles), the text follows at src + 2.
 * The window is kept on screen, its frame is redrawn, the dialog state is reset and the BG
 * is scrolled so the window shows at (x, y).
 */
void win_set_layout(struct DialogWindow *win, u8 *src, s32 x, s32 y)
{
    s32 w;
    s32 h;
    s32 lines;

    obj_release_tiles(win);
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
    obj_release_slots(win->cursor);
    *win->hofs = -win->frame.x;
    *win->vofs = -win->frame.y;
    obj_flush_tiles(win);
}

/* Opens a text window for a message at the anchor (x, y) and places it beside the anchor
 * so it doesn't cover the anchor: the size comes from the message's header bytes (columns, lines),
 * flags & 0xF picks the horizontal position (1: left margin, 2: right edge, else centred on x),
 * flags & 0xF0 == 0x10 picks the 4-tile sprite load, and flags & 0xF00 == 0x100 sets the cursor bit. */
void win_draw_text(struct DialogWindow *win, u8 *src, s32 x, s32 y, u32 flags)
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
    win_set_layout(win, src, boxX, boxY);
    if ((flags & 0xF0) == 0x10)
    {
        obj_load_record(win->tail, 4, -1, NULL, 0);
    }
    else
    {
        obj_load_record(win->tail, 2, -1, NULL, 0);
    }
    if ((flags & 0xF00) == 0x100)
    {
        win->tail->oam.flip.x = 1;
    }
    sprite_update_cd0(win->tail);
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
u32 obj_dialog_step(struct DialogWindow *win)
{
    struct KeyRecord *input = &gSys.keys[0];
    s32 c; /* the character or text code, then a code's byte argument */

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
            {
                u32 code;

                c = (u16)text_print_char(&win->printer);
                if (c == 0)
                {
                    obj_release_slots(win->cursor);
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
                        set_slot_value(win->soundId, -1);
                        win->soundOn = 1;
                    }
                    win->wait = 1;
                    return DIALOG_BUSY;
                case DLG_PAGE:
                    obj_release_slots(win->cursor);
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
                    if (win->choiceCount == 0)
                    {
                        if (win->soundOn != 0)
                        {
                            sound_stop_song(win->soundId);
                            win->soundOn = 0;
                        }
                    }
                    if (win->choiceCount == win->startChoice)
                    {
                        obj_load_record(win->cursor, 0, -1, NULL, 0);
                        sprite_update_cd0(win->cursor);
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
                        obj_release_slots(win->cursor);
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
                    width = layout_text_run(run, 0) & 0xFFFF;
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
                {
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
                }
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
                        obj_load_record(win->cursor, 6, -1, NULL, 0);
                    }
                    else
                    {
                        obj_load_record(win->cursor, 1, -1, NULL, 0);
                    }
                    sprite_update_cd0(win->cursor);
                    // the arrow goes in the window's bottom right corner
                    win->cursor->x = win->frame.x + (win->frame.width << 3) - 8;
                    win->cursor->y = win->frame.y + (win->frame.height << 3) - 8;
                    win->state = DIALOG_WAIT_KEY;
                    win->printer.text++;
                    return DIALOG_BUSY;
                default:
                    obj_release_slots(win->cursor);
                    win->state = DIALOG_DONE;
                    return DIALOG_BUSY;
                }
            }
            break;
        case DIALOG_WAIT_KEY:
            if (input->pressed & A_BUTTON)
            {
                obj_release_slots(win->cursor);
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
                set_slot_value(0x4E, -1);
            }
            else if (input->pressed & DLG_KEYS_NEXT)
            {
                if (++win->choice >= win->choiceCount)
                {
                    win->choice = 0;
                }
                set_slot_value(0x4E, -1);
            }
            win->cursor->x = win->choicePos[win->choice][0];
            win->cursor->y = win->choicePos[win->choice][1];
            if (input->pressed & A_BUTTON)
            {
                set_slot_value(0x60, -1);
                obj_release_slots(win->cursor);
                win->state = DIALOG_PRINTING;
                return win->choice + 1;
            }
            if (input->pressed & B_BUTTON)
            {
                set_slot_value(0x60, -1);
                obj_release_slots(win->cursor);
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
extern u8 gFillRectHelperRoutine[];
extern u8 dot2x2_4bpp_clip[];
extern u8 gFillRect4bppRoutine[];
extern u8 dot3x3_4bpp_clip[];
extern u8 line_3px_4bpp[];
extern u8 line_1px_4bpp[];
struct MiniObj;
extern const struct TaskClass gClassEaf8[];
struct Timer;
struct Scroller;
extern const struct MiniObjClass gClassEb28[];
extern const u8 gHeapTagFourChild0[];
extern const u8 gHeapTagFourChild1[];
extern const u8 gHeapTagFourChild2[];
extern const u8 gHeapTagFourChild3[];
extern const u8 gObjScript08216582[];
extern const u8 gObjScript08216578[];
extern const u8 gObjScript0821658c[];
extern const u8 gObjScript0821659a[];

extern const u8 gFrameRecordOffsets[];
extern const u8 gKeyRecOffsets[];

/* One frame of a slide: eases the window from its place to (slideX, slideY). Returns 1 once the slide
 * is over. */
u8 obj_slide_advance(struct DialogWindow *win)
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
void obj_slide_setup(struct DialogWindow *win, s32 x, s32 y, s32 steps)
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
    obj_release_slots(win->cursor);
    obj_release_slots(win->tail);
}

static inline void obj_dma_flush(struct DialogWindow *win)
{
    dma_cancel_request((u32)win->charBase);
    dma_copy_or_queue(win->frame.tiles, win->charBase, 0x3000, 0x20, 0);
}

/* Runs one dialog step, then copies the window's tiles to VRAM. Returns the step's status. */
s32 obj_flush_anim(struct DialogWindow *win)
{
    u32 status;

    status = obj_dialog_step(win);
    obj_dma_flush(win);
    return status;
}

/* Clears the window's tile buffer and hides the cursor and the tail. */
void obj_release_tiles(struct DialogWindow *win)
{
    u32 zero;

    zero = 0;
    cpu_fast_set(&zero, win->frame.tiles, 0x01000C00);
    obj_release_slots(win->cursor);
    obj_release_slots(win->tail);
}

/* Clears the window (obj_release_tiles), with flush nonzero in VRAM too. */
void obj_release_and_flush(struct DialogWindow *win, u8 flush)
{
    obj_release_tiles(win);
    if (flush != 0)
        obj_dma_flush(win);
}

/* Copies the window's tiles to VRAM, in place of a copy that is still pending. */
void obj_flush_tiles(struct DialogWindow *win)
{
    dma_cancel_request((u32)win->charBase);
    dma_copy_or_queue(win->frame.tiles, win->charBase, 0x3000, 0x20, 0);
}

/* Returns p[1] + 2 kept within 3..12: the level of a state pair. The branch on p[1] is part of the
 * original's code and has no effect on the result. */
s32 state_clamp_pair(u32 unused, u8 *p)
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
s32 state_byte_level(u32 unused, u8 *state)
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
void window_destroy(struct DialogWindow *win, u32 flags)
{
    *win->hofs = 0;
    *win->vofs = 0;
    release_obj_131c(win->cursor);
    release_obj_131c(win->tail);
    if (win->codeBlock != NULL)
        heap_free(win->codeBlock);
    if (win->printerBlock != NULL)
        heap_free(win->printerBlock);
    if (win->tilesBlock != NULL)
        heap_free(win->tilesBlock);
    if (win->frame.frameTiles != NULL)
        heap_free(win->frame.frameTiles);
    text_state_free();
    if ((flags & 1) != 0)
        heap_free_b(win);
}

/* A drawing routine in the canvas' RAM copy of the code */
#define CANVAS_ROUTINE(type, canvas, routine) \
    ((type)((canvas)->code + ((u8 *)(routine) - fill_rect_4bpp_clip)))

/* Fills the collected rows (spans) of a polygon with a color, when the canvas has a row buffer. */
void rom_offset_call_a(struct TileCanvas *canvas, u32 color)
{
    void (*draw)(u32 *, u32 *, u32);
    u32 colorIndex;

    colorIndex = (u16)color;
    if (canvas->hasSpans)
    {
        draw = CANVAS_ROUTINE(void (*)(u32 *, u32 *, u32), canvas, span_fill_rows);
        draw(canvas->tiles, canvas->spans, colorIndex);
    }
}

/* Adds the three edges of a triangle to the rows, `edges` being 8 bytes each, when the canvas has a row
 * buffer. */
void rom_offset_call_b(struct TileCanvas *canvas, u32 edges)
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
void rom_offset_call_c(struct TileCanvas *canvas)
{
    void (*fn)(u32 *, u32, s32);

    if (canvas->hasSpans)
    {
        fn = CANVAS_ROUTINE(void (*)(u32 *, u32, s32), canvas, gFillRectHelperRoutine);
        fn(canvas->spans, 10000, -10000);
    }
}

/* Sets color `index` of the canvas' palette. */
void tilemap_write_entry(struct TileCanvas *canvas, u32 index, u32 red, u32 green, u32 blue)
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
   in 16 steps, each color an RGB555 value from lerp_step_08164EE0; built two colors per loop pass
   on the stack and copied with one CpuFastSet of 8 words. */
void palette_fade16(struct TileCanvas *canvas, u32 red, u32 green, u32 blue)
{
    u16 colors[16];
    u32 red_end;
    u32 green_end;
    u32 blue_end;
    u32 step;
    u32 next;
    u16 *out;
    u32 r_even;
    u32 g_even;
    u32 b_even;
    u32 r_odd;
    u32 g_odd;
    u32 b_odd;

    red_end = (u16)red;
    green_end = (u16)green;
    blue_end = (u16)blue;
    step = 0;
    out = colors;
    do
    {
        r_even = lerp_step_08164EE0(0, red_end, 0x10, step);
        g_even = lerp_step_08164EE0(0, green_end, 0x10, step);
        b_even = lerp_step_08164EE0(0, blue_end, 0x10, step);
        g_even <<= 5;
        g_even |= r_even;
        *out = (b_even << 10) | g_even;
        next = step + 1;
        r_odd = lerp_step_08164EE0(0, red_end, 0x10, next);
        g_odd = lerp_step_08164EE0(0, green_end, 0x10, next);
        b_odd = lerp_step_08164EE0(0, blue_end, 0x10, next);
        g_odd <<= 5;
        g_odd |= r_odd;
        out[1] = (b_odd << 10) | g_odd;
        out += 2;
        step += 2;
    } while ((s32)step <= 15);
    cpu_fast_set(colors, canvas->palette, 8);
}

/* Draws a line one pixel wide on the canvas; `line` is its two end points. */
void rom_offset_call_d(struct TileCanvas *canvas, u32 line, u16 color)
{
    void (*draw)(u32 *, u32, u32);

    draw = CANVAS_ROUTINE(void (*)(u32 *, u32, u32), canvas, line_1px_4bpp);
    draw(canvas->tiles, line, color);
}

/* Draws a line three pixels wide on the canvas; `line` is its two end points. */
void obj_child_ram_call(struct TileCanvas *canvas, u32 line, u16 color)
{
    void (*fn)(u32 *, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32), canvas, line_3px_4bpp);
    fn(canvas->tiles, line, color);
}

/* Draws a dot of 2x2 pixels on the canvas. */
void rom_offset_call_e(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    void (*fn)(u32 *, u32, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot2x2_4bpp_clip);
    fn(canvas->tiles, x, y, color);
}

/* Draws a dot with gFillRect4bppRoutine on the canvas. */
void rom_offset_call_f(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    void (*fn)(u32 *, u32, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, gFillRect4bppRoutine);
    fn(canvas->tiles, x, y, color);
}

/* Draws a dot of 3x3 pixels on the canvas. */
void rom_offset_call_g(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    void (*fn)(u32 *, u32, u32, u32);

    fn = CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot3x3_4bpp_clip);
    fn(canvas->tiles, x, y, color);
}

/* Fills a rectangle of the canvas. */
void rom_offset_call_h(struct TileCanvas *canvas, u32 rect, u16 color)
{
    void (*draw)(u32 *, u32, u32);

    draw = CANVAS_ROUTINE(void (*)(u32 *, u32, u32), canvas, fill_rect_4bpp_clip_routine);
    draw(canvas->tiles, rect, color);
}

/* Clears the canvas' tile buffer. */
void obj_clear_buffer(struct TileCanvas *canvas)
{
    u32 zero;

    zero = 0;
    cpu_fast_set(&zero, canvas->tiles, 0x01000800);
}

/* Copies the canvas' tiles to VRAM and sets the scroll position of its layer. */
void obj_upload_tiles(struct TileCanvas *canvas)
{
    dma_copy_or_queue(canvas->tiles, canvas->charBase, 0x2000, 0x20, 0);
    *canvas->hofs = canvas->scrollX;
    *canvas->vofs = canvas->scrollY;
}

/* Sets the canvas' scroll position, written by obj_upload_tiles. */
void obj_set_offset(struct TileCanvas *canvas, s32 scrollX, s32 scrollY)
{
    canvas->scrollX = scrollX;
    canvas->scrollY = scrollY;
}

/* Frees the canvas' buffers, with flag bit 0 the canvas too. */
void obj_free_pair_bufs(struct TileCanvas *canvas, u32 flag)
{
    heap_free(canvas->codeBlock);
    if (canvas->spansBlock != NULL)
        heap_free(canvas->spansBlock);
    heap_free(canvas->tilesBlock);
    if ((flag & 1) != 0)
        heap_free_b(canvas);
}

/* Refreshes an object after its flags change: releases or updates its sprites (bit 0x2 of the halfword at
 * 0x6C picks release), updates its frame flags, then sets the sprite's four 2-bit priority fields to 3 when
 * value is more than 0x800 below the object's stored height at 0x3C, otherwise to 2. */
void obj_refresh_flags(struct RopeBrother *obj, s32 value)
{
    u32 flags;
    struct Sprite *sprite;

    flags = obj->hitTime << 16;
    if (flags != 0)
    {
        if (((flags >> 17) & 1) != 0)
            obj_release_sprites(&(obj)->base);
        else
            obj_update_sprites(&(obj)->base);
    }
    else
    {
        obj_update_sprites(&(obj)->base);
    }
    obj_update_frame_flags(&obj->base);
    if (value < (obj)->base.jumpY - 0x800)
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
 * updates its shadow for the jump height (obj_set_anim_from_offset).
 */
void obj_update_anim_state(struct MiniObj *obj)
{
    s32 mode;
    const u8 *dirRecords;
    void *sprite;

    if (!(obj->anim == obj->prevAnim && obj->frame == obj->prevFrame))
    {
        mode = obj->anim;
        if (mode <= 3)
        {
            if (mode < 0)
                goto skip_record;
            sprite = obj->sprite;
            dirRecords = gFrameRecordOffsets + 4;
            obj_load_record(sprite, dirRecords[obj->frame] + (gKeyRecOffsets + 1)[mode], 0, NULL, 0);
            if (obj->anim == 0)
                *&obj->sprite->flags.byte |= 0x10;
        }
    skip_record:;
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
    obj_set_anim_from_offset(obj);
}

/* Sets obj's class to gClassEb28 and gives it four 0x6C-byte children (kinds 3-6), each put in
 * list, with a sprite of art 0x5002 (A: anim 1, B: anim 2, both priority 3; C and D: anim 10,
 * priority 1) and its own object script. Returns obj. */
struct FourChildObj *obj_create_four_children(struct FourChildObj *obj, struct MiniObjList *list)
{
    obj->vtable = gClassEb28;
    obj->childA = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild0, 0), 3);
    list_insert(list, obj->childA);
    obj->childB = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild1, 0), 4);
    list_insert(list, obj->childB);
    obj->childC = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild2, 0), 5);
    list_insert(list, obj->childC);
    obj->childD = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild3, 0), 6);
    list_insert(list, obj->childD);
    obj_create_sprite_10(obj->childA, 4, 0x5002, 0, 1, 3);
    obj_create_sprite_10(obj->childB, 4, 0x5002, 0, 2, 3);
    obj_create_sprite_10(obj->childC, 4, 0x5002, 0, 0xA, 1);
    obj_create_sprite_10(obj->childD, 4, 0x5002, 0, 0xA, 1);
    obj_set_table_and_init(obj->childA, gObjScript08216582);
    obj_set_table_and_init(obj->childB, gObjScript08216578);
    obj_set_table_and_init(obj->childC, gObjScript0821658c);
    obj_set_table_and_init(obj->childD, gObjScript0821659a);
    return obj;
}

extern const struct TaskClass gClassEb10[];
extern const struct MiniObjClass gClassEb38[];
extern const struct MiniObjClass gClassEb48[];
extern const u8 gAnimData[];
extern const u8 gHeapTagRaw[];

// init_vt_08cdeb38, inlined: a rope turner.
static inline struct MiniObj *rope_turner_init(struct MiniObj *obj, const void *table)
{
    obj_init_big(obj, 1);
    obj->vtable = gClassEb38;
    obj_create_sprite_10(obj, 4, 0x5001, 0, 0, 3);
    obj_create_sprite_14(obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(obj, table);
    obj_update_anim_state(obj);
    return obj;
}

// init_vt_08cdeb48, inlined: one of the brothers.
static inline struct RopeBrother *rope_brother_init(struct RopeBrother *obj, u32 sprite, const void *table)
{
    obj_init_big(&obj->base, 0);
    obj->base.vtable = gClassEb48;
    obj_reset_flags(obj);
    obj_create_sprite_10(&obj->base, 0, sprite, 1, 0, 2);
    obj_create_sprite_14(&obj->base, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(&obj->base, table);
    obj_set_frame_table(&obj->base, gFrameRecordOffsets);
    obj_refresh_flags(obj, 0);
    return obj;
}

// path_init, inlined: copies the path routines to RAM and clears the points.
static inline struct Rope *rope_path_init(struct Rope *obj, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *p;
    u32 code;
    s32 i;

    p = heap_alloc_raw(0, size + 3, gHeapTagRaw);
    obj->codeBlock = p;
    code = ((u32)p + 3) & ~3;
    cpu_set(path_step_main, (void *)code, ((size / 4) & 0x1FFFFF) | 0x4000000);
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

extern const u8 gBuildingArchitectureTiles[];
extern const u8 gUnknownNoiseTiles[];
extern const u8 gUnidentifiedDitherStrip082151f9[];
extern const u8 gUnidentifiedDitherStrip08215106[];
extern const u8 gHeapTagList[];
extern const u8 gHeapTagWindow[];
extern const u8 gHeapTagTilemap[];
extern const u8 gTaskData2[];
extern const u8 gHeapTagGroup5005[];
extern const u8 gHeapTagCam[];
extern const u8 gHeapTagFour[];
extern const u8 gHeapTagGroup5001[];
extern const u8 gHeapTagChildA[];
extern const u8 gHeapTagChildB[];
extern const u8 gHeapTagChildC[];
extern const u8 gHeapTagChildD[];
extern const u8 gHeapTagPath[];
extern const u8 gObjScript08215644[];
extern const u8 gObjScript08215652[];
extern const u8 gObjScript0821532a[];
extern const u8 gObjScript08215338[];
extern const u8 gObjScript0821535e[];
extern const u8 gObjScript0821536a[];
extern const u8 gObjScript08215660[];
extern const u8 gObjScript0821566e[];
extern const u8 gObjScript08215306[];
extern const u8 gObjScript08215318[];
extern const u8 gObjScript08215346[];
extern const u8 gObjScript08215352[];

struct RopeJump *scene_init_kind2(struct RopeJump *obj, u8 prio, const void *tag)
{
    s32 i;
    s32 bx;
    s32 bz;
    u32 slots;
    struct RopeDrawTask *drawTask;
    vu16 *reg;
    s32 ax;
    s32 az;
    s32 *p;
    s32 level;

    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gClassEaf8;
    timer_init_default(&obj->wait);
    timer_set(&obj->wait, 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gAnimData, 0), 8, gAnimData, 0, 0x20);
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
    if (!get_flag_bit(0x1F4))
        obj->flags |= 0x20;
    if (!get_flag_bit(0x1F5))
    {
        tween_groups_set_flag_bit(0x1F5, 1);
        obj->flags |= 0xC0;
    }
    obj->flags |= 0x11;
    clear_gate_flags();
    vram_load_packed(gBuildingArchitectureTiles, (void *)0x06000000);
    vram_load_packed(gUnknownNoiseTiles, (void *)0x06007000);
    if (gSys.gbPlayer == 1)
        vram_load_packed(gUnidentifiedDitherStrip082151f9, gBgPaletteShadow);
    else
        vram_load_packed(gUnidentifiedDitherStrip08215106, gBgPaletteShadow);
    obj->objs = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagList, 0));
    {
        u16 soundId;
        struct DialogWindow *window =
            window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindow, 0), 1, 2, 0x17, 0xD);

        obj->window = window;
        soundId = 0x6E;
        window->soundId = 0;
        window->soundId = soundId;
    }
    obj->canvas = tilemap_obj_init(heap_alloc2(0x38, 0, gHeapTagTilemap, 0), 2, 3, 0x1D, 0xE, 0, (u8)0);
    tilemap_write_entry(obj->canvas, 1, 4, 4, 4);
    tilemap_write_entry(obj->canvas, 2, 0x10, 6, 0);
    tilemap_write_entry(obj->canvas, 3, 0x1F, 0x1A, 0);
    tilemap_write_entry(obj->canvas, 4, 0, 0, 0x1F);
    drawTask = heap_alloc2(0x24, 0, gTaskData2, 0);
    task_insert(&drawTask->task, 8, gTaskData2);
    drawTask->task.vtable = gClassEb10;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    obj->drawTask = drawTask;
    drawTask->task.parent = &obj->task;
    obj->banner = create_obj_group_5005(heap_alloc2(0x10, 0, gHeapTagGroup5005, 0));
    obj->view = obj_clear(heap_alloc2(0x30, 0, gHeapTagCam, 0), 8);
    obj_set_pos(obj->view, 0x800, 0x2000);
    obj_tween_step(obj->view);
    reg = &gBg3CntShadow;
    *reg = 0xE03;
    reg -= 7;
    *reg = 0x1E40;
    lookup_or_alloc_13b4(0, 0x1001, -1, 1);
    lookup_or_alloc_14b8(0, 0x1001, -1, 1);
    find_or_alloc_obj_slots(0, 0x1001, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(0, 0x1002, -1, 1);
    lookup_or_alloc_14b8(0, 0x1002, -1, 1);
    find_or_alloc_obj_slots(0, 0x1002, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(0, 0x105F, -1, 1);
    lookup_or_alloc_14b8(0, 0x105F, -1, 1);
    lookup_or_alloc_13b4(0, 0x107D, -1, 1);
    lookup_or_alloc_14b8(0, 0x107D, -1, 1);
    lookup_or_alloc_13b4(0, 0x105D, -1, 1);
    lookup_or_alloc_14b8(0, 0x105D, -1, 1);
    lookup_or_alloc_13b4(0, 0x107B, -1, 1);
    lookup_or_alloc_14b8(0, 0x107B, -1, 1);
    lookup_or_alloc_13b4(0, 0x1000, -1, 1);
    lookup_or_alloc_14b8(0, 0x1000, -1, 1);
    find_or_alloc_obj_slots(0, 0x1000, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(4, 0x5002, -1, 1);
    lookup_or_alloc_14b8(4, 0x5002, -1, 1);
    find_or_alloc_obj_slots(4, 0x5002, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(4, 0x5001, -1, 1);
    lookup_or_alloc_14b8(4, 0x5001, -1, 1);
    find_or_alloc_obj_slots(4, 0x5001, 0, 0, 0, &slots, -1);
    obj->children = obj_create_four_children(heap_alloc2(0x14, 0, gHeapTagFour, 0), obj->objs);
    obj->missMarks = create_obj_group_5001(heap_alloc2(0x1C, 0, gHeapTagGroup5001, 0));
    if (obj->flags & 0x20)
    {
        {
            struct MiniObjList *list1 = obj->objs;
            list_insert(list1, obj->turners[0] = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildA, 0),
                                                                  gObjScript08215644));
        }
        {
            struct MiniObjList *list2 = obj->objs;
            list_insert(list2, obj->turners[1] = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildB, 0),
                                                                  gObjScript08215652));
        }
        {
            struct MiniObjList *list3 = obj->objs;
            list_insert(list3, &(obj->brothers[0] = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildC, 0),
                                                                      0x1001, gObjScript0821532a))
                                    ->base);
        }
        {
            struct MiniObjList *list4 = obj->objs;
            list_insert(list4, &(obj->brothers[1] = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildD, 0),
                                                                      0x1002, gObjScript08215338))
                                    ->base);
        }
        obj_set_child_tables(obj, gObjScript0821535e, gObjScript0821536a);
    }
    else
    {
        {
            struct MiniObjList *list1 = obj->objs;
            list_insert(list1, obj->turners[0] = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildA, 0),
                                                                  gObjScript08215660));
        }
        {
            struct MiniObjList *list2 = obj->objs;
            list_insert(list2, obj->turners[1] = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildB, 0),
                                                                  gObjScript0821566e));
        }
        {
            struct MiniObjList *list3 = obj->objs;
            list_insert(list3, &(obj->brothers[0] = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildC, 0),
                                                                      0x1001, gObjScript08215306))
                                    ->base);
        }
        {
            struct MiniObjList *list4 = obj->objs;
            list_insert(list4, &(obj->brothers[1] = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildD, 0),
                                                                      0x1002, gObjScript08215318))
                                    ->base);
        }
        obj_set_child_tables(obj, gObjScript08215346, gObjScript08215352);
    }
    p = (s32 *)rope_path_init(heap_alloc2(0x238, 0, gHeapTagPath, 0), 0x20, 0xE8, 0x600);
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
        obj_list_update_pos(list, 0, cam->pixelY);
    }
    *(u16 *)gBgPaletteShadow = 0;
    reg = &gSys.objPalDirty;
    ((struct Sys *)reg)->bgPalDirty = 0xFFFF;
    return obj;
}

/* Destructor of the jump-rope minigame: saves the levels cleared to var 0x1CDE (and sets tween
 * flag 0x1F4 after more than one), destroys and frees every child object, the windows and the
 * timer, then removes the task (flags bit 0: free it too). */
void obj_end_sequence(struct RopeJump *obj, u32 flags)
{
    struct Rope *path;
    struct FourChildObj *children;
    struct RopeDrawTask *drawTask;
    struct MiniObjList *objs;

    obj->task.vtable = gClassEaf8;
    write_var(0x1CDE, obj->openLevels);
    if (obj->openLevels > 1)
        tween_groups_set_flag_bit(0x1F4, 1);
    path = obj->rope;
    if (path != NULL)
    {
        heap_free(path->codeBlock);
        heap_free_b(path);
    }
    if (obj->missMarks != NULL)
        obj_run_triples_free(obj->missMarks, 3);
    children = obj->children;
    if (children != NULL)
        MINI_OBJ_DELETE(children);
    if (obj->view != NULL)
        free_if_bit0(obj->view, 3);
    if (obj->banner != NULL)
        obj_run_children3_free(obj->banner, 3);
    drawTask = obj->drawTask;
    if (drawTask != NULL)
        task_delete(&drawTask->task);
    if (obj->canvas != NULL)
        obj_free_pair_bufs(obj->canvas, 3);
    if (obj->window != NULL)
        window_destroy(obj->window, 3);
    objs = obj->objs;
    if (objs != NULL)
        MINI_OBJ_DELETE(objs);
    obj_run_callbacks();
    set_flags_2_3(obj->task.parent);
    free_if_bit0_b(&obj->wait, 2);
    task_remove(&obj->task, flags);
}

// The jump-rope minigame, one frame: runs the current phase (ROPE_JUMP_PHASE_*), then keeps
// turner B's sprite word 0x14 at twice turner A's and moves the scroll tween's shadow.
void obj_state_machine(struct RopeJump *obj)
{
    u32 phase;
    u32 palMaskOffset;
    struct Sprite *spriteB;
    vu16 *blend;

    palMaskOffset = 0x884; // gSys: mask of the palettes to reload
    phase = obj->phase;
    switch (phase)
    {
    case ROPE_JUMP_PHASE_START:
        gSys.palMask = -1;
        set_slot_target(0, 4, -1); // song 4 on player slot 0
        obj->phase = ROPE_JUMP_PHASE_FADE_IN;
        break;
    case ROPE_JUMP_PHASE_FADE_IN:
        if (timer_tick(&obj->wait) != 0)
            obj->phase = ROPE_JUMP_PHASE_MENU;
        else
            obj_copy_end_points(obj);
        break;
    case ROPE_JUMP_PHASE_MENU:
        obj_panel_sequence(obj);
        break;
    case ROPE_JUMP_PHASE_TUTORIAL:
        obj_key_state_update(obj);
        break;
    case ROPE_JUMP_PHASE_PLAY:
        obj_phase4_step(obj);
        break;
    case ROPE_JUMP_PHASE_PAUSED:
        obj_set_mode_if_flag8(obj);
        break;
    case ROPE_JUMP_PHASE_FADE_OUT:
        if (timer_tick(&obj->wait) != 0)
            obj->phase = ROPE_JUMP_PHASE_EXIT;
        break;
    case ROPE_JUMP_PHASE_EXIT:
        palette_fill(0);
        slot_reset(0);
        blend = &gBldCntShadow;
        *blend = 0; // BLDCNT
        blend += 2;
        *blend = 0; // BLDY
        if (obj != NULL)
            task_delete(&obj->task);
        return;
    default:
        break;
    }
    spriteB = obj->turners[1]->sprite;
    spriteB->palMask = obj->turners[0]->sprite->palMask << 1;
    obj_copy_pos_to_shadow(obj->view);
}

extern const u8 gObjScript08215556[];

// The current language's text of the LangText at gText + off.
#define LANG_TEXT(off) (((const struct LangText *)(gText + (off)))->text[gSys.lang])

extern const struct MiniObjClass gClassEb58[];

// Like init_vt_08cdeb58: a class-Eb58 sprite object at (x, y, z).
static inline struct MiniObj *panel_sprite_init(struct MiniObj *obj, u32 arg, u32 x, s32 y, u32 z)
{
    obj_init_big(obj, 2);
    obj->vtable = gClassEb58;
    obj_create_sprite_10(obj, 2, 0x8004, 0, arg, 1);
    obj->sprite->flags.bits.mode = 1;
    obj_set_fields_18(obj, x, y, z);
    obj_init_class_38fa(obj, 0x1E);
    return obj;
}

static inline void phase4_set_tables_20_24(struct RopeJump *obj, const void *table_a, const void *table_b)
{
    obj_set_table_fields(&obj->brothers[0]->base, table_a);
    obj_set_table_fields(&obj->brothers[1]->base, table_b);
}

static inline void phase4_set_tables_28_2c(struct RopeJump *obj, const void *table_a, const void *table_b)
{
    obj_set_table_fields(obj->turners[0], table_a);
    obj_set_table_fields(obj->turners[1], table_b);
}

// The mean x (rope + 0) or z (rope + 8) of the rope's 15 points (avg_fields_sdiv15_b/_a).
static inline s32 rope_mean_x(void *rope)
{
    s32 sum = 0;
    struct AvgSample *e = (struct AvgSample *)rope;
    s32 i;

    for (i = 0; i < 15; i++)
        sum += e[i].v;
    return sum / 15;
}

static inline s32 rope_mean_z(void *rope)
{
    s32 sum = 0;
    struct AvgSample *e = (struct AvgSample *)((u8 *)rope + 8);
    s32 i;

    for (i = 0; i < 15; i++)
        sum += e[i].v;
    return sum / 15;
}

// path_step_loop_call on the minigame's rope: nonzero if it comes within `dist` of the point.
static inline u32 obj_rope_touches(struct RopeJump *obj, u32 x, u32 y, u32 z, u32 dist)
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

// obj_step_remove_when_done
static inline void rope_child_step(struct MiniObj *obj, struct MiniObjList *list)
{
    obj_script_step(obj);
    if (obj->sprite->flags.byte & 0x10)
    {
        if (obj_is_done(obj))
            obj_list_remove_call(list, obj);
    }
}

// One frame of the jump-rope minigame: the rope's ends follow the two turners, the two brothers (Mario
// with A, Luigi with B) are checked against the rope, and the other child objects on the list step.
void obj_update_grid_children(struct RopeJump *obj)
{
    s32 mean_x;
    s32 mean_z;
    struct MiniObj **turners;
    struct RopeBrother **brothers;
    s32 brother;
    s32 turner;
    struct MiniObj *node;
    struct MiniObj *next;

    mean_x = rope_mean_x(obj->rope);
    mean_z = rope_mean_z(obj->rope);
    obj_tween_step(obj->view);

    turners = obj->turners;
    for (turner = 0; turner < 2; turner++)
    {
        struct MiniObj *child = *turners++;

        obj_copy_mode_fields(child);
        if (obj->flags & ROPE_JUMP_FACE_ROPE)
            obj_set_dir_to_point(obj, child, mean_x, mean_z);
        obj_script_step(child);
        obj_update_anim_state(child);
    }

    obj_copy_end_points(obj);

    brothers = obj->brothers;
    for (brother = 0; brother < 2; brother++)
    {
        struct RopeBrother *child = brothers[brother];

        obj_copy_mode_fields(&child->base);
        if (obj->flags & ROPE_JUMP_FACE_ROPE)
            obj_set_dir_to_point(obj, &child->base, mean_x, mean_z);
        if (!(obj->flags & ROPE_JUMP_NO_HITS) &&
            obj_rope_touches(obj, child->base.pos.x, child->base.pos.y + child->base.jumpY, child->base.pos.z,
                             0x800) &&
            child->hitTime == 0)
        {
            set_slot_value(0x50, -1);
            child->hitTime = 90;
            child->misses++;
            if (!(obj->flags & ROPE_JUMP_NO_MISS_MARKS))
                obj_set_child_class_3a04(obj->missMarks, brother, child->misses);
        }
        if (child->hitTime != 0)
            child->hitTime--;
        if (obj->flags & ROPE_JUMP_JUMP_INPUT)
        {
            struct KeyRecord *keys = &gSys.keys[0];

            if (((keys->pressed & A_BUTTON) && brother == 0) || ((keys->pressed & B_BUTTON) && brother == 1))
            {
                if (obj_is_done(&child->base))
                    obj_set_table_fields(&child->base, gObjScript08215556);
            }
        }
        obj_script_step(&child->base);
        obj_refresh_flags(child, obj->rope->points[7].y);
    }

    for (node = obj->objs->head; node != NULL; node = next)
    {
        next = node->next;
        switch ((s32)node->kind)
        {
        case 3:
        case 4:
        case 5:
        case 6:
            obj_script_step(node);
            break;
        case 2:
            rope_child_step(node, obj->objs);
            break;
        }
    }
    obj_refresh_triples(obj->missMarks);
    obj_wait_children_done(obj->banner);
    obj_list_update_pos(obj->objs, 0, obj->view->pixelY);
}

extern const u8 gHeapTagPanelSprite[];
extern const u8 gObjScript0821567c[];
extern const u8 gObjScript08215562[];
extern const u8 gObjScript08215588[];
extern const u8 gObjScript082155ae[];
extern const u8 gObjScript082155d0[];
extern const u8 gObjScript082155f2[];
extern const u8 gObjScript08215618[];
extern const u8 gObjScript082153cc[];
extern const u8 gObjScript082153dc[];
extern const u8 gObjScript08215376[];
extern const u8 gObjScript082153bc[];
extern const u8 gObjScript08215682[];
extern const u8 gObjScript082156aa[];
extern const u8 gObjScript08215536[];
extern const u8 gObjScript08215546[];
extern const u8 gObjScript08215516[];
extern const u8 gObjScript08215526[];

/* Panel text sequence: each state draws one line of the panel text at its position (A or B side),
   starts the tweens and sprite fades for that line, and waits for them before the next state.
   Case 0 spawns the two panel sprites when the flag asks for them. */
void obj_panel_sequence(struct RopeJump *obj)
{
    s32 textA[2];
    u32 flagA;
    s32 textB[2];
    u32 flagB;

    obj_update_grid_children(obj);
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
        s32 busy = obj_flush_anim(obj->window);

        if (busy != 0)
            break;
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        obj->flags &= ~1;
        if (obj->flags & 0x40)
        {
            struct MiniObjList *list;
            struct MiniObjList *list2;

            list = obj->objs;
            list_insert(list,
                        panel_sprite_init(heap_alloc2(0x6C, 1, gHeapTagPanelSprite, 0), busy,
                                          obj->brothers[0]->base.pos.x, obj->brothers[0]->base.pos.y - 0x2000,
                                          obj->brothers[0]->base.pos.z));
            list2 = obj->objs;
            list_insert(list2,
                        panel_sprite_init(heap_alloc2(0x6C, 1, gHeapTagPanelSprite, 0), busy,
                                          obj->brothers[1]->base.pos.x, obj->brothers[1]->base.pos.y - 0x2000,
                                          obj->brothers[1]->base.pos.z));
            obj_init_class_38fa(&obj->brothers[0]->base, 0x3C);
            obj->step = 8;
            break;
        }
        switch (obj->openLevels)
        {
        case 1:
            win_draw_text(obj->window, LANG_TEXT(0x11C8B0), textB[0], textB[1], flagB);
            if (obj->flags & 0x80)
            {
                obj->flags &= ~0x80;
                obj->window->choice = obj->window->startChoice = 2;
            }
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 0xC;
            break;
        case 2:
            win_draw_text(obj->window, LANG_TEXT(0x11C8C4), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 0xC;
            break;
        case 3:
            win_draw_text(obj->window, LANG_TEXT(0x11C8D8), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 0xC;
            break;
        case 4:
            win_draw_text(obj->window, LANG_TEXT(0x11C8EC), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 0xC;
            break;
        case 5:
            win_draw_text(obj->window, LANG_TEXT(0x11C900), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 0xE;
            break;
        default:
            obj->step = 5;
            break;
        }
        break;
    }
    case 8:
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C040), textB[0], textB[1], flagB);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->step = 9;
        break;
    case 9:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C054), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 10;
        break;
    case 10:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C07C), textB[0], textB[1], flagB);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj_init_class_38fa(&obj->brothers[0]->base, 0x3C);
        obj_init_class_38fa(&obj->brothers[1]->base, 0x3C);
        obj_set_table_44(&obj->brothers[0]->base, gObjScript08215562);
        obj_set_table_44(&obj->brothers[1]->base, gObjScript08215588);
        obj->step = 0xB;
        break;
    case 0xB:
    {
        s32 busy = obj_flush_anim(obj->window);

        if (busy != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C090), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->flags &= ~0x40;
        obj->step = busy;
        break;
    }
    case 0xC:
    {
        s32 answer = obj_flush_anim(obj->window);

        switch (answer)
        {
        case 1:
            obj_release_and_flush(obj->window, 0);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->step = answer;
            break;
        case 2:
        case 999:
            obj_release_and_flush(obj->window, 0);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->step = 5;
            break;
        case 3:
            obj_release_and_flush(obj->window, 0);
            phase4_set_tables_20_24(obj, gObjScript082155f2, gObjScript08215618);
            obj->flags |= 2;
            obj->step = 2;
            break;
        }
        break;
    }
    case 2:
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C0A4), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 3;
        break;
    case 3:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C0B8), textB[0], textB[1], flagB);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->step = 4;
        break;
    case 4:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C0CC), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 1;
        break;
    case 1:
        if (obj_flush_anim(obj->window) != 0)
            break;
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        if (obj->flags & 0x20)
        {
            phase4_set_tables_20_24(obj, gObjScript082153cc, gObjScript082153dc);
            phase4_set_tables_28_2c(obj, gObjScript08215682, gObjScript082156aa);
        }
        else
        {
            phase4_set_tables_20_24(obj, gObjScript08215376, gObjScript082153bc);
            phase4_set_tables_28_2c(obj, gObjScript08215682, gObjScript082156aa);
        }
        obj_start_tween_len(obj->view, 0x800, 0x3400);
        obj->flags |= 1;
        obj_release_and_flush(obj->window, 0);
        if (obj->flags & 2)
            obj->phase = 3;
        else
            obj->phase = 4;
        obj->step = 0;
        break;
    case 5:
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C1E4), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 6;
        break;
    case 6:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        if (obj->flags & 0x20)
            phase4_set_tables_20_24(obj, gObjScript08215536, gObjScript08215546);
        else
            phase4_set_tables_20_24(obj, gObjScript08215516, gObjScript08215526);
        obj->step = 7;
        break;
    case 7:
        if (obj_is_done(&obj->brothers[0]->base))
        {
            timer_set(&obj->wait, 0x20);
            anim_task_start(heap_alloc2(0x24, 0, gAnimData, 0), 8, gAnimData, 1, 0x20);
            obj->phase = 6;
        }
        break;
    case 0xE:
        switch (obj->level = obj_flush_anim(obj->window))
        {
        case 1:
        case 2:
        case 3:
        case 4:
            obj_release_and_flush(obj->window, 0);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->step = 1;
            break;
        case 5:
        case 999:
            obj->level = 5;
            obj_release_and_flush(obj->window, 0);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->step = 0xF;
            break;
        }
        break;
    case 0xF:
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C914), textB[0], textB[1], flagA);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->step = 0xC;
        break;
    }
    update_obj_list();
}

extern const s8 gDirTab[];
extern const u8 gLoadRecordIds[];
extern const u8 gObjScript08216806[];
extern const void *const gPhase4ChildETable[];

// What obj_flush_anim returns once the player has answered the yes/no question.
#define ANSWER_YES 1
#define ANSWER_NO 2
#define ANSWER_CANCEL 999

extern const void *const gPhase4ChildCTable[];
extern const void *const gPhase4ChildDTable[];

#define PHASE4_TABLE(off) ((const u32 *)(gText + (off)))

// Draws the current language's entry of a text table at pos.
static inline void win_draw_lang_text_pos(void *win, const u32 *table, struct Vec2 pos)
{
    win_draw_text(win, (u8 *)table[gSys.lang], pos.x, pos.y, 0);
}

static inline void child_reset_flags(struct RopeBrother *obj)
{
    obj->hitTime = 0;
    obj->misses = 0;
}

static inline void phase4_child_setup(struct FourChildObj *sub, u32 arg)
{
    u32 idx = arg;

    obj_set_table_fields(sub->childC, gPhase4ChildETable[idx - 2]);
    idx -= 2;
    obj_load_record(sub->childD->sprite, gLoadRecordIds[idx], -1, 0, 0);
    obj_update_sprites(sub->childD);
    obj_set_table_fields(sub->childD, gObjScript08216806);
}

extern const u8 gObjScript082157b6[];
extern const u8 gObjScript082157c6[];
extern const u8 gObjScript082165c0[];
extern const u8 gObjScript08215896[];
extern const u8 gObjScript08215a94[];
extern const u8 gObjScript082165b4[];
extern const u8 gObjScript082165a8[];
extern const u8 gObjScript0821549c[];
extern const u8 gObjScript082154cc[];
extern const u8 gObjScript08215742[];
extern const u8 gObjScript08215782[];
extern const u8 gObjScript08215422[];
extern const u8 gObjScript0821546c[];
extern const u8 gObjScript082156ce[];
extern const u8 gObjScript0821570e[];
extern const u8 gObjScript0821563e[];
extern const u8 gObjScript082157d6[];
extern const u8 gObjScript08215814[];
extern const u8 gObjScript08215852[];

/* Jump-rope tutorial (ROPE_JUMP_PHASE_TUTORIAL), one step per frame. Two text bubbles above the turners
 * explain the controls: press A and Mario (unk20) jumps, press B and Luigi (unk24) jumps. The steps
 * show the bubble, slide the text window in and out, wait for the key, and show the misses (the
 * counter of the brother who jumped) before the tutorial ends with obj->phase = 2 (ROPE_JUMP_PHASE_MENU).
 * Each text is drawn at the turner it belongs to. */
void obj_key_state_update(struct RopeJump *obj)
{
    struct KeyRecord *keys = &gSys.keys[0];
    s32 turner_a_pos[2];
    s32 turner_b_pos[2];

    obj_update_grid_children(obj);
    turner_a_pos[0] = obj->turners[0]->sprite->x;
    turner_a_pos[1] = obj->turners[0]->sprite->y - 0x20;
    turner_b_pos[0] = obj->turners[1]->sprite->x;
    turner_b_pos[1] = obj->turners[1]->sprite->y - 0x10;
    switch (obj->step)
    {
    case 0:
        if (!obj_is_done(obj->turners[0]))
            break;
        obj->step = 1;
        obj->flags &= ~0x12;
        break;
    case 1:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C0E0), turner_a_pos[0], turner_a_pos[1], 1);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->flags &= ~1;
        obj->step = 2;
        break;
    case 2:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_slide_setup(obj->window, 0, 0, 10);
        obj->step = 3;
        break;
    case 3:
        if (!obj_slide_advance(obj->window))
            break;
        if (keys->pressed & 1)
        {
            obj_set_table_fields(&obj->brothers[0]->base, gObjScript08215556);
            obj->step = 4;
        }
        else if (keys->pressed & 2)
        {
            obj_set_table_fields(&obj->brothers[1]->base, gObjScript08215556);
            obj->step = 5;
        }
        break;
    case 4:
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C0F4), turner_b_pos[0], turner_b_pos[1], 1);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->step = 6;
        break;
    case 5:
        if (!obj_is_done(&obj->brothers[1]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C108), turner_b_pos[0], turner_b_pos[1], 2);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->step = 1;
        break;
    case 6:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C11C), turner_a_pos[0], turner_a_pos[1], 2);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 7;
        break;
    case 7:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_slide_setup(obj->window, 0xF0, 0, 10);
        obj->step = 8;
        break;
    case 8:
        if (!obj_slide_advance(obj->window))
            break;
        if (keys->pressed & 2)
        {
            obj_set_table_fields(&obj->brothers[1]->base, gObjScript08215556);
            obj->step = 9;
        }
        else if (keys->pressed & 1)
        {
            obj_set_table_fields(&obj->brothers[0]->base, gObjScript08215556);
            obj->step = 10;
        }
        break;
    case 9:
        if (!obj_is_done(&obj->brothers[1]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C0F4), turner_b_pos[0], turner_b_pos[1], 2);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->step = 11;
        break;
    case 10:
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C130), turner_b_pos[0], turner_b_pos[1], 1);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->step = 6;
        break;
    case 11:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C144), turner_a_pos[0], turner_a_pos[1], 1);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 12;
        break;
    case 12:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        phase4_set_tables_28_2c(obj, gObjScript082157d6, gObjScript082157d6);
        obj->flags |= 0xD;
        obj->step = 13;
        break;
    case 13:
        if (!obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~5;
        if (obj->brothers[0]->misses != 0)
        {
            win_draw_text(obj->window, LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 1);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 12;
        }
        else
        {
            win_draw_text(obj->window, LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 1);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 14;
        }
        child_reset_flags(obj->brothers[0]);
        break;
    case 14:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C158), turner_a_pos[0], turner_a_pos[1], 2);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 15;
        break;
    case 15:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        phase4_set_tables_28_2c(obj, gObjScript08215814, gObjScript08215814);
        obj->flags |= 5;
        obj->step = 16;
        break;
    case 16:
        if (!obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~5;
        if (obj->brothers[1]->misses != 0)
        {
            win_draw_text(obj->window, LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 2);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 15;
        }
        else
        {
            win_draw_text(obj->window, LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 2);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 17;
        }
        child_reset_flags(obj->brothers[1]);
        break;
    case 17:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C194), turner_a_pos[0], turner_a_pos[1], 0);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 18;
        break;
    case 18:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        phase4_set_tables_28_2c(obj, gObjScript08215852, gObjScript08215852);
        obj->flags |= 5;
        obj->step = 19;
        break;
    case 19:
        if (!obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~0xD;
        if (obj->brothers[0]->misses != 0 || obj->brothers[1]->misses != 0)
        {
            win_draw_text(obj->window, LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 0);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 18;
        }
        else
        {
            win_draw_text(obj->window, LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 0);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 20;
        }
        child_reset_flags(obj->brothers[0]);
        child_reset_flags(obj->brothers[1]);
        break;
    case 20:
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C1A8), turner_a_pos[0], turner_a_pos[1], 0);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 21;
        break;
    case 21:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        obj_start_tween_len(obj->view, 0x800, 0x2000);
        obj->flags = (obj->flags | 0x11) & ~2;
        phase4_set_tables_20_24(obj, gObjScript0821549c, gObjScript082154cc);
        phase4_set_tables_28_2c(obj, gObjScript08215742, gObjScript08215782);
        obj->step = 22;
        break;
    case 22:
        if (!obj_is_done(obj->turners[0]))
            break;
        obj->phase = 2;
        obj->step = 0;
        break;
    }
    update_obj_list();
}

// Phase 4 of the jump-rope minigame, one frame: plays the chosen level (unk60) until the
// brothers clear it or one of them misses three times, then shows the result or asks whether
// to try again, and goes back to the menu (phase 2).
void obj_phase4_step(struct RopeJump *obj)
{
    struct Vec2 aboveTurnerA;
    struct Vec2 aboveTurnerB;

    aboveTurnerA.x = obj->turners[0]->sprite->x;
    aboveTurnerA.y = obj->turners[0]->sprite->y - 0x18;
    aboveTurnerB.x = obj->turners[1]->sprite->x;
    aboveTurnerB.y = obj->turners[1]->sprite->y - 0x10;
    obj_update_grid_children(obj);

    // A third miss by either brother stops the rope.
    if (!(obj->flags & ROPE_JUMP_NO_HITS) &&
        (obj->brothers[0]->misses > ROPE_JUMP_MAX_MISSES || obj->brothers[1]->misses > ROPE_JUMP_MAX_MISSES))
    {
        set_slot_value(0x76, -1);
        phase4_set_tables_28_2c(obj, gObjScript082157b6, gObjScript082157c6);
        obj_set_table_fields(obj->children->childA, gObjScript082165c0);
        obj->flags = (obj->flags & ~ROPE_JUMP_JUMP_INPUT) | ROPE_JUMP_NO_HITS;
        obj->step = 3;
    }

    switch (obj->step)
    {
    case 0: // turners ready: show the level banner and the miss marks
        if (!obj_is_done(obj->turners[0]))
            break;
        obj->flags &= ~ROPE_JUMP_NO_HITS;
        obj_init_pair(obj->banner, obj->level);
        init_obj_table_classes(obj->missMarks);
        obj->step = 1;
        break;
    case 1: // start swinging the level's rope pattern
        if (!obj_triples_done(obj->missMarks))
            break;
        if (obj->level == ROPE_JUMP_LEVELS)
        {
            phase4_set_tables_28_2c(obj, gObjScript08215896, gObjScript08215a94);
            obj_set_table_fields(obj->children->childA, gObjScript082165b4);
            obj->pattern = 0;
        }
        else
        {
            phase4_set_tables_28_2c(obj, gPhase4ChildCTable[obj->level - 1],
                                    gPhase4ChildDTable[obj->level - 1]);
            obj_set_table_fields(obj->children->childA, gObjScript082165a8);
        }
        obj->flags |= ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE;
        obj->step = 2;
        break;
    case 2: // pattern over: level 5 goes on to its next pattern, otherwise the level is cleared
        if (!obj_is_done(obj->turners[0]))
            break;
        if (obj->level == ROPE_JUMP_LEVELS)
        {
            if (++obj->pattern >= ROPE_JUMP_FINAL_PATTERNS)
            {
                win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
                obj_set_table_fields(obj->turners[0], gObjScript0821567c);
                obj->flags &= ~(ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE);
                obj->step = 9;
            }
            else
            {
                phase4_set_tables_28_2c(obj, gPhase4ChildCTable[obj->pattern],
                                        gPhase4ChildDTable[obj->pattern]);
                obj->step = 2;
            }
        }
        else
        {
            s32 cleared;

            win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
            obj_set_table_fields(obj->turners[0], gObjScript0821567c);
            cleared = obj->openLevels + 1;
            if (cleared > 1)
            {
                if (cleared > ROPE_JUMP_LEVELS)
                    cleared = ROPE_JUMP_LEVELS;
            }
            else
            {
                cleared = 1;
            }
            obj->openLevels = cleared;
            obj->flags &= ~(ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE);
            obj->step = 9;
        }
        break;
    case 3: // third miss: turner B comments, then the misses are reset
        if (!obj_is_done(obj->turners[0]))
            break;
        win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C1BC), aboveTurnerB);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        child_reset_flags(obj->brothers[0]);
        child_reset_flags(obj->brothers[1]);
        obj->step = 4;
        break;
    case 4: // turner A asks whether to try again
        if (obj_flush_anim(obj->window) != 0)
            break;
        win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C89C), aboveTurnerA);
        obj_set_table_fields(obj->turners[0], gObjScript0821567c);
        obj->step = 5;
        break;
    case 5: // the answer
        switch (obj_flush_anim(obj->window))
        {
        case ANSWER_YES:
            obj_release_and_flush(obj->window, 0);
            obj_init_triples_class(obj->missMarks);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->step = 6;
            break;
        case ANSWER_NO:
        case ANSWER_CANCEL:
            obj_release_and_flush(obj->window, 0);
            obj_init_triples_class(obj->missMarks);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->step = 7;
            break;
        }
        break;
    case 6: // once the brothers are in place, the level starts over (unless the phase changed)
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        obj->step = 0;
        break;
    case 7: // gave up: everyone walks back and the view scrolls
        if (!obj_is_done(&obj->brothers[0]->base))
            break;
        if (obj->flags & ROPE_JUMP_ALT_ENDING)
        {
            phase4_set_tables_20_24(obj, gObjScript0821549c, gObjScript082154cc);
            phase4_set_tables_28_2c(obj, gObjScript08215742, gObjScript08215782);
        }
        else
        {
            phase4_set_tables_20_24(obj, gObjScript08215422, gObjScript0821546c);
            phase4_set_tables_28_2c(obj, gObjScript082156ce, gObjScript0821570e);
        }
        obj_start_tween_len(obj->view, 0x800, 0x2000);
        obj->flags &= ~ROPE_JUMP_FACE_ROPE;
        obj->step = 8;
        break;
    case 8: // turner B's parting words, then back to the menu
        if (!obj_is_done(obj->turners[0]))
            break;
        win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C1F8), aboveTurnerB);
        obj_set_table_fields(obj->turners[1], gObjScript0821567c);
        obj->flags &= ~ROPE_JUMP_ROPE_FOLLOWS;
        obj->phase = 2;
        obj->step = 6;
        break;
    case 9: // cleared: show the clear banner
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        obj_init_single(obj->banner);
        obj_start_tween_len(obj->view, 0x800, 0);
        obj->step = 10;
        break;
    case 10: // score the try, then save the level and the score
    {
        s32 score;

        if (!obj_slot0_is_empty(obj->banner))
            break;
        phase4_set_tables_20_24(obj, gObjScript0821563e, gObjScript0821563e);
        score = 6 - obj->brothers[1]->misses;
        score -= obj->brothers[0]->misses;
        obj->score = score;
        phase4_child_setup(obj->children, obj->score);
        write_var(0x1CD8, obj->level);
        game_var_write(0x11, obj->score);
        obj->step = 11;
        break;
    }
    case 11: // everyone walks back while the rope swings on
        if (!obj_is_done(obj->children->childC))
            break;
        obj_start_tween_len(obj->view, 0x800, 0x2000);
        obj->flags |= ROPE_JUMP_ROPE_FOLLOWS | ROPE_JUMP_NO_HITS;
        phase4_set_tables_20_24(obj, gObjScript08215422, gObjScript0821546c);
        phase4_set_tables_28_2c(obj, gObjScript082156ce, gObjScript0821570e);
        obj->step = 12;
        break;
    case 12: // back to the menu, after one more text from turner B if flagged
        if (!obj_is_done(obj->turners[0]))
            break;
        if (obj->flags & ROPE_JUMP_ALT_ENDING)
        {
            win_draw_lang_text_pos(obj->window, PHASE4_TABLE(0x11C2FC), aboveTurnerB);
            obj_set_table_fields(obj->turners[1], gObjScript0821567c);
            obj->step = 13;
        }
        else
        {
            obj->phase = 2;
            obj->step = 6;
        }
        obj->flags &= ~ROPE_JUMP_ALT_ENDING;
        break;
    case 13:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        obj->phase = 2;
        obj->step = 6;
        break;
    }
    update_obj_list();
}

/* Redraws the rope's grid lines when the object's flag bit 0 is set: the rope's 14 segments in the x/z plane,
 * then in the x/(y+z) plane, all centred on the rope's average point. The grid child draws each line. */
void grid_lines_obj_draw_grid(struct RopeJump *obj)
{
    struct Rope *rope;
    s32 anchorZ;
    s32 sumX;
    s32 sumY;
    s32 i;
    s32 args[4];

    anchorZ = obj->view->y;
    if (obj->flags & ROPE_JUMP_ROPE_FOLLOWS)
    {
        obj_clear_buffer(obj->canvas);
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
        obj_set_offset(obj->canvas, sumX, sumY);
        for (i = 0; i < ROPE_POINTS - 1;)
        {
            struct Rope *line = obj->rope;
            s32 next;

            args[0] = sumX + (line->points[i].x >> 8);
            args[1] = ((line->points[i].z - anchorZ) >> 8) + sumY;
            next = i + 1;
            args[2] = sumX + (line->points[next].x >> 8);
            args[3] = ((line->points[next].z - anchorZ) >> 8) + sumY;
            obj_child_ram_call(obj->canvas, (u32)args, 1);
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
            obj_child_ram_call(obj->canvas, (u32)args, (i & 2) ? 2 : 3);
            i = next;
        }
        obj_upload_tiles(obj->canvas);
    }
}

/* Per-frame update of the object lists: runs the list pass, then the update routine on the root list
 * (its second part at +0xA14), builds the OAM entries, and draws the grid lines of obj's child. */
void obj_frame_update(struct RopeDrawTask *obj)
{
    struct RopeJump *game = (struct RopeJump *)obj->task.parent;
    u8 *root;
    void (**listFn)();

    obj_list_pass_0a8c();
    listFn = &gSpriteSortRoutine;
    root = gObjLists.buf3C;
    (*listFn)(root, root + 0xA14);
    gSys.oamCur = gSpriteEmitRoutine(gObjLists.buf3C, gSys.oamCur);
    grid_lines_obj_draw_grid(game);
}

/* Turns obj to face the point (x, y): the angle from obj's position to it, cut into eight
 * sectors, gives the direction in dir52 (gDirTab maps the sector to a direction). */
void obj_set_dir_to_point(struct RopeJump *unused, struct MiniObj *obj, s32 x, s32 y)
{
    s32 dx = ((obj->pos.x - x) << 8) >> 16;
    s32 dy = (s32)((obj->pos.z - y) << 8) >> 16;
    u32 angle = (u16)arc_tan2(dx, dy);
    u32 sector = (angle + 0x1000) >> 13;
    obj->frame = gDirTab[sector];
}

// Copies the path's two end points into obj->points40: the start at [0..2], the end at [42..44],
// each as x, y (its anchor added, minus 0x800) and z. Then calls the path's step routine on the table.
void obj_copy_end_points(struct RopeJump *obj)
{
    struct MiniObj *start;
    struct MiniObj *end;
    u32 *points;
    u32 startX;
    u32 startY;
    u32 startZ;
    u32 endX;
    u32 endY;
    u32 endZ;
    u32 yBias;

    if ((obj->flags & 1) != 0)
    {
        start = obj->turners[0];
        startX = start->pos.x;
        startY = start->pos.y + start->jumpY;
        startZ = start->pos.z;
        points = (u32 *)obj->rope;
        yBias = 0xFFFFF800;
        startY = startY + yBias;
        points[0] = startX;
        points[1] = startY;
        points[2] = startZ;
        end = obj->turners[1];
        endX = end->pos.x;
        endY = end->pos.y + end->jumpY;
        endZ = end->pos.z;
        endY = endY + yBias;
        points[42] = endX;
        points[43] = endY;
        points[44] = endZ;
        ((void (*)(void *))(*(u32 *)((u8 *)points + 0x234) + (path_step_main_routine - path_step_main)))(
            points);
    }
}

/* Paused jump-rope game: START goes back to playing. */
void obj_set_mode_if_flag8(struct RopeJump *obj)
{
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        obj->phase = ROPE_JUMP_PHASE_PLAY;
    }
}

/* Gives the two rope turners their scripts. */
void obj_set_child_tables_28_2c(struct RopeJump *obj, const void *table_a, const void *table_b)
{
    obj_set_table_fields(obj->turners[0], table_a);
    obj_set_table_fields(obj->turners[1], table_b);
}

/* Gives the two brothers their script tables: Mario (jumps with A) and Luigi (jumps with B). */
void obj_set_child_tables(struct RopeJump *obj, const void *mario_table, const void *luigi_table)
{
    obj_set_table_fields(&obj->brothers[0]->base, mario_table);
    obj_set_table_fields(&obj->brothers[1]->base, luigi_table);
}

// Shows a try's score: sub->childC gets the score's table (gPhase4ChildETable), sub->childD the score's sprite
// record
// (gLoadRecordIds); both are indexed by score - 2. Then sub->childD gets its script.
void obj_phase4_child_setup(struct FourChildObj *sub, u32 score)
{
    u32 idx = score;

    obj_set_table_fields(sub->childC, gPhase4ChildETable[idx - 2]);
    idx -= 2;
    obj_load_record(sub->childD->sprite, gLoadRecordIds[idx], -1, NULL, 0);
    obj_update_sprites(sub->childD);
    obj_set_table_fields(sub->childD, gObjScript08216806);
}

/* Sets the object's class (unk10) to gClassEb28, then frees the object when free_flag bit 0 is set. */
void obj_class_eb28_free(struct FourChildObj *obj, u32 free_flag)
{
    obj->vtable = gClassEb28;
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}

/* Destroy handler for the gClassEb38 class (the rope turner): sets the class again, then destroys the
 * object's sprites (flags as in obj_destroy_sprites). */
void obj_class_eb38_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEb38;
    obj_destroy_sprites(obj, flags);
}

/* Sets up a rope turner object at (x, y): a one-sprite big object with the gClassEb38 class, a
 * sprite from bank 4 and one from bank 0, its table script, and its first animation state. */
struct MiniObj *init_vt_08cdeb38(struct MiniObj *obj, const void *table, u32 x, u32 y)
{
    obj_init_big(obj, 1);
    obj->vtable = gClassEb38;
    obj_create_sprite_10(obj, 4, 0x5001, 0, 0, 3);
    obj_create_sprite_14(obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(obj, table);
    obj_update_anim_state(obj);
    return obj;
}

/* Clears the object's flags and its counter, so it starts from an idle state. */
void obj_reset_flags(struct RopeBrother *obj)
{
    obj->hitTime = 0;
    obj->misses = 0;
}

/* Switches a grid object to the class-EB48 table, then destroys its sprites (flags as in
 * obj_destroy_sprites). */
void obj_class_eb48_destroy(struct RopeBrother *obj, u32 flags)
{
    obj->base.vtable = gClassEb48;
    obj_destroy_sprites(&obj->base, flags);
}

/* Initialises a grid object as the one with class gClassEb48: base init, flags reset, two sprite components (the
   second with scale 0x1000), its table set up from a2, the shared frame-offset table attached, and flags refreshed. */
struct RopeBrother *init_vt_08cdeb48(struct RopeBrother *obj, u32 a1, const void *a2, u32 a3)
{
    obj_init_big(&obj->base, 0);
    obj->base.vtable = gClassEb48;
    obj_reset_flags(obj);
    obj_create_sprite_10(&obj->base, 0, a1, 1, 0, 2);
    obj_create_sprite_14(&obj->base, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(&obj->base, a2);
    obj_set_frame_table(&obj->base, gFrameRecordOffsets);
    obj_refresh_flags(obj, 0);
    return obj;
}

/* Runs the object's script step. Once its sprite has flag 0x10 set and the object is done, removes it
   from `list`. */
void obj_step_remove_when_done(struct MiniObj *obj, struct MiniObjList *list)
{
    obj_script_step(obj);
    if (obj->sprite->flags.byte & 0x10)
    {
        if (obj_is_done(obj))
        {
            obj_list_remove_call(list, obj);
        }
    }
}

/* Gives a grid object the gClassEb58 panel class and destroys its sprites (flags as in
 * obj_destroy_sprites). */
void obj_class_eb58_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEb58;
    obj_destroy_sprites(obj, flags);
}

/* Initialises a grid object as a panel sprite (class gClassEb58): base init, a sprite with animation
   anim in bank 2 that is set to mode 1, its position x, y, z, and the 0x1E class setup. */
struct MiniObj *init_vt_08cdeb58(struct MiniObj *obj, u32 anim, u32 x, u32 y, u32 z)
{
    obj_init_big(obj, 2);
    obj->vtable = gClassEb58;
    obj_create_sprite_10(obj, 2, 0x8004, 0, anim, 1);
    obj->sprite->flags.bits.mode = 1;
    obj_set_fields_18(obj, x, y, z);
    obj_init_class_38fa(obj, 0x1E);
    return obj;
}

/* Mean of the rope's 15 z values. The points are struct RopePoint (x, y, z), so the
 * z at offset 8 of each 12-byte point is read from obj + 8 with a stride of 12. */
s32 avg_fields_sdiv15_a(void *rope)
{
    s32 sum = 0;
    struct AvgSample *samples = (rope + 8);
    s32 i;

    for (i = 0; i < 15; i++)
        sum += samples[i].v;
    return sum / 15;
}

/* Mean x of the rope's 15 points: the x of each point is the first word of its 12-byte entry
 * (the z mean is avg_fields_sdiv15_a, which starts at rope + 8). */
s32 avg_fields_sdiv15_b(void *rope)
{
    s32 sum = 0;
    struct AvgSample *points = rope;
    s32 i;

    for (i = 0; i < 15; i++)
        sum += points[i].v;
    return sum / 15;
}

/* Runs the path's copy of path_step_loop on the point (x, y, z), with the squared distance dist * dist
 * as its limit. Returns 1 if the loop reports a hit (nonzero), 0 otherwise. */
u32 path_step_loop_call(struct Rope *obj, u32 x, u32 y, u32 z, u32 dist)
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

/* Runs the path's step routine: path_step_main_routine, reached through the code copy whose base is stored at
   path234, called with the path object. */
void path_step_main_call(struct Rope *obj)
{
    ((void (*)(void *))(obj->code + (path_step_main_routine - path_step_main)))(obj);
}

/* Frees the path's copied path_step_main block (path230); when bit 0 of free_flag is set, also frees the
 * object itself. */
void path_free(struct Rope *obj, u32 free_flag)
{
    heap_free(obj->codeBlock);
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}

/* Allocates the path's copy of path_step_main (4-byte aligned) and clears its 15 entries in
 * three tables; a1..a3 are stored at unk21C..unk224. */
struct Rope *path_init(struct Rope *obj, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *block;
    u32 code_start;
    s32 i;

    block = heap_alloc_raw(0, size + 3, gHeapTagRaw);
    obj->codeBlock = block;
    code_start = ((u32)block + 3) & ~3;
    cpu_set(path_step_main, (void *)code_start, ((size / 4) & 0x1FFFFF) | 0x4000000);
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

/* Sets the object's class to gClassEb10 and removes it from the task list (flags: the list kind
 * task_remove takes). */
void obj_remove_task_eb10(struct RopeDrawTask *obj, u32 flags)
{
    obj->task.vtable = gClassEb10;
    task_remove(&obj->task, flags);
}

/* Inserts obj as a task of the given kind, then sets its class to gClassEb10 and clears its scroll position. */
struct RopeDrawTask *init_vt_08cdeb10(struct RopeDrawTask *obj, u8 kind, u8 *data)
{
    task_insert(&obj->task, kind, data);
    obj->task.vtable = gClassEb10;
    obj->scrollY = 0;
    obj->scrollX = 0;
    return obj;
}

/* The second minigame of this file: enemies circle around a pair of parts with a line between them, which
 * the player moves and turns. A part that caught a shot fires it back, and shots bounce off the line. */

/* PairPart.flags */
#define PART_LOADED 1 /* caught a shot and can fire it */
#define PART_NO_HITS 2
#define PART_HIT 8 /* was hit: the clock runs faster for a while */

/* One of the two parts of the player's pair */
struct PairPart
{
    struct MiniObj base;
    u16 flags; /* PART_* */
    s16 hitTime; /* frames left of the hit animation */
    u16 index;
    s32 sine; /* of the pair's angle */
    s32 cosine;
    s32 distance; /* from the middle of the pair, in pixels, negative for the first part */
};

/* PlayerPair.mode */
enum PairMode
{
    PAIR_PLAY,
    PAIR_NO_INPUT,
    PAIR_ENDING,     /* no input, and the enemies fade out or vanish */
    PAIR_ENEMIES_STOP /* no input, and the enemies stop moving */
};

/* The player's pair (grid_lines_obj_step_motion): the d-pad moves it, A/B turn it, R/L fire from the
   first/second part. */
struct PlayerPair
{
    struct PairPart *parts[2];
    struct MiniObj *middle; /* flashes when a shot bounces off the line */
    struct MiniObj *loadedMarks[2]; /* shown at a part while it is loaded */
    struct Triple pos;
    struct Triple step; /* this frame's d-pad step */
    s32 angle; /* 0-255 */
    s32 sine;
    s32 cosine;
    struct Triple lineStart; /* the line shots bounce off */
    struct Triple lineEnd;
    u32 mode; /* enum PairMode */
    s32 score; /* enemies hit */
    s32 catchable; /* goes up with each enemy hit, 4 of them make an enemy fire a shot that can be caught */
    s32 turnSpeed; /* of the ring of enemies, reversed each time one is hit */
};

/* Shot.state */
enum ShotState
{
    SHOT_CATCHABLE,    /* a part it touches catches it */
    SHOT_FIRED,        /* hits the parts, bounces off the line */
    SHOT_REFLECT,      /* bounced: hits enemies within 10 (18) px */
    SHOT_REFLECT_WIDE, /* fired by a part: hits enemies within 12 (24) px */
    SHOT_VANISH,       /* missed: sets up the fade */
    SHOT_FADE,         /* shrinks away */
    SHOT_HIT,          /* stops moving, then fades */
    SHOT_HIT_FADE
};

#define SHOT_LIFETIME 120

/* A shot (obj_init_projectile, stepped by obj_line_bounce_step). */
struct Shot
{
    struct MiniObj base;
    u32 state; /* enum ShotState */
    struct Triple velocity;
    u32 angle; /* direction, 0-255 */
    s32 time; /* frames left before it vanishes, then those of the fade */
};

/* Orbiter.state */
enum OrbiterState
{
    ORBITER_APPEAR,  /* grows in while it moves onto its orbit */
    ORBITER_ORBIT,
    ORBITER_HIT,     /* set from outside when it gets hit */
    ORBITER_KNOCKED, /* flies outward, leaving a trail */
    ORBITER_CHARGE,  /* set by obj_init_fields_8c_load: fires after 30 frames */
    ORBITER_FIRED,   /* waits for the firing animation to end */
    ORBITER_FADE_OUT, /* the game is over: shrinks away */
    ORBITER_GONE,    /* hidden for 120 frames */
    ORBITER_REAPPEAR
};

/* An enemy circling the screen's middle on an ellipse (built by obj_init_bullet). */
struct Orbiter
{
    struct MiniObj base;
    struct Triple center;
    s32 baseAngle;
    u32 angle; /* baseAngle plus the turn of the ring */
    s32 radiusX;
    s32 radiusZ;
    u16 idleTime; /* frames spent orbiting; the one that waited longest fires next */
    s16 hitTimer;
    s16 state; /* enum OrbiterState */
    s16 stateTimer;
    u16 flags;
    u16 shotKind; /* SHOT_CATCHABLE or SHOT_FIRED */
    struct Triple *shotTarget;
    u16 hits; /* after the first hit, the damaged animations are used */
};

#define RING_ORBITERS 11

/* The kinds of objects in the ring game's list (MiniObj.kind) */
enum RingObjKind
{
    RING_OBJ_PART_A,
    RING_OBJ_PART_B,
    RING_OBJ_MIDDLE,
    RING_OBJ_ORBITER,      /* on its orbit */
    RING_OBJ_ORBITER_AWAY, /* hit or fading */
    RING_OBJ_SHOT,
    RING_OBJ_TRAIL,
    RING_OBJ_LOADED_MARK
};

/* The time bar (obj_init_counter): an icon that crosses the screen towards a label as time runs. */
struct TimeBar
{
    s32 limit;       /* frames the bar takes to fill: 0x1C20 (2 minutes) */
    s32 elapsed;     /* frames counted so far */
    s32 boostFrames; /* while nonzero, time runs 4 times as fast */
    struct MiniObj *icon;
    struct MiniObj *label;
};

/* Draws the sprites each frame. */
struct RingDrawTask
{
    struct Task task;
    s32 unk1C;
    s32 unk20;
};

/* RingGame.stage */
enum RingGameStage
{
    RING_GAME_START, /* reload the palettes, start the music */
    RING_GAME_FADE_IN,
    RING_GAME_MENU, /* child_states_obj_run_stage */
    RING_GAME_TUTORIAL, /* obj_run_phases */
    RING_GAME_PLAY, /* obj_run_substates */
    RING_GAME_PAUSED, /* START goes back to playing */
    RING_GAME_FADE_OUT,
    RING_GAME_EXIT
};

/* RingGame.flags */
#define RING_GAME_FIRST_TIME 0x01 /* one more text before the menu */
#define RING_GAME_RECORD_SET 0x02 /* the player has beaten the first record before: the short menu */
#define RING_GAME_HOLD 0x04 /* the tutorial holds the objects still */
#define RING_GAME_SHOW_SCORE 0x08
#define RING_GAME_OFFER_TUTORIAL 0x10 /* the menu's cursor starts on the tutorial */

/* The task of the ring game (obj_init_screen, child_states_obj_run_state, obj_destroy_all). */
struct RingGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct PlayerPair *pair;
    void *region; /* argument of grid_lines_obj_step_motion, not used */
    struct Banner *banner;
    struct RingDrawTask *drawTask;
    struct Scroller *view;
    u8 filler34[0x38 - 0x34];
    struct DialogWindow *window;
    struct TimeBar *timeBar;
    struct Orbiter *orbiters[RING_ORBITERS]; /* of the tutorial */
    struct NumberLabel *scoreLabel;
    struct Timer wait; /* of the fades and of the score label */
    s16 scroll[0x100][2]; /* BG3 HBlank scroll rows (x, y) for start_hblank_scroll_dma (gHBlankScrollRows) */
    u32 stage; /* enum RingGameStage */
    u32 step; /* within the stage */
    s32 stepTime; /* frames counted in the current step */
    s32 turn; /* of the ring of enemies, 1/256 */
    s32 record; /* at least 20; kept in var 0x1CE1 */
    s32 bestScore; /* of this visit, at least 20; kept in var 0x1CDB */
    u32 wavePhase; /* advanced by obj_update_children */
    u32 flags; /* RING_GAME_* */
};

extern const struct MiniObjClass gClassEbc8[];

static inline struct PairPart *grid_ebc8_init(struct PairPart *obj, u32 kind, s32 distance, u32 index)
{
    obj_init_big(&obj->base, kind);
    obj->base.vtable = gClassEbc8;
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
void obj_place_child(struct PairPart *obj, u32 mode, u32 angle, struct Triple *center, u32 anim)
{
    s32 distance = obj->distance;
    s32 left;
    u32 angle_byte;

    obj->base.pos.x = center->x - distance * obj->cosine;
    obj->base.pos.z = center->z + distance * obj->sine;
    angle_byte = angle & 0xFF;
    obj->base.sprite->rotation = angle_byte << 8;
    if ((s16)(u16)obj->hitTime != 0)
    {
        if (obj->base.anim != 4)
        {
            obj->base.anim = 4;
            obj_load_record(obj->base.sprite, anim + 1, 0, NULL, 0);
        }
        // blink: hidden while bit 1 of the hitTime is set
        if ((obj->hitTime >> 1) & 1)
        {
            obj_release_sprites(&obj->base);
        }
        else
        {
            obj_update_sprites(&obj->base);
        }
        left = (u16)obj->hitTime - 1;
        obj->hitTime = left;
        if ((left << 16) <= 0)
        {
            obj->hitTime = 0;
            obj_update_sprites(&obj->base);
        }
    }
    else if (mode != obj->base.prevAnim)
    {
        obj_load_record(obj->base.sprite, anim, 0, NULL, 0);
        obj->base.anim = mode;
        if (mode == 0)
        {
            u8 attr = obj->base.sprite->flags.byte;

            obj->base.sprite->flags.byte = attr | 0x10;
        }
    }
}

extern const u8 gHeapTagGridObjA[];
extern const u8 gHeapTagGridObjB[];
extern const u8 gHeapTagGridObjC[];
extern const u8 gHeapTagGridObjDe[];

/* Sets up an object group at (x, y, z) facing +X: its ends are zeroed, objA..objC are the three
 * sprites (objA and objB are the ends, objC the middle), and objD and objE are the two followers,
 * each released until obj_place_pair shows it. */
struct PlayerPair *create_obj_group_main(struct PlayerPair *group, struct MiniObjList *objList, s32 x, s32 y,
                                         s32 z)
{
    const u8 *followerTag = gHeapTagGridObjDe;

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
    {
        group->turnSpeed = 0x10;
        group->parts[0] = grid_ebc8_init(heap_alloc2(0x80, 0, gHeapTagGridObjA, 0), 0, -18, 0);
        list_insert(objList, &group->parts[0]->base);
        group->parts[1] = grid_ebc8_init(heap_alloc2(0x80, 0, gHeapTagGridObjB, 0), 1, 18, 1);
        list_insert(objList, &group->parts[1]->base);
        group->middle = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagGridObjC, 0), 2);
        list_insert(objList, group->middle);
        obj_create_sprite_10(group->middle, 4, 0x5006, 0, 0, 2);
        group->middle->sprite->flags.bits.hold = 1;
    }
    obj_create_sprite_10(&group->parts[0]->base, 4, 0x5006, 0, 1, 2);
    group->parts[0]->base.sprite->flags.bits.hold = 1;
    do
    {
        group->loadedMarks[0] = obj_init_big(heap_alloc2(0x6C, 0, followerTag, 0), 7);
        list_insert(objList, group->loadedMarks[0]);
        obj_create_sprite_10(group->loadedMarks[0], 4, 0x5006, 0, 10, 2);
        obj_release_sprites(group->loadedMarks[0]);
        obj_create_sprite_10(&group->parts[1]->base, 4, 0x5006, 0, 3, 2);
        group->parts[1]->base.sprite->flags.bits.hold = 1;
        group->loadedMarks[1] = obj_init_big(heap_alloc2(0x6C, 0, followerTag, 0), 7);
        list_insert(objList, group->loadedMarks[1]);
        obj_create_sprite_10(group->loadedMarks[1], 4, 0x5006, 0, 10, 2);
        obj_release_sprites(group->loadedMarks[1]);
    } while (0);
    obj_place_pair(group, 0);
    return group;
}

/* Lays out a five-object group around its center: places the two ends (objA, objB) with
 * obj_place_child, moves each follower (objD, objE) to its end and shows it only while the
 * end's flag bit 0 is set, turns the middle object (objC) to the group's angle, and stores
 * the two end points at center -/+ 18 * (dirX, -dirZ). */
void obj_place_pair(struct PlayerPair *group, u32 mode)
{
    u32 visibleBit = 1;
    struct Triple *center = &group->pos;
    s32 side;
    s32 follower;
    s32 offX;
    s32 offZ;
    s32 centerX;
    s32 centerZ;

    for (side = 0; side < 2; side++)
    {
        /* computed apart from side so the compiler doesn't derive one address from the other */
        follower = (side & 1) + 3;
        obj_place_child(group->parts[side], mode, group->angle + 0x80, &group->pos, side * 2 + 1);
        triple_copy(&((struct MiniObj **)group->parts)[follower]->pos, &group->parts[side]->base.pos);
        if ((group->parts[side]->flags & visibleBit) != 0)
            obj_update_sprites(((struct MiniObj **)group->parts)[follower]);
        else
            obj_release_sprites(((struct MiniObj **)group->parts)[follower]);
    }
    triple_copy(&group->middle->pos, center);
    group->middle->sprite->rotation = group->angle << 8;
    offX = group->cosine * 18;
    centerX = group->pos.x;
    group->lineStart.x = centerX - offX;
    offZ = group->sine * 18;
    centerZ = group->pos.z;
    group->lineStart.z = centerZ + offZ;
    group->lineEnd.x = centerX + offX;
    group->lineEnd.z = centerZ - offZ;
}

extern const struct MiniObjClass gClassEbb8[];
extern const struct MiniObjClass gClassEba8[];
extern const u8 gObjScript08217b64[];
void obj_setup_slot(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 offset, SlotFlagArg flag);
extern const s16 gKeyStepTable[];
extern const u8 gHeapTagProjectile[];

extern const struct TaskClass gClassEb68[];
extern const u8 gHeapTagCounterB[];
extern const s16 gCounterSpriteRecordByLang[];

extern const u8 gHeapTagRingShotSub[];

/* Tests a flag bit of a part's flag halfword. */
static inline u32 part_has_flag(struct PairPart *p, u16 mask)
{
    return p->flags & mask;
}

/* Sets flag bits of a part's flag halfword. */
static inline void part_set_flag(struct PairPart *p, u16 mask)
{
    p->flags |= mask;
}

/* Plays sound `id` at the current volume. */
static inline void play_sound(u32 id)
{
    set_slot_value(id, -1);
}

/* Clears flag bits of a part's flag halfword. */
static inline void part_clear_flag(struct PairPart *p, u32 mask)
{
    p->flags &= ~mask;
}

/* One frame of the player-steered part pair: unless input is locked (unk50), the d-pad gives this
   frame's step (gKeyStepTable), A/B turn the pair (by 2, or by 4 on their own while a part's
   counter runs), and a new R or L press fires a projectile from the first or second part when it
   is active. Then the angle's sine/cosine go to both parts, the pair is moved and clamped to the
   region, the parts' scripts run and obj_place_pair lays them out (moved: anything changed). */
void grid_lines_obj_step_motion(struct PlayerPair *obj, void *region, struct MiniObjList *list)
{
    struct KeyRecord *keys = &gSys.keys[0];
    u32 moved;
    s32 stepY;
    u32 turn;
    s32 stepX;
    u32 dpad;
    struct Shot *proj;
    struct PairPart *partA;
    struct PairPart *partB;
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
            stepX = gKeyStepTable[dpad << 1];
            stepY = (gKeyStepTable + 1)[dpad << 1];
        }
        if (obj->parts[0]->hitTime + obj->parts[1]->hitTime > 0)
        {
            if (obj->parts[0]->hitTime != 0)
            {
                turn = 4;
            }
            if (obj->parts[1]->hitTime != 0)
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
        if ((keys->pressed & R_BUTTON) && part_has_flag(obj->parts[0], PART_LOADED))
        {
            proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->parts[0]->base.pos,
                                       &obj->pos, SHOT_FIRED);
            list_insert(list, &proj->base);
            obj_set_speed_from(proj, obj->parts[0]);
        }
        else
        {
            if ((keys->pressed & L_BUTTON) && part_has_flag(obj->parts[1], PART_LOADED))
            {
                proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0),
                                           &obj->parts[1]->base.pos, &obj->pos, SHOT_FIRED);
                list_insert(list, &proj->base);
                obj_set_speed_from(proj, obj->parts[1]);
            }
        }
    }
    obj->angle = (obj->angle + turn) & 0xFF;
    partA = obj->parts[0];
    partB = obj->parts[1];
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
    obj_clamp_pos(region, &obj->pos, &obj->step);
    obj_copy_mode_fields(&obj->parts[0]->base);
    obj_script_step(&obj->parts[0]->base);
    obj_copy_mode_fields(&obj->parts[1]->base);
    obj_script_step(&obj->parts[1]->base);
    obj_place_pair(obj, moved);
}

/* Sets up a shot (class Ebb8) at src aimed at dst, with 120 frames to live. A player shot
 * (fromPlayer != 0) uses sprite 7, flies at 9/8 of a unit per frame and starts one step ahead
 * of src; an enemy shot uses sprite 9 and flies at 13/16 of a unit. Returns obj. */
struct Shot *obj_init_projectile(struct Shot *obj, struct Triple *src, struct Triple *dst, u32 kind)
{
    s32 dx;
    s32 dy;
    u32 angle;
    s32 sinValue;
    s32 cosValue;

    obj_init_big(&obj->base, RING_OBJ_SHOT);
    obj->base.vtable = gClassEbb8;
    dx = (s32)((dst->x - src->x) << 8) >> 16;
    dy = ((dst->z - src->z) << 8) >> 16;
    angle = (arc_tan2(dx, dy) << 16) >> 24;
    obj->angle = angle;
    sinValue = gSineTable[angle] / 0x40;
    cosValue = gCosineTable[angle] / 0x40;
    obj->velocity.y = 0;
    obj->time = SHOT_LIFETIME;
    if (kind != SHOT_CATCHABLE)
    {
        obj_create_sprite_10(&obj->base, 4, 0x5006, 0, 7, 2);
        obj->state = SHOT_FIRED;
        obj->velocity.x = (cosValue * 9) >> 3;
        obj->velocity.z = (sinValue * 9) >> 3;
        obj_set_fields_18(&obj->base, src->x + obj->velocity.x, 0, src->z + obj->velocity.z);
    }
    else
    {
        obj_create_sprite_10(&obj->base, 4, 0x5006, 0, 9, 2);
        obj->state = SHOT_CATCHABLE;
        obj->velocity.x = (cosValue * 0xD0) >> 8;
        obj->velocity.z = (sinValue * 0xD0) >> 8;
    }
    return obj;
}

/* One frame of a shot: moves it, then by state. Enemy shots (SHOT_CATCHABLE) check the pair's two parts;
   player shots (SHOT_FIRED) bounce off the pair's line and turn into SHOT_REFLECT, which hits orbiters
   (SHOT_REFLECT_WIDE uses a wider hit radius). The shot then fades (SHOT_VANISH, SHOT_FADE) or stops on a
   hit (SHOT_HIT, SHOT_HIT_FADE), and is unlinked from the orbiter list when it is done. */
void obj_line_bounce_step(struct Shot *shot, struct PlayerPair *pair, struct MiniObjList *objs)
{
    struct Orbiter *orbiter;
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
    case SHOT_CATCHABLE:
        if (!obj_near_mark(shot, pair->parts[0]))
            obj_near_mark(shot, pair->parts[1]);
        if (--shot->time <= 0)
            shot->state = SHOT_VANISH;
        break;
    case SHOT_FIRED:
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
            set_slot_value(0x36, -1);
            shot->time = SHOT_LIFETIME;
            obj_load_record(shot->base.sprite, 8, 0, NULL, 0);
            obj_load_record(pair->middle->sprite, 0, 0, NULL, 0);
            pair->middle->sprite->flags.bits.mode = 1;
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
            shot->state = SHOT_REFLECT;
        }
        else if (dist <= 6)
        {
            if (!obj_check_contact(shot, pair->parts[0]))
                obj_check_contact(shot, pair->parts[1]);
        }
        if (--shot->time <= 0)
            shot->state = SHOT_VANISH;
        break;
    case SHOT_REFLECT:
        for (orbiter = (struct Orbiter *)objs->head; orbiter != NULL;
             orbiter = (struct Orbiter *)orbiter->base.next)
        {
            if (orbiter->base.kind == RING_OBJ_ORBITER)
            {
                dx = (shot->base.pos.x - orbiter->base.pos.x) >> 8;
                dy = (shot->base.pos.z - orbiter->base.pos.z) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 10 * 10)
                    {
                        orbiter->base.kind = RING_OBJ_ORBITER_AWAY;
                        orbiter->state = ORBITER_HIT;
                        shot->time = SHOT_LIFETIME;
                        shot->state = SHOT_HIT;
                        break;
                    }
                }
                else
                {
                    if (distSq < 18 * 18)
                    {
                        orbiter->base.kind = RING_OBJ_ORBITER_AWAY;
                        orbiter->state = ORBITER_HIT;
                        shot->time = SHOT_LIFETIME;
                        shot->state = SHOT_HIT;
                        break;
                    }
                }
            }
        }
        if (--shot->time <= 0)
            shot->state = SHOT_VANISH;
        break;
    case SHOT_REFLECT_WIDE:
        for (orbiter = (struct Orbiter *)objs->head; orbiter != NULL;
             orbiter = (struct Orbiter *)orbiter->base.next)
        {
            if (orbiter->base.kind == RING_OBJ_ORBITER)
            {
                dx = (shot->base.pos.x - orbiter->base.pos.x) >> 8;
                dy = (shot->base.pos.z - orbiter->base.pos.z) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 12 * 12)
                    {
                        orbiter->base.kind = RING_OBJ_ORBITER_AWAY;
                        orbiter->state = ORBITER_HIT;
                        shot->time = SHOT_LIFETIME;
                        shot->state = SHOT_HIT;
                        break;
                    }
                }
                else
                {
                    if (distSq < 24 * 24)
                    {
                        orbiter->base.kind = RING_OBJ_ORBITER_AWAY;
                        orbiter->state = ORBITER_HIT;
                        shot->time = SHOT_LIFETIME;
                        shot->state = SHOT_HIT;
                        break;
                    }
                }
            }
        }
        if (--shot->time <= 0)
            shot->state = SHOT_VANISH;
        break;
    case SHOT_VANISH:
        shot->time = 0;
        shot->state = SHOT_FADE;
    case SHOT_FADE:
        if (++shot->time > 9)
            goto destroy;
        shot->base.sprite->scaleX = shot->base.sprite->scaleY = smoothstep_lerp(0x100, 0x10, 10, shot->time);
        break;
    case SHOT_HIT:
        shot->velocity.z = 0;
        shot->velocity.x = 0;
        shot->time = 0;
        shot->state = SHOT_HIT_FADE;
    case SHOT_HIT_FADE:
        if (++shot->time > 19)
        {
        destroy:
            obj_list_unlink(objs, &shot->base);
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
u8 obj_check_contact(struct Shot *shot, struct PairPart *target)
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
            if (!part_has_flag(target, PART_LOADED))
            {
                if (!part_has_flag(target, PART_NO_HITS))
                {
                    set_slot_value(0x50, -1);
                    target->hitTime = 0x3C;
                    part_set_flag(target, PART_HIT);
                    shot->state = SHOT_HIT;
                }
            }
            else
            {
                part_clear_flag(target, PART_LOADED);
                play_sound(0x4C);
                shot->time = SHOT_LIFETIME;
                obj_load_record(shot->base.sprite, 0xB, 0, NULL, 0);
                distance = target->distance;
                shot->velocity.x = -distance * (target->cosine >> 3);
                shot->velocity.z = distance * (target->sine >> 3);
                shot->state = SHOT_REFLECT_WIDE;
            }
            return 1;
        }
    }
    return 0;
}

// Sets up an orbiter (class Eba8) circling (centerX, centerY) on an ellipse with radii radiusX,
// radiusY at the given angle: it starts at twice the radius and moves onto its orbit over
// moveTime + 60 frames, at double size, in the ORBITER_APPEAR state.
struct Orbiter *obj_init_bullet(struct Orbiter *obj, s32 centerX, s32 centerZ, s32 angle, u32 radiusX,
                                u32 radiusZ, s32 moveTime)
{
    u8 one = 1;
    s32 orbitX;
    s32 orbitY;
    s32 startX;
    s32 startY;
    struct Sprite *sprite;

    obj_init_big(&obj->base, RING_OBJ_ORBITER);
    obj->base.vtable = gClassEba8;
    obj_create_sprite_10(&obj->base, 4, 0x5006, 0, 5, 2);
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
    obj_set_fields_18(&obj->base, startX, 0, startY);
    orbitX = centerX + (gSineTable[angle & 0xFF] / 0x40) * radiusX;
    orbitY = (gCosineTable[angle & 0xFF] / 0x40) * radiusZ + centerZ;
    obj_setup_slot(&obj->base, orbitX, 0, orbitY, moveTime + 60, one);
    obj_set_table_44(&obj->base, gObjScript08217b64);
    obj->state = ORBITER_APPEAR;
    return obj;
}

// Per-frame update of an orbiter: runs its state machine (appear, orbit, charge and
// fire at shotTarget, get hit and knocked out, reappear, fade out when the hub ends)
// and turns its sprite to face the hub. Returns 1 while it is orbiting, 0 otherwise
// (also when it destroyed itself).
u8 obj_node_update(struct Orbiter *obj, struct PlayerPair *pair, u32 turn, struct MiniObjList *list)
{
    struct Shot *proj;
    struct Sprite *sprite;
    struct MiniObj *trail;
    u32 pairMode;
    s32 scale;
    u8 zeroFlag = 0;
    u8 oneFlag = 1;

    obj->angle = (turn + obj->baseAngle) & 0xFF;
    obj_copy_mode_fields(&obj->base);
    obj_script_step(&obj->base);
    switch (obj->state)
    {
    case ORBITER_APPEAR:
        if (obj_is_done(&obj->base))
        {
            set_slot_value(0x120, -1);
            obj->base.kind = RING_OBJ_ORBITER;
            obj->state = ORBITER_ORBIT;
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
    case ORBITER_ORBIT:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            obj->state = ORBITER_FADE_OUT;
            obj->base.kind = RING_OBJ_ORBITER_AWAY;
        }
        else if (pairMode != PAIR_ENEMIES_STOP)
        {
            obj->idleTime++;
            child_states_obj_orbit_step(obj);
        }
        break;
    case ORBITER_CHARGE:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        if (pairMode != PAIR_ENEMIES_STOP)
            child_states_obj_orbit_step(obj);
        if (++obj->stateTimer > 29)
        {
            proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->base.pos,
                                       obj->shotTarget, obj->shotKind);
            list_insert(list, &proj->base);
            if (obj->hits > 1)
            {
                obj_set_fields_18(&proj->base, obj->base.pos.x + (proj->velocity.x << 3), 0,
                                  obj->base.pos.z + (proj->velocity.z << 3));
                obj_load_record(obj->base.sprite, 0x11, 0, NULL, 0);
            }
            else
            {
                obj_set_fields_18(&proj->base, obj->base.pos.x + (proj->velocity.x << 4), 0,
                                  obj->base.pos.z + (proj->velocity.z << 4));
                obj_load_record(obj->base.sprite, 5, 0, NULL, 0);
            }
            obj->base.sprite->flags.bits.mode = 1;
            obj->state = ORBITER_FIRED;
        }
        break;
    case ORBITER_FIRED:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        if (pairMode != PAIR_ENEMIES_STOP)
            child_states_obj_orbit_step(obj);
        if (obj->base.sprite->flags.byte & 0x10)
        {
            obj->idleTime = rand_scaled(0, 0x80);
            if (obj->hits > 1)
                obj_load_record(obj->base.sprite, 0x11, 0, NULL, 0);
            else
                obj_load_record(obj->base.sprite, 5, 0, NULL, 0);
            obj->base.sprite->flags.bits.hold = 1;
            obj->state = ORBITER_ORBIT;
        }
        break;
    case ORBITER_HIT:
        set_slot_value(0x40, -1);
        pair->turnSpeed = -pair->turnSpeed;
        pair->score++;
        pair->catchable++;
        if (obj->hits > 1)
            obj_load_record(obj->base.sprite, 0x12, 0, NULL, 0);
        else
            obj_load_record(obj->base.sprite, 6, 0, NULL, 0);
        // Fly out to twice the orbit's radius over 60 frames.
        obj_setup_slot(
            &obj->base, obj->center.x + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
            obj->center.z + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusZ) << 1), 60, zeroFlag);
        obj->state = ORBITER_KNOCKED;
        obj->hits++;
        /* fall through */
    case ORBITER_KNOCKED:
        if (++obj->hitTimer > 59)
        {
            obj->stateTimer = 0;
            obj_release_sprites(&obj->base);
            obj->state = ORBITER_GONE;
        }
        else if ((obj->hitTimer & 7) == 1)
        {
            trail = heap_alloc2(0x6C, 1, gHeapTagRingShotSub, 0);
            list_insert(list, obj_init_sprite_offset(trail, &obj->base.pos,
                                                     (gSineTable[obj->angle & 0xFF] / 0x40) << 3,
                                                     (gCosineTable[obj->angle & 0xFF] / 0x40) << 3));
        }
        break;
    case ORBITER_FADE_OUT:
        if (++obj->hitTimer > 59)
        {
            obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        scale = smoothstep_lerp(0x100, 0x10, 60, obj->hitTimer);
        sprite = obj->base.sprite;
        sprite->scaleY = scale;
        sprite->scaleX = scale;
        break;
    case ORBITER_GONE:
        if (pair->mode == PAIR_ENDING)
        {
            obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        if (++obj->stateTimer > 119)
        {
            obj->hitTimer = 0;
            obj->stateTimer = 0;
            obj->state = ORBITER_REAPPEAR;
        }
        break;
    case ORBITER_REAPPEAR:
        if (pair->mode == PAIR_ENDING)
        {
            obj_list_unlink(list, &obj->base);
            if (obj != NULL)
                MINI_OBJ_DELETE(&obj->base);
            return 0;
        }
        obj->idleTime = rand_scaled(0, 0x80);
        obj_update_sprites(&obj->base);
        if (obj->hits > 1)
            obj_load_record(obj->base.sprite, 0x11, 0, NULL, 0);
        else
            obj_load_record(obj->base.sprite, 5, 0, NULL, 0);
        obj->base.sprite->flags.bits.hold = 1;
        // Start at twice the orbit's radius and move back onto it over 60 frames.
        obj_set_fields_18(&obj->base,
                          obj->center.x + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
                          obj->center.z + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusZ) << 1));
        obj_setup_slot(&obj->base, obj->center.x + (gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX, 0,
                       obj->center.z + (gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusZ, 60, oneFlag);
        obj->state = ORBITER_APPEAR;
        break;
    }
    obj->base.sprite->rotation =
        arc_tan2(((pair->pos.z - obj->base.pos.z) << 8) >> 16, ((pair->pos.x - obj->base.pos.x) << 8) >> 16);
    if (obj->state == ORBITER_ORBIT)
        return 1;
    return 0;
}

/* Creates the time bar: its icon (animation 0xE) at y 0xA0 and the current language's label at
   x 0xE0, y 0xA0 (positions in 8.8 fixed point), with 0x1C20 frames to fill, and places them. */
struct TimeBar *obj_init_counter(struct TimeBar *bar)
{
    bar->icon = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagProjectile, 0), 0);
    obj_create_sprite_10(bar->icon, 4, 0x5006, 0, 0xE, 2);
    bar->icon->pos.y = 0xA0 << 8;
    bar->label = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagCounterB, 0), 0);
    obj_create_sprite_10(bar->label, 4, 0x5006, 0, gCounterSpriteRecordByLang[gSys.lang], 2);
    bar->label->pos.x = 0xE0 << 8;
    bar->label->pos.y = 0xA0 << 8;
    bar->boostFrames = 0;
    bar->elapsed = 0;
    bar->limit = 0x1C20; /* 2 minutes at 60 frames a second */
    obj_counter_step(bar);
    return bar;
}

/* One frame of the time bar (see obj_init_counter): until it is full, time runs on by 4 frames
   while boostFrames last (the icon on its fast animation 0x14), else by 1 (animation 0xE), and the
   icon moves from x 0x10 to 0xE0 with it. Then the icon and the label are placed. */
void obj_counter_step(struct TimeBar *bar)
{
    s32 boost;
    s32 elapsed;
    u16 *animMode;
    u16 mode;

    obj_copy_mode_fields(bar->icon);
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
        bar->icon->pos.x = lerp_step_08164EE0(0x1000, 0xE000, bar->limit, bar->elapsed);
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
            obj_load_record(bar->icon->sprite, 0xE, 0, NULL, mode);
            break;
        case 1:
            obj_load_record(bar->icon->sprite, 0x14, 0, NULL, 0);
            break;
        }
    }
    update_obj_sprite_pos(bar->icon, 0, 0);
    bar->icon->sprite->depth = 0;
    update_obj_sprite_pos(bar->label, 0, 0);
    bar->label->sprite->depth = 4;
}

void obj_clamp_pos(void *unused, struct Triple *pos, struct Triple *vel)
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
                            vel->x = gKeyStepTable[20];
                            vel->z = gKeyStepTable[21];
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
                        vel->x = gKeyStepTable[12];
                        vel->z = gKeyStepTable[13];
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
                            vel->x = gKeyStepTable[18];
                            vel->z = gKeyStepTable[19];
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
                        vel->x = gKeyStepTable[10];
                        vel->z = gKeyStepTable[11];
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
                            vel->x = gKeyStepTable[10];
                            vel->z = gKeyStepTable[11];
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
                        vel->x = gKeyStepTable[12];
                        vel->z = gKeyStepTable[13];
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
                            vel->x = gKeyStepTable[18];
                            vel->z = gKeyStepTable[19];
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
                        vel->x = gKeyStepTable[20];
                        vel->z = gKeyStepTable[21];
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

extern const u8 gAnimTaskTag[];
extern const u8 gHeapTagScreenEmpty[];
extern const u8 gHeapTagScreenObj[];
extern const u8 gHeapTagScreenTask[];
extern const struct TaskClass gClassEb80[];
extern const u8 gHeapTagScreenGroup5005[];
extern const u8 gHeapTagScreenSlot[];
extern const u8 gHeapTagScreenCounter[];
extern const u8 gHeapTagScreenGroup500b[];
extern const u8 gHeapTagScreenGroupMain[];
extern const u8 gTerrainTilesRocksRipples08216e6f[];
extern const u8 gGridScreenMap7000[];
extern const u8 gGridScreenMap7800[];
extern const u8 gUnidentifiedGlyphStrip08217acd[];
extern const u8 gUnidentifiedGlyphStrip08217a77[];
extern void *gHBlankScrollRows;

struct RingGame *obj_init_screen(struct RingGame *screen, u8 prio, const void *tag)
{
    u32 slots;
    struct RingDrawTask *task;
    vu16 *reg;
    struct Sys *sys;
    u16 winPrio;
    s32 i;

    task_insert(&screen->task, prio, tag);
    screen->task.vtable = gClassEb68;
    timer_init_default(&screen->wait);
    timer_set(&screen->wait, 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 0, 0x20);
    screen->stage = RING_GAME_START;
    screen->step = 0;
    screen->stepTime = 0;
    screen->record = 0;
    screen->flags = 0;
    screen->wavePhase = 0;
    screen->turn = 0;
    screen->bestScore = 20;
    tween_groups_set_flag_bit(0x1EB, 0);
    write_var(0x1CDB, 0);
    screen->record = read_var(0x1CE1);
    if (screen->record < 20)
        screen->record = 20;
    if (!get_flag_bit(0x1EE))
    {
        tween_groups_set_flag_bit(0x1EE, 1);
        screen->flags |= RING_GAME_OFFER_TUTORIAL | RING_GAME_FIRST_TIME;
    }
    if (get_flag_bit(0x1EF))
        screen->flags |= RING_GAME_RECORD_SET;
    lookup_or_alloc_13b4(4, 0x5006, -1, 1);
    lookup_or_alloc_14b8(4, 0x5006, -1, 1);
    find_or_alloc_obj_slots(4, 0x5006, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(3, 0x415A, -1, 1);
    lookup_or_alloc_14b8(3, 0x415A, -1, 1);
    find_or_alloc_obj_slots(3, 0x40CF, 0, 0, 0, &slots, -1);
    screen->objs = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagScreenEmpty, 0));
    {
        struct DialogWindow *window =
            window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagScreenObj, 0), 1, 2, 0x17, 0xD);
        screen->window = window;
        winPrio = 0x6F;
        window->soundId = winPrio;
    }
    task = heap_alloc2(0x24, 0, gHeapTagScreenTask, 0);
    task_insert(&task->task, 8, gHeapTagScreenTask);
    task->task.vtable = gClassEb80;
    task->unk20 = 0;
    task->unk1C = 0;
    screen->drawTask = task;
    task->task.parent = &screen->task;
    screen->banner = create_obj_group_5005(heap_alloc2(0x10, 0, gHeapTagScreenGroup5005, 0));
    screen->region = heap_alloc2(4, 0, gHeapTagScreenSlot, 0);
    screen->timeBar = obj_init_counter(heap_alloc2(0x14, 0, gHeapTagScreenCounter, 0));
    screen->scoreLabel = create_obj_group_500b(heap_alloc2(0x10, 0, gHeapTagScreenGroup500b, 0));
    vram_load_packed(gTerrainTilesRocksRipples08216e6f, (void *)0x06000000);
    vram_load_packed(gGridScreenMap7000, (void *)0x06007000);
    vram_load_packed(gGridScreenMap7800, (void *)0x06007800);
    if (gSys.gbPlayer == 1)
        vram_load_packed(gUnidentifiedGlyphStrip08217acd, gBgPaletteShadow);
    else
        vram_load_packed(gUnidentifiedGlyphStrip08217a77, gBgPaletteShadow);
    reg = &gBg2CntShadow;
    *reg = 0x2E02;
    reg++;
    *reg = 0x2F03;
    reg -= 7;
    *reg = 0x1E40;
    screen->pair = create_obj_group_main(heap_alloc2(0x60, 0, gHeapTagScreenGroupMain, 0), screen->objs,
                                         0x8000, 0, 0x8000);
    screen->view = obj_clear(heap_alloc2(0x30, 0, gHeapTagScreenGroup500b, 0), 4);
    obj_update_children(screen);
    for (i = 0; i < 0x100; i++)
    {
        s32 value;
        s32 sinValue;

        value = gSineTable[(i * 8) & 0xFF];
        if (value < 0)
            value += 0x3F;
        sinValue = value >> 6;
        value = gCosineTable[(i * 8) & 0xFF];
        if (value < 0)
            value += 0x3F;
        value >>= 6;
        screen->scroll[i][0] = (value >> 6) + 8;
        screen->scroll[i][1] = (sinValue >> 7) + 0x30;
    }
    gHBlankScrollRows = screen->scroll;
    set_irq_callback(2, start_hblank_scroll_dma);
    reg = (vu16 *)gBgPaletteShadow;
    *reg = 0;
    sys = &gSys;
    sys->bgPalDirty = 0xFFFF;
    return screen;
}

/* Destructor of the screen task (obj_init_screen): stops the HBlank scroll DMA, destroys or frees
 * everything the screen made (tween, controls, groups, counter, region, child task, window, list),
 * then its timer, and removes the task (freeing it when freeMem says so). */
void obj_destroy_all(struct RingGame *screen, u32 freeMem)
{
    struct TimeBar *timeBar;
    struct MiniObjList *objs;
    struct RingDrawTask *drawTask;

    screen->task.vtable = gClassEb68;
    set_irq_callback(2, NULL);
    REG_DMA0CNT_H = 0;
    if (screen->view != NULL)
    {
        free_if_bit0(screen->view, 3);
    }
    if (screen->pair != NULL)
    {
        heap_free_b(screen->pair);
    }
    if (screen->scoreLabel != NULL)
    {
        obj_run_children_free(screen->scoreLabel, 3);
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
        heap_free_b(timeBar);
    }
    if (screen->region != NULL)
    {
        heap_free_b(screen->region);
    }
    if (screen->banner != NULL)
    {
        obj_run_children3_free(screen->banner, 3);
    }
    drawTask = screen->drawTask;
    if (drawTask != NULL)
    {
        task_delete(&drawTask->task);
    }
    if (screen->window != NULL)
    {
        window_destroy(screen->window, 3);
    }
    objs = screen->objs;
    if (objs != NULL)
    {
        MINI_OBJ_DELETE(objs);
    }
    obj_run_callbacks();
    set_flags_2_3(screen->task.parent);
    free_if_bit0_b(&screen->wait, 2);
    task_remove(&screen->task, freeMem);
}

/* Runs the screen's state machine for a frame: 0 reloads every palette and starts fading in,
 * 1 lets the player steer until the fade-in timer runs out, 2-5 are the screen's stages, 6 waits
 * for the fade-out timer, and 7 ends the screen: clears palettes, the fade and the blend shadow
 * registers, stores the result in var 0x1CE1 and destroys the task. */
void child_states_obj_run_state(struct RingGame *screen)
{
    rand_scaled(0, 2);
    switch (screen->stage)
    {
    case RING_GAME_START:
    {
        struct Sys *sys = &gSys;
        sys->palMask = -1; /* reload every palette */
    }
        set_slot_target(0, 3, -1);
        screen->stage = RING_GAME_FADE_IN;
    case RING_GAME_FADE_IN:
        if (timer_tick(&screen->wait))
        {
            screen->stage = RING_GAME_MENU;
        }
        else
        {
            grid_lines_obj_step_motion(screen->pair, screen->region, screen->objs);
        }
        break;
    case RING_GAME_MENU:
        child_states_obj_run_stage(screen);
        break;
    case RING_GAME_TUTORIAL:
        obj_run_phases(screen);
        break;
    case RING_GAME_PLAY:
        obj_run_substates(screen);
        break;
    case RING_GAME_PAUSED:
        child_states_obj_state4_if_flag8(screen);
        break;
    case RING_GAME_FADE_OUT:
        if (timer_tick(&screen->wait))
        {
            screen->stage = RING_GAME_EXIT;
        }
        break;
    case RING_GAME_EXIT:
        palette_fill(0);
        slot_reset(0);
        write_var(0x1CE1, screen->record);
        {
            vu16 *blend = &gBldCntShadow; /* shadow of REG_BLDCNT */
            *blend = 0;
            blend += 2; /* shadow of REG_BLDY */
            *blend = 0;
        }
        if (screen != NULL)
        {
            task_delete(&screen->task);
        }
        return;
    }
    obj_copy_pos_to_shadow(screen->view);
    obj_update_children(screen);
}

extern const struct MiniObjClass gClassEb98[];

// Inlined copy of obj_flags6c_any_bit's test: the bits of mask set in field 0x6C.
static inline u32 obj_flags6c_test(struct PairPart *part, u32 mask)
{
    return part->flags & mask;
}

/* Makes an orbiter fire a shot at target: it charges first. */
static inline void obj_start_record(struct Orbiter *obj, struct Triple *target, u16 shotKind)
{
    obj->shotTarget = target;
    obj->shotKind = shotKind;
    obj->stateTimer = 0;
    obj->state = ORBITER_CHARGE;
    if (obj->hits > 1)
        obj_load_record(obj->base.sprite, 0x13, 0, NULL, 0);
    else
        obj_load_record(obj->base.sprite, 0x10, 0, NULL, 0);
}

/* One step of the screen's stage script, next to obj_run_phases: phase is the step of the script
   (0 waits 60 frames, then shows a line picked by the screen's flags; 1 waits for the window to clear;
   2 waits for the player's answer and picks the next step; 3 and 4 finish a step and wait),
   and state is the stage to move to next. Then the shots and the object list step. */
void child_states_obj_run_stage(struct RingGame *s)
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
        if (*flags & RING_GAME_FIRST_TIME)
        {
            win_draw_text(s->window, LANG_TEXT(0x11C6F8), pos[0], pos[1], flag);
            s->step = 1;
            break;
        }
        if (*flags & RING_GAME_RECORD_SET)
        {
            win_draw_text(s->window, LANG_TEXT(0x11C978), pos[0], pos[1], flag);
        }
        else
        {
            win_draw_text(s->window, LANG_TEXT(0x11C964), pos[0], pos[1], flag);
            if (*flags & RING_GAME_OFFER_TUTORIAL)
            {
                *flags &= ~RING_GAME_OFFER_TUTORIAL;
                s->window->startChoice = 2;
                s->window->choice = 2;
            }
        }
        s->step = 2;
        break;
    case 1:
        if (obj_flush_anim(s->window) != 0)
            break;
        s->flags &= ~RING_GAME_FIRST_TIME;
        s->step = 0;
        break;
    case 2:
        result = obj_flush_anim(s->window);
        switch (result)
        {
        case 1:
            obj_release_and_flush(s->window, 0);
            s->step = 3;
            break;
        case 2:
        case DIALOG_CANCEL:
            obj_release_and_flush(s->window, 0);
            win_draw_text(s->window, LANG_TEXT(0x11C7E8), pos[0], pos[1], flag);
            s->step = 4;
            break;
        case 3:
            obj_release_and_flush(s->window, 0);
            win_draw_text(s->window, LANG_TEXT(0x11C734), pos[0], pos[1], flag);
            s->pair->mode = PAIR_ENEMIES_STOP;
            s->step = 3;
            break;
        }
        break;
    case 3:
        result = obj_flush_anim(s->window);
        if (result != 0)
            break;
        obj_release_and_flush(s->window, 0);
        if (s->pair->mode == PAIR_ENEMIES_STOP)
        {
            s->stage = RING_GAME_TUTORIAL;
            s->stepTime = 0;
        }
        else
        {
            s->stage = RING_GAME_PLAY;
        }
        s->step = 0;
        break;
    case 4:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        timer_set(&s->wait, 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 1, 0x20);
        s->stage = RING_GAME_FADE_OUT;
        break;
    }
    grid_lines_obj_step_motion(s->pair, s->region, s->objs);
    update_obj_list();
}

extern const u8 gHeapTagRingItem[];

/* One frame of the screen's phase script: fills the ring with shots, then steps through the
   messages and the orbiter record targets (phase 0-15), and runs the shots, orbiters and
   children on the list unless the script holds them still (flags bit 2). */
void obj_run_phases(struct RingGame *s)
{
    s32 x;
    s32 y;
    u32 textFlag;
    struct MiniObjList *list;
    struct Orbiter **slot;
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
        if (obj_list_count_value(s->objs, RING_OBJ_ORBITER) == RING_ORBITERS)
        {
            if (++s->stepTime <= 0x46)
                break;
            s->stepTime = 0;
            win_draw_text(s->window, LANG_TEXT(0x11C748), x, y, textFlag);
            s->step = 1;
        }
        else
        {
            list = s->objs;
            ofs = s->stepTime * 4;
            slot = s->orbiters;
            slot = (struct Orbiter **)((u8 *)slot + ofs);
            *slot =
                obj_init_bullet(heap_alloc2(0x9C, 0, gHeapTagRingItem, 0), 0x8000, 0x8000,
                                (s->stepTime << 8) / RING_ORBITERS, 0x5A, 0x50, RING_ORBITERS - s->stepTime);
            list_insert(list, &(*slot)->base);
            s->stepTime = s->stepTime + 1;
        }
        break;
    case 1:
        if (obj_flush_anim(s->window) != 0)
            break;
        s->stepTime = 0;
        obj_release_and_flush(s->window, 0);
        obj_start_record(s->orbiters[5], &s->pair->pos, 1);
        s->step = 2;
        break;
    case 2:
        if (++s->stepTime <= 0x3C)
            break;
        s->flags |= RING_GAME_HOLD;
        win_draw_text(s->window, LANG_TEXT(0x11C75C), x, y, textFlag);
        s->step = 3;
        break;
    case 3:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~RING_GAME_HOLD;
        s->step = 4;
        break;
    case 4:
        if (++s->stepTime <= 0x78)
            break;
        s->flags |= RING_GAME_HOLD;
        win_draw_text(s->window, LANG_TEXT(0x11C770), x, y, textFlag);
        s->step = 5;
        break;
    case 5:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~RING_GAME_HOLD;
        s->step = 6;
        break;
    case 6:
        if (obj_list_count_value(s->objs, RING_OBJ_ORBITER) > 10)
            break;
        s->stepTime = 0;
        s->step = 7;
        break;
    case 7:
        if (++s->stepTime <= 0x3C)
            break;
        s->stepTime = 0;
        obj_start_record(s->orbiters[4], &s->pair->parts[0]->base.pos, 0);
        s->step = 8;
        break;
    case 8:
        if (++s->stepTime <= 0x3C)
            break;
        s->flags |= RING_GAME_HOLD;
        win_draw_text(s->window, LANG_TEXT(0x11C784), x, y, textFlag);
        s->step = 9;
        break;
    case 9:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~RING_GAME_HOLD;
        s->step = 10;
        s->stepTime = 0;
        break;
    case 10:
        if (!obj_flags6c_test(s->pair->parts[0], PART_LOADED))
            break;
        if (++s->stepTime < 0x3C)
            break;
        win_draw_text(s->window, LANG_TEXT(0x11C798), x, y, textFlag);
        s->step = 11;
        break;
    case 11:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        obj_start_record(s->orbiters[1], &s->pair->parts[0]->base.pos, 1);
        s->step = 12;
        break;
    case 12:
        if (obj_list_count_value(s->objs, RING_OBJ_ORBITER) > 10)
            break;
        s->stepTime = 0;
        s->step = 13;
        break;
    case 13:
        if (++s->stepTime <= 0x3C)
            break;
        s->stepTime = 0;
        obj_release_and_flush(s->window, 0);
        win_draw_text(s->window, LANG_TEXT(0x11C7AC), x, y, textFlag);
        s->step = 14;
        break;
    case 14:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        win_draw_text(s->window, LANG_TEXT(0x11C7C0), x, y, textFlag);
        s->pair->mode = PAIR_ENDING;
        s->step = 15;
        break;
    case 15:
        if (obj_flush_anim(s->window) != 0)
            break;
        if (obj_list_count_value(s->objs, RING_OBJ_ORBITER_AWAY) != 0)
            break;
        s->pair->score = 0;
        obj_release_and_flush(s->window, 0);
        s->step = 0;
        s->stage = RING_GAME_MENU;
        break;
    }
    if (!(s->flags & RING_GAME_HOLD))
    {
        node = s->objs->head;
        while (node != NULL)
        {
            next = node->next;
            switch ((s32)node->kind)
            {
            case RING_OBJ_ORBITER:
            case RING_OBJ_ORBITER_AWAY:
                obj_node_update((struct Orbiter *)node, s->pair, 0, s->objs);
                break;
            case RING_OBJ_SHOT:
                obj_line_bounce_step((struct Shot *)node, s->pair, s->objs);
                break;
            case RING_OBJ_TRAIL:
            {
                struct MiniObjList *objs = s->objs;

                if (node->sprite->flags.bits.hold)
                {
                    obj_list_unlink(objs, node);
                    MINI_OBJ_DELETE(node);
                }
                break;
            }
            }
            node = next;
        }
    }
    grid_lines_obj_step_motion(s->pair, s->region, s->objs);
    update_obj_list();
}

void obj_run_substates(struct RingGame *obj)
{
    s32 count;
    s32 bestKey;
    struct Orbiter *best;
    struct MiniObj *node;
    struct MiniObj *next;
    struct PlayerPair *pair;
    struct MiniObjList *list;
    u32 done;
    u16 low;

    switch (obj->step)
    {
    case 0:
        obj->turn = 0;
        obj->stepTime = 0;
        obj->pair->mode = PAIR_NO_INPUT;
        obj_init_children_classes(obj->scoreLabel, 1);
        obj->step = 1;
    case 1:
        obj_load_scaled_anims(obj->scoreLabel, obj->record);
        if (!obj_children_done(obj->scoreLabel))
            break;
        timer_set(&obj->wait, 0x1E);
        obj->step = 2;
        break;
    case 2:
        if (!timer_tick(&obj->wait))
            break;
        obj_init_children_sprites(obj->scoreLabel);
        obj->step = 3;
        break;
    case 3:
        if (!obj_children_done(obj->scoreLabel))
            break;
        obj_set_flag490_8(obj);
        obj_load_scaled_anims(obj->scoreLabel, 0);
        obj_init_children_classes(obj->scoreLabel, 0);
        obj->step = 4;
        break;
    case 4:
        if (obj_list_count_value(obj->objs, RING_OBJ_ORBITER) == RING_ORBITERS)
        {
            obj->pair->mode = PAIR_PLAY;
            if (++obj->stepTime <= 0x28)
                break;
            obj->stepTime = 0;
            obj_init_pair(obj->banner, 0);
            obj->step = 5;
        }
        else
        {
            list = obj->objs;
            list_insert(list, &obj_init_bullet(heap_alloc2(0x9C, 0, gHeapTagRingItem, 0), 0x8000, 0x8000,
                                               (obj->stepTime << 8) / RING_ORBITERS, 0x5A, 0x50,
                                               RING_ORBITERS - obj->stepTime)
                                   ->base);
            obj->stepTime = obj->stepTime + 1;
        }
        break;
    case 5:
        obj->turn = (obj->turn + obj->pair->turnSpeed) & 0xFFFF;
        {
            s32 cur = obj->timeBar->elapsed;
            s32 max = obj->timeBar->limit;

            done = 0;
            if (cur >= max)
                done = 1;
        }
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
                tween_groups_set_flag_bit(0x1EB, 1);
            }
            if (obj->pair->score > obj->record)
            {
                obj_set_child_table(obj->scoreLabel);
                obj->record = obj->pair->score;
                if (!get_flag_bit(0x1EF))
                {
                    tween_groups_set_flag_bit(0x1EF, 1);
                    win_draw_text(obj->window, LANG_TEXT(0x11C7FC), obj->timeBar->icon->sprite->x + 8,
                                  obj->timeBar->icon->sprite->y - 0x10, 0);
                    obj->step = 11;
                }
                else
                {
                    win_draw_text(obj->window, LANG_TEXT(0x11C810), obj->timeBar->icon->sprite->x + 8,
                                  obj->timeBar->icon->sprite->y - 0x10, 0);
                    obj->step = 7;
                }
            }
            else
            {
                win_draw_text(obj->window, LANG_TEXT(0x11C1BC), obj->timeBar->icon->sprite->x + 8,
                              obj->timeBar->icon->sprite->y - 0x10, 0);
                obj->step = 7;
            }
        }
        pair = obj->pair;
        pair->turnSpeed = 0x10;
        pair->catchable = 0;
        {
            u16 *f = &pair->parts[0]->flags;
            s32 m = ~9;

            *f &= m;
            pair->parts[1]->flags &= m;
        }
        break;
    case 7:
        if (obj_flush_anim(obj->window) == 0 && obj_children_done(obj->scoreLabel))
        {
            win_draw_text(obj->window, LANG_TEXT(0x11C98C), obj->timeBar->icon->sprite->x + 8,
                          obj->timeBar->icon->sprite->y - 0x10, 0);
            obj->step = 8;
        }
        pair = obj->pair;
        pair->turnSpeed = 0x10;
        pair->catchable = 0;
        {
            u16 *f = &pair->parts[0]->flags;
            s32 m = ~9;

            *f &= m;
            pair->parts[1]->flags &= m;
        }
        break;
    case 8:
        switch (obj_flush_anim(obj->window))
        {
        case 1:
            obj_release_and_flush(obj->window, 0);
            obj_init_children_sprites(obj->scoreLabel);
            obj->step = 9;
            break;
        case 2:
        case DIALOG_CANCEL:
            obj_release_and_flush(obj->window, 0);
            obj_init_children_sprites(obj->scoreLabel);
            obj->step = 10;
            break;
        }
        break;
    case 9:
        if (!obj_children_done(obj->scoreLabel))
            break;
        obj_clear_flag490_8(obj);
        obj->step = 0;
        obj->timeBar->elapsed = 0;
        obj->timeBar->boostFrames = 0;
        obj->pair->score = 0;
        obj->pair->catchable = 0;
        break;
    case 10:
        if (!obj_children_done(obj->scoreLabel))
            break;
        win_draw_text(obj->window, LANG_TEXT(0x11C7E8), obj->timeBar->icon->sprite->x + 8,
                      obj->timeBar->icon->sprite->y - 0x10, 0);
        obj_clear_flag490_8(obj);
        obj->step = 11;
        break;
    case 11:
        if (obj_flush_anim(obj->window) != 0)
            break;
        obj_release_and_flush(obj->window, 0);
        timer_set(&obj->wait, 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 1, 0x20);
        obj->stage = RING_GAME_FADE_OUT;
        break;
    }

    count = 0;
    bestKey = 0;
    best = NULL;
    node = obj->objs->head;
    while (node != NULL)
    {
        next = node->next;
        switch ((s32)node->kind)
        {
        case RING_OBJ_ORBITER:
        case RING_OBJ_ORBITER_AWAY:
            if (obj_node_update((struct Orbiter *)node, obj->pair, obj->turn >> 8, obj->objs))
            {
                if (bestKey < ((struct Orbiter *)node)->idleTime)
                {
                    best = (struct Orbiter *)node;
                    bestKey = ((struct Orbiter *)node)->idleTime;
                }
            }
            else if (((struct Orbiter *)node)->state == ORBITER_CHARGE)
            {
                count++;
            }
            break;
        case RING_OBJ_SHOT:
            obj_line_bounce_step((struct Shot *)node, obj->pair, obj->objs);
            count++;
            break;
        case RING_OBJ_TRAIL:
        {
            struct MiniObjList *objs = obj->objs;

            if (node->sprite->flags.bits.hold)
            {
                obj_list_unlink(objs, node);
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
            obj_start_record(best, &obj->pair->parts[0]->base.pos, low);
        else
            obj_start_record(best, &obj->pair->parts[1]->base.pos, low);
    }

    grid_lines_obj_step_motion(obj->pair, obj->region, obj->objs);
    obj_wait_children_done(obj->banner);
    obj_refresh_children(obj->scoreLabel);
    if (obj->pair->mode == PAIR_PLAY)
    {
        if (part_has_flag(obj->pair->parts[0], PART_HIT))
        {
            part_clear_flag(obj->pair->parts[0], PART_HIT);
            obj->timeBar->boostFrames += 0x1E;
        }
        else if (part_has_flag(obj->pair->parts[1], PART_HIT))
        {
            part_clear_flag(obj->pair->parts[1], PART_HIT);
            obj->timeBar->boostFrames += 0x1E;
        }
        obj_counter_step(*(struct TimeBar *volatile *)&obj->timeBar);
    }
    else if (obj->pair->mode == PAIR_ENDING)
    {
        obj->timeBar->boostFrames = 0;
        obj_counter_step(obj->timeBar);
    }
    update_obj_list();
}

/* Per-frame scene update: the camera (obj+0x30) follows the tracked object (obj+0x20), halved and
 * clamped to 0..0x1000 / 0..0x6000; every child in the list (obj+0x1C) is drawn relative to the
 * camera with a depth (sprite+0xE) by its state; flag 8 at obj+0x490 reloads the scaled anims.
 * Last, the wave phase (obj+0x48C) advances and the BG3 HBlank scroll table that
 * start_hblank_scroll_dma reads (gHBlankScrollRows) starts at row 2..0x1F of obj+0x74, by its sine. */
void obj_update_children(struct RingGame *obj)
{
    struct PlayerPair *tracked;
    struct Scroller *camera;
    s32 x;
    s32 y;
    s32 clamped;
    struct MiniObj *child;
    u32 *phase;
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
    obj_set_pos(camera, x, y);
    child = obj->objs->head;
    waveRows = obj->scroll;
    while (child != NULL)
    {
        camera = obj->view;
        update_obj_sprite_pos(child, camera->pixelX, camera->pixelY);
        switch (child->kind)
        {
        case RING_OBJ_PART_A:
        case RING_OBJ_PART_B:
            child->sprite->depth = 0x40;
            break;
        case RING_OBJ_LOADED_MARK:
            child->sprite->depth = 0x20;
            break;
        case RING_OBJ_MIDDLE:
            child->sprite->depth = 0x80;
            break;
        case RING_OBJ_ORBITER:
        case RING_OBJ_ORBITER_AWAY:
            child->sprite->depth = 0x80;
            break;
        case RING_OBJ_SHOT:
        case RING_OBJ_TRAIL:
            child->sprite->depth = 0x10;
            break;
        }
        child = child->next;
    }
    if (obj->flags & RING_GAME_SHOW_SCORE)
        obj_load_scaled_anims(obj->scoreLabel, obj->pair->score);
    phase = &obj->wavePhase;
    *phase = (*phase + 1) & 0xFF;
    sineTab = gSineTable;
    idx = *phase & 0xFF;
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

/* Sorts the object list with the copied sort routine (gSpriteSortRoutine), then has the copied emit
 * routine (gSpriteEmitRoutine) write its sprites into the OAM buffer, and keeps its result in gSys.oamCur. */
void child_states_obj_list_pass_store(void)
{
    struct ObjListHead *objList;
    u16 *(**emitFn)(void *, u16 *);
    struct Sys *sys;
    void *listHead;

    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    objList = &gObjLists;
    emitFn = &gSpriteEmitRoutine;
    listHead = objList->buf3C;
    sys = &gSys;
    sys->oamCur = (*emitFn)(listHead, sys->oamCur);
}

/* Clears bit 3 (value 8) of the object's flag word at 0x490. */
void obj_clear_flag490_8(struct RingGame *obj)
{
    obj->flags &= ~RING_GAME_SHOW_SCORE;
}

/* Sets bit 3 (value 8) of the screen's flags word (0x490): the scaled anims get reloaded. */
void obj_set_flag490_8(struct RingGame *obj)
{
    obj->flags |= RING_GAME_SHOW_SCORE;
}

/* While the held-keys bit 3 (Start on the GBA) is down, sets this object's state word (obj + 0x474) to 4. */
void child_states_obj_state4_if_flag8(struct RingGame *obj)
{
    if (gSys.keys[0].pressed & START_BUTTON)
        obj->stage = RING_GAME_PLAY;
}

/* Frees obj when bit 0 of flags is set, as the destructors' free flag asks. */
void obj_helpers_c0f8(u8 *obj, u32 flags)
{
    if (flags & 1)
        heap_free_b(obj);
}

/* Empty callback: does nothing. */
void obj_callback_noop(void)
{
}

/* Adds delta to the 32-bit counter at obj+8. */
void obj_counter_add(struct TimeBar *bar, s32 frames)
{
    bar->boostFrames += frames;
}

/* Returns 1 once the count at obj+4 has reached the limit at obj+0, else 0. */
s32 obj_counter_reached(struct TimeBar *bar)
{
    if (bar->elapsed >= bar->limit)
        return 1;
    else
        return 0;
}

/* Resets the count at obj+4 and the running total at obj+8 to zero, starting a new count. */
void obj_counter_reset(struct TimeBar *bar)
{
    bar->elapsed = 0;
    bar->boostFrames = 0;
}

/* Destroys the object's two child objects (each through its vtable's destroy slot, mode 3), then
   frees obj itself when freeObj bit 0 is set. Called as the destructor of an TimeBar. */
void obj_children_destroy(struct TimeBar *bar, u32 freeObj)
{
    struct MiniObj *child;

    child = bar->label;
    if (child != NULL)
        MINI_OBJ_DELETE(child);
    child = bar->icon;
    if (child != NULL)
        MINI_OBJ_DELETE(child);
    if (freeObj & 1)
        heap_free_b(bar);
}

/* If obj's sprite holds (flags bit 4), takes obj out of the list and calls its vtable's
 * slot 8 handler with message 3. */
void obj_remove_if_child_flagged(struct MiniObj *obj, struct MiniObjList *list)
{
    struct Sprite *sprite;

    sprite = obj->sprite;
    if (sprite->flags.bits.hold)
    {
        obj_list_unlink(list, obj);
        if (obj != NULL)
            MINI_OBJ_DELETE(obj);
    }
}

/* Gives obj the gClassEb98 class (stored at offset 0xC) and destroys its sprites (flags as in
 * obj_destroy_sprites). */
void obj_destroy_eb98(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEb98;
    obj_destroy_sprites(obj, flags);
}

/* Sets up obj as a sprite-carrying object of kind 6 with class gClassEb98: it gets sprite 0x415A
 * from bank 3 (mode 1) and is placed at pos, moved back by offX in x and offZ in z. Returns obj. */
struct MiniObj *obj_init_sprite_offset(struct MiniObj *obj, struct Triple *pos, s32 offX, s32 offZ)
{
    struct Sprite *sprite;

    obj_init_big(obj, RING_OBJ_TRAIL);
    obj->vtable = gClassEb98;
    obj_create_sprite_10(obj, 3, 0x415A, 0, 0, 2);
    sprite = obj->sprite;
    sprite->flags.bits.mode = 1;
    obj_set_fields_18(obj, pos->x - offX, pos->y, pos->z - offZ);
    return obj;
}

/* Makes an orbiter fire a shot at target (obj_start_record). */
void obj_init_fields_8c_load(struct Orbiter *obj, struct Triple *target, u16 shotKind)
{
    obj_start_record(obj, target, shotKind);
}

/* Moves an orbiting object around its centre once its current motion is done: the
   angle at +0x7C (0-255) picks a point on the sine and cosine tables, scaled by the
   X and Y radii at +0x80 and +0x84 and added to the centre at +0x6C and +0x74. The
   object is then placed there with slot 0x16. */
void child_states_obj_orbit_step(struct Orbiter *obj)
{
    u8 zero = 0;
    s32 sinVal;
    s32 cosVal;
    s32 posX;
    s32 posZ;
    u32 angle;
    const s16 *sineTab;

    if (obj_is_done(&obj->base))
    {
        sineTab = gSineTable;
        angle = obj->angle & 0xFF;
        sinVal = sineTab[angle];
        if (sinVal < 0)
            sinVal += 0x3F;
        posX = obj->center.x + (sinVal >> 6) * obj->radiusX;
        cosVal = gCosineTable[angle];
        if (cosVal < 0)
            cosVal += 0x3F;
        posZ = obj->center.z + (cosVal >> 6) * obj->radiusZ;
        obj_setup_slot(&obj->base, posX, 0, posZ, 0x16, zero);
    }
}

/* Sets the object's class (its +0xC behaviour pointer) to gClassEba8, then destroys its sprites with
   obj_destroy_sprites; bit 0 of flags frees the object. */
void obj_destroy_eba8(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEba8;
    obj_destroy_sprites(obj, flags);
}

/* If other isn't marked yet and lies within about 0x8FFF (distance squared, scaled by 1/256) of obj,
   marks other (bit 0 of its flags at 0x6C), sets obj's state at 0x6C to 6 and returns 1. */
u8 obj_near_mark(struct Shot *shot, struct PairPart *part)
{
    u16 markBit;
    u16 *flags;
    s32 dx;
    s32 dy;

    markBit = PART_LOADED;
    flags = &part->flags;
    if ((*flags & markBit) != 0)
        return 0;
    dx = shot->base.pos.x - part->base.pos.x;
    dy = shot->base.pos.z - part->base.pos.z;
    if (((dx * dx + dy * dy) >> 8) > 0x8FFF)
        return 0;
    set_slot_value(0x37, -1);
    *flags |= markBit;
    shot->state = SHOT_HIT;
    return 1;
}

/* Launches proj from src: clears bit 0 of src's flags, starts proj's 0x78-frame timer, loads record 0xB
 * for proj, sets its velocity from src's speed values (scaled by 1/8) and switches proj to state 3. */
void obj_set_speed_from(struct Shot *shot, struct PairPart *part)
{
    u16 *flags;
    s32 mask;
    u16 cleared;
    s32 zero;
    s32 distance;

    flags = &part->flags;
    mask = ~PART_LOADED;
    cleared = mask & *flags;
    zero = 0;
    *flags = cleared;
    set_slot_value(0x4C, -1);
    shot->time = SHOT_LIFETIME;
    obj_load_record(shot->base.sprite, 0xB, 0, NULL, zero);
    distance = part->distance;
    shot->velocity.x = -distance * (part->cosine >> 3);
    shot->velocity.z = distance * (part->sine >> 3);
    shot->state = SHOT_REFLECT_WIDE;
}

/* Switches the object's class (+0x0C) to gClassEbb8, then destroys its sprites. flags go to
 * obj_destroy_sprites. */
void obj_destroy_ebb8(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEbb8;
    obj_destroy_sprites(obj, flags);
}

/* Sets the pair's field 0x5C to 0x10 and its field 0x58 to 0, then clears bits 0 and 3
 * (mask ~9) of the flags word at 0x6C in both of the pair's objects. */
void obj_clear_flags_6c(struct PlayerPair *pair)
{
    s32 mask;

    pair->turnSpeed = 0x10;
    pair->catchable = 0;
    {
        u16 *flags = &pair->parts[0]->flags;

        mask = ~(PART_HIT | PART_LOADED);
        *flags = mask & *flags;
    }
    pair->parts[1]->flags = mask & pair->parts[1]->flags;
}

/* Frees obj only when bit 0 of flag is set. */
void obj_free_if_flag_bit0(u8 *obj, u32 flag)
{
    if (flag & 1)
        heap_free_b(obj);
}

/* Destroys a big object of the gClassEbc8 class: switches its class, then obj_destroy_sprites (which frees
 * it when flags bit 0 is set). */
void obj_destroy_ebc8(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEbc8;
    obj_destroy_sprites(obj, flags);
}

/* Sets up a part of the player's pair. Returns it. */
struct PairPart *init_vt_08cdebc8(struct PairPart *obj, u32 kind, s32 distance, u32 index)
{
    obj_init_big(&obj->base, kind);
    obj->base.vtable = gClassEbc8;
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
    u16 *rows;
    vu32 *dma;

    *(vu16 *)REG_ADDR_BG3HOFS = ((u16 *)gHBlankScrollRows)[0];
    *(vu16 *)REG_ADDR_BG3VOFS = ((u16 *)gHBlankScrollRows)[1];
    rows = gHBlankScrollRows;
    dma = (vu32 *)(REG_ADDR_BG3VOFS + 0x92);
    REG_DMA0CNT_H = 0;
    dma[0] = (u32)(rows + 2);
    dma[1] = REG_ADDR_BG3HOFS;
    dma[2] = 0xA6600001;
}

/* Points the task's class (offset 0x18) at gClassEb80, then removes it from the task list. flags as for
 * task_remove: bit 0 also frees the task's memory. */
void obj_remove_eb80(struct RingDrawTask *task, u32 flags)
{
    task->task.vtable = gClassEb80;
    task_remove(&task->task, flags);
}

/* Initialises a freshly allocated object of class gClassEb80: inserts it into the task list with
 * priority `kind`, sets its class pointer (+0x18) and clears the two words at +0x1C and +0x20. */
struct RingDrawTask *init_vt_08cdeb80(struct RingDrawTask *obj, u8 kind, u8 *data)
{
    task_insert(&obj->task, kind, data);
    obj->task.vtable = gClassEb80;
    obj->unk20 = 0;
    obj->unk1C = 0;
    return obj;
}

/* Returns 1 when any bit of mask is set in the object's u16 flags at 0x90, else 0. */
u32 obj_flag_helpers_90_6c(struct Orbiter *obj, u32 mask)
{
    u32 bits = obj->flags & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void obj_flags90_clear(struct Orbiter *obj, u16 mask)
{
    obj->flags &= ~mask;
}

/* Sets the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void obj_flags90_set(struct Orbiter *obj, u16 mask)
{
    obj->flags |= mask;
}

/* Returns 1 if any bit of mask is set in the u16 flags at offset 0x6C of the object, otherwise 0 (the test
 * of obj_flags6c_test). */
u32 obj_flags6c_any_bit(struct PairPart *part, u32 mask)
{
    u32 bits = part->flags & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x6C of the object. */
void obj_flags6c_clear(struct PairPart *part, u16 mask)
{
    part->flags &= ~mask;
}

/* Sets the bits of mask in the object's flags word at 0x6C (the counterpart of obj_flags6c_test). */
void obj_flags6c_set(struct PairPart *part, u16 mask)
{
    part->flags |= mask;
}
