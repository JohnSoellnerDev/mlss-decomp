#ifndef GUARD_STRUCT_MAP_TILE_H
#define GUARD_STRUCT_MAP_TILE_H

#include "global.h"

/* The collision tile of a map cell: a floor, and above it a block from floor + height to floor + height +
 * top. Heights are in 8 pixels, twice that when `doubled` is set. */
struct MapTile
{
    u8 floorSlope : 3; /* 4: rises to the right, 5: to the left, 6: to the back */
    u8 kind       : 4;
    u8 openTop    : 1; /* the block has no upper end for who asks for it (map_tile_heights) */
    u32 floor     : 4;
    u32 height    : 4;

    u8 blockShape : 4; /* 8-15: the half or corner of the cell that is solid; 4-6: slope of its top */
    u8 top        : 4;

    u32 prio     : 2; /* OAM priority of objects on the floor */
    u32 prioTop  : 2; /* and of those on the block */
    u8 prioFinal : 1; /* no need to look at the cells further back */
    u8 layers    : 2;
    u8 doubled   : 1;
};

enum TileKind /* MapTile.kind */
{
    TILE_KIND_HARD = 1,         /* where its shape is TILE_HARD: cannot be dug */
    TILE_KIND_SURF_SLOPE = 2,   /* the surfing bros glide up its slope */
    TILE_KIND_MINI_PASSAGE = 3, /* only mini Mario fits through */
    TILE_KIND_LEDGE = 5,        /* passed by objects without FieldObj.passesLedges */
    TILE_KIND_SHOTS_PASS = 6,
    TILE_KIND_LEDGE_SHOTS_PASS = 7,
    TILE_KIND_HAMMER_PASSES = 8, /* on the layers the bro is not on */
    TILE_KIND_NONE = 15          /* not there for the objects */
};

/* MapTile.floorSlope and MapTile.blockShape. The ones from 8 on are only for blocks: the part of the cell
 * that is solid. */
enum TileShape
{
    TILE_HARD = 1,   /* with TILE_KIND_HARD: stops objects without FieldObj.passesHardFloor */
    TILE_SECRET = 3, /* a bro who steps on it changes the map (room_mark_link); `layers` is the number */
    TILE_RISES_RIGHT = 4,
    TILE_RISES_LEFT,
    TILE_RISES_BACK,

    BLOCK_BACK_HALF = 8,
    BLOCK_FRONT_HALF,
    BLOCK_RIGHT_HALF,
    BLOCK_LEFT_HALF,
    BLOCK_BACK_RIGHT, /* the half behind a diagonal, to the right */
    BLOCK_FRONT_RIGHT,
    BLOCK_BACK_LEFT,
    BLOCK_FRONT_LEFT,
};

/* A height of a MapTile (floor, height, top) in the units of the positions */
#define TILE_HEIGHT(tile, field) (((tile)->field << 11) << (tile)->doubled)

/* The top of the block is a slope. */
#define BLOCK_SLOPES(tile) ((u32)(tile)->blockShape - TILE_RISES_RIGHT <= 2)

static inline u32 tile_block_shape(struct MapTile *tile)
{
    return tile->blockShape;
}

static inline u8 tile_open_top(struct MapTile *tile)
{
    return tile->openTop;
}

/* The slope and the shape of a tile taken from its whole word: for the loops that pass the addresses of
 * several locals to map_tile_heights. With the fields these addresses change their registers or stack
 * slots. */
#define MAP_TILE_FLOOR_SLOPE(tile)  ((*(u32 *)(tile) << 29) >> 29)
#define MAP_TILE_BLOCK_SHAPE(tile)  ((*(u32 *)(tile) << 12) >> 28)
#define MAP_TILE_SHAPE_MASKED(tile) ((*(u32 *)(tile) & 0xF0000) >> 16)

#endif /* GUARD_STRUCT_MAP_TILE_H */
