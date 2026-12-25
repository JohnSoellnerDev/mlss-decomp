#ifndef GUARD_SCRIPT_BATTLE_ACTOR_CMDS_H
#define GUARD_SCRIPT_BATTLE_ACTOR_CMDS_H

#include "global.h"

struct BattleScript;
struct BattleThread;
struct DistanceVarCmd;

struct OwnPlayCmd;
struct OwnPlaySpriteCmd;
struct OwnShowCmd;
struct OwnShowSpriteCmd;
struct ScriptThread;

struct SlotMoveCmd;
struct SlotPlayCmd;
struct SlotPlaySpriteCmd;
struct SlotPosCmd;
struct SlotShowCmd;
struct SlotShowSpriteCmd;
struct SlotStartCmd;
struct SourceVarCmd;

u32 cmd_start_slot_script(struct BattleScript *script, struct ScriptThread *thread, struct SlotStartCmd *cmd,
                          u8 caller);
u32 cmd_branch_if_hit(struct BattleScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_own_set_flag(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_own_set_value(struct BattleScript *script, void *unused, u32 *args);
u32 cmd_slot_set_flag(void *unused0, void *unused1, s32 *args);

u32 cmd_slot_set_value(struct BattleScript *script, void *unused, u32 *args);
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
u32 cmd_set_var_slot_place(struct BattleScript *script, struct BattleThread *thread, s32 *args, u32 *vars);

u32 cmd_slot_set_stat(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_effect_or_join(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_scale_stat(void *unused0, void *unused1, u32 *args);

#endif /* GUARD_SCRIPT_BATTLE_ACTOR_CMDS_H */
