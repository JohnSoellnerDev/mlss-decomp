#ifndef GUARD_SCRIPT_SLOT_VALUES_H
#define GUARD_SCRIPT_SLOT_VALUES_H

#include "global.h"

struct ActorPart;
struct BattleThread;
struct ScriptThread;
struct BattleScript;
struct BattleScript;
struct SubStartCmd;

/* Reads and writes slot values and positions for scripts, plus world flags and item rewards. */

void slot_set_speed_or_time(void *unused0, s16 idx, u32 value, u8 mode);
s32 slot_get_value(void *unused0, s16 slotIdx, s32 field);
u32 battle_chosen_entry(struct BattleScript *owner);
u32 battle_chosen_bros_level(struct BattleScript *owner);
u32 battle_change_goods(u16 id, u16 amount);
u32 battle_change_item_count(u8 index, s16 amount);
void battle_count_beaten(struct ActorPart *slot);
void battle_raise_events_and_pause(u32 bits);
void battle_clear_events(u32 bits);
void battle_set_events(u32 bits);
void battle_raise_events(u32 bits);
void battle_allow_dodge(u8 active);
void slot_start_motion(s16 index, u8 refresh_ring);
void slot_set_move_time(s16 index, u32 timer);
void slot_set_target(s32 idxArg, s32 x, s32 y, s32 z, u8 flag);
void part_interrupt_script(struct ActorPart *obj);
void part_start_script(struct ActorPart *obj);
u32 slot_find_most_hurt(void *unused0, s32 threshold);
u32 slot_find_lowest_hp(void *unused0, s32 threshold);
u32 slot_find_highest_hp(void *unused0, s32 threshold);
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ);
void slot_set_pos_rel(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void slot_set_flip(void *unused0, s16 idx, s8 flag);
void slot_set_ofs_z(void *unused0, s16 idx, s32 biasArg);
void slot_screen_pos(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ);
u32 cmd_battle_wait_emote(struct BattleScript *script, struct ScriptThread *thread, u32 *keyPtr);
u32 cmd_battle_hide_emote(struct BattleScript *script, void *unused1, u32 *key);
u32 cmd_battle_control_fade(void *unused0, void *unused1, u32 *cmd);
u32 cmd_battle_wait_fade(void *unused0, struct ScriptThread *thread);
u32 cmd_battle_fade_palettes(void *unused0, void *unused1, struct SubStartCmd *cmd);
u32 cmd_battle_fade_background(void *unused0, void *unused1, struct SubStartCmd *cmd);
u32 cmd_battle_wait_shake(struct BattleScript *owner, struct ScriptThread *thread);
u32 cmd_battle_stop_shake(struct BattleScript *owner, void *unused);
u32 cmd_slot_spawn_effect(void *unused0, void *unused1, s32 *args);
u32 cmd_slot_replace_beaten(void *owner, void *rec, s32 *args);
u32 cmd_noop(void *unused0, void *unused1, u32 *args);
u32 cmd_wait_unpacking(void *unused0, struct ScriptThread *thread);
u32 cmd_set_last_target(void *unused0, void *unused1, u32 *block);
u32 cmd_set_next_battle(void *unused0, void *unused1, u32 *block);
u32 cmd_count_beaten_or_wait(void *unused0, struct BattleThread *thread, u32 *args);
u32 cmd_set_bros_level(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_move_tiles(void *unused0, void *unused1, u32 *args);
u8 cmd_slot_copy_home(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_set_home(void *unused0, void *unused1, u32 *block);
u32 cmd_free_extra_slot(void *unused0, void *unused1, s32 *p);
u32 cmd_init_extra_slot(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_set_targetable(void *obj, void *unused, u32 *args);
u32 cmd_slot_set_hit_status(struct BattleScript *obj, void *unused, u32 *p);
u32 cmd_own_set_hit_status(struct BattleScript *owner, struct BattleThread *thread, u32 *args);
u32 cmd_slot_go_home(void *obj, void *unused, s32 *args);
u32 cmd_own_wait_attack(struct BattleScript *owner, struct BattleThread *thread, u32 *args);
u32 cmd_block_battle_keys(void *obj, void *unused, u32 *args);
u32 cmd_allow_battle_keys(void *obj, void *unused, u32 *args);
u32 cmd_swap_slots(void *obj, void *unused, u32 *args);
u32 cmd_battle_display(void *obj, void *unused, u32 *args);
u32 cmd_end_battle(void *obj, void *unused, u32 *args);
u8 cmd_battle_change_goods(struct BattleScript *obj, struct ScriptThread *thread, u32 *cmd, u32 *vars);
u32 cmd_set_var_slot_by_hp(struct BattleScript *obj, struct BattleThread *thread, s16 *rec, u32 *vars);
u32 cmd_set_var_slot_value(struct BattleScript *obj, struct BattleThread *thread, s16 *args, u32 *vars);
u32 cmd_battle_event(struct BattleScript *obj, struct ScriptThread *thread, u32 *p);
u32 cmd_pause_battle(void *obj, void *unused, u32 *args);
u32 cmd_slot_show_frame(struct BattleScript *obj, void *unused, s16 *args);
u32 cmd_own_place_near_slot(struct BattleScript *obj, void *unused, s32 *args);
u32 cmd_own_place_at_slot(struct BattleScript *obj, void *unused, s16 *args);

#endif /* GUARD_SCRIPT_SLOT_VALUES_H */
