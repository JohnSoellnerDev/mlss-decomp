#ifndef GUARD_SCRIPT_OBJECT_CMDS_H
#define GUARD_SCRIPT_OBJECT_CMDS_H

#include "global.h"

struct SlotTable;
struct FieldObj;
struct ListEntryArgs;
struct ScriptTask;
struct Task;

/* Script commands on object-list entries, object modes and thread flags. */

s8 obj_entry_command(struct ScriptTask *owner, void *unused, u32 *block);
s8 obj_request_command(struct ScriptTask *owner, void *unused, u32 *block);
s8 obj_entry_mode(void *unused0, struct FieldObj *obj, void *unused2, s32 *args);
s8 obj_request_halfword(void *unused0, struct FieldObj *obj, void *unused2, u16 *args);
u32 obj_state_entry(struct ScriptTask *owner, void *unused, u32 *args);
u32 obj_state_direct(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, s32 *block);
s8 obj_reset_command(struct ScriptTask *owner, void *unused, u32 *args);
u32 obj_state_entry_plain(struct ScriptTask *owner, void *unused, u32 *block);
s8 obj_routine_entry(struct ScriptTask *owner, void *unused, s32 *args);
u32 cmd_place_list_entry(struct ScriptTask *owner, void *unused, struct ListEntryArgs *args);
s8 obj_set_state_entry(struct ScriptTask *owner, void *unused, u32 *block);
s8 cmd_apply_list_entry(struct ScriptTask *owner, void *unused, u32 *cmd);
s8 obj_sub_pair_command(struct ScriptTask *owner, void *unused, u32 *block);
s8 obj_state_read_command(void *unused0, struct FieldObj *obj, void *unused2, u32 *block);
u32 cmd_set_obj_state(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_place_object_toggle(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                           u32 *args);
u32 cmd_set_obj_state_b(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                        u32 *args);
s8 cmd_commit_or_activate(void *unused0, struct FieldObj *obj, void *unused2, u32 *kind);
s8 cmd_toggle_flag(struct ScriptTask *owner, struct FieldObj *obj, void *unused, volatile u32 *block);
s8 cmd_set_sprite_slot(struct ScriptTask *owner, struct FieldObj *obj, void *unused, volatile u32 *block);
s8 cmd_set_obj_bit(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *block);
s8 copy_word(void *unused, struct ScriptThread *thread, u32 *src);
s8 cmd_copy_if_equal(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args);
s8 cmd_set_var_from_flag(void *unused0, struct ScriptThread *thread, s32 *args, u32 *vars);
s8 cmd_copy_if_flag(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args);
s8 cmd_set_global_flag(void *unused0, void *unused1, u32 *args);
s8 cmd_stop_move(struct ScriptTask *owner, struct ScriptThread *unused, u32 *cmd);
s8 cmd_find_slot(struct ScriptTask *owner, struct FieldObj *objRef, struct ScriptThread *thread, u32 *rec,
                 u32 callerArg, u32 countArg);
s8 cmd_set_clear_flag4(struct ScriptTask *owner, struct ScriptThread *unused, u32 *cmd);
u32 obj_ready_for_step(void *unused, struct FieldObj *obj);
void owner_reset_params_from_state(struct ScriptTask *owner, struct ScriptThread *thread);
void thread_toggle_flag40_unless_2b5(void *unused, struct FieldObj *obj, struct ScriptThread *thread);
void thread_toggle_flag02_unless_07(void *unused, struct FieldObj *obj, struct ScriptThread *thread);
void thread_toggle_flag100_if_idle(struct ScriptTask *owner, void *unused, struct ScriptThread *thread);
u32 script_thread_run_step(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread);
void task_unlink_reset_desc(struct Task *task, u32 flags);
struct Task *task_insert_default_desc(struct Task *obj, u8 kind, const u8 *tag);
struct SlotTable *init_obj_slot_table(struct SlotTable *table);
u8 cmd_spawn_obj(struct SlotTable *table, u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY,
                 u8 lifetime);

#endif /* GUARD_SCRIPT_OBJECT_CMDS_H */
