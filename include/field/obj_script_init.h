#ifndef GUARD_FIELD_OBJ_SCRIPT_INIT_H
#define GUARD_FIELD_OBJ_SCRIPT_INIT_H

#include "global.h"

struct FieldObj;

/* Flags-class constructor and sprite sync helpers, the wander state and the no-op callback stubs. */

u32 obj_init_flags(u8 *obj, u32 def, u32 index);
void script_init_obj_sync_sprite_pos(u8 *obj);
void script_init_obj_setup_sprite(u8 *obj, const u16 *spriteIds, const u16 *animIds, void *codes);
void stub_nop_080514BE(void);
void obj_script_slot_nop_1(void);
void obj_script_slot_nop_2(void);
void obj_script_slot_nop_3(void);
void obj_script_slot_nop_4(void);
void obj_script_slot_nop_5(void);
void obj_random_pick(u32 owner, u8 *obj, u32 *state);
void obj_random_enter(struct FieldObj *owner, u8 *obj, u32 *state);
void obj_bind_callbacks(u32 owner, u8 *obj);
void obj_bind_callbacks_entry(u32 owner, u8 *obj);
void obj_call_hook_1a0(u32 arg, u8 *obj);

#endif /* GUARD_FIELD_OBJ_SCRIPT_INIT_H */
