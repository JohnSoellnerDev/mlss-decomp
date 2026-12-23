/* The commands all scripts share: variables, jumps, loops, keys, texts, sounds, the timer and what the party
 * has; and the threads they run in. At the end is the dispatcher of the field scripts with what runs their
 * threads. */

#include "global.h"
#include "struct/screen_timer.h"
#include "struct/room.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/script.h"
#include "struct/items.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/obj_tweens.h"
#include "scene/scene_modes.h"
#include "script/party_rewards.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "struct/stack_arg.h"
#include "field/obj_motion.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "hero/hero_follow.h"
#include "scene/scene_obj_state.h"
#include "script/entity_cmds.h"
#include "script/object_cmds.h"
#include "script/var_cmds.h"
#include "script/script_commands.h"
#include "system/mt19937.h"
#include "system/ram_routines.h"
#include "system/interwork_glue.h"
#include "script/field_commands.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"
#include "effect/effect_state.h"
#include "field/obj_flags.h"
#include "text/text_box.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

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
    u32 kind; /* 0: none of `keys`, 1: all others */
    u32 keys;
    u32 pc;
};

/* What cmd_set_var stores: the value alone or with the operand */
enum BinaryOp
{
    BINOP_NONE,
    BINOP_ADD,
    BINOP_SUB,
    BINOP_MUL,
    BINOP_DIV,
    BINOP_MOD,
    BINOP_SHL,
    BINOP_SHR,
    BINOP_AND,
    BINOP_OR,
    BINOP_XOR,
    BINOP_LOGICAL_NOT,
    BINOP_BITWISE_NOT
};

/* The comparisons of the scripts (script_compare) */
enum CompareOp
{
    CMP_EQ,           /* a == b */
    CMP_NE,           /* a != b */
    CMP_LT,           /* a < b, signed */
    CMP_GT,           /* a > b, signed */
    CMP_LE,           /* a <= b, signed */
    CMP_GE,           /* a >= b, signed */
    CMP_OR = 8,       /* a or b is nonzero */
    CMP_AND,          /* a and b share a bit */
    CMP_XOR,          /* a and b differ */
    CMP_LOGICAL_NOT,  /* a is 0 (b unused) */
    CMP_BITWISE_NOT   /* ~a is nonzero, a isn't 0xFFFFFFFF (b unused) */
};

struct SetVarCmd
{
    s16 var;
    u8 filler2[2];
    u32 op;
    u32 value;
    u32 operand;
};

/* args[0] = 0: the bros can (args[1] = 0) or can't use technique args[2]: 0-8 are Mario's with Jump, Hammer
 * and Hand, three each, 9-17 are Luigi's. */
u32 cmd_set_bros_attack(void *ctx, void *unused, u32 *args)
{
    struct BroStats *hero;

    u16 clear;
    s32 index;
    s16 flag;
    s16 bitInSet;
    if ((*(args++)) == 0)
    {
        hero = gParty->bros;
        clear = *(args++);
        index = (u16)*args;
        if ((s16)index > 8)
        {
            hero++; /* Luigi */
            index = (s16)index - 9;
            index = (u16)index;
        }
        flag = index;
        if (flag <= 2)
        {
            if (clear)
                hero->brosJump &= ~(1 << flag);
            else
                hero->brosJump |= 1 << flag;
        }
        else if (flag <= 5)
        {
            bitInSet = flag - 3;
            if (clear)
                hero->brosHammer &= ~(1 << bitInSet);
            else
                hero->brosHammer |= 1 << bitInSet;
        }
        else
        {
            bitInSet = flag - 6;
            if (clear)
                hero->brosHand &= ~(1 << bitInSet);
            else
                hero->brosHand |= 1 << bitInSet;
        }
    }
    return 1;
}

/* Gives the party something or takes it away. cmd[1]: 0: thing cmd[2] (enum Goods << 7 | its number), 1:
 * coins, 2: key item cmd[2]; cmd[3] is 0 to give and 1 to take, cmd[4] how many. Variable cmd[0] gets
 * whether it worked. */
u32 cmd_change_goods(void *ctx, struct ScriptThread *thread, s32 *cmd, u32 *vars)
{
    s32 var;
    s32 op;
    s32 sel;
    s16 value;
    u8 ok;
    u8 *field;

    var = *cmd++;
    op = *cmd++;
    switch (op)
    {
    case 0:
        sel = *cmd++;
        switch (sel >> 7)
        {
        case GOODS_BADGE:
            field = &gParty->badgeCount[sel & 0x7F];
            break;
        case GOODS_PANTS:
            field = &gParty->pantsCount[sel & 0x7F];
            break;
        case GOODS_ITEM:
            field = &gParty->items[sel & 0x7F];
            break;
        case GOODS_BEAN:
            field = &gParty->beans[sel & 0x7F];
            break;
        case GOODS_ACCESSORY:
            field = &gParty->accessoryCount[sel & 0x7F];
            break;
        case GOODS_KEY_ITEM:
            cmd--;
            goto key_item;
        }
        value = (*field == 0xFF) ? 0 : *field;
        switch (*cmd++)
        {
        case 0:
            value += *cmd;
            party_give(sel >> 7, sel & 0x7F, *cmd);
            ok = *field == value;
            break;
        case 1:
            value -= *cmd;
            if (value < 0)
            {
                *field = 0;
                ok = 0;
            }
            else
            {
                *field = value;
                ok = 1;
            }
            break;
        }
        break;
    case 1:
        cmd++;
        switch (*cmd++)
        {
        case 0:
            value = gParty->coins + *cmd;
            if (value > 9999)
            {
                value = 9999;
                ok = 0;
            }
            else
            {
                ok = 1;
            }
            break;
        case 1:
            value = gParty->coins - *cmd;
            if (value < 0)
            {
                value = 0;
                ok = 0;
            }
            else
            {
                ok = 1;
            }
            break;
        }
        gParty->coins = value;
        break;
    case 2:
    key_item:
        field = &gParty->keyItems[(cmd[0] & 0x7F) / 8];
        value = 1 << (cmd[0] % 8);
        switch (cmd[1])
        {
        case 0:
            if ((*field & value) == 0)
            {
                *field |= value;
                ok = 1;
            }
            else
            {
                ok = 0;
            }
            break;
        case 1:
            if (*field & value)
            {
                *field &= ~value;
                ok = 1;
            }
            else
            {
                ok = 0;
            }
            break;
        }
        break;
    }

    if (var >= 0)
    {
        set_var(vars, thread->vars, NULL, NULL, var, ok);
    }
    return 1;
}

/* How many of thing args[1] the party has; 0xFF: its coins. */
u32 cmd_set_var_goods(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    u32 value;
    u32 varIndex = *args++;

    if (*args == 0xFF)
    {
        value = gParty->coins;
    }
    else
    {
        switch ((s32)*args >> 7)
        {
        case GOODS_BADGE:
            value = *(gParty->badgeCount + (*args & 0x7F));
            break;
        case GOODS_PANTS:
            value = *(gParty->pantsCount + (*args & 0x7F));
            break;
        case GOODS_ITEM:
            value = *(gParty->items + (*args & 0x7F));
            break;
        case GOODS_BEAN:
            value = *(gParty->beans + (*args & 0x7F));
            break;
        case GOODS_ACCESSORY:
            value = *(gParty->accessoryCount + (*args & 0x7F));
            break;
        case GOODS_KEY_ITEM:
        {
            s32 item = *args;
            s32 flagByte;

            /* bit (item % 8) of byte (item & 0x7F) / 8 */
            flagByte = *(gParty->keyItems + (item & 0x7F) / 8);
            value = (flagByte >> (item % 8)) & 1;
            break;
        }
        }
        if (value == 0xFF)
        {
            value = 0;
        }
    }
    set_var(vars, thread->vars, NULL, NULL, varIndex, value);
    return 1;
}

/* Arguments of cmd_loop_next: the end of a loop */
struct LoopNextCmd
{
    u32 mode; /* bits 0-2: enum LoopStep, bits 3-4: LOOP_END_* */
    u8 op; /* enum CompareOp */
    u8 filler5[3];
    u32 limit;
    u32 loopPc;
};

enum LoopStep
{
    LOOP_INC_AFTER = 1, /* the counter changes after the comparison */
    LOOP_DEC_AFTER,
    LOOP_INC_BEFORE,
    LOOP_DEC_BEFORE
};

#define LOOP_END_MASK 0x18
#define LOOP_END_IF_TRUE 0x10 /* a jump leaves the loop */
#define LOOP_END_IF_FALSE 0x18 /* going on leaves the loop */

/* The end of a loop: steps its counter and goes back to its start if the comparison with the limit holds. */
u32 cmd_loop_next(void *ctx, struct ScriptThread *thread, struct LoopNextCmd *cmd)
{
    u8 *depth = &thread->loopDepth;
    u32 *counter = &(thread->loopCounters + *depth)[-1];
    u32 step = (u8)((s32)cmd->mode & ~LOOP_END_MASK);
    u32 again;

    if (step == LOOP_INC_BEFORE)
    {
        (*counter)++;
    }
    else if (step == LOOP_DEC_BEFORE)
    {
        (*counter)--;
    }
    again = script_compare(ctx, cmd->op, cmd->limit, *counter);
    if (again != 0)
    {
        thread->pc = cmd->loopPc;
        if ((cmd->mode & LOOP_END_MASK) == LOOP_END_IF_TRUE)
        {
            (*depth)--;
            *counter = 0;
            return 1;
        }
    }
    else if ((cmd->mode & LOOP_END_MASK) == LOOP_END_IF_FALSE)
    {
        (*depth)--;
        *counter = 0;
        return 1;
    }
    if (step == LOOP_INC_AFTER)
    {
        (*counter)++;
    }
    else if (step == LOOP_DEC_AFTER)
    {
        (*counter)--;
    }
    return 1;
}

void thread_set_queued(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread->nextPc = pc;
    thread->nextEnd = end;
    thread->nextFlags = flags;
    thread->nextCaller = caller;
}

void thread_set_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread->pc = pc;
    thread->end = end;
    thread->returnPc = 0;
    thread->flags = flags;
    thread->caller = caller;
}

/* Drops the queued script and lets the caller of the running one go on. The two functions below pass the new
 * script instead of that caller, so it stays paused. */
void thread_clear_queued(void *ctx, struct ScriptThread *thread, struct ScriptThread *caller)
{
    if ((thread->flags & SCRIPT_RESUME_CALLER) != 0)
    {
        caller->flags &= ~SCRIPT_PAUSED;
    }
    thread->nextEnd = 0;
    thread->nextPc = 0;
    thread->nextCaller = 0;
    thread->nextFlags = 0;
}

/* Starts a script in the thread when the one it runs is over. */
void thread_queue_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread_clear_queued(ctx, thread, (struct ScriptThread *)pc);
    thread_set_queued(ctx, thread, pc, end, flags, caller);
}

/* Starts a script in the thread in place of what it does. A script runs from pc to end; end is 0 when its
 * last command ends it. */
void thread_start_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread_clear_queued(ctx, thread, (struct ScriptThread *)pc);
    thread_set_script(ctx, thread, pc, end, flags, caller);
}

/* The thread waits until the animation has played `wait` times (0: it goes on, returns 1); flip mirrors the
 * sprite. */
u8 thread_wait_for_anim(void *ctx, struct ScriptThread *thread, struct Sprite *sprite, u8 wait, u8 flip)
{
    sprite->oam.flip.x ^= flip;
    if (wait != 0)
    {
        thread->waitTimer = wait;
        thread->flags |= SCRIPT_WAIT_ANIM;
        sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    else
    {
        sprite->flags.bits.mode = ANIM_LOOP;
    }
    return wait == 0;
}

/* The heading (0-7, clockwise from up) from one point to another. */
u8 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y)
{
    s32 neg_x;
    s32 neg_y;
    s32 t;

    from_x = to_x - from_x;
    from_y = to_y - from_y;
    neg_x = 0;
    neg_y = 0;
    if (from_x < 0)
    {
        neg_x = 1;
        from_x = -from_x;
    }
    if (from_y < 0)
    {
        neg_y = 1;
        from_y = -from_y;
    }
    while (((from_x | from_y) & 0xFFFF8000) != 0)
    {
        from_x >>= 1;
        from_y >>= 1;
    }
    if (neg_x)
        from_x = -from_x;
    if (neg_y)
        from_y = -from_y;
    t = atan2_angle(from_x, from_y) + 0x50;
    return t / 0x20 & 7;
}

/* The offset for a direction (args[0]: 0-7 clockwise from up, 8 higher, 9 lower) and a distance (args[1], in
 * cells if args[2] is set). */
void script_direction_offset(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ)
{
    u32 direction;

    *outZ = 0;
    *outY = 0;
    *outX = 0;
    direction = *args++;
    switch (direction)
    {
    case 0:
        *outY = -*args;
        break;
    case 1:
        *outX = *args;
        *outY = -*args;
        break;
    case 2:
        *outX = *args;
        break;
    case 3:
        *outX = *args;
        *outY = *args;
        break;
    case 4:
        *outY = *args;
        break;
    case 5:
        *outX = -*args;
        *outY = *args;
        break;
    case 6:
        *outX = -*args;
        break;
    case 7:
        *outX = -*args;
        *outY = -*args;
        break;
    case 8:
        *outZ = *args;
        break;
    case 9:
        *outZ = -*args;
        break;
    }
    if (args[1] != 0)
    {
        *outX = *outX << 4;
        *outY = *outY << 4;
        *outZ = *outZ << 4;
    }
}

/* SCRIPT_WAIT_TIMER */
void thread_count_wait(void *ctx, struct ScriptThread *thread)
{
    if (--thread->waitTimer == 0)
        thread->flags &= ~SCRIPT_WAIT_TIMER;
}

/* Whether the comparison (enum CompareOp) holds. */
u8 script_compare(void *ctx, u32 op, u32 a, u32 b)
{
    switch ((u8)op)
    {
    case CMP_EQ:
        return a == b;
    case CMP_NE:
        return a != b;
    case CMP_LT:
        return (s32)a < (s32)b;
    case CMP_GT:
        return (s32)a > (s32)b;
    case CMP_LE:
        return (s32)a <= (s32)b;
    case CMP_GE:
        return (s32)a >= (s32)b;
    case CMP_OR:
        return (a | b) != 0;
    case CMP_AND:
        return (a & b) != 0;
    case CMP_XOR:
        return (a ^ b) != 0;
    case CMP_LOGICAL_NOT:
        return a == 0;
    case CMP_BITWISE_NOT:
        return ~a != 0;
    }
    return 0;
}

u32 cmd_set_var_language(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    u32 lang;

    if (cmd->arg == 0)
    {
        lang = gSys.lang;
    }
    set_var(vars, thread->vars, NULL, NULL, cmd->var, lang);
    return 1;
}

/* rec[0] = 0: starts the rumble of the Game Boy Player. */
u32 cmd_rumble(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
    {
        rumble_start(rec[0], rec[1], rec[2]);
    }
    return 1;
}

/* 0 restarts the game, 1-3 start, stop and brake the rumble. */
u32 cmd_system(void *ctx, void *unused, u32 *mode_ptr)
{
    s32 mode = *mode_ptr;

    switch (mode)
    {
    case 0:
        restart_game();
        break;
    case 1:
        rumble_start_endless();
        break;
    case 2:
        rumble_stop();
        break;
    case 3:
        rumble_brake();
        break;
    }
    return 1;
}

/* Jumps if the comparison with the value of cmd_switch holds. */
u32 cmd_case(void *ctx, struct ScriptThread *thread, struct CaseCmd *cmd)
{
    if (script_compare(ctx, cmd->op, cmd->value, thread->switchValue))
    {
        thread->pc = cmd->pc;
    }
    return 1;
}

u32 cmd_loop_leave(void *ctx, struct ScriptThread *thread)
{
    u8 *depth = &thread->loopDepth;

    (*depth)--;
    *(thread->loopCounters + *depth) = 0;
    return 1;
}

u32 cmd_switch(void *ctx, struct ScriptThread *thread, u32 *value)
{
    thread->switchValue = *value;
    return 1;
}

/* Starts a loop with its counter at *src. */
u32 cmd_loop_start(void *ctx, struct ScriptThread *thread, u32 *src)
{
    *(thread->loopCounters + thread->loopDepth) = *src;
    thread->loopDepth++;
    return 1;
}

/* Jumps to one of table[0] places at random (0: goes on). */
u32 cmd_branch_random(void *ctx, struct ScriptThread *thread, u32 *table)
{
    u32 target = table[rand_below(table[0], mt19937_next()) + 1];

    if (target != 0)
        thread->pc = target;
    return 1;
}

/* A random number below cmd->arg. */
u32 cmd_set_var_random(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    s32 range = cmd->arg;

    set_var(vars, thread->vars, NULL, NULL, cmd->var, rand_below(range, mt19937_next()));
    return 1;
}

/* Which keys make a sound. */
u32 cmd_set_key_sounds(void *ctx, void *unused, u16 *rec)
{
    key_sound_set_mask(*rec);
    return 1;
}

/* Jumps to rec->value if none of the keys in rec->mask are in `held` (kind 0) or all others are (1); bit 0 of rec->flag
 * turns that round. */
static inline void branch_if_keys(struct ScriptThread *thread, struct BranchIfKeysCmd *cmd, u32 held)
{
    u32 mask = cmd->keys;
    u32 want = mask;

    switch (cmd->kind + CMP_LOGICAL_NOT)
    {
    case CMP_LOGICAL_NOT:
        mask = 0;
        break;
    case CMP_BITWISE_NOT:
        mask = ~mask;
        want = mask;
        break;
    }
    if (cmd->flags & 1)
    {
        if ((want & held) != mask)
            thread->pc = cmd->pc;
    }
    else if ((want & held) == mask)
        thread->pc = cmd->pc;
}

/* The keys that are pressed or repeat. */
u32 cmd_branch_if_keys_fired(void *ctx, struct ScriptThread *thread, struct BranchIfKeysCmd *cmd)
{
    branch_if_keys(thread, cmd, gSys.keys[0].fired);
    return 1;
}

u32 cmd_branch_if_keys(void *ctx, struct ScriptThread *thread, struct BranchIfKeysCmd *cmd)
{
    u32 held = gSys.keys[0].held;

    if ((s32)cmd->flags >> 1 == 0)
        held = gSys.keys[0].pressed;
    branch_if_keys(thread, cmd, held);
    return 1;
}

u32 cmd_set_var_keys_fired(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    set_var(vars, thread->vars, NULL, NULL, cmd->var, gSys.keys[0].fired);
    return 1;
}

u32 cmd_set_var_keys(void *ctx, struct ScriptThread *thread, struct SetVarKeysCmd *cmd, u32 *vars)
{
    u16 keys = cmd->which;

    if (keys == 0)
    {
        keys = gSys.keys[0].pressed;
    }
    else if (keys == 1)
    {
        keys = gSys.keys[0].held;
    }
    else
    {
        keys = 0;
    }
    set_var(vars, thread->vars, NULL, NULL, cmd->var, keys);
    return 1;
}

/* Only the keys in *src work. */
u32 cmd_menu_allow_keys(void *ctx, void *unused, u32 *src)
{
    gSys.keyMask = ~*src & 0x3FF;
    poll_keys();
    return 1;
}

/* Turns the d-pad by quarter turns. */
u32 cmd_turn_dpad(void *ctx, void *unused, u8 *mode)
{
    gSys.dpadTurns = *mode;
    return 1;
}

/* The game presses the keys src[1]: for a frame (src[0] = 0), from now on (1), or lets go of them (2). */
u32 cmd_press_keys(void *ctx, void *unused, u32 *src)
{
    s32 op = *src++;

    switch (op)
    {
    case 0:
        gSys.keysOnce |= *src;
        break;
    case 1:
        gSys.keysForced |= *src;
        break;
    case 2:
        gSys.keysForced &= ~*src;
        break;
    }
    return 1;
}

u32 cmd_branch_if(void *ctx, struct ScriptThread *thread, struct BranchIfCmd *cmd)
{
    u8 matched = script_compare(ctx, cmd->op, cmd->a, cmd->b);

    if (matched == cmd->expect)
    {
        thread->pc = cmd->pc;
    }
    return 1;
}

u32 cmd_set_var(void *ctx, struct ScriptThread *thread, struct SetVarCmd *cmd, u32 *vars, u32 *localFlags,
                u32 *threadFlags)
{
    switch (cmd->op)
    {
    case BINOP_NONE:
        break;
    case BINOP_ADD:
        cmd->value = cmd->value + cmd->operand;
        break;
    case BINOP_SUB:
        cmd->value = cmd->value - cmd->operand;
        break;
    case BINOP_MUL:
        cmd->value = cmd->value * cmd->operand;
        break;
    case BINOP_DIV:
        cmd->value = (s32)cmd->value / (s32)cmd->operand;
        break;
    case BINOP_MOD:
        cmd->value = (s32)cmd->value % (s32)cmd->operand;
        break;
    case BINOP_SHL:
        cmd->value = cmd->value << cmd->operand;
        break;
    case BINOP_SHR:
        cmd->value = (s32)cmd->value >> cmd->operand;
        break;
    case BINOP_AND:
        cmd->value = cmd->value & cmd->operand;
        break;
    case BINOP_OR:
        cmd->value = cmd->value | cmd->operand;
        break;
    case BINOP_XOR:
        cmd->value = cmd->value ^ cmd->operand;
        break;
    case BINOP_LOGICAL_NOT:
        cmd->value = cmd->value == 0;
        break;
    case BINOP_BITWISE_NOT:
        cmd->value = ~cmd->value;
        break;
    }
    set_var(vars, thread->vars, localFlags, threadFlags, cmd->var, cmd->value);
    return 1;
}

/* args[2]: 0 HP, 1 maximum HP, 2 BP, 3 maximum BP of bro args[1]. */
u32 cmd_set_var_bro_stat(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    u32 varIndex = *args++;
    struct BroStats *partyMember = &gParty->bros[*args++];
    u32 value;

    switch ((s32)*args)
    {
    case 0:
        value = partyMember->hp;
        break;
    case 1:
        value = partyMember->maxHp;
        break;
    case 2:
        value = partyMember->bp;
        break;
    case 3:
        value = partyMember->maxBp;
        break;
    }
    set_var(vars, thread->vars, NULL, NULL, varIndex, value);
    return 1;
}

/* args[1]: 0 minutes, 1 seconds, 2 hundredths, 3 frames of the on-screen timer. */
u32 cmd_set_var_timer(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    s32 field = args[1];
    switch (field)
    {
    case 0:
        set_var(vars, thread->vars, NULL, NULL, *args, gScreenTimer->minutes);
        break;
    case 1:
        set_var(vars, thread->vars, NULL, NULL, *args, gScreenTimer->seconds);
        break;
    case 2:
        set_var(vars, thread->vars, NULL, NULL, *args, gScreenTimer->hundredths);
        break;
    case 3:
        set_var(vars, thread->vars, NULL, NULL, *args, gScreenTimer->frames);
        break;
    }
    return 1;
}

u32 cmd_set_timer_pos(void *ctx, void *unused, u32 *args)
{
    gScreenTimer->x = *args++;
    gScreenTimer->y = *args;
    return 1;
}

/* The timer counts up (0) or down. */
u32 cmd_set_timer_direction(void *ctx, void *unused, u32 *args)
{
    if (*args == 0)
        gScreenTimer->dir = 1;
    else
        gScreenTimer->dir = -1;
    return 1;
}

/* Minutes, seconds and frames. */
u32 cmd_set_timer_time(void *ctx, void *unused, u32 *args)
{
    s8 *bytes = (s8 *)args;

    screen_timer_set_time(gScreenTimer, bytes[0], bytes[4], bytes[8]);
    return 1;
}

u32 cmd_none(void)
{
    return 1;
}

/* Waits while an emote is shown over object *id (0x3F: any). */
u32 cmd_wait_emote(void *ctx, struct Emotes *table, struct ScriptThread *thread, u32 *id)
{
    struct Emote *entry;
    s16 slot;

    for (slot = 0, entry = table->entries; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && (entry->object == *id || *id == 0x3F))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }
    return 1;
}

u32 cmd_none_2(void)
{
    return 1;
}

u32 cmd_hide_emote(void *ctx, struct Emotes *table, void *unused, u32 *id)
{
    struct Emote *entry;
    s16 slot;

    for (slot = 0, entry = table->entries; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && entry->object == *id)
        {
            emote_hide(table, slot);
            break;
        }
    }
    return 1;
}

/* What the player chose in the text box. */
u32 cmd_set_var_choice(void *ctx, struct ScriptThread *thread, s16 *varIndex, u32 *vars)
{
    set_var(vars, thread->vars, NULL, NULL, *varIndex, gTextCursor->choice);
    return 1;
}

u32 cmd_branch_if_choice(void *ctx, struct ScriptThread *thread, u32 *args)
{
    if (gTextCursor->choice == args[0])
    {
        thread->pc = args[1];
    }
    return 1;
}

/* Jumps to args[1] if text box args[0] is open. */
u32 cmd_branch_if_text_open(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args)
{
    if (((text->state->openBoxes >> *args++) & 1) != 0)
    {
        thread->pc = *args;
    }
    return 1;
}

u32 cmd_set_sound_volume(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
    {
        sound_set_volume(rec[1], rec[0]);
    }
    return 1;
}

/* args[0]: 0 plays sound args[1], 1 stops it (0: all), 2 waits for its end. */
u32 cmd_sound(void *ctx, struct ScriptThread *thread, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        play_sound(*args, -1);
        break;
    case 1:
        if (*args != 0)
        {
            sound_stop_song(*args);
        }
        else
        {
            sound_stop_all();
        }
        break;
    case 2:
        if (sound_is_playing(*args) != 0)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    }
    return 1;
}

/* args[0]: 0 plays song args[2] on player args[1], 1 lets it go on, 2 changes its volume and 3 its speed.
 * args[3] is the volume (2: the last one) or speed, args[2] with 1-3 the frames that takes. */
u32 cmd_music_with_volume(void *ctx, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        if (args[2] == 2)
        {
            args[2] = -1;
        }
        music_play(args[0], args[1], args[2]);
        break;
    case 1:
        if (args[2] == 2)
        {
            args[2] = -1;
        }
        music_resume(args[0], args[2], args[1]);
        break;
    case 2:
        music_set_volume(args[0], args[2], args[1]);
        break;
    case 3:
        music_set_tick_length(args[0], args[2], args[1]);
        break;
    }
    return 1;
}

/* args[0]: 0 plays song args[2] on player args[1], 1 the same at full volume, 2 and 3 fade it in and out in
 * args[2] frames, 4 stops player args[2] (args[1] = 0, 1) or waits for its end (2). */
u32 cmd_music(void *ctx, struct ScriptThread *thread, u32 *args)
{
    u32 op = *args++;

    switch (op)
    {
    case 0:
        music_play(args[0], args[1], -1);
        break;
    case 1:
        music_play(args[0], args[1], 0xFF);
        break;
    case 2:
        music_set_volume(args[0], 0xFF, args[1]);
        break;
    case 3:
        music_set_volume(args[0], 0, args[1]);
        break;
    case 4:
    {
        s32 subOp = *args++;

        switch (subOp)
        {
        case 0:
        case 1:
            music_stop(*args);
            break;
        case 2:
            if ((u8)music_is_playing(*args) != 0)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            break;
        }
        break;
    }
    }
    return 1;
}

/* The choice the B button takes. */
u32 cmd_set_cancel_choice(void *ctx, void *unused, u32 *arg)
{
    gTextCursor->cancelChoice = *arg;
    return 1;
}

/* args[0]: 0: the text of box args[1] goes on, 1: waits until it pauses. */
u32 cmd_text_pause(void *unused, struct TextLayer *text, struct ScriptThread *thread, u32 *args)
{
    u32 sel = *args++;

    switch (sel)
    {
    case 0:
        text_box_unpause(text, *args);
        break;
    case 1:
        if (!text->state->boxes[*args].paused)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    }
    return 1;
}

/* Closes text box *slotArg, or all of them when it is above 4. */
u32 cmd_close_text(void *ctx, struct TextLayer *text, void *unused, u32 *slotArg)
{
    if ((s32)*slotArg <= 4)
    {
        text_box_close(text, *slotArg);
        text_layer_copy_maps(text, (0x1000000 << *slotArg) >> 24);
    }
    else
    {
        text_layer_close_boxes(text);
        text_layer_copy_maps(text, text->state->mappedBoxes);
    }
    gTextCursor->count = 0;
    return 1;
}

/* Waits until the text of box *args is over. */
u32 cmd_wait_text(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args)
{
    if (((text->state->busyBoxes >> *args) & 1) != 0)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Opens a text box at a place, with a height from the table. */
u32 cmd_text_box_at(void *ctx, struct TextLayer *text, void *unused, struct TextBoxCmd *cmd)
{
    s32 size = cmd->size;
    u32 style = cmd->style;
    u8 width = size >> 8;
    u8 height = gTextBoxHeights[size & 0xFF];
    u16 flags;

    flags = ((style << 2) & 0x800) | (((style - 0x80) << 1) & 0x300) | ((style << 1) & 0xC0) | (style & 0x1F);
    text_box_open(text, cmd->slot, cmd->x, cmd->y, width, height, cmd->a6, flags, cmd->sound, cmd->langTable);
    return 1;
}

/* The same with its own height and the flags as text_box_open takes them. */
u32 cmd_text_box_raw(void *ctx, struct TextLayer *text, void *unused, struct TextBoxCmd *cmd)
{
    text_box_open(text, cmd->slot, cmd->x, cmd->y, (u8)(cmd->size >> 8), (u8)cmd->size, cmd->a6,
                  (u16)cmd->style, cmd->sound, cmd->langTable);
    return 1;
}

/* Waits *count frames. */
u32 cmd_wait(void *ctx, struct ScriptThread *thread, u32 *count)
{
    u32 result;

    thread->waitTimer = *count;
    if (thread->waitTimer != 0)
    {
        thread->flags |= SCRIPT_WAIT_TIMER;
        result = 0;
    }
    else
    {
        result = 1;
    }
    return result;
}

/* Jumps to record[1]; with record[0] = 1 cmd_return comes back from there. */
u32 cmd_branch_or_call(void *ctx, struct ScriptThread *thread, u32 *record)
{
    if (record[0] == 1)
    {
        thread->returnPc = thread->pc;
    }
    thread->pc = record[1];
    return 1;
}

/* Goes back to where the script was called from, or ends it. */
u32 cmd_return(void *ctx, struct ScriptThread *thread)
{
    register u32 saved asm("r2") = thread->returnPc;

    if (saved == 0)
    {
        thread->end = thread->pc;
    }
    else
    {
        thread->pc = saved;
        thread->returnPc = 0;
    }
    return 1;
}

u32 cmd_end(void *ctx, struct ScriptThread *thread)
{
    thread->end = thread->pc;
    thread->returnPc = 0;
    return 1;
}

/* One frame of the room's objects: first the script of each, then what moves it: its script, its behaviour
 * or the camera the script waits for. */
void field_script_update_objects(struct ScriptTask *script)
{
    struct Room *room;
    s16 count;
    s16 i;
    struct FieldObj *obj;
    struct FieldObj *moved;
    struct FieldObj *scripted;
    struct ScriptThread *thread;
    u32 cmdArgs[13];
    struct FieldObj **entry;
    struct FieldObj *actor;

    room = SCRIPT_ROOM(script);
    count = room->entryCount;
    for (i = 0, entry = room->entries; i < count; i++, entry++)
    {
        obj = *entry;
        if (obj->disabled)
            continue;
        thread = &obj->ai.thread;
        if (thread->flags & (SCRIPT_WAIT_SCROLL | SCRIPT_SUSPENDED | SCRIPT_WAIT_ANIM | SCRIPT_WAIT_TIMER |
                             SCRIPT_PAUSED | SCRIPT_WAIT_MOVE))
            continue;
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, FIELD_VAR_OBJECT, i);
        scripted = *entry;
        if (SCRIPT_THREAD_IDLE(thread))
            continue;
        while (field_script_next_command(script, scripted, thread) == 0)
        {
            script_fetch_command(thread, cmdArgs, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
            if (field_script_run_command(script, scripted, thread, cmdArgs) == 0)
                break;
        }
    }

    for (i = SCRIPT_ROOM(script)->entryCount, entry = SCRIPT_ROOM(script)->entries; i > 0; i--, entry++)
    {
        moved = *entry;
        thread = &moved->ai.thread;
        obj_step_tweens(moved);
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_WAIT_MOTION)) &&
            !(thread->flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)))
        {
            if (!(*entry)->disabled)
                obj_step_move(*entry, SCRIPT_ROOM(script)->entries);
        }
        else if ((thread->flags & (FIELD_SCRIPT_BEHAVE | SCRIPT_SUSPENDED | SCRIPT_PAUSED)) ==
                 FIELD_SCRIPT_BEHAVE)
        {
            actor = *entry;
            if (actor->active &&
                (!actor->disabled || (actor->type == FIELD_OBJ_ENEMY && actor->u.enemy.body != NULL &&
                                      actor->u.enemy.body->active)) &&
                (actor->type != FIELD_OBJ_ENEMY ||
                 (actor->u.enemy.behaves && actor->u.enemy.afterBattle == 0)))
            {
                actor->ai.state(SCRIPT_ROOM(script), actor);
            }
        }
        else if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            if (!(*entry)->disabled)
                room_step_scroll(SCRIPT_ROOM(script));
        }
    }
}

/* SCRIPT_WAIT_ANIM: once the animation has played waitTimer times the object stands again
 * (FIELD_SCRIPT_THEN_IDLE) or goes back to the one it had. */
void field_script_count_anim(void *ctx, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj->sprite->flags.bits.mode != ANIM_HOLD_LAST)
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    if (obj->sprite->flags.bits.animDone)
    {
        if (--thread->waitTimer == 0)
        {
            if (thread->flags & FIELD_SCRIPT_THEN_IDLE)
            {
                obj->state = 0;
                thread->flags &= ~(FIELD_SCRIPT_THEN_IDLE | SCRIPT_WAIT_ANIM);
                return;
            }
            obj_undo_override_1(obj);
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }
        obj->sprite->flags.bits.mode = ANIM_LOOP;
    }
}

/* Starts a script on a thread that is free. mode: 0 the room's, 1 the side thread, 2 the first event thread
 * or, when that is busy, 3 the second, 4 that of obj, any other: the first of all these that is free. */
void field_script_start_on_free(struct ScriptTask *script, struct FieldObj *obj, u8 mode, u32 pc)
{
    struct ScriptThread *thread;

    switch (mode)
    {
    case 4:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
            thread_start_script(script->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 2:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (SCRIPT_THREAD_IDLE(thread))
        {
            struct Room *room;

            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
            FIELD_EVENT_STARTED(script, room)
            break;
        }
        /* fall through */
    case 3:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (SCRIPT_THREAD_IDLE(thread) && gFieldScript->eventsOverlap)
            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 0:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        if (SCRIPT_THREAD_IDLE(thread))
            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 1:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        if (SCRIPT_THREAD_IDLE(thread))
            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    default:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
        {
            thread_start_script(script->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
            break;
        }
        {
            thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                struct Room *room;

                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                FIELD_EVENT_STARTED(script, room)
                break;
            }
            thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
            if (SCRIPT_THREAD_IDLE(thread) && gFieldScript->eventsOverlap)
            {
                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                break;
            }
        }
        {
            thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                break;
            }
            thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
            if (SCRIPT_THREAD_IDLE(thread))
                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        }
        break;
    }
}

/* Returns 0 when the thread has a command to run. At the end of its script the caller and the object that
 * waited for it go on and the queued script starts; without one the bros and keys are free again. obj is
 * NULL for the threads of the room. */
u8 field_script_next_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread)
{
    u8 cur;

    if (thread->pc != thread->end)
        return 0;
    if (thread->flags & SCRIPT_RESUME_CALLER)
    {
        struct ScriptThread *caller;
        u8 id = thread->caller;

        if (id < FIELD_THREAD_OBJECT)
            caller = &gFieldScript->threads[id];
        else
            caller = &(*(SCRIPT_ROOM(script)->entries + (id - FIELD_THREAD_OBJECT)))->ai.thread;
        caller->flags &= ~SCRIPT_PAUSED;
        thread->flags &= ~SCRIPT_RESUME_CALLER;
    }
    if (obj == NULL)
    {
        struct FieldScriptState *es = gFieldScript;
        u16 n = es->curThread - 1;
        u32 *mask = &es->heldMask;
        u32 bit = 1 << n;

        if (*mask & bit)
        {
            struct FieldObj *held;

            *mask &= ~bit;
            held = script_object(script, es->heldObj[n]);
            held->ai.thread.flags &= ~SCRIPT_SUSPENDED;
            held->prev.heading = es->heldHeading[n];
            held->heading = es->heldHeading[n];
            if (held->turnsToBro || held->state == 3 || held->state == 4)
                held->dir = gFieldScript->heldHeading[n] >> 5;
        }
    }
    if (thread->flags & ~(FIELD_SCRIPT_BEHAVE | SCRIPT_WAIT_MOVE | SCRIPT_RUNNING))
        return 1;
    if (thread->nextPc != 0)
    {
        thread->pc = thread->nextPc;
        thread->end = thread->nextEnd;
        thread->flags = thread->nextFlags;
        thread->caller = thread->nextCaller;
        thread->nextEnd = 0;
        thread->nextPc = 0;
        thread->nextFlags = 0;
        thread->nextCaller = 0;
        return 0;
    }
    thread->flags &= ~SCRIPT_RUNNING;
    if (obj != NULL)
        return 1;
    cur = gFieldScript->curThread;
    if (cur == FIELD_THREAD_EVENT_1)
    {
        struct Room *room = SCRIPT_ROOM(script);

        {
            struct FieldObj *bro = room_entry(room, 0);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (cur & ~gFieldScript->brosMarked);
        }

        {
            struct FieldObj *bro = room_entry(room, 1);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (~gFieldScript->brosMarked >> 1 & cur);
        }
    }
    if (!gFieldScript->keysSet)
    {
        if (gFieldScript->curThread == FIELD_THREAD_EVENT_1)
            room_block_keys(SCRIPT_ROOM(script), 0);
    }
    else if (!gFieldScript->keysForAll && gFieldScript->keysThread == gFieldScript->curThread)
    {
        room_block_keys(SCRIPT_ROOM(script), gFieldScript->keys[0]);
        gFieldScript->keysSet = gFieldScript->keysForAll = gFieldScript->keys[0] != 0;
        gFieldScript->keysThread = 0;
    }
    return 1;
}

/* Runs the command the thread has read. Returns 0 when the thread waits. obj is the object whose script it
 * is. */
s8 field_script_run_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                            u32 *args)
{
    u8 noOffset = 0;

    switch (thread->command)
    {
    case CMD_END:
        return cmd_end(script->ctx, thread);
    case CMD_RETURN:
        return cmd_return(script->ctx, thread);
    case CMD_BRANCH_OR_CALL:
        return cmd_branch_or_call(script->ctx, thread, args);
    case CMD_WAIT:
        return cmd_wait(script->ctx, thread, args);
    case CMD_START_SCRIPT:
        return cmd_start_object_script(script, obj, thread, args, gFieldScript->curThread);
    case CMD_PAUSE_SCRIPT:
        return cmd_pause_object_script(script, thread, args);
    case CMD_WAIT_SCRIPT:
        return cmd_wait_object_script(script, obj, thread, args, gFieldScript->curThread,
                                      SCRIPT_ROOM(script)->entryCount);
    case CMD_STOP_SCRIPT:
        return cmd_stop_object_script(script, thread, args);
    case CMD_ALLOW_SECOND_EVENT:
        return cmd_allow_second_event(script, thread, args);
    case CMD_START_THREAD:
        return cmd_start_thread(script, thread, args);
    case CMD_STOP_THREAD:
        return cmd_stop_thread(script, thread, args);
    case CMD_BRANCH_IF_THREAD_RUNS:
        return cmd_branch_if_thread_runs(script, thread, args);
    case CMD_SET_VAR_THREAD_RUNS:
        return cmd_set_var_thread_runs(script, thread, args, gFieldScript->vars);
    case CMD_MOVE_IN_DIRECTION:
        return cmd_move_in_direction(script, obj, thread, args);
    case CMD_MOVE_TO:
        return cmd_move_to_entry(script, obj, thread, args);
    case CMD_PLACE_AT:
        return cmd_place_at_entry(script, obj, thread, args);
    case CMD_PLAY_ANIM:
        return cmd_play_anim(script, obj, thread, args);
    case CMD_SHOW_ANIM:
        return cmd_show_anim(script, obj, thread, args);
    case CMD_OTHER_PLAY_ANIM:
        return cmd_entry_play_anim(script, thread, args);
    case CMD_OTHER_SHOW_ANIM:
        return cmd_entry_show_anim(script, thread, args);
    case CMD_OTHER_SHOW_FRAME:
        return cmd_entry_show_frame(script, thread, args);
    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(script->ctx, gFieldText, thread, (struct TextBoxCmd *)args);
    case CMD_SPEECH_BOX:
        return cmd_show_speech_box(script, thread, args);
    case CMD_TEXT_BOX:
        return cmd_text_box(script->ctx, gFieldText, thread, args);
    case CMD_WAIT_TEXT:
        return cmd_wait_text(script->ctx, gFieldText, thread, args);
    case CMD_CLOSE_TEXT:
        return cmd_close_text(script->ctx, gFieldText, thread, args);
    case CMD_TEXT_PAUSE:
        return cmd_text_pause(script->ctx, gFieldText, thread, args);
    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(script->ctx, gFieldText, args);
    case CMD_SCROLL_TEXT:
        text_layer_scroll_start(gFieldText, args[0], args[1], args[2], args[3]);
        break;
    case CMD_MUSIC:
        return cmd_music(script->ctx, thread, args);
    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(script->ctx, thread, args);
    case CMD_SOUND:
        return cmd_sound(script->ctx, thread, args);
    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(script->ctx, thread, args);
    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(script->ctx, gFieldText, thread, args);
    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(script->ctx, thread, args);
    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(script->ctx, thread, (s16 *)args, gFieldScript->vars);
    case CMD_HIDE_EMOTE:
        return cmd_hide_emote(script->ctx, gFieldEmotes, thread, args);
    case CMD_SHOW_EMOTE:
        return cmd_show_emote(script, thread, args);
    case CMD_WAIT_EMOTE:
        return cmd_wait_emote(script->ctx, gFieldEmotes, thread, args);
    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(script->ctx, thread, args);
    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(script->ctx, thread, args);
    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(script->ctx, thread, args);
    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(script->ctx, thread, args);
    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(script->ctx, thread, args, gFieldScript->vars);
    case CMD_FADE:
        return cmd_fade_screen(script, thread, args);
    case CMD_FADE_PALETTES:
        return cmd_fade_palettes(script, thread, args);
    case CMD_FADE_PALETTES_TO_COLOUR:
        return cmd_fade_palettes_to_colour(script, thread, args);
    case CMD_WAIT_FADE:
        return cmd_wait_fade(script, thread);
    case CMD_CONTROL_FADE:
        return cmd_control_fade(script, thread, args);
    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(script->ctx, thread, args);
    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(script->ctx, thread, args);
    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(script->ctx, thread, args, gFieldScript->vars);
    case CMD_CHANGE_GOODS:
        return cmd_change_goods(script->ctx, thread, args, gFieldScript->vars);
    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(script->ctx, thread, args, gFieldScript->vars);
    case CMD_SET_VAR:
        return cmd_set_var(script->ctx, thread, (struct SetVarCmd *)args, gFieldScript->vars,
                           gGameVars->roomFlags, NULL);
    case CMD_PRESS_KEYS:
        return cmd_press_keys(script->ctx, thread, args);
    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(script->ctx, thread, (struct SetVarKeysCmd *)args, gFieldScript->vars);
    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(script->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);
    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(script->ctx, thread, (struct BranchIfKeysCmd *)args);
    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(script->ctx, thread, (struct BranchIfKeysCmd *)args);
    case CMD_TURN_DPAD:
        return cmd_turn_dpad(script->ctx, thread, (u8 *)args);
    case CMD_SET_KEY_SOUNDS:
        return cmd_set_key_sounds(script->ctx, thread, (u16 *)args);
    case CMD_BRANCH_IF:
        return cmd_branch_if(script->ctx, thread, (struct BranchIfCmd *)args);
    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(script->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);
    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(script->ctx, thread, args);
    case CMD_LOOP_START:
        return cmd_loop_start(script->ctx, thread, args);
    case CMD_SWITCH:
        return cmd_switch(script->ctx, thread, args);
    case CMD_LOOP_LEAVE:
        return cmd_loop_leave(script->ctx, thread);
    case CMD_LOOP_NEXT:
        return cmd_loop_next(script->ctx, thread, (struct LoopNextCmd *)args);
    case CMD_CASE:
        return cmd_case(script->ctx, thread, (struct CaseCmd *)args);
    case CMD_SYSTEM:
        return cmd_system(script->ctx, thread, args);
    case CMD_RUMBLE:
        return cmd_rumble(script->ctx, thread, args);
    case CMD_SET_VAR_LANGUAGE:
        return cmd_set_var_language(script->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);
    case CMD_BRANCH_IF_LAST_SCRIPT:
        return cmd_branch_if_last_script(script, thread, args);
    case CMD_BRANCH:
        return cmd_branch(script, thread, args);
    case FIELD_CMD_SET_OBJECT_FLAG:
        return cmd_set_object_flag(script, obj, thread, args);
    case FIELD_CMD_SET_OBJECT_VALUE:
        return cmd_set_object_value(script, obj, thread, args);
    case FIELD_CMD_ENTRY_SET_FLAG:
        return cmd_entry_set_flag(script, thread, args);
    case FIELD_CMD_ENTRY_SET_VALUE:
        return cmd_entry_set_value(script, thread, args);
    case FIELD_CMD_SET_MOVE_STOPS:
        return cmd_set_move_stops(script, obj, thread, args);
    case FIELD_CMD_SET_PALETTE_SLOT:
        return cmd_set_palette_slot(script, obj, thread, args);
    case FIELD_CMD_FLIP_OBJECT:
        return cmd_flip_object(script, obj, thread, args);
    case FIELD_CMD_SET_BOX_SIZE:
        obj_set_box_size(obj, args[0], args[1], args[3], args[2]);
        break;
    case FIELD_CMD_USE_UP_BLOCK:
        return cmd_use_up_block(script, obj, thread, args);
    case FIELD_CMD_SHOW_POPUP:
    {
        struct Room *room = SCRIPT_ROOM(script);

        room_show_popup_above(room, room->entries[args[0]], args[1], (u8)(args[2] != 0), args[3], noOffset);
        break;
    }
    case FIELD_CMD_SET_PRIORITY:
        obj_set_priority(obj, args[0], args[1]);
        break;
    case FIELD_CMD_SET_AUTO_PRIORITY:
        obj_set_auto_priority(obj);
        break;
    case FIELD_CMD_REPLACE_PALETTE:
        room_replace_palette((s32)SCRIPT_ROOM(script), 0, args[0], args[1]);
        break;
    case FIELD_CMD_RESTORE_SPRITE:
        obj_undo_override_0(obj);
        break;
    case FIELD_CMD_SET_STATE:
        obj_set_state(obj, args[0]);
        break;
    case FIELD_CMD_SET_LEADER:
        return cmd_set_leader(script, thread, args);
    case FIELD_CMD_SET_CAMERA_TARGET:
        return cmd_set_camera_target(script, thread, args);
    case FIELD_CMD_PLAY_SPRITE_ANIM:
        return cmd_play_sprite_anim(script, obj, thread, args);
    case FIELD_CMD_SHOW_SPRITE_ANIM:
        return cmd_show_sprite_anim(script, obj, thread, args);
    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM:
        return cmd_entry_play_sprite_anim(script, thread, (struct EntryChangeSpriteCmd *)args);
    case FIELD_CMD_ENTRY_SHOW_SPRITE_ANIM:
        return cmd_entry_show_sprite_anim(script, thread, args);
    case FIELD_CMD_ENTRY_RESTORE_SPRITE:
        return cmd_entry_restore_sprite(script, thread, args);
    case FIELD_CMD_ENTRY_SET_STATE:
        return cmd_entry_set_state(script, thread, args);
    case FIELD_CMD_PLAY_ANIM_THEN_IDLE:
        return cmd_play_anim_then_idle(script, obj, thread, args);
    case FIELD_CMD_ENTRY_PLAY_ANIM_THEN_IDLE:
        return cmd_entry_play_anim_then_idle(script, thread, args);
    case FIELD_CMD_PLAY_SPRITE_ANIM_THEN_IDLE:
        return cmd_play_sprite_anim_then_idle(script, obj, thread, (struct ObjPlaySpriteCmd *)args);
    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM_THEN_IDLE:
        return cmd_entry_play_sprite_anim_then_idle(script, thread, (struct EntryPlaySpriteCmd *)args);
    case FIELD_CMD_SET_PARTY_SPRITE:
        return cmd_set_party_sprite(script, thread, args);
    case FIELD_CMD_LOAD_SPRITE:
        return cmd_load_sprite(script, obj, thread, (u16 *)args);
    case FIELD_CMD_CONTROL_SPRITE:
        return cmd_control_sprite(script, obj, thread, args);
    case FIELD_CMD_ENTRY_LOAD_SPRITE:
        return cmd_entry_load_sprite(script, thread, args);
    case FIELD_CMD_ENTRY_CONTROL_SPRITE:
        return cmd_entry_control_sprite(script, thread, args);
    case FIELD_CMD_ALLOW_KEYS:
        return cmd_allow_keys(script, obj, thread, args);
    case FIELD_CMD_BRANCH_IF_ENTRY:
        return cmd_branch_if_entry(script, thread, args);
    case FIELD_CMD_MOVE_OBJECT:
        return cmd_move_object(script, obj, thread, args);
    case FIELD_CMD_SWING_TO_POINT:
        return cmd_swing_to_point(script, obj, thread, (struct SwingToPointCmd *)args);
    case FIELD_CMD_SWING_TO_ENTRY:
        return cmd_swing_to_entry(script, obj, thread, (struct SwingToEntryCmd *)args);
    case FIELD_CMD_PLACE_AT_POINT:
        return cmd_place_at_point(script, obj, thread, args);
    case FIELD_CMD_MOVE_BESIDE_ENTRY:
        return cmd_move_beside_entry(script, obj, thread, args);
    case FIELD_CMD_JUMP:
        return cmd_jump(script, obj, thread, args);
    case FIELD_CMD_BRANCH_IF_JUMPING:
        return cmd_branch_if_jumping(script, obj, thread, args);
    case FIELD_CMD_BRANCH_IF_ENTRY_JUMPING:
        return cmd_branch_if_entry_jumping(script, thread, args);
    case FIELD_CMD_TURN_OBJECT:
        return cmd_turn_object(script, obj, thread, args);
    case FIELD_CMD_TWEEN_SCALE:
        return cmd_tween_scale(script, obj, thread, args);
    case FIELD_CMD_TWEEN_ROTATION:
        return cmd_tween_rotation(script, obj, thread, args);
    case FIELD_CMD_CONTROL_TWEENS:
        return cmd_control_tweens(script, obj, thread, args);
    case FIELD_CMD_SET_WANDER_AREA:
        return cmd_set_wander_area(script, obj, thread, args);
    case FIELD_CMD_SET_PATH_POINT:
        return cmd_set_path_point(script, obj, thread, (struct PathPointCmd *)args);
    case FIELD_CMD_SET_WANDER_LENGTHS:
        return cmd_set_wander_lengths(script, obj, thread, args);
    case FIELD_CMD_SET_ORBIT_SECTORS:
        return cmd_set_orbit_sectors(script, obj, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR_VALUE:
        return cmd_set_behaviour_value(script, obj, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR_VALUES:
        return cmd_set_behaviour_values(script, obj, thread, args);
    case FIELD_CMD_SET_MOVE_POINTS:
        return cmd_set_move_points(script, obj, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR:
        return cmd_set_behaviour(script, obj, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR_AND_SENSOR:
        return cmd_set_behaviour_and_sensor(script, obj, thread, args);
    case FIELD_CMD_CHANGE_ROOM_CELLS:
        return cmd_change_room_cells(script, thread, (struct ChangeRoomArgs *)args);
    case FIELD_CMD_CHANGE_ROOM:
        return cmd_change_room(script, thread, (struct ChangeRoomArgs *)args);
    case FIELD_CMD_SCROLL_CAMERA:
        return cmd_scroll_camera(script, thread, args);
    case FIELD_CMD_SCROLL_TO_ENTRY:
        return cmd_scroll_to_entry(script, thread, (struct ScrollToEntryCmd *)args);
    case FIELD_CMD_SET_LAYER_SPEEDS:
        return cmd_set_layer_speeds(script, thread, args);
    case FIELD_CMD_SCROLL_TO_LEADER:
        return cmd_scroll_to_leader(script, thread, args);
    case FIELD_CMD_START_MOTION:
        return cmd_start_motion(script, obj, thread, args);
    case FIELD_CMD_WAIT_MOTION:
        return cmd_wait_motion(script, obj, thread);
    case FIELD_CMD_CHANGE_MAP:
        return cmd_change_map(script, thread, (u16 *)args);
    case FIELD_CMD_START_MAP_ANIMATION:
        return cmd_start_map_animation(script, thread, (u16 *)args);
    case FIELD_CMD_START_MAP_PALETTE_ANIM:
        return cmd_start_map_palette_anim(script, thread, (u8 *)args);
    case FIELD_CMD_STOP_MAP_PALETTE_ANIM:
        return cmd_stop_map_palette_anim(script, thread, (u8 *)args);
    case FIELD_CMD_START_SHAKE:
        return cmd_start_shake(script, thread, args);
    case FIELD_CMD_STOP_SHAKE:
        return cmd_stop_shake(script, thread, args);
    case FIELD_CMD_WAIT_SHAKE:
        return cmd_wait_shake(script, thread, args);
    case FIELD_CMD_SET_MAP_CHANGE_FLAG:
        return cmd_set_map_change_flag(script, thread, args);
    case FIELD_CMD_SET_CAMERA_CENTERED:
        return cmd_set_camera_centered(script, thread, args);
    case FIELD_CMD_START_BATTLE:
    {
        struct Room *room = SCRIPT_ROOM(script);
        u32 id = args[0];
        u8 index;

        if (args[1] != 0x3F)
            index = args[1];
        else
            index = gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_START_ARG)];
        room_set_battle(room, id, index, 0, args[2], args[3], args[4], args[5] & 1, ((s32)args[5] >> 1) & 1,
                        ((s32)args[5] >> 2) & 1, args[6]);
        return 0;
    }
    case FIELD_CMD_START_MINIGAME:
        room_request_minigame(SCRIPT_ROOM(script), args[0]);
        return 0;
    case FIELD_CMD_OPEN_MAP:
        room_request_map(SCRIPT_ROOM(script));
        return 0;
    case FIELD_CMD_OPEN_MENU:
        return cmd_open_menu(script, thread, args);
    case FIELD_CMD_END_GAME:
        return cmd_end_game(script, thread, args);
    case FIELD_CMD_BRANCH_IF_INVENTORY_EMPTY:
        return cmd_branch_if_inventory_empty(script, thread, args);
    case FIELD_CMD_OPEN_SHOP:
        room_request_shop(SCRIPT_ROOM(script), args[0], args[1]);
        return 0;
    case FIELD_CMD_ALLOW_SWITCH:
        return cmd_allow_switch(script, thread, args);
    case FIELD_CMD_BROS_FORMATION:
        return cmd_bros_formation(script, thread, args);
    case FIELD_CMD_WAIT_BROS_TOGETHER:
        return cmd_wait_bros_together(script, thread, args);
    case FIELD_CMD_PAIR_LAND_ON_ENTRY:
        return cmd_pair_land_on_entry(script, thread, args);
    case FIELD_CMD_CONTROL_PAIR:
        return cmd_control_pair(script, thread, args);
    case FIELD_CMD_SET_PAIR_MOVE:
        return cmd_set_pair_move(script, thread, args);
    case FIELD_CMD_BRANCH_IF_BROS_ALIAS:
    case FIELD_CMD_BRANCH_IF_BROS:
        return cmd_branch_if_bros(script, thread, args);
    case FIELD_CMD_ROOM_DISPLAY:
        return cmd_room_display(script, thread, args);
    case FIELD_CMD_WAIT_ROOM_TRANSITION:
        return cmd_wait_room_transition(script, thread);
    case FIELD_CMD_SET_RECORD_DONE:
        return cmd_set_record_done(script, thread, args);
    case FIELD_CMD_SELECT_BUTTON:
        bro_select_button(SCRIPT_ROOM(script), args[0], args[1]);
        break;
    case FIELD_CMD_FORCE_ICONS:
        SCRIPT_ROOM(script)->iconsForce = args[0];
        break;
    case FIELD_CMD_END_PAIR_MOVE:
        bros_end_pair_move(SCRIPT_ROOM(script), args[0], 0);
        break;
    case FIELD_CMD_END_PAIR_MOVE_UNSTUCK:
        bros_end_pair_move_unstuck(SCRIPT_ROOM(script), args[0]);
        break;
    case FIELD_CMD_WAIT_BROS_ACTION:
        return cmd_wait_bros_action(script, thread);
    case FIELD_CMD_SET_ENTITY_OR_ROOM_FLAG:
        return cmd_set_object_or_room_flag(script, thread, args);
    case FIELD_CMD_UPDATE_ENEMIES:
        return cmd_update_enemies(script, thread, args);
    case FIELD_CMD_SET_BLEND_WEIGHTS:
        REG_BUF_BLDALPHA = (args[1] << 8) | args[0];
        return 1;
    case FIELD_CMD_SET_BLEND_LAYERS:
    {
        u32 bld = (args[1] << 8) | args[0];

        if (args[1] != 0x10 && args[0] != 0x10)
            bld |= 0x40;
        REG_BUF_BLDCNT = bld;
        break;
    }
    case FIELD_CMD_SET_VAR_ROOM_VALUE:
        return cmd_set_var_room_value(script, thread, args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_ENTITY_PROPERTY:
        return cmd_set_var_object_property(script, thread, (struct ObjectPropCmd *)args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_DIRECTION:
        return cmd_set_var_direction(script, thread, (struct VarDirCmd *)args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_MAP_CELL:
        return cmd_set_var_map_cell(script, thread, args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_CONTACT_KEYS:
        return cmd_set_var_contact_keys(script, thread, args, gFieldScript->vars);
    case FIELD_CMD_SET_WATCH_OBJECT:
        return cmd_set_watch_object(script, thread, args);
    case FIELD_CMD_SET_WATCH_RECT:
        return cmd_set_watch_rect(script, thread, args);
    case FIELD_CMD_SET_WATCH_BOX:
        return cmd_set_watch_box(script, thread, args);
    case FIELD_CMD_START_WATCH:
        return cmd_start_watch(script, obj, thread, args);
    case FIELD_CMD_STOP_WATCH:
        return cmd_stop_watch(script, obj, thread, args);
    case FIELD_CMD_BRANCH_IF_CONDITION:
        return cmd_branch_if_condition(script, obj, thread, args);
    }
    return 1;
}

/* The object ends what a script made it do */
#define OBJECT_STOP_WAITING(obj, thread)      \
    if ((thread)->flags & SCRIPT_WAIT_MOVE)   \
        obj_end_move(obj);                    \
    if ((thread)->flags & SCRIPT_WAIT_MOTION) \
        obj_end_jump(obj);                    \
    if ((thread)->flags & SCRIPT_WAIT_ANIM)   \
        obj_undo_override_0(obj);

/* Starts a script on object args[1]: that at args[2] (bit 1 of args[0]) or what comes from here to args[2],
 * which this thread skips. Bit 0: this thread waits for it, bit 2: it is queued if the object runs one. */
s8 cmd_start_object_script(struct ScriptTask *script, struct FieldObj *own, struct ScriptThread *thread,
                           u32 *args, u8 caller)
{
    struct FieldObj *obj = script_object(script, args[1]);
    struct ScriptThread *other = &obj->ai.thread;
    u32 flags = SCRIPT_RUNNING;
    u8 idle;

    if (own != NULL)
        caller = own->index + FIELD_THREAD_OBJECT;
    if (args[0] & 1)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }
    switch (args[0])
    {
    case 0:
    case 1:
        OBJECT_STOP_WAITING(obj, other)
        thread_start_script(script->ctx, other, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;
    case 2:
    case 3:
        OBJECT_STOP_WAITING(obj, other)
        thread_start_script(script->ctx, other, args[2], 0, flags, caller);
        break;
    case 4:
    case 5:
        idle = (other->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            OBJECT_STOP_WAITING(obj, other)
            thread_start_script(script->ctx, other, thread->pc, args[2], flags, caller);
        }
        else
            thread_queue_script(script->ctx, other, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;
    case 6:
    case 7:
        idle = (other->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            OBJECT_STOP_WAITING(obj, other)
            thread_start_script(script->ctx, other, args[2], 0, flags, caller);
        }
        else
            thread_queue_script(script->ctx, other, args[2], 0, flags, caller);
        break;
    }
    return !(thread->flags & SCRIPT_PAUSED);
}
