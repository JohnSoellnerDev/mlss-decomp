#ifndef GUARD_SCRIPT_SCENE_TASK_H
#define GUARD_SCRIPT_SCENE_TASK_H

#include "global.h"

struct BattleThread;
struct ScriptThread;
struct SlotStartCmd;
struct BattleScript;

/* Scene task: its setup, per-frame update, object ticking and move-node commands. */

struct BattleScript *battle_script_init(struct BattleScript *script, u8 prio, const u8 *tag);
void battle_script_destroy(struct BattleScript *script, u32 kind);
void battle_script_update(struct BattleScript *script);
void battle_script_interrupt_part(struct BattleScript *script, u8 slot, u32 pc);
void battle_script_update_waits(struct BattleScript *script);
void battle_script_count_anim(struct BattleScript *script, struct BattleThread *thread, u8 slot);
void battle_script_step_scroll(struct BattleScript *script, struct BattleThread *thread);
void battle_script_step_shake(struct BattleScript *script);
u8 battle_script_next_command(struct BattleScript *script, struct BattleThread *thread);
s8 battle_script_run_command(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_start_slot_script(struct BattleScript *script, struct ScriptThread *thread, struct SlotStartCmd *cmd,
                          u8 caller);
u32 cmd_branch_if_hit(struct BattleScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_own_set_flag(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_own_set_value(struct BattleScript *owner, void *unused, u32 *args);
u32 cmd_slot_set_flag(void *unused0, void *unused1, s32 *args);

#endif /* GUARD_SCRIPT_SCENE_TASK_H */
