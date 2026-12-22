#ifndef GUARD_STRUCT_ROOM_EXIT_H
#define GUARD_STRUCT_ROOM_EXIT_H

#include "global.h"

/* A place where the bros leave the room, and where they get to (gSceneDataPtrTable: a list per room). A
 * cell is 16 pixels wide. */
struct RoomExit
{
    u8 left; /* the cells it covers */
    u8 top;
    u8 right;
    u8 bottom;
    u16 fixedPlace : 1; /* they come in at one point, else as far along the edge as they left */
    u16 dir : 3; /* the direction they walk out and in */
    u16 upperFloor : 1; /* it is on the upper floor of its cells */
    u16 toUpperFloor : 1; /* and leads to the upper floor there */
    u16 room : 9;
    u16 unk5_7 : 1;
    u8 filler6;
    u8 cellX; /* where they come in, */
    u8 cellY;
    u8 pixelX : 4; /* and the point in that cell */
    u8 pixelY : 4;
    u8 walkIn : 1; /* they walk in from the edge */
    u8 last : 1; /* the list ends here */
    u8 unkA_2 : 6;
    u8 fillerB;
};

#endif // GUARD_STRUCT_ROOM_EXIT_H
