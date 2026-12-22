/* Class runtime helpers: destructors that reset an object's class pointer and free it when
   asked (flags bit 0), and a doubly linked list of class objects. */

#include "global.h"
#include "struct/trans_obj.h"
#include "struct/field_obj.h"
#include "struct/obj_list.h"
#include "struct/vtable.h"
#include "system/class_list.h"
#include "globals.h"
#include "system/agb_main.h"
#include "effect/effect_scene.h"

// A copy of a class object kept on the stack (like a class with a vtable, it never goes into a
// register).
struct ClassObjCopy
{
    const struct BaseObjClass *klass;
    u8 end[0];
};

extern const struct ObjListClass gListClassVtable;
extern const u8 gListNodeTag[];

/* Resets the object's class to the base class; frees it when flags bit 0 is set. */
void big_class_reset_free(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void obj_attached_child_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void obj_state_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void obj_flags_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

void noop_methods_e400(void)
{
}

void noop_methods_e400_slot14(void)
{
}

/* Resets the object's class to gClassE400; frees it when flags bit 0 is set. */
void class_e400_destroy(struct TransStep *step, u32 flags)
{
    step->klass = &gClassE400;
    if (flags & 1)
        heap_free_b(step);
}

void noop_methods_e920(void)
{
}

void noop_methods_e920_slot14(void)
{
}

/* Resets the object's class to gReleaseVtableE920; frees it when flags bit 0 is set. */
void class_e920_destroy(struct TransStep *step, u32 flags)
{
    step->klass = &gReleaseVtableE920;
    if (flags & 1)
        heap_free_b(step);
}

void effect_ground_child_destroy(struct EffectChild *child, u32 flags)
{
    effect_child_destroy(child, flags);
}

/* Empty list; returns the list. */
struct ObjList *obj_list_init(struct ObjList *list)
{
    list->klass = &gListClassVtable;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
    return list;
}

/* Appends a new node for obj at the end of the list. */
void obj_list_append(struct ObjList *list, struct BaseObj *obj)
{
    struct ObjListNode *node = heap_alloc2(sizeof(struct ObjListNode), 1, gListNodeTag, 0);
    struct ClassObjCopy copy;

    base_obj_init(&node->obj);
    copy.klass = node->obj.klass;
    if (list->tail == NULL && list->head == NULL)
    {
        list->tail = node;
        list->head = node;
        node->prev = NULL;
        node->next = node;
    }
    else
    {
        list->tail->next = node;
        node->prev = list->tail;
        node->next = NULL;
        list->tail = node;
    }
    list->count++;
    base_obj_destroy(obj, 2);
}

/* List destructor: destroys and frees every node, empties the list and frees it when flags
   bit 0 is set. */
void obj_list_clear(struct ObjList *list, u32 flags)
{
    struct ObjListNode *node;

    list->klass = &gListClassVtable;
    for (node = list->head; node != NULL; node = node->next)
    {
        const struct BaseObjClass *klass = node->obj.klass;
        struct BaseObj *obj = &node->obj;

        klass->destroy.fn((void *)((u8 *)obj + klass->destroy.thisOffset), 2);
        if (node != NULL)
        {
            node->obj.klass = &gBaseObjClass;
            heap_free_b(node);
        }
    }
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
    if (flags & 1)
        heap_free_b(list);
}
