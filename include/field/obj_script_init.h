#ifndef GUARD_FIELD_OBJ_SCRIPT_INIT_H
#define GUARD_FIELD_OBJ_SCRIPT_INIT_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct EnemySteps;
struct Room;

/* The objects drawn over the map without a place on it (overlay_obj_*), the methods that do nothing, and an
 * object that wanders about. */

struct FieldObj *overlay_obj_init(struct FieldObj *obj, u32 def, u32 index);
void overlay_obj_place_sprite(struct FieldObj *obj);
void overlay_obj_build_sprite(struct FieldObj *obj, const u16 *spriteIds, const u16 *animIds, void *codes);
void nop_method_1(void);
void nop_method_2(void);
void nop_method_3(void);
void nop_method_4(void);
void nop_method_5(void);
void nop_method_6(void);
void wanderer_pick_way(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void wanderer_walk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void wanderer_start(struct Room *room, struct FieldObj *enemy);
void wanderer_start_2(struct Room *room, struct FieldObj *enemy);
void wanderer_run(struct Room *room, struct FieldObj *enemy);

#endif /* GUARD_FIELD_OBJ_SCRIPT_INIT_H */
