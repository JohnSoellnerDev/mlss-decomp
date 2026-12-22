#ifndef GUARD_SCRIPT_OBJECT_CMDS_H
#define GUARD_SCRIPT_OBJECT_CMDS_H

#include "global.h"

struct FieldObj;
struct ListEntryArgs;
struct OwnerObj;

/* Script commands on object-list entries, object modes and thread flags. */

u32 obj_entry_command(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_request_command(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_entry_mode(void *unused0, struct FieldObj *obj, void *unused2, s32 *args);
u32 obj_request_halfword(void *unused0, struct FieldObj *obj, void *unused2, u16 *args);
u32 obj_state_entry(struct OwnerObj *owner, void *unused, u32 *args);
u32 obj_state_direct(struct OwnerObj *owner, struct FieldObj *obj, u8 *dst, s32 *block);
u32 obj_reset_command(struct OwnerObj *owner, u32 unused, u32 *args);
u32 obj_state_entry_plain(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_routine_entry(struct OwnerObj *owner, void *unused, s32 *args);
u32 cmd_place_list_entry(struct OwnerObj *owner, void *unused, struct ListEntryArgs *args);
u32 obj_set_state_entry(struct OwnerObj *owner, void *unused, u32 *block);
u32 cmd_apply_list_entry(struct OwnerObj *owner, void *unused, u32 *cmd);
u32 obj_sub_pair_command(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_state_read_command(void *unused0, struct FieldObj *obj, void *unused2, u32 *block);
u32 cmd_set_obj_state(struct OwnerObj *owner, struct FieldObj *obj, u8 *dst, u32 *args);
u32 cmd_place_object_toggle(struct OwnerObj *owner, struct FieldObj *obj, u8 *dst, u32 *args);
u32 cmd_set_obj_state_b(u8 *owner, struct FieldObj *obj, u32 *dst, u32 *args);
u32 cmd_commit_or_activate(void *unused0, struct FieldObj *obj, void *unused2, u32 *kind);
u32 cmd_toggle_flag(struct OwnerObj *owner, struct FieldObj *obj, void *unused, volatile u32 *block);
u32 cmd_set_sprite_slot(struct OwnerObj *owner, struct FieldObj *obj, void *unused, volatile u32 *block);
u32 cmd_set_obj_bit(void *owner, struct FieldObj *obj, void *thread, u32 *block);
u32 copy_word(void *unused, u32 *dst, u32 *src);
u32 cmd_copy_if_equal(void *ctx, u32 *out, u32 *args);
u32 cmd_set_var_from_flag(void *unused0, u8 *dst, s32 *args, u8 *value);
u32 cmd_copy_if_flag(struct OwnerObj *owner, u32 *dst, s32 *args);
u32 cmd_set_global_flag(u32 unused0, u32 unused1, u8 *args);
u32 cmd_stop_move(u8 *owner, u32 unused, u32 *cmd);
u32 cmd_find_slot(u8 *owner, struct FieldObj *objRef, u32 *out, u32 *rec, u32 kindArg, u32 countArg);
u32 cmd_set_clear_flag4(u8 *owner, u32 unused, u32 *cmd);
u32 obj_ready_for_step(u32 unused, u8 *obj);
void owner_reset_params_from_state(u8 *owner, u8 *state);
void thread_toggle_flag40_unless_2b5(u32 unused, struct FieldObj *obj, u8 *thread);
void thread_toggle_flag02_unless_07(u32 unused, struct FieldObj *obj, u8 *thread);
void thread_toggle_flag100_if_idle(u8 *owner, u32 unused, u8 *thread);
u32 script_thread_run_step(u8 *owner, struct FieldObj *arg, u8 *thread);
void task_unlink_reset_desc(u8 *task, u32 flags);
u8 *task_insert_default_desc(u8 *obj, u8 kind, u8 *data);
void *init_obj_slot_table(u8 **out);
u8 cmd_spawn_obj(void *table, u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY, u8 lifetime);

#endif /* GUARD_SCRIPT_OBJECT_CMDS_H */
