#ifndef GUARD_STRUCT_OBJ_LIST_NODE_H
#define GUARD_STRUCT_OBJ_LIST_NODE_H

#include "global.h"
#include "struct/base_obj.h"

/* A node of an object list (struct ObjList): obj_list_append makes one per object it adds. */
struct ObjListNode
{
    struct ObjListNode *prev; // +0x00
    struct ObjListNode *next; // +0x04
    struct BaseObj obj;       // +0x08
};

#endif // GUARD_STRUCT_OBJ_LIST_NODE_H
