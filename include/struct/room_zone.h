#ifndef GUARD_STRUCT_ROOM_ZONE_H
#define GUARD_STRUCT_ROOM_ZONE_H

#include "global.h"

/* A box in the room that starts a script when a bro is in it (find_table_entry). A cell is 16 pixels wide,
 * heights are in 8 pixels. */
struct RoomZone
{
    u8 cellX;
    u8 cellY;
    u8 width;
    u8 depth;
    u8 z; /* bits 0-6; ZONE_ALWAYS */
    u8 height; /* bits 0-6, 0x7F: no upper end; ZONE_ENDS_ACTION */
    u8 trigger; /* bits 0-1, enum ZoneTrigger */
    u8 script[4];
} __attribute__((packed));

#define ZONE_SIZE_MASK 0x7F
#define ZONE_ALWAYS(zone) ((zone)->z >> 7) /* also while he stays in it or flies over it */
#define ZONE_ENDS_ACTION(zone) ((zone)->height >> 7) /* an action of both bros is ended first */

enum ZoneTrigger
{
    ZONE_TOUCH, /* he touches it */
    ZONE_INSIDE, /* he stands well inside */
    ZONE_BUTTON /* and presses his button (3: the same) */
};

#define ZONE_TRIGGER(zone) ((zone)->trigger & 3)

/* What Room.zoneTable points at; the zones lie before it. */
struct RoomZoneTable
{
    u8 enterScript[4]; /* runs when the bros come in */
    u8 count;
    u8 offset[2]; /* back to the first zone */
};

#endif // GUARD_STRUCT_ROOM_ZONE_H
