#ifndef GUARD_SYSTEM_CLASS_LIST_H
#define GUARD_SYSTEM_CLASS_LIST_H

#include "global.h"

struct TransStep;
struct FieldObj;
struct ObjList;
struct BaseObj;
struct EffectChild;

/* Class runtime helpers: destructors that reset an object's class pointer and free it when asked
   (flags bit 0), and a doubly linked list of class objects. */

void big_class_reset_free(struct FieldObj *obj, u32 flags);
void obj_attached_child_destroy(struct FieldObj *obj, u32 flags);
void obj_state_destroy(struct FieldObj *obj, u32 flags);
void obj_flags_destroy(struct FieldObj *obj, u32 flags);
void noop_methods_e400(void);
void noop_methods_e400_slot14(void);
void class_e400_destroy(struct TransStep *step, u32 flags);
void noop_methods_e920(void);
void noop_methods_e920_slot14(void);
void class_e920_destroy(struct TransStep *step, u32 flags);
void effect_ground_child_destroy(struct EffectChild *child, u32 flags);
struct ObjList *obj_list_init(struct ObjList *list);
void obj_list_append(struct ObjList *list, struct BaseObj *obj);
void obj_list_clear(struct ObjList *list, u32 flags);

#endif /* GUARD_SYSTEM_CLASS_LIST_H */
