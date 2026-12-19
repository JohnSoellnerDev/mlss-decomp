#ifndef GUARD_STRUCT_LINK_OBJ_H
#define GUARD_STRUCT_LINK_OBJ_H

#include "global.h"

struct Owner;
struct Scene;
struct Sprite;

/* Battle world-link object layout (scene/link_objects.c), mirroring the actor fields it uses. */
struct LinkObj
{
    u8 filler0[0x4 - 0x0];
    void *unk4;
    struct Sprite *pose;
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
    s16 pixX;
    s16 pixY;
    s16 pixZ;
    u8 filler22[0x28 - 0x22];
    struct Scene *scene;
    struct Owner *owner;
    struct LinkObj *chain;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct LinkObj *);
    void (*cb50)(struct LinkObj *);
    void (*cb54)(struct LinkObj *);
    void (*cb58)(struct LinkObj *);
    u8 filler5C[0x60 - 0x5C];
    void (*cb60)(struct LinkObj *);
    u8 filler64[0x75 - 0x64];
    u8 level;
    u8 action;
    u8 filler77;
    u8 kind;
    u8 flags79;
    u8 filler7A[0x98 - 0x7A];
    s32 unk98;
    s32 unk9C;
    u32 unkA0;
    s32 velocity;
    u32 phase;
    s16 step;
    s16 slot;
    u8 fillerB0[0xB8 - 0xB0];
    u16 timerLong;
};

#endif // GUARD_STRUCT_LINK_OBJ_H
