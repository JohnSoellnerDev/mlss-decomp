#ifndef GUARD_STRUCT_CLASS_OBJ_H
#define GUARD_STRUCT_CLASS_OBJ_H

#include "global.h"

struct ClassObj
{
    struct VtEntry *vtable;
    s32 posX;
    s32 posY;
    u8 fillerC[0x14 - 0xC];
    u16 unk14;
    u8 filler16[0x18 - 0x16];
    u16 vy;
    u8 filler1A[0x1C - 0x1A];
    u16 unk1C;
    u8 filler1E[0x20 - 0x1E];
    u16 unk20;
    u8 filler22[0x24 - 0x22];
    u8 state;
    u8 kind;
    u8 filler26[0x28 - 0x26];
    u8 width;  /* collision box (obj_overlap_box), centred on the position */
    u8 height;
    u8 filler2A[0x2C - 0x2A];
    u8 byte2C;
    u8 byte2D;
    u8 filler2E[0x30 - 0x2E];
    const void *klass;
    u16 classIdx;
    u16 timer; /* bit 0: blinking/animating, bit 8: the button for this object is held */
    u32 angle; /* low half: frames left of the blink */
    struct SpriteObj *childA;
    struct SpriteObj *childB;
    s32 floorY; /* the floor under the object (its y when it lands) */
};

#endif // GUARD_STRUCT_CLASS_OBJ_H
