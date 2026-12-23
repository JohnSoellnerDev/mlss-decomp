#ifndef GUARD_SCRIPT_PART_CMDS_H
#define GUARD_SCRIPT_PART_CMDS_H

#include "global.h"

struct BattleScript;
struct BattleThread;
struct ScriptThread;
struct Emotes;
struct TileHeap;

/* Commands and helpers of the battle scripts for their threads: start, stop, pause and wait for them, plus
 * what the battle calls to start scripts, set their variables and tell them about events. */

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
u32 battle_script_run_thread(struct BattleScript *script, struct BattleThread *node);
void battle_script_check_move(struct BattleScript *script, struct BattleThread *thread, u8 slot);
void battle_script_check_level(struct BattleScript *script, struct BattleThread *node, u8 idx);
void battle_script_check_attack(struct BattleScript *script, struct BattleThread *node);
void battle_script_check_slot(struct BattleScript *script, struct BattleThread *node);
void battle_script_init_text_layer(struct BattleScript *script, u8 idx, u8 layer, u8 pal, void *gfx,
                                   u16 bgArg, u16 timerTile, u8 timerPalette);
struct TileHeap *battle_script_create_text(struct BattleScript *script, u8 idx, u32 regionBase,
                                           u32 regionSize, u32 recordCount);
u16 battle_script_part_flags(struct BattleScript *script, u8 idx);
void battle_script_set_var_49(struct BattleScript *script, u8 value);
void battle_script_set_slot_var(struct BattleScript *script, u8 value);
void battle_script_set_enemies_left(struct BattleScript *script, u8 value);
void battle_script_raise_events(struct BattleScript *script, u32 mask);
void battle_script_clear_events(struct BattleScript *script, u32 mask);
void battle_script_set_events(struct BattleScript *script, u32 mask);
void battle_script_clear_slot(struct BattleScript *script, u8 idx);
void battle_script_start_part(struct BattleScript *script, u8 idx, u32 pc);
void battle_script_start_main(struct BattleScript *script, u32 pc);
void battle_emote_place(struct Emotes *table, u8 idx);
u32 battle_emote_countdown(struct Emotes *table, u8 idx);
void battle_emote_hide(struct Emotes *table, u8 idx);
void battle_emotes_destroy(struct Emotes *table, u32 flags);

#endif /* GUARD_SCRIPT_PART_CMDS_H */
