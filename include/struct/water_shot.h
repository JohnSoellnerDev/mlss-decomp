#ifndef GUARD_STRUCT_WATER_SHOT_H
#define GUARD_STRUCT_WATER_SHOT_H

#include "global.h"
#include "struct/dir.h"

struct FieldMap;
struct FieldObj;
struct Sprite;

/* Water that a bro spits out (Room.shots). It flies until it hits an object or a wall; its position,
 * boxes and side bits work like those of struct FieldObj. */
struct WaterShot
{
    u8 slot        : 3; /* its place in Room.shots */
    u8 kind        : 3; /* TOOL_SPRAY, TOOL_SPIT: flies; TOOL_SPIT_ALL: stands in front of the bro */
    u8 active      : 1;
    u32 depthLayer : 4;
    enum Dir8 dir : 3;
    u8 onUpperFloor : 1;
    u8 solid        : 1; /* objects and walls push it back out */

    /* 0x02 */
    unsigned objSides : 4; /* the sides an object was hit on */
    u8 tileSides      : 4; /* and a wall */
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

    struct FieldMap *map; /* 0x40: the map it flies over (field_map_tile_at) */
    struct Sprite *sprite;
    struct FieldObj *owner; /* 0x48: the bro who spat it */
};

#endif /* GUARD_STRUCT_WATER_SHOT_H */
