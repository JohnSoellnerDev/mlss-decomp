#ifndef ACTION_OBJ_H
#define ACTION_OBJ_H

#include "global.h"
#include "struct/action_flag_bits.h"
#include "struct/action_record.h"
#include "struct/half_bit0.h"
#include "struct/half_bit4.h"
#include "struct/layout_node.h"
#include "struct/layout_offsets.h"
#include "struct/action_part.h"





struct SpriteTake
{
    u8 filler0[0x04];
    struct ActionRecord *record;
    struct LayoutNode *pos;
};

struct Bits78
{
    u8 lo5 : 5;
    u8 hi3 : 3;
};

struct ActionObj
{
    u8 filler0[0x04];
    struct SpriteTake *take;
    struct ActionRecord *record;
    struct LayoutNode *chain;
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 unk1C;
    s16 unk1E;
    u8 filler20[0x28 - 0x20];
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
    u8 filler64[0x75 - 0x64];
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
};

#endif
