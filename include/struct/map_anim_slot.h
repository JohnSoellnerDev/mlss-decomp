#ifndef GUARD_STRUCT_MAP_ANIM_SLOT_H
#define GUARD_STRUCT_MAP_ANIM_SLOT_H

#include "global.h"

/* MapAnimSlot.state: the high nibble says what the slot does, the low nibble is its mode */
#define MAP_ANIM_MODE_LOOP 0
#define MAP_ANIM_MODE_PINGPONG 1
#define MAP_ANIM_MODE_ONCE 2
#define MAP_ANIM_WAITING 0x10   /* shows a frame until timer runs out */
#define MAP_ANIM_NEXT_FRAME 0x20 /* the next frame is due */

/* A running tile animation of a map: replaces tileCount tiles from vramTile on. */
struct MapAnimSlot
{
    u8 state; /* 0: free */
    u8 filler1;
    u16 vramTile;
    u8 tileCount;
    u8 timer;
    s8 frameCount;
    s8 frame;
    u8 turns; /* ping-pong: turns so far; odd while running backwards */
    u8 filler9;
    u16 tilesets[16]; /* gObjectTilesets entry of each frame */
    u16 durations[16];
    u8 filler4A[0x4C - 0x4A];
};

/* One frame of a tile animation in ROM. */
struct MapAnimFrame
{
    u16 tileset;
    u16 duration; /* with MAP_ANIM_FRAME_LAST */
};

#define MAP_ANIM_FRAME_LAST 0x8000

/* One tile animation of a map's list in ROM (gAnimListTable). */
struct MapAnimEntry
{
    u8 flags; /* MAP_ANIM_ENTRY_* */
    u32 mode : 2; /* MAP_ANIM_MODE_* */
    u32 vramTile : 10;
    u32 tileCount : 5;
    const struct MapAnimFrame *frames;
};

#define MAP_ANIM_ENTRY_ON_DEMAND 0x40 /* not started with the map (map_anim2_start_0805BCCC does it) */
#define MAP_ANIM_ENTRY_LAST 0x80

#endif // GUARD_STRUCT_MAP_ANIM_SLOT_H
