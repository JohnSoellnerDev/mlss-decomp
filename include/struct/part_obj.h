#ifndef GUARD_STRUCT_PART_OBJ_H
#define GUARD_STRUCT_PART_OBJ_H

#include "global.h"

struct OamNode;

/* PartObj.flags33C as bits */
struct PartObjFlags33CBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 field2 : 3;
    u8 unused5 : 2;
    u8 bit7 : 1;
} __attribute__((packed));

union PartObjFlags33CByte
{
    u8 byte;
    struct PartObjFlags33CBits bits;
} __attribute__((packed));

/* a member of the party (bro) and its body, as obj_reset_sprites_and_state sees them */
struct PartObj
{
    u16 unk0;
    u16 unk2;
    u16 unk4;
    u16 unk6;
    u32 unk8;
    u16 unkC; /* sprite rotation angle, 8.8 in 1/256 turns */
    u16 unk0E;
    u8 filler10;
    u8 flags11;
    u8 flags12;
    u8 filler13;
    u16 unk14;
    u8 filler16[0x18 - 0x16];
    const u8 *descriptor;
    u8 filler1C[0x1F - 0x1C];
    u8 unk1F;
    u8 filler20[0x34 - 0x20];
    struct OamNode *model; /* first OAM node of the sprite's parts */
    u8 filler38[0x40 - 0x38];
    u8 *block;
    u8 filler44[0x4C - 0x44];
    u8 *sprite;
    u8 filler50[0x54 - 0x50];
    u8 unk54;
    u8 filler55[0x64 - 0x55];
    struct PartObj *prev;
    struct PartObj *next;
    u8 filler6C[0xE4 - 0x6C];
    u8 *state;
    u8 fillerE8[0xF0 - 0xE8];
    u8 *unkF0;
    u8 fillerF4[0x20C - 0xF4];
    u8 flags20C;
    u8 filler20D[0x214 - 0x20D];
    u8 flags214;
    u8 filler215[0x22C - 0x215];
    u32 unk22C;
    u8 filler230[0x33C - 0x230];
    union PartObjFlags33CByte flags33C;
    u8 flags33D;
    u8 filler33E[0x344 - 0x33E];
    struct PartObj *body;
    u8 filler348[0x774 - 0x348];
    u16 unk774;
    u16 unk776;
    u16 unk778;
    u16 unk77A;
};

#endif // GUARD_STRUCT_PART_OBJ_H
