#ifndef GUARD_STRUCT_OBJ_LIST_HEAD_H
#define GUARD_STRUCT_OBJ_LIST_HEAD_H

#include "global.h"

struct ObjListHead
{
    u8 mode;
    u8 count;
    u8 unk02;
    u8 unk03;
    u8 unk04;
    u8 unk05;
    u8 unk06;
    u8 filler7;
    u16 rangeEnd;
    u16 unk0A;
    u16 slots0C[16];
    struct BlockRec *firstBlock;
    struct ObjNode *first;
    struct ObjNode *last;
    u32 unk38;
    void *buf3C;
};

#endif // GUARD_STRUCT_OBJ_LIST_HEAD_H
