#ifndef GUARD_STRUCT_MAP_OBJ_H
#define GUARD_STRUCT_MAP_OBJ_H

#include "global.h"

struct MapObj
{
    u8 filler0[0x4 - 0x0];
    struct DrawNode *node4;
    struct MapPose *pose;
    struct SpriteNode *chain0C;
    s32 posX;
    s32 posY;
    s32 posH; /* class pointer, gMapObjClass once released */
    u16 loadPhase;
    u16 loadSel;
    u8 filler20[0x28 - 0x20];
    struct ActorPart *part;
    struct MapObj *owner;
    struct MapObj *sprite;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct MapObj *);
    u8 filler50[0x68 - 0x50];
    void (*handler68)(struct MapObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 unk75;
    u8 filler76;
    u8 bits77;
    u8 mode78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    void *bgMap; /* heap buffers freed by obj_release_parts (unk94-unkA8) */
    void *unk98;
    s32 param9C;
    s32 radius;
    s32 wait;
    s32 angle;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
    u8 fillerB4[0xB8 - 0xB4];
    void *unkB8;
    u8 fillerBC[0x774 - 0xBC];
    s16 lastX;
    s16 lastY;
    u16 unk778;
    u16 unk77A;
};

#endif // GUARD_STRUCT_MAP_OBJ_H
