#ifndef GUARD_SCRIPT_SCRIPT_VARS_H
#define GUARD_SCRIPT_SCRIPT_VARS_H

#include "global.h"
#include "struct/game_vars.h"

struct ScriptThread;

u16 vector_angle(s32 x, s32 y);
void bros_attack_enable(s16 index, s16 kind, u16 attack);
void bros_attack_disable(s16 index, s16 kind, u16 attack);
u32 script_fetch_command(struct ScriptThread *thread, u32 *out, struct GameVars *unused, u32 *vars,
                         u32 *localFlags, u32 *threadFlags);
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag);

void set_flag(u32 *localFlags, u32 *threadFlags, u16 flag, u8 value);

/* A flag of the game or of the room */
#define GAME_FLAG(flag)            test_flag(gGameVars->roomFlags, NULL, flag)
#define SET_GAME_FLAG(flag, value) set_flag(gGameVars->roomFlags, NULL, flag, value)

/* The hammers the bros have: 0 none, 1 normal, 2 super, 3 ultra. */
#define GET_BEST_HAMMERS(level)                   \
    if (!GAME_FLAG(FLAG_ULTRA_HAMMERS))           \
    {                                             \
        if (!GAME_FLAG(FLAG_SUPER_HAMMERS))       \
            level = GAME_FLAG(FLAG_HAMMERS) != 0; \
        else                                      \
            level = 2;                            \
    }                                             \
    else                                          \
    {                                             \
        level = 3;                                \
    }

u16 read_var(u16 id);
void write_var(u16 id, u16 value);
void script_reader_free(void);
void script_reader_alloc(void);
u32 var_count_down(u16 id);
u16 var_count_up(u16 id);
void set_script_var(u32 *vars, u32 *threadVars, s16 index, u32 value);
u32 get_script_var(u32 *vars, u32 *threadVars, s16 index);
void set_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, u32 value);
u32 get_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id);
void game_vars_free(void);
void game_vars_alloc(void);

#endif /* GUARD_SCRIPT_SCRIPT_VARS_H */
