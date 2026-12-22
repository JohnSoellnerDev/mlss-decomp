#ifndef GUARD_STRUCT_MAP_TILE_H
#define GUARD_STRUCT_MAP_TILE_H

#include "global.h"

/* The collision tile of a map cell: a floor, and above it a block from floor + height to floor + height + top.
 * Heights are in 8 pixels, twice that when `doubled` is set. */
struct MapTile
{
    u8 floorSlope : 3; /* 4: rises to the right, 5: to the left, 6: to the back */
    u8 kind : 4;
    u8 openTop : 1; /* the block has no upper end when map_tile_heights's flag is set */
    u32 floor : 4;
    u32 height : 4;
    u8 blockShape : 4; /* 8-15: the half or corner of the cell that is solid; 4-6: slope of its top */
    u8 top : 4;
    u32 prio : 2; /* OAM priority of objects on the floor */
    u32 prioTop : 2; /* and of those on the block */
    u8 prioFinal : 1; /* no need to look at the cells further back */
    u8 layers : 2;
    u8 doubled : 1;
};

static inline u32 tile_block_shape(struct MapTile *tile)
{
    return tile->blockShape;
}

static inline u8 tile_open_top(struct MapTile *tile)
{
    return tile->openTop;
}

/* The slope and the shape of a tile taken from its whole word. */
#define MAP_TILE_FLOOR_SLOPE(tile) ((*(u32 *)(tile) << 29) >> 29)
#define MAP_TILE_BLOCK_SHAPE(tile) ((*(u32 *)(tile) << 12) >> 28)
#define MAP_TILE_SHAPE_MASKED(tile) ((*(u32 *)(tile) & 0xF0000) >> 16)

#endif // GUARD_STRUCT_MAP_TILE_H
