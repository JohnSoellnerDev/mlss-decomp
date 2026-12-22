#ifndef GUARD_SCRIPT_SLOT_CMDS_H
#define GUARD_SCRIPT_SLOT_CMDS_H

#include "global.h"

struct BattleScript;
struct ScriptThread;
struct SlotActionCmd;
struct SlotActionWaitCmd;
struct SlotRecordCmd;
struct SlotReloadCmd;
struct SlotStateCmd;
struct SlotAnimStateCmd;
struct SlotAnimReloadCmd;
struct SlotMoveCmd;
struct SlotPosCmd;
struct DistanceVarCmd;
struct SourceVarCmd;

/* Script commands that move, set, release and spawn the sprite slots of an owner. */

u32 cmd_slot_set_value(struct BattleScript *owner, void *unused, u32 *cmd);
u32 cmd_own_move(struct BattleScript *owner, struct ScriptThread *thread, struct SlotMoveCmd *cmd);
u32 cmd_own_set_position(struct BattleScript *owner, void *unused, struct SlotPosCmd *cmd);
u32 cmd_own_slide_to_stop(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_branch_if_own_still(struct BattleScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_own_move_to_slot(struct BattleScript *owner, struct ScriptThread *thread, s16 *args);
u32 cmd_own_play_sprite_anim(struct BattleScript *owner, struct ScriptThread *thread,
                             struct SlotStateCmd *cmd);
u32 cmd_own_show_sprite_anim(struct BattleScript *owner, void *unused, struct SlotActionCmd *cmd);
u32 cmd_own_play_anim(struct BattleScript *owner, struct ScriptThread *thread, struct SlotActionWaitCmd *cmd);
u32 cmd_own_show_anim(struct BattleScript *owner, void *unused, struct SlotRecordCmd *cmd);
u32 cmd_slot_play_sprite_anim(struct BattleScript *owner, struct BattleThread *thread,
                              struct SlotAnimStateCmd *cmd);
u32 cmd_slot_show_sprite_anim(struct BattleScript *owner, void *unused, struct SlotAnimReloadCmd *cmd);
u32 cmd_slot_play_anim(struct BattleScript *owner, struct BattleThread *thread, struct SlotStateCmd *cmd);
u32 cmd_slot_show_anim(struct BattleScript *owner, void *unused, struct SlotReloadCmd *cmd);
u32 cmd_own_hold_sprite(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_slot_hold_sprite(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_slot_load_palette(struct BattleScript *owner, struct BattleThread *thread, s32 *args);
u32 cmd_set_var_distance(struct BattleScript *owner, struct BattleThread *thread, struct DistanceVarCmd *cmd,
                         u32 *vars);
u32 cmd_set_var_battle_value(struct BattleScript *owner, struct BattleThread *thread,
                             struct SourceVarCmd *cmd, u32 *vars);
u32 cmd_set_var_slot_place(struct BattleScript *owner, struct BattleThread *thread, s32 *cmd, u32 *vars);
u32 cmd_slot_set_stat(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_effect_or_join(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_scale_stat(void *unused0, void *unused1, u32 *args);
u32 cmd_own_attack(struct BattleScript *owner, struct BattleThread *thread, u32 *cmd);
u32 cmd_slot_attack(struct BattleScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_remove(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_change_hp(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_pause_active(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_set_hit_flags(void *unused0, struct BattleThread *thread, u32 *cmd);
u32 cmd_place_part(void *unused0, void *unused1, u32 *cmd);
u32 cmd_load_or_swap_parts(void *unused0, void *unused1, u32 *cmd);
u32 cmd_own_pass_damage(struct BattleScript *owner, struct BattleThread *thread, u32 *cmd);
u32 cmd_battle_start_shake(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_battle_scroll_in_direction(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_battle_scroll(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_open_menu_or_fade(void *unused0, void *unused1, u32 *cmd);
u32 cmd_battle_turn(void *unused0, void *unused1, s32 *cmd);
u32 cmd_slot_speech_box(struct BattleScript *owner, struct TextLayer *unused1, void *unused2, u32 *data);
u32 cmd_battle_show_emote(struct BattleScript *owner, void *unused, s32 *args);
void slot_save_anim(void *unused0, s16 idx);
void slot_restore_anim(void *unused0, s16 idx);
void slot_set_frame(void *unused0, s16 idx, s32 recordArg);

#endif /* GUARD_SCRIPT_SLOT_CMDS_H */
