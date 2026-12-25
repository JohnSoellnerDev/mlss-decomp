/* The destructors and empty methods of some classes that come from their base class (bit 0 of flags: free the
 * object, too), and a list of objects */

#include "global.h"
#include "minigame/tile_ring.h"
#include "minigame/tile_ring_test.h"
#include "struct/cart_obj.h"
#include "struct/field_obj.h"
#include "struct/field_obj_class.h"
#include "struct/obj_list.h"
#include "struct/vtable.h"
#include "system/class_list.h"
#include "system/heap.h"

/* A copy of an object on the stack; it cannot be kept in a register. */
struct ClassObjCopy
{
    const struct BaseObjClass *klass;
    u8 end[0];
};

extern const struct ObjListClass gListClassVtable;
extern const u8 gListNodeTag[];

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

struct ObjList *obj_list_init(struct ObjList *list)
{
    list->klass = &gListClassVtable;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;

    return list;
}

/* Appends a copy of obj. obj itself is destroyed, but not freed. */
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
        node->next = node; /* BUG: NULL was meant, obj_list_clear does not end with a single node */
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

/* The destructor of a list and all that is in it */
void obj_list_clear(struct ObjList *list, u32 flags)
{
    struct ObjListNode *node;

    list->klass = &gListClassVtable;

    for (node = list->head; node != NULL; node = node->next)
    {
        const struct BaseObjClass *klass = node->obj.klass;
        struct BaseObj *obj = &node->obj;

        CLASS_CALL(klass, obj, destroy, 2);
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
