/* agbcc: -fno-builtin */
/* Jump-rope minigame: its text windows and tiles, rope and grid lines, the turners and
 * brothers, shots and orbiters, and the screen state machine. */

#include "global.h"
#include "struct/text_printer.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/vt_slot.h"
#include "struct/lang_text.h"
#include "struct/sprite_mode_bits.h"
#include "struct/obj_lists.h"
#include "struct/sub_obj.h"
#include "struct/obj_a.h"
#include "struct/big_obj.h"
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
#include "ram_routines.h"
#include "scene/sprite_nodes.h"
#include "actor/tween_groups.h"

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void umull_high(void);

extern struct Sys gSys;

/* sprite position; written through the union, so the stores may alias any field */
union SprPos
{
    s16 xy[2];
};

// A text window that prints its text one character a frame (obj_dialog_step).
struct DialogObj
{
    union SprPos *sprite; // the "more" arrow, or the cursor of a choice
    u8 filler4[0x4];
    s32 unk8;             // +8..+0x1C: the text run (struct TextPrinter)
    s32 unkC;
    const u8 *text;       // the next character or DLG_* code
    u8 unk14;             // pen x in the window
    u8 unk15;             // pen y in the window
    u8 filler16[0x2];
    s32 unk18;
    s32 unk1C;
    u8 filler20[0x8];
    s32 unk28;            // window x in pixels
    s32 unk2C;            // window y in pixels
    s32 unk30;            // window size in tiles: the "more" arrow's x uses it,
    s32 unk34;            // its y uses this, and so does DLG_ALIGN (for the line's width)
    u8 filler38[0x14];
    void (*unk4C)(void *); // the frame drawing routine (frame_9slice_tiles), for a new page
    u8 filler50[0x8];
    const u8 *unk58;      // where DLG_END goes on after a DLG_BRANCH, NULL for the real end
    s32 unk5C;            // frames to wait before the next character
    u32 state;            // DIALOG_*
    s32 count;            // choices placed so far (DLG_CHOICE)
    s32 idx;              // the choice the cursor is on
    s32 maxIdx;           // the choice the cursor starts on
    s32 pos[4][2];        // where the cursor goes for each choice
    u8 filler90[0x10];
    u16 soundOn;          // the typing sound is playing
    s16 soundId;          // the typing sound
};

// DialogObj.state
#define DIALOG_PRINTING 0 // a character a frame
#define DIALOG_DONE     1
#define DIALOG_WAIT_KEY 2 // the "more" arrow shows until A
#define DIALOG_CHOOSE   3 // the cursor moves between the choices
#define DIALOG_FAST     4 // A was pressed: everything up to the next stop at once

// Text codes: 0xFF00 | code (any other character prints).
#define DLG_CODE_MASK 0xFFE0
#define DLG_CODE      0xFF00
#define DLG_CHAR      0  // (not a code)
#define DLG_PAGE      1  // clear the window and start again at the top
#define DLG_FAST      3  // print the rest up to the next stop at once
#define DLG_CHOICE    4  // a choice starts here
#define DLG_END       10
#define DLG_ALIGN     11 // + byte: the line is left-aligned (0), centred (1) or right-aligned (2)
#define DLG_WAIT      12 // + byte: frames to wait
#define DLG_BRANCH    13 // + byte: goes to one of two texts (by whether the byte is 0), then back
#define DLG_STOP      17 // + byte: wait for A (byte 1: another arrow), or let the player choose

// What obj_dialog_step returns, besides the choice (1 for the first).
#define DIALOG_BUSY   (-1)
#define DIALOG_CANCEL 999 // B on a choice
void cpu_fast_set(const void *src, void *dst, u32 control);

// A 16x16-tile 4bpp canvas on a BG layer (tilemap_obj_init): its tiles are drawn in a RAM buffer
// and copied to the char block, with the drawing routines (fill_rect_4bpp_clip up to
// frame_9slice_tiles) copied to RAM.
struct TilemapObj
{
    void *tilesBlock; // heap block of tiles
    u32 *tiles;       // tilesBlock aligned to 32 bytes: 0x2000 bytes of tiles
    void *extraBlock; // heap block of extra, when asked for
    u32 *extra;       // extraBlock aligned to 4 bytes: 0x400 bytes
    u8 *charBase;     // the char block in VRAM
    u16 *mapBase;     // the screen block in VRAM
    u8 *palette;      // its palette in the shadow at 0x02000080
    void *codeBlock;  // heap block of code
    u8 *code;         // codeBlock aligned to 4 bytes: the RAM copy of the drawing routines
    s32 unk24;
    s32 unk28;
    u16 *hofs;        // the layer's scroll shadows
    u16 *vofs;
    u8 hasExtra;
};

extern const u8 gHeapTagTilemapBuf[];
extern const u8 gHeapTagTilemapExtra[];
extern const u8 gHeapTagTilemapTable[];
extern const u32 gUnk_08213BE0[];
extern u16 gUnk_02000008;
extern u16 gUnk_0200000A;
extern u16 gUnk_0200000C;
extern u16 gUnk_0200000E;
extern u16 gUnk_02000010;
extern u16 gUnk_02000014;
extern u16 gUnk_02000018;
extern u16 gUnk_0200001C;
extern u8 fill_rect_4bpp_clip[];
extern void frame_9slice_tiles(void);
void cpu_set(const void *src, void *dst, u32 ctl);

struct TilemapObj *tilemap_obj_init(struct TilemapObj *obj, u16 layer, u16 charBlock, u16 screenBlock, u16 palette, s32 pool, ByteArg hasExtra)
{
    u32 extra = hasExtra.value;
    u32 zero;
    s32 i;
    s32 j;
    u16 *map;
    u32 size;
    u8 *code;

    obj->tilesBlock = 0;
    obj->tiles = 0;
    obj->extraBlock = 0;
    obj->extra = 0;
    obj->charBase = 0;
    obj->mapBase = 0;
    obj->palette = 0;
    obj->codeBlock = 0;
    obj->code = 0;
    if (pool == 0)
        obj->tilesBlock = heap_alloc_raw(0, 0x201F, gHeapTagTilemapBuf);
    else
        obj->tilesBlock = heap_alloc_raw(1, 0x201F, gHeapTagTilemapBuf);
    obj->tiles = (u32 *)(((u32)obj->tilesBlock + 0x1F) & ~0x1F);
    zero = 0;
    cpu_fast_set(&zero, obj->tiles, 0x01000800);
    obj->hasExtra = extra;
    if (extra != 0)
    {
        obj->extraBlock = heap_alloc_raw(0, 0x403, gHeapTagTilemapExtra);
        obj->extra = (u32 *)(((u32)obj->extraBlock + 3) & ~3);
    }
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    obj->charBase = (u8 *)0x06000000 + charBlock * 0x4000;
    obj->mapBase = (u16 *)((u8 *)0x06000000 + screenBlock * 0x800);
    obj->palette = (u8 *)0x02000080 + palette * 0x20;
    map = obj->mapBase;
    for (i = 0; i < 0x400; i++)
        map[i] = (palette << 12) | 0x100;
    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            map[i * 32 + j] = (i * 16 + j) | (palette << 12);
    }
    palette_fade16((u8 *)obj, 0x1F, 0x1F, 0x1F);
    cpu_fast_set((void *)gUnk_08213BE0, obj->charBase + 0x2000, 8);
    cpu_fast_set(obj->tiles, obj->charBase, 0x800);
    obj->unk24 = -0x38;
    obj->unk28 = -0x10;
    switch (layer)
    {
    case 0:
        gUnk_02000008 = (screenBlock << 8) | (charBlock << 2);
        obj->hofs = &gUnk_02000010;
        obj->vofs = &gUnk_02000010 + 1;
        break;
    case 1:
        gUnk_0200000A = (screenBlock << 8) | (charBlock << 2) | 1;
        obj->hofs = &gUnk_02000014;
        obj->vofs = &gUnk_02000014 + 1;
        break;
    case 2:
        gUnk_0200000C = (screenBlock << 8) | (charBlock << 2) | 2;
        obj->hofs = &gUnk_02000018;
        obj->vofs = &gUnk_02000018 + 1;
        break;
    case 3:
        gUnk_0200000E = (screenBlock << 8) | (charBlock << 2) | 3;
        obj->hofs = &gUnk_0200001C;
        obj->vofs = &gUnk_0200001C + 1;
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
extern const u8 gRomPaletteStatus[];
extern const u8 gHeapTagWindowTiles[];
extern const u8 gHeapTagWindowBig[];
extern u8 iwram_overlay[];
extern u32 gDriverParams[];
extern const u8 gUnk_08002D2C[];
void text_state_alloc(void);
struct TextStream;
void text_stream_step(struct TextStream *st, u32 advance);
void text_printer_init(void *block, const void *params);
void text_set_control_handler(void *fn);
s32 *window_obj_setup(s32 *win, u16 layer, u16 charBlock, u16 screenBlock, u16 palette)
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
    win[7] = 0;
    win[8] = 0;
    win[9] = (s32)heap_alloc_raw(1, 0x120, gHeapTagWindowText);
    window_build_tiles(win, gWindowTileGraphics);
    win[11] = 0;
    win[10] = 0;
    win[13] = 2;
    win[12] = 2;
    win[14] = 0;
    win[15] = 0;
    win[16] = 0;
    win[17] = 0;
    win[18] = 0;
    win[19] = 0;
    win[24] = 1;
    win[23] = 0;
    win[22] = 0;
    win[25] = 0;
    win[26] = 0;
    win[27] = 0;
    *(u16 *)(win + 40) = 0;
    *((u16 *)(win + 40) + 1) = 0;
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    win[14] = 0x06000000 + charBlock * 0x4000;
    win[15] = 0x06000000 + screenBlock * 0x800;
    win[16] = (s32)(pal = (u8 *)0x02000080 + palette * 0x20);
    src = gRomPaletteStatus;
    if (gSys.linkMode)
        src += 0x20;
    cpu_fast_set((void *)src, pal, 8);
    win[7] = (s32)heap_alloc_raw(1, 0x301F, gHeapTagWindowTiles);
    if (win[7] == 0)
        return win;
    win[8] = (win[7] + 0x1F) & ~0x1F;
    zero = 0;
    cpu_fast_set(&zero, (void *)win[8], 0x01000C00);
    zero = 0;
    cpu_set(&zero, win + 2, 0x05000005);
    map = (u16 *)win[15];
    attr = palette << 12;
    for (i = 0; i < 0x400; i++)
        map[i] = attr | 0x180;
    for (i = 0, tiles = (void *)win[8], charBase = (u8 *)win[14]; i < 12; i++)
    {
        for (j = 0; j < 32; j++)
            map[i * 32 + j] = (i * 32 + j) | (palette << 12);
    }
    cpu_fast_set(tiles, charBase, 0xC00);
    cpu_fast_set((void *)gUnk_08213BE0, (u8 *)win[14] + 0x3000, 8);
    switch (layer)
    {
    case 0:
        gUnk_02000008 = (screenBlock << 8) | (charBlock << 2);
        win[20] = (s32)&gUnk_02000010;
        win[21] = (s32)(&gUnk_02000010 + 1);
        break;
    case 1:
        gUnk_0200000A = (screenBlock << 8) | (charBlock << 2) | 1;
        win[20] = (s32)&gUnk_02000014;
        win[21] = (s32)(&gUnk_02000014 + 1);
        break;
    case 2:
        gUnk_0200000C = (screenBlock << 8) | (charBlock << 2) | 2;
        win[20] = (s32)&gUnk_02000018;
        win[21] = (s32)(&gUnk_02000018 + 1);
        break;
    case 3:
        gUnk_0200000E = (screenBlock << 8) | (charBlock << 2) | 3;
        win[20] = (s32)&gUnk_0200001C;
        win[21] = (s32)(&gUnk_0200001C + 1);
        break;
    }
    size = (u32)umull_high - (u32)iwram_overlay;
    win[17] = (s32)heap_alloc_raw(0, size, gHeapTagWindowBig);
    zero = 0;
    cpu_fast_set(&zero, (void *)win[17], 0x01000000 | ((size / 4) & 0x1FFFFF));
    text_printer_init((void *)win[17], gDriverParams);
    text_set_control_handler(text_stream_step);
    codeSize = (u32)gUnk_08002D2C - (u32)frame_9slice_tiles;
    win[18] = (s32)heap_alloc_raw(0, codeSize + 3, gHeapTagWindowTiles);
    if (win[18] == 0)
        return win;
    code = (u8 *)((win[18] + 3) & ~3);
    cpu_set(frame_9slice_tiles, code, 0x04000000 | ((codeSize / 4) & 0x1FFFFF));
    win[19] = (s32)code;
    lookup_or_alloc_13b4(2, 0x8003, -1, 1);
    lookup_or_alloc_14b8(2, 0x8003, -1, 1);
    find_or_alloc_obj_slots(2, 0x8001, 0, 0, 0, &slot, -1);
    prio = layer & 3;
    win[0] = (s32)create_obj_de4(2, 0x8003, 0, -1, -1, -1, -1);
    ((struct Lo2Bits *)&((struct Sprite *)win[0])->unk1F)->lo2 = prio;
    ((struct Sprite *)win[0])->unkE = 0xFFFF;
    win[1] = (s32)create_obj_de4(2, 0x8003, 0, -1, -1, -1, -1);
    ((struct Lo2Bits *)&((struct Sprite *)win[1])->unk1F)->lo2 = prio;
    ((struct Sprite *)win[1])->unkE = -1;
    return win;
}
/*
 * Fills the window's nine 4bpp tiles (win[9], 0x120 bytes, cleared first) from three
 * source tiles: gfx[0] goes to tile 8, gfx[1] to tile 0 and gfx[2] to tile 4. Tiles 1 and
 * 5 are those two flipped vertically, tiles 2 and 3 are gfx[1] transposed, and tiles 6
 * and 7 are gfx[2] mirrored sideways and flipped again.
 */
void window_build_tiles(s32 *win, u32 (*gfx)[8])
{
    u32 zero = 0;
    u32 (*dst)[8];
    s32 i;
    s32 j;

    cpu_set(&zero, (void *)win[9], 0x05000048);
    cpu_fast_set(gfx[1], (void *)win[9], 8);
    cpu_fast_set(gfx[2], ((u32 (*)[8])win[9])[4], 8);
    dst = (u32 (*)[8])win[9];
    for (i = 0; i < 8; i++)
    {
        u32 (*tileBuf)[8] = (u32 (*)[8])win[9];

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

void text_printer_setup(void *voice, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h, u32 i);
void text_set_string(void *voice, u32 a, u32 b, void *ptr);

/* The window setup code indexes a DialogObj as an array of s32 words. */
enum DialogWord
{
    WIN_SPRITE = 0,         /* the "more" arrow / choice cursor */
    WIN_VOICE = 2,          /* +8: the text run (struct TextPrinter) */
    WIN_FRAME = 8,          /* +0x20: the frame's tile block, drawn by WIN_FRAME_ROUTINE */
    WIN_X = 10,             /* window x in pixels */
    WIN_Y = 11,             /* window y in pixels */
    WIN_W = 12,             /* window width in tiles */
    WIN_H = 13,             /* window height in tiles */
    WIN_FRAME_ROUTINE = 19, /* frame_9slice_tiles, copied to RAM */
    WIN_SCROLL_X = 20,      /* s16 *: the BG x offset that puts the window at WIN_X */
    WIN_SCROLL_Y = 21,      /* s16 *: the BG y offset that puts the window at WIN_Y */
    WIN_BRANCH_RET = 22,    /* DialogObj.unk58 */
    WIN_WAIT = 23,          /* DialogObj.unk5C */
    WIN_STATE = 24,
    WIN_COUNT = 25,
    WIN_IDX = 26,
    WIN_MAX_IDX = 27,
};

/* Windows stay 4 px inside the 240x160 screen. */
#define WIN_MARGIN 4
#define WIN_MAX_RIGHT  (240 - WIN_MARGIN)
#define WIN_MAX_BOTTOM (160 - WIN_MARGIN)

/*
 * Lays a frameless window out for a text block: src[0] is the width and src[1] the height in
 * tiles, the text follows at src + 2. The window is kept on screen, the dialog state is reset
 * and the BG is scrolled so the window shows at (x, y). Unlike win_set_layout, no frame is drawn.
 */
void window_layout_plain(s32 *win, u8 *src, s32 x, s32 y)
{
    obj_release_tiles((u8 *)win);
    win[WIN_X] = x;
    if (x < WIN_MARGIN)
    {
        win[WIN_X] = WIN_MARGIN;
    }
    win[WIN_Y] = y;
    if (y < WIN_MARGIN)
    {
        win[WIN_Y] = WIN_MARGIN;
    }
    win[WIN_W] = src[0];
    win[WIN_H] = src[1];
    if (win[WIN_X] + (win[WIN_W] << 3) > WIN_MAX_RIGHT)
    {
        win[WIN_X] = WIN_MAX_RIGHT - (win[WIN_W] << 3);
    }
    if (win[WIN_Y] + (win[WIN_H] << 3) > WIN_MAX_BOTTOM)
    {
        win[WIN_Y] = WIN_MAX_BOTTOM - (win[WIN_H] << 3);
    }
    text_printer_setup(win + WIN_VOICE, win[WIN_FRAME], 0x20, 0xC,
                       (((0x20 - win[WIN_W]) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 0);
    text_set_string(win + WIN_VOICE, 0, 6, src + 2);
    win[WIN_WAIT] = 0;
    win[WIN_BRANCH_RET] = 0;
    win[WIN_COUNT] = 0;
    win[WIN_IDX] = 0;
    win[WIN_MAX_IDX] = 0;
    win[WIN_STATE] = 0;
    obj_release_slots((void *)win[WIN_SPRITE]);
    *(s16 *)win[WIN_SCROLL_X] = -(s16)win[WIN_X];
    *(s16 *)win[WIN_SCROLL_Y] = -(s16)win[WIN_Y];
    obj_flush_tiles((u8 *)win);
}
extern void frame_9slice_tiles_routine(void);

/*
 * Lays a text window out for a text block: src[0] is the text width (the window gets 4 tiles
 * more, 3-30 tiles), src[1] the line height (+2, 3-12 tiles), the text follows at src + 2.
 * The window is kept on screen, its frame is redrawn, the dialog state is reset and the BG
 * is scrolled so the window shows at (x, y).
 */
void win_set_layout(s32 *win, u8 *src, s32 x, s32 y)
{
    s32 w;
    s32 h;
    s32 lines;

    obj_release_tiles((u8 *)win);
    win[WIN_X] = x;
    if (x < WIN_MARGIN)
    {
        win[WIN_X] = WIN_MARGIN;
    }
    win[WIN_Y] = y;
    if (y < WIN_MARGIN)
    {
        win[WIN_Y] = WIN_MARGIN;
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
    win[WIN_W] = w;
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
    win[WIN_H] = h;
    if (win[WIN_X] + (win[WIN_W] << 3) > WIN_MAX_RIGHT)
    {
        win[WIN_X] = WIN_MAX_RIGHT - (win[WIN_W] << 3);
    }
    if (win[WIN_Y] + (win[WIN_H] << 3) > WIN_MAX_BOTTOM)
    {
        win[WIN_Y] = WIN_MAX_BOTTOM - (win[WIN_H] << 3);
    }
    text_printer_setup(win + WIN_VOICE, win[WIN_FRAME], 0x20, 0xC,
                       (((0x20 - win[WIN_W]) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 2);
    text_set_string(win + WIN_VOICE, 0, 6, src + 2);
    // Calls the RAM copy of frame_9slice_tiles_routine.
    ((void (*)(void *))(win[WIN_FRAME_ROUTINE] + ((u32)frame_9slice_tiles_routine - (u32)frame_9slice_tiles)))((u8 *)win + 0x20);
    win[WIN_WAIT] = 0;
    win[WIN_BRANCH_RET] = 0;
    win[WIN_COUNT] = 0;
    win[WIN_IDX] = 0;
    win[WIN_MAX_IDX] = 0;
    win[WIN_STATE] = 0;
    obj_release_slots((void *)win[WIN_SPRITE]);
    *(s16 *)win[WIN_SCROLL_X] = -(s16)win[WIN_X];
    *(s16 *)win[WIN_SCROLL_Y] = -(s16)win[WIN_Y];
    obj_flush_tiles((u8 *)win);
}

/* Opens a text window for a message at the anchor (x, y) and places it beside the anchor
 * so it doesn't cover the anchor: the size comes from the message's header bytes (columns, lines),
 * flags & 0xF picks the horizontal position (1: left margin, 2: right edge, else centred on x),
 * flags & 0xF0 == 0x10 picks the 4-tile sprite load, and flags & 0xF00 == 0x100 sets the cursor bit. */
void win_draw_text(s32 *win, u8 *src, s32 x, s32 y, u32 flags)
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
  else
    if (((boxX + widthPx) - 16) < x)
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
    obj_load_record((void *) win[1], 4, -1, 0, 0);
  }
  else
  {
    obj_load_record((void *) win[1], 2, -1, 0, 0);
  }
  if ((flags & 0xF00) == 0x100)
  {
    ((u8 *) win[1])[0x11] |= 0x40;
  }
  sprite_update_cd0((void *) win[1]);
  if ((win[WIN_Y] + ((win[WIN_H] / 2) * 8)) >= y)
  {
    ((union SprPos *) win[1])->xy[1] = win[WIN_Y] + 4;
    ((u8 *) win[1])[0x11] |= 0x80;
  }
  else
  {
    ((union SprPos *) win[1])->xy[1] = (win[WIN_Y] + ((win[WIN_H] - 1) * 8)) + 4;
    ((u8 *) win[1])[0x11] &= 0x7F;
  }
  ((union SprPos *) win[1])->xy[0] = (x <= (win[WIN_X] + 16)) ? (win[WIN_X] + 16) : ((x >= (win[WIN_X] + ((win[WIN_W] - 2) * 8))) ? (win[WIN_X] + ((win[WIN_W] - 2) * 8)) : (x));
}

struct DlgInput
{
    u8 filler0[2];
    u16 keys; // newly pressed
};

#define DLG_KEY_A          0x01
#define DLG_KEY_B          0x02
#define DLG_KEYS_PREVIOUS  0x60 // left, up
#define DLG_KEYS_NEXT      0x90 // right, down

extern u16 gUnk_03000374[];
extern const u8 *gDialogJumpTargetFlagNonzero;
extern const u8 *gDialogJumpTargetFlagZero;
u32 text_print_char(void *track);
void *memcpy(void *dst, const void *src, unsigned long n);
u32 layout_text_run(struct TextPrinter printer, u32 mode);

/* One frame of a text window: prints the next character (all of them up to the next stop once
   A is pressed), with the typing sound, and runs the text codes (DLG_*). Returns DIALOG_BUSY
   while it runs, 0 once the text has ended, and after a choice the chosen one (1 for the
   first) or DIALOG_CANCEL for B. */
u32 obj_dialog_step(struct DialogObj *win)
{
    struct DlgInput *input = (struct DlgInput *)gUnk_03000374;
    s32 c; /* the character or text code, then a code's byte argument */

    while (1)
    {
        switch (win->state)
        {
        case DIALOG_PRINTING:
        case DIALOG_FAST:
            if (win->unk5C != 0)
            {
                if ((input->keys & DLG_KEY_A) == 0)
                {
                    win->unk5C--;
                    return DIALOG_BUSY;
                }
                win->unk5C = 0;
                win->state = DIALOG_FAST;
            }
            {
                u32 code;

                c = (u16)text_print_char((u8 *)win + 8);
                if (c == 0)
                {
                    obj_release_slots((struct ObjNode *)win->sprite);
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
                    if (input->keys & DLG_KEY_A)
                    {
                        win->state = DIALOG_FAST;
                    }
                    if (win->soundOn == 0)
                    {
                        set_slot_value(win->soundId, -1);
                        win->soundOn = 1;
                    }
                    win->unk5C = 1;
                    return DIALOG_BUSY;
                case DLG_PAGE:
                    obj_release_slots((struct ObjNode *)win->sprite);
                    ((void (*)(void *))((u32)win->unk4C + ((u32)frame_9slice_tiles_routine - (u32)frame_9slice_tiles)))((u8 *)win + 0x20);
                    win->unk14 = 0xC;
                    win->unk15 = 0x14;
                    win->unk5C = 0;
                    win->unk58 = 0;
                    win->count = 0;
                    win->idx = win->maxIdx;
                    win->text++;
                    win->state = DIALOG_PRINTING;
                    return DIALOG_BUSY;
                case DLG_FAST:
                    win->state = DIALOG_FAST;
                    continue;
                case DLG_CHOICE:
                    win->pos[win->count][0] = win->unk28 + win->unk14 + 0xB;
                    win->pos[win->count][1] = win->unk2C + win->unk15 - 7;
                    if (win->count == 0)
                    {
                        if (win->soundOn != 0)
                        {
                            sound_stop_song(win->soundId);
                            win->soundOn = 0;
                        }
                    }
                    if (win->count == win->maxIdx)
                    {
                        obj_load_record((struct RecObj *)win->sprite, 0, -1, (void (*)(void *, s32))0, 0);
                        sprite_update_cd0((struct ObjNode *)win->sprite);
                        win->sprite->xy[0] = win->pos[win->count][0];
                        win->sprite->xy[1] = win->pos[win->count][1];
                    }
                    win->count++;
                    continue;
                case DLG_END:
                    if (win->soundOn != 0)
                    {
                        sound_stop_song(win->soundId);
                        win->soundOn = 0;
                    }
                    if (win->unk58 == 0)
                    {
                        obj_release_slots((struct ObjNode *)win->sprite);
                        win->state = DIALOG_DONE;
                        return DIALOG_BUSY;
                    }
                    win->text = win->unk58;
                    win->unk58 = 0;
                    continue;
                case DLG_ALIGN:
                {
                    struct TextPrinter run;
                    s32 x;
                    s32 width;

                    c = *win->text;
                    win->text++;
                    memcpy(&run, (u8 *)win + 8, 0x14);
                    width = layout_text_run(run, 0) & 0xFFFF;
                    x = 0;
                    switch (c)
                    {
                    case 0:
                        x = 9;
                        break;
                    case 1:
                        x = ((((win->unk34 - 1) << 19) >> 16) - width + 0xA) >> 1;
                        break;
                    case 2:
                        x = (((win->unk34 - 1) << 16) >> 13) - width - 4;
                        break;
                    }
                    text_set_string((u8 *)win + 8, 0, (u8)x, (void *)win->text);
                    continue;
                }
                case DLG_WAIT:
                    win->unk5C = *win->text;
                    win->text++;
                    if (win->soundOn != 0)
                    {
                        sound_stop_song(win->soundId);
                        win->soundOn = 0;
                    }
                    continue;
                case DLG_BRANCH:
                {
                    c = *win->text;

                    win->text++;
                    win->unk58 = win->text;
                    if (c != 0)
                    {
                        win->text = gDialogJumpTargetFlagNonzero;
                    }
                    else
                    {
                        win->text = gDialogJumpTargetFlagZero;
                    }
                    continue;
                }
                case DLG_STOP:
                    if (win->count != 0)
                    {
                        win->state = DIALOG_CHOOSE;
                        win->text++;
                        return DIALOG_BUSY;
                    }
                    if (win->soundOn != 0)
                    {
                        sound_stop_song(win->soundId);
                        win->soundOn = 0;
                    }
                    if (*win->text == 1)
                    {
                        obj_load_record((struct RecObj *)win->sprite, 6, -1, (void (*)(void *, s32))0, 0);
                    }
                    else
                    {
                        obj_load_record((struct RecObj *)win->sprite, 1, -1, (void (*)(void *, s32))0, 0);
                    }
                    sprite_update_cd0((struct ObjNode *)win->sprite);
                    // the arrow goes in the window's bottom right corner
                    win->sprite->xy[0] = win->unk28 + (win->unk30 << 3) - 8;
                    win->sprite->xy[1] = win->unk2C + (win->unk34 << 3) - 8;
                    win->state = DIALOG_WAIT_KEY;
                    win->text++;
                    return DIALOG_BUSY;
                default:
                    obj_release_slots((struct ObjNode *)win->sprite);
                    win->state = DIALOG_DONE;
                    return DIALOG_BUSY;
                }
            }
            break;
        case DIALOG_WAIT_KEY:
            if (input->keys & DLG_KEY_A)
            {
                obj_release_slots((struct ObjNode *)win->sprite);
                win->state = DIALOG_PRINTING;
                continue;
            }
            return DIALOG_BUSY;
        case DIALOG_CHOOSE:
            if (input->keys & DLG_KEYS_PREVIOUS)
            {
                win->idx--;
                if (win->idx < 0)
                {
                    win->idx = win->count - 1;
                }
                set_slot_value(0x4E, -1);
            }
            else if (input->keys & DLG_KEYS_NEXT)
            {
                win->idx++;
                if (win->idx >= win->count)
                {
                    win->idx = 0;
                }
                set_slot_value(0x4E, -1);
            }
            win->sprite->xy[0] = win->pos[win->idx][0];
            win->sprite->xy[1] = win->pos[win->idx][1];
            if (input->keys & DLG_KEY_A)
            {
                set_slot_value(0x60, -1);
                obj_release_slots((struct ObjNode *)win->sprite);
                win->state = DIALOG_PRINTING;
                return win->idx + 1;
            }
            if (input->keys & DLG_KEY_B)
            {
                set_slot_value(0x60, -1);
                obj_release_slots((struct ObjNode *)win->sprite);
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
extern u8 gUnk_08002BE8[];
extern u8 dot2x2_4bpp_clip[];
extern u8 gUnk_080026F0[];
extern u8 dot3x3_4bpp_clip[];
extern u8 line_3px_4bpp[];
extern u8 line_1px_4bpp[];
void tween_groups_set_flag_bit(u16 index, u8 value);
struct Obj;
void obj_run_triples_free(struct Obj *obj, u32 flags);
void free_if_bit0(void *ptr, u32 flags);
void obj_run_children3_free(struct Obj *group, u32 flags);
void free_if_bit0_b(void *ptr, u32 flags);
extern const u8 gClassEaf8[];
extern u16 gUnk_02000050[]; // REG_BUF_BLDCNT; [2] is the copy of REG_BLDY
struct Timer;
u8 timer_tick(struct Timer *timer);
void palette_fill(u16 color);
struct TweenObj;
void obj_copy_pos_to_shadow(struct TweenObj *obj);
struct BigObj;
struct BigObj *obj_init_big(struct BigObj *obj, u32 kind);
struct ObjList;
void list_insert(struct ObjList *list, struct Obj *obj);
void obj_create_sprite_10(struct Obj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio);
u32 obj_set_table_and_init(struct Obj *obj, const void *table);
extern const u8 gClassEb28[];
extern const u8 gHeapTagFourChild0[];
extern const u8 gHeapTagFourChild1[];
extern const u8 gHeapTagFourChild2[];
extern const u8 gHeapTagFourChild3[];
extern const u8 gObjScript08216582[];
extern const u8 gObjScript08216578[];
extern const u8 gObjScript0821658c[];
extern const u8 gObjScript0821659a[];

/* An object made of four sprite children (art 0x5002); obj_create_four_children makes them in
 * the order A, B, C, D. */
struct FourChildObj
{
    void *childB;
    void *childA;
    void *childC;
    void *childD;
    const u8 *cls;
};

void obj_release_sprites(struct Obj *obj);
void obj_update_sprites(struct Obj *obj);
void obj_update_frame_flags(struct BigObj *obj);
void obj_set_anim_from_offset(struct BigObj *obj);
extern const u8 gFrameRecordOffsets[];
extern const u8 gKeyRecOffsets[];

/* One frame of a slide: returns 1 once the slide's frame counter (+0x9C) has passed its length
 * (+0x98). Otherwise it eases x and y from their start (+0x28, +0x2C) to their end (+0x90, +0x94)
 * with smoothstep_lerp, writes the negated results to the two sprites at +0x50 and +0x54, and counts
 * one frame. */
u8 obj_slide_advance(u8 *obj)
{
    if (*(s32 *)(obj + 0x9C) > *(s32 *)(obj + 0x98))
        return 1;
    *(s16 *)*(void **)(obj + 0x50) = -smoothstep_lerp(*(s32 *)(obj + 0x28), *(s32 *)(obj + 0x90), *(s32 *)(obj + 0x98), *(s32 *)(obj + 0x9C));
    *(s16 *)*(void **)(obj + 0x54) = -smoothstep_lerp(*(s32 *)(obj + 0x2C), *(s32 *)(obj + 0x94), *(s32 *)(obj + 0x98), *(s32 *)(obj + 0x9C));
    *(s32 *)(obj + 0x9C) += 1;
    return 0;
}

/* Sets up a slide for obj: its target position (obj+0x90 x, obj+0x94 y) is kept inside the screen,
 * with at least 4 px from the top-left and the object's width and height (obj+0x30, obj+0x34 in
 * 8 px tiles) inside 0xEC x 0x9C. Also sets the step count (obj+0x98), clears the progress
 * counter (obj+0x9C) and releases the two sprites the object holds. */
void obj_slide_setup(u8 *obj, s32 x, s32 y, s32 steps)
{
    s32 width;
    s32 height;

    *(s32 *)(obj + 0x9C) = 0;
    *(s32 *)(obj + 0x98) = steps;
    if (x <= 3)
        x = 4;
    if (y <= 3)
        y = 4;
    width = *(s32 *)(obj + 0x30) << 3;
    if (x + width > 0xEC)
        x = 0xEC - width;
    height = *(s32 *)(obj + 0x34) << 3;
    if (y + height > 0x9C)
        y = 0x9C - height;
    *(s32 *)(obj + 0x90) = x;
    *(s32 *)(obj + 0x94) = y;
    obj_release_slots((struct ObjNode *)(*(u32 *)obj));
    obj_release_slots((struct ObjNode *)(*(u32 *)(obj + 4)));
}

static inline void obj_dma_flush(u8 *obj)
{
    dma_cancel_request((u32)(*(void **)(obj + 0x38)));
    dma_copy_or_queue(*(void **)(obj + 0x20), *(void **)(obj + 0x38), 0x3000, 0x20, 0);
}

/* Runs one dialog step, then flushes the object's DMA copy (cancels its pending transfer and queues a new
   0x3000-byte copy). Returns the step's status. */
s32 obj_flush_anim(u8 *obj)
{
    u32 status;

    status = obj_dialog_step((struct DialogObj *)obj);
    obj_dma_flush(obj);
    return status;
}

/* Clears a window's tile buffer (obj+0x20, 0x3000 bytes, filled with zero) and releases the two
 * tile slots the window holds (obj+0 and obj+4). */
void obj_release_tiles(u8 *win)
{
    u32 zero;

    zero = 0;
    cpu_fast_set(&zero, *(void **)(win + 0x20), 0x01000C00);
    obj_release_slots((struct ObjNode *)(*(u32 *)win));
    obj_release_slots((struct ObjNode *)(*(u32 *)(win + 4)));
}

/* Releases a window's tile slots (obj_release_tiles) and, when flush is nonzero, also queues the
 * window's DMA flush (obj_dma_flush). Callers pass the window record (obj->win48 and similar). */
void obj_release_and_flush(u8 *win, u8 flush)
{
    obj_release_tiles(win);
    if (flush != 0)
        obj_dma_flush(win);
}

/* Flushes the object's tile buffer (obj+0x20) to VRAM at obj+0x38: cancels the transfer still
 * pending there and queues a new 0x3000-byte copy. */
void obj_flush_tiles(u8 *obj)
{
    dma_cancel_request((u32)(*(void **)(obj + 0x38)));
    dma_copy_or_queue(*(void **)(obj + 0x20), *(void **)(obj + 0x38), 0x3000, 0x20, 0);
}

/* Returns p[1] + 2 kept within 3..12: the level of a state pair. The branch on p[1] is part of the original's code and has no effect on the result. */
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
s32 sub_08166200(u32 unused, u8 *state)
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

/* Frees a text window (the win48 of a rope-jump object): clears its two tile counters, releases its
 * two object nodes (release_obj_131c) and the four heap blocks it owns, frees the shared text state,
 * and frees the window itself when flags bit 0 is set. */
void window_destroy(u8 *win, u32 flags)
{
    *(u16 *)*(void **)(win + 0x50) = 0;
    *(u16 *)*(void **)(win + 0x54) = 0;
    release_obj_131c((struct ObjNode *)(*(u32 *)win));
    release_obj_131c((struct ObjNode *)(*(u32 *)(win + 4)));
    if (*(void **)(win + 0x48) != NULL)
        heap_free(*(void **)(win + 0x48));
    if (*(void **)(win + 0x44) != NULL)
        heap_free(*(void **)(win + 0x44));
    if (*(void **)(win + 0x1C) != NULL)
        heap_free(*(void **)(win + 0x1C));
    if (*(void **)(win + 0x24) != NULL)
        heap_free(*(void **)(win + 0x24));
    text_state_free();
    if ((flags & 1) != 0)
        heap_free_b(win);
}

/* When the object's flag at 0x34 is set, calls its span_fill_rows routine (found through the table
   pointer at 0x20, offset to span_fill_rows) with the sprite handles at +4 and +0xC and the low 16
   bits of arg as the mode. */
void rom_offset_call_a(u8 *obj, u32 arg)
{
    void (*draw)(void *, void *, u32);
    u32 mode;

    mode = (u16)arg;
    if (*(u8 *)(obj + 0x34) != 0)
    {
        draw = (void (*)(void *, void *, u32))(*(u8 **)(obj + 0x20) + ((u32)span_fill_rows - (u32)fill_rect_4bpp_clip));
        draw(*(void **)(obj + 4), *(void **)(obj + 0xc), mode);
    }
}

void rom_offset_call_b(u8 *obj, u32 base)
{
    /* When the object's flag at 0x34 is set, calls its draw routine (found through the table pointer at
       0x20, offset to the routine span_extents_line) three times at base, base + 8 and base + 0x10. */
    u32 routineOffset;

    if (*(u8 *)(obj + 0x34) != 0)
    {
        routineOffset = (u32)span_extents_line - (u32)fill_rect_4bpp_clip;
        ((void (*)(void *, u32))(*(u8 **)(obj + 0x20) + routineOffset))(*(void **)(obj + 0xc), base);
        ((void (*)(void *, u32))(*(u8 **)(obj + 0x20) + routineOffset))(*(void **)(obj + 0xc), base + 8);
        ((void (*)(void *, u32))(*(u8 **)(obj + 0x20) + routineOffset))(*(void **)(obj + 0xc), base + 0x10);
    }
}

/* If the object's flag byte at 0x34 is set, calls the routine at gUnk_08002BE8 in the object's copy of the
   4bpp drawing block (the copy's base is at 0x20) with the object's pointer from 0xC and the arguments
   10000 and -10000. */
void rom_offset_call_c(u8 *obj)
{
    void (*fn)(void *, u32, s32);

    if (*(u8 *)(obj + 0x34) != 0)
    {
        fn = (void (*)(void *, u32, s32))(*(u8 **)(obj + 0x20) + ((u32)gUnk_08002BE8 - (u32)fill_rect_4bpp_clip));
        fn(*(void **)(obj + 0xc), 10000, -10000);
    }
}

/* Writes entry `index` of the tilemap at obj+0x18. An entry packs three 5-bit fields into one halfword:
   tile (bits 0-4), pal (bits 5-9) and extra (bits 10-14). */
void tilemap_write_entry(u8 *obj, u32 index, u32 tile, u32 pal, u32 extra)
{
    u32 value;
    u16 *table;
    u16 *dst;

    value = (u16)tile;
    pal <<= 16;
    extra <<= 16;
    table = *(u16 **)(obj + 0x18);
    dst = (u16 *)((index << 1) + (u32)table);
    value |= pal >> 11;
    value |= extra >> 6;
    *dst = value;
}

/* Fills the 16-color palette at obj+0x18 with a ramp from black (color 0) toward (red, green, blue)
   in 16 steps, each color an RGB555 value from lerp_step_08164EE0; built two colors per loop pass
   on the stack and copied with one CpuFastSet of 8 words. */
void palette_fade16(u8 *obj, u32 red, u32 green, u32 blue)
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
    cpu_fast_set(colors, *(void **)(obj + 0x18), 8);
}

/* Draws one 1-pixel line through the object's RAM copy of the 4bpp drawing code: line_1px_4bpp is
 * reached at its offset from fill_rect_4bpp_clip, from the code base at obj+0x20, and called with the
 * tile buffer (obj+4), a and b. */
void rom_offset_call_d(u8 *obj, u32 a, u16 b)
{
    void (*draw)(void *, u32, u32);

    draw = (void (*)(void *, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)line_1px_4bpp - (u32)fill_rect_4bpp_clip));
    draw(*(void **)(obj + 4), a, b);
}

/* Draws one grid line through the grid child's routine copy: the routine is line_3px_4bpp, reached through the
   child's code base (+0x20) and called with the child's data (+4), args and kind. */
void obj_child_ram_call(u8 *grid, u32 args, u16 kind)
{
    void (*fn)(void *, u32, u32);

    fn = (void (*)(void *, u32, u32))(*(u8 **)(grid + 0x20) + ((u32)line_3px_4bpp - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(grid + 4), args, kind);
}

/* Calls the dot2x2_4bpp_clip routine (4bpp 2x2 dot drawing) through the routine base at obj+0x20, passing obj's +4 pointer and the three args. */
void rom_offset_call_e(u8 *obj, u32 a, u32 b, u16 c)
{
    void (*fn)(void *, u32, u32, u32);

    fn = (void (*)(void *, u32, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)dot2x2_4bpp_clip - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(obj + 4), a, b, c);
}

/* Calls the 4bpp drawing routine gUnk_080026F0 (not named yet) with obj's drawing context (obj + 4) and
   a, b, c. The routine is found at its offset from fill_rect_4bpp_clip, the start of this code block, so
   the call still works where the block is loaded. */
void rom_offset_call_f(u8 *obj, u32 a, u32 b, u16 c)
{
    void (*fn)(void *, u32, u32, u32);

    fn = (void (*)(void *, u32, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)gUnk_080026F0 - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(obj + 4), a, b, c);
}

/* Calls dot3x3_4bpp_clip through the object's routine base (obj+0x20, relocated by the offset between
   dot3x3_4bpp_clip and fill_rect_4bpp_clip), with the object's context (obj+4) and the three arguments. */
void rom_offset_call_g(u8 *obj, u32 a, u32 b, u16 c)
{
    void (*fn)(void *, u32, u32, u32);

    fn = (void (*)(void *, u32, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)dot3x3_4bpp_clip - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(obj + 4), a, b, c);
}

// The original subtracts two symbol names that sit at the same ROM address; only one exists in
// config/symbols.txt, so the difference folds to 0 here.
extern void fill_rect_4bpp_clip_routine(void);

/* Calls fill_rect_4bpp_clip_routine through the object's routine base (obj+0x20), relocated by the
 * offset from fill_rect_4bpp_clip, with the object's context (obj+4) and the arguments a and b. */
void rom_offset_call_h(u8 *obj, u32 a, u16 b)
{
    void (*draw)(void *, u32, u32);

    draw = (void (*)(void *, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)fill_rect_4bpp_clip_routine - (u32)fill_rect_4bpp_clip));
    draw(*(void **)(obj + 4), a, b);
}

/* Zeroes the object's 0x2000-byte buffer (the block at obj+4) with a fast fill: 0x800 words of 0. */
void obj_clear_buffer(u8 *obj)
{
    u32 zero;

    zero = 0;
    cpu_fast_set(&zero, *(void **)(obj + 4), 0x01000800);
}

/* Uploads the object's 0x2000-byte tile block from its source (obj+4) to its VRAM target (obj+0x10),
 * then writes the two scroll values (obj+0x24, obj+0x28) into the registers at obj+0x2C and obj+0x30. */
void obj_upload_tiles(u8 *obj)
{
    dma_copy_or_queue(*(void **)(obj + 4), *(void **)(obj + 0x10), 0x2000, 0x20, 0);
    *(u16 *)*(void **)(obj + 0x2C) = *(u32 *)(obj + 0x24);
    *(u16 *)*(void **)(obj + 0x30) = *(u32 *)(obj + 0x28);
}

/* Stores the object's scroll offset: X at obj+0x24, Y at obj+0x28 (read back by obj_upload_tiles). */
void obj_set_offset(u8 *obj, s32 scrollX, s32 scrollY)
{
    *(u32 *)(obj + 0x24) = scrollX;
    *(u32 *)(obj + 0x28) = scrollY;
}

/* Frees the heap buffers of a pair object: the one at +0x1C, the one at +8 if it was made, and the
   one at +0; flag bit 0 also frees the object itself. */
void obj_free_pair_bufs(u8 *obj, u32 flag)
{
    heap_free(*(void **)(obj + 0x1C));
    if (*(void **)(obj + 8) != NULL)
        heap_free(*(void **)(obj + 8));
    heap_free(*(void **)obj);
    if ((flag & 1) != 0)
        heap_free_b(obj);
}

/* Refreshes an object after its flags change: releases or updates its sprites (bit 0x2 of the halfword at
 * 0x6C picks release), updates its frame flags, then sets the sprite's four 2-bit priority fields to 3 when
 * value is more than 0x800 below the object's stored height at 0x3C, otherwise to 2. */
void obj_refresh_flags(u8 *obj, s32 value)
{
    struct PrioBits
    {
        u8 f0 : 2;
        u8 f1 : 2;
        u8 f2 : 2;
        u8 f3 : 2;
    } __attribute__((packed));
    u32 flags;
    u8 *sprite;

    flags = (u32)*(u16 *)(obj + 0x6C) << 16;
    if (flags != 0)
    {
        if (((flags >> 17) & 1) != 0)
            obj_release_sprites((struct Obj *)obj);
        else
            obj_update_sprites((struct Obj *)obj);
    }
    else
    {
        obj_update_sprites((struct Obj *)obj);
    }
    obj_update_frame_flags((struct BigObj *)obj);
    if (value < *(s32 *)(obj + 0x3C) - 0x800)
    {
        struct PrioBits bits;

        sprite = *(u8 **)(obj + 0x10);
        bits = *(struct PrioBits *)(sprite + 0x1F);
        bits.f3 = 3;
        bits.f2 = 3;
        bits.f1 = 3;
        bits.f0 = 3;
        *(struct PrioBits *)(sprite + 0x1F) = bits;
    }
    else
    {
        struct PrioBits bits;

        sprite = *(u8 **)(obj + 0x10);
        bits = *(struct PrioBits *)(sprite + 0x1F);
        bits.f3 = 2;
        bits.f2 = 2;
        bits.f1 = 2;
        bits.f0 = 2;
        *(struct PrioBits *)(sprite + 0x1F) = bits;
    }
}

/*
 * Jump-rope figure: when its animation mode or facing has changed, loads the sprite record for
 * the pair (modes 0-3; mode 0 also sets bit 4 of the sprite's attr12). Draws the sprite behind the
 * rope (priority 3) while the figure is at y <= 0x87FF and in front of it (2) otherwise, then
 * updates its shadow for the jump height (obj_set_anim_from_offset).
 */
void obj_update_anim_state(struct GridObj *obj)
{
    s32 mode;
    const u8 *dirRecords;
    void *sprite;

    if (!(obj->mode56 == obj->mode58 && obj->dir52 == obj->unk54))
    {
        mode = obj->mode56;
        if (mode <= 3)
        {
            if (mode < 0)
                goto skip_record;
            sprite = obj->unk10;
            dirRecords = gFrameRecordOffsets + 4;
            obj_load_record(sprite, dirRecords[obj->dir52] + (gKeyRecOffsets + 1)[mode], 0, 0, 0);
            if (obj->mode56 == 0)
                *(u8 *)&((struct GridSprite *)obj->unk10)->attr12 |= 0x10;
        }
skip_record:
        ;
    }
    if ((s32)obj->unk20 <= 0x87FF)
    {
        *(u8 *)&((struct GridSprite *)obj->unk10)->prio1F |= 3;
    }
    else
    {
        s32 bits;
        s32 prio;

        bits = ((struct GridSprite *)obj->unk10)->prio1F;
        prio = -4;
        prio &= bits;
        prio |= 2;
        ((struct GridSprite *)obj->unk10)->prio1F = prio;
    }
    obj_set_anim_from_offset((struct BigObj *)obj);
}

/* Sets obj's class to gClassEb28 and gives it four 0x6C-byte children (kinds 3-6), each put in
 * list, with a sprite of art 0x5002 (A: anim 1, B: anim 2, both priority 3; C and D: anim 10,
 * priority 1) and its own object script. Returns obj. */
u32 obj_create_four_children(struct FourChildObj *obj, u8 *list)
{
    obj->cls = gClassEb28;
    obj->childA = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild0, 0), 3);
    list_insert((struct ObjList *)list, obj->childA);
    obj->childB = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild1, 0), 4);
    list_insert((struct ObjList *)list, obj->childB);
    obj->childC = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild2, 0), 5);
    list_insert((struct ObjList *)list, obj->childC);
    obj->childD = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild3, 0), 6);
    list_insert((struct ObjList *)list, obj->childD);
    obj_create_sprite_10(obj->childA, 4, 0x5002, 0, 1, 3);
    obj_create_sprite_10(obj->childB, 4, 0x5002, 0, 2, 3);
    obj_create_sprite_10(obj->childC, 4, 0x5002, 0, 0xA, 1);
    obj_create_sprite_10(obj->childD, 4, 0x5002, 0, 0xA, 1);
    obj_set_table_and_init(obj->childA, gObjScript08216582);
    obj_set_table_and_init(obj->childB, gObjScript08216578);
    obj_set_table_and_init(obj->childC, gObjScript0821658c);
    obj_set_table_and_init(obj->childD, gObjScript0821659a);
    return (u32)obj;
}
void timer_init_default(struct Timer *timer);
void timer_set(struct Timer *timer, u32 frames);
u8 get_flag_bit(u32 flagId);
void clear_gate_flags(void);
void vram_load_packed(const u8 *src, void *dst);
void *obj_init_empty(struct Obj *obj);
struct TilemapObj *tilemap_obj_init(struct TilemapObj *obj, u16 layer, u16 charBlock, u16 screenBlock, u16 palette, s32 pool, ByteArg hasExtra);
u32 *create_obj_group_5005(u32 *table);
u32 *create_obj_group_5001(u32 *table);
struct TweenObj *obj_clear(struct TweenObj *obj, u16 flags);
void obj_set_pos(struct TweenObj *obj, u32 x, u32 y);
u32 obj_tween_step(struct TweenObj *obj);
void obj_create_sprite_14(struct Obj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId, u32 prio);
void obj_set_frame_table(struct Obj *obj, void *table);
void obj_list_update_pos(struct ObjList *list, u32 camX, u32 camY);
extern void path_step_main(void);
extern const u8 gClassEb10[];
extern const u8 gClassEb38[];
extern const u8 gClassEb48[];
extern const u8 gAnimData[];
extern const u8 gHeapTagRaw[];
extern u16 gUnk_02000080[];

// init_vt_08cdeb38 (code_08167E7C.c), inlined: a rope turner.
static inline struct GridObj *rope_turner_init(struct GridObj *obj, const void *table)
{
    obj_init_big((struct BigObj *)obj, 1);
    obj->cls = (void *)gClassEb38;
    obj_create_sprite_10((struct Obj *)obj, 4, 0x5001, 0, 0, 3);
    obj_create_sprite_14((struct Obj *)obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init((struct Obj *)obj, table);
    obj_update_anim_state(obj);
    return obj;
}

// init_vt_08cdeb48 (code_08167E7C.c), inlined: one of the brothers.
static inline struct GridObj *rope_brother_init(struct GridObj *obj, u32 sprite, const void *table)
{
    obj_init_big((struct BigObj *)obj, 0);
    obj->cls = (void *)gClassEb48;
    obj_reset_flags(obj);
    obj_create_sprite_10((struct Obj *)obj, 0, sprite, 1, 0, 2);
    obj_create_sprite_14((struct Obj *)obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init((struct Obj *)obj, table);
    obj_set_frame_table((struct Obj *)obj, (void *)gFrameRecordOffsets);
    obj_refresh_flags((u8 *)obj, 0);
    return obj;
}

// path_init (code_08167E7C.c), inlined: copies the path routines to RAM and clears the points.
static inline struct GridObj *rope_path_init(struct GridObj *obj, u32 a1, u32 a2, u32 a3)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *p;
    u32 code;
    s32 i;

    p = heap_alloc_raw(0, size + 3, gHeapTagRaw);
    obj->path230 = p;
    code = ((u32)p + 3) & ~3;
    cpu_set(path_step_main, (void *)code, ((size / 4) & 0x1FFFFF) | 0x4000000);
    obj->path234 = (void *)code;
    for (i = 0; i < 15; i++)
    {
        triple_set((struct Triple *)((u8 *)obj + i * 12), 0, 0, 0);
        triple_set((struct Triple *)((u8 *)obj + 0xB4 + i * 12), 0, 0, 0);
        triple_set((struct Triple *)((u8 *)obj + 0x168 + i * 12), 0, 0, 0);
    }
    obj->unk21C = a1;
    obj->unk220 = a2;
    obj->unk224 = a3;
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
struct Phase4Obj *scene_init_kind2(struct Phase4Obj *obj, u8 prio, const void *tag)
{
    s32 i;
    s32 bx;
    s32 bz;
    u32 slots;
    struct GridObj *task;
    u16 *reg;
    s32 ax;
    s32 az;
    s32 *p;
    s32 level;

    task_insert((struct ListNode *)obj, prio, (u8 *)tag);
    obj->cls = (const struct RopeJumpClass *)gClassEaf8;
    timer_init_default((struct Timer *)(&obj->wait));
    timer_set((struct Timer *)(&obj->wait), 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gAnimData, 0), 8, gAnimData, 0, 0x20);
    obj->unk54 = 0;
    obj->state = 0;
    write_var(0x1CD8, 0);
    game_var_write(0x11, 0);
    obj->unk5C = read_var(0x1CDE);
    level = obj->unk5C;
    if (level > 1)
    {
        if (level > 5)
            level = 5;
    }
    else
    {
        level = 1;
    }
    obj->unk5C = level;
    obj->unk60 = level;
    obj->unk68 = 0;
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
    if (gSys.linkMode == 1)
        vram_load_packed(gUnidentifiedDitherStrip082151f9, gUnk_02000080);
    else
        vram_load_packed(gUnidentifiedDitherStrip08215106, gUnk_02000080);
    obj->unk1C = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagList, 0));
    {
        void *window = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindow, 0), 1, 2, 0x17, 0xD);
        u16 winPrio;

        obj->win48 = window;
        winPrio = 0x6E;
        // the window's sound id is cleared, then set
        *(u16 *)((u8 *)window + 0xA2) = 0;
        *(u16 *)((u8 *)window + 0xA2) = winPrio;
    }
    obj->unk44 = tilemap_obj_init(heap_alloc2(0x38, 0, gHeapTagTilemap, 0), 2, 3, 0x1D, 0xE, 0, (u8)0);
    tilemap_write_entry(obj->unk44, 1, 4, 4, 4);
    tilemap_write_entry(obj->unk44, 2, 0x10, 6, 0);
    tilemap_write_entry(obj->unk44, 3, 0x1F, 0x1A, 0);
    tilemap_write_entry(obj->unk44, 4, 0, 0, 0x1F);
    task = heap_alloc2(0x24, 0, gTaskData2, 0);
    task_insert((struct ListNode *)task, 8, (u8 *)gTaskData2);
    task->unk18 = (void *)gClassEb10;
    task->unk20 = 0;
    task->unk1C = 0;
    obj->unk4C = task;
    task->unk14 = obj;
    obj->unk38 = create_obj_group_5005(heap_alloc2(0x10, 0, gHeapTagGroup5005, 0));
    obj->unk3C = obj_clear(heap_alloc2(0x30, 0, gHeapTagCam, 0), 8);
    obj_set_pos(obj->unk3C, 0x800, 0x2000);
    obj_tween_step(obj->unk3C);
    reg = &gUnk_0200000E;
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
    obj->sub30 = (struct Phase4Sub *)obj_create_four_children(heap_alloc2(0x14, 0, gHeapTagFour, 0), obj->unk1C);
    obj->unk34 = create_obj_group_5001(heap_alloc2(0x1C, 0, gHeapTagGroup5001, 0));
    if (obj->flags & 0x20)
    {
        {
            void *list1 = obj->unk1C;
            list_insert(list1, (struct Obj *)(obj->unk28 = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildA, 0), gObjScript08215644)));
        }
        {
            void *list2 = obj->unk1C;
            list_insert(list2, (struct Obj *)(obj->unk2C = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildB, 0), gObjScript08215652)));
        }
        {
            void *list3 = obj->unk1C;
            list_insert(list3, (struct Obj *)(obj->unk20 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildC, 0), 0x1001, gObjScript0821532a)));
        }
        {
            void *list4 = obj->unk1C;
            list_insert(list4, (struct Obj *)(obj->unk24 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildD, 0), 0x1002, gObjScript08215338)));
        }
        obj_set_child_tables(obj, (void *)gObjScript0821535e, (void *)gObjScript0821536a);
    }
    else
    {
        {
            void *list1 = obj->unk1C;
            list_insert(list1, (struct Obj *)(obj->unk28 = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildA, 0), gObjScript08215660)));
        }
        {
            void *list2 = obj->unk1C;
            list_insert(list2, (struct Obj *)(obj->unk2C = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildB, 0), gObjScript0821566e)));
        }
        {
            void *list3 = obj->unk1C;
            list_insert(list3, (struct Obj *)(obj->unk20 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildC, 0), 0x1001, gObjScript08215306)));
        }
        {
            void *list4 = obj->unk1C;
            list_insert(list4, (struct Obj *)(obj->unk24 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildD, 0), 0x1002, gObjScript08215318)));
        }
        obj_set_child_tables(obj, (void *)gObjScript08215346, (void *)gObjScript08215352);
    }
    p = (s32 *)rope_path_init(heap_alloc2(0x238, 0, gHeapTagPath, 0), 0x20, 0xE8, 0x600);
    obj->path40 = (struct GridObj *)p;
    ax = (s32)obj->unk28->unk18;
    az = (s32)obj->unk28->unk20;
    bx = (s32)obj->unk2C->unk18;
    bz = (s32)obj->unk2C->unk20;
    i = 0;
    {
        s32 *pts;
        void *list;
        void *cam;
        struct GridObj *a;

        cam = obj->unk3C;
        list = obj->unk1C;
        pts = p;
        a = obj->unk28;
        for (; i < 15; i++)
        {
            s32 *py;
            u32 y;
            s32 off;

            p[i * 3] = (bx - ax) * i / 14 + ax;
            y = a->unk1C + (u32)a->anchor3C;
            // the y word of point i: +4, then the point's byte offset
            py = pts + 1;
            off = i * 12;
            *(s32 *)((u8 *)py + off) = y - 0x800;
            p[i * 3 + 2] = (bz - az) * i / 14 + az;
        }
        obj_list_update_pos(list, 0, *(u32 *)((u8 *)cam + 0x1C));
    }
    gUnk_02000080[0] = 0;
    reg = (u16 *)&gSys;
    ((struct { u16 unk0; u16 unk2; } *)reg)->unk2 = 0xFFFF;
    return obj;
}

/* Destructor of the jump-rope minigame: saves the levels cleared to var 0x1CDE (and sets tween
 * flag 0x1F4 after more than one), destroys and frees every child object, the windows and the
 * timer, then removes the task (flags bit 0: free it too). */
void obj_end_sequence(struct Phase4Obj *obj, u32 flags)
{
    struct GridObj *path;
    u8 *child;
    struct VtSlot *slot;

    obj->cls = (const struct RopeJumpClass *)gClassEaf8;
    write_var(0x1CDE, (u16)obj->unk5C);
    if (obj->unk5C > 1)
        tween_groups_set_flag_bit(0x1F4, 1);
    path = obj->path40;
    if (path != NULL)
    {
        heap_free(path->path230);
        heap_free_b(path);
    }
    if (obj->unk34 != NULL)
        obj_run_triples_free(obj->unk34, 3);
    child = (u8 *)obj->sub30;
    if (child != NULL)
    {
        /* the child's class at +0x10, its destructor slot at +8 */
        slot = (struct VtSlot *)(*(u8 **)(child + 0x10) + 8);
        ((void (*)(void *, u32))slot->fn)(child + slot->offset, 3);
    }
    if (obj->unk3C != NULL)
        free_if_bit0(obj->unk3C, 3);
    if (obj->unk38 != NULL)
        obj_run_children3_free(obj->unk38, 3);
    child = obj->unk4C;
    if (child != NULL)
    {
        slot = (struct VtSlot *)(*(u8 **)(child + 0x18) + 0x10);
        ((void (*)(void *, u32))slot->fn)(child + slot->offset, 3);
    }
    if (obj->unk44 != NULL)
        obj_free_pair_bufs(obj->unk44, 3);
    if (obj->win48 != NULL)
        window_destroy(obj->win48, 3);
    child = obj->unk1C;
    if (child != NULL)
    {
        slot = (struct VtSlot *)(*(u8 **)(child + 0xC) + 8);
        ((void (*)(void *, u32))slot->fn)(child + slot->offset, 3);
    }
    obj_run_callbacks();
    set_flags_2_3(obj->unk14);
    free_if_bit0_b(&obj->wait, 2);
    task_remove((struct ListNode *)obj, flags);
}

// The jump-rope minigame, one frame: runs the current phase (ROPE_JUMP_PHASE_*), then keeps
// turner B's sprite word 0x14 at twice turner A's and moves the scroll tween's shadow.
void obj_state_machine(struct Phase4Obj *obj)
{
    u32 phase;
    u32 palMaskOffset;
    struct GridSprite *spriteB;
    u16 *blend;

    palMaskOffset = 0x884; // gSys: mask of the palettes to reload
    phase = obj->unk54;
    switch (phase)
    {
    case ROPE_JUMP_PHASE_START:
        *(s32 *)((u8 *)&gSys + palMaskOffset) = -1;
        set_slot_target(0, 4, -1); // song 4 on player slot 0
        obj->unk54 = ROPE_JUMP_PHASE_FADE_IN;
        break;
    case ROPE_JUMP_PHASE_FADE_IN:
        if (timer_tick((struct Timer *)(&obj->wait)) != 0)
            obj->unk54 = ROPE_JUMP_PHASE_MENU;
        else
            obj_copy_end_points((struct GridObj *)obj);
        break;
    case ROPE_JUMP_PHASE_MENU:
        obj_panel_sequence((u8 *)obj);
        break;
    case ROPE_JUMP_PHASE_TUTORIAL:
        obj_key_state_update(obj);
        break;
    case ROPE_JUMP_PHASE_PLAY:
        obj_phase4_step(obj);
        break;
    case ROPE_JUMP_PHASE_PAUSED:
        obj_set_mode_if_flag8((struct GridObj *)obj);
        break;
    case ROPE_JUMP_PHASE_FADE_OUT:
        if (timer_tick((struct Timer *)(&obj->wait)) != 0)
            obj->unk54 = ROPE_JUMP_PHASE_EXIT;
        break;
    case ROPE_JUMP_PHASE_EXIT:
        palette_fill(0);
        slot_reset(0);
        blend = gUnk_02000050;
        *blend = 0; // BLDCNT
        blend += 2;
        *blend = 0; // BLDY
        if (obj != NULL)
            obj->cls->destroy((u8 *)obj + obj->cls->thisOffset, 3);
        return;
    default:
        break;
    }
    spriteB = obj->unk2C->unk10;
    spriteB->unk14 = ((struct GridSprite *)obj->unk28->unk10)->unk14 << 1;
    obj_copy_pos_to_shadow(obj->unk3C);
}
extern void path_step_loop(void);
extern const u8 gObjScript08215556[];
void obj_copy_mode_fields(struct Obj *obj);
u32 obj_script_step(struct BigObj *obj);
void obj_set_child_class_3a04(struct Obj *obj, u32 group, u32 slot);
u8 obj_is_done(struct Obj *obj);
void obj_set_table_fields(struct Obj *obj, void *table);
void obj_list_remove_call(struct ObjList *list, struct Obj *node);
void obj_refresh_triples(struct Obj *obj);
void obj_wait_children_done(struct Obj *obj);

// The current language's text of the LangText at gText + off.
#define LANG_TEXT(off) (((const struct LangText *)(gText + (off)))->text[gSys.lang])

// GridSprite.attr12 bits 1-2: the sprite's drawing mode.
struct Attr12Bits
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

extern const u8 gClassEb58[];
void obj_init_class_38fa(struct Obj *obj, u32 offset);
void obj_set_fields_18(struct Obj *obj, s32 x, s32 y, s32 z);

// Like init_vt_08cdeb58: a class-Eb58 sprite object at (x, y, z).
static inline struct GridObj *panel_sprite_init(struct GridObj *obj, u32 arg, u32 x, s32 y, u32 z)
{
    obj_init_big((struct BigObj *)obj, 2);
    obj->cls = (void *)gClassEb58;
    obj_create_sprite_10((struct Obj *)obj, 2, 0x8004, 0, arg, 1);
    ((struct Attr12Bits *)&((struct GridSprite *)obj->unk10)->attr12)->mode = 1;
    obj_set_fields_18((struct Obj *)obj, x, y, z);
    obj_init_class_38fa((struct Obj *)obj, 0x1E);
    return obj;
}

static inline void phase4_set_tables_20_24(struct Phase4Obj *obj, const void *table_a, const void *table_b)
{
    obj_set_table_fields((struct Obj *)obj->unk20, (void *)table_a);
    obj_set_table_fields((struct Obj *)obj->unk24, (void *)table_b);
}

static inline void phase4_set_tables_28_2c(struct Phase4Obj *obj, const void *table_a, const void *table_b)
{
    obj_set_table_fields((struct Obj *)obj->unk28, (void *)table_a);
    obj_set_table_fields((struct Obj *)obj->unk2C, (void *)table_b);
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
static inline u32 obj_rope_touches(struct Phase4Obj *obj, u32 x, u32 y, u32 z, u32 dist)
{
    struct GridObj *rope = obj->path40;
    u32 args[3];
    u32 r;

    args[0] = x;
    args[1] = y;
    args[2] = z;
    r = ((u32 (*)(void *, u32 *, u32))(*(u32 *)((u8 *)rope + 0x234) + ((u32)path_step_loop - (u32)path_step_main)))(rope, args, dist * dist);
    return (-r | r) >> 31;
}

// obj_step_remove_when_done
static inline void rope_child_step(struct GridObj *obj, void *list)
{
    obj_script_step((struct BigObj *)obj);
    if (((struct GridSprite *)obj->unk10)->attr12 & 0x10)
    {
        if (obj_is_done((struct Obj *)obj))
            obj_list_remove_call(list, (struct Obj *)obj);
    }
}

// One frame of the jump-rope minigame: the rope's ends follow the two turners, the two brothers (Mario
// with A, Luigi with B) are checked against the rope, and the other child objects on the list step.
void obj_update_grid_children(struct Phase4Obj *obj)
{
    s32 mean_x;
    s32 mean_z;
    struct GridObj *child;
    struct GridObj **turners;
    struct GridObj **brothers;
    s32 brother;
    s32 turner;
    struct GridObj *next;

    mean_x = rope_mean_x(obj->path40);
    mean_z = rope_mean_z(obj->path40);
    obj_tween_step(obj->unk3C);

    turners = &obj->unk28;
    for (turner = 0; turner < 2; turner++)
    {
        child = *turners++;
        obj_copy_mode_fields((struct Obj *)child);
        if (obj->flags & ROPE_JUMP_FACE_ROPE)
            obj_set_dir_to_point((u32)obj, child, mean_x, mean_z);
        obj_script_step((struct BigObj *)child);
        obj_update_anim_state(child);
    }

    obj_copy_end_points((struct GridObj *)obj);

    brothers = &obj->unk20;
    for (brother = 0; brother < 2; brother++)
    {
        child = brothers[brother];
        obj_copy_mode_fields((struct Obj *)child);
        if (obj->flags & ROPE_JUMP_FACE_ROPE)
            obj_set_dir_to_point((u32)obj, child, mean_x, mean_z);
        if (!(obj->flags & ROPE_JUMP_NO_HITS)
            && obj_rope_touches(obj, (u32)child->unk18, child->unk1C + (u32)child->anchor3C, (u32)child->unk20, 0x800)
            && child->flags == 0)
        {
            set_slot_value(0x50, -1);
            child->flags = 90;
            child->counter++;
            if (!(obj->flags & ROPE_JUMP_NO_MISS_MARKS))
                obj_set_child_class_3a04(obj->unk34, brother, child->counter);
        }
        if (child->flags != 0)
            child->flags--;
        if (obj->flags & ROPE_JUMP_JUMP_INPUT)
        {
            if (((gUnk_03000374[1] & A_BUTTON) && brother == 0) || ((gUnk_03000374[1] & B_BUTTON) && brother == 1))
            {
                if (obj_is_done((struct Obj *)child))
                    obj_set_table_fields((struct Obj *)child, (void *)gObjScript08215556);
            }
        }
        obj_script_step((struct BigObj *)child);
        obj_refresh_flags((u8 *)child, ((struct AvgSample *)obj->path40)[7].pad[0]);
    }

    for (child = *(struct GridObj **)obj->unk1C; child != NULL; child = next)
    {
        next = child->unk8;
        switch (*(s32 *)child)
        {
        case 3:
        case 4:
        case 5:
        case 6:
            obj_script_step((struct BigObj *)child);
            break;
        case 2:
            rope_child_step(child, obj->unk1C);
            break;
        }
    }
    obj_refresh_triples(obj->unk34);
    obj_wait_children_done(obj->unk38);
    obj_list_update_pos(obj->unk1C, 0, *(u32 *)((u8 *)obj->unk3C + 0x1C));
}

extern const u8 gText[];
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
void obj_set_table_44(struct Obj *obj, void *table);
void obj_start_tween_len(struct TweenObj *obj, u32 x, u32 y);
/* Panel text sequence: each state draws one line of the panel text at its position (A or B side),
   starts the tweens and sprite fades for that line, and waits for them before the next state.
   Case 0 spawns the two panel sprites when the flag asks for them. */
void obj_panel_sequence(u8 *p)
{
    struct Phase4Obj *obj = (struct Phase4Obj *)p;
    s32 textA[2];
    u32 flagA;
    s32 textB[2];
    u32 flagB;

    obj_update_grid_children(obj);
    if (obj->flags & 0x20)
    {
        textA[0] = ((s16 *)obj->unk28->unk10)[0] + 0x10;
        flagA = 0x10;
    }
    else
    {
        textA[0] = ((s16 *)obj->unk28->unk10)[0] - 0x10;
        flagA = 0x110;
    }
    textA[1] = ((s16 *)obj->unk28->unk10)[1] - 0x18;
    textB[0] = ((s16 *)obj->unk2C->unk10)[0];
    textB[1] = ((s16 *)obj->unk2C->unk10)[1] - 0x20;
    flagB = 0;

    switch (obj->state)
    {
    case 0:
    {
        s32 busy = obj_flush_anim(obj->win48);

        if (busy != 0)
            break;
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        obj->flags &= ~1;
        if (obj->flags & 0x40)
        {
            void *list;
            void *list2;

            list = obj->unk1C;
            list_insert(list, (struct Obj *)panel_sprite_init(heap_alloc2(0x6C, 1, gHeapTagPanelSprite, 0), busy,
                (u32)obj->unk20->unk18, obj->unk20->unk1C - 0x2000, (u32)obj->unk20->unk20));
            list2 = obj->unk1C;
            list_insert(list2, (struct Obj *)panel_sprite_init(heap_alloc2(0x6C, 1, gHeapTagPanelSprite, 0), busy,
                (u32)obj->unk24->unk18, obj->unk24->unk1C - 0x2000, (u32)obj->unk24->unk20));
            obj_init_class_38fa((struct Obj *)obj->unk20, 0x3C);
            obj->state = 8;
            break;
        }
        switch (obj->unk5C)
        {
        case 1:
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C8B0), textB[0], textB[1], flagB);
            if (obj->flags & 0x80)
            {
                obj->flags &= ~0x80;
                ((s32 *)obj->win48)[0x68 / 4] = ((s32 *)obj->win48)[0x6C / 4] = 2;
            }
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 2:
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C8C4), textB[0], textB[1], flagB);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 3:
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C8D8), textB[0], textB[1], flagB);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 4:
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C8EC), textB[0], textB[1], flagB);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 5:
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C900), textB[0], textB[1], flagB);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 0xE;
            break;
        default:
            obj->state = 5;
            break;
        }
        break;
    }
    case 8:
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C040), textB[0], textB[1], flagB);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->state = 9;
        break;
    case 9:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C054), textA[0], textA[1], flagA);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 10;
        break;
    case 10:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C07C), textB[0], textB[1], flagB);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj_init_class_38fa((struct Obj *)obj->unk20, 0x3C);
        obj_init_class_38fa((struct Obj *)obj->unk24, 0x3C);
        obj_set_table_44((struct Obj *)obj->unk20, (void *)gObjScript08215562);
        obj_set_table_44((struct Obj *)obj->unk24, (void *)gObjScript08215588);
        obj->state = 0xB;
        break;
    case 0xB:
    {
        s32 busy = obj_flush_anim(obj->win48);

        if (busy != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C090), textA[0], textA[1], flagA);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->flags &= ~0x40;
        obj->state = busy;
        break;
    }
    case 0xC:
    {
        s32 answer = obj_flush_anim(obj->win48);

        switch (answer)
        {
        case 1:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->state = answer;
            break;
        case 2:
        case 999:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->state = 5;
            break;
        case 3:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript082155f2, gObjScript08215618);
            obj->flags |= 2;
            obj->state = 2;
            break;
        }
        break;
    }
    case 2:
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C0A4), textA[0], textA[1], flagA);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 3;
        break;
    case 3:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C0B8), textB[0], textB[1], flagB);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->state = 4;
        break;
    case 4:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C0CC), textA[0], textA[1], flagA);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 1;
        break;
    case 1:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        if (!obj_is_done((struct Obj *)obj->unk20))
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
        obj_start_tween_len(obj->unk3C, 0x800, 0x3400);
        obj->flags |= 1;
        obj_release_and_flush(obj->win48, 0);
        if (obj->flags & 2)
            obj->unk54 = 3;
        else
            obj->unk54 = 4;
        obj->state = 0;
        break;
    case 5:
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C1E4), textA[0], textA[1], flagA);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 6;
        break;
    case 6:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        if (obj->flags & 0x20)
            phase4_set_tables_20_24(obj, gObjScript08215536, gObjScript08215546);
        else
            phase4_set_tables_20_24(obj, gObjScript08215516, gObjScript08215526);
        obj->state = 7;
        break;
    case 7:
        if (obj_is_done((struct Obj *)obj->unk20))
        {
            timer_set((struct Timer *)(&obj->wait), 0x20);
            anim_task_start(heap_alloc2(0x24, 0, gAnimData, 0), 8, gAnimData, 1, 0x20);
            obj->unk54 = 6;
        }
        break;
    case 0xE:
        switch (obj->unk60 = obj_flush_anim(obj->win48))
        {
        case 1:
        case 2:
        case 3:
        case 4:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->state = 1;
            break;
        case 5:
        case 999:
            obj->unk60 = 5;
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->state = 0xF;
            break;
        }
        break;
    case 0xF:
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C914), textB[0], textB[1], flagA);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->state = 0xC;
        break;
    }
    update_obj_list();
}
extern const s8 gDirTab[];
extern const u8 gLoadRecordIds[];
extern const u8 gObjScript08216806[];
extern const u32 gPhase4ChildETable[];
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
extern void path_step_main_routine(void);

u32 arc_tan2(s32 x, s32 y);

struct RopePath
{
    struct RopePoint pts[15];
};


extern struct ObjLists gUnk_0203FFB8;

struct SpriteAttrBits
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

// A group of five objects: two ends (objA, objB) on either side of a middle one (objC),
// and two followers (objD, objE) that copy the ends' positions.
struct GridGroup
{
    struct GridObj *objA;
    struct GridObj *objB;
    struct GridObj *objC;
    struct GridObj *objD;
    struct GridObj *objE;
    s32 centerX;
    s32 centerY;
    s32 centerZ;
    s32 unk20[3];
    s32 angle;
    s32 dirZ; // the ends lie at center -/+ 18 * (dirX, -dirZ)
    s32 dirX;
    s32 endAX;
    u8 filler3C[0x40 - 0x3C];
    s32 endAZ;
    s32 endBX;
    u8 filler48[0x4C - 0x48];
    s32 endBZ;
    s32 unk50;
    s32 unk54;
    s32 unk58;
    s32 unk5C;
};

// What obj_flush_anim returns once the player has answered the yes/no question.
#define ANSWER_YES      1
#define ANSWER_NO       2
#define ANSWER_CANCEL   999

struct TextPos
{
    s32 x;
    s32 y;
};
extern const void *const gPhase4ChildCTable[];
extern const void *const gPhase4ChildDTable[];

#define PHASE4_TABLE(off) ((const u32 *)(gText + (off)))


// Draws the current language's entry of a text table at pos.
static inline void win_draw_lang_text_pos(void *win, const u32 *table, struct TextPos pos)
{ win_draw_text(win, (u8 *)table[gSys.lang], pos.x, pos.y, 0); }

static inline void child_reset_flags(struct GridObj *obj)
{
    obj->flags = 0;
    obj->counter = 0;
}

static inline void phase4_child_setup(struct Phase4Sub *sub, u32 arg)
{
    u32 idx = arg;

    obj_set_table_fields((struct Obj *)sub->unk8, (void *)gPhase4ChildETable[idx - 2]);
    idx -= 2;
    obj_load_record(sub->unkC->unk10, gLoadRecordIds[idx], -1, 0, 0);
    obj_update_sprites((struct Obj *)sub->unkC);
    obj_set_table_fields((struct Obj *)sub->unkC, (void *)gObjScript08216806);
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
 * counter of the brother who jumped) before the tutorial ends with obj->unk54 = 2 (ROPE_JUMP_PHASE_MENU).
 * Each text is drawn at the turner it belongs to. */
void obj_key_state_update(struct Phase4Obj *obj)
{
    u16 *keys = gUnk_03000374;
    s32 turner_a_pos[2];
    s32 turner_b_pos[2];

    obj_update_grid_children(obj);
    turner_a_pos[0] = ((s16 *)obj->unk28->unk10)[0];
    turner_a_pos[1] = ((s16 *)obj->unk28->unk10)[1] - 0x20;
    turner_b_pos[0] = ((s16 *)obj->unk2C->unk10)[0];
    turner_b_pos[1] = ((s16 *)obj->unk2C->unk10)[1] - 0x10;
    switch (obj->state)
    {
    case 0:
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        obj->state = 1;
        obj->flags &= ~0x12;
        break;
    case 1:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C0E0), turner_a_pos[0], turner_a_pos[1], 1);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->flags &= ~1;
        obj->state = 2;
        break;
    case 2:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_slide_setup(obj->win48, 0, 0, 10);
        obj->state = 3;
        break;
    case 3:
        if (!obj_slide_advance(obj->win48))
            break;
        if (keys[1] & 1)
        {
            obj_set_table_fields((struct Obj *)obj->unk20, (void *)gObjScript08215556);
            obj->state = 4;
        }
        else if (keys[1] & 2)
        {
            obj_set_table_fields((struct Obj *)obj->unk24, (void *)gObjScript08215556);
            obj->state = 5;
        }
        break;
    case 4:
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C0F4), turner_b_pos[0], turner_b_pos[1], 1);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->state = 6;
        break;
    case 5:
        if (!obj_is_done((struct Obj *)obj->unk24))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C108), turner_b_pos[0], turner_b_pos[1], 2);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->state = 1;
        break;
    case 6:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C11C), turner_a_pos[0], turner_a_pos[1], 2);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 7;
        break;
    case 7:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_slide_setup(obj->win48, 0xF0, 0, 10);
        obj->state = 8;
        break;
    case 8:
        if (!obj_slide_advance(obj->win48))
            break;
        if (keys[1] & 2)
        {
            obj_set_table_fields((struct Obj *)obj->unk24, (void *)gObjScript08215556);
            obj->state = 9;
        }
        else if (keys[1] & 1)
        {
            obj_set_table_fields((struct Obj *)obj->unk20, (void *)gObjScript08215556);
            obj->state = 10;
        }
        break;
    case 9:
        if (!obj_is_done((struct Obj *)obj->unk24))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C0F4), turner_b_pos[0], turner_b_pos[1], 2);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->state = 11;
        break;
    case 10:
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C130), turner_b_pos[0], turner_b_pos[1], 1);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->state = 6;
        break;
    case 11:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C144), turner_a_pos[0], turner_a_pos[1], 1);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 12;
        break;
    case 12:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        phase4_set_tables_28_2c(obj, gObjScript082157d6, gObjScript082157d6);
        obj->flags |= 0xD;
        obj->state = 13;
        break;
    case 13:
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        obj->flags &= ~5;
        if (obj->unk20->counter != 0)
        {
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 1);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 12;
        }
        else
        {
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 1);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 14;
        }
        child_reset_flags(obj->unk20);
        break;
    case 14:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C158), turner_a_pos[0], turner_a_pos[1], 2);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 15;
        break;
    case 15:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        phase4_set_tables_28_2c(obj, gObjScript08215814, gObjScript08215814);
        obj->flags |= 5;
        obj->state = 16;
        break;
    case 16:
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        obj->flags &= ~5;
        if (obj->unk24->counter != 0)
        {
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 2);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 15;
        }
        else
        {
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 2);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 17;
        }
        child_reset_flags(obj->unk24);
        break;
    case 17:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C194), turner_a_pos[0], turner_a_pos[1], 0);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 18;
        break;
    case 18:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        phase4_set_tables_28_2c(obj, gObjScript08215852, gObjScript08215852);
        obj->flags |= 5;
        obj->state = 19;
        break;
    case 19:
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        obj->flags &= ~0xD;
        if (obj->unk20->counter != 0 || obj->unk24->counter != 0)
        {
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 0);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 18;
        }
        else
        {
            win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 0);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 20;
        }
        child_reset_flags(obj->unk20);
        child_reset_flags(obj->unk24);
        break;
    case 20:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, (u8 *)LANG_TEXT(0x11C1A8), turner_a_pos[0], turner_a_pos[1], 0);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 21;
        break;
    case 21:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        obj_start_tween_len(obj->unk3C, 0x800, 0x2000);
        obj->flags = (obj->flags | 0x11) & ~2;
        phase4_set_tables_20_24(obj, gObjScript0821549c, gObjScript082154cc);
        phase4_set_tables_28_2c(obj, gObjScript08215742, gObjScript08215782);
        obj->state = 22;
        break;
    case 22:
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        obj->unk54 = 2;
        obj->state = 0;
        break;
    }
    update_obj_list();
}

// Phase 4 of the jump-rope minigame, one frame: plays the chosen level (unk60) until the
// brothers clear it or one of them misses three times, then shows the result or asks whether
// to try again, and goes back to the menu (phase 2).
void obj_phase4_step(struct Phase4Obj *obj)
{
    struct TextPos aboveTurnerA;
    struct TextPos aboveTurnerB;

    aboveTurnerA.x = ((s16 *)obj->unk28->unk10)[0];
    aboveTurnerA.y = ((s16 *)obj->unk28->unk10)[1] - 0x18;
    aboveTurnerB.x = ((s16 *)obj->unk2C->unk10)[0];
    aboveTurnerB.y = ((s16 *)obj->unk2C->unk10)[1] - 0x10;
    obj_update_grid_children(obj);

    // A third miss by either brother stops the rope.
    if (!(obj->flags & ROPE_JUMP_NO_HITS)
        && (obj->unk20->counter > ROPE_JUMP_MAX_MISSES || obj->unk24->counter > ROPE_JUMP_MAX_MISSES))
    {
        set_slot_value(0x76, -1);
        phase4_set_tables_28_2c(obj, gObjScript082157b6, gObjScript082157c6);
        obj_set_table_fields((struct Obj *)obj->sub30->unk4, (void *)gObjScript082165c0);
        obj->flags = (obj->flags & ~ROPE_JUMP_JUMP_INPUT) | ROPE_JUMP_NO_HITS;
        obj->state = 3;
    }

    switch (obj->state)
    {
    case 0: // turners ready: show the level banner and the miss marks
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        obj->flags &= ~ROPE_JUMP_NO_HITS;
        obj_init_pair(obj->unk38, obj->unk60);
        init_obj_table_classes(obj->unk34);
        obj->state = 1;
        break;
    case 1: // start swinging the level's rope pattern
        if (!obj_triples_done(obj->unk34))
            break;
        if (obj->unk60 == ROPE_JUMP_LEVELS)
        {
            phase4_set_tables_28_2c(obj, gObjScript08215896, gObjScript08215a94);
            obj_set_table_fields((struct Obj *)obj->sub30->unk4, (void *)gObjScript082165b4);
            obj->unk64 = 0;
        }
        else
        {
            phase4_set_tables_28_2c(obj, gPhase4ChildCTable[obj->unk60 - 1], gPhase4ChildDTable[obj->unk60 - 1]);
            obj_set_table_fields((struct Obj *)obj->sub30->unk4, (void *)gObjScript082165a8);
        }
        obj->flags |= ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE;
        obj->state = 2;
        break;
    case 2: // pattern over: level 5 goes on to its next pattern, otherwise the level is cleared
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        if (obj->unk60 == ROPE_JUMP_LEVELS)
        {
            if (++obj->unk64 >= ROPE_JUMP_FINAL_PATTERNS)
            {
                win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
                obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
                obj->flags &= ~(ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE);
                obj->state = 9;
            }
            else
            {
                phase4_set_tables_28_2c(obj, gPhase4ChildCTable[obj->unk64], gPhase4ChildDTable[obj->unk64]);
                obj->state = 2;
            }
        }
        else
        {
            s32 cleared;

            win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
            obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
            cleared = obj->unk5C + 1;
            if (cleared > 1)
            {
                if (cleared > ROPE_JUMP_LEVELS)
                    cleared = ROPE_JUMP_LEVELS;
            }
            else
            {
                cleared = 1;
            }
            obj->unk5C = cleared;
            obj->flags &= ~(ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE);
            obj->state = 9;
        }
        break;
    case 3: // third miss: turner B comments, then the misses are reset
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C1BC), aboveTurnerB);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        child_reset_flags(obj->unk20);
        child_reset_flags(obj->unk24);
        obj->state = 4;
        break;
    case 4: // turner A asks whether to try again
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C89C), aboveTurnerA);
        obj_set_table_fields((struct Obj *)obj->unk28, (void *)gObjScript0821567c);
        obj->state = 5;
        break;
    case 5: // the answer
        switch (obj_flush_anim(obj->win48))
        {
        case ANSWER_YES:
            obj_release_and_flush(obj->win48, 0);
            obj_init_triples_class(obj->unk34);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->state = 6;
            break;
        case ANSWER_NO:
        case ANSWER_CANCEL:
            obj_release_and_flush(obj->win48, 0);
            obj_init_triples_class(obj->unk34);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->state = 7;
            break;
        }
        break;
    case 6: // once the brothers are in place, the level starts over (unless the phase changed)
        if (!obj_is_done((struct Obj *)obj->unk20))
            break;
        obj->state = 0;
        break;
    case 7: // gave up: everyone walks back and the view scrolls
        if (!obj_is_done((struct Obj *)obj->unk20))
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
        obj_start_tween_len(obj->unk3C, 0x800, 0x2000);
        obj->flags &= ~ROPE_JUMP_FACE_ROPE;
        obj->state = 8;
        break;
    case 8: // turner B's parting words, then back to the menu
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C1F8), aboveTurnerB);
        obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
        obj->flags &= ~ROPE_JUMP_ROPE_FOLLOWS;
        obj->unk54 = 2;
        obj->state = 6;
        break;
    case 9: // cleared: show the clear banner
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        obj_init_single(obj->unk38);
        obj_start_tween_len(obj->unk3C, 0x800, 0);
        obj->state = 10;
        break;
    case 10: // score the try, then save the level and the score
    {
        s32 score;

        if (!obj_slot0_is_empty(obj->unk38))
            break;
        phase4_set_tables_20_24(obj, gObjScript0821563e, gObjScript0821563e);
        score = 6 - obj->unk24->counter;
        score -= obj->unk20->counter;
        obj->unk68 = score;
        phase4_child_setup(obj->sub30, obj->unk68);
        write_var(0x1CD8, obj->unk60);
        game_var_write(0x11, obj->unk68);
        obj->state = 11;
        break;
    }
    case 11: // everyone walks back while the rope swings on
        if (!obj_is_done((struct Obj *)obj->sub30->unk8))
            break;
        obj_start_tween_len(obj->unk3C, 0x800, 0x2000);
        obj->flags |= ROPE_JUMP_ROPE_FOLLOWS | ROPE_JUMP_NO_HITS;
        phase4_set_tables_20_24(obj, gObjScript08215422, gObjScript0821546c);
        phase4_set_tables_28_2c(obj, gObjScript082156ce, gObjScript0821570e);
        obj->state = 12;
        break;
    case 12: // back to the menu, after one more text from turner B if flagged
        if (!obj_is_done((struct Obj *)obj->unk28))
            break;
        if (obj->flags & ROPE_JUMP_ALT_ENDING)
        {
            win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C2FC), aboveTurnerB);
            obj_set_table_fields((struct Obj *)obj->unk2C, (void *)gObjScript0821567c);
            obj->state = 13;
        }
        else
        {
            obj->unk54 = 2;
            obj->state = 6;
        }
        obj->flags &= ~ROPE_JUMP_ALT_ENDING;
        break;
    case 13:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        obj->unk54 = 2;
        obj->state = 6;
        break;
    }
    update_obj_list();
}

/* Redraws the rope's grid lines when the object's flag bit 0 is set: the rope's 14 segments in the x/z plane,
 * then in the x/(y+z) plane, all centred on the rope's average point. The grid child draws each line. */
void grid_lines_obj_draw_grid(void *obj)
{
    struct GridObj *self = obj;
    struct RopePath *rope;
    s32 anchorZ;
    s32 sumX;
    s32 sumY;
    s32 i;
    s32 args[4];

    anchorZ = ((s32 *)self->anchor3C)[1];
    if ((*(u32 *)&self->flags & 1) != 0)
    {
        obj_clear_buffer(self->grid44);
        sumY = 0;
        sumX = 0;
        rope = self->points40;
        for (i = 0; i < 15; i++)
        {
            sumX += rope->pts[i].x;
            sumY += rope->pts[i].y + rope->pts[i].z;
        }
        sumX = (-MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumX, 15) >> 8) + 0x40;
        sumY = ((anchorZ - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumY, 15)) >> 8) + 0x40;
        obj_set_offset(self->grid44, sumX, sumY);
        for (i = 0; i < 14;)
        {
            struct RopePath *line = self->points40;
            s32 next;

            args[0] = sumX + (line->pts[i].x >> 8);
            args[1] = ((line->pts[i].z - anchorZ) >> 8) + sumY;
            next = i + 1;
            args[2] = sumX + (line->pts[next].x >> 8);
            args[3] = ((line->pts[next].z - anchorZ) >> 8) + sumY;
            obj_child_ram_call(self->grid44, (u32)args, 1);
            i = next;
        }
        for (i = 0; i < 14;)
        {
            struct RopePath *line = self->points40;
            s32 next;

            args[0] = sumX + (line->pts[i].x >> 8);
            args[1] = ((line->pts[i].y + line->pts[i].z - anchorZ) >> 8) + sumY;
            next = i + 1;
            args[2] = sumX + (line->pts[next].x >> 8);
            args[3] = ((line->pts[next].y + line->pts[next].z - anchorZ) >> 8) + sumY;
            obj_child_ram_call(self->grid44, (u32)args, (i & 2) ? 2 : 3);
            i = next;
        }
        obj_upload_tiles(self->grid44);
    }
}

/* Per-frame update of the object lists: runs the list pass, then the update routine on the root list
 * (its second part at +0xA14), builds the OAM entries, and draws the grid lines of obj's child. */
void obj_frame_update(struct GridObj *obj)
{
    struct GridObj *child = obj->unk14;
    u32 root;
    u32 (**listFn)();

    obj_list_pass_0a8c();
    listFn = &gUnk_03000D48;
    root = gUnk_0203FFB8.root;
    (*listFn)((void *)root, (void *)(root + 0xA14));
    gSys.oamCur = (u16 *)gUnk_03000D4C((void *)gUnk_0203FFB8.root, gSys.oamCur);
    grid_lines_obj_draw_grid(child);
}

/* Turns obj to face the point (x, y): the angle from obj's position to it, cut into eight
 * sectors, gives the direction in dir52 (gDirTab maps the sector to a direction). */
void obj_set_dir_to_point(u32 unused0, struct GridObj *obj, s32 x, s32 y)
{
    s32 dx = (s32)((u32)((s32)obj->unk18 - x) << 8) >> 16;
    s32 dy = (s32)((u32)((s32)obj->unk20 - y) << 8) >> 16;
    u32 angle = (u16)arc_tan2(dx, dy);
    u32 sector = (angle + 0x1000) >> 13;
    obj->dir52 = gDirTab[sector];
}

// Copies the path's two end points into obj->points40: the start at [0..2], the end at [42..44],
// each as x, y (its anchor added, minus 0x800) and z. Then calls the path's step routine on the table.
void obj_copy_end_points(struct GridObj *obj)
{
    struct GridObj *start;
    struct GridObj *end;
    u32 *points;
    u32 startX;
    u32 startY;
    u32 startZ;
    u32 endX;
    u32 endY;
    u32 endZ;
    u32 yBias;

    if ((*(u32 *)&obj->flags & 1) != 0)
    {
        start = obj->unk28;
        startX = (u32)start->unk18;
        startY = (u32)start->unk1C + (u32)start->anchor3C;
        startZ = (u32)start->unk20;
        points = obj->points40;
        yBias = 0xFFFFF800;
        startY = startY + yBias;
        points[0] = startX;
        points[1] = startY;
        points[2] = startZ;
        end = obj->unk2C;
        endX = (u32)end->unk18;
        endY = (u32)end->unk1C + (u32)end->anchor3C;
        endZ = (u32)end->unk20;
        endY = endY + yBias;
        points[42] = endX;
        points[43] = endY;
        points[44] = endZ;
        ((void (*)(void *))(*(u32 *)((u8 *)points + 0x234) + ((u32)path_step_main_routine - (u32)path_step_main)))(points);
    }
}

/* Paused jump-rope game: when START (bit 3 of gSys.rawKeysPressed) is pressed, the phase
 * (unk54) goes back to ROPE_JUMP_PHASE_PLAY. */
void obj_set_mode_if_flag8(struct GridObj *obj)
{
    if (gSys.keys[0].pressed & 8)
    {
        *(u32 *)&obj->unk54 = ROPE_JUMP_PHASE_PLAY;
    }
}

/* Gives the two rope turners (unk28 = turner A, unk2C = turner B) their script tables. */
void obj_set_child_tables_28_2c(struct GridObj *obj, void *table_a, void *table_b)
{
    obj_set_table_fields(obj->unk28, table_a);
    obj_set_table_fields(obj->unk2C, table_b);
}

/* Gives the two brothers their script tables: Mario (unk20, jumps with A) and Luigi (unk24, jumps with B). */
void obj_set_child_tables(struct Phase4Obj *obj, void *mario_table, void *luigi_table)
{
    obj_set_table_fields((struct Obj *)obj->unk20, mario_table);
    obj_set_table_fields((struct Obj *)obj->unk24, luigi_table);
}

// Shows a try's score: sub->unk8 gets the score's table (gPhase4ChildETable), sub->unkC the score's sprite record
// (gLoadRecordIds); both are indexed by score - 2. Then sub->unkC gets its script.
void obj_phase4_child_setup(struct Phase4Sub *sub, u32 score)
{
    u32 idx = score;

    obj_set_table_fields((struct Obj *)sub->unk8, (void *)gPhase4ChildETable[idx - 2]);
    idx -= 2;
    obj_load_record(sub->unkC->unk10, gLoadRecordIds[idx], -1, 0, 0);
    obj_update_sprites((struct Obj *)sub->unkC);
    obj_set_table_fields((struct Obj *)sub->unkC, (void *)gObjScript08216806);
}

/* Sets the object's class (unk10) to gClassEb28, then frees the object when free_flag bit 0 is set. */
void obj_class_eb28_free(struct GridObj *obj, u32 free_flag)
{
    obj->unk10 = (void *)gClassEb28;
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}

/* Destroy handler for the gClassEb38 class (the rope turner): sets the class again, then destroys the
 * object's sprites (flags as in obj_destroy_sprites). */
void obj_class_eb38_destroy(struct GridObj *obj, u32 flags)
{
    obj->cls = (void *)gClassEb38;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

/* Sets up a rope turner object at (x, y): a one-sprite big object with the gClassEb38 class, a
 * sprite from bank 4 and one from bank 0, its table script, and its first animation state. */
struct GridObj *init_vt_08cdeb38(struct GridObj *obj, const void *table, u32 x, u32 y)
{
    obj_init_big((struct BigObj *)obj, 1);
    obj->cls = (void *)gClassEb38;
    obj_create_sprite_10((struct Obj *)obj, 4, 0x5001, 0, 0, 3);
    obj_create_sprite_14((struct Obj *)obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init((struct Obj *)obj, table);
    obj_update_anim_state(obj);
    return obj;
}

/* Clears the object's flags and its counter, so it starts from an idle state. */
void obj_reset_flags(struct GridObj *obj)
{
    obj->flags = 0;
    obj->counter = 0;
}

/* Switches a grid object to the class-EB48 table, then destroys its sprites (flags as in obj_destroy_sprites). */
void obj_class_eb48_destroy(struct GridObj *obj, u32 flags)
{
    obj->cls = (void *)gClassEb48;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

/* Initialises a grid object as the one with class gClassEb48: base init, flags reset, two sprite components (the
   second with scale 0x1000), its table set up from a2, the shared frame-offset table attached, and flags refreshed. */
struct GridObj *init_vt_08cdeb48(struct GridObj *obj, u32 a1, const void *a2, u32 a3)
{
    obj_init_big((struct BigObj *)obj, 0);
    obj->cls = (void *)gClassEb48;
    obj_reset_flags(obj);
    obj_create_sprite_10((struct Obj *)obj, 0, a1, 1, 0, 2);
    obj_create_sprite_14((struct Obj *)obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init((struct Obj *)obj, a2);
    obj_set_frame_table((struct Obj *)obj, (void *)gFrameRecordOffsets);
    obj_refresh_flags((u8 *)obj, 0);
    return obj;
}

/* Runs the object's script step. Once its sprite has flag 0x10 set and the object is done, removes it
   from `list`. */
void obj_step_remove_when_done(struct GridObj *obj, struct ObjList *list)
{
    obj_script_step((struct BigObj *)obj);
    if (((struct GridSprite *)obj->unk10)->attr12 & 0x10)
    {
        if (obj_is_done((struct Obj *)obj))
        {
            obj_list_remove_call(list, (struct Obj *)obj);
        }
    }
}

/* Gives a grid object the gClassEb58 panel class and destroys its sprites (flags as in obj_destroy_sprites). */
void obj_class_eb58_destroy(struct GridObj *obj, u32 flags)
{
    obj->cls = (void *)gClassEb58;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

/* Initialises a grid object as a panel sprite (class gClassEb58): base init, a sprite with animation
   anim in bank 2 that is set to mode 1, its position x, y, z, and the 0x1E class setup. */
struct GridObj *init_vt_08cdeb58(struct GridObj *obj, u32 anim, u32 x, u32 y, u32 z)
{
    obj_init_big((struct BigObj *)obj, 2);
    obj->cls = (void *)gClassEb58;
    obj_create_sprite_10((struct Obj *)obj, 2, 0x8004, 0, anim, 1);
    ((struct SpriteModeBits *)&((struct GridSprite *)obj->unk10)->attr12)->mode = 1;
    obj_set_fields_18((struct Obj *)obj, x, y, z);
    obj_init_class_38fa((struct Obj *)obj, 0x1E);
    return obj;
}

/* Mean of the rope's 15 z values. The points are struct RopePoint (x, y, z), so the
 * z at offset 8 of each 12-byte point is read from obj + 8 with a stride of 12. */
s32 avg_fields_sdiv15_a(void *rope)
{
    s32 sum = 0;
    struct AvgSample *samples = (struct AvgSample *)((u8 *)rope + 8);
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
    struct AvgSample *points = (struct AvgSample *)rope;
    s32 i;

    for (i = 0; i < 15; i++)
        sum += points[i].v;
    return sum / 15;
}

/* Runs the path's copy of path_step_loop on the point (x, y, z), with the squared distance dist * dist
 * as its limit. Returns 1 if the loop reports a hit (nonzero), 0 otherwise. */
u32 path_step_loop_call(struct GridObj *obj, u32 x, u32 y, u32 z, u32 dist)
{
    u32 args[3];
    u32 r;

    args[0] = x;
    args[1] = y;
    args[2] = z;
    r = ((u32 (*)(void *, u32 *, u32))(*(u32 *)((u8 *)obj + 0x234) + ((u32)path_step_loop - (u32)path_step_main)))(obj, args, dist * dist);
    return (-r | r) >> 31;
}

/* Runs the path's step routine: path_step_main_routine, reached through the code copy whose base is stored at
   path234, called with the path object. */
void path_step_main_call(struct GridObj *obj)
{
    ((void (*)(void *))(*(u32 *)((u8 *)obj + 0x234) + ((u32)path_step_main_routine - (u32)path_step_main)))(obj);
}

/* Frees the path's copied path_step_main block (path230); when bit 0 of free_flag is set, also frees the object itself. */
void path_free(struct GridObj *obj, u32 free_flag)
{
    heap_free(obj->path230);
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}
/* Allocates the path's copy of path_step_main (4-byte aligned) and clears its 15 entries in
 * three tables; a1..a3 are stored at unk21C..unk224. */
struct GridObj *path_init(struct GridObj *obj, u32 a1, u32 a2, u32 a3)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *block;
    u32 code_start;
    s32 i;

    block = heap_alloc_raw(0, size + 3, gHeapTagRaw);
    obj->path230 = block;
    code_start = ((u32)block + 3) & ~3;
    cpu_set(path_step_main, (void *)code_start, ((size / 4) & 0x1FFFFF) | 0x4000000);
    obj->path234 = (void *)code_start;
    for (i = 0; i < 15; i++)
    {
        triple_set((struct Triple *)((u8 *)obj + i * 12), 0, 0, 0);
        triple_set((struct Triple *)((u8 *)obj + 0xB4 + i * 12), 0, 0, 0);
        triple_set((struct Triple *)((u8 *)obj + 0x168 + i * 12), 0, 0, 0);
    }
    obj->unk21C = a1;
    obj->unk220 = a2;
    obj->unk224 = a3;
    return obj;
}

/* Sets the object's class to gClassEb10 and removes it from the task list (flags: the list kind task_remove takes). */
void obj_remove_task_eb10(struct GridObj *obj, u32 flags)
{
    obj->unk18 = (void *)gClassEb10;
    task_remove((struct ListNode *)obj, flags);
}

/* Inserts obj as a task of the given kind, then sets its class to gClassEb10 and clears unk20 and unk1C. */
struct GridObj *init_vt_08cdeb10(struct GridObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->unk18 = (void *)gClassEb10;
    obj->unk20 = 0;
    obj->unk1C = 0;
    return obj;
}

extern const u8 gClassEbc8[];

static inline struct GridObj *grid_ebc8_init(struct GridObj *obj, u32 kind, s32 scale, u32 index)
{
    ((void *(*)(void *, u32))obj_init_big)(obj, kind);
    obj->cls = (void *)gClassEbc8;
    obj->flags = 0;
    obj->counter = 0;
    obj->unk70 = index;
    obj->offY = 0;
    obj->offX = 0x100;
    obj->scale = scale;
    return obj;
}

/* Places one child of an object group: at the group's center (x, y, z) moved by the child's
   (-offX, +offY) times its scale, with its sprite turned to angle (a byte, stored as angle << 8).
   While the child's counter runs down it plays animation anim + 1 (mode 4) and blinks, hidden
   every other 2 frames, and is shown again once the counter ends. Otherwise, when mode differs
   from mode58, it plays animation anim (in mode 0 with bit 4 of the sprite's attr12 set). */
void obj_place_child(struct GridObj *obj, u32 mode, u32 angle, s32 *center, u32 anim)
{
    s32 scale = obj->scale;
    s32 left;
    u32 angle_byte;

    obj->unk18 = (void *)(center[0] - scale * obj->offX);
    obj->unk20 = (void *)(center[2] + scale * obj->offY);
    angle_byte = angle & 0xFF;
    ((struct GridSprite *)obj->unk10)->word0C = angle_byte << 8;
    if ((s16)obj->counter != 0)
    {
        if (obj->mode56 != 4)
        {
            obj->mode56 = 4;
            obj_load_record(obj->unk10, anim + 1, 0, 0, 0);
        }
        // blink: hidden while bit 1 of the counter is set
        if (((s32)((u32)obj->counter << 16) >> 17) & 1)
        {
            obj_release_sprites((struct Obj *)obj);
        }
        else
        {
            obj_update_sprites((struct Obj *)obj);
        }
        left = obj->counter - 1;
        obj->counter = left;
        if ((s32)((u32)left << 16) <= 0)
        {
            obj->counter = 0;
            obj_update_sprites((struct Obj *)obj);
        }
    }
    else if (mode != obj->mode58)
    {
        obj_load_record(obj->unk10, anim, 0, 0, 0);
        obj->mode56 = mode;
        if (mode == 0)
        {
            u8 attr = ((struct GridSprite *)obj->unk10)->attr12;

            ((struct GridSprite *)obj->unk10)->attr12 = attr | 0x10;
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
struct GridGroup *create_obj_group_main(struct GridGroup *group, void *objList, s32 x, s32 y, s32 z)
{
    const u8 *followerTag = gHeapTagGridObjDe;

    group->unk50 = 1;
    group->dirZ = 0;
    group->angle = 0;
    group->dirX = 0x100;
    triple_set((struct Triple *)(&group->centerX), x, y, z);
    triple_set((struct Triple *)group->unk20, 0, 0, 0);
    triple_set((struct Triple *)(&group->endAX), 0, 0, 0);
    triple_set((struct Triple *)(&group->endBX), 0, 0, 0);
    group->unk54 = 0;
    group->unk58 = 0;
    do
    {
        group->unk5C = 0x10;
        group->objA = grid_ebc8_init(heap_alloc2(0x80, 0, gHeapTagGridObjA, 0), 0, -18, 0);
        list_insert(objList, (struct Obj *)group->objA);
        group->objB = grid_ebc8_init(heap_alloc2(0x80, 0, gHeapTagGridObjB, 0), 1, 18, 1);
        list_insert(objList, (struct Obj *)group->objB);
        group->objC = ((void *(*)(void *, u32))obj_init_big)(heap_alloc2(0x6C, 0, gHeapTagGridObjC, 0), 2);
        list_insert(objList, (struct Obj *)group->objC);
        obj_create_sprite_10((struct Obj *)group->objC, 4, 0x5006, 0, 0, 2);
        ((struct SpriteAttrBits *)(&((struct GridSprite *)group->objC->unk10)->attr12))->bit4 = 1;
    }
    while (0);
    obj_create_sprite_10((struct Obj *)group->objA, 4, 0x5006, 0, 1, 2);
    ((struct SpriteAttrBits *)(&((struct GridSprite *)group->objA->unk10)->attr12))->bit4 = 1;
    do
    {
        group->objD = ((void *(*)(void *, u32))obj_init_big)(heap_alloc2(0x6C, 0, followerTag, 0), 7);
        list_insert(objList, (struct Obj *)group->objD);
        obj_create_sprite_10((struct Obj *)group->objD, 4, 0x5006, 0, 10, 2);
        obj_release_sprites((struct Obj *)group->objD);
        obj_create_sprite_10((struct Obj *)group->objB, 4, 0x5006, 0, 3, 2);
        ((struct SpriteAttrBits *)(&((struct GridSprite *)group->objB->unk10)->attr12))->bit4 = 1;
        group->objE = ((void *(*)(void *, u32))obj_init_big)(heap_alloc2(0x6C, 0, followerTag, 0), 7);
        list_insert(objList, (struct Obj *)group->objE);
        obj_create_sprite_10((struct Obj *)group->objE, 4, 0x5006, 0, 10, 2);
        obj_release_sprites((struct Obj *)group->objE);
    }
    while (0);
    obj_place_pair(group, 0);
    return group;
}

/* Lays out a five-object group around its center: places the two ends (objA, objB) with
 * obj_place_child, moves each follower (objD, objE) to its end and shows it only while the
 * end's flag bit 0 is set, turns the middle object (objC) to the group's angle, and stores
 * the two end points at center -/+ 18 * (dirX, -dirZ). */
void obj_place_pair(struct GridGroup *group, u32 mode)
{
    u32 visibleBit = 1;
    s32 *center = &group->centerX;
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
        obj_place_child((&group->objA)[side], mode, group->angle + 0x80, &group->centerX, side * 2 + 1);
        triple_copy((struct Triple *)(&(&group->objA)[follower]->unk18), (struct Triple *)(&(&group->objA)[side]->unk18));
        if (((&group->objA)[side]->flags & visibleBit) != 0)
            obj_update_sprites((struct Obj *)(&group->objA)[follower]);
        else
            obj_release_sprites((struct Obj *)(&group->objA)[follower]);
    }
    triple_copy((struct Triple *)(&group->objC->unk18), (struct Triple *)center);
    ((struct GridSprite *)group->objC->unk10)->word0C = group->angle << 8;
    offX = group->dirX * 18;
    centerX = group->centerX;
    group->endAX = centerX - offX;
    offZ = group->dirZ * 18;
    centerZ = group->centerZ;
    group->endAZ = centerZ + offZ;
    group->endBX = centerX + offX;
    group->endBZ = centerZ - offZ;
}

/* The time bar (obj_init_counter): an icon that crosses the screen towards a label as time runs. */
struct TimeBar
{
    s32 limit;       /* frames the bar takes to fill: 0x1C20 (2 minutes) */
    s32 elapsed;     /* frames counted so far */
    s32 boostFrames; /* while nonzero, time runs 4 times as fast */
    struct BigObj *icon;
    struct BigObj *label;
};

struct VtA
{
    u8 filler0[8];
    s16 thisOff;
    u16 filler_a;
    void (*fn)(void *, u32);
};

struct VtB
{
    u8 filler0[0x10];
    s16 thisOff;
    u16 filler_b;
    void (*fn)(void *, u32);
};

struct ObjB
{
    u8 filler0[0x14];
    void *owner; // the screen task that made it (obj_init_screen)
    struct VtB *vt;
    s32 unk1C;
    s32 unk20;
};

struct HolderObj
{
    u8 filler0[0xC];
    struct ObjA *unkC;
    struct ObjA *unk10;
};

struct PosXY
{
    s32 x;
    u8 filler4[4];
    s32 y;
};

/* Shot states (ProjObj.unk6C). */
enum ProjState
{
    PROJ_ENEMY = 0,        // fired by an enemy: checked against the pair's two parts
    PROJ_PLAYER = 1,       // fired by the player: bounces off the pair's line
    PROJ_REFLECT = 2,      // bounced: hits orbiters within 10 (18) px
    PROJ_REFLECT_WIDE = 3, // bounced: hits orbiters within 12 (24) px
    PROJ_VANISH = 4,       // hit or missed: sets up the fade
    PROJ_FADE = 5,         // shrinks away
    PROJ_HIT = 6,          // stops moving, then fades
    PROJ_HIT_FADE = 7,
};

/* A shot (obj_init_projectile, stepped by obj_line_bounce_step). */
struct ProjObj
{
    u8 filler0[0xC];
    void *unkC;             // class table (gClassEbb8)
    struct SubObj *unk10;   // sprite
    u8 filler14[4];
    struct PosXY pos18;     // position (x, height, y), moved by unk70-unk78 every frame
    u8 filler24[0x6C - 0x24];
    u32 unk6C;              // state: 0 enemy shot, 1 player shot, 2-3 reflected, 4-5 fading, 6-7 hit
    s32 unk70;              // velocity x
    s32 unk74;              // velocity height (always 0)
    s32 unk78;              // velocity y
    u32 unk7C;              // direction angle (0-255)
    s32 unk80;              // frames left before it fades, then the fade/hit timer
    s32 unk84;
    u16 unk88;
    u16 unk8A;
    u16 unk8C;
    u16 unk8E;
    u16 unk90;
    u8 filler92[6];
    u16 unk98;
};

struct GridPart
{
    u8 filler0[0x18];
    struct PosXY pos18;
    u8 filler24[0x6C - 0x24];
    u16 flags6C;
    s16 ctr6E;
    u8 filler70[4];
    s32 unk74;
    s32 unk78;
    s32 unk7C;
};

/* A player-steered pair of parts (grid_lines_obj_step_motion): the d-pad moves it, A/B turn it,
   R/L fire from the first/second part. */
struct GridLinesObj
{
    struct GridPart *unk0;  // first part, fires with R
    struct GridPart *unk4;  // second part, fires with L
    struct BigObj *unk8;    // its sprite is reset when a shot bounces off the line
    u8 fillerC[0x14 - 0xC];
    struct PosXY pos14;
    struct PosXY vel20;     // this frame's d-pad step
    s32 unk2C;              // angle (0-255)
    s32 unk30;              // sine of the angle, also copied to both parts
    s32 unk34;              // cosine of the angle, also copied to both parts
    struct PosXY lineA;     // the segment shots bounce off (obj_line_bounce_step)
    struct PosXY lineB;
    s32 unk50;              // nonzero: input is ignored
};

extern s16 gSineTable[];
extern s16 gCosineTable[];
extern const u8 gClassEbb8[];
extern const u8 gClassEba8[];
extern const u8 gObjScript08217b64[];
void obj_setup_slot(void *obj, u32 x, u32 y, u32 z, u32 offset, SlotFlagArg flag);
extern const s16 gKeyStepTable[];
extern const u8 gHeapTagProjectile[];

/* The screen task run by child_states_obj_run_state (built by obj_init_screen, class gClassEb68,
   destroyed by obj_destroy_all). */
struct ChildStatesObj
{
    u8 filler0[0x14];
    void *unk14;                    // passed to set_flags_2_3 when the screen is destroyed
    struct VtB *vtbl;               // slot fn(this, 3) destroys it
    struct ObjA *list;              // third argument of grid_lines_obj_step_motion (obj_init_empty)
    struct GridLinesObj *controls;  // the player-steered pair
    void *region;                   // second argument of grid_lines_obj_step_motion
    void *group5005;                // create_obj_group_5005
    struct ObjB *childTask;         // task of class gClassEb80 that points back at the screen
    void *tween;                    // copied to its shadow every frame
    u8 filler34[0x38 - 0x34];
    void *window;                   // window_obj_setup
    struct HolderObj *counter;      // the TimeBar from obj_init_counter
    u8 filler40[0x6C - 0x40];
    void *group500B;                // create_obj_group_500b
    s32 timer;                      // timer_tick: fade-in (state 1) and fade-out (state 6)
    s16 scroll[0x100][2];           // BG3 HBlank scroll rows (x, y) for start_hblank_scroll_dma (gUnk_03001030)
    u32 state;                      // 0-7, see child_states_obj_run_state
    s32 unk478;
    s32 unk47C;
    s32 unk480;
    s32 result;                     // written to var 0x1CE1 when the screen ends (at least 20)
    s32 unk488;
    u32 wavePhase;                  // advanced by obj_update_children
    u32 flags;                      // 0x11: flag 0x1EE was unset; 2: flag 0x1EF; 8: reload scaled anims
};

extern const u8 gClassEb68[];
void obj_run_children_free(struct Obj *group, u32 flags);
extern const u8 gHeapTagCounterB[];
extern const s16 gCounterSpriteRecordByLang[];
void update_obj_sprite_pos(struct BigObj *obj, u32 camX, u32 camY);

struct NodeAttr
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 b3 : 1;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

// The sprite of an orbiter (obj_node_update).
struct OrbiterSprite
{
    u8 filler0[4];
    u16 scaleX;
    u16 scaleY;
    u8 filler8[4];
    u16 rotation;
    u8 fillerE[4];
    u8 attr; // struct NodeAttr; 0x10: the animation has finished
};

// The object the orbiters circle (obj_node_update's owner).
struct OrbiterHub
{
    u8 filler0[0x14];
    s32 x;
    u8 filler18[4];
    s32 y;
    u8 filler20[0x50 - 0x20];
    u32 mode; // enum OrbiterHubMode
    s32 hitCountA;
    s32 hitCountB;
    s32 turnSpeed; // reversed each time an orbiter is hit
};

enum OrbiterHubMode
{
    ORBITER_HUB_ENDING = 2, // orbiters fade out or vanish
    ORBITER_HUB_FROZEN = 3, // orbiters stop moving
};

// An enemy circling its hub on an ellipse (built by obj_init_bullet).
struct Orbiter
{
    u32 phase;
    u8 filler4[4];
    struct Orbiter *next; // next node in the screen's object list
    struct VtA *vtable;
    struct OrbiterSprite *sprite;
    u8 filler14[4];
    struct PosXY pos;
    u8 filler24[0x6C - 0x24];
    s32 centerX;
    u8 filler70[4];
    s32 centerY;
    s32 baseAngle;
    u32 angle; // baseAngle plus the hub's turn
    s32 radiusX;
    s32 radiusY;
    u16 idleTime; // frames spent orbiting
    s16 hitTimer;
    s16 state; // enum OrbiterState
    s16 stateTimer;
    u16 unk90; // cleared by obj_init_bullet
    u16 shotMode;
    void *shotTarget;
    u16 hits; // after the first hit, the damaged animations are used
};

enum OrbiterState
{
    ORBITER_APPEAR = 0,    // grows in while it moves onto its orbit
    ORBITER_ORBIT = 1,
    ORBITER_HIT = 2,       // set from outside when it gets hit
    ORBITER_KNOCKED = 3,   // flies outward, leaving a trail
    ORBITER_CHARGE = 4,    // set by obj_init_fields_8c_load: fires after 30 frames
    ORBITER_FIRED = 5,     // waits for the firing animation to end
    ORBITER_FADE_OUT = 6,  // the hub ends: shrinks away
    ORBITER_GONE = 7,      // hidden for 120 frames
    ORBITER_REAPPEAR = 8,
};

extern const u8 gHeapTagRingShotSub[];
void obj_list_unlink(struct ObjList *list, struct Obj *node);

/* Tests a flag bit of a part's flag halfword. */
static inline u32 part_has_flag(struct GridPart *p, u16 mask)
{
    return p->flags6C & mask;
}

/* Sets flag bits of a part's flag halfword. */
static inline void part_set_flag(struct GridPart *p, u16 mask)
{
    p->flags6C |= mask;
}

/* Plays sound `id` at the current volume. */
static inline void play_sound(u32 id)
{
    set_slot_value(id, -1);
}

/* Clears flag bits of a part's flag halfword. */
static inline void part_clear_flag(struct GridPart *p, u32 mask)
{
    p->flags6C &= ~mask;
}

/* One frame of the player-steered part pair: unless input is locked (unk50), the d-pad gives this
   frame's step (gKeyStepTable), A/B turn the pair (by 2, or by 4 on their own while a part's
   counter runs), and a new R or L press fires a projectile from the first or second part when it
   is active. Then the angle's sine/cosine go to both parts, the pair is moved and clamped to the
   region, the parts' scripts run and obj_place_pair lays them out (moved: anything changed). */
void grid_lines_obj_step_motion(struct GridLinesObj *obj, void *region, void *list)
{
    u16 *keys = gUnk_03000374; /* [0] held, [1] newly pressed */
    u32 moved;
    s32 stepY;
    u32 turn;
    s32 stepX;
    u32 dpad;
    struct ProjObj *proj;
    struct GridPart *partA;
    struct GridPart *partB;
    s32 sinValue;
    s32 cosValue;

    moved = 0;
    turn = 0;
    stepY = 0;
    stepX = 0;
    if (obj->unk50 == 0)
    {
        if ((keys[0] & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) != 0)
        {
            dpad = (keys[0] >> 4) & 0xF;
            stepX = gKeyStepTable[dpad << 1];
            stepY = (gKeyStepTable + 1)[dpad << 1];
        }
        if (obj->unk0->ctr6E + obj->unk4->ctr6E > 0)
        {
            if (obj->unk0->ctr6E != 0)
            {
                turn = 4;
            }
            if (obj->unk4->ctr6E != 0)
            {
                turn -= 4;
            }
        }
        else
        {
            if ((keys[0] & B_BUTTON) != 0)
            {
                turn = 2;
            }
            if ((keys[0] & A_BUTTON) != 0)
            {
                turn -= 2;
            }
        }
        if (stepX != 0 || stepY != 0 || turn != 0)
        {
            moved = 1;
        }
        if ((keys[1] & R_BUTTON) && part_has_flag(obj->unk0, 1))
        {
            proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->unk0->pos18, &obj->pos14, 1);
            list_insert(list, (struct Obj *)proj);
            obj_set_speed_from((u8 *)proj, (u8 *)obj->unk0);
        }
        else
        {
            if ((keys[1] & L_BUTTON) && part_has_flag(obj->unk4, 1))
            {
                proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->unk4->pos18, &obj->pos14, 1);
                list_insert(list, (struct Obj *)proj);
                obj_set_speed_from((u8 *)proj, (u8 *)obj->unk4);
            }
        }
    }
    obj->unk2C = (obj->unk2C + turn) & 0xFF;
    partA = obj->unk0;
    partB = obj->unk4;
    sinValue = gSineTable[obj->unk2C & 0xFF] / 0x40;
    obj->unk30 = sinValue;
    partB->unk74 = sinValue;
    partA->unk74 = sinValue;
    cosValue = gCosineTable[obj->unk2C & 0xFF] / 0x40;
    obj->unk34 = cosValue;
    partB->unk78 = cosValue;
    partA->unk78 = cosValue;
    obj->vel20.x = stepX;
    obj->vel20.y = stepY;
    obj_clamp_pos(region, &obj->pos14, &obj->vel20);
    obj_copy_mode_fields((struct Obj *)obj->unk0);
    obj_script_step((struct BigObj *)obj->unk0);
    obj_copy_mode_fields((struct Obj *)obj->unk4);
    obj_script_step((struct BigObj *)obj->unk4);
    obj_place_pair((struct GridGroup *)obj, moved);
}

/* Sets up a shot (class Ebb8) at src aimed at dst, with 120 frames to live. A player shot
 * (fromPlayer != 0) uses sprite 7, flies at 9/8 of a unit per frame and starts one step ahead
 * of src; an enemy shot uses sprite 9 and flies at 13/16 of a unit. Returns obj. */
struct ProjObj *obj_init_projectile(struct ProjObj *obj, struct PosXY *src, struct PosXY *dst, u32 fromPlayer)
{
    s32 dx;
    s32 dy;
    u32 angle;
    s32 sinValue;
    s32 cosValue;

    obj_init_big((struct BigObj *)obj, 5);
    obj->unkC = (void *)gClassEbb8;
    dx = (s32)((u32)(dst->x - src->x) << 8) >> 16;
    dy = (s32)((u32)(dst->y - src->y) << 8) >> 16;
    angle = ((u32)arc_tan2(dx, dy) << 16) >> 24;
    obj->unk7C = angle;
    sinValue = gSineTable[angle] / 0x40;
    cosValue = gCosineTable[angle] / 0x40;
    obj->unk74 = 0;
    obj->unk80 = 120;
    if (fromPlayer != 0)
    {
        obj_create_sprite_10((struct Obj *)obj, 4, 0x5006, 0, 7, 2);
        obj->unk6C = 1;
        obj->unk70 = (cosValue * 9) >> 3;
        obj->unk78 = (sinValue * 9) >> 3;
        obj_set_fields_18((struct Obj *)obj, src->x + obj->unk70, 0, src->y + obj->unk78);
    }
    else
    {
        obj_create_sprite_10((struct Obj *)obj, 4, 0x5006, 0, 9, 2);
        obj->unk6C = fromPlayer;
        obj->unk70 = (cosValue * 0xD0) >> 8;
        obj->unk78 = (sinValue * 0xD0) >> 8;
    }
    return obj;
}

/* One frame of a shot: moves it, then by state. Enemy shots (PROJ_ENEMY) check the pair's two parts;
   player shots (PROJ_PLAYER) bounce off the pair's line and turn into PROJ_REFLECT, which hits orbiters
   (PROJ_REFLECT_WIDE uses a wider hit radius). The shot then fades (PROJ_VANISH, PROJ_FADE) or stops on a
   hit (PROJ_HIT, PROJ_HIT_FADE), and is unlinked from the orbiter list when it is done. */
void obj_line_bounce_step(struct ProjObj *shot, struct GridLinesObj *pair, void *orbiterList)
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

    triple_add((struct Triple *)(&shot->pos18), (struct Triple *)(&shot->unk70));
    switch (shot->unk6C)
    {
    case PROJ_ENEMY:
        if (!obj_near_mark((u8 *)shot, (u8 *)pair->unk0))
            obj_near_mark((u8 *)shot, (u8 *)pair->unk4);
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_PLAYER:
        dx = (pair->lineB.x - pair->lineA.x) >> 8;
        dy = (pair->lineB.y - pair->lineA.y) >> 8;
        distSq = dx * dx + dy * dy;
        relX = (shot->pos18.x - pair->lineA.x) >> 8;
        relY = (shot->pos18.y - pair->lineA.y) >> 8;
        proj = relX * dx + relY * dy;
        if (distSq < proj)
        {
            relX = (pair->lineB.x - shot->pos18.x) >> 8;
            relY = (pair->lineB.y - shot->pos18.y) >> 8;
            proj = relX * dx + relY * dy;
        }
        if (proj < 0)
        {
            dist = ((s32 (*)(s32))gMathRoutines)(relX * relX + relY * relY);
            insideSegment = 0;
        }
        else
        {
            dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                (cross = relX * dy - relY * dx) < 0 ? -cross : cross, ((s32 (*)(s32))gMathRoutines)(distSq));
            insideSegment = 1;
        }
        if (dist <= 3)
        {
            set_slot_value(0x36, -1);
            shot->unk80 = 120;
            obj_load_record((struct RecObj *)shot->unk10, 8, 0, (void (*)(void *, s32))0, 0);
            obj_load_record((struct RecObj *)((struct SubObj *)pair->unk8->unk10), 0, 0, (void (*)(void *, s32))0, 0);
            ((struct NodeAttr *)&((struct SubObj *)pair->unk8->unk10)->unk12)->mode = 1;
            dx = pair->lineB.x - pair->lineA.x;
            dy = pair->lineB.y - pair->lineA.y;
            proj = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((shot->unk70 * dx + shot->unk78 * dy) << 4,
                                                              (dx * dx + dy * dy) >> 8);
            dx = (((dx * proj) >> 12) - shot->unk70) << 1;
            dy = (((dy * proj) >> 12) - shot->unk78) << 1;
            if (insideSegment)
            {
                shot->unk70 += dx;
                shot->unk78 += dy;
            }
            else
            {
                shot->unk70 = -shot->unk70;
                shot->unk78 = -shot->unk78;
            }
            shot->unk70 += pair->vel20.x >> 1;
            shot->unk78 += pair->vel20.y >> 1;
            shot->unk6C = PROJ_REFLECT;
        }
        else if (dist <= 6)
        {
            if (!obj_check_contact(shot, pair->unk0))
                obj_check_contact(shot, pair->unk4);
        }
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_REFLECT:
        for (orbiter = *(struct Orbiter **)orbiterList; orbiter != NULL; orbiter = orbiter->next)
        {
            if (orbiter->phase == 3)
            {
                dx = (shot->pos18.x - orbiter->pos.x) >> 8;
                dy = (shot->pos18.y - orbiter->pos.y) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 10 * 10)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
                else
                {
                    if (distSq < 18 * 18)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
            }
        }
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_REFLECT_WIDE:
        for (orbiter = *(struct Orbiter **)orbiterList; orbiter != NULL; orbiter = orbiter->next)
        {
            if (orbiter->phase == 3)
            {
                dx = (shot->pos18.x - orbiter->pos.x) >> 8;
                dy = (shot->pos18.y - orbiter->pos.y) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 12 * 12)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
                else
                {
                    if (distSq < 24 * 24)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
            }
        }
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_VANISH:
        shot->unk80 = 0;
        shot->unk6C = PROJ_FADE;
    case PROJ_FADE:
        if (++shot->unk80 > 9)
            goto destroy;
        shot->unk10->unk04 = shot->unk10->unk06 = smoothstep_lerp(0x100, 0x10, 10, shot->unk80);
        break;
    case PROJ_HIT:
        shot->unk78 = 0;
        shot->unk70 = 0;
        shot->unk80 = 0;
        shot->unk6C = PROJ_HIT_FADE;
    case PROJ_HIT_FADE:
        if (++shot->unk80 > 19)
        {
        destroy:
            obj_list_unlink(orbiterList, (struct Obj *)shot);
            if (shot != NULL)
                ((struct VtA *)shot->unkC)->fn((u8 *)shot + ((struct VtA *)shot->unkC)->thisOff, 3);
            return;
        }
        shot->unk10->unk04 = shot->unk10->unk06 = smoothstep_lerp(0x200, 0x10, 20, shot->unk80);
        break;
    }
}

/*
 * A shot against a grid part. If the part is not cooling down (ctr6E == 0) and the shot is within range, the
 * contact counts: flag 1 on the part reflects the shot (sound 0x4C, it flies off at the part's angle, state 3);
 * with neither flag 1 nor 2 the part is hit (slot 0x50, cooldown 0x3C, flag 8, state 6). Returns 1 on contact.
 */
u8 obj_check_contact(struct ProjObj *shot, struct GridPart *target)
{
    s32 dx;
    s32 dy;
    s32 angle;

    if (target->ctr6E == 0) {
        dx = shot->pos18.x - target->pos18.x;
        dy = shot->pos18.y - target->pos18.y;
        if ((dx * dx + dy * dy) >> 8 <= 0x30FF) {
            if (!part_has_flag(target, 1)) {
                if (!part_has_flag(target, 2)) {
                    set_slot_value(0x50, -1);
                    target->ctr6E = 0x3C;
                    part_set_flag(target, 8);
                    shot->unk6C = 6;
                }
            } else {
                part_clear_flag(target, 1);
                play_sound(0x4C);
                shot->unk80 = 0x78;
                obj_load_record((struct RecObj *)shot->unk10, 0xB, 0, (void (*)(void *, s32))0, 0);
                angle = target->unk7C;
                shot->unk70 = -angle * (target->unk78 >> 3);
                shot->unk78 = angle * (target->unk74 >> 3);
                shot->unk6C = 3;
            }
            return 1;
        }
    }
    return 0;
}
// Sets up an orbiter (class Eba8) circling (centerX, centerY) on an ellipse with radii radiusX,
// radiusY at the given angle: it starts at twice the radius and moves onto its orbit over
// moveTime + 60 frames, at double size, in the ORBITER_APPEAR state.
struct Orbiter *obj_init_bullet(struct Orbiter *obj, s32 centerX, s32 centerY, s32 angle, u32 radiusX, u32 radiusY, s32 moveTime)
{
    u8 one = 1;
    s32 orbitX;
    s32 orbitY;
    s32 startX;
    s32 startY;
    struct OrbiterSprite *sprite;

    obj_init_big((struct BigObj *)obj, 3);
    obj->vtable = (struct VtA *)gClassEba8;
    obj_create_sprite_10((struct Obj *)obj, 4, 0x5006, 0, 5, 2);
    ((struct NodeAttr *)&obj->sprite->attr)->bit4 = 1;
    sprite = obj->sprite;
    sprite->scaleY = 0x200;
    sprite->scaleX = 0x200;
    obj->stateTimer = 0;
    obj->hitTimer = 0;
    obj->angle = angle;
    obj->baseAngle = angle;
    obj->radiusX = radiusX;
    obj->radiusY = radiusY;
    obj->unk90 = 0;
    obj->hits = 0;
    obj->idleTime = rand_scaled(0, 0x80);
    triple_set((struct Triple *)(&obj->centerX), centerX, 0, centerY);
    startX = centerX + (((gSineTable[angle & 0xFF] / 0x40) * radiusX) << 1);
    startY = (((gCosineTable[angle & 0xFF] / 0x40) * radiusY) << 1) + centerY;
    obj_set_fields_18((struct Obj *)obj, startX, 0, startY);
    orbitX = centerX + (gSineTable[angle & 0xFF] / 0x40) * radiusX;
    orbitY = (gCosineTable[angle & 0xFF] / 0x40) * radiusY + centerY;
    obj_setup_slot(obj, orbitX, 0, orbitY, moveTime + 60, one);
    obj_set_table_44((struct Obj *)obj, (void *)gObjScript08217b64);
    obj->state = ORBITER_APPEAR;
    return obj;
}

// Per-frame update of an orbiter: runs its state machine (appear, orbit, charge and
// fire at shotTarget, get hit and knocked out, reappear, fade out when the hub ends)
// and turns its sprite to face the hub. Returns 1 while it is orbiting, 0 otherwise
// (also when it destroyed itself).
u8 obj_node_update(struct Orbiter *obj, struct OrbiterHub *hub, u32 turn, void *list)
{
    struct ProjObj *proj;
    struct OrbiterSprite *sprite;
    void *trail;
    u32 hubMode;
    s32 scale;
    u8 zeroFlag = 0;
    u8 oneFlag = 1;

    obj->angle = (turn + obj->baseAngle) & 0xFF;
    obj_copy_mode_fields((struct Obj *)obj);
    obj_script_step((struct BigObj *)obj);
    switch (obj->state)
    {
    case ORBITER_APPEAR:
        if (obj_is_done((struct Obj *)obj))
        {
            set_slot_value(0x120, -1);
            obj->phase = 3;
            obj->state = ORBITER_ORBIT;
            sprite = obj->sprite;
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
        }
        else
        {
            scale = smoothstep_lerp(0x200, 0x100, 60, obj->stateTimer);
            sprite = obj->sprite;
            sprite->scaleY = scale;
            sprite->scaleX = scale;
            obj->stateTimer++;
        }
        break;
    case ORBITER_ORBIT:
        hubMode = hub->mode;
        if (hubMode == ORBITER_HUB_ENDING)
        {
            obj->state = ORBITER_FADE_OUT;
            obj->phase = 4;
        }
        else if (hubMode != ORBITER_HUB_FROZEN)
        {
            obj->idleTime++;
            child_states_obj_orbit_step((u8 *)obj);
        }
        break;
    case ORBITER_CHARGE:
        hubMode = hub->mode;
        if (hubMode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, (struct Obj *)obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        if (hubMode != ORBITER_HUB_FROZEN)
            child_states_obj_orbit_step((u8 *)obj);
        if (++obj->stateTimer > 29)
        {
            proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->pos, obj->shotTarget, obj->shotMode);
            list_insert(list, (struct Obj *)proj);
            if (obj->hits > 1)
            {
                obj_set_fields_18((struct Obj *)proj, obj->pos.x + (proj->unk70 << 3), 0, obj->pos.y + (proj->unk78 << 3));
                obj_load_record((struct RecObj *)obj->sprite, 0x11, 0, (void (*)(void *, s32))0, 0);
            }
            else
            {
                obj_set_fields_18((struct Obj *)proj, obj->pos.x + (proj->unk70 << 4), 0, obj->pos.y + (proj->unk78 << 4));
                obj_load_record((struct RecObj *)obj->sprite, 5, 0, (void (*)(void *, s32))0, 0);
            }
            ((struct NodeAttr *)&obj->sprite->attr)->mode = 1;
            obj->state = ORBITER_FIRED;
        }
        break;
    case ORBITER_FIRED:
        hubMode = hub->mode;
        if (hubMode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, (struct Obj *)obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        if (hubMode != ORBITER_HUB_FROZEN)
            child_states_obj_orbit_step((u8 *)obj);
        if (obj->sprite->attr & 0x10)
        {
            obj->idleTime = rand_scaled(0, 0x80);
            if (obj->hits > 1)
                obj_load_record((struct RecObj *)obj->sprite, 0x11, 0, (void (*)(void *, s32))0, 0);
            else
                obj_load_record((struct RecObj *)obj->sprite, 5, 0, (void (*)(void *, s32))0, 0);
            ((struct NodeAttr *)&obj->sprite->attr)->bit4 = 1;
            obj->state = ORBITER_ORBIT;
        }
        break;
    case ORBITER_HIT:
        set_slot_value(0x40, -1);
        hub->turnSpeed = -hub->turnSpeed;
        hub->hitCountA++;
        hub->hitCountB++;
        if (obj->hits > 1)
            obj_load_record((struct RecObj *)obj->sprite, 0x12, 0, (void (*)(void *, s32))0, 0);
        else
            obj_load_record((struct RecObj *)obj->sprite, 6, 0, (void (*)(void *, s32))0, 0);
        // Fly out to twice the orbit's radius over 60 frames.
        obj_setup_slot(obj, obj->centerX + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
                       obj->centerY + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusY) << 1), 60, zeroFlag);
        obj->state = ORBITER_KNOCKED;
        obj->hits++;
        /* fall through */
    case ORBITER_KNOCKED:
        if (++obj->hitTimer > 59)
        {
            obj->stateTimer = 0;
            obj_release_sprites((struct Obj *)obj);
            obj->state = ORBITER_GONE;
        }
        else if ((obj->hitTimer & 7) == 1)
        {
            trail = heap_alloc2(0x6C, 1, gHeapTagRingShotSub, 0);
            list_insert(list, (struct Obj *)obj_init_sprite_offset(trail, (s32 *)(&obj->pos), (gSineTable[obj->angle & 0xFF] / 0x40) << 3,
                                                     (gCosineTable[obj->angle & 0xFF] / 0x40) << 3));
        }
        break;
    case ORBITER_FADE_OUT:
        if (++obj->hitTimer > 59)
        {
            obj_list_unlink(list, (struct Obj *)obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        scale = smoothstep_lerp(0x100, 0x10, 60, obj->hitTimer);
        sprite = obj->sprite;
        sprite->scaleY = scale;
        sprite->scaleX = scale;
        break;
    case ORBITER_GONE:
        if (hub->mode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, (struct Obj *)obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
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
        if (hub->mode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, (struct Obj *)obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        obj->idleTime = rand_scaled(0, 0x80);
        obj_update_sprites((struct Obj *)obj);
        if (obj->hits > 1)
            obj_load_record((struct RecObj *)obj->sprite, 0x11, 0, (void (*)(void *, s32))0, 0);
        else
            obj_load_record((struct RecObj *)obj->sprite, 5, 0, (void (*)(void *, s32))0, 0);
        ((struct NodeAttr *)&obj->sprite->attr)->bit4 = 1;
        // Start at twice the orbit's radius and move back onto it over 60 frames.
        obj_set_fields_18((struct Obj *)obj, obj->centerX + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
                          obj->centerY + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusY) << 1));
        obj_setup_slot(obj, obj->centerX + (gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX, 0,
                       obj->centerY + (gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusY, 60, oneFlag);
        obj->state = ORBITER_APPEAR;
        break;
    }
    obj->sprite->rotation = arc_tan2((s32)((hub->y - obj->pos.y) << 8) >> 16,
                                     (s32)((hub->x - obj->pos.x) << 8) >> 16);
    if (obj->state == ORBITER_ORBIT)
        return 1;
    return 0;
}

/* Creates the time bar: its icon (animation 0xE) at y 0xA0 and the current language's label at
   x 0xE0, y 0xA0 (positions in 8.8 fixed point), with 0x1C20 frames to fill, and places them. */
struct TimeBar *obj_init_counter(struct TimeBar *bar)
{
    bar->icon = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagProjectile, 0), 0);
    obj_create_sprite_10((struct Obj *)bar->icon, 4, 0x5006, 0, 0xE, 2);
    bar->icon->unk1C = 0xA0 << 8;
    bar->label = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagCounterB, 0), 0);
    obj_create_sprite_10((struct Obj *)bar->label, 4, 0x5006, 0, gCounterSpriteRecordByLang[gSys.lang], 2);
    bar->label->unk18 = 0xE0 << 8;
    bar->label->unk1C = 0xA0 << 8;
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

    obj_copy_mode_fields((struct Obj *)bar->icon);
    elapsed = bar->elapsed;
    if (elapsed < bar->limit)
    {
        boost = bar->boostFrames;
        if (boost != 0)
        {
            bar->boostFrames = boost - 1;
            bar->elapsed = elapsed + 4;
            animMode = &bar->icon->unk56;
            boost = 1;
        }
        else
        {
            bar->elapsed = elapsed + 1;
            animMode = &bar->icon->unk56;
        }
        // 1 while boosted, else 0
        *animMode = boost;
        bar->icon->unk18 = lerp_step_08164EE0(0x1000, 0xE000, bar->limit, bar->elapsed);
    }
    else
    {
        bar->icon->unk56 = 0;
    }
    if (bar->icon->unk56 != bar->icon->unk58)
    {
        mode = bar->icon->unk56;
        switch (mode)
        {
        case 0:
            obj_load_record((struct RecObj *)((struct SubObj *)bar->icon->unk10), 0xE, 0, (void (*)(void *, s32))0, mode);
            break;
        case 1:
            obj_load_record((struct RecObj *)((struct SubObj *)bar->icon->unk10), 0x14, 0, (void (*)(void *, s32))0, 0);
            break;
        }
    }
    update_obj_sprite_pos(bar->icon, 0, 0);
    ((struct SubObj *)bar->icon->unk10)->unkE = 0;
    update_obj_sprite_pos(bar->label, 0, 0);
    ((struct SubObj *)bar->label->unk10)->unkE = 4;
}

void obj_clamp_pos(void *region, struct PosXY *pos, struct PosXY *vel)
{
    s32 retried;
    s32 x, y;
    s32 dx, dy;
    s32 d;

    retried = 0;
    for (;;)
    {
        x = pos->x + vel->x;
        y = pos->y + vel->y;
        if (vel->x < 0 && vel->y == 0)
        {
            if (y <= 0x6FFF)
            {
                if (x <= 0x6FFF)
                {
                    dx = x - 0x5800;
                    dy = pos->y - 0x5800;
                    if (dx + dy <= 0x17FE)
                    {
                        if (retried != 0)
                        {
                            x = 0x6FFF - dy;
                        }
                        else
                        {
                            vel->x = gKeyStepTable[20];
                            vel->y = gKeyStepTable[21];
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
                dy = pos->y - d;
                if (pos->y < -0x9000)
                    d = 0;
                if (dx < dy)
                {
                    if (retried != 0)
                    {
                        x = pos->y - 0x3800;
                    }
                    else
                    {
                        vel->x = gKeyStepTable[12];
                        vel->y = gKeyStepTable[13];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x > 0 && vel->y == 0)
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
                            vel->y = gKeyStepTable[19];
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
                        vel->y = gKeyStepTable[11];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->y < 0 && vel->x == 0)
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
                            vel->y = gKeyStepTable[11];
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
                        vel->y = gKeyStepTable[13];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->y > 0 && vel->x == 0)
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
                            vel->y = gKeyStepTable[19];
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
                        vel->y = gKeyStepTable[21];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x < 0 && vel->y < 0)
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
        else if (vel->x > 0 && vel->y > 0)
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
        else if (vel->x < 0 && vel->y > 0)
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
        else if (vel->x > 0 && vel->y < 0)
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
    pos->y = y;
}
struct BigObj *create_obj_group_500b(struct BigObj *obj);
extern const u8 gAnimTaskTag[];
extern const u8 gHeapTagScreenEmpty[];
extern const u8 gHeapTagScreenObj[];
extern const u8 gHeapTagScreenTask[];
extern const u8 gClassEb80[];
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
extern void *gUnk_03001030;
struct ChildStatesObj *obj_init_screen(struct ChildStatesObj *screen, u8 prio, const void *tag)
{
    u32 slots;
    struct ObjB *task;
    u16 *reg;
    struct Sys *sys;
    u16 winPrio;
    s32 i;

    task_insert((struct ListNode *)screen, prio, (u8 *)tag);
    screen->vtbl = (void *)gClassEb68;
    timer_init_default((struct Timer *)(&screen->timer));
    timer_set((struct Timer *)(&screen->timer), 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 0, 0x20);
    screen->state = 0;
    screen->unk478 = 0;
    screen->unk47C = 0;
    screen->result = 0;
    screen->flags = 0;
    screen->wavePhase = 0;
    screen->unk480 = 0;
    screen->unk488 = 20;
    tween_groups_set_flag_bit(0x1EB, 0);
    write_var(0x1CDB, 0);
    screen->result = read_var(0x1CE1);
    if (screen->result < 20)
        screen->result = 20;
    if (!get_flag_bit(0x1EE))
    {
        tween_groups_set_flag_bit(0x1EE, 1);
        screen->flags |= 0x11;
    }
    if (get_flag_bit(0x1EF))
        screen->flags |= 2;
    lookup_or_alloc_13b4(4, 0x5006, -1, 1);
    lookup_or_alloc_14b8(4, 0x5006, -1, 1);
    find_or_alloc_obj_slots(4, 0x5006, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(3, 0x415A, -1, 1);
    lookup_or_alloc_14b8(3, 0x415A, -1, 1);
    find_or_alloc_obj_slots(3, 0x40CF, 0, 0, 0, &slots, -1);
    screen->list = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagScreenEmpty, 0));
    {
        void *window = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagScreenObj, 0), 1, 2, 0x17, 0xD);
        screen->window = window;
        winPrio = 0x6F;
        *(u16 *)((u8 *)window + 0xA2) = winPrio;
    }
    task = heap_alloc2(0x24, 0, gHeapTagScreenTask, 0);
    task_insert((struct ListNode *)task, 8, (u8 *)gHeapTagScreenTask);
    task->vt = (void *)gClassEb80;
    task->unk20 = 0;
    task->unk1C = 0;
    screen->childTask = task;
    task->owner = screen;
    screen->group5005 = create_obj_group_5005(heap_alloc2(0x10, 0, gHeapTagScreenGroup5005, 0));
    screen->region = heap_alloc2(4, 0, gHeapTagScreenSlot, 0);
    screen->counter = (struct HolderObj *)obj_init_counter(heap_alloc2(0x14, 0, gHeapTagScreenCounter, 0));
    screen->group500B = create_obj_group_500b(heap_alloc2(0x10, 0, gHeapTagScreenGroup500b, 0));
    vram_load_packed(gTerrainTilesRocksRipples08216e6f, (void *)0x06000000);
    vram_load_packed(gGridScreenMap7000, (void *)0x06007000);
    vram_load_packed(gGridScreenMap7800, (void *)0x06007800);
    if (gSys.linkMode == 1)
        vram_load_packed(gUnidentifiedGlyphStrip08217acd, gUnk_02000080);
    else
        vram_load_packed(gUnidentifiedGlyphStrip08217a77, gUnk_02000080);
    reg = &gUnk_0200000C;
    *reg = 0x2E02;
    reg++;
    *reg = 0x2F03;
    reg -= 7;
    *reg = 0x1E40;
    screen->controls = (struct GridLinesObj *)create_obj_group_main(heap_alloc2(0x60, 0, gHeapTagScreenGroupMain, 0), screen->list,
                                             0x8000, 0, 0x8000);
    screen->tween = obj_clear(heap_alloc2(0x30, 0, gHeapTagScreenGroup500b, 0), 4);
    obj_update_children((u8 *)screen);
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
    gUnk_03001030 = screen->scroll;
    set_irq_callback(2, start_hblank_scroll_dma);
    reg = gUnk_02000080;
    *reg = 0;
    sys = &gSys;
    sys->bgPalDirty = 0xFFFF;
    return screen;
}

/* Destructor of the screen task (obj_init_screen): stops the HBlank scroll DMA, destroys or frees
 * everything the screen made (tween, controls, groups, counter, region, child task, window, list),
 * then its timer, and removes the task (freeing it when freeMem says so). */
void obj_destroy_all(struct ChildStatesObj *screen, u32 freeMem)
{
    struct HolderObj *counter;
    struct ObjA *list;
    struct ObjB *childTask;

    screen->vtbl = (void *)gClassEb68;
    set_irq_callback(2, 0);
    REG_DMA0CNT_H = 0;
    if (screen->tween != 0)
    {
        free_if_bit0(screen->tween, 3);
    }
    if (screen->controls != 0)
    {
        heap_free_b(screen->controls);
    }
    if (screen->group500B != 0)
    {
        obj_run_children_free(screen->group500B, 3);
    }
    counter = screen->counter;
    if (counter != 0)
    {
        if (counter->unk10 != 0)
        {
            counter->unk10->vt->fn((u8 *)counter->unk10 + counter->unk10->vt->thisOff, 3);
        }
        if (counter->unkC != 0)
        {
            counter->unkC->vt->fn((u8 *)counter->unkC + counter->unkC->vt->thisOff, 3);
        }
        heap_free_b(counter);
    }
    if (screen->region != 0)
    {
        heap_free_b(screen->region);
    }
    if (screen->group5005 != 0)
    {
        obj_run_children3_free(screen->group5005, 3);
    }
    childTask = screen->childTask;
    if (childTask != 0)
    {
        childTask->vt->fn((u8 *)childTask + childTask->vt->thisOff, 3);
    }
    if (screen->window != 0)
    {
        window_destroy(screen->window, 3);
    }
    list = screen->list;
    if (list != 0)
    {
        list->vt->fn((u8 *)list + list->vt->thisOff, 3);
    }
    obj_run_callbacks();
    set_flags_2_3(screen->unk14);
    free_if_bit0_b(&screen->timer, 2);
    task_remove((struct ListNode *)screen, freeMem);
}

/* Runs the screen's state machine for a frame: 0 reloads every palette and starts fading in,
 * 1 lets the player steer until the fade-in timer runs out, 2-5 are the screen's stages, 6 waits
 * for the fade-out timer, and 7 ends the screen: clears palettes, the fade and the blend shadow
 * registers, stores the result in var 0x1CE1 and destroys the task. */
void child_states_obj_run_state(struct ChildStatesObj *screen)
{
    rand_scaled(0, 2);
    switch (screen->state)
    {
    case 0:
        {
            struct Sys *sys = &gSys;
            sys->palMask = -1; /* reload every palette */
        }
        set_slot_target(0, 3, -1);
        screen->state = 1;
    case 1:
        if (timer_tick((struct Timer *)(&screen->timer)))
        {
            screen->state = 2;
        }
        else
        {
            grid_lines_obj_step_motion(screen->controls, screen->region, screen->list);
        }
        break;
    case 2:
        child_states_obj_run_stage((struct PhaseScreen *)screen);
        break;
    case 3:
        obj_run_phases((struct PhaseScreen *)screen);
        break;
    case 4:
        obj_run_substates((u8 *)screen);
        break;
    case 5:
        child_states_obj_state4_if_flag8((u8 *)screen);
        break;
    case 6:
        if (timer_tick((struct Timer *)(&screen->timer)))
        {
            screen->state = 7;
        }
        break;
    case 7:
        palette_fill(0);
        slot_reset(0);
        write_var(0x1CE1, screen->result);
        {
            u16 *blend = gUnk_02000050; /* shadow of REG_BLDCNT */
            *blend = 0;
            blend += 2;                 /* shadow of REG_BLDY */
            *blend = 0;
        }
        if (screen != 0)
        {
            screen->vtbl->fn((u8 *)screen + screen->vtbl->thisOff, 3);
        }
        return;
    }
    obj_copy_pos_to_shadow(screen->tween);
    obj_update_children((u8 *)screen);
}
extern const u8 gClassEb98[];

struct ObjChildren
{
    u8 filler0[0xC];
    struct ChildObj *child0C;
    struct ChildObj *child10;
};

struct ObjWithVt
{
    u8 filler0[0xC];
    struct ObjVtable *vtable;
    struct ChildObj *child10;
};

// The player-steered pair of parts (GridLinesObj in code_08169710.c), the fields obj_run_phases uses.
struct PhaseControls
{
    void *part0;   // fires with R
    void *part1;   // fires with L
    u8 filler8[0x50 - 8];
    u32 unk50;     // nonzero: input is ignored
    u32 unk54;
};

// The screen task (ChildStatesObj in code_08169710.c), the fields obj_run_phases uses.
struct PhaseScreen
{
    u8 filler0[0x1C];
    u8 *list;                     // 0x1C: the object list of the shots
    struct PhaseControls *controls; // 0x20
    void *region;                 // 0x24
    u8 filler28[0x38 - 0x28];
    void *window;                 // 0x38: text window
    void *counter;                // 0x3C: the time bar (its label position is read from it)
    void *ring[11];               // 0x40: one shot per list slot, filled in order
    u8 filler6C[0x70 - 0x6C];
    u8 wait[0x474 - 0x70];        // 0x70: timer of the screen's waits (timer_set)
    u32 state;                    // 0x474
    u32 phase;                    // 0x478: step of the phase script (below)
    s32 phaseTimer;               // 0x47C: frames counted in the current step
    s32 unk480;
    u8 filler484[0x490 - 0x484];
    u32 flags;                    // 0x490: 4 = the phase script holds the shots still
};

// The first word of a node in the screen's object list is its kind.
enum PhaseNodeKind
{
    NODE_ORBITER_A = 3,
    NODE_ORBITER_B = 4,
    NODE_SHOT = 5,
    NODE_CHILD = 6,
};

// Inlined copy of sub_0816C500's test: the bits of mask set in field 0x6C.
static inline u32 obj_flags6c_test(u8 *obj, u32 mask)
{
    return *(u16 *)(obj + 0x6C) & mask;
}

// Inlined copy of obj_init_fields_8c_load: target a1, mode a2, then load record 0x13 (0x10 when
// field 0x98 is at most 1).
static inline void obj_start_record(u8 *obj, u32 a1, u16 a2)
{
    s32 zero;

    *(u32 *)(obj + 0x94) = a1;
    *(u16 *)(obj + 0x92) = (zero = 0, a2);
    *(u16 *)(obj + 0x8E) = zero;
    *(u16 *)(obj + 0x8C) = 4;
    if (*(u16 *)(obj + 0x98) > 1)
        obj_load_record(*(void **)(obj + 0x10), 0x13, 0, 0, zero);
    else
        obj_load_record(*(void **)(obj + 0x10), 0x10, 0, 0, zero);
}

/* One step of the screen's stage script, next to obj_run_phases: phase is the step of the script
   (0 waits 60 frames, then shows a line picked by the screen's flags; 1 waits for the window to clear;
   2 waits for the player's answer and picks the next step; 3 and 4 finish a step and wait),
   and state is the stage to move to next. Then the shots and the object list step. */
void child_states_obj_run_stage(struct PhaseScreen *s)
{
    s32 pos[2];
    u32 flag;
    u32 *flags;
    s32 result;

    pos[0] = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[0];
    pos[1] = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[1] - 0x18;
    flag = 0;
    switch (s->phase)
    {
    case 0:
        if (++s->phaseTimer < 0x3C)
            break;
        s->controls->unk50 = 1;
        flags = &s->flags;
        if (*flags & 1)
        {
            win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C6F8), pos[0], pos[1], flag);
            s->phase = 1;
            break;
        }
        if (*flags & 2)
        {
            win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C978), pos[0], pos[1], flag);
        }
        else
        {
            win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C964), pos[0], pos[1], flag);
            if (*flags & 0x10)
            {
                *flags &= ~0x10;
                *(u32 *)((u8 *)s->window + 0x6C) = 2;
                *(u32 *)((u8 *)s->window + 0x68) = 2;
            }
        }
        s->phase = 2;
        break;
    case 1:
        if (obj_flush_anim(s->window) != 0)
            break;
        s->flags &= ~1;
        s->phase = 0;
        break;
    case 2:
        result = obj_flush_anim(s->window);
        switch (result)
        {
        case 1:
            obj_release_and_flush(s->window, 0);
            s->phase = 3;
            break;
        case 2:
        case 0x3E7:
            obj_release_and_flush(s->window, 0);
            win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C7E8), pos[0], pos[1], flag);
            s->phase = 4;
            break;
        case 3:
            obj_release_and_flush(s->window, 0);
            win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C734), pos[0], pos[1], flag);
            s->controls->unk50 = 3;
            s->phase = 3;
            break;
        }
        break;
    case 3:
        result = obj_flush_anim(s->window);
        if (result != 0)
            break;
        obj_release_and_flush(s->window, 0);
        if (s->controls->unk50 == 3)
        {
            s->state = 3;
            s->phaseTimer = 0;
        }
        else
        {
            s->state = 4;
        }
        s->phase = 0;
        break;
    case 4:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        timer_set((struct Timer *)s->wait, 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 1, 0x20);
        s->state = 6;
        break;
    }
    grid_lines_obj_step_motion((struct GridLinesObj *)s->controls, s->region, s->list);
    update_obj_list();
}

extern const u8 gHeapTagRingItem[];
/* One frame of the screen's phase script: fills the ring with shots, then steps through the
   messages and the orbiter record targets (phase 0-15), and runs the shots, orbiters and
   children on the list unless the script holds them still (flags bit 2). */
void obj_run_phases(struct PhaseScreen *s)
{
    s32 x;
    s32 y;
    u32 textFlag;
    void *list;
    void **slot;
    s32 ofs;
    u8 *node;
    u8 *next;

    x = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[0];
    y = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[1] - 0x18;
    textFlag = 0;
    switch (s->phase)
    {
    case 0:
        s->unk480 = 0;
        if (obj_list_count_value((struct ObjList *)s->list, 3) == 0xB)
        {
            if (++s->phaseTimer <= 0x46)
                break;
            s->phaseTimer = 0;
            win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C748), x, y, textFlag);
            s->phase = 1;
        }
        else
        {
            list = s->list;
            ofs = s->phaseTimer * 4;
            slot = s->ring;
            slot = (void **)((u8 *)slot + ofs);
            *slot = obj_init_bullet(heap_alloc2(0x9C, 0, gHeapTagRingItem, 0), 0x8000, 0x8000,
                                    (s->phaseTimer << 8) / 0xB, 0x5A, 0x50, 0xB - s->phaseTimer);
            list_insert(list, *slot);
            s->phaseTimer = s->phaseTimer + 1;
        }
        break;
    case 1:
        if (obj_flush_anim(s->window) != 0)
            break;
        s->phaseTimer = 0;
        obj_release_and_flush(s->window, 0);
        obj_start_record(s->ring[5], (u32)s->controls + 0x14, 1);
        s->phase = 2;
        break;
    case 2:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->flags |= 4;
        win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C75C), x, y, textFlag);
        s->phase = 3;
        break;
    case 3:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~4;
        s->phase = 4;
        break;
    case 4:
        if (++s->phaseTimer <= 0x78)
            break;
        s->flags |= 4;
        win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C770), x, y, textFlag);
        s->phase = 5;
        break;
    case 5:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~4;
        s->phase = 6;
        break;
    case 6:
        if (obj_list_count_value((struct ObjList *)s->list, 3) > 10)
            break;
        s->phaseTimer = 0;
        s->phase = 7;
        break;
    case 7:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->phaseTimer = 0;
        obj_start_record(s->ring[4], (u32)s->controls->part0 + 0x18, 0);
        s->phase = 8;
        break;
    case 8:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->flags |= 4;
        win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C784), x, y, textFlag);
        s->phase = 9;
        break;
    case 9:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~4;
        s->phase = 10;
        s->phaseTimer = 0;
        break;
    case 10:
        if (!obj_flags6c_test(s->controls->part0, 1))
            break;
        if (++s->phaseTimer < 0x3C)
            break;
        win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C798), x, y, textFlag);
        s->phase = 0xB;
        break;
    case 11:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        obj_start_record(s->ring[1], (u32)s->controls->part0 + 0x18, 1);
        s->phase = 0xC;
        break;
    case 12:
        if (obj_list_count_value((struct ObjList *)s->list, 3) > 10)
            break;
        s->phaseTimer = 0;
        s->phase = 0xD;
        break;
    case 13:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->phaseTimer = 0;
        obj_release_and_flush(s->window, 0);
        win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C7AC), x, y, textFlag);
        s->phase = 0xE;
        break;
    case 14:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        win_draw_text(s->window, (u8 *)LANG_TEXT(0x11C7C0), x, y, textFlag);
        s->controls->unk50 = 2;
        s->phase = 0xF;
        break;
    case 15:
        if (obj_flush_anim(s->window) != 0)
            break;
        if (obj_list_count_value((struct ObjList *)s->list, 4) != 0)
            break;
        s->controls->unk54 = 0;
        obj_release_and_flush(s->window, 0);
        s->phase = 0;
        s->state = 2;
        break;
    }
    if (!(s->flags & 4))
    {
        node = *(u8 **)s->list;
        while (node != NULL)
        {
            next = *(u8 **)(node + 8);
            switch (*(s32 *)node)
            {
            case NODE_ORBITER_A:
            case NODE_ORBITER_B:
                obj_node_update((struct Orbiter *)node, (struct OrbiterHub *)s->controls, 0, s->list);
                break;
            case NODE_SHOT:
                obj_line_bounce_step((struct ProjObj *)node, (struct GridLinesObj *)s->controls, s->list);
                break;
            case NODE_CHILD:
            {
                u32 owner = (u32)s->list;

                if (((struct ObjWithVt *)node)->child10->flags12 & 0x10)
                {
                    obj_list_unlink((struct ObjList *)owner, (struct Obj *)node);
                    ((struct ObjWithVt *)node)->vtable->slot8.fn(node + ((struct ObjWithVt *)node)->vtable->slot8.offset, 3);
                }
                break;
            }
            }
            node = next;
        }
    }
    grid_lines_obj_step_motion((struct GridLinesObj *)s->controls, s->region, s->list);
    update_obj_list();
}

void obj_run_substates(u8 *obj)
{
    s32 count;
    s32 bestKey;
    u8 *best;
    u8 *node;
    u8 *next;
    u8 *t;
    void *list;
    u32 done;
    u16 low;

    switch (*(u32 *)(obj + 0x478))
    {
    case 0:
        *(u32 *)(obj + 0x480) = 0;
        *(s32 *)(obj + 0x47C) = 0;
        *(u32 *)(*(u8 **)(obj + 0x20) + 0x50) = 1;
        obj_init_children_classes(*(void **)(obj + 0x6C), 1);
        *(u32 *)(obj + 0x478) = 1;
    case 1:
        obj_load_scaled_anims((struct Obj *)(*(u32 *)(obj + 0x6C)), *(u32 *)(obj + 0x484));
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        timer_set((struct Timer *)(obj + 0x70), 0x1E);
        *(u32 *)(obj + 0x478) = 2;
        break;
    case 2:
        if (!timer_tick((struct Timer *)(obj + 0x70)))
            break;
        obj_init_children_sprites(*(void **)(obj + 0x6C));
        *(u32 *)(obj + 0x478) = 3;
        break;
    case 3:
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        obj_set_flag490_8(obj);
        obj_load_scaled_anims((struct Obj *)(*(u32 *)(obj + 0x6C)), 0);
        obj_init_children_classes(*(void **)(obj + 0x6C), 0);
        *(u32 *)(obj + 0x478) = 4;
        break;
    case 4:
        if (obj_list_count_value(*(void **)(obj + 0x1C), 3) == 0xB)
        {
            *(u32 *)(*(u8 **)(obj + 0x20) + 0x50) = 0;
            if (++*(s32 *)(obj + 0x47C) <= 0x28)
                break;
            *(s32 *)(obj + 0x47C) = 0;
            obj_init_pair(*(void **)(obj + 0x28), 0);
            *(u32 *)(obj + 0x478) = 5;
        }
        else
        {
            list = *(void **)(obj + 0x1C);
            list_insert(list, (struct Obj *)obj_init_bullet(heap_alloc2(0x9C, 0, gHeapTagRingItem, 0), 0x8000, 0x8000,
                                              (*(s32 *)(obj + 0x47C) << 8) / 0xB, 0x5A, 0x50, 0xB - *(s32 *)(obj + 0x47C)));
            *(s32 *)(obj + 0x47C) = *(s32 *)(obj + 0x47C) + 1;
        }
        break;
    case 5:
        *(u32 *)(obj + 0x480) = (*(u32 *)(obj + 0x480) + *(s32 *)(*(u8 **)(obj + 0x20) + 0x5C)) & 0xFFFF;
        {
            s32 cur = (*(s32 **)(obj + 0x3C))[1];
            s32 max = (*(s32 **)(obj + 0x3C))[0];

            done = 0;
            if (cur >= max)
                done = 1;
        }
        if (done)
        {
            *(u32 *)(*(u8 **)(obj + 0x20) + 0x50) = 2;
            *(u32 *)(obj + 0x478) = 6;
            *(s32 *)(obj + 0x47C) = 0;
        }
        break;
    case 6:
        if (++*(s32 *)(obj + 0x47C) > 0x78)
        {
            if (*(s32 *)(*(u8 **)(obj + 0x20) + 0x54) > *(s32 *)(obj + 0x488))
            {
                *(s32 *)(obj + 0x488) = *(s32 *)(*(u8 **)(obj + 0x20) + 0x54);
                write_var(0x1CDB, *(s32 *)(obj + 0x488));
                tween_groups_set_flag_bit(0x1EB, 1);
            }
            if (*(s32 *)(*(u8 **)(obj + 0x20) + 0x54) > *(s32 *)(obj + 0x484))
            {
                obj_set_child_table(*(void **)(obj + 0x6C));
                *(s32 *)(obj + 0x484) = *(s32 *)(*(u8 **)(obj + 0x20) + 0x54);
                if (!get_flag_bit(0x1EF))
                {
                    tween_groups_set_flag_bit(0x1EF, 1);
                    win_draw_text(*(void **)(obj + 0x38), (u8 *)LANG_TEXT(0x11C7FC),
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
                    *(u32 *)(obj + 0x478) = 0xB;
                }
                else
                {
                    win_draw_text(*(void **)(obj + 0x38), (u8 *)LANG_TEXT(0x11C810),
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
                    *(u32 *)(obj + 0x478) = 7;
                }
            }
            else
            {
                win_draw_text(*(void **)(obj + 0x38), (u8 *)LANG_TEXT(0x11C1BC),
                              (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                              (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
                *(u32 *)(obj + 0x478) = 7;
            }
        }
        t = *(u8 **)(obj + 0x20);
        *(u32 *)(t + 0x5C) = 0x10;
        *(u32 *)(t + 0x58) = 0;
        {
            s16 *f = (s16 *)(*(u8 **)t + 0x6C);
            s32 m = ~9;

            *f &= m;
            *(s16 *)(((u8 **)t)[1] + 0x6C) &= m;
        }
        break;
    case 7:
        if (obj_flush_anim(*(void **)(obj + 0x38)) == 0 && obj_children_done(*(void **)(obj + 0x6C)))
        {
            win_draw_text(*(void **)(obj + 0x38), (u8 *)LANG_TEXT(0x11C98C),
                          (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                          (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
            *(u32 *)(obj + 0x478) = 8;
        }
        t = *(u8 **)(obj + 0x20);
        *(u32 *)(t + 0x5C) = 0x10;
        *(u32 *)(t + 0x58) = 0;
        {
            s16 *f = (s16 *)(*(u8 **)t + 0x6C);
            s32 m = ~9;

            *f &= m;
            *(s16 *)(((u8 **)t)[1] + 0x6C) &= m;
        }
        break;
    case 8:
        switch (obj_flush_anim(*(void **)(obj + 0x38)))
        {
        case 1:
            obj_release_and_flush(*(void **)(obj + 0x38), 0);
            obj_init_children_sprites(*(void **)(obj + 0x6C));
            *(u32 *)(obj + 0x478) = 9;
            break;
        case 2:
        case 0x3E7:
            obj_release_and_flush(*(void **)(obj + 0x38), 0);
            obj_init_children_sprites(*(void **)(obj + 0x6C));
            *(u32 *)(obj + 0x478) = 0xA;
            break;
        }
        break;
    case 9:
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        obj_clear_flag490_8(obj);
        *(u32 *)(obj + 0x478) = 0;
        (*(s32 **)(obj + 0x3C))[1] = 0;
        (*(s32 **)(obj + 0x3C))[2] = 0;
        *(u32 *)(*(u8 **)(obj + 0x20) + 0x54) = 0;
        *(u32 *)(*(u8 **)(obj + 0x20) + 0x58) = 0;
        break;
    case 10:
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        win_draw_text(*(void **)(obj + 0x38), (u8 *)LANG_TEXT(0x11C7E8),
                      (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                      (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
        obj_clear_flag490_8(obj);
        *(u32 *)(obj + 0x478) = 0xB;
        break;
    case 11:
        if (obj_flush_anim(*(void **)(obj + 0x38)) != 0)
            break;
        obj_release_and_flush(*(void **)(obj + 0x38), 0);
        timer_set((struct Timer *)(obj + 0x70), 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 1, 0x20);
        *(u32 *)(obj + 0x474) = 6;
        break;
    }

    count = 0;
    bestKey = 0;
    best = NULL;
    node = **(u8 ***)(obj + 0x1C);
    while (node != NULL)
    {
        next = *(u8 **)(node + 8);
        switch (*(s32 *)node)
        {
        case 3:
        case 4:
            if (obj_node_update((struct Orbiter *)node, *(void **)(obj + 0x20), *(s32 *)(obj + 0x480) >> 8, *(void **)(obj + 0x1C)))
            {
                if (bestKey < *(u16 *)(node + 0x88))
                {
                    best = node;
                    bestKey = *(u16 *)(node + 0x88);
                }
            }
            else if (*(s16 *)(node + 0x8C) == 4)
            {
                count++;
            }
            break;
        case 5:
            obj_line_bounce_step((struct ProjObj *)node, *(void **)(obj + 0x20), *(void **)(obj + 0x1C));
            count++;
            break;
        case 6:
        {
            void *l = *(void **)(obj + 0x1C);

            if (((struct ObjWithVt *)node)->child10->flags12 & 0x10)
            {
                obj_list_unlink(l, (struct Obj *)node);
                ((struct ObjWithVt *)node)->vtable->slot8.fn(node + ((struct ObjWithVt *)node)->vtable->slot8.offset, 3);
            }
            break;
        }
        }
        node = next;
    }

    if (best != NULL && count < 3 && rand_scaled(0, 8) == 0)
    {
        if (*(s32 *)(*(u8 **)(obj + 0x20) + 0x58) > 3)
        {
            *(s32 *)(*(u8 **)(obj + 0x20) + 0x58) -= 4;
            low = 0;
        }
        else
        {
            low = 1;
        }
        if (rand_scaled(0, 1) == 0)
            obj_start_record(best, **(u32 **)(obj + 0x20) + 0x18, low);
        else
            obj_start_record(best, (*(u32 **)(obj + 0x20))[1] + 0x18, low);
    }

    grid_lines_obj_step_motion(*(void **)(obj + 0x20), *(void **)(obj + 0x24), *(void **)(obj + 0x1C));
    obj_wait_children_done(*(void **)(obj + 0x28));
    obj_refresh_children(*(void **)(obj + 0x6C));
    if (*(u32 *)(*(u8 **)(obj + 0x20) + 0x50) == 0)
    {
        u8 *a = **(u8 ***)(obj + 0x20);
        u16 bit = 8;
        s16 *f = (s16 *)(a + 0x6C);

        if (*f & 8)
        {
            *f &= ~8;
            (*(s32 **)(obj + 0x3C))[2] += 0x1E;
        }
        else if (*(u16 *)((*(u8 ***)(obj + 0x20))[1] + 0x6C) & bit)
        {
            *(s16 *)((*(u8 ***)(obj + 0x20))[1] + 0x6C) &= ~8;
            (*(s32 **)(obj + 0x3C))[2] += 0x1E;
        }
        obj_counter_step(*(void *volatile *)(obj + 0x3C));
    }
    else if (*(u32 *)(*(u8 **)(obj + 0x20) + 0x50) == 2)
    {
        (*(s32 **)(obj + 0x3C))[2] = 0;
        obj_counter_step(*(void **)(obj + 0x3C));
    }
    update_obj_list();
}

struct ListElem
{
    u32 state;
    u8 filler4[4];
    struct ListElem *next;
    u8 filler0C[4];
    u8 *sprite;
};

/* Per-frame scene update: the camera (obj+0x30) follows the tracked object (obj+0x20), halved and
 * clamped to 0..0x1000 / 0..0x6000; every child in the list (obj+0x1C) is drawn relative to the
 * camera with a depth (sprite+0xE) by its state; flag 8 at obj+0x490 reloads the scaled anims.
 * Last, the wave phase (obj+0x48C) advances and the BG3 HBlank scroll table that
 * start_hblank_scroll_dma reads (gUnk_03001030) starts at row 2..0x1F of obj+0x74, by its sine. */
void obj_update_children(u8 *obj)
{
    u8 *tracked;
    u8 *camera;
    s32 x;
    s32 y;
    s32 clamped;
    struct ListElem *child;
    u32 *phase;
    u32 idx;
    s32 row;
    u8 *rows;
    u8 *waveRows;
    u8 **scrollTable;
    const s16 *sineTab;

    tracked = *(u8 **)(obj + 0x20);
    x = (*(s32 *)(tracked + 0x14) + 0x8000) / 2 - 0x7800;
    y = (*(s32 *)(tracked + 0x1C) + 0x8000) / 2 - 0x5000;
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
    camera = *(u8 **)(obj + 0x30);
    obj_set_pos((struct TweenObj *)camera, x, y);
    child = *(struct ListElem **)*(u8 **)(obj + 0x1C);
    waveRows = obj + 0x74;
    while (child != NULL)
    {
        camera = *(u8 **)(obj + 0x30);
        update_obj_sprite_pos((struct BigObj *)child, *(u32 *)(camera + 0x18), *(u32 *)(camera + 0x1C));
        switch (child->state)
        {
        case 0:
        case 1:
            *(u16 *)(child->sprite + 0xE) = 0x40;
            break;
        case 7:
            *(u16 *)(child->sprite + 0xE) = 0x20;
            break;
        case 2:
            *(u16 *)(child->sprite + 0xE) = 0x80;
            break;
        case 3:
        case 4:
            *(u16 *)(child->sprite + 0xE) = 0x80;
            break;
        case 5:
        case 6:
            *(u16 *)(child->sprite + 0xE) = 0x10;
            break;
        }
        child = child->next;
    }
    if (*(u32 *)(obj + 0x490) & 8)
        obj_load_scaled_anims((struct Obj *)(*(u32 *)(obj + 0x6C)), *(u32 *)(*(u8 **)(obj + 0x20) + 0x54));
    phase = (u32 *)(obj + 0x48C);
    *phase = (*phase + 1) & 0xFF;
    sineTab = gSineTable;
    idx = *phase & 0xFF;
    row = sineTab[idx];
    if (row < 0)
        row += 0x3F;
    row = (row >> 10) + 0x10;
    scrollTable = (u8 **)&gUnk_03001030;
    if (row > 1)
    {
        if (row > 0x1F)
            row = 0x1F;
        rows = waveRows + row * 4;
    }
    else
        rows = obj + 0x78;
    *scrollTable = rows;
}

/* Sorts the object list with the copied sort routine (gUnk_03000D48), then has the copied emit
 * routine (gUnk_03000D4C) write its sprites into the OAM buffer, and keeps its result in gSys + 0x880. */
void child_states_obj_list_pass_store(void)
{
    struct ObjLists *objList;
    u32 (**emitFn)();
    struct Sys *sys;
    u32 listHead;

    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
    objList = &gUnk_0203FFB8;
    emitFn = &gUnk_03000D4C;
    listHead = objList->root;
    sys = &gSys;
    *(u32 *)&sys->oamCur = (*emitFn)(listHead, *(u32 *)&sys->oamCur);
}

/* Clears bit 3 (value 8) of the object's flag word at 0x490. */
void obj_clear_flag490_8(u8 *obj)
{
    *(u32 *)(obj + 0x490) &= -9;
}

/* Sets bit 3 (value 8) of the screen's flags word (0x490): the scaled anims get reloaded. */
void obj_set_flag490_8(u8 *obj)
{
    ((struct PhaseScreen *)obj)->flags |= 8;
}

/* While the held-keys bit 3 (Start on the GBA) is down, sets this object's state word (obj + 0x474) to 4. */
void child_states_obj_state4_if_flag8(u8 *obj)
{
    if (gSys.keys[0].pressed & 8)
        *(u32 *)(obj + 0x474) = 4;
}

/* Frees obj when bit 0 of flags is set, as the destructors' free flag asks. */
void obj_helpers_c0f8(u8 *obj, u32 flags)
{
    if (flags & 1)
        heap_free_b(obj);
}

/* Empty callback: does nothing. */
void sub_0816C110(void)
{
}

/* Adds delta to the 32-bit counter at obj+8. */
void sub_0816C114(u8 *obj, s32 delta)
{
    *(s32 *)(obj + 8) += delta;
}

/* Returns 1 once the count at obj+4 has reached the limit at obj+0, else 0. */
s32 sub_0816C11C(u8 *obj)
{
    if (*(s32 *)(obj + 4) >= *(s32 *)obj)
        return 1;
    else
        return 0;
}

/* Resets the count at obj+4 and the running total at obj+8 to zero, starting a new count. */
void sub_0816C130(u8 *obj)
{
    *(u32 *)(obj + 4) = 0;
    *(u32 *)(obj + 8) = 0;
}

/* Destroys the object's two child objects (each through its vtable's destroy slot, mode 3), then
   frees obj itself when freeObj bit 0 is set. Called as the destructor of an ObjChildren. */
void sub_0816C138(struct ObjChildren *obj, u32 freeObj)
{
    struct ChildObj *child;

    child = obj->child10;
    if (child != NULL)
        child->vtable->slot8.fn((u8 *)child + child->vtable->slot8.offset, 3);
    child = obj->child0C;
    if (child != NULL)
        child->vtable->slot8.fn((u8 *)child + child->vtable->slot8.offset, 3);
    if (freeObj & 1)
        heap_free_b(obj);
}

/* If the child (child10) has flag 0x10 set, takes obj out of the list and calls its vtable's
 * slot 8 handler with message 3. */
void sub_0816C180(struct ObjWithVt *obj, struct ObjList *list)
{
    struct ChildObj *child;

    child = obj->child10;
    if (child->flags12 & 0x10)
    {
        obj_list_unlink(list, (struct Obj *)obj);
        if (obj != NULL)
            obj->vtable->slot8.fn((u8 *)obj + obj->vtable->slot8.offset, 3);
    }
}

/* Gives obj the gClassEb98 class (stored at offset 0xC) and destroys its sprites (flags as in obj_destroy_sprites). */
void obj_destroy_eb98(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEb98;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

struct SpriteAttr12
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* Sets up obj as a sprite-carrying object of kind 6 with class gClassEb98: it gets sprite 0x415A
 * from bank 3 (mode 1) and is placed at pos, moved back by offX in x and offZ in z. Returns obj. */
u8 *obj_init_sprite_offset(u8 *obj, s32 *pos, s32 offX, s32 offZ)
{
    struct SpriteAttr12 *sprite;

    obj_init_big((struct BigObj *)obj, 6);
    *(u32 *)(obj + 0xC) = (u32)gClassEb98;
    obj_create_sprite_10((struct Obj *)obj, 3, 0x415A, 0, 0, 2);
    sprite = (struct SpriteAttr12 *)*(u8 **)(obj + 0x10);
    sprite->mode = 1;
    obj_set_fields_18((struct Obj *)obj, pos[0] - offX, pos[1], pos[2] - offZ);
    return obj;
}

/* Sets the object's fields at +0x94 (a1), +0x92 (a2), zeroes +0x8E and +0x8C is set to 4. Then loads
   record 0x13 from the object's record (+0x10) when the halfword at +0x98 is above 1, else record 0x10. */
void obj_init_fields_8c_load(u8 *obj, u32 a1, u16 a2)
{
    s32 zero;

    *(u32 *)(obj + 0x94) = a1;
    *(u16 *)(obj + 0x92) = (zero = 0, a2);
    *(u16 *)(obj + 0x8E) = zero;
    *(u16 *)(obj + 0x8C) = 4;
    if (*(u16 *)(obj + 0x98) > 1)
        obj_load_record(*(void **)(obj + 0x10), 0x13, 0, 0, zero);
    else
        obj_load_record(*(void **)(obj + 0x10), 0x10, 0, 0, zero);
}

/* Moves an orbiting object around its centre once its current motion is done: the
   angle at +0x7C (0-255) picks a point on the sine and cosine tables, scaled by the
   X and Y radii at +0x80 and +0x84 and added to the centre at +0x6C and +0x74. The
   object is then placed there with slot 0x16. */
void child_states_obj_orbit_step(u8 *obj)
{
    u8 zero = 0;
    s32 sinVal;
    s32 cosVal;
    s32 posX;
    s32 posY;
    u32 angle;
    const s16 *sineTab;

    if (obj_is_done((struct Obj *)obj))
    {
        sineTab = gSineTable;
        angle = (*(u32 *)(obj + 0x7C)) & 0xFF;
        sinVal = sineTab[angle];
        if (sinVal < 0)
            sinVal += 0x3F;
        posX = *(s32 *)(obj + 0x6C) + (sinVal >> 6) * *(s32 *)(obj + 0x80);
        cosVal = gCosineTable[angle];
        if (cosVal < 0)
            cosVal += 0x3F;
        posY = *(s32 *)(obj + 0x74) + (cosVal >> 6) * *(s32 *)(obj + 0x84);
        obj_setup_slot(obj, posX, 0, posY, 0x16, zero);
    }
}

/* Sets the object's class (its +0xC behaviour pointer) to gClassEba8, then destroys its sprites with
   obj_destroy_sprites; bit 0 of flags frees the object. */
void obj_destroy_eba8(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEba8;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

/* If other isn't marked yet and lies within about 0x8FFF (distance squared, scaled by 1/256) of obj,
   marks other (bit 0 of its flags at 0x6C), sets obj's state at 0x6C to 6 and returns 1. */
u8 obj_near_mark(u8 *obj, u8 *other)
{
    u16 markBit;
    u16 *otherFlags;
    s32 dx;
    s32 dy;

    markBit = 1;
    otherFlags = (u16 *)(other + 0x6C);
    if ((*otherFlags & markBit) != 0)
        return 0;
    dx = *(s32 *)(obj + 0x18) - *(s32 *)(other + 0x18);
    dy = *(s32 *)(obj + 0x20) - *(s32 *)(other + 0x20);
    if (((dx * dx + dy * dy) >> 8) > 0x8FFF)
        return 0;
    set_slot_value(0x37, -1);
    *otherFlags |= markBit;
    *(u32 *)(obj + 0x6C) = 6;
    return 1;
}

/* Launches proj from src: clears bit 0 of src's flags, starts proj's 0x78-frame timer, loads record 0xB
 * for proj, sets its velocity from src's speed values (scaled by 1/8) and switches proj to state 3. */
void obj_set_speed_from(u8 *proj, u8 *src)
{
    u16 *srcFlags;
    s32 mask;
    u16 cleared;
    s32 zero;
    s32 vy;

    srcFlags = (u16 *)(src + 0x6C);
    mask = -2;
    cleared = mask & *srcFlags;
    zero = 0;
    *srcFlags = cleared;
    set_slot_value(0x4C, -1);
    *(u32 *)(proj + 0x80) = 0x78;
    obj_load_record(*(void **)(proj + 0x10), 0xB, 0, 0, zero);
    vy = *(s32 *)(src + 0x7C);
    *(s32 *)(proj + 0x70) = -vy * (*(s32 *)(src + 0x78) >> 3);
    *(s32 *)(proj + 0x78) = vy * (*(s32 *)(src + 0x74) >> 3);
    *(u32 *)(proj + 0x6C) = 3;
}

/* Switches the object's class (+0x0C) to gClassEbb8, then destroys its sprites. flags go to obj_destroy_sprites. */
void obj_destroy_ebb8(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEbb8;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

struct FlagHolder
{
    u8 filler0[0x6C];
    u16 flags6C;
};

struct ObjFlagPair
{
    struct FlagHolder *first;
    struct FlagHolder *second;
    u8 filler8[0x50];
    u32 unk58;
    u32 unk5C;
};

/* Sets the pair's field 0x5C to 0x10 and its field 0x58 to 0, then clears bits 0 and 3
 * (mask ~9) of the flags word at 0x6C in both of the pair's objects. */
void obj_clear_flags_6c(struct ObjFlagPair *pair)
{
    s32 mask;

    pair->unk5C = 0x10;
    pair->unk58 = 0;
    {
        u16 *flags = &pair->first->flags6C;

        mask = -10;
        *flags = mask & *flags;
    }
    pair->second->flags6C = mask & pair->second->flags6C;
}

/* Frees obj only when bit 0 of flag is set. */
void sub_0816C3F4(u8 *obj, u32 flag)
{
    if (flag & 1)
        heap_free_b(obj);
}

/* Destroys a big object of the gClassEbc8 class: switches its class, then obj_destroy_sprites (which frees it when flags bit 0 is set). */
void obj_destroy_ebc8(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEbc8;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

/* Initialises a big object of the gClassEbc8 class: obj_init_big, then the class vtable, zeroed
 * fields at 0x6C-0x75, a 0x100 value at 0x78 and b at 0x7C. Returns obj. */
u8 *init_vt_08cdebc8(u8 *obj, u32 a, u32 b, u32 c)
{
    s32 zero;

    obj_init_big((struct BigObj *)obj, a);
    *(u32 *)(obj + 0xC) = (u32)gClassEbc8;
    *(u16 *)(obj + 0x6C) = zero = 0;
    *(u16 *)(obj + 0x6E) = zero;
    *(u16 *)(obj + 0x70) = c;
    *(u32 *)(obj + 0x74) = zero;
    *(u32 *)(obj + 0x78) = 0x100;
    *(u32 *)(obj + 0x7C) = b;
    return obj;
}

/* HBlank IRQ handler: copies the first row of the BG3 scroll table (gUnk_03001030, rows of x, y) into
 * BG3HOFS/BG3VOFS, then starts DMA channel 0 to feed the remaining rows to BG3HOFS on each scanline. */
void start_hblank_scroll_dma(void)
{
    u16 *rows;
    vu32 *dma;

    *(vu16 *)REG_ADDR_BG3HOFS = ((u16 *)gUnk_03001030)[0];
    *(vu16 *)REG_ADDR_BG3VOFS = ((u16 *)gUnk_03001030)[1];
    rows = (u16 *)gUnk_03001030;
    dma = (vu32 *)(REG_ADDR_BG3VOFS + 0x92);
    REG_DMA0CNT_H = 0;
    dma[0] = (u32)(rows + 2);
    dma[1] = REG_ADDR_BG3HOFS;
    dma[2] = 0xA6600001;
}

/* Points the task's class (offset 0x18) at gClassEb80, then removes it from the task list. flags as for
 * task_remove: bit 0 also frees the task's memory. */
void obj_remove_eb80(u8 *task, u32 flags)
{
    *(u32 *)(task + 0x18) = (u32)gClassEb80;
    task_remove((struct ListNode *)task, flags);
}

/* Initialises a freshly allocated object of class gClassEb80: inserts it into the task list with
 * priority `kind`, sets its class pointer (+0x18) and clears the two words at +0x1C and +0x20. */
u8 *init_vt_08cdeb80(u8 *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    *(u32 *)(obj + 0x18) = (u32)gClassEb80;
    *(u32 *)(obj + 0x20) = 0;
    *(u32 *)(obj + 0x1c) = 0;
    return obj;
}

/* Returns 1 when any bit of mask is set in the object's u16 flags at 0x90, else 0. */
u32 obj_flag_helpers_90_6c(u8 *obj, u32 mask)
{
    u32 bits = *(u16 *)(obj + 0x90) & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void sub_0816C4E0(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x90) &= ~mask;
}

/* Sets the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void sub_0816C4F0(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x90) |= mask;
}

/* Returns 1 if any bit of mask is set in the u16 flags at offset 0x6C of the object, otherwise 0 (the test of obj_flags6c_test). */
u32 sub_0816C500(u8 *obj, u32 mask)
{
    u32 bits = *(u16 *)(obj + 0x6C) & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x6C of the object. */
void sub_0816C510(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x6C) &= ~mask;
}

/* Sets the bits of mask in the object's flags word at 0x6C (the counterpart of obj_flags6c_test). */
void sub_0816C520(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x6C) |= mask;
}
