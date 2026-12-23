#ifndef GUARD_SCRIPT_SCENE_TASK_H
#define GUARD_SCRIPT_SCENE_TASK_H

#include "global.h"

struct BattleThread;
struct ScriptThread;
struct SlotStartCmd;
struct BattleScript;

/* The task of the battle scripts: one main thread, a thread for each enemy and bro (the "parts") and 16
 * threads that scripts start in the slots. battle_script_update runs them all once a frame;
 * battle_script_run_command holds the commands they know. At the end are the commands that start a slot's
 * script and set flags and values of a slot. */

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
u32 cmd_branch_if_hit(struct BattleScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_own_set_flag(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_own_set_value(struct BattleScript *script, void *unused, u32 *args);
u32 cmd_slot_set_flag(void *unused0, void *unused1, s32 *args);

#endif /* GUARD_SCRIPT_SCENE_TASK_H */
