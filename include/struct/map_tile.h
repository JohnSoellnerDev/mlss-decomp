#ifndef GUARD_STRUCT_MAP_TILE_H
#define GUARD_STRUCT_MAP_TILE_H

#include "global.h"

/* The collision tile of a map cell: a floor, and above it a block from floor + height to floor + height +
 * top. Heights are in 8 pixels, twice that when `doubled` is set. */
struct MapTile
{
    u32 floorSlope : 3; /* 4: rises to the right, 5: to the left, 6: to the back */
    u32 kind       : 4;
    u32 openTop    : 1; /* the block has no upper end for who asks for it (FieldMap::map_tile_heights) */
    u32 floor      : 4;
    u32 height     : 4;

    u32 blockShape : 4; /* 8-15: the half or corner of the cell that is solid; 4-6: slope of its top */
    u32 top        : 4;

    u32 prio      : 2; /* OAM priority of objects on the floor */
    u32 prioTop   : 2; /* and of those on the block */
    u32 prioFinal : 1; /* no need to look at the cells further back */
    u32 layers    : 2;
    u32 doubled   : 1;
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
    TILE_SECRET = 3, /* a bro who steps on it changes the map (Room::mark_link); `layers` is the number */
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

#endif /* GUARD_STRUCT_MAP_TILE_H */
