/* Class runtime helpers: destructors that reset an object's class pointer and free it when
   asked (flags bit 0), and a doubly linked list of class objects. */

#include "global.h"
#include "struct/cart_obj.h"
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
void bro_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_delete(obj);
}

void enemy_body_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_delete(obj);
}

void block_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_delete(obj);
}

void overlay_obj_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_delete(obj);
}

void cart_step_nop(void)
{
}

void cart_step_run(void)
{
}

/* Resets the object's class to gCartStepClass; frees it when flags bit 0 is set. */
void cart_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

void old_cart_step_nop(void)
{
}

void old_cart_step_run(void)
{
}

/* Resets the object's class to gOldCartStepClass; frees it when flags bit 0 is set. */
void old_cart_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

void ring_test_ground_obj_destroy(struct RingTestObj *child, u32 flags)
{
    ring_test_obj_destroy(child, flags);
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
    struct ObjListNode *node = heap_new(sizeof(struct ObjListNode), 1, gListNodeTag, 0);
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
            heap_delete(node);
        }
    }
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
    if (flags & 1)
        heap_delete(list);
}
