#ifndef GUARD_FIELD_OBJ_SCRIPT_INIT_H
#define GUARD_FIELD_OBJ_SCRIPT_INIT_H

#include "global.h"

/* Flags-class constructor and sprite sync helpers, the wander state and the no-op callback stubs. */

u32 obj_init_flags(u8 *obj, u32 def, u32 index);
void script_init_obj_sync_sprite_pos(u8 *obj);
void script_init_obj_setup_sprite(u8 *obj, u32 spriteIds, u32 animIds, u32 codes);
void stub_nop_080514BE(void);
void sub_080514C4(void);
void sub_080514C8(void);
void sub_080514CC(void);
void sub_080514D0(void);
void sub_080514D4(void);
void obj_random_pick(u32 owner, u8 *obj, u32 *state);
void obj_random_enter(u32 owner, u8 *obj, u32 *state);
void obj_bind_callbacks(u32 owner, u8 *obj);
void obj_bind_callbacks_entry(u32 owner, u8 *obj);
void obj_call_hook_1a0(u32 arg, u8 *obj);

#endif /* GUARD_FIELD_OBJ_SCRIPT_INIT_H */
