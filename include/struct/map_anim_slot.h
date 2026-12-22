#ifndef GUARD_STRUCT_MAP_ANIM_SLOT_H
#define GUARD_STRUCT_MAP_ANIM_SLOT_H

#include "global.h"

/* A map tile animation (map_anim2_start_0805E018 starts one, map_anim_slots_update plays it). */
struct MapAnimSlot
{
    /* 0: free; 0x10: waiting for frameTimer, 0x20: next frame due; low nibble: mode (0 loop, 1 ping-pong,
     * 2 once) */
    u8 state;
    u8 filler1;
    u16 value; /* first tile it overwrites, from 0x06004000 */
    u8 sub; /* tiles per frame */
    u8 timer; /* frames left on the current frame */
    s8 limit;
    s8 index;
    u8 flags; /* bit 0: ping-pong running backwards */
    u8 filler9;
    u16 tiles[16]; /* gObjectTilesets index of each frame */
    u16 offsets[16]; /* duration of each frame */
    u8 filler4A[0x4C - 0x4A];
};

#endif // GUARD_STRUCT_MAP_ANIM_SLOT_H
