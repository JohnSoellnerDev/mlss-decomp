#ifndef GUARD_MINIGAME_TILE_RING_H
#define GUARD_MINIGAME_TILE_RING_H

#include "global.h"

/* TileRing.cursor: where the next tile goes in the 32x32 ring */
struct RingCursor
{
    u8 col  : 5;
    u8 row  : 5;
    u8 rest : 6;
};

/* Surface.kind */
enum SurfaceKind
{
    SURFACE_SOLID = 0, /* flat-topped ground, or no ground at all */
    SURFACE_SLOPE = 1, /* one-tile slope: tiles 0xCF, 0xF0, 0x1EF, 0x210 */
    SURFACE_SLOPE_FLIPPED = 2,
    SURFACE_SLOPE2_B_FLIPPED = 3, /* second tile of a two-tile slope: 0xF2, 0x1A7 */
    SURFACE_SLOPE2_A_FLIPPED = 4, /* first tile of a two-tile slope: 0xF1, 0x1A6 */
    SURFACE_SLOPE2_A = 5,
    SURFACE_SLOPE2_B = 6
};

/* The ground of a map column: the first row from the top whose tile is ground, and the shape of its top. */
struct Surface
{
    s32 row  : 8; /* 0-31, or 32 when the column has no ground */
    s32 kind : 4; /* enum SurfaceKind */
    s32 rest : 20;
};

/* A scrolling background layer: a 32x32 tilemap that follows the camera over a larger map, and the
 * ground surface of every map column. */
class TileRing
{
public:
    /* The ring tilemap and where the next tile goes */
    u16 ring[0x400];
    RingCursor cursor;

    /* The map it scrolls over, and its ground */
    u16 *mapBuf; /* the unpacked map (TileRing::init_packed) */
    u16 *srcMap;
    Surface *surfaces; /* of each map column (TileRing::scan_surfaces) */

    /* Where it is */
    u32 vramDest; /* where TileRing::copy_to_vram copies the ring to */
    s32 lastX;

    s32 lastY;
    u16 tileCol;
    u16 tileRow;
    u16 mapW;
    u16 mapH;

    TileRing();
    ~TileRing();

    /* Setting it up */
    void init_packed(const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y, s32 vramDest,
                     Surface *surfaces);
    void init(u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest, Surface *surfaces);
    void free_buffers();

    /* Scrolling and copying to VRAM */
    void scroll(u32 x, u32 y);
    void copy_to_vram();

    /* The ground at a point */
    s16 ground_y(s32 pos);
    s16 ground_y_below(s32 xpos, s32 ypos);
    s32 slope_step(s32 pos);
    s32 ground_angle(s32 x, s32 y);

private:
    /* Finding the ground of the map */
    void scan_surfaces();
    Surface scan_column(u32 col);
    Surface tile_surface(u16 tile, s32 row);

    /* The ground tile at a point */
    Surface column_surface(u32 x);
    Surface surface_above(u32 x, u32 y);
    Surface surface_below(u32 x, u32 y);
};

#endif /* GUARD_MINIGAME_TILE_RING_H */
