#ifndef GUARD_STRUCT_OBJ_LIST_H
#define GUARD_STRUCT_OBJ_LIST_H

#include "global.h"
#include "struct/vtable.h"

/* A node of an object list (struct ObjList): obj_list_append makes one per object it adds. */
struct ObjListNode
{
    struct ObjListNode *prev;
    struct ObjListNode *next;
    struct BaseObj obj;
};

struct ObjList;

struct ObjListClass
{
    struct ClassInfo info;
    OBJ_METHOD(void, destroy, struct ObjList *self, u32 flags); /* flags bit 0: free the list too */
    OBJ_METHOD(void, append, struct ObjList *self, struct BaseObj *obj);
};

/* A doubly linked list of class objects. */
struct ObjList
{
    struct ObjListNode *head;
    struct ObjListNode *tail;
    u32 count;
    const struct ObjListClass *klass;
};

#endif /* GUARD_STRUCT_OBJ_LIST_H */
