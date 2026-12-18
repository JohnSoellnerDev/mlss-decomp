#ifndef GUARD_STRUCT_SPRITE_STATE_H
#define GUARD_STRUCT_SPRITE_STATE_H

#include "global.h"

struct SpriteState
{
    u8 *unk0;
    u8 filler4[0xA - 0x4];
    u8 flags0A;
    u8 flags0B;
    u8 flags0C;
    u8 unkD;
    u8 poseSlot;
    u8 fillerF;
    u8 unk10;
    u8 filler11;
    u16 objPalDirty;
    u8 filler14[0x1C - 0x14];
    u8 *slotFlags;
    u8 filler20[0x54 - 0x20];
    struct SpriteObj *objs;
    struct SpritePart *part58[6];
    u8 filler70[0x7C - 0x70];
    void *hero7C;
    u8 filler80[0x1F0 - 0x80];
    u32 defaultUnpackBuf;
    struct BlockListEntry *list1F4;
    struct DispEntry *uploadTop;
    u8 filler1FC[0x200 - 0x1FC];
    struct SpriteObj *partsByUnit[10];
    struct SpriteObj *partsB[2];
    struct SpriteObj *partsA[2];
    struct SpriteNode *nodeFree;
    struct SpriteNode *nodeUsed;
    struct SpriteNode *nodePool;
    void *unk244;
    void *display;
    void *camera;
    u8 filler250[0x2BE - 0x250];
    u8 unk2BE;
    u8 unk2BF;
    u8 unk2C0;
    u8 filler2C1[0x2DC - 0x2C1];
    u8 *unk2DC;
    u8 filler2E0[0x349 - 0x2E0];
    u8 unk349;
    u8 filler34A[0x34C - 0x34A];
    u8 modeA;
    u8 modeB;
    u8 filler34E[0x350 - 0x34E];
};

#endif // GUARD_STRUCT_SPRITE_STATE_H
