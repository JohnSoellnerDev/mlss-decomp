#ifndef GUARD_STRUCT_TILE_OBJ_H
#define GUARD_STRUCT_TILE_OBJ_H

#include "global.h"

struct Sprite;

/* TileObj.unk20C as bits */
struct TileObjUnk20CBits
{
    u8 unused0 : 5;
    u8 b5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union TileObjUnk20CByte
{
    u8 byte;
    struct TileObjUnk20CBits bits;
} __attribute__((packed));

/* TileObj.unk20D as bits */
struct TileObjUnk20DBits
{
    u8 b0 : 1;
    u8 unused1 : 7;
} __attribute__((packed));

union TileObjUnk20DByte
{
    u8 byte;
    struct TileObjUnk20DBits bits;
} __attribute__((packed));

/* TileObj.unk210 as bits */
struct TileObjUnk210Bits
{
    u8 unused0 : 4;
    u8 b4 : 1;
    u8 unused5 : 3;
} __attribute__((packed));

union TileObjUnk210Byte
{
    u8 byte;
    struct TileObjUnk210Bits bits;
} __attribute__((packed));

/* TileObj.unk33C as bits */
struct TileObjUnk33CBits
{
    u8 id : 7;
    u8 linked : 1;
} __attribute__((packed));

union TileObjUnk33CByte
{
    u8 byte;
    struct TileObjUnk33CBits bits;
} __attribute__((packed));

struct TileObj
{
    u8 unk0;
    u8 unk1;
    u8 unk2;
    u8 filler3[0x8 - 0x3];
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    u8 unk24;
    u8 unk25;
    u8 filler26[0x28 - 0x26];
    u16 unk28; /* projectile: distance moved per frame */
    s16 unk2A; /* projectile: x velocity (added to unk8) */
    s16 unk2C; /* projectile: y velocity (added to unkC) */
    u16 unk2E; /* projectile: distance travelled so far */
    u16 unk30; /* projectile: range; removed once unk2E passes it */
    u16 unk32;
    s32 unk34;
    s32 unk38;
    u8 filler3C[0x3E - 0x3C];
    s8 unk3E; /* first animation frame to show (wrapped to the animation's frame count) */
    u8 filler3F;
    u8 *unk40; /* the map it stands on (tile_ptr_at) */
    struct Sprite *unk44; /* the object's sprite (see SPRITE_FRAME_COUNT / SPRITE_ANIM) */
    void *unk48;
    u8 unk4C;
    u8 filler4D[0x54 - 0x4D];
    u8 unk54;
    u8 filler55[0x20C - 0x55];
    union TileObjUnk20CByte unk20C;
    union TileObjUnk20DByte unk20D;
    u8 unk20E;
    u8 unk20F;
    union TileObjUnk210Byte unk210;
    u8 filler211[0x216 - 0x211];
    u8 unk216;
    u8 filler217[0x242 - 0x217];
    s16 unk242;
    s16 unk244;
    u8 filler246[0x270 - 0x246];
    s16 unk270;
    u16 unk272;
    u16 unk274;
    u16 unk276;
    u16 unk278;
    u16 unk27A;
    u16 unk27C; /* depth of its box in y (8.8) */
    u8 filler27E[0x290 - 0x27E];
    u8 *layer290; /* the map its tiles are read from (tile_ptr_at / tile_query) */
    u8 *unk294;
    u8 filler298[0x33C - 0x298];
    union TileObjUnk33CByte unk33C;
    u8 filler33D;
    u8 unk33E;
    u8 filler33F[0x342 - 0x33F];
    u8 unk342;
    u8 filler343;
    struct TileObj *unk344;
    s32 unk348;
    s32 unk34C;
    u8 unk350;
    u8 filler351;
    u8 unk352;
    u8 filler353[0x35B - 0x353];
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    u8 *unk368;
    u8 filler36C[0x800 - 0x36C];
    u8 unk800[4];
    void *tiles804;
    u16 *tiles808;
    void *tiles80C;
    u32 unk810;
    u8 filler814[0x820 - 0x814];
    u16 tileWidth;
    u8 filler822[0x824 - 0x822];
};

#endif // GUARD_STRUCT_TILE_OBJ_H
