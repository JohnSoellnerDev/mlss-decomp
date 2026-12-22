#ifndef GUARD_STRUCT_OBJ_LIST_H
#define GUARD_STRUCT_OBJ_LIST_H

#include "global.h"
#include "struct/vtable.h"

/* A node of an object list (struct ObjList): obj_list_append makes one per object it adds. */
struct ObjListNode
{
    struct ObjListNode *prev; // +0x00
    struct ObjListNode *next; // +0x04
    struct BaseObj obj;       // +0x08
};

struct Sprite;

struct ObjList
{
    struct ObjListNode *head; /* +0x00 */
    struct ObjListNode *tail; /* +0x04 */
    u32 count; /* +0x08 */
    const void *vtable; /* +0x0C */
};

#endif // GUARD_STRUCT_OBJ_LIST_H
