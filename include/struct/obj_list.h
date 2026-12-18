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
    u8 filler10[0x158 - 0x10];
    struct SlotObjectEntry *slots; /* 12 slot objects */
};

#endif // GUARD_STRUCT_OBJ_LIST_H
