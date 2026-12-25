/* The commands all scripts share: variables, jumps, loops, keys, texts, sounds, the timer and what the party
 * has. */

#include "global.h"
#include "math/mt19937.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "struct/dir.h"
#include "struct/emote.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/interwork_glue.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/screen_timer.h"
#include "system/session.h"
#include "system/sound.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_system.h"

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
    CMP_EQ, /* a == b */
    CMP_NE, /* a != b */
    CMP_LT, /* a < b, signed */
    CMP_GT, /* a > b, signed */
    CMP_LE, /* a <= b, signed */
    CMP_GE, /* a >= b, signed */

    CMP_OR = 8, /* a or b is nonzero */
    CMP_AND,    /* a and b share a bit */
    CMP_XOR,    /* a and b differ */

    CMP_LOGICAL_NOT, /* a is 0 (b unused) */
    CMP_BITWISE_NOT  /* ~a is nonzero, a isn't 0xFFFFFFFF (b unused) */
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

enum GoodsChange
{
    CHANGE_THING, /* args[2]: enum Goods << 7 | its number */
    CHANGE_COINS,
    CHANGE_KEY_ITEM /* args[2] */
};

/* Gives the party something or takes it away. args[1]: enum GoodsChange; args[3] is 0 to give and 1
 * to take, args[4] how many. Variable args[0] gets whether it worked. */
u32 cmd_change_goods(void *ctx, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    s32 var;
    s32 op;
    s32 sel;
    s16 value;
    u8 ok;
    u8 *field;

    var = *args++;
    op = *args++;
    switch (op)
    {
    case CHANGE_THING:
        sel = *args++;
        switch (GOODS_KIND(sel))
        {
        case GOODS_BADGE:
            field = &gParty->badgeCount[GOODS_NUMBER(sel)];
            break;

        case GOODS_PANTS:
            field = &gParty->pantsCount[GOODS_NUMBER(sel)];
            break;

        case GOODS_ITEM:
            field = &gParty->items[GOODS_NUMBER(sel)];
            break;

        case GOODS_BEAN:
            field = &gParty->beans[GOODS_NUMBER(sel)];
            break;

        case GOODS_ACCESSORY:
            field = &gParty->accessoryCount[GOODS_NUMBER(sel)];
            break;

        case GOODS_KEY_ITEM:
            args--;

            /* the same block written twice is not merged by the compiler */
            goto key_item;
        }

        value = (*field == ITEM_NEVER_HAD) ? 0 : *field;

        switch (*args++)
        {
        case 0:
            value += *args;
            party_give(GOODS_KIND(sel), GOODS_NUMBER(sel), *args);
            ok = *field == value;
            break;

        case 1:
            value -= *args;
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

    case CHANGE_COINS:
        args++;
        switch (*args++)
        {
        case 0:
            value = gParty->coins + *args;
            if (value > MAX_COINS)
            {
                value = MAX_COINS;
                ok = 0;
            }
            else
            {
                ok = 1;
            }
            break;

        case 1:
            value = gParty->coins - *args;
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

    case CHANGE_KEY_ITEM:
    key_item:
        field = &gParty->keyItems[GOODS_NUMBER(args[0]) / 8];
        value = 1 << (args[0] % 8);

        switch (args[1])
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
        set_var(vars, thread->vars, NULL, NULL, var, ok);
    return 1;
}

#define PARTY_COINS 0xFF /* cmd_set_var_goods: no goods but the coins */

/* How many of thing args[1] the party has; PARTY_COINS: its coins. */
u32 cmd_set_var_goods(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    u32 value;
    u32 varIndex = *args++;

    if (*args == PARTY_COINS)
    {
        value = gParty->coins;
    }
    else
    {
        switch ((s32)*args >> 7)
        {
        case GOODS_BADGE:
            value = *(gParty->badgeCount + GOODS_NUMBER(*args));
            break;

        case GOODS_PANTS:
            value = *(gParty->pantsCount + GOODS_NUMBER(*args));
            break;

        case GOODS_ITEM:
            value = *(gParty->items + GOODS_NUMBER(*args));
            break;

        case GOODS_BEAN:
            value = *(gParty->beans + GOODS_NUMBER(*args));
            break;

        case GOODS_ACCESSORY:
            value = *(gParty->accessoryCount + GOODS_NUMBER(*args));
            break;

        case GOODS_KEY_ITEM:
        {
            s32 item = *args;
            s32 flagByte;

            /* bit (item % 8) of byte (item & 0x7F) / 8 */
            flagByte = *(gParty->keyItems + GOODS_NUMBER(item) / 8);
            value = (flagByte >> (item % 8)) & 1;
            break;
        }
        }

        if (value == ITEM_NEVER_HAD)
            value = 0;
    }

    set_var(vars, thread->vars, NULL, NULL, varIndex, value);
    return 1;
}

enum LoopStep
{
    LOOP_INC_AFTER = 1, /* the counter changes after the comparison */
    LOOP_DEC_AFTER,
    LOOP_INC_BEFORE,
    LOOP_DEC_BEFORE
};

#define LOOP_END_MASK     0x18
#define LOOP_END_IF_TRUE  0x10 /* a jump leaves the loop */
#define LOOP_END_IF_FALSE 0x18 /* going on leaves the loop */

/* The end of a loop: steps its counter and goes back to its start if the comparison with the limit holds. */
u32 cmd_loop_next(void *ctx, struct ScriptThread *thread, struct LoopNextCmd *cmd)
{
    u8 *depth = &thread->loopDepth;
    u32 *counter = &(thread->loopCounters + *depth)[-1];
    u32 step = (u8)((s32)cmd->mode & ~LOOP_END_MASK);
    u32 again;

    if (step == LOOP_INC_BEFORE)
        (*counter)++;
    else if (step == LOOP_DEC_BEFORE)
        (*counter)--;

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
        (*counter)++;
    else if (step == LOOP_DEC_AFTER)
        (*counter)--;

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
        caller->flags &= ~SCRIPT_PAUSED;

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

/* The thread waits until the animation has played `wait` times (0: it goes on, returns true); flip mirrors
 * the sprite. */
bool thread_wait_for_anim(void *ctx, struct ScriptThread *thread, struct Sprite *sprite, u8 wait, u8 flip)
{
    sprite->oam.flipX ^= flip;

    if (wait != 0)
    {
        thread->waitTimer = wait;
        thread->flags |= SCRIPT_WAIT_ANIM;
        sprite->flags.mode = ANIM_HOLD_LAST;
    }
    else
    {
        sprite->flags.mode = ANIM_LOOP;
    }

    return wait == 0;
}

/* The heading (0-7, clockwise from up) from one point to another. */
u8 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y)
{
    s32 neg_x;
    s32 neg_y;
    s32 angle;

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
    angle = atan2_angle(from_x, from_y) + 80;
    return angle / 0x20 & 7;
}

/* After the numbers of enum Dir8 */
#define OFFSET_HIGHER 8
#define OFFSET_LOWER  9

/* The offset for a direction (args[0]) and a distance (args[1], in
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
    case DIR8_UP:
        *outY = -*args;
        break;

    case DIR8_UP_RIGHT:
        *outX = *args;
        *outY = -*args;
        break;

    case DIR8_RIGHT:
        *outX = *args;
        break;

    case DIR8_DOWN_RIGHT:
        *outX = *args;
        *outY = *args;
        break;

    case DIR8_DOWN:
        *outY = *args;
        break;

    case DIR8_DOWN_LEFT:
        *outX = -*args;
        *outY = *args;
        break;

    case DIR8_LEFT:
        *outX = -*args;
        break;

    case DIR8_UP_LEFT:
        *outX = -*args;
        *outY = -*args;
        break;

    case OFFSET_HIGHER:
        *outZ = *args;
        break;

    case OFFSET_LOWER:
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
u8 script_compare(void *ctx, u8 op, u32 a, u32 b)
{
    switch (op)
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
        lang = gSys.lang;
    set_var(vars, thread->vars, NULL, NULL, cmd->var, lang);
    return 1;
}

/* rec[0] = 0: starts the rumble of the Game Boy Player. */
u32 cmd_rumble(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
        rumble_start(rec[0], rec[1], rec[2]);
    return 1;
}

enum SystemCmd
{
    SYSTEM_RESTART,
    SYSTEM_RUMBLE,
    SYSTEM_RUMBLE_STOP,
    SYSTEM_RUMBLE_BRAKE
};

/* Restarts the game or controls the rumble (enum SystemCmd). */
u32 cmd_system(void *ctx, void *unused, u32 *mode_ptr)
{
    s32 mode = *mode_ptr;

    switch (mode)
    {
    case SYSTEM_RESTART:
        restart_game();
        break;
    case SYSTEM_RUMBLE:
        rumble_start_endless();
        break;
    case SYSTEM_RUMBLE_STOP:
        rumble_stop();
        break;
    case SYSTEM_RUMBLE_BRAKE:
        rumble_brake();
        break;
    }

    return 1;
}

/* Jumps if the comparison with the value of cmd_switch holds. */
u32 cmd_case(void *ctx, struct ScriptThread *thread, struct CaseCmd *cmd)
{
    if (script_compare(ctx, cmd->op, cmd->value, thread->switchValue))
        thread->pc = cmd->pc;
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

/* Jumps to cmd->pc if none of cmd->keys are in `held` (kind 0) or all others are (1); bit 0 of cmd->flags
 * turns that round. With kind 1 the upper half of cmd->keys has to be set, or `held` can not match. */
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
    {
        thread->pc = cmd->pc;
    }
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
        keys = gSys.keys[0].pressed;
    else if (keys == 1)
        keys = gSys.keys[0].held;
    else
        keys = 0;

    set_var(vars, thread->vars, NULL, NULL, cmd->var, keys);
    return 1;
}

/* The keys in *src do nothing. */
u32 cmd_menu_block_keys(void *ctx, void *unused, u32 *src)
{
    gSys.keyMask = ~*src & KEYS_ALL;
    poll_keys();
    return 1;
}

/* Turns the d-pad by quarter turns. */
u32 cmd_turn_dpad(void *ctx, void *unused, u8 *mode)
{
    gSys.dpadTurns = *mode;
    return 1;
}

enum PressKeys
{
    KEYS_FOR_A_FRAME,
    KEYS_FROM_NOW_ON,
    KEYS_LET_GO
};

/* The game presses the keys src[1] or lets go of them (src[0]: enum PressKeys). */
u32 cmd_press_keys(void *ctx, void *unused, u32 *src)
{
    s32 op = *src++;

    switch (op)
    {
    case KEYS_FOR_A_FRAME:
        gSys.keysOnce |= *src;
        break;
    case KEYS_FROM_NOW_ON:
        gSys.keysForced |= *src;
        break;
    case KEYS_LET_GO:
        gSys.keysForced &= ~*src;
        break;
    }

    return 1;
}

u32 cmd_branch_if(void *ctx, struct ScriptThread *thread, struct BranchIfCmd *cmd)
{
    if (script_compare(ctx, cmd->op, cmd->a, cmd->b) == cmd->expect)
        thread->pc = cmd->pc;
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

enum BroStatVar
{
    BRO_VAR_HP,
    BRO_VAR_MAX_HP,
    BRO_VAR_BP,
    BRO_VAR_MAX_BP
};

/* Variable args[0] gets a stat (args[2]: enum BroStatVar) of bro args[1]. */
u32 cmd_set_var_bro_stat(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    u32 varIndex = *args++;
    struct BroStats *partyMember = &gParty->bros[*args++];
    u32 value;

    switch ((s32)*args)
    {
    case BRO_VAR_HP:
        value = partyMember->hp;
        break;
    case BRO_VAR_MAX_HP:
        value = partyMember->maxHp;
        break;
    case BRO_VAR_BP:
        value = partyMember->bp;
        break;
    case BRO_VAR_MAX_BP:
        value = partyMember->maxBp;
        break;
    }

    set_var(vars, thread->vars, NULL, NULL, varIndex, value);
    return 1;
}

enum TimerVar
{
    TIMER_VAR_MINUTES,
    TIMER_VAR_SECONDS,
    TIMER_VAR_HUNDREDTHS,
    TIMER_VAR_FRAMES
};

/* Variable args[0] gets a part (args[1]: enum TimerVar) of the on-screen timer. */
u32 cmd_set_var_timer(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    s32 field = args[1];

    switch (field)
    {
    case TIMER_VAR_MINUTES:
        set_var(vars, thread->vars, NULL, NULL, *args, gScreenTimer->minutes);
        break;
    case TIMER_VAR_SECONDS:
        set_var(vars, thread->vars, NULL, NULL, *args, gScreenTimer->seconds);
        break;
    case TIMER_VAR_HUNDREDTHS:
        set_var(vars, thread->vars, NULL, NULL, *args, gScreenTimer->hundredths);
        break;
    case TIMER_VAR_FRAMES:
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

/* Waits while an emote is shown over object *id (SCRIPT_ANY_OBJECT: any). */
u32 cmd_wait_emote(void *ctx, struct Emotes *table, struct ScriptThread *thread, u32 *id)
{
    struct Emote *entry;
    s16 slot;

    for (slot = 0, entry = table->entries; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && (entry->object == *id || *id == SCRIPT_ANY_OBJECT))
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
        thread->pc = args[1];
    return 1;
}

/* Jumps to args[1] if text box args[0] is open. */
u32 cmd_branch_if_text_open(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args)
{
    if (((text->state->openBoxes >> *args++) & 1) != 0)
        thread->pc = *args;
    return 1;
}

u32 cmd_set_sound_volume(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
        sound_set_volume(rec[1], rec[0]);
    return 1;
}

enum SoundCmd
{
    SOUND_PLAY,
    SOUND_STOP, /* 0: all */
    SOUND_WAIT  /* for its end */
};

/* args[0]: what to do (enum SoundCmd) with sound args[1]. */
u32 cmd_sound(void *ctx, struct ScriptThread *thread, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case SOUND_PLAY:
        play_sound(*args, -1);
        break;

    case SOUND_STOP:
        if (*args != 0)
            sound_stop_song(*args);
        else
            sound_stop_all();
        break;

    case SOUND_WAIT:
        if (sound_is_playing(*args) != 0)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    }

    return 1;
}

enum MusicVolumeCmd
{
    MUSIC_VOLUME_PLAY, /* song args[2] */
    MUSIC_VOLUME_RESUME,
    MUSIC_VOLUME_SET,
    MUSIC_SPEED_SET
};

/* args[0]: what to do (enum MusicVolumeCmd) with player args[1]. args[3] is the volume (2: the last one) or
 * speed, args[2] the frames that takes, but with MUSIC_VOLUME_PLAY the song. */
u32 cmd_music_with_volume(void *ctx, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case MUSIC_VOLUME_PLAY:
        if (args[2] == 2)
            args[2] = -1;
        music_play(args[0], args[1], args[2]);
        break;

    case MUSIC_VOLUME_RESUME:
        if (args[2] == 2)
            args[2] = -1;
        music_resume(args[0], args[2], args[1]);
        break;

    case MUSIC_VOLUME_SET:
        music_set_volume(args[0], args[2], args[1]);
        break;

    case MUSIC_SPEED_SET:
        music_set_tick_length(args[0], args[2], args[1]);
        break;
    }

    return 1;
}

enum MusicCmd
{
    MUSIC_PLAY,      /* song args[2] */
    MUSIC_PLAY_FULL, /* the same at full volume */
    MUSIC_FADE_IN,   /* in args[2] frames */
    MUSIC_FADE_OUT,
    MUSIC_END /* args[1]: enum MusicEnd, args[2]: the player */
};

enum MusicEnd
{
    MUSIC_STOP,
    MUSIC_STOP_TOO,
    MUSIC_WAIT_END
};

/* args[0]: what to do (enum MusicCmd) with player args[1]. */
u32 cmd_music(void *ctx, struct ScriptThread *thread, u32 *args)
{
    u32 op = *args++;

    switch (op)
    {
    case MUSIC_PLAY:
        music_play(args[0], args[1], -1);
        break;

    case MUSIC_PLAY_FULL:
        music_play(args[0], args[1], FULL_VOLUME);
        break;

    case MUSIC_FADE_IN:
        music_set_volume(args[0], FULL_VOLUME, args[1]);
        break;

    case MUSIC_FADE_OUT:
        music_set_volume(args[0], 0, args[1]);
        break;

    case MUSIC_END:
    {
        s32 subOp = *args++;

        switch (subOp)
        {
        case MUSIC_STOP:
        case MUSIC_STOP_TOO:
            music_stop(*args);
            break;

        case MUSIC_WAIT_END:
            if (music_is_playing(*args) != 0)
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
u32 cmd_set_cancel_choice(void *ctx, void *unused, u32 *args)
{
    gTextCursor->cancelChoice = *args;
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
        text_layer_copy_maps(text, 1 << *slotArg);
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
        thread->returnPc = thread->pc;
    thread->pc = record[1];
    return 1;
}

static inline void thread_end_script(struct ScriptThread *thread)
{
    thread->end = thread->pc;
    thread->returnPc = 0;
}

/* Goes back to where the script was called from, or ends it. */
u32 cmd_return(void *ctx, struct ScriptThread *thread)
{
    if (thread->returnPc == 0)
    {
        thread_end_script(thread);
    }
    else
    {
        thread->pc = thread->returnPc;
        thread->returnPc = 0;
    }

    return 1;
}

u32 cmd_end(void *ctx, struct ScriptThread *thread)
{
    thread_end_script(thread);
    return 1;
}
