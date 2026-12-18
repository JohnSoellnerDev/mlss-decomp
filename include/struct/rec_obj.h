#ifndef GUARD_STRUCT_REC_OBJ_H
#define GUARD_STRUCT_REC_OBJ_H

#include "global.h"

/* A sprite animation object as obj_load_record sets it up from its record table (tab38: a header,
 *    then the offset of each record). */
/* RecObj.priority as bits */
struct RecObjPriorityBits
{
    u8 p0 : 2;
    u8 p1 : 2;
    u8 p2 : 2;
    u8 p3 : 2;
} __attribute__((packed));

union RecObjPriorityByte
{
    u8 byte;
    struct RecObjPriorityBits bits;
} __attribute__((packed));

struct RecObj
{
    s16 x;
    s16 y;
    s16 scaleX;
    s16 scaleY;
    s16 pa; /* x and y scale applied to the part offsets (0x100 = 1) */
    s16 pd;
    s16 angleS;
    u16 group;
    u8 ctrlLo;
    u8 flip;
    u8 flags12;
    u8 flags13;
    u16 palMask;
    u8 filler16[0x1F - 0x16];
    union RecObjPriorityByte priority;
    s8 step20;
    u8 id21;
    u8 frame22;
    u8 cell23;
    u8 byte24;
    u8 count25;
    u8 byte26;
    u8 byte27;
    u8 byte28;
    u8 flags29;
    s16 remaining2A;
    s16 travelled2C;
    u16 tileBase;
    u8 filler30[0x38 - 0x30];
    u8 *tab38;
    u8 *table3C;
    s32 result40;
    u8 *ptr44;
    u32 *ptr48;
    u8 *buf4C;
    u8 *data50;
    s32 unk54;
    u8 filler58[0x5C - 0x58];
    void (*cb5C)(void *, s32);
    s32 cbArg60;
};

#endif // GUARD_STRUCT_REC_OBJ_H
