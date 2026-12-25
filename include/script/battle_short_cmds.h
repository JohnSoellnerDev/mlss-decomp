#ifndef GUARD_SCRIPT_BATTLE_SHORT_CMDS_H
#define GUARD_SCRIPT_BATTLE_SHORT_CMDS_H

#include "global.h"

struct BattleFadeCmd;
struct BattleScript;
struct BattleThread;
struct ScriptThread;
struct SlotByHpCmd;
struct SlotShowFrameCmd;
struct SlotValueCmd;

u32 cmd_battle_wait_emote(struct BattleScript *script, struct ScriptThread *thread, u32 *key);
u32 cmd_battle_hide_emote(struct BattleScript *script, void *unused1, u32 *key);

u32 cmd_battle_control_fade(void *unused0, void *unused1, u32 *args);
u32 cmd_battle_wait_fade(void *unused0, struct ScriptThread *thread);
u32 cmd_battle_fade_palettes(void *unused0, void *unused1, struct BattleFadeCmd *cmd);
u32 cmd_battle_fade_background(void *unused0, void *unused1, struct BattleFadeCmd *cmd);
u32 cmd_battle_wait_shake(struct BattleScript *script, struct ScriptThread *thread);
u32 cmd_battle_stop_shake(struct BattleScript *script, void *unused);

u32 cmd_slot_spawn_effect(void *unused0, void *unused1, s32 *args);
u32 cmd_slot_replace_beaten(void *script, void *rec, s32 *args);
u32 cmd_noop(void *unused0, void *unused1, u32 *args);
u32 cmd_wait_unpacking(void *unused0, struct ScriptThread *thread);
u32 cmd_set_last_target(void *unused0, void *unused1, u32 *args);
u32 cmd_set_next_battle(void *unused0, void *unused1, u32 *args);
u32 cmd_count_beaten_or_wait(void *unused0, struct BattleThread *thread, u32 *args);
u32 cmd_set_bros_level(void *unused0, void *unused1, u32 *args);

u32 cmd_slot_move_tiles(void *unused0, void *unused1, u32 *args);
u8 cmd_slot_copy_home(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_set_home(void *unused0, void *unused1, u32 *args);
u32 cmd_free_extra_slot(void *unused0, void *unused1, s32 *args);
u32 cmd_init_extra_slot(void *unused0, void *unused1, u32 *args);

u32 cmd_slot_set_targetable(void *obj, void *unused, u32 *args);
u32 cmd_slot_set_hit_status(struct BattleScript *obj, void *unused, u32 *args);
u32 cmd_own_set_hit_status(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_slot_go_home(void *obj, void *unused, s32 *args);
u32 cmd_own_wait_attack(struct BattleScript *script, struct BattleThread *thread, u32 *args);

u32 cmd_block_battle_keys(void *obj, void *unused, u32 *args);
u32 cmd_block_all_battle_keys(void *obj, void *unused, u32 *args);
u32 cmd_swap_slots(void *obj, void *unused, u32 *args);
u32 cmd_battle_display(void *obj, void *unused, u32 *args);
u32 cmd_end_battle(void *obj, void *unused, u32 *args);

u8 cmd_battle_change_goods(struct BattleScript *obj, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_set_var_slot_by_hp(struct BattleScript *obj, struct BattleThread *thread, struct SlotByHpCmd *cmd,
                           u32 *vars);
u32 cmd_set_var_slot_value(struct BattleScript *obj, struct BattleThread *thread, struct SlotValueCmd *cmd,
                           u32 *vars);

u32 cmd_battle_event(struct BattleScript *obj, struct ScriptThread *thread, u32 *args);
u32 cmd_pause_battle(void *obj, void *unused, u32 *args);
u32 cmd_slot_show_frame(struct BattleScript *obj, void *unused, struct SlotShowFrameCmd *cmd);
u32 cmd_own_place_near_slot(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_own_place_at_slot(struct BattleScript *script, void *unused, s32 *args);

u32 cmd_branch_if_slot_still(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_own_move_in_direction(struct BattleScript *owner, struct BattleThread *node, u32 *args);
u32 cmd_wait_battle(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_branch_if_thread_busy(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u8 cmd_battle_return(struct BattleScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_battle_set_var_thread_runs(struct BattleScript *script, struct BattleThread *node, u32 *args,
                                   u32 *vars);
u32 cmd_battle_branch_if_thread_runs(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_battle_stop_thread(struct BattleScript *script, struct BattleThread *node, u32 *args);
u32 cmd_battle_start_thread(struct BattleScript *script, struct BattleThread *unused, u32 *args, u8 slot);
u32 cmd_stop_slot_script(struct BattleScript *script, void *unused, u32 *args);
u32 cmd_wait_slot_script(struct BattleScript *script, struct ScriptThread *thread, u32 *args, u8 caller);
u32 cmd_pause_slot_script(struct BattleScript *script, void *unused, u32 *args);

#endif /* GUARD_SCRIPT_BATTLE_SHORT_CMDS_H */
