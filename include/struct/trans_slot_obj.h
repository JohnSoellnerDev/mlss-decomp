#ifndef GUARD_STRUCT_TRANS_SLOT_OBJ_H
#define GUARD_STRUCT_TRANS_SLOT_OBJ_H

#include "global.h"

struct ScrollSub;

/* Word/halfword view of transition helper records (scroll holder, digit counter, class slots). */
struct TransSlotObj
{
    union
    {
        u16 half;
        s32 word;
    } unk00;

    s32 unk04;

    union
    {
        u16 half;
        s32 word;
    } unk08;

    s32 unk0C;
    s32 unk10;
    s32 unk14;
    s32 unk18;

    union
    {
        s16 half;
        s32 word;
    } unk1C;

    s32 unk20;
    s32 unk24;
    u8 filler28[0x30 - 0x28];
    const void *klass30;
    u8 filler34[0x38 - 0x34];
    s32 unk38;
    u8 filler3C[0x4C - 0x3C];
    struct ScrollSub *unk4C;
};

#endif // GUARD_STRUCT_TRANS_SLOT_OBJ_H
