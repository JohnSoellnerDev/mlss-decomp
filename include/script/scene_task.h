#ifndef GUARD_SCRIPT_SCENE_TASK_H
#define GUARD_SCRIPT_SCENE_TASK_H

#include "global.h"

struct Cmd;
struct ObjTask;
struct Owner;
struct ScriptSlot;

/* Scene task: its setup, per-frame update, object ticking and move-node commands. */

struct ObjTask *owner_init_state(struct ObjTask *task, u8 prio, u8 *data);
void free_task_state(struct ObjTask *task, u32 kind);
void task_update(u8 *task);
void task_slot_write(u8 *task, u8 slot, u32 script);
void task_tick_objects(u8 *task);
void cmd_update_kind(u8 *owner, u8 *arg, u8 kind);
void world_scroll_step(u8 *owner, u8 *obj);
void world_target_motion(u8 *task);
u32 node_step(u8 *task, u8 *node);
s8 run_node_command(u8 *owner, u8 *node, u32 *buf);
u32 cmd_reset_slot_node(struct Owner *owner, struct ScriptSlot *node, struct Cmd *cmd, u8 sub);
u32 cmd_copy_if_active(struct Owner *owner, u32 *dst, u32 *args);
u32 entry_flag_command(struct Owner *owner, void *unused, struct Cmd *cmd);
u32 entry_value_command(struct Owner *owner, void *unused, u32 *args);
u32 entry_mode_command(void *unused0, void *unused1, struct Cmd *cmd);

#endif /* GUARD_SCRIPT_SCENE_TASK_H */
