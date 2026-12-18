#ifndef GUARD_STRUCT_ACTION_OBJ_H
#define GUARD_STRUCT_ACTION_OBJ_H

#include "global.h"

struct DrawNode;
struct SpriteNode;

struct ActionObj
{
    u8 filler0[0x4 - 0x0];
    struct DrawNode *take;
    struct ActionRecord *record;
    struct SpriteNode *chain;
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 unk1C;
    s16 unk1E;
    u8 filler20[0x24 - 0x20];
    s16 unk24; /* count read by action_factor's kind 4/5 scales */
    u8 filler26[0x28 - 0x26];
    struct ActionPart *part;
    struct ActionObj *owner;
    struct ActionObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActionObj *);
    u8 filler50[0x58 - 0x50];
    void *callback58;
    void *callback5C;
    void (*handler)(struct ActionObj *);
    u8 filler64[0x6C - 0x64];
    u16 **codes;
    u8 filler70[0x75 - 0x70];
    u8 timer;
    u8 ownerFlags;
    u8 markerFlags;
    u8 filler78;
    u8 childFlags;
    u8 filler7A[0x7C - 0x7A];
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 link;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler90[0x92 - 0x90];
    u16 effectCount;
    s32 accum;
    s32 effectTimer;
    s32 variant;
    s32 scale;
    s32 display;
    s32 level;
    s16 counter;
    s16 dirX;
    s16 dirY;
    s16 steps;
    struct ActionObj *attacker;
    u16 actionCode;
    s16 damage;
    u16 unkBC;
    s16 unkBE;
    u16 unkC0;
    u8 unkC2;
    u8 fillerC3[0xC8 - 0xC3];
    u16 animMode;
    u16 unkCA;
    u8 unkCC : 7;
    u8 unkCC_7 : 1;
    u8 fillerCD[0xD0 - 0xCD];
};

#endif // GUARD_STRUCT_ACTION_OBJ_H
