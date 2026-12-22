/* Script commands on variables, conditions and party values, script object counters and
 * parameters, and the object command dispatch. */

#include "global.h"
#include "struct/screen_timer.h"
#include "struct/room.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/script.h"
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
#include "script/script_commands.h"
#include "system/mt19937.h"
#include "system/ram_routines.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"
#include "effect/effect_state.h"
#include "field/obj_flags.h"
#include "text/text_box.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

struct CmpRecord
{
    u8 op; /* enum CompareOp */
    u8 filler1[3];
    u32 a;
    u32 pc;
};

struct CmpMatchRecord
{
    u8 op;
    u8 filler1[3];
    u32 a;
    u32 b;
    u32 expect;
    u32 value;
};

struct KeyGroupRecord
{
    s16 index;
    u8 filler2[2];
    u16 group;
};

struct VarCmd
{
    s16 var;
    u8 filler2[2];
    u32 arg;
};

/* Arguments of the commands that draw a text (text_box_open) */
struct TextItemRec
{
    u8 slot;
    u8 filler1[3];
    s16 x;
    u8 filler6[2];
    s16 y;
    s32 size; /* width of the box << 8 | height, or its index in gTextBoxHeights */
    u16 a6;
    u8 filler12[2];
    u32 style;
    u8 sound;
    u8 filler19[3];
    u8 **langTable;
};

struct KeyMatchRecord
{
    u32 flag;
    u32 kind;
    u32 mask;
    u32 value;
};

/* Operators of the script's binary-op command. */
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

/* Operators of the script's conditions (script_compare): true when `a OP b` holds. 6 and 7 are
   never true. */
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

/* Arguments of the binary-op command: var = value OP operand. */
struct BinaryOpArgs
{
    s16 var;
    u8 filler2[2];
    u32 op;
    u32 value;
    u32 operand;
};

/* Script command: set or clear one of a hero's 9 per-hero flags. args: 0 (anything else does
   nothing), 1 to clear or 0 to set, index 0-8 for Mario or 9-17 for Luigi. Index i is bit i % 3
   of 6-bit set i / 3 (brosJump, brosHammer, brosHand). */
u32 cmd_set_bros_attack(void *ctx, void *unused, u32 *args)
{
    struct BroStats *hero;

    u16 clear;
    s32 index;
    s16 flag;
    s16 bitInSet;
    u32 bits;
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
            {
                hero->brosJump &= ~(1 << flag);
            }
            else
            {
                bits = hero->brosJump;
                bits |= 1 << flag;
                hero->brosJump = bits;
            }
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

/* Script command: changes a party value and stores whether it succeeded in script variable
 * var_id (when var_id >= 0). op 0 is an item or stat (group from the high bits of sel,
 * index from the low 7 bits) and op 1 is the coins (capped at 9999).
 * op 2 is a bit of gParty->flagBits. Each op has an add/set and a subtract/clear variant. */
u32 cmd_change_goods(void *ctx, struct ScriptThread *thread, s32 *cmd, u32 *vars)
{
    s32 var_id;
    s32 op;
    s32 sel;
    s16 value;
    u8 ok;
    u8 *field;

    var_id = *cmd++;
    op = *cmd++;
    switch (op)
    {
    case 0:
        sel = *cmd++;
        switch ((sel >> 7) - 1)
        {
        case 0:
            field = &gParty->badgeCount[sel & 0x7F];
            break;
        case 1:
            field = &gParty->pantsCount[sel & 0x7F];
            break;
        case 3:
            field = &gParty->items[sel & 0x7F];
            break;
        case 2:
            field = &gParty->beans[sel & 0x7F];
            break;
        case 5:
            field = &gParty->accessoryCount[sel & 0x7F];
            break;
        case 4:
            cmd--;
            goto bit_path;
        }
        value = (*field == 0xFF) ? 0 : *field;
        switch (*cmd++)
        {
        case 0:
        {
            s32 delta = *cmd;
            s32 old = value;

            value = old + delta;
            party_give(sel >> 7, sel & 0x7F, delta);
            ok = *field == value;
        }
        break;
        case 1:
        {
            s32 delta = *cmd;
            s32 old = value;

            value = old - delta;
        }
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
    bit_path:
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

    if (var_id >= 0)
    {
        set_var(vars, thread->vars, NULL, NULL, var_id, ok);
    }
    return 1;
}

/* Script command: reads a party inventory value into script variable args[0]. args[1] is 0xFF
   for the coins (the u16 at gParty + 0x88), else kind << 7 | slot: kinds 1-4 and 6 are count
   tables at gParty + 0xBA, 0xF2, 0xAA, 0x8A and 0x12A, kind 5 the bit flags at gParty + 0xB2.
   A count of 0xFF (empty) reads as 0. */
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
        switch (((s32)*args >> 7) - 1)
        {
        case 0:
            value = *(gParty->badgeCount + (*args & 0x7F));
            break;
        case 1:
            value = *(gParty->pantsCount + (*args & 0x7F));
            break;
        case 3:
            value = *(gParty->items + (*args & 0x7F));
            break;
        case 2:
            value = *(gParty->beans + (*args & 0x7F));
            break;
        case 5:
            value = *(gParty->accessoryCount + (*args & 0x7F));
            break;
        case 4:
        {
            s32 item = *args;
            s32 flagByte;

            /* bit (item % 8) of byte (item & 0x7F) / 8 */
            flagByte = *(gParty->keyItems + ((item & 0x7F) >> 3));
            value = (flagByte >> (item - (item / 8 << 3))) & 1;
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
struct CounterRec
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

/* Script command: steps the innermost loop counter and compares it with a limit; if that holds, the script jumps
 * back to loopPc. */
u32 cmd_loop_next(void *ctx, struct ScriptThread *thread, struct CounterRec *rec)
{
    u8 *counterIdx = &thread->loopDepth;
    u8 *slot;
    u32 *counter;
    u32 mode;
    u32 cmpResult;

    slot = (u8 *)thread + (*counterIdx << 2);
    slot += 0x54;
    counter = (u32 *)slot;
    mode = rec->mode & ~LOOP_END_MASK;
    mode = (u8)mode;

    if (mode == LOOP_INC_BEFORE)
    {
        *counter = *counter + 1;
    }
    else if (mode == LOOP_DEC_BEFORE)
    {
        *counter = *counter - 1;
    }
    cmpResult = script_compare(ctx, rec->op, rec->limit, *counter);
    if (cmpResult != 0)
    {
        thread->pc = rec->loopPc;
        if ((rec->mode & LOOP_END_MASK) == LOOP_END_IF_TRUE)
        {
            (*counterIdx)--;
            *counter = 0;
            return 1;
        }
    }
    else if ((rec->mode & LOOP_END_MASK) == LOOP_END_IF_FALSE)
    {
        (*counterIdx)--;
        *counter = cmpResult;
        return 1;
    }
    if (mode == LOOP_INC_AFTER)
    {
        *counter = *counter + 1;
    }
    else if (mode == LOOP_DEC_AFTER)
    {
        *counter = *counter - 1;
    }
    return 1;
}

/* Queues a script behind the thread's current one. */
void thread_set_queued(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread->nextPc = pc;
    thread->nextEnd = end;
    thread->nextFlags = flags;
    thread->nextCaller = caller;
}

/* Gives the thread a script to run from pc up to end. */
void thread_set_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread->pc = pc;
    thread->end = end;
    thread->returnPc = 0;
    thread->flags = flags;
    thread->caller = caller;
}

/* Drops the thread's queued script, and lets the caller of its current one go on. The two callers below pass the
 * new script instead of a thread. */
void thread_clear_queued(void *ctx, struct ScriptThread *thread, struct ScriptThread *caller)
{
    if ((thread->flags & SCRIPT_RESUME_CALLER) != 0)
    {
        caller->flags &= 0xFFFF ^ SCRIPT_PAUSED;
    }
    thread->nextEnd = 0;
    thread->nextPc = 0;
    thread->nextCaller = 0;
    thread->nextFlags = 0;
}

/* Replaces the thread's queued script. */
void thread_queue_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread_clear_queued(ctx, thread, (struct ScriptThread *)pc);
    thread_set_queued(ctx, thread, pc, end, flags, caller);
}

/* Starts a script in the thread, in place of what it runs and has queued. */
void thread_start_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller)
{
    thread_clear_queued(ctx, thread, (struct ScriptThread *)pc);
    thread_set_script(ctx, thread, pc, end, flags, caller);
}

/* Mirrors the sprite if flip is set. With a nonzero wait its animation repeats and the script waits until it has
 * played that many times; otherwise it plays once. Returns 1 when there is nothing to wait for. */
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

/* Which of the 8 headings (0..7, 45 degrees each) points from (from_x, from_y) to (to_x, to_y).
 * The offset is scaled down until it fits in 15 bits, then atan2_angle gives the angle.
 * `root` is not used here. */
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

/* Turns a script command's direction and distance (args[0], args[1]) into an X/Y/Z offset:
   directions 0-7 go clockwise from -Y (0 = -Y, 2 = +X, 4 = +Y, 6 = -X, odd ones diagonal),
   8 is +Z and 9 is -Z. A nonzero args[2] scales the offset by 16. ctx isn't used. */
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

/* Counts the thread's wait down; at 0 the script goes on. */
void thread_count_wait(void *ctx, struct ScriptThread *thread)
{
    s32 t = thread->waitTimer - 1;

    thread->waitTimer = t;
    if (t == 0)
    {
        thread->flags &= 0xFFFF ^ SCRIPT_WAIT_TIMER;
    }
}

/* Evaluates a script condition: whether `a OP b` holds for the CompareOp op (1 or 0). */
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

/* Script command: stores the language in a script variable. There is only case 0; with another the value is left
 * unset. */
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

/* Script idle request (struct IdleRequest, read past its flag word): when the flag is 0, schedules the
   serial timer with its delay (a), frame count (b) and final state (c). Returns 1 either way. */
u32 cmd_rumble(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
    {
        rumble_start(rec[0], rec[1], rec[2]);
    }
    return 1;
}

/* Controls the rumble of the Game Boy Player as *mode_ptr says: 0 stops and resets DMA, 1-3 run the serial
 * link phases (start phase 2, clear the phase, enter phase 1). Other values do nothing. Always returns 1. */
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

/* Script command: jumps to rec->pc if the comparison of rec->a with the switch value holds. */
u32 cmd_case(void *ctx, struct ScriptThread *thread, struct CmpRecord *rec)
{
    if (script_compare(ctx, rec->op, rec->a, thread->switchValue))
    {
        thread->pc = rec->pc;
    }
    return 1;
}

/* Script command: leaves the innermost loop. */
u32 cmd_loop_leave(void *ctx, struct ScriptThread *thread)
{
    u8 *count = &thread->loopDepth;

    *count = *count - 1;
    *(thread->loopCounters + thread->loopDepth) = 0;
    return 1;
}

/* Script command: sets the value that the following cmd_case commands compare. */
u32 cmd_switch(void *ctx, struct ScriptThread *thread, u32 *value)
{
    thread->switchValue = *value;
    return 1;
}

/* Script command: starts a loop, with its counter at *src. */
u32 cmd_loop_start(void *ctx, struct ScriptThread *thread, u32 *src)
{
    *(thread->loopCounters + thread->loopDepth) = *src;
    thread->loopDepth++;
    return 1;
}

/* Script command: jumps to one of table[0] places at random (0: goes on). */
u32 cmd_branch_random(void *ctx, struct ScriptThread *thread, u32 *table)
{
    s32 count = table[0];
    u32 rnd = mt19937_next();
    s32 index = rand_below(count, rnd);
    u32 entry = table[index + 1];

    if (entry != 0)
    {
        thread->pc = entry;
    }
    return 1;
}

/* Script command: stores a random number below cmd->arg in a script variable. */
u32 cmd_set_var_random(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    s32 range = cmd->arg;
    u32 rnd = mt19937_next();
    s32 pick = rand_below(range, rnd);

    set_var(vars, thread->vars, NULL, NULL, cmd->var, pick);
    return 1;
}

/* Script command 61: sets the link key mask (gKeySoundMask, see key_sound_set_mask) from the halfword rec points
 * to. Returns 1. */
u32 cmd_set_key_sounds(void *ctx, void *unused, u16 *rec)
{
    key_sound_set_mask(*rec);
    return 1;
}

/* Script key match: tests the keys held in gSys.keys2E against rec's mask (its kind picks the
 * form of the test; rec->flag bit 0 inverts it). When the test holds, stores rec->value in *out.
 * Always returns 1. */
u32 cmd_branch_if_keys_fired(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec)
{
    u32 held = gSys.keys[0].fired;
    u32 mask = rec->mask;
    u32 test = mask;
    u32 kind = rec->kind + 0xB;

    switch (kind)
    {
    case 0xB:
        mask = 0;
        break;
    case 0xC:
        mask = ~mask;
        test = mask;
        break;
    }
    if ((rec->flag & 1) != 0)
    {
        if ((test & held) != mask)
        {
            thread->pc = rec->value;
        }
    }
    else if ((test & held) == mask)
    {
        thread->pc = rec->value;
    }
    return 1;
}

/* Script command: copies rec->value to *out when the key state matches rec. rec->flag bit 1 picks the
   key word (keys28, or keys2A when flag is 0 or 1); rec->kind 0 tests that none of the masked keys is
   held, kind 1 that every key outside the mask is held; rec->flag bit 0 inverts the test. Returns 1. */
u32 cmd_branch_if_keys(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec)
{
    u32 keys = gSys.keys[0].held;
    u32 mask;
    u32 want;
    u32 kind;

    if (((s32)rec->flag >> 1) == 0)
        keys = gSys.keys[0].pressed;
    mask = rec->mask;
    want = mask;
    kind = rec->kind + 0xB;
    switch (kind)
    {
    case 0xB:
        mask = 0;
        break;
    case 0xC:
        mask = ~mask;
        want = mask;
        break;
    }
    if ((rec->flag & 1) != 0)
    {
        if ((want & keys) != mask)
        {
            thread->pc = rec->value;
        }
    }
    else if ((want & keys) == mask)
    {
        thread->pc = rec->value;
    }
    return 1;
}

/* Script command: sets the variable named by cmd->var to the keys held in gSys.keys2E. ctx is unused.
   Returns 1. */
u32 cmd_set_var_keys_fired(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    set_var(vars, thread->vars, NULL, NULL, cmd->var, gSys.keys[0].fired);
    return 1;
}

/* Script command: sets variable src->index to a key word picked by src->group: 0 takes keys2A, 1 takes keys28,
   any other group gives 0. Returns 1. */
u32 cmd_set_var_keys(void *ctx, struct ScriptThread *thread, struct KeyGroupRecord *src, u32 *vars)
{
    u16 keys = src->group;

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
    set_var(vars, thread->vars, NULL, NULL, src->index, keys);
    return 1;
}

/* Script command: blocks the pad keys not in *src. gSys.keyMask gets the complement of the keep mask in *src, then the keys are
 * polled. Returns 1 (done). */
u32 cmd_menu_allow_keys(void *ctx, void *unused, u32 *src)
{
    struct Sys *sys = &gSys;
    u16 blocked = ~*src & 0x3FF;

    sys->keyMask = blocked;
    poll_keys();
    return 1;
}

/* Turns the d-pad by *mode quarter turns (gSys.dpadTurns). */
u32 cmd_turn_dpad(void *ctx, void *unused, u8 *mode)
{
    gSys.dpadTurns = *mode;
    return 1;
}

/* Script command: edits the game's key shadow words. args[0] is the operation: 0 ORs args[1] into
 * the one-frame keys (oneFrame7C), 1 ORs it into the keys the game sets (setByGame7A), 2 clears
 * those bits. Returns 1 (done). */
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

/* Script command: evaluates the record's comparison (script_compare on a and b). When the result equals
 * rec->expect, stores rec->value at dest. Always returns 1 (the command is done). */
u32 cmd_branch_if(void *ctx, struct ScriptThread *thread, struct CmpMatchRecord *rec)
{
    u8 matched = script_compare(ctx, rec->op, rec->a, rec->b);

    if (matched == rec->expect)
    {
        thread->pc = rec->value;
    }
    return 1;
}

/* Script command: applies args->op to args->value and args->operand, keeps the result in args->value
 * and stores it in script variable args->var. */
u32 cmd_set_var(void *ctx, struct ScriptThread *thread, struct BinaryOpArgs *args, u32 *vars, u32 *localFlags,
                u32 *threadFlags)
{
    switch (args->op)
    {
    case BINOP_NONE:
        break;
    case BINOP_ADD:
        args->value = args->value + args->operand;
        break;
    case BINOP_SUB:
        args->value = args->value - args->operand;
        break;
    case BINOP_MUL:
        args->value = args->value * args->operand;
        break;
    case BINOP_DIV:
        args->value = (s32)args->value / (s32)args->operand;
        break;
    case BINOP_MOD:
        args->value = (s32)args->value % (s32)args->operand;
        break;
    case BINOP_SHL:
        args->value = args->value << args->operand;
        break;
    case BINOP_SHR:
        args->value = (s32)args->value >> args->operand;
        break;
    case BINOP_AND:
        args->value = args->value & args->operand;
        break;
    case BINOP_OR:
        args->value = args->value | args->operand;
        break;
    case BINOP_XOR:
        args->value = args->value ^ args->operand;
        break;
    case BINOP_LOGICAL_NOT:
        args->value = args->value == 0;
        break;
    case BINOP_BITWISE_NOT:
        args->value = ~args->value;
        break;
    }
    set_var(vars, thread->vars, localFlags, threadFlags, args->var, args->value);
    return 1;
}

/* Script command: copies one field of a party member into a script variable. args holds the variable index,
 * the party slot and the field selector: 0 = hp, 1 = maxHp, 2 = bp, 3 = maxBp. The result is stored with
 * set_var in the variable table vars, and the command returns 1 (done). */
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

/* Script command: stores one part of the on-screen timer's time in script variable args[0]. args[1] picks
   it: 0 minutes, 1 seconds, 2 hundredths, 3 frames. Returns 1 (go on). */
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

/* Script command: moves the on-screen timer to (args[0], args[1]). Returns 1 (go on). */
u32 cmd_set_timer_pos(void *ctx, void *unused, u32 *args)
{
    gScreenTimer->x = *args++;
    gScreenTimer->y = *args;
    return 1;
}

/* Script command: starts the on-screen timer, counting up when args[0] is 0 and down otherwise. Returns 1
   (go on). */
u32 cmd_set_timer_direction(void *ctx, void *unused, u32 *args)
{
    if (*args == 0)
        gScreenTimer->dir = 1;
    else
        gScreenTimer->dir = -1;
    return 1;
}

/* Script command: sets the on-screen timer to args[0] minutes, args[1] seconds and args[2] frames.
 * Returns 1 (go on). */
u32 cmd_set_timer_time(void *ctx, void *unused, u32 *args)
{
    s8 *bytes = (s8 *)args;

    screen_timer_set_time(gScreenTimer, bytes[0], bytes[4], bytes[8]);
    return 1;
}

/* Script command with nothing to do: returns 1 so the script moves on to the next command. */
u32 cmd_none(void)
{
    return 1;
}

/* Script command: waits while an entry of the slot table shows a sprite over slot object *id (0x3F: any
 * object): the command is run again and returns 0. Otherwise returns 1. */
u32 cmd_wait_emote(void *ctx, struct Emotes *table, struct ScriptThread *thread, u32 *id)
{
    struct Emote *entry;
    s16 slot;

    slot = 0;
    entry = table->entries;
    for (; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && (entry->entity == *id || *id == 0x3F))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }
    return 1;
}

// Hook that does nothing and reports 1 (done). Used where a callback slot only needs a "yes" answer.
u32 cmd_none_2(void)
{
    return 1;
}

/* Script command: clears the slot table entry that shows a sprite over slot object *id (emote_hide).
 * Always returns 1. */
u32 cmd_hide_emote(void *ctx, struct Emotes *table, void *unused, u32 *id)
{
    struct Emote *entry;
    s16 slot;

    slot = 0;
    entry = table->entries;
    for (; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && entry->entity == *id)
        {
            emote_hide(table, slot);
            break;
        }
    }
    return 1;
}

/* Sets script variable *varIndex (in the object's variable block) to the text box's selected choice
 * (gTextCursor->choice). */
u32 cmd_set_var_choice(void *ctx, struct ScriptThread *thread, s16 *varIndex, u32 *vars)
{
    set_var(vars, thread->vars, NULL, NULL, *varIndex, gTextCursor->choice);
    return 1;
}

/* Text script command: if the text box's selected choice (gTextCursor->choice) equals
   args[0], stores args[1] to *dst. Always returns 1. */
u32 cmd_branch_if_choice(void *ctx, struct ScriptThread *thread, u32 *args)
{
    if (gTextCursor->choice == args[0])
    {
        thread->pc = args[1];
    }
    return 1;
}

/* Script op: if text box args[0] is open, jumps to args[1]. Always
 * returns 1. */
u32 cmd_branch_if_text_open(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args)
{
    if (((text->state->openBoxes >> *args++) & 1) != 0)
    {
        thread->pc = *args;
    }
    return 1;
}

/* Script command 0x26: when the record's leading flag word is 0, sets ramp 0's level (byte 4) and period
   (byte 0) from the record. Always returns 1. */
u32 cmd_set_sound_volume(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
    {
        sound_set_volume(rec[1], rec[0]);
    }
    return 1;
}

/* Script command for the sound slots. Op 0 sets the slot's value to -1 (play_sound(id, -1)),
   op 1 stops song args[0] (or every song when it is 0), and op 2 waits while the sound args[0]
   is playing: then it is run again and returns 0. Returns 1 to carry on
   with the script. */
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

/* Script command that sets a sound slot's song, mode, level and fade. args[0] is the operation:
 * 0 starts song args[1] on slot args[0] at volume args[2] (2: the slot's last volume), 1 sets the
 * slot's mode with volume args[2] (2: last volume) and fade frames args[1], and 2 and 3 set the
 * volume and the word of slot args[0] to level args[2], fading over frames args[1] (0: at once).
 * Returns 1 to carry on with the script. */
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

/* Script command for the sound slots. Op 0 and 1 set the slot's song (volume -1 or 0xFF),
 * ops 2 and 3 set its level and period. Op 4 is a sub-command: 0 and 1 reset the slot, 2
 * is run again while the slot's bit is set.
 * Returns 1 to carry on with the script. */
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

/* Script command: sets the choice the cancel key takes. */
u32 cmd_set_cancel_choice(void *ctx, void *unused, u32 *arg)
{
    gTextCursor->cancelChoice = *arg;
    return 1;
}

/* Script command: sel 0 lets the text of box *args go on (text_box_unpause), sel 1 waits until it is paused: while
   it is not, the command is run again and returns 0. */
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

/* Script command: copies the map rectangles to VRAM. The argument is a slot number 0-4 (that slot's
 * rectangle is cleared, then copied); anything larger clears all active slots and copies the
 * boxes that were mapped. Ends by clearing the number of choices. */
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

/* Script command: waits until the text of box args[0] is over: while it is not, the command is run again
   and returns 0; then it returns 1. */
u32 cmd_wait_text(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args)
{
    if (((text->state->busyBoxes >> *args) & 1) != 0)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Script command: draws a text, with the draw flags made from rec->style and the height looked up. */
u32 cmd_text_box_at(void *ctx, struct TextLayer *text, void *unused, struct TextItemRec *rec)
{
    s32 size = rec->size;
    u32 style = rec->style;
    u8 width = size >> 8;
    u8 height = gTextBoxHeights[size & 0xFF];
    u16 flags;

    flags = ((style << 2) & 0x800) | (((style - 0x80) << 1) & 0x300) | ((style << 1) & 0xC0) | (style & 0x1F);
    text_box_open(text, rec->slot, rec->x, rec->y, width, height, rec->a6, flags, rec->sound, rec->langTable);
    return 1;
}

/* Script command: draws a text; rec->style holds the draw flags. */
u32 cmd_text_box_raw(void *ctx, struct TextLayer *text, void *unused, struct TextItemRec *rec)
{
    text_box_open(text, rec->slot, rec->x, rec->y, (u8)(rec->size >> 8), (u8)rec->size, rec->a6,
                  (u16)rec->style, rec->sound, rec->langTable);
    return 1;
}

/* Script command: waits *count frames. */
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

/* Script command: jumps to record[1]. With record[0] == 1 it is a call: cmd_return returns from it. */
u32 cmd_branch_or_call(void *ctx, struct ScriptThread *thread, u32 *record)
{
    if (record[0] == 1)
    {
        thread->returnPc = thread->pc;
    }
    thread->pc = record[1];
    return 1;
}

/* Script command: returns from a call, or ends the script. */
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

/* Script command: ends the script. */
u32 cmd_end(void *ctx, struct ScriptThread *thread)
{
    thread->end = thread->pc;
    thread->returnPc = 0;
    return 1;
}

/* Runs one frame of the room's objects: first the script of each, then their tweens and what moves them: a scripted
   motion, their behaviour (ai.state) or, while the script waits for it, the camera. */
void field_script_update_objects(struct ScriptTask *owner)
{
    struct Room *room;
    s16 count;
    s16 i;
    struct FieldObj *obj;
    struct FieldObj *moved;
    struct FieldObj *scripted;
    struct ScriptThread *thread;
    u32 done;
    u32 cmdArgs[13];
    struct FieldObj **entry;
    struct FieldObj *actor;

    room = SCRIPT_ROOM(owner);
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
        done = field_script_next_command(owner, scripted, thread);
        while (done == 0)
        {
            script_fetch_command(thread, cmdArgs, gGameVars, gFieldScript->vars, gGameVars->roomFlags,
                                 (u32 *)done);
            if ((u8)field_script_run_command(owner, scripted, thread, cmdArgs) == 0)
                break;
            done = field_script_next_command(owner, scripted, thread);
        }
    }

    i = SCRIPT_ROOM(owner)->entryCount;
    entry = SCRIPT_ROOM(owner)->entries;
    for (; i > 0; i--, entry++)
    {
        moved = *entry;
        thread = &moved->ai.thread;
        obj_step_tweens(moved);
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_WAIT_MOTION)) &&
            !(thread->flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)))
        {
            if (!(*entry)->disabled)
                obj_step_move(*entry, SCRIPT_ROOM(owner)->entries);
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
                actor->ai.state(SCRIPT_ROOM(owner), actor);
            }
        }
        else if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            if (!(*entry)->disabled)
                room_step_scroll(SCRIPT_ROOM(owner));
        }
    }
}

/* Counts how often the animation the thread waits for has played. After the last time the object stops waiting: it
 * goes back to state 0 (FIELD_SCRIPT_THEN_IDLE) or to the animation it had. */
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

/* Starts script `pc` on a thread that is free. mode: 0 the room's thread, 1 thread 3, 2 the first event thread, or,
 * when that is busy, 3 the second (only if eventsOverlap is set), 4 the thread of obj, any other: the first free one
 * of obj's, the event threads, thread 3 and the room's. */
void field_script_start_on_free(struct ScriptTask *owner, struct FieldObj *obj, u8 mode, u32 pc)
{
    struct ScriptThread *thread;

    switch (mode)
    {
    case 4:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
            thread_start_script(owner->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 2:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (SCRIPT_THREAD_IDLE(thread))
        {
            struct Room *room;

            thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
            room = SCRIPT_ROOM(owner);
            if (room->entries[0]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~1;
                room->entries[0]->stoppedByObjs = 0;
            }
            if (room->entries[1]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~2;
                room->entries[1]->stoppedByObjs = 0;
            }
            if (!gFieldScript->keysSet)
                room_block_keys(SCRIPT_ROOM(owner), 0x3FF);
            break;
        }
        /* fall through */
    case 3:
    {
        struct FieldScriptState *state = gFieldScript;

        thread = &state->threads[FIELD_THREAD_EVENT_2];
        if (SCRIPT_THREAD_IDLE(thread) && state->eventsOverlap)
            thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    }
    case 0:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        if (SCRIPT_THREAD_IDLE(thread))
            thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 1:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        if (SCRIPT_THREAD_IDLE(thread))
            thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    default:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
        {
            thread_start_script(owner->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
            break;
        }
        {
            struct FieldScriptState *state = gFieldScript;

            thread = &state->threads[FIELD_THREAD_EVENT_1];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                struct Room *room;

                thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                room = SCRIPT_ROOM(owner);
                if (room->entries[0]->stoppedByObjs)
                {
                    gFieldScript->brosMarked &= ~1;
                    room->entries[0]->stoppedByObjs = 0;
                }
                if (room->entries[1]->stoppedByObjs)
                {
                    gFieldScript->brosMarked &= ~2;
                    room->entries[1]->stoppedByObjs = 0;
                }
                if (!gFieldScript->keysSet)
                    room_block_keys(SCRIPT_ROOM(owner), 0x3FF);
                break;
            }
            thread = &state->threads[FIELD_THREAD_EVENT_2];
            if (SCRIPT_THREAD_IDLE(thread) && state->eventsOverlap)
            {
                thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                break;
            }
        }
        {
            struct FieldScriptState *state = gFieldScript;

            thread = &state->threads[FIELD_THREAD_SIDE];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                break;
            }
            thread = &state->threads[FIELD_THREAD_ROOM];
            if (SCRIPT_THREAD_IDLE(thread))
                thread_start_script(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        }
        break;
    }
}

/* Ends the thread's script when it has reached its end: lets the thread that called it and the object that waited
 * for it go on, then takes the queued script. Without one the thread stops, and the bros and keys are freed again.
 * obj is the object it belongs to, NULL for the threads of gFieldScript. Returns whether the thread is done for this
 * frame. */
u8 field_script_next_command(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread)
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
            caller = &(*(SCRIPT_ROOM(owner)->entries + (id - FIELD_THREAD_OBJECT)))->ai.thread;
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
            held = *(SCRIPT_ROOM(owner)->entries + es->heldObj[n]);
            held->ai.thread.flags &= ~SCRIPT_SUSPENDED;
            held->prev.heading = es->heldHeading[n];
            held->heading = es->heldHeading[n];
            if (held->unk20C_4 || held->state == 3 || held->state == 4)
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
        struct Room *room = SCRIPT_ROOM(owner);

        {
            struct FieldObj *bro = *(room->entries + 0);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (cur & ~gFieldScript->brosMarked);
        }

        {
            struct FieldObj *bro = *(room->entries + 1);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (~gFieldScript->brosMarked >> 1 & cur);
        }
    }
    if (!gFieldScript->keysSet)
    {
        if (gFieldScript->curThread == FIELD_THREAD_EVENT_1)
            room_block_keys(SCRIPT_ROOM(owner), 0);
    }
    else if (!gFieldScript->keysForAll && gFieldScript->keysThread == gFieldScript->curThread)
    {
        room_block_keys(SCRIPT_ROOM(owner), gFieldScript->keys[0]);
        gFieldScript->keysSet = gFieldScript->keysForAll = gFieldScript->keys[0] != 0;
        gFieldScript->keysThread = 0;
    }
    return 1;
}

struct Room;

struct FieldObj;

u32 field_script_run_command(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                             u32 *args)
{
    u8 noOffset = 0;

    switch (thread->command)
    {
    case CMD_END:
        return (s8)cmd_end(owner->ctx, thread);
    case CMD_RETURN:
        return (s8)cmd_return(owner->ctx, thread);
    case CMD_BRANCH_OR_CALL:
        return (s8)cmd_branch_or_call(owner->ctx, thread, args);
    case CMD_WAIT:
        return (s8)cmd_wait(owner->ctx, thread, args);
    case CMD_START_SCRIPT:
        return cmd_start_object_script(owner, ent, thread, args, gFieldScript->curThread);
    case CMD_PAUSE_SCRIPT:
        return cmd_pause_object_script(owner, thread, args);
    case CMD_WAIT_SCRIPT:
        return cmd_wait_object_script(owner, ent, thread, args, gFieldScript->curThread,
                                      SCRIPT_ROOM(owner)->entryCount);
    case CMD_STOP_SCRIPT:
        return cmd_stop_object_script(owner, thread, args);
    case CMD_ALLOW_SECOND_EVENT:
        return cmd_allow_second_event(owner, thread, args);
    case CMD_START_THREAD:
        return cmd_start_thread(owner, thread, args);
    case CMD_STOP_THREAD:
        return cmd_stop_thread(owner, thread, args);
    case CMD_BRANCH_IF_THREAD_RUNS:
        return cmd_branch_if_thread_runs(owner, thread, args);
    case CMD_SET_VAR_THREAD_RUNS:
        return cmd_set_var_thread_runs(owner, thread, args, gFieldScript->vars);
    case CMD_MOVE_IN_DIRECTION:
        return cmd_move_in_direction(owner, ent, thread, args);
    case CMD_MOVE_TO:
        return cmd_move_to_entry(owner, ent, thread, args);
    case CMD_PLACE_AT:
        return cmd_place_at_entry(owner, ent, thread, args);
    case CMD_PLAY_ANIM:
        return (s8)cmd_play_anim(owner, ent, thread, args);
    case CMD_SHOW_ANIM:
        return cmd_show_anim(owner, ent, thread, args);
    case CMD_OTHER_PLAY_ANIM:
        return (s8)cmd_entry_play_anim(owner, thread, args);
    case CMD_OTHER_SHOW_ANIM:
        return cmd_entry_show_anim(owner, thread, args);
    case CMD_OTHER_SHOW_FRAME:
        return cmd_entry_show_frame(owner, thread, args);
    case CMD_TEXT_BOX_AT:
        return (s8)cmd_text_box_at(owner->ctx, gFieldText, thread, (struct TextItemRec *)args);
    case CMD_SPEECH_BOX:
        return cmd_show_speech_box(owner, thread, args);
    case CMD_TEXT_BOX:
        return (s8)cmd_text_box(owner->ctx, gFieldText, thread, args);
    case CMD_WAIT_TEXT:
        return (s8)cmd_wait_text(owner->ctx, gFieldText, thread, args);
    case CMD_CLOSE_TEXT:
        return (s8)cmd_close_text(owner->ctx, gFieldText, thread, args);
    case CMD_TEXT_PAUSE:
        return (s8)cmd_text_pause(owner->ctx, gFieldText, thread, args);
    case CMD_SET_CANCEL_CHOICE:
        return (s8)cmd_set_cancel_choice(owner->ctx, gFieldText, args);
    case CMD_SCROLL_TEXT:
        text_layer_scroll_start(gFieldText, args[0], args[1], args[2], args[3]);
        break;
    case CMD_MUSIC:
        return (s8)cmd_music(owner->ctx, thread, args);
    case CMD_MUSIC_WITH_VOLUME:
        return (s8)cmd_music_with_volume(owner->ctx, thread, args);
    case CMD_SOUND:
        return (s8)cmd_sound(owner->ctx, thread, args);
    case CMD_SET_SOUND_VOLUME:
        return (s8)cmd_set_sound_volume(owner->ctx, thread, args);
    case CMD_BRANCH_IF_TEXT_OPEN:
        return (s8)cmd_branch_if_text_open(owner->ctx, gFieldText, thread, args);
    case CMD_BRANCH_IF_CHOICE:
        return (s8)cmd_branch_if_choice(owner->ctx, thread, args);
    case CMD_SET_VAR_CHOICE:
        return (s8)cmd_set_var_choice(owner->ctx, thread, (s16 *)args, gFieldScript->vars);
    case CMD_HIDE_EMOTE:
        return (s8)cmd_hide_emote(owner->ctx, gFieldEmotes, thread, args);
    case CMD_SHOW_EMOTE:
        return cmd_show_emote(owner, thread, args);
    case CMD_WAIT_EMOTE:
        return (s8)cmd_wait_emote(owner->ctx, gFieldEmotes, thread, args);
    case CMD_SET_TIMER_TIME:
        return (s8)cmd_set_timer_time(owner->ctx, thread, args);
    case CMD_SET_TIMER_DIRECTION:
        return (s8)cmd_set_timer_direction(owner->ctx, thread, args);
    case CMD_SET_TIMER_POS:
        return (s8)cmd_set_timer_pos(owner->ctx, thread, args);
    case CMD_SCREEN_TIMER:
        return (s8)cmd_screen_timer(owner->ctx, thread, args);
    case CMD_SET_VAR_TIMER:
        return (s8)cmd_set_var_timer(owner->ctx, thread, args, gFieldScript->vars);
    case CMD_FADE:
        return cmd_fade_screen(owner, thread, args);
    case CMD_FADE_PALETTES:
        return cmd_fade_palettes(owner, thread, args);
    case CMD_FADE_PALETTES_TO_COLOUR:
        return cmd_fade_palettes_to_colour(owner, thread, args);
    case CMD_WAIT_FADE:
        return cmd_wait_fade(owner, thread);
    case CMD_CONTROL_FADE:
        return cmd_control_fade(owner, thread, args);
    case CMD_CHANGE_BRO_STATS:
        return (s8)cmd_change_bro_stats(owner->ctx, thread, args);
    case CMD_SET_BROS_ATTACK:
        return (s8)cmd_set_bros_attack(owner->ctx, thread, args);
    case CMD_SET_VAR_BRO_STAT:
        return (s8)cmd_set_var_bro_stat(owner->ctx, thread, args, gFieldScript->vars);
    case CMD_CHANGE_GOODS:
        return (s8)cmd_change_goods(owner->ctx, thread, args, gFieldScript->vars);
    case CMD_SET_VAR_GOODS:
        return (s8)cmd_set_var_goods(owner->ctx, thread, args, gFieldScript->vars);
    case CMD_SET_VAR:
        return (s8)cmd_set_var(owner->ctx, thread, (struct BinaryOpArgs *)args, gFieldScript->vars,
                               gGameVars->roomFlags, NULL);
    case CMD_PRESS_KEYS:
        return (s8)cmd_press_keys(owner->ctx, thread, args);
    case CMD_SET_VAR_KEYS:
        return (s8)cmd_set_var_keys(owner->ctx, thread, (struct KeyGroupRecord *)args, gFieldScript->vars);
    case CMD_SET_VAR_KEYS_FIRED:
        return (s8)cmd_set_var_keys_fired(owner->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);
    case CMD_BRANCH_IF_KEYS:
        return (s8)cmd_branch_if_keys(owner->ctx, thread, (struct KeyMatchRecord *)args);
    case CMD_BRANCH_IF_KEYS_FIRED:
        return (s8)cmd_branch_if_keys_fired(owner->ctx, thread, (struct KeyMatchRecord *)args);
    case CMD_TURN_DPAD:
        return (s8)cmd_turn_dpad(owner->ctx, thread, (u8 *)args);
    case CMD_SET_KEY_SOUNDS:
        return (s8)cmd_set_key_sounds(owner->ctx, thread, (u16 *)args);
    case CMD_BRANCH_IF:
        return (s8)cmd_branch_if(owner->ctx, thread, (struct CmpMatchRecord *)args);
    case CMD_SET_VAR_RANDOM:
        return (s8)cmd_set_var_random(owner->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);
    case CMD_BRANCH_RANDOM:
        return (s8)cmd_branch_random(owner->ctx, thread, args);
    case CMD_LOOP_START:
        return (s8)cmd_loop_start(owner->ctx, thread, args);
    case CMD_SWITCH:
        return (s8)cmd_switch(owner->ctx, thread, args);
    case CMD_LOOP_LEAVE:
        return (s8)cmd_loop_leave(owner->ctx, thread);
    case CMD_LOOP_NEXT:
        return (s8)cmd_loop_next(owner->ctx, thread, (struct CounterRec *)args);
    case CMD_CASE:
        return (s8)cmd_case(owner->ctx, thread, (struct CmpRecord *)args);
    case CMD_SYSTEM:
        return (s8)cmd_system(owner->ctx, thread, args);
    case CMD_RUMBLE:
        return (s8)cmd_rumble(owner->ctx, thread, args);
    case CMD_SET_VAR_LANGUAGE:
        return (s8)cmd_set_var_language(owner->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);
    case CMD_BRANCH_IF_LAST_SCRIPT:
        return cmd_branch_if_last_script(owner, thread, args);
    case CMD_BRANCH:
        return cmd_branch(owner, thread, args);
    case FIELD_CMD_SET_OBJECT_FLAG:
        return cmd_set_object_flag(owner, ent, thread, args);
    case FIELD_CMD_SET_OBJECT_VALUE:
        return cmd_set_object_value(owner, ent, thread, args);
    case FIELD_CMD_ENTRY_SET_FLAG:
        return cmd_entry_set_flag(owner, thread, args);
    case FIELD_CMD_ENTRY_SET_VALUE:
        return cmd_entry_set_value(owner, thread, args);
    case FIELD_CMD_SET_MOVE_STOPS:
        return cmd_set_move_stops(owner, ent, thread, args);
    case FIELD_CMD_SET_PALETTE_SLOT:
        return cmd_set_palette_slot(owner, ent, thread, args);
    case FIELD_CMD_FLIP_OBJECT:
        return cmd_flip_object(owner, ent, thread, args);
    case FIELD_CMD_SET_BOX_SIZE:
        obj_set_box_size(ent, args[0], args[1], args[3], args[2]);
        break;
    case FIELD_CMD_USE_UP_BLOCK:
        return cmd_use_up_block(owner, ent, thread, args);
    case FIELD_CMD_SHOW_POPUP:
    {
        struct Room *room = SCRIPT_ROOM(owner);

        room_show_popup_above(room, room->entries[args[0]], args[1], (u8)(args[2] != 0), args[3], noOffset);
        break;
    }
    case FIELD_CMD_SET_PRIORITY:
        obj_set_priority(ent, args[0], args[1]);
        break;
    case FIELD_CMD_SET_AUTO_PRIORITY:
        obj_set_auto_priority(ent);
        break;
    case FIELD_CMD_REPLACE_PALETTE:
        room_replace_palette((s32)SCRIPT_ROOM(owner), 0, args[0], args[1]);
        break;
    case FIELD_CMD_RESTORE_SPRITE:
        obj_undo_override_0(ent);
        break;
    case FIELD_CMD_SET_STATE:
        obj_set_state(ent, args[0]);
        break;
    case FIELD_CMD_SET_LEADER:
        return cmd_set_leader(owner, thread, args);
    case FIELD_CMD_SET_CAMERA_TARGET:
        return cmd_set_camera_target(owner, thread, args);
    case FIELD_CMD_PLAY_SPRITE_ANIM:
        return (s8)cmd_play_sprite_anim(owner, ent, thread, args);
    case FIELD_CMD_SHOW_SPRITE_ANIM:
        return cmd_show_sprite_anim(owner, ent, thread, args);
    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM:
        return (s8)cmd_entry_play_sprite_anim(owner, thread, (struct ListEntryArgs *)args);
    case FIELD_CMD_ENTRY_SHOW_SPRITE_ANIM:
        return cmd_entry_show_sprite_anim(owner, thread, args);
    case FIELD_CMD_ENTRY_RESTORE_SPRITE:
        return cmd_entry_restore_sprite(owner, thread, args);
    case FIELD_CMD_ENTRY_SET_STATE:
        return cmd_entry_set_state(owner, thread, args);
    case FIELD_CMD_PLAY_ANIM_THEN_IDLE:
        return (s8)cmd_play_anim_then_idle(owner, ent, thread, args);
    case FIELD_CMD_ENTRY_PLAY_ANIM_THEN_IDLE:
        return (s8)cmd_entry_play_anim_then_idle(owner, thread, args);
    case FIELD_CMD_PLAY_SPRITE_ANIM_THEN_IDLE:
        return (s8)cmd_play_sprite_anim_then_idle(owner, ent, thread, (struct ObjStateArgs *)args);
    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM_THEN_IDLE:
        return (s8)cmd_entry_play_sprite_anim_then_idle(owner, thread, (struct ListObjArgs *)args);
    case FIELD_CMD_SET_PARTY_SPRITE:
        return cmd_set_party_sprite(owner, thread, args);
    case FIELD_CMD_LOAD_SPRITE:
        return cmd_load_sprite(owner, ent, thread, (u16 *)args);
    case FIELD_CMD_CONTROL_SPRITE:
        return cmd_control_sprite(owner, ent, thread, args);
    case FIELD_CMD_ENTRY_LOAD_SPRITE:
        return cmd_entry_load_sprite(owner, thread, args);
    case FIELD_CMD_ENTRY_CONTROL_SPRITE:
        return cmd_entry_control_sprite(owner, thread, args);
    case FIELD_CMD_ALLOW_KEYS:
        return cmd_allow_keys(owner, ent, thread, args);
    case FIELD_CMD_BRANCH_IF_ENTRY:
        return cmd_branch_if_entry(owner, thread, args);
    case FIELD_CMD_MOVE_OBJECT:
        return cmd_move_object(owner, ent, thread, args);
    case FIELD_CMD_SWING_TO_POINT:
        return cmd_swing_to_point(owner, ent, thread, (struct MoveTowardArgs *)args);
    case FIELD_CMD_SWING_TO_ENTRY:
        return cmd_swing_to_entry(owner, ent, thread, (struct MoveToSlotArgs *)args);
    case FIELD_CMD_PLACE_AT_POINT:
        return cmd_place_at_point(owner, ent, thread, args);
    case FIELD_CMD_MOVE_BESIDE_ENTRY:
        return cmd_move_beside_entry(owner, ent, thread, args);
    case FIELD_CMD_JUMP:
        return cmd_jump(owner, ent, thread, args);
    case FIELD_CMD_BRANCH_IF_JUMPING:
        return cmd_branch_if_jumping(owner, ent, thread, args);
    case FIELD_CMD_BRANCH_IF_ENTRY_JUMPING:
        return cmd_branch_if_entry_jumping(owner, thread, args);
    case FIELD_CMD_TURN_OBJECT:
        return cmd_turn_object(owner, ent, thread, args);
    case FIELD_CMD_TWEEN_SCALE:
        return cmd_tween_scale(owner, ent, thread, args);
    case FIELD_CMD_TWEEN_ROTATION:
        return cmd_tween_rotation(owner, ent, thread, args);
    case FIELD_CMD_CONTROL_TWEENS:
        return cmd_control_tweens(owner, ent, thread, args);
    case FIELD_CMD_SET_WANDER_AREA:
        return cmd_set_wander_area(owner, ent, thread, args);
    case FIELD_CMD_SET_PATH_POINT:
        return cmd_set_path_point(owner, ent, thread, (struct Track *)args);
    case FIELD_CMD_SET_WANDER_LENGTHS:
        return cmd_set_wander_lengths(owner, ent, thread, args);
    case FIELD_CMD_SET_ORBIT_SECTORS:
        return cmd_set_orbit_sectors(owner, ent, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR_VALUE:
        return cmd_set_behaviour_value(owner, ent, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR_VALUES:
        return cmd_set_behaviour_values(owner, ent, thread, args);
    case FIELD_CMD_SET_MOVE_POINTS:
        return cmd_set_move_points(owner, ent, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR:
        return cmd_set_behaviour(owner, ent, thread, args);
    case FIELD_CMD_SET_BEHAVIOUR_AND_SENSOR:
        return cmd_set_behaviour_and_sensor(owner, ent, thread, args);
    case FIELD_CMD_CHANGE_ROOM_CELLS:
        return cmd_change_room_cells(owner, thread, (struct ChangeRoomArgs *)args);
    case FIELD_CMD_CHANGE_ROOM:
        return cmd_change_room(owner, thread, (struct ChangeRoomArgs *)args);
    case FIELD_CMD_SCROLL_CAMERA:
        return cmd_scroll_camera(owner, thread, args);
    case FIELD_CMD_SCROLL_TO_ENTRY:
        return cmd_scroll_to_entry(owner, thread, (struct Track *)args);
    case FIELD_CMD_SET_LAYER_SPEEDS:
        return cmd_set_layer_speeds(owner, thread, args);
    case FIELD_CMD_SCROLL_TO_LEADER:
        return cmd_scroll_to_leader(owner, thread, args);
    case FIELD_CMD_START_MOTION:
        return cmd_start_motion(owner, ent, thread, args);
    case FIELD_CMD_WAIT_MOTION:
        return cmd_wait_motion(owner, ent, thread);
    case FIELD_CMD_CHANGE_MAP:
        return cmd_change_map(owner, thread, (u16 *)args);
    case FIELD_CMD_START_MAP_ANIMATION:
        return cmd_start_map_animation(owner, thread, (u16 *)args);
    case FIELD_CMD_START_MAP_PALETTE_ANIM:
        return cmd_start_map_palette_anim(owner, thread, (u8 *)args);
    case FIELD_CMD_STOP_MAP_PALETTE_ANIM:
        return cmd_stop_map_palette_anim(owner, thread, (u8 *)args);
    case FIELD_CMD_START_SHAKE:
        return cmd_start_shake(owner, thread, args);
    case FIELD_CMD_STOP_SHAKE:
        return cmd_stop_shake(owner, thread, args);
    case FIELD_CMD_WAIT_SHAKE:
        return cmd_wait_shake(owner, thread, args);
    case FIELD_CMD_SET_MAP_CHANGE_FLAG:
        return cmd_set_map_change_flag(owner, thread, args);
    case FIELD_CMD_SET_CAMERA_CENTERED:
        return cmd_set_camera_centered(owner, thread, args);
    case FIELD_CMD_START_BATTLE:
    {
        struct Room *room = SCRIPT_ROOM(owner);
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
        room_request_minigame(SCRIPT_ROOM(owner), args[0]);
        return 0;
    case FIELD_CMD_OPEN_MAP:
        room_request_map(SCRIPT_ROOM(owner));
        return 0;
    case FIELD_CMD_OPEN_MENU:
        return cmd_open_menu(owner, thread, args);
    case FIELD_CMD_END_GAME:
        return cmd_end_game(owner, thread, args);
    case FIELD_CMD_BRANCH_IF_INVENTORY_EMPTY:
        return cmd_branch_if_inventory_empty(owner, thread, args);
    case FIELD_CMD_OPEN_SHOP:
        room_request_shop(SCRIPT_ROOM(owner), args[0], args[1]);
        return 0;
    case FIELD_CMD_ALLOW_SWITCH:
        return cmd_allow_switch(owner, thread, args);
    case FIELD_CMD_BROS_FORMATION:
        return cmd_bros_formation(owner, thread, args);
    case FIELD_CMD_WAIT_BROS_TOGETHER:
        return cmd_wait_bros_together(owner, thread, args);
    case FIELD_CMD_PAIR_LAND_ON_ENTRY:
        return cmd_pair_land_on_entry(owner, thread, args);
    case FIELD_CMD_CONTROL_PAIR:
        return cmd_control_pair(owner, thread, args);
    case FIELD_CMD_SET_PAIR_MOVE:
        return cmd_set_pair_move(owner, thread, args);
    case FIELD_CMD_BRANCH_IF_BROS_ALIAS:
    case FIELD_CMD_BRANCH_IF_BROS:
        return cmd_branch_if_bros(owner, thread, args);
    case FIELD_CMD_ROOM_DISPLAY:
        return cmd_room_display(owner, thread, args);
    case FIELD_CMD_WAIT_ROOM_TRANSITION:
        return cmd_wait_room_transition(owner, thread);
    case FIELD_CMD_SET_RECORD_DONE:
        return cmd_set_record_done(owner, thread, args);
    case FIELD_CMD_SELECT_BUTTON:
        bro_select_button(SCRIPT_ROOM(owner), args[0], args[1]);
        break;
    case FIELD_CMD_FORCE_ICONS:
        SCRIPT_ROOM(owner)->iconsForce = args[0];
        break;
    case FIELD_CMD_END_PAIR_MOVE:
        bros_end_pair_move(SCRIPT_ROOM(owner), args[0], 0);
        break;
    case FIELD_CMD_END_PAIR_MOVE_UNSTUCK:
        bros_end_pair_move_unstuck(SCRIPT_ROOM(owner), args[0]);
        break;
    case FIELD_CMD_WAIT_BROS_ACTION:
        return cmd_wait_bros_action(owner, thread);
    case FIELD_CMD_SET_ENTITY_OR_ROOM_FLAG:
        return cmd_set_entity_or_room_flag(owner, thread, args);
    case FIELD_CMD_UPDATE_ENEMIES:
        return cmd_update_enemies(owner, thread, args);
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
        return cmd_set_var_room_value(owner, thread, args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_ENTITY_PROPERTY:
        return cmd_set_var_entity_property(owner, thread, (struct EntityPropCmd *)args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_DIRECTION:
        return cmd_set_var_direction(owner, thread, (struct VarDirCmd *)args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_MAP_CELL:
        return cmd_set_var_map_cell(owner, thread, args, gFieldScript->vars);
    case FIELD_CMD_SET_VAR_CONTACT_KEYS:
        return cmd_set_var_contact_keys(owner, thread, args, gFieldScript->vars);
    case FIELD_CMD_SET_WATCH_OBJECT:
        return cmd_set_watch_object(owner, thread, args);
    case FIELD_CMD_SET_WATCH_RECT:
        return cmd_set_watch_rect(owner, thread, args);
    case FIELD_CMD_SET_WATCH_BOX:
        return cmd_set_watch_box(owner, thread, args);
    case FIELD_CMD_START_WATCH:
        return cmd_start_watch(owner, ent, thread, args);
    case FIELD_CMD_STOP_WATCH:
        return cmd_stop_watch(owner, ent, thread, args);
    case FIELD_CMD_BRANCH_IF_CONDITION:
        return cmd_branch_if_condition(owner, ent, thread, args);
    }
    return 1;
}

/* Script command: starts the script args[2] on entry args[1] of the room, or the commands from here to args[2], which
 * this thread then skips. args[0]: bit 0 set means this thread waits for it, bit 1 that args[2] is a script of its
 * own, bit 2 that it is queued behind the one the object runs instead of replacing it. */
s8 cmd_start_object_script(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *rec,
                           u32 *args, u8 cur)
{
    struct FieldObj *obj = *(SCRIPT_ROOM(owner)->entries + args[1]);
    struct ScriptThread *thread = &obj->ai.thread;
    u32 flags = SCRIPT_RUNNING;
    u8 idle;

    if (ent != NULL)
        cur = ent->index + FIELD_THREAD_OBJECT;
    if (args[0] & 1)
    {
        rec->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }
    switch (args[0])
    {
    case 0:
    case 1:
        if (thread->flags & SCRIPT_WAIT_MOVE)
            obj_end_move(obj);
        if (thread->flags & SCRIPT_WAIT_MOTION)
            obj_end_jump(obj);
        if (thread->flags & SCRIPT_WAIT_ANIM)
            obj_undo_override_0(obj);
        thread_start_script(owner->ctx, thread, rec->pc, args[2], flags, cur);
        rec->pc = args[2];
        break;
    case 2:
    case 3:
        if (thread->flags & SCRIPT_WAIT_MOVE)
            obj_end_move(obj);
        if (thread->flags & SCRIPT_WAIT_MOTION)
            obj_end_jump(obj);
        if (thread->flags & SCRIPT_WAIT_ANIM)
            obj_undo_override_0(obj);
        thread_start_script(owner->ctx, thread, args[2], 0, flags, cur);
        break;
    case 4:
    case 5:
        idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            if (thread->flags & SCRIPT_WAIT_MOVE)
                obj_end_move(obj);
            if (thread->flags & SCRIPT_WAIT_MOTION)
                obj_end_jump(obj);
            if (thread->flags & SCRIPT_WAIT_ANIM)
                obj_undo_override_0(obj);
            thread_start_script(owner->ctx, thread, rec->pc, args[2], flags, cur);
        }
        else
            thread_queue_script(owner->ctx, thread, rec->pc, args[2], flags, cur);
        rec->pc = args[2];
        break;
    case 6:
    case 7:
        idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            if (thread->flags & SCRIPT_WAIT_MOVE)
                obj_end_move(obj);
            if (thread->flags & SCRIPT_WAIT_MOTION)
                obj_end_jump(obj);
            if (thread->flags & SCRIPT_WAIT_ANIM)
                obj_undo_override_0(obj);
            thread_start_script(owner->ctx, thread, args[2], 0, flags, cur);
        }
        else
            thread_queue_script(owner->ctx, thread, args[2], 0, flags, cur);
        break;
    }
    return !(rec->flags & SCRIPT_PAUSED);
}
