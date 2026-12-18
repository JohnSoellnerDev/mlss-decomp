#ifndef GUARD_STRUCT_SPRITE_OBJ_H
#define GUARD_STRUCT_SPRITE_OBJ_H

#include "global.h"

struct SpritePart;

/* The four 2-bit priority fields of SpriteObj.flags1F. */
struct Attr1F
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
} __attribute__((packed));

/* SpriteObj.flags1F as bits; lo2 and b23 are two 2-bit layer levels (sync_levels_with_list) */
struct SpriteObjFlags1FBits
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 b45 : 2;
    u8 b67 : 2;
} __attribute__((packed));

union SpriteObjFlags1FByte
{
    u8 byte;
    struct SpriteObjFlags1FBits bits;
} __attribute__((packed));

/* SpriteObj.flags76 as bits */
struct SpriteObjFlags76Bits
{
    u8 unused0 : 1;
    u8 mode : 2;
    u8 mid3 : 3;
    u8 unused6 : 2;
} __attribute__((packed));

union SpriteObjFlags76Byte
{
    u8 byte;
    struct SpriteObjFlags76Bits bits;
} __attribute__((packed));

struct SpriteObj
{
    u16 x;
    u16 attr1;
    u16 unk4;
    u16 unk6;
    struct SpriteEntry *entry;
    u16 unk0C;
    u16 unkE;
    u8 unk10;
    u8 flags11;
    u8 unk12;
    u8 flags13;
    s32 unk14;
    s32 unk18;
    u16 unk1C;
    u8 unk1E;
    union SpriteObjFlags1FByte flags1F;
    u8 unk20;
    u8 unk21;
    u8 filler22[0x24 - 0x22];
    u8 unk24;
    u8 unk25;
    u8 filler26[0x28 - 0x26];
    struct SpriteObj *ring;
    struct SpriteObj *owner;
    struct SpriteObj *child;
    struct SpriteObj *activeNext;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    s8 boxMinX; /* box around the position, in pixels */
    s8 boxMaxX;
    s8 boxMinZ;
    s8 boxMaxZ;
    s8 boxMinY;
    s8 boxMaxY;
    u8 filler4A[0x4C - 0x4A];
    void (*callback)(struct SpriteObj *);
    u8 filler50[0x54 - 0x50];
    u32 unk54;
    u32 handlers[4]; /* [0]: the link handler (PartHandler), [1..3]: its arguments */
    void (*unk68)(struct SpriteObj *);
    s32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    union SpriteObjFlags76Byte flags76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 unk7A;
    u16 unk7C;
    u8 flags7E;
    u8 filler7F;
    u32 target;
    s32 unk84;
    s32 unk88;
    s32 unk8C;
    u8 filler90[0x94 - 0x90];
    u32 checkB;
    u8 filler98[0x9C - 0x98];
    u32 mode;
    s32 unkA0;
    u32 phaseTimer;
    s32 phase;
    u16 timer;
    u16 timer2;
    u8 fillerB0[0xB2 - 0xB0];
    s16 unkB2;
    u8 fillerB4[0xB8 - 0xB4];
    u16 b8;
    u8 fillerBA[0xBE - 0xBA];
    u8 popupShown; /* 1 while number_popup shows this object's number */
    u8 fillerBF[0xC3 - 0xBF];
    u8 ofsX;
    u8 ofsY;
    s8 unkC5;
    u8 defMode;
    u8 fillerC7[0xD8 - 0xC7];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
    u8 fillerE4[0xEC - 0xE4];
    s16 unkEC;
    u8 fillerEE[0xF6 - 0xEE];
    s16 unkF6;
    u8 fillerF8[0x113 - 0xF8];
    u8 unk113;
    u8 filler114[0x124 - 0x114];
    u16 unk124;
    u8 filler126[0x128 - 0x126];
};

#endif // GUARD_STRUCT_SPRITE_OBJ_H
