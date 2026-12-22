#ifndef GUARD_FIELD_OBJ_SCRIPT_INIT_H
#define GUARD_FIELD_OBJ_SCRIPT_INIT_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct Room;

/* Flags-class constructor and sprite sync helpers, the wander state and the no-op callback stubs. */

struct FieldObj *obj_init_flags(struct FieldObj *obj, u32 def, u32 index);
void script_init_obj_sync_sprite_pos(struct FieldObj *obj);
void script_init_obj_setup_sprite(struct FieldObj *obj, const u16 *spriteIds, const u16 *animIds,
                                  void *codes);
void stub_nop_080514BE(void);
void obj_script_slot_nop_1(void);
void obj_script_slot_nop_2(void);
void obj_script_slot_nop_3(void);
void obj_script_slot_nop_4(void);
void obj_script_slot_nop_5(void);
void obj_random_pick(struct Room *room, struct FieldObj *obj, EnemyFn *state);
void obj_random_enter(struct Room *room, struct FieldObj *obj, EnemyFn *state);
void obj_bind_callbacks(struct Room *room, struct FieldObj *obj);
void obj_bind_callbacks_entry(struct Room *room, struct FieldObj *obj);
void obj_call_hook_1a0(struct Room *room, struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_SCRIPT_INIT_H */
