#ifndef GUARD_STRUCT_PART_H
#define GUARD_STRUCT_PART_H

#include "global.h"

/* A sprite of the transition's banners */
struct Part
{
    u16 unk00; /* X, px */
    u16 unk02; /* Y, px */
    u16 unk04; /* scale (0x100 = full size) */
    u8 filler6[0x8 - 0x6];
    struct PartSprite *sprite;
    struct SpriteNode *spriteNodes;
    s32 posA;
    s32 posB;
    s32 height;
    u8 filler1C[0x28 - 0x1C];
    struct Part *owner;
    struct Part *link;
    struct Part *next;
    u8 filler34[0x38 - 0x34];
    s32 baseA;
    s32 baseB;
    s32 baseH;
    s32 unk44;
    s32 unk48;
    void (*state)(struct Part *);
    u8 filler50[0x54 - 0x50];
    void (*ownerState)(struct Part *);
    u8 filler58[0x5C - 0x58];
    void *handler5C;
    void *handler60;
    void *handler64;
    void (*callback68)(struct Part *);
    u32 link6C;
    u8 filler70[0x74 - 0x70];
    u8 kind74;
    u8 filler75;
    u8 flags76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 step7A;
    u16 size7C;
    u8 filler7E[0x80 - 0x7E];
    struct Part *cand80;
    s32 targetA;
    s32 targetB;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 stepH;
    u8 filler98[0x9C - 0x98];
    s32 flag9C;
    s32 limA0;
    s32 limA4; /* a shot's line start (part_track flies from here to targetA/targetB) */
    s32 countA8;
    u16 timer;
    s16 velA;
    s16 velB;
    u16 velH;
    u8 fillerB4[0xD8 - 0xB4];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
    u8 fillerE4[0xEC - 0xE4];
    s16 unkEC;
    u8 fillerEE[0x113 - 0xEE];
    u8 flag113;
};

#endif // GUARD_STRUCT_PART_H
