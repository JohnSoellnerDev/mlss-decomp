#ifndef GUARD_STRUCT_SUB_OBJ_H
#define GUARD_STRUCT_SUB_OBJ_H

#include "global.h"

/* SubObj.unk12 as bits */
struct SubObjUnk12Bits
{
    u8 unused0 : 1;
    u8 mode : 2;
    u8 unused3 : 2;
    u8 bit5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union SubObjUnk12Byte
{
    u8 byte;
    struct SubObjUnk12Bits bits;
} __attribute__((packed));

/* SubObj.unk11 as bits */
struct SubObjUnk11Bits
{
    u8 unused0 : 2;
    u8 mode : 2;
    u8 unused4 : 2;
    u8 bit6 : 1;
    u8 unused7 : 1;
} __attribute__((packed));

union SubObjUnk11Byte
{
    u8 byte;
    struct SubObjUnk11Bits bits;
} __attribute__((packed));

/* SubObj.unk1F as bits */
struct SubObjUnk1FBits
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
} __attribute__((packed));

union SubObjUnk1FByte
{
    u8 byte;
    struct SubObjUnk1FBits bits;
} __attribute__((packed));

struct SubObj
{
    u16 unk00;
    u16 unk02;
    u16 unk04;
    u16 unk06;
    u8 filler8[0xC - 0x8];
    u16 unkC;
    u16 unkE;
    u8 filler10;
    union SubObjUnk11Byte unk11;
    union SubObjUnk12Byte unk12;
    u8 filler13;
    void *owner14;
    s32 h;
    u8 filler1C[0x1F - 0x1C];
    union SubObjUnk1FByte unk1F;
    u8 filler20;
    u8 unk21;
    u8 filler22[0x24 - 0x22];
    u8 dir : 3;
    u8 rest24 : 5;
    u8 filler25[0x368 - 0x25];
    u8 *table;
};

#endif // GUARD_STRUCT_SUB_OBJ_H
