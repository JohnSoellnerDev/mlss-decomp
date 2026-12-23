#ifndef GUARD_SCRIPT_SLOT_CMDS_H
#define GUARD_SCRIPT_SLOT_CMDS_H

#include "global.h"

struct BattleScript;
struct ScriptThread;
struct DistanceVarCmd;
struct OwnPlayCmd;
struct OwnPlaySpriteCmd;
struct OwnShowCmd;
struct OwnShowSpriteCmd;
struct SlotMoveCmd;
struct SlotPlayCmd;
struct SlotPlaySpriteCmd;
struct SlotPosCmd;
struct SlotShowCmd;
struct SlotShowSpriteCmd;
struct SourceVarCmd;

/* The commands of the battle scripts that move the actors, give them animations and stats, let the enemies
 * attack and set up the battle. "Own" commands work on the slot whose thread runs, "slot" commands on the one
 * they name. */

u32 cmd_slot_set_value(struct BattleScript *script, void *unused, u32 *cmd);
u32 cmd_own_move(struct BattleScript *script, struct ScriptThread *thread, struct SlotMoveCmd *cmd);
u32 cmd_own_set_position(struct BattleScript *script, void *unused, struct SlotPosCmd *cmd);
u32 cmd_own_slide_to_stop(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_branch_if_own_still(struct BattleScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_own_move_to_slot(struct BattleScript *script, struct ScriptThread *thread, s16 *args);
u32 cmd_own_play_sprite_anim(struct BattleScript *script, struct ScriptThread *thread,
                             struct OwnPlaySpriteCmd *cmd);
u32 cmd_own_show_sprite_anim(struct BattleScript *script, void *unused, struct OwnShowSpriteCmd *cmd);
u32 cmd_own_play_anim(struct BattleScript *script, struct ScriptThread *thread, struct OwnPlayCmd *cmd);
u32 cmd_own_show_anim(struct BattleScript *script, void *unused, struct OwnShowCmd *cmd);
u32 cmd_slot_play_sprite_anim(struct BattleScript *script, struct BattleThread *thread,
                              struct SlotPlaySpriteCmd *cmd);
u32 cmd_slot_show_sprite_anim(struct BattleScript *script, void *unused, struct SlotShowSpriteCmd *cmd);
u32 cmd_slot_play_anim(struct BattleScript *script, struct BattleThread *thread, struct SlotPlayCmd *cmd);
u32 cmd_slot_show_anim(struct BattleScript *script, void *unused, struct SlotShowCmd *cmd);
u32 cmd_own_hold_sprite(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_slot_hold_sprite(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_slot_load_palette(struct BattleScript *script, struct BattleThread *thread, s32 *args);
u32 cmd_set_var_distance(struct BattleScript *script, struct BattleThread *thread, struct DistanceVarCmd *cmd,
                         u32 *vars);
u32 cmd_set_var_battle_value(struct BattleScript *script, struct BattleThread *thread,
                             struct SourceVarCmd *cmd, u32 *vars);
u32 cmd_set_var_slot_place(struct BattleScript *script, struct BattleThread *thread, s32 *cmd, u32 *vars);
u32 cmd_slot_set_stat(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_effect_or_join(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_scale_stat(void *unused0, void *unused1, u32 *args);
u32 cmd_own_attack(struct BattleScript *script, struct BattleThread *thread, u32 *cmd);
u32 cmd_slot_attack(struct BattleScript *script, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_remove(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_change_hp(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_pause_active(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_set_hit_flags(void *unused0, struct BattleThread *thread, u32 *cmd);
u32 cmd_place_part(void *unused0, void *unused1, u32 *cmd);
u32 cmd_load_or_swap_parts(void *unused0, void *unused1, u32 *cmd);
u32 cmd_own_pass_damage(struct BattleScript *script, struct BattleThread *thread, u32 *cmd);
u32 cmd_battle_start_shake(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_battle_scroll_in_direction(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_battle_scroll(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_open_menu_or_fade(void *unused0, void *unused1, u32 *cmd);
u32 cmd_battle_turn(void *unused0, void *unused1, s32 *cmd);
u32 cmd_slot_speech_box(struct BattleScript *script, struct TextLayer *unused1, void *unused2, u32 *data);
u32 cmd_battle_show_emote(struct BattleScript *script, void *unused, s32 *args);
void slot_save_anim(void *unused0, s16 idx);
void slot_restore_anim(void *unused0, s16 idx);
void slot_set_frame(void *unused0, s16 idx, s32 recordArg);

#endif /* GUARD_SCRIPT_SLOT_CMDS_H */
