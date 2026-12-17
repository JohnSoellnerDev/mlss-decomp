/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "actor/tween_groups.h"
#include "gfx/sprite_parts.h"
#include "math/vec3_lerp.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);
#include "ram_routines.h"
#include "struct/obj_class.h"
#include "struct/voice.h"
#include "struct/sprite.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct Obj
{
    u32 unk0;
    struct Obj *unk4;
    struct Obj *unk8;
    const void *unkC;
    void *unk10;
    void *unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    u32 unk40;
    const void *unk44;
    u16 unk48;
    u16 unk4A;
    u16 unk4C;
    u8 filler4E[0x52 - 0x4E];
    u16 unk52;
    u16 unk54;
    u16 unk56;
    u16 unk58;
    u16 unk5A;
    u8 filler5C[0x64 - 0x5C];
    void *unk64;
};

struct ObjList
{
    struct Obj *head;
    struct Obj *tail;
    u32 count;
};

/* two groups of three child objects after the first word */
struct Triples
{
    u32 unk0;
    struct Obj *kids[2][3];
};

/* The four 2-bit priority fields of a sprite's attribute byte (Sprite.unk1F). */
struct Prio4Bits
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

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
    s32 unk8;             // +8..+0x1C: the text run (struct Voice)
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

extern const u8 gTweenGroupVtable[];
extern const u8 gClassEad8[];
extern const u8 gClassEae8[];
extern s16 gUnk_0300102C;
extern const u8 gUnk_082138FA[];
extern const u8 gObjScript08213a04[];
extern const void *gChildTableByLang[];
extern const u8 gClassEac8[];
extern const u8 gObjScript08213936[];
extern const u8 gObjScript08213b8a[];
extern const s16 gAnimLangSingleChild[];
extern const u8 gPackedGfxBufferTag[];
extern u32 gUnk_03001028;
extern void (*gUnk_03000C84)(const u8 *src, void *dst);

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

static inline void obj_run_behavior(struct Obj *child)
{
    if (child != 0)
    {
        struct ObjClass *cls = (struct ObjClass *)child->unkC;

        cls->unkC((u8 *)child + cls->unk8, 3);
    }
}

static inline u32 child_is_done(struct Obj *child)
{
    if (child->unk44 == 0)
    {
        return 1;
    }
    if (child->unk40 == 1)
    {
        return 1;
    }
    return 0;
}

/* a child is finished when it has no script left or its mode is 1 */
static inline u32 child_finished(struct Obj *child)
{
    if (child->unk44)
    {
        if (child->unk40 == 1)
        {
            return 1;
        }
        return 0;
    }
    return 1;
}
void cpu_fast_set(void *src, void *dst, u32 control);

/* point a child at a script and restart it */
static inline void child_set_script(struct Obj *child, const u8 *script)
{
    child->unk44 = script;
    child->unk48 = 0;
    child->unk40 = 0;
}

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
extern void fill_rect_4bpp_clip(void);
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
void text_stream_step(void);
void driver_tables_init(void *block, const void *params);
void set_03001074(void *fn);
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
    size = (u32)thunk_set_r0_91_jump - (u32)iwram_overlay;
    win[17] = (s32)heap_alloc_raw(0, size, gHeapTagWindowBig);
    zero = 0;
    cpu_fast_set(&zero, (void *)win[17], 0x01000000 | ((size / 4) & 0x1FFFFF));
    driver_tables_init((void *)win[17], gDriverParams);
    set_03001074(text_stream_step);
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

void cpu_set(const void *src, void *dst, u32 ctl);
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

void voice_setup_params(void *voice, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h, u32 i);
void voice_set_data_ptr(void *voice, u32 a, u32 b, void *ptr);

/* The window setup code indexes a DialogObj as an array of s32 words. */
enum DialogWord
{
    WIN_SPRITE = 0,         /* the "more" arrow / choice cursor */
    WIN_VOICE = 2,          /* +8: the text run (struct Voice) */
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
    voice_setup_params(win + WIN_VOICE, win[WIN_FRAME], 0x20, 0xC,
                       (((0x20 - win[WIN_W]) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 0);
    voice_set_data_ptr(win + WIN_VOICE, 0, 6, src + 2);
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

extern void frame_9slice_tiles(void);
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
    voice_setup_params(win + WIN_VOICE, win[WIN_FRAME], 0x20, 0xC,
                       (((0x20 - win[WIN_W]) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 2);
    voice_set_data_ptr(win + WIN_VOICE, 0, 6, src + 2);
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

extern u8 gUnk_03000374[];
extern const u8 *gDialogJumpTargetFlagNonzero;
extern const u8 *gDialogJumpTargetFlagZero;
extern void frame_9slice_tiles_routine(void);
u32 track_run(void *track);
void *memcpy(void *dst, const void *src, unsigned long n);
u32 layout_text_run();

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

                c = (u16)track_run((u8 *)win + 8);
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
                    struct Voice run;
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
                    voice_set_data_ptr((u8 *)win + 8, 0, (u8)x, (void *)win->text);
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
