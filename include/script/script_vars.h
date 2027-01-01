#ifndef GUARD_SCRIPT_SCRIPT_VARS_H
#define GUARD_SCRIPT_SCRIPT_VARS_H

#include "global.h"
#include "struct/game_vars.h"

struct ScriptThread;

u16 vector_angle(s32 x, s32 y);
void bros_attack_enable(s16 index, s16 kind, s16 attack);
void bros_attack_disable(s16 index, s16 kind, s16 attack);
u32 script_fetch_command(ScriptThread *thread, s32 *out, GameVars *unused, s32 *vars, u32 *localFlags,
                         u32 *threadFlags);
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag);

void set_flag(u32 *localFlags, u32 *threadFlags, u16 flag, u8 value);

u16 read_var(u16 id);
void write_var(u16 id, u16 value);
void script_reader_free(void);
void script_reader_alloc(void);

u32 var_count_down(u16 id);
u16 var_count_up(u16 id);
void set_script_var(s32 *vars, s32 *threadVars, s16 index, s32 value);
s32 get_script_var(s32 *vars, s32 *threadVars, s16 index);
void set_var(s32 *vars, s32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, s32 value);
void game_vars_free(void);
void game_vars_alloc(void);

/* The bit reader that runs in RAM (script/script_bits.s) */
extern u8 script_read_bits[];
extern u8 script_read_bits_end[];

#endif /* GUARD_SCRIPT_SCRIPT_VARS_H */
