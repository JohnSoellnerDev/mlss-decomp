#ifndef GUARD_SCRIPT_BATTLE_EVENT_CMDS_H
#define GUARD_SCRIPT_BATTLE_EVENT_CMDS_H

#include "global.h"

struct BattleScript;
struct BattleThread;
struct ScriptThread;
struct TextLayer;

u32 cmd_own_attack(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_slot_attack(struct BattleScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_slot_remove(void *unused0, struct ScriptThread *thread, u32 *args);
u32 cmd_slot_change_hp(void *unused0, struct ScriptThread *thread, u32 *args);
u32 cmd_pause_active(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_set_hit_flags(void *unused0, struct BattleThread *thread, u32 *args);
u32 cmd_place_part(void *unused0, void *unused1, u32 *args);
u32 cmd_load_or_swap_parts(void *unused0, void *unused1, u32 *args);
u32 cmd_own_pass_damage(struct BattleScript *script, struct BattleThread *thread, u32 *args);

u32 cmd_battle_start_shake(struct BattleScript *script, void *unused, s32 *args);
u32 cmd_battle_scroll_in_direction(void *unused0, struct ScriptThread *thread, u32 *args);
u32 cmd_battle_scroll(void *unused0, struct ScriptThread *thread, u32 *args);
u32 cmd_open_menu_or_fade(void *unused0, void *unused1, u32 *args);
u32 cmd_battle_turn(void *unused0, void *unused1, s32 *args);
u32 cmd_slot_speech_box(struct BattleScript *script, struct TextLayer *unused1, void *unused2, u32 *args);
u32 cmd_battle_show_emote(struct BattleScript *script, void *unused, s32 *args);

void slot_save_anim(void *unused0, s16 idx);
void slot_restore_anim(void *unused0, s16 idx);
void slot_set_frame(void *unused0, s16 idx, s32 frameArg);

#endif /* GUARD_SCRIPT_BATTLE_EVENT_CMDS_H */
