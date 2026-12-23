#ifndef GUARD_SCRIPT_VAR_CMDS_H
#define GUARD_SCRIPT_VAR_CMDS_H

#include "global.h"

struct SetVarCmd;
struct BranchIfCmd;
struct CaseCmd;
struct LoopNextCmd;
struct Emotes;
struct FieldObj;
struct SetVarKeysCmd;
struct BranchIfKeysCmd;
struct ScriptTask;
struct ScriptThread;
struct Sprite;
struct TextBoxCmd;
struct TextLayer;
struct VarCmd;

/* The commands all scripts share: variables, jumps, loops, keys, texts, sounds, the timer and what the party
 * has; and the threads they run in. At the end is the dispatcher of the field scripts with what runs their
 * threads. */

u32 cmd_set_bros_attack(void *ctx, void *unused, u32 *args);
u32 cmd_change_goods(void *ctx, struct ScriptThread *thread, s32 *cmd, u32 *vars);
u32 cmd_set_var_goods(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_loop_next(void *ctx, struct ScriptThread *thread, struct LoopNextCmd *cmd);
void thread_set_queued(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_set_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_clear_queued(void *ctx, struct ScriptThread *thread, struct ScriptThread *caller);
void thread_queue_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_start_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
u8 thread_wait_for_anim(void *ctx, struct ScriptThread *thread, struct Sprite *sprite, u8 wait, u8 flip);
u8 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y);
void script_direction_offset(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ);
void thread_count_wait(void *ctx, struct ScriptThread *thread);
u8 script_compare(void *ctx, u32 op, u32 a, u32 b);
u32 cmd_set_var_language(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 cmd_rumble(void *ctx, void *unused, u32 *rec);
u32 cmd_system(void *ctx, void *unused, u32 *mode_ptr);
u32 cmd_case(void *ctx, struct ScriptThread *thread, struct CaseCmd *cmd);
u32 cmd_loop_leave(void *ctx, struct ScriptThread *thread);
u32 cmd_switch(void *ctx, struct ScriptThread *thread, u32 *value);
u32 cmd_loop_start(void *ctx, struct ScriptThread *thread, u32 *src);
u32 cmd_branch_random(void *ctx, struct ScriptThread *thread, u32 *table);
u32 cmd_set_var_random(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 cmd_set_key_sounds(void *ctx, void *unused, u16 *rec);
u32 cmd_branch_if_keys_fired(void *ctx, struct ScriptThread *thread, struct BranchIfKeysCmd *cmd);
u32 cmd_branch_if_keys(void *ctx, struct ScriptThread *thread, struct BranchIfKeysCmd *cmd);
u32 cmd_set_var_keys_fired(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 cmd_set_var_keys(void *ctx, struct ScriptThread *thread, struct SetVarKeysCmd *cmd, u32 *vars);
u32 cmd_menu_allow_keys(void *ctx, void *unused, u32 *src);
u32 cmd_turn_dpad(void *ctx, void *unused, u8 *mode);
u32 cmd_press_keys(void *ctx, void *unused, u32 *src);
u32 cmd_branch_if(void *ctx, struct ScriptThread *thread, struct BranchIfCmd *cmd);
u32 cmd_set_var(void *ctx, struct ScriptThread *thread, struct SetVarCmd *cmd, u32 *vars, u32 *localFlags,
                u32 *threadFlags);
u32 cmd_set_var_bro_stat(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_set_var_timer(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_set_timer_pos(void *ctx, void *unused, u32 *args);
u32 cmd_set_timer_direction(void *ctx, void *unused, u32 *args);
u32 cmd_set_timer_time(void *ctx, void *unused, u32 *args);
u32 cmd_none(void);
u32 cmd_wait_emote(void *ctx, struct Emotes *table, struct ScriptThread *thread, u32 *id);
u32 cmd_none_2(void);
u32 cmd_hide_emote(void *ctx, struct Emotes *table, void *unused, u32 *id);
u32 cmd_set_var_choice(void *ctx, struct ScriptThread *thread, s16 *varIndex, u32 *vars);
u32 cmd_branch_if_choice(void *ctx, struct ScriptThread *thread, u32 *args);
u32 cmd_branch_if_text_open(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_set_sound_volume(void *ctx, void *unused, u32 *rec);
u32 cmd_sound(void *ctx, struct ScriptThread *thread, u32 *args);
u32 cmd_music_with_volume(void *ctx, void *unused, u32 *args);
u32 cmd_music(void *ctx, struct ScriptThread *thread, u32 *args);
u32 cmd_set_cancel_choice(void *ctx, void *unused, u32 *arg);
u32 cmd_text_pause(void *unused, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_close_text(void *ctx, struct TextLayer *text, void *unused, u32 *slotArg);
u32 cmd_wait_text(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_text_box_at(void *ctx, struct TextLayer *text, void *unused, struct TextBoxCmd *cmd);
u32 cmd_text_box_raw(void *ctx, struct TextLayer *text, void *unused, struct TextBoxCmd *cmd);
u32 cmd_wait(void *ctx, struct ScriptThread *thread, u32 *count);
u32 cmd_branch_or_call(void *ctx, struct ScriptThread *thread, u32 *record);
u32 cmd_return(void *ctx, struct ScriptThread *thread);
u32 cmd_end(void *ctx, struct ScriptThread *thread);
void field_script_update_objects(struct ScriptTask *script);
void field_script_count_anim(void *ctx, struct FieldObj *obj, struct ScriptThread *thread);
void field_script_start_on_free(struct ScriptTask *script, struct FieldObj *obj, u8 mode, u32 pc);
u8 field_script_next_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread);
s8 field_script_run_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                            u32 *args);
s8 cmd_start_object_script(struct ScriptTask *script, struct FieldObj *own, struct ScriptThread *thread,
                           u32 *args, u8 caller);

#endif /* GUARD_SCRIPT_VAR_CMDS_H */
