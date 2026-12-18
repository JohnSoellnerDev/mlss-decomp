#ifndef GUARD_STRUCT_LIST_NODE_H
#define GUARD_STRUCT_LIST_NODE_H

#include "global.h"

/* A task of the main loop's scheduler (gSys.listHead, task_insert, run_tasks): the list is
 * kept sorted by priority (byte 1, see TaskHeader in agb_main.c). Objects that run as tasks start with it. */
struct ListNode
{
    u8 unk0;
    u8 unk1;
    u8 unk2;
    u8 unk3;
    u32 unk4;
    u8 unk8[4];
    struct ListNode *prev;
    struct ListNode *next;
    void *unk14;
    void *desc;
};

#endif // GUARD_STRUCT_LIST_NODE_H
