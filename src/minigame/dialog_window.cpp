/* agbcc: -fno-builtin */
/* The text window of the minigames, with its frame, typing, scrolling and questions, and a canvas of tiles:
 * lines, dots, rectangles and triangles. */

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
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "struct/vec.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "text/text_printer.h"
#include "text/text_system.h"

/* What text_print_char returns for a text code: DLG_CODE | code, with the code in the lower five bits */
#define DLG_CODE_MASK 0xFFE0

#define DLG_CODE   0xFF00
#define DLG_CHAR   0 /* no code: a character was printed */
#define DLG_PAGE   1 /* clear the window and start again at the top */
#define DLG_FAST   3 /* print the rest up to the next stop at once */
#define DLG_CHOICE 4 /* a choice starts here */
#define DLG_END    10
#define DLG_PLACE  11 /* + byte: the page goes to the top, the middle or the bottom (enum TextPlace) */
#define DLG_WAIT   12 /* + byte: frames to wait */
#define DLG_BRANCH 13 /* + byte: goes to one of two texts (by whether the byte is 0), then back */
#define DLG_STOP   17 /* + byte: wait for A (byte 1: another arrow), or let the player choose */

const u32 gDialogEmptyTile[] = {
#include "data/minigame/dialog_window/gDialogEmptyTile.inc"
};

const u32 gWindowTileGraphics[][8] = {
#include "data/minigame/dialog_window/gWindowTileGraphics.inc"
};

#define CANVAS_EMPTY_TILE 0x100

/* Windows stay 4 px inside the 240x160 screen. */
#define WIN_MARGIN 4

/* From the window to the point its tail shows at */
#define TAIL_HEIGHT 12

#define WIN_MAX_RIGHT     (240 - WIN_MARGIN)
#define WIN_MAX_BOTTOM    (160 - WIN_MARGIN)
#define DLG_KEYS_PREVIOUS (DPAD_LEFT | DPAD_UP)
#define DLG_KEYS_NEXT     (DPAD_RIGHT | DPAD_DOWN)
#define SE_DIALOG_CURSOR  0x4E
#define SE_DIALOG_CHOOSE  0x60

/* The signs that show whether an entry of a list is the chosen one */
u8 *gDialogJumpTargetFlagNonzero = (u8 *)"\xFF-\xFF\n";

u8 *gDialogJumpTargetFlagZero = (u8 *)"\xFF)\xFF\n";

extern u8 span_fill_rows[];
extern u8 span_extents_line[];
extern u8 span_clear_rows[];
extern u8 dot2x2_4bpp_clip[];
extern u8 pixel_4bpp_clip[];
extern u8 dot3x3_4bpp_clip[];
extern u8 line_3px_4bpp[];
extern u8 line_1px_4bpp[];

/* ==========================================================================
 * The canvas: drawing into tiles
 * ========================================================================== */

/* Makes a canvas of 16x16 tiles on a BG layer, with a palette that goes from black to white. Its tiles are
   in the heap `heap`; with hasSpans it can fill polygons. */
TileCanvas::TileCanvas(u16 layer, u16 charBlock, u16 screenBlock, u16 palette, s32 heap, bool hasSpans)
{
    s32 i;
    s32 j;
    u16 *map;
    u32 size;
    u8 *code;

    tilesBlock = NULL;
    tiles = NULL;
    spansBlock = NULL;
    spans = NULL;
    charBase = NULL;
    mapBase = NULL;

    this->palette = NULL;
    codeBlock = NULL;
    this->code = NULL;

    /* the tiles come from the heap that is asked for */
    if (heap == 0)
        tilesBlock = heap_alloc_block(0, CANVAS_SIZE + 31, "KKCG");
    else
        tilesBlock = heap_alloc_block(1, CANVAS_SIZE + 31, "KKCG");

    /* the tiles start on a multiple of 32 bytes, and are cleared */
    tiles = (u32 *)(((u32)tilesBlock + 31) & ~31);
    CpuFastFill(0, tiles, CANVAS_SIZE);
    this->hasSpans = hasSpans;

    /* with spans the canvas can fill polygons: it gets a row buffer */
    if (hasSpans != 0)
    {
        spansBlock = heap_alloc_block(0, CANVAS_SPANS_SIZE + 3, "SCAN");
        spans = (u32 *)(((u32)spansBlock + 3) & ~3);
    }

    /* the numbers are kept in their ranges */
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    charBase = BG_TILES(charBlock, 0);
    mapBase = BG_MAP(screenBlock);
    this->palette = BG_PALETTE(palette);

    /* the screen map: first, every tile is empty */
    map = mapBase;
    for (i = 0; i < 32 * 32; i++)
        map[i] = TILEMAP_PALETTE(palette) | CANVAS_EMPTY_TILE;

    /* the first 16 by 16 tiles are the canvas, numbered in order */
    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            map[i * 32 + j] = (i * 16 + j) | TILEMAP_PALETTE(palette);
    }

    /* the palette goes from black to white */
    ramp_palette(31, 31, 31);

    /* an empty tile is copied after the canvas tiles */
    CpuFastCopy(gDialogEmptyTile, charBase + CANVAS_SIZE, TILE_SIZE_4BPP);
    CpuFastCopy(tiles, charBase, CANVAS_SIZE);
    scrollX = -56;
    scrollY = -16;

    /* Gives a dialog or a window its BG layer, with the layer's number as its priority. */
    switch (layer)
    {
    case 0:
        REG_BUF_BG0CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock);
        hofs = &REG_BUF_BG0HOFS;
        vofs = &REG_BUF_BG0VOFS;
        break;

    case 1:
        REG_BUF_BG1CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(1);
        hofs = &REG_BUF_BG1HOFS;
        vofs = &REG_BUF_BG1VOFS;
        break;

    case 2:
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(2);
        hofs = &REG_BUF_BG2HOFS;
        vofs = &REG_BUF_BG2VOFS;
        break;

    case 3:
        REG_BUF_BG3CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(3);
        hofs = &REG_BUF_BG3HOFS;
        vofs = &REG_BUF_BG3VOFS;
        break;
    }

    /* the drawing routines are copied to the heap, to run from there */
    size = tile_canvas_routines_end - tile_canvas_routines;
    codeBlock = heap_alloc_block(0, size + 3, "KKDR");
    code = (u8 *)(((u32)codeBlock + 3) & ~3);
    CpuCopy32(tile_canvas_routines, code, size);
    this->code = code;
}

TileCanvas::~TileCanvas()
{
    heap_free(codeBlock);
    if (spansBlock != NULL)
        heap_free(spansBlock);

    heap_free(tilesBlock);
}

void TileCanvas::scroll(s32 scrollX, s32 scrollY)
{
    this->scrollX = scrollX;
    this->scrollY = scrollY;
}

/* The canvas' tiles go to VRAM, and its scroll position to the layer. */
void TileCanvas::upload()
{
    dma_copy_or_queue(tiles, charBase, CANVAS_SIZE, 32, DMA_NEXT_VBLANK);
    *hofs = scrollX;
    *vofs = scrollY;
}

void TileCanvas::clear()
{
    CpuFastFill(0, tiles, CANVAS_SIZE);
}

/* Fills a rectangle. */
void TileCanvas::fill_rect(const s32 *rect, u16 color)
{
    ((void (*)(u32 *, const s32 *, u32))(code + (fill_rect_4bpp_clip - tile_canvas_routines)))(tiles, rect,
                                                                                               color);
}

/* Draws a dot of 3x3 pixels. */
void TileCanvas::draw_dot3(u32 x, u32 y, u16 color)
{
    ((void (*)(u32 *, u32, u32, u32))(code + (dot3x3_4bpp_clip - tile_canvas_routines)))(tiles, x, y, color);
}

void TileCanvas::draw_pixel(u32 x, u32 y, u16 color)
{
    ((void (*)(u32 *, u32, u32, u32))(code + (pixel_4bpp_clip - tile_canvas_routines)))(tiles, x, y, color);
}

/* Draws a dot of 2x2 pixels. */
void TileCanvas::draw_dot2(u32 x, u32 y, u16 color)
{
    ((void (*)(u32 *, u32, u32, u32))(code + (dot2x2_4bpp_clip - tile_canvas_routines)))(tiles, x, y, color);
}

/* Draws a line of three pixels between two points. */
void TileCanvas::draw_thick_line(const Vec2 *line, u16 color)
{
    ((void (*)(u32 *, const Vec2 *, u32))(code + (line_3px_4bpp - tile_canvas_routines)))(tiles, line, color);
}

/* Draws a line of one pixel between two points. */
void TileCanvas::draw_line(const Vec2 *line, u16 color)
{
    ((void (*)(u32 *, const Vec2 *, u32))(code + (line_1px_4bpp - tile_canvas_routines)))(tiles, line, color);
}

/* Fills the canvas' palette with 16 steps from black to the given color. */
void TileCanvas::ramp_palette(u16 red, u16 green, u16 blue)
{
    u16 colors[16];

    for (s32 i = 0; i < 16; i++)
    {
        colors[i] =
            lerp_step(0, red, 16, i) | (lerp_step(0, green, 16, i) << 5) | (lerp_step(0, blue, 16, i) << 10);
    }

    CpuFastCopy(colors, palette, PALETTE_SIZE);
}

/* Sets a color of the canvas' palette. */
void TileCanvas::set_color(u32 index, u16 red, u16 green, u16 blue)
{
    palette[index] = red | (green << 5) | (blue << 10);
}

/* Empties the rows to fill: each starts at 10000 and ends at -10000. */
void TileCanvas::clear_spans()
{
    if (hasSpans)
        ((void (*)(u32 *, u32, s32))(code + (span_clear_rows - tile_canvas_routines)))(spans, 10000, -10000);
}

/* Adds the edges of a triangle to the rows to fill. corners has four entries, the last is the first again. */
void TileCanvas::add_triangle(const Vec2 *corners)
{
    if (hasSpans)
    {
        ((void (*)(u32 *, const Vec2 *))(code + (span_extents_line - tile_canvas_routines)))(spans,
                                                                                             &corners[0]);
        ((void (*)(u32 *, const Vec2 *))(code + (span_extents_line - tile_canvas_routines)))(spans,
                                                                                             &corners[1]);
        ((void (*)(u32 *, const Vec2 *))(code + (span_extents_line - tile_canvas_routines)))(spans,
                                                                                             &corners[2]);
    }
}

/* Fills the polygon whose edges have been added, when the canvas has a row buffer. */
void TileCanvas::fill_spans(u16 color)
{
    if (hasSpans)
    {
        ((void (*)(u32 *, u32 *, u32))(code + (span_fill_rows - tile_canvas_routines)))(tiles, spans, color);
    }
}

/* ==========================================================================
 * Text windows: setup and frame
 * ========================================================================== */

/* Makes a text window on a BG layer. */
DialogWindow::DialogWindow(u16 layer, u16 charBlock, u16 screenBlock, u16 palette)
{
    s32 i;
    s32 j;
    u16 *map;
    u32 size;
    u32 codeSize;
    const u8 *src;
    u8 *code;
    u16 slot;
    s8 prio;

    /* the text system and the window's frame tiles are set up */
    text_insert_alloc();
    tilesBlock = NULL;
    frame.tiles = NULL;
    frame.frameTiles = heap_alloc_block(1, 9 * TILE_SIZE_4BPP, "KKMR");
    build_frame_tiles(gWindowTileGraphics);

    /* the frame starts small, at two by two tiles */
    frame.y = 0;
    frame.x = 0;
    frame.height = 2;
    frame.width = 2;

    charBase = NULL;
    mapBase = NULL;
    this->palette = NULL;
    printerBlock = NULL;
    codeBlock = NULL;
    this->code = NULL;

    /* the window starts idle: no text and no choice */
    state = DIALOG_DONE;
    wait = 0;
    returnText = NULL;
    choiceCount = 0;
    choice = 0;
    startChoice = 0;
    soundOn = 0;
    soundId = 0;

    /* the character block, map and palette are kept in their ranges */
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    charBase = BG_TILES(charBlock, 0);
    mapBase = BG_MAP(screenBlock);

    this->palette = BG_PALETTE(palette);

    /* the text palette: a brighter one on a Game Boy Player */
    src = gTextPalettes;
    if (gSys.gbPlayer)
        src += 32; /* the brighter one */

    CpuFastCopy(src, this->palette, PALETTE_SIZE);

    /* the frame's tiles go to the heap and are cleared */
    tilesBlock = heap_alloc_block(1, DIALOG_TILES_SIZE + 31, "KKMG");
    if (tilesBlock == NULL)
        return;

    frame.tiles = (u8 *)(((u32)tilesBlock + 31) & ~31);
    CpuFastFill(0, frame.tiles, DIALOG_TILES_SIZE);
    CpuFill32(0, &printer, sizeof(printer));

    /* the screen map: empty tiles, and the top 12 rows are numbered */
    map = mapBase;
    for (i = 0; i < 32 * 32; i++)
        map[i] = TILEMAP_PALETTE(palette) | DIALOG_EMPTY_TILE;

    for (i = 0; i < 12; i++)
    {
        for (j = 0; j < 32; j++)
            map[i * 32 + j] = (i * 32 + j) | TILEMAP_PALETTE(palette);
    }

    /* the frame and an empty tile are copied to the character block */
    CpuFastCopy(frame.tiles, charBase, DIALOG_TILES_SIZE);
    CpuFastCopy(gDialogEmptyTile, charBase + DIALOG_TILES_SIZE, TILE_SIZE_4BPP);

    /* Gives a canvas or a window its BG layer, with the layer's number as its priority. */
    switch (layer)
    {
    case 0:
        REG_BUF_BG0CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock);
        hofs = &REG_BUF_BG0HOFS;
        vofs = &REG_BUF_BG0VOFS;
        break;

    case 1:
        REG_BUF_BG1CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(1);
        hofs = &REG_BUF_BG1HOFS;
        vofs = &REG_BUF_BG1VOFS;
        break;

    case 2:
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(2);
        hofs = &REG_BUF_BG2HOFS;
        vofs = &REG_BUF_BG2VOFS;
        break;

    case 3:
        REG_BUF_BG3CNT = BGCNT_SCREENBASE(screenBlock) | BGCNT_CHARBASE(charBlock) | BGCNT_PRIORITY(3);
        hofs = &REG_BUF_BG3HOFS;
        vofs = &REG_BUF_BG3VOFS;
        break;
    }

    /* the printer's glyph routines go to a block, then the text printer is set up */
    size = glyph_routines_end - glyph_routines;
    printerBlock = heap_alloc_block(0, size, "bbw_");
    CpuFastFill(0, printerBlock, size);
    text_printer_init(printerBlock, gFonts);
    text_set_control_handler(text_insert_command);

    /* the frame's drawing routine is copied to RAM */
    codeSize = dialog_frame_routine_end - dialog_frame_routine;
    codeBlock = heap_alloc_block(0, codeSize + 3, "KKMG");
    if (codeBlock == NULL)
        return;

    code = (u8 *)(((u32)codeBlock + 3) & ~3);
    CpuCopy32(dialog_frame_routine, code, codeSize);
    this->code = code;

    /* the dialog sprites (cursor and tail) are loaded */
    sprite_load_tiles(2, SPRITE_DIALOG, -1, 1);
    sprite_load_tile_map(2, SPRITE_DIALOG, -1, 1);
    obj_palettes_load(2, PALETTES_BUBBLES, 0, 0, 0, &slot, -1);
    prio = layer & 3;

    /* the cursor and the tail are sprites on the window's layer */
    cursor = sprite_new(2, SPRITE_DIALOG, 0, -1, -1, -1, -1);
    cursor->prio0 = prio & 3;
    cursor->depth = DEPTH_LAST;
    tail = sprite_new(2, SPRITE_DIALOG, 0, -1, -1, -1, -1);
    tail->prio0 = prio & 3;
    tail->depth = DEPTH_LAST;
}

/* Makes the nine tiles of a window's frame from three: gfx[0] is the middle (tile 8), gfx[1] a side (tile 0)
 * and gfx[2] a corner (tile 4). The other sides and corners are these two mirrored and turned. */
void DialogWindow::build_frame_tiles(u32 (*gfx)[8])
{
    u32(*dst)[8];
    s32 i;
    s32 j;

    CpuFill32(0, frame.frameTiles, 9 * TILE_SIZE_4BPP);
    CpuFastCopy(gfx[1], frame.frameTiles, TILE_SIZE_4BPP);
    CpuFastCopy(gfx[2], frame.frameTiles[4], TILE_SIZE_4BPP);
    dst = frame.frameTiles;

    for (i = 0; i < 8; i++)
    {
        frame.frameTiles[1][i] = gfx[1][7 - i];
        frame.frameTiles[5][i] = gfx[2][7 - i];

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

/* Opens a window without a frame for a text, at (x, y) but inside the screen. A text starts with its width
 * and its height in tiles. */
void DialogWindow::open_plain(u8 *text, s32 x, s32 y)
{
    clear();
    frame.x = x;
    if (x < WIN_MARGIN)
        frame.x = WIN_MARGIN;

    frame.y = y;
    if (y < WIN_MARGIN)
        frame.y = WIN_MARGIN;

    frame.width = text[0];
    frame.height = text[1];
    if (frame.x + frame.width * 8 > WIN_MAX_RIGHT)
        frame.x = WIN_MAX_RIGHT - frame.width * 8;
    if (frame.y + frame.height * 8 > WIN_MAX_BOTTOM)
        frame.y = WIN_MAX_BOTTOM - frame.height * 8;

    text_printer_setup(&printer, frame.tiles, 32, 12, (32 - frame.width) * 8 + 12, 0, 0, 6, 1, 0);
    text_set_string(&printer, 0, 6, text + 2);

    /* Goes to the start of a text. */
    wait = 0;
    returnText = NULL;
    choiceCount = 0;
    choice = 0;
    startChoice = 0;
    state = DIALOG_PRINTING;

    sprite_turn_off(cursor);
    *hofs = -frame.x;
    *vofs = -frame.y;
    upload_tiles();
}

/* Frees the window's sprites and buffers. */
DialogWindow::~DialogWindow()
{
    *hofs = 0;
    *vofs = 0;
    sprite_delete(cursor);
    sprite_delete(tail);

    if (codeBlock != NULL)
        heap_free(codeBlock);
    if (printerBlock != NULL)
        heap_free(printerBlock);

    if (tilesBlock != NULL)
        heap_free(tilesBlock);
    if (frame.frameTiles != NULL)
        heap_free(frame.frameTiles);

    text_insert_free();
}

/* The width of the window for a text, in tiles. */
s32 DialogWindow::text_width(u8 *text)
{
    s32 width = text[0] + 4;

    if (width > 3)
    {
        if (width > 30)
            width = 30;
    }
    else
        width = 3;

    return width;
}

/* The height of the window for a text, in tiles: its lines and the frame. */
s32 DialogWindow::text_height(u8 *text)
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

/* Opens a window with its frame for a text, at (x, y) but inside the screen. */
void DialogWindow::open(u8 *text, s32 x, s32 y)
{
    clear();
    frame.x = x;
    if (x < WIN_MARGIN)
        frame.x = WIN_MARGIN;

    frame.y = y;
    if (y < WIN_MARGIN)
        frame.y = WIN_MARGIN;

    frame.width = text_width(text);
    frame.height = text_height(text);
    if (frame.x + frame.width * 8 > WIN_MAX_RIGHT)
        frame.x = WIN_MAX_RIGHT - frame.width * 8;
    if (frame.y + frame.height * 8 > WIN_MAX_BOTTOM)
        frame.y = WIN_MAX_BOTTOM - frame.height * 8;

    text_printer_setup(&printer, frame.tiles, 32, 12, (32 - frame.width) * 8 + 12, 0, 0, 6, 1, 2);
    text_set_string(&printer, 0, 6, text + 2);
    ((void (*)(DialogFrame *))(code + (dialog_frame_draw - dialog_frame_routine)))(&frame);

    /* Goes to the start of a text. */
    wait = 0;
    returnText = NULL;
    choiceCount = 0;
    choice = 0;
    startChoice = 0;
    state = DIALOG_PRINTING;

    sprite_turn_off(cursor);
    *hofs = -frame.x;
    *vofs = -frame.y;
    upload_tiles();
}

/* ==========================================================================
 * Speech bubbles: where the window goes
 * ========================================================================== */

/* Opens a window for what somebody at (x, y) says: above them or, if there is no room, below, with the tail
 * pointing at them. */
void DialogWindow::say(u8 *text, s32 x, s32 y, u32 flags)
{
    s32 boxX;
    s32 width = text_width(text);
    s32 widthPx = width << 3;
    s32 height = text_height(text);
    s32 heightPx = height << 3;

    /* left, right, or centred over the speaker */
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

    /* the window goes above the speaker */
    s32 boxY = (y - heightPx) - TAIL_HEIGHT;
    if (boxY < WIN_MARGIN)
    {
        if (boxY) /* makes no difference */
            boxY = y + TAIL_HEIGHT;
        else
            boxY = y + TAIL_HEIGHT;
    }

    /* the window stays inside the screen */
    if (boxX < WIN_MARGIN)
        boxX = WIN_MARGIN;
    if (boxY < WIN_MARGIN)
        boxY = WIN_MARGIN;

    if (boxX + widthPx > WIN_MAX_RIGHT)
        boxX = WIN_MAX_RIGHT - widthPx;
    if (boxY + heightPx > WIN_MAX_BOTTOM)
        boxY = WIN_MAX_BOTTOM - heightPx;

    /* the speaker stays between the edges of the window */
    if (boxX + 16 > x)
        boxX = x - 16;
    else if ((boxX + widthPx) - 16 < x)
        boxX = (x - widthPx) + 16;

    /* when the window covers the speaker, it moves above or below him */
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

    /* the window opens with the text */
    open(text, boxX, boxY);

    /* a side tail or an ordinary tail */
    if ((flags & 0xF0) == DIALOG_SIDE_TAIL)
        sprite_set_anim(tail, DIALOG_ANIM_SIDE_TAIL, -1, NULL, 0);
    else
        sprite_set_anim(tail, DIALOG_ANIM_TAIL, -1, NULL, 0);

    if ((flags & 0xF00) == DIALOG_MIRROR_TAIL)
        tail->flipX = 1;

    sprite_turn_on(tail);

    /* a speaker above the middle of the window: the tail is at the top and points up */
    if (frame.y + ((frame.height / 2) * 8) >= y)
    {
        tail->y = frame.y + 4;
        tail->flipY = 1;
    }
    else
    {
        tail->y = (frame.y + ((frame.height - 1) * 8)) + 4;
        tail->flipY = 0;
    }

    /* the tail points at the speaker, within the width of the window */
    tail->x = (x <= frame.x + 16)
                  ? (frame.x + 16)
                  : ((x >= frame.x + ((frame.width - 2) * 8)) ? (frame.x + ((frame.width - 2) * 8)) : x);
}

/* ==========================================================================
 * Reading the text: characters, codes and choices
 * ========================================================================== */

/* One frame of a text window: prints the next character (all of them up to the next stop once A is pressed),
 * with the typing sound, and runs the text codes. Returns DIALOG_BUSY while it runs, 0 once the text has
 * ended, and after a choice the chosen one (1 for the first) or DIALOG_CANCEL for B. */
u32 DialogWindow::step()
{
    KeyRecord *input = &gSys.keys[0];
    s32 c; /* the character or text code, then a code's byte argument */

    while (1)
    {
        u32 code;

        switch (state)
        {
        case DIALOG_PRINTING:
        case DIALOG_FAST:
            /* a pause in the text: it counts down, or ends at once when A is pressed */
            if (wait != 0)
            {
                if ((input->pressed & A_BUTTON) == 0)
                {
                    wait--;
                    return DIALOG_BUSY;
                }

                wait = 0;
                state = DIALOG_FAST;
            }

            /* the next character or text code is printed */
            c = text_print_char(&printer);

            /* the text is at its end: the cursor goes off */
            if (c == 0)
            {
                sprite_turn_off(cursor);
                state = DIALOG_DONE;
                continue;
            }

            /* text codes are numbers in a range; other values are characters */
            code = ((c & DLG_CODE_MASK) == DLG_CODE) ? (c & 0x1F) : DLG_CHAR;
            switch (code)
            {
            case DLG_CHAR:
                /* in a fast text a character does not wait */
                if (state == DIALOG_FAST)
                    continue;

                /* A speeds the text up from here on */
                if (input->pressed & A_BUTTON)
                    state = DIALOG_FAST;

                /* the typing sound starts once for each text */
                if (soundOn == 0)
                {
                    play_sound(soundId, -1);
                    soundOn = 1;
                }

                /* one character per frame: a pause of one frame */
                wait = 1;
                return DIALOG_BUSY;

            case DLG_PAGE:
                /* a new page: the cursor goes off, then the frame is drawn */
                sprite_turn_off(cursor);
                ((void (*)(DialogFrame *))(this->code + (dialog_frame_draw - dialog_frame_routine)))(&frame);
                printer.x = 12;
                printer.y = 20;

                wait = 0;
                returnText = NULL;
                choiceCount = 0;
                choice = startChoice;
                printer.text++;

                state = DIALOG_PRINTING;
                return DIALOG_BUSY;

            case DLG_FAST:
                state = DIALOG_FAST;
                continue;

            case DLG_CHOICE:
                /* a choice: its place is noted for the cursor */
                choicePos[choiceCount][0] = frame.x + printer.x + 11;
                choicePos[choiceCount][1] = frame.y + printer.y - 7;

                /* the text sound stops when the choices come */
                if (choiceCount == 0 && soundOn != 0)
                {
                    sound_stop_song(soundId);
                    soundOn = 0;
                }

                /* the cursor starts on the start choice */
                if (choiceCount == startChoice)
                {
                    sprite_set_anim(cursor, DIALOG_ANIM_HAND, -1, NULL, 0);
                    sprite_turn_on(cursor);
                    cursor->x = choicePos[choiceCount][0];
                    cursor->y = choicePos[choiceCount][1];
                }

                choiceCount++;
                continue;

            case DLG_END:
                if (soundOn != 0)
                {
                    sound_stop_song(soundId);
                    soundOn = 0;
                }

                /* with no branch to return to, the window is done */
                if (returnText == NULL)
                {
                    sprite_turn_off(cursor);
                    state = DIALOG_DONE;
                    return DIALOG_BUSY;
                }

                /* the text goes back to where a branch left it */
                printer.text = returnText;
                returnText = NULL;
                continue;

            case DLG_PLACE:
            {
                /* the text says where the next lines go: top, middle or bottom */
                c = *printer.text;
                printer.text++;
                s32 height = text_measure_pages(printer, 0) & 0xFFFF;
                s32 y = 0;

                switch (c)
                {
                case TEXT_PLACE_TOP:
                    y = 9;
                    break;

                case TEXT_PLACE_MIDDLE:
                    y = ((s16)((frame.height - 1) * 8) - height + 10) >> 1;
                    break;

                case TEXT_PLACE_BOTTOM:
                {
                    s16 rows = frame.height - 1;

                    y = rows * 8 - height - 4;
                    break;
                }
                }

                /* the text is printed at the chosen height */
                text_set_string(&printer, 0, y, printer.text);
                continue;
            }

            case DLG_WAIT:
                /* a pause of the given frames */
                wait = *printer.text;
                printer.text++;

                if (soundOn != 0)
                {
                    sound_stop_song(soundId);
                    soundOn = 0;
                }

                continue;

            case DLG_BRANCH:
                /* a branch: the text goes to one of two places, by a flag, and comes back later */
                c = *printer.text;
                printer.text++;
                returnText = printer.text;

                if (c != 0)
                    printer.text = gDialogJumpTargetFlagNonzero;
                else
                    printer.text = gDialogJumpTargetFlagZero;

                continue;

            case DLG_STOP:
                /* the text stops: with choices, the window waits for a choice */
                if (choiceCount != 0)
                {
                    state = DIALOG_CHOOSE;
                    printer.text++;
                    return DIALOG_BUSY;
                }

                if (soundOn != 0)
                {
                    sound_stop_song(soundId);
                    soundOn = 0;
                }

                /* the arrow shows that the text goes on; its kind comes from the script */
                if (*printer.text == 1)
                    sprite_set_anim(cursor, DIALOG_ANIM_OTHER_ARROW, -1, NULL, 0);
                else
                    sprite_set_anim(cursor, DIALOG_ANIM_ARROW, -1, NULL, 0);

                sprite_turn_on(cursor);

                /* in the bottom right corner */
                cursor->x = frame.x + (frame.width << 3) - 8;
                cursor->y = frame.y + frame.height * 8 - 8;

                state = DIALOG_WAIT_KEY;
                printer.text++;
                return DIALOG_BUSY;

            default:
                sprite_turn_off(cursor);
                state = DIALOG_DONE;
                return DIALOG_BUSY;
            }

            break;

        case DIALOG_WAIT_KEY:
            /* the arrow waits for A; then the text goes on */
            if (input->pressed & A_BUTTON)
            {
                sprite_turn_off(cursor);
                state = DIALOG_PRINTING;
                continue;
            }

            return DIALOG_BUSY;

        case DIALOG_CHOOSE:
            /* the choice moves with the keys and wraps around at the ends */
            if (input->pressed & DLG_KEYS_PREVIOUS)
            {
                if (--choice < 0)
                    choice = choiceCount - 1;

                play_sound(SE_DIALOG_CURSOR, -1);
            }
            else if (input->pressed & DLG_KEYS_NEXT)
            {
                if (++choice >= choiceCount)
                    choice = 0;

                play_sound(SE_DIALOG_CURSOR, -1);
            }

            /* the cursor is at the chosen answer */
            cursor->x = choicePos[choice][0];
            cursor->y = choicePos[choice][1];

            /* A picks the answer: its number is returned */
            if (input->pressed & A_BUTTON)
            {
                play_sound(SE_DIALOG_CHOOSE, -1);
                sprite_turn_off(cursor);
                state = DIALOG_PRINTING;
                return choice + 1;
            }

            /* B cancels the choice */
            if (input->pressed & B_BUTTON)
            {
                play_sound(SE_DIALOG_CHOOSE, -1);
                sprite_turn_off(cursor);
                state = DIALOG_PRINTING;
                return DIALOG_CANCEL;
            }

            return DIALOG_BUSY;

        /* nothing left to print: the window is done */
        case DIALOG_DONE:
        default:
            return 0;
        }
    }
}

/* ==========================================================================
 * Closing, updating and sliding the window
 * ========================================================================== */

/* The window's tiles go to VRAM, in place of a copy that is still pending. */
void DialogWindow::upload_tiles()
{
    dma_cancel_request(charBase);
    dma_copy_or_queue(frame.tiles, charBase, DIALOG_TILES_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Empties the window, with flush nonzero in VRAM too. */
void DialogWindow::close(u8 flush)
{
    clear();
    if (flush != 0)
        upload_tiles();
}

/* Empties the window and hides the cursor and the tail. */
void DialogWindow::clear()
{
    CpuFastFill(0, frame.tiles, DIALOG_TILES_SIZE);
    sprite_turn_off(cursor);
    sprite_turn_off(tail);
}

/* One frame of a text window (DialogWindow::step), then its tiles go to VRAM. */
s32 DialogWindow::update()
{
    u32 status;

    status = step();
    upload_tiles();
    return status;
}

/* Starts sliding the window to (x, y), kept inside the screen; hides the cursor and the tail. */
void DialogWindow::slide_to(s32 x, s32 y, s32 frames)
{
    slideTime = 0;
    slideLength = frames;
    if (x < WIN_MARGIN)
        x = WIN_MARGIN;
    if (y < WIN_MARGIN)
        y = WIN_MARGIN;

    s32 width = frame.width << 3;
    if (x + width > WIN_MAX_RIGHT)
        x = WIN_MAX_RIGHT - width;

    s32 height = frame.height << 3;
    if (y + height > WIN_MAX_BOTTOM)
        y = WIN_MAX_BOTTOM - height;

    slideX = x;
    slideY = y;
    sprite_turn_off(cursor);
    sprite_turn_off(tail);
}

/* One frame of a slide. Returns 1 once it is over. */
bool DialogWindow::slide_step()
{
    if (slideTime > slideLength)
        return true;

    *hofs = -smoothstep_lerp(frame.x, slideX, slideLength, slideTime);
    *vofs = -smoothstep_lerp(frame.y, slideY, slideLength, slideTime);
    slideTime += 1;
    return false;
}
