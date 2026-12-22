#ifndef GUARD_SCRIPT_SCENE_TASK_H
#define GUARD_SCRIPT_SCENE_TASK_H

#include "global.h"

struct BattleThread;
struct ScriptThread;
struct SlotStartCmd;
struct BattleScript;

/* Scene task: its setup, per-frame update, object ticking and move-node commands. */

struct BattleScript *owner_init_state(struct BattleScript *script, u8 prio, const u8 *tag);
void free_task_state(struct BattleScript *script, u32 kind);
void task_update(struct BattleScript *script);
void task_slot_write(struct BattleScript *script, u8 slot, u32 pc);
void task_tick_objects(struct BattleScript *script);
void cmd_update_kind(struct BattleScript *script, struct BattleThread *thread, u8 slot);
void world_scroll_step(struct BattleScript *script, struct BattleThread *thread);
void world_target_motion(struct BattleScript *script);
u32 node_step(struct BattleScript *script, struct BattleThread *thread);
s8 run_node_command(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_reset_slot_node(struct BattleScript *script, struct ScriptThread *thread, struct SlotStartCmd *cmd,
                        u8 caller);
u32 cmd_copy_if_active(struct BattleScript *owner, struct ScriptThread *thread, u32 *args);
u32 entry_flag_command(struct BattleScript *owner, void *unused, s32 *args);
u32 entry_value_command(struct BattleScript *owner, void *unused, u32 *args);
u32 entry_mode_command(void *unused0, void *unused1, s32 *args);

#endif /* GUARD_SCRIPT_SCENE_TASK_H */
