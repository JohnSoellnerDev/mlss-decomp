#ifndef GUARD_STRUCT_OBJ_LIST_HEAD_H
#define GUARD_STRUCT_OBJ_LIST_HEAD_H

#include "global.h"

struct OamNode;

/* The sprite object list (gObjLists, at the end of EWRAM): its objects and blocks, palette and
   tile slots, and the OAM node buffer the sprite routines sort and emit each frame. */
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
    struct OamNode *oamCur; /* the next OAM node to fill this frame */
    void *buf3C;            /* 130 sprite nodes (0xA28 bytes), sorted with (buf3C, buf3C + 0xA14) */
};

#endif // GUARD_STRUCT_OBJ_LIST_HEAD_H
