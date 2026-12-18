#ifndef GUARD_STRUCT_STEP_OBJ_H
#define GUARD_STRUCT_STEP_OBJ_H

#include "global.h"

/* A field object moved against the map by obj_step_tile_collide. Positions are fixed point,
 * 0x1000 is one map cell. */
/* StepObj.flags20D as bits */
struct StepObjFlags20DBits
{
    u8 unused0 : 5;
    u8 b5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union StepObjFlags20DByte
{
    u8 byte;
    struct StepObjFlags20DBits bits;
} __attribute__((packed));

/* StepObj.flags210 as bits */
struct StepObjFlags210Bits
{
    u8 b0 : 1;
    u8 unused1 : 7;
} __attribute__((packed));

union StepObjFlags210Byte
{
    u8 byte;
    struct StepObjFlags210Bits bits;
} __attribute__((packed));

struct StepObj
{
    u8 filler0;
    s8 link01;
    u8 flags2; /* bits 5-7: facing */
    u8 filler3;
    s32 x;
    u8 filler8[0xC - 0x8];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB; /* height above posZ */
    u8 filler1C[0x20 - 0x1C];
    struct Tile *tile20;
    u8 w24;
    u8 sides25;
    u8 ground26;
    u8 filler27[0x2E - 0x27];
    u8 flags2E;
    u8 filler2F;
    struct StepVt *table;
    s32 tgtX;
    s32 tgtY;
    s32 tgtZ;
    s32 tgtZB;
    u8 filler44[0x20C - 0x44];
    u8 flags20C;
    union StepObjFlags20DByte flags20D;
    u8 filler20E[0x210 - 0x20E];
    union StepObjFlags210Byte flags210;
    u8 filler211[0x216 - 0x211];
    u8 flags216;
    u8 filler217[0x230 - 0x217];
    s32 savedX;
    s32 savedY;
    u8 filler238[0x23E - 0x238];
    s16 unk23E;
    u8 filler240[0x250 - 0x240];
    s32 accum250;
    u8 filler254[0x258 - 0x254];
    s32 speed258;
    s32 counter25C;
    u8 filler260[0x278 - 0x260];
    u16 boxW; /* box used for the ceiling probes */
    u16 sizeZ;
    u16 boxH;
    u16 sizeX; /* box used for the floor probes */
    u16 sizeY;
    u8 filler282[0x290 - 0x282];
    u8 *world;
};

#endif // GUARD_STRUCT_STEP_OBJ_H
