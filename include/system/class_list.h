#ifndef GUARD_SYSTEM_CLASS_LIST_H
#define GUARD_SYSTEM_CLASS_LIST_H

#include "global.h"

struct BaseObj;
struct CartStep;
struct FieldObj;
struct ObjList;
struct RingTestObj;

void bro_destroy(struct FieldObj *obj, u32 flags);
void enemy_body_destroy(struct FieldObj *obj, u32 flags);
void block_destroy(struct FieldObj *obj, u32 flags);
void overlay_obj_destroy(struct FieldObj *obj, u32 flags);

void cart_step_nop(void);
void cart_step_run(void);
void cart_step_destroy(struct CartStep *step, u32 flags);
void old_cart_step_nop(void);
void old_cart_step_run(void);
void old_cart_step_destroy(struct CartStep *step, u32 flags);
void ring_test_ground_obj_destroy(struct RingTestObj *child, u32 flags);

struct ObjList *obj_list_init(struct ObjList *list);
void obj_list_append(struct ObjList *list, struct BaseObj *obj);
void obj_list_clear(struct ObjList *list, u32 flags);

#endif /* GUARD_SYSTEM_CLASS_LIST_H */
