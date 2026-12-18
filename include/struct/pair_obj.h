#ifndef GUARD_STRUCT_PAIR_OBJ_H
#define GUARD_STRUCT_PAIR_OBJ_H

#include "global.h"
#include "struct/hit_entry.h"

/* PairObj.state246 as bits */
struct PairObjState246Bits
{
    u8 unused0 : 1;
    u8 bit1 : 1;
    u8 mode : 3;
    u8 hi3 : 3;
} __attribute__((packed));

union PairObjState246Byte
{
    u8 byte;
    struct PairObjState246Bits bits;
} __attribute__((packed));

struct PairObj
{
    u8 filler0[0x1C - 0x0];
    struct PairAnim *anim;
    u8 filler20[0x28 - 0x20];
    struct PairSub *entries[32];
    void *slots[8];
    u8 fillerC8[0xD0 - 0xC8];
    u16 *keysD0; /* bits 4-7: the d-pad */
    u8 fillerD4[0xE0 - 0xD4];
    u32 e0;
    u32 e4;
    u8 fillerE8[0xF9 - 0xE8];
    u8 flagF9;
    u8 fillerFA;
    u8 flagsFB;
    u8 fillerFC[0x100 - 0xFC];
    s16 move100;
    u8 filler102[0x10B - 0x102];
    u8 entryCount;
    u8 filler10C[0x10E - 0x10C];
    u8 idx10E;
    u8 filler10F;
    u8 idx110;
    u8 idx111;
    u8 filler112[0x114 - 0x112];
    u8 idx114;
    u8 idx115;
    u8 idx116;
    u8 idx117;
    u8 filler118[0x11A - 0x118];
    u8 idx11A;
    u8 filler11B[0x12A - 0x11B];
    u8 byte12A;
    u8 filler12B[0x134 - 0x12B];
    struct HitEntry hits[16];
    u8 filler1F4[0x200 - 0x1F4];
    struct PairSub *subA;
    struct PairSub *subB;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 select20B;
    u8 filler20C[0x246 - 0x20C];
    union PairObjState246Byte state246; /* bits 2-4: the pair's current action (0-6, see pair_kind8_step) */
    u8 filler247;
    s16 pixX;
    s16 pixY;
    s16 relX;
    s16 relY;
    s8 step250;
    u8 count251;
    u8 field252;
    u8 filler253;
    s32 field254;
    u16 field258;
    s16 speed25A;
    u8 field25C;
    u8 filler25D[0x264 - 0x25D];
    u32 unk264;
    u8 filler268[0x26A - 0x268];
    u16 flags26A : 7;
    u16 entryIdx26A : 6; /* an entry index */
    u16 count26A : 3; /* how many of the slots are in use */
    u8 filler26C[0x26E - 0x26C];
    s16 field26E;
    u8 filler270[0x272 - 0x270];
    u16 timer272;
    u8 filler274[0x286 - 0x274];
    u16 mapWidth; /* pixels */
    u16 mapHeight;
    u8 filler28A[0x2B8 - 0x28A];
    u8 flags2B8;
    u8 filler2B9[0x304 - 0x2B9];
    u8 *world304; /* the map tile_query reads */
};

#endif // GUARD_STRUCT_PAIR_OBJ_H
