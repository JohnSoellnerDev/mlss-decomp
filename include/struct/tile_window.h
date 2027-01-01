#ifndef GUARD_TILE_WINDOW_H
#define GUARD_TILE_WINDOW_H

/* The window layer's tilemap manager (battle/tile_window.cpp). Windows draw into a RAM copy of two 32x20 BG
 * tilemaps; every run of cells they change is queued as a span, and TileWindow::flush copies the spans to
 * VRAM. */

#define TILE_WINDOW_SLOT_COUNT 12
#define TILE_WINDOW_SPAN_COUNT 32
#define TILE_WINDOW_NODE_COUNT 8

/* Bytes of the RAM tilemap: two 32x20 maps of u16 cells. */
#define TILE_WINDOW_MAP_SIZE 0xA00

/* Cells in a row of a tilemap, and in a whole tilemap. */
#define TILE_WINDOW_MAP_WIDTH 32
#define TILE_WINDOW_MAP_CELLS (TILE_WINDOW_MAP_WIDTH * 20)

class TileHeap;

/* One window's rectangle of tiles. */
struct TileSlot
{
    /* Where it is on the tilemap */
    u8 column; /* of the top left cell in the tilemap */
    u8 row;
    u8 width;           /* in tiles (0: the slot is unused) */
    u8 height;          /* in tiles */
    u16 tiles     : 14; /* width * height */
    u16 map       : 1;  /* which of the two tilemaps it is on */
    u16 allocated : 1;

    /* Its cells in the RAM tilemap */
    u16 len;   /* cells from pos to the rectangle's last one, plus 1 */
    u16 pos;   /* cell of the top left corner */

    /* Its tile graphics */
    u8 *block; /* the tile graphics in VRAM (NULL: none allocated) */
    u8 *spare;
};

/* `len` tilemap cells from cell `start` that still have to be copied to VRAM. */
struct SpanNode
{
    SpanNode *next;
    s16 start;
    s16 len;
};

/* Nodes of a second list, which nothing uses */
struct TileWindowNode
{
    TileWindowNode *next;
    u32 data[3];
};

class TileWindow
{
public:
    /* The window rectangles and the spans waiting for VRAM */
    TileSlot slots[TILE_WINDOW_SLOT_COUNT];
    SpanNode spanPool[TILE_WINDOW_SPAN_COUNT];
    SpanNode *freeSpans;  /* unused nodes of spanPool */
    SpanNode *dirtySpans; /* waiting for TileWindow::flush, sorted by start */

    /* The nodes of the second list */
    TileWindowNode nodePool[TILE_WINDOW_NODE_COUNT];
    TileWindowNode *freeNodes;
    TileWindowNode *usedNodes;

    /* The tile blocks and the RAM tilemap */
    TileHeap *tileHeaps[2]; /* free lists of each tilemap's tile block (BattleScript::create_text) */
    u16 *tilemap;           /* TILE_WINDOW_MAP_SIZE bytes */

    TileWindow();
    ~TileWindow();

    /* Showing the layer and sending it to VRAM */
    void load_frames();
    void show();
    void free_blocks();
    void flush();

    /* Giving a window its rectangle */
    void slot_set(u8 idx, u32 tilemap, u32 column, u32 row, u32 width, u32 height);
    void slot_release(u8 idx);

    /* Its tiles */
    void slot_alloc(u8 idx, u8 palette);
    void *slot_tiles(u8 idx);
    void slot_set_tiles(u8 slotIdx, u8 *src, u8 palette);
    void slot_queue_tiles(u8 idx, void *tiles, u32 firstTile, u32 tileCount);

    /* Drawing into a window */
    void slot_draw_frame(u8 slot, u8 rect_index, u32 kind);
    void slot_draw_text(u8 slotIdx, u32 x, u32 y, u8 *text, u8 color);
    void slot_draw_number(u8 idx, u32 x, u32 y, u32 value, u8 palette, u32 align);
    void slot_fill(u8 idx, u32 colors);

    /* Changing the cells of the RAM tilemap */
    void mark_changed(s32 start, s32 len);
    void fill_rows(u32 map, u16 *src, u32 rows, u32 value);
    void copy_rect(u32 map, u32 x, u32 y, s32 w, s32 h, u16 *src, u32 add);
    void clear_rect(u32 map, u32 x, u32 y, s32 width, s32 height);
};

#endif /* GUARD_TILE_WINDOW_H */
