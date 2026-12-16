#ifndef GUARD_STRUCT_SPRITE_WORLD_H
#define GUARD_STRUCT_SPRITE_WORLD_H

#include "global.h"

struct SpriteWorld
{
    u8 unk0[4];
    u8 counter4;
    u8 counter5;
    u8 unk6;
    u8 oamRow;
    u8 unk8[2];
    u8 unkA;
    u8 fillerB;
    u8 active;
    u8 unkD;
    u8 unkE[4];
    u16 unk12;
    u16 unk14;
    u16 scrollX;
    u16 scrollY;
    u8 unk1A[2];
    struct SpriteInfo *info;
    u8 unk20[28];
    struct SpriteNode *freeNodes;
    u8 unk40[4];
    struct SpriteNode *spriteList;
    u8 unk48[4];
    struct SpriteNode *list4C;
    u8 unk50[8];
    struct SpriteObj *slots[8];
    struct PoolObj *list78;
    u8 unk7C[324];
    u32 frames[8];
    u8 unk1E0[64];
    struct SpriteEnt *slot220;
    struct SpriteEnt *slot224;
    u8 unk228[16];
    struct DrawNode *nodeFree;
    struct DrawNode *nodeUsed;
    u8 unk240[4];
    void *resource244;
    struct SlotTable *table248;
    s32 *camera;
};

#endif // GUARD_STRUCT_SPRITE_WORLD_H
