#ifndef GUARD_SCRIPT_SHARED_CMDS_H
#define GUARD_SCRIPT_SHARED_CMDS_H

#include "global.h"

struct Emotes;
struct ScriptThread;
struct Sprite;
struct TextLayer;

struct CaseCmd
{
    u8 op; /* enum CompareOp */
    u8 filler1[3];
    u32 value;
    u32 pc;
};

struct BranchIfCmd
{
    u8 op; /* enum CompareOp */
    u8 filler1[3];
    u32 a;
    u32 b;
    u32 expect; /* jumps if the comparison is this */
    u32 pc;
};

struct SetVarKeysCmd
{
    s16 var;
    u8 filler2[2];
    u16 which; /* 0: just pressed, 1: held */
};

/* Commands that store something in a variable */
struct VarCmd
{
    s16 var;
    u8 filler2[2];
    u32 arg;
};

/* Arguments of the commands that open a text box (text_box_open) */
struct TextBoxCmd
{
    u8 slot;
    u8 filler1[3];
    s16 x;
    u8 filler6[2];
    s16 y;

    s32 size; /* width << 8 | height, or its index in gTextBoxHeights */
    u16 a6;
    u8 filler12[2];
    u32 style;
    u8 sound;
    u8 filler19[3];
    u8 **langTable;
};

struct BranchIfKeysCmd
{
    u32 flags; /* bit 0: jumps if the keys don't match, 1: the held keys instead of the pressed ones */
    u32 kind;  /* 0: none of `keys`, 1: all others */
    u32 keys;
    u32 pc;
};

struct SetVarCmd
{
    s16 var;
    u8 filler2[2];
    u32 op;
    u32 value;
    u32 operand;
};

/* Arguments of cmd_loop_next: the end of a loop */
struct LoopNextCmd
{
    u32 mode; /* bits 0-2: enum LoopStep, bits 3-4: LOOP_END_* */
    u8 op;    /* enum CompareOp */
    u8 filler5[3];
    u32 limit;
    u32 loopPc;
};

u32 cmd_set_bros_attack(void *ctx, void *unused, u32 *args);
u32 cmd_change_goods(void *ctx, struct ScriptThread *thread, s32 *args, u32 *vars);
u32 cmd_set_var_goods(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_loop_next(void *ctx, struct ScriptThread *thread, struct LoopNextCmd *cmd);

void thread_set_queued(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_set_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_clear_queued(void *ctx, struct ScriptThread *thread, struct ScriptThread *caller);
void thread_queue_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_start_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
bool thread_wait_for_anim(void *ctx, struct ScriptThread *thread, struct Sprite *sprite, u8 wait, u8 flip);
u8 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y);
void script_direction_offset(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ);
void thread_count_wait(void *ctx, struct ScriptThread *thread);
u8 script_compare(void *ctx, u8 op, u32 a, u32 b);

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
u32 cmd_menu_block_keys(void *ctx, void *unused, u32 *src);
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
u32 cmd_set_cancel_choice(void *ctx, void *unused, u32 *args);
u32 cmd_text_pause(void *unused, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_close_text(void *ctx, struct TextLayer *text, void *unused, u32 *slotArg);
u32 cmd_wait_text(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_text_box_at(void *ctx, struct TextLayer *text, void *unused, struct TextBoxCmd *cmd);
u32 cmd_text_box_raw(void *ctx, struct TextLayer *text, void *unused, struct TextBoxCmd *cmd);

u32 cmd_wait(void *ctx, struct ScriptThread *thread, u32 *count);
u32 cmd_branch_or_call(void *ctx, struct ScriptThread *thread, u32 *record);
u32 cmd_return(void *ctx, struct ScriptThread *thread);
u32 cmd_end(void *ctx, struct ScriptThread *thread);

#endif /* GUARD_SCRIPT_SHARED_CMDS_H */
