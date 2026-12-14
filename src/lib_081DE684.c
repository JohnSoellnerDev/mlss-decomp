#include "global.h"

/* Class runtime helpers: destructors that reset an object's class pointer and free it when
   asked (flags bit 0), and a doubly linked list of class objects. */

// Class table entry: an adjustment for `this` and the method.
struct VtEntry
{
    s16 delta;
    s16 index;
    void (*func)(void *self, u32 flags);
};

struct ClassObj
{
    struct VtEntry *vtable; // entry 1 (+0x08) is the destructor
};

// A copy of a class object kept on the stack (like a class with a vtable, it never goes into a
// register).
struct ClassObjCopy
{
    struct VtEntry *vtable;
    u8 end[0];
};

struct ListNode
{
    struct ListNode *prev; // +0x00
    struct ListNode *next; // +0x04
    struct ClassObj obj;   // +0x08
};

struct ObjList
{
    struct ListNode *head; // +0x00
    struct ListNode *tail; // +0x04
    s32 count;             // +0x08
    const void *vtable;    // +0x0C
};

// An object whose class pointer sits at +0x338.
struct BigClassObj
{
    u8 filler0[0x338];
    const void *vtable;
};

// An object whose class pointer sits at +4.
struct ClassObj4
{
    u32 unk0;
    const void *vtable;
};

extern const u8 gObjBaseClass[];
extern const u8 gClassE400[];
extern const u8 gReleaseVtableE920[];
extern struct VtEntry gClassEa88[];
extern const u8 gListClassVtable[];
extern const u8 gListNodeTag[];

void heap_free_b(void *p);
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u32 clear);
void obj_set_class_ea88(void *obj, u32 flags);
void obj_set_class_ea88_keep(void *obj);
void obj_release_both(void *obj, u32 flags);

/* Resets the object's class to the base class; frees it when flags bit 0 is set. */
void sub_081DE684(struct BigClassObj *obj, u32 flags)
{
    obj->vtable = gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void sub_081DE6A8(struct BigClassObj *obj, u32 flags)
{
    obj->vtable = gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void sub_081DE6CC(struct BigClassObj *obj, u32 flags)
{
    obj->vtable = gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void sub_081DE6F0(struct BigClassObj *obj, u32 flags)
{
    obj->vtable = gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void noop_methods_e400(void)
{
}

void sub_081DE718(void)
{
}

/* Resets the object's class to gClassE400; frees it when flags bit 0 is set. */
void sub_081DE71C(struct ClassObj4 *obj, u32 flags)
{
    obj->vtable = gClassE400;
    if (flags & 1)
        heap_free_b(obj);
}

void noop_methods_e920(void)
{
}

void sub_081DE740(void)
{
}

/* Resets the object's class to gReleaseVtableE920; frees it when flags bit 0 is set. */
void sub_081DE744(struct ClassObj4 *obj, u32 flags)
{
    obj->vtable = gReleaseVtableE920;
    if (flags & 1)
        heap_free_b(obj);
}

void sub_081DE764(void *obj, u32 flags)
{
    obj_release_both(obj, flags);
}

/* Empty list. */
void obj_list_init(struct ObjList *list)
{
    list->vtable = gListClassVtable;
    list->tail = 0;
    list->head = 0;
    list->count = 0;
}

/* Appends a new node for obj at the end of the list. */
void obj_list_append(struct ObjList *list, void *obj)
{
    struct ListNode *node = heap_alloc2(sizeof(struct ListNode), 1, gListNodeTag, 0);
    struct ClassObjCopy copy;

    obj_set_class_ea88_keep(&node->obj);
    copy.vtable = node->obj.vtable;
    if (list->tail == 0 && list->head == 0)
    {
        list->tail = node;
        list->head = node;
        node->prev = 0;
        node->next = node;
    }
    else
    {
        list->tail->next = node;
        node->prev = list->tail;
        node->next = 0;
        list->tail = node;
    }
    list->count++;
    obj_set_class_ea88(obj, 2);
}

/* List destructor: destroys and frees every node, empties the list and frees it when flags
   bit 0 is set. */
void obj_list_clear(struct ObjList *list, u32 flags)
{
    struct ListNode *node;

    list->vtable = gListClassVtable;
    for (node = list->head; node != 0; node = node->next)
    {
        struct VtEntry *vt = node->obj.vtable;
        u8 *self = (u8 *)&node->obj;
        vt[1].func(self + vt[1].delta, 2);
        if (node != 0)
        {
            node->obj.vtable = gClassEa88;
            heap_free_b(node);
        }
    }
    list->tail = 0;
    list->head = 0;
    list->count = 0;
    if (flags & 1)
        heap_free_b(list);
}
