#ifndef GUARD_TILE_WINDOW_H
#define GUARD_TILE_WINDOW_H

/* The window layer's tilemap manager (battle/tile_window.c). Windows draw into a RAM copy of two 32x20 BG
 * tilemaps; every run of cells they change is queued as a span, and tile_window_flush copies the spans to
 * VRAM. */

#define TILE_WINDOW_SLOT_COUNT 12
#define TILE_WINDOW_SPAN_COUNT 32
#define TILE_WINDOW_NODE_COUNT 8

/* Bytes of the RAM tilemap: two 32x20 maps of u16 cells. */
#define TILE_WINDOW_MAP_SIZE 0xA00

/* Cells in a row of a tilemap, and in a whole tilemap. */
#define TILE_WINDOW_MAP_WIDTH 32
#define TILE_WINDOW_MAP_CELLS (TILE_WINDOW_MAP_WIDTH * 20)

struct TileHeap;

/* One window's rectangle of tiles. */
struct TileSlot
{
    u8 column; /* of the top left cell in the tilemap */
    u8 row;
    u8 width;           /* in tiles (0: the slot is unused) */
    u8 height;          /* in tiles */
    u16 tiles     : 14; /* width * height */
    u16 map       : 1;  /* which of the two tilemaps it is on */
    u16 allocated : 1;

    u16 len;   /* cells from pos to the rectangle's last one, plus 1 */
    u16 pos;   /* cell of the top left corner */
    u8 *block; /* the tile graphics in VRAM (NULL: none allocated) */
    u8 *spare;
};

/* `len` tilemap cells from cell `start` that still have to be copied to VRAM. */
struct SpanNode
{
    struct SpanNode *next;
    s16 start;
    s16 len;
};

/* Nodes of a second list, which nothing uses */
struct TileWindowNode
{
    struct TileWindowNode *next;
    u32 data[3];
};

struct TileWindow
{
    struct TileSlot slots[TILE_WINDOW_SLOT_COUNT];
    struct SpanNode spanPool[TILE_WINDOW_SPAN_COUNT];
    struct SpanNode *freeSpans;  /* unused nodes of spanPool */
    struct SpanNode *dirtySpans; /* waiting for tile_window_flush, sorted by start */
    struct TileWindowNode nodePool[TILE_WINDOW_NODE_COUNT];
    struct TileWindowNode *freeNodes;
    struct TileWindowNode *usedNodes;
    struct TileHeap *tileHeaps[2]; /* free lists of each tilemap's tile block (battle_script_create_text) */
    u16 *tilemap;                  /* TILE_WINDOW_MAP_SIZE bytes */
};

#endif /* GUARD_TILE_WINDOW_H */
