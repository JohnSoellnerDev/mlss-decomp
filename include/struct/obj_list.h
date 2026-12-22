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
};

#endif // GUARD_STRUCT_OBJ_LIST_H
