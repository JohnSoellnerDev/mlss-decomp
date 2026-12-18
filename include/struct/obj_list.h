#ifndef GUARD_STRUCT_OBJ_LIST_H
#define GUARD_STRUCT_OBJ_LIST_H

#include "global.h"
#include "struct/slot_object_entry.h"

struct ObjList
{
    struct ObjListNode *head; /* +0x00 */
    struct ObjListNode *tail; /* +0x04 */
    u32 count; /* +0x08 */
    const void *vtable; /* +0x0C */
    u8 filler10[0x3C - 0x10];
    void *unk3C;
    u8 filler40[0x158 - 0x40];
    struct SlotObjectEntry *slots; /* 12 slot objects */
    u8 filler15C[0x208 - 0x15C];
    u8 unk208;
    u8 filler209[0x25C - 0x209];
    u32 unk25C;
    u8 filler260[0x304 - 0x260];
    void *table304;
};

#endif // GUARD_STRUCT_OBJ_LIST_H
