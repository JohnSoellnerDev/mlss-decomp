#ifndef GUARD_STRUCT_WATER_SHOT_H
#define GUARD_STRUCT_WATER_SHOT_H

#include "global.h"
#include "struct/dir.h"

class Bro;
class FieldMap;
class FieldObj;
struct MapTile;
struct RoomZone;
struct RoomZoneTable;
struct Sprite;

/* Water that a bro spits out (Room.shots). It flies until it hits an object or a wall; its position,
 * boxes and side bits work like those of class FieldObj. */
class WaterShot
{
public:
    u32 slot         : 3; /* its place in Room.shots */
    u32 kind         : 3; /* TOOL_SPRAY, TOOL_SPIT: flies; TOOL_SPIT_ALL: stands in front of the bro */
    u32 active       : 1;
    u32 depthLayer   : 4;
    u32 dir          : 3;
    u32 onUpperFloor : 1;
    u32 solid        : 1; /* objects and walls push it back out */

    /* 0x02 */
    u16 objSides  : 4; /* the sides an object was hit on */
    u16 tileSides : 4; /* and a wall */
    u8 filler3[5];

    s32 posX; /* 0x08 */
    s32 posY;
    s32 posZ;
    s32 zOffset;
    s32 prevX; /* 0x18: the frame before */
    s32 prevY;
    s32 prevZ;
    s32 prevZOffset;

    u16 speed; /* 0x28: per frame */
    s16 speedX;
    s16 speedY;
    u16 travelled;
    u16 range; /* it is gone after that way */

    u16 tileBoxWidth; /* 0x32: box with the map */
    u16 tileBoxHeight;
    u16 tileBoxDepth;

    u16 boxWidth; /* 0x38: box with other objects */
    u16 boxHeight;
    u16 boxDepth;
    s8 startFrame; /* 0x3E: animation frame it starts with (wrapped to the animation's length) */
    u8 filler3F;

    FieldMap *map; /* 0x40: the map it flies over (FieldMap::tile_at) */
    Sprite *sprite;
    Bro *owner; /* 0x48: the bro who spat it */

    WaterShot(u32 slot);

    /* Starting and ending its flight */
    void start(u32 kind, Bro *bro, s32 frame);
    void end();

    /* Moving it */
    void step(FieldObj **list, u32 count);
    void store_previous();
    void resolve_contacts(FieldObj **list, s32 count);
    u8 stop_at_tiles();
    void settle_on_tiles();

    /* The map and the zones it meets */
    MapTile *tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop);
    RoomZone *find_zone(RoomZoneTable *table);

    /* Its sprite */
    void create_sprite();
    void update_priority();
    void place_sprite(s16 camX, s16 camY);
};

#endif /* GUARD_STRUCT_WATER_SHOT_H */
