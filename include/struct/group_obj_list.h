#ifndef GUARD_STRUCT_GROUP_OBJ_LIST_H
#define GUARD_STRUCT_GROUP_OBJ_LIST_H

#include "global.h"

struct GroupObj;

/* Doubly linked list header of GroupObj nodes (unk4 = previous, unk8 = next). */
struct GroupObjList
{
    struct GroupObj *head; /* +0x00 */
    struct GroupObj *tail; /* +0x04 */
    u32 count; /* +0x08 */
    const void *vtable; /* +0x0C */
};

#endif // GUARD_STRUCT_GROUP_OBJ_LIST_H
