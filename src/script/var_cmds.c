/* Script commands on variables, conditions and party values, script object counters and
 * parameters, and the object command dispatch. */

#include "global.h"
#include "struct/flags8.h"
#include "struct/room.h"
#include "struct/party.h"
#include "struct/lo3_bits.h"
#include "struct/sprite_mode_bits.h"
#include "struct/sys.h"
#include "struct/scene_bits20_a.h"
#include "struct/script.h"
#include "structs.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/obj_tweens.h"
#include "scene/scene_modes.h"
#include "script/party_rewards.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "stack_arg.h"
#include "field/obj_motion.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "hero/hero_follow.h"
#include "scene/scene_obj_state.h"
#include "script/entity_cmds.h"
#include "script/object_cmds.h"
#include "system/mt19937.h"
#include "system/ram_routines.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"
#include "effect/effect_state.h"
#include "field/obj_flags.h"
#include "text/text_box.h"
#include "struct/bro_stats.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

struct CmpRecord
{
    u8 op;
    u8 filler1[3];
    u32 a;
    u32 value;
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
    s16 index;
    u8 filler2[2];
    u32 word4;
};

struct TextItemRec
{
    u8 byte0;
    u8 filler1[3];
    s16 half4;
    u8 filler6[2];
    s16 half8;
    s32 wordC;
    u16 half10;
    u8 filler12[2];
    u16 half14;
    u8 filler16[2];
    u8 byte18;
    u8 filler19[3];
    u32 word1C;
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

/* Operators of the script's conditions (compare_op): true when `a OP b` holds. 6 and 7 are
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
   of 6-bit set i / 3. The three sets lie just before the open0-2/done0-2 sets of BroAttackFlags
   (struct/bro_attack_flags.h), which use the same index layout. */
u32 set_obj_flag(void *ctx, void *unused, u32 *args)
{
    struct
    {
        u8 filler0[7];
        u8 low2 : 2;
        u8 set0 : 6;
        u16 set1 : 6;
        u16 set2 : 6;
    } *hero;

    u16 clear;
    s32 index;
    s16 flag;
    u16 bitInSet;
    u32 bits;
    if ((*(args++)) == 0)
    {
        hero = (void *)gParty;
        clear = *(args++);
        index = (u16)*args;
        if ((s16)index > 8)
        {
            hero = (void *)(((u8 *)hero) + 0x3C); /* Luigi's record */
            index = (s16)index - 9;
            index = (u16)index;
        }
        flag = index;
        if (flag <= 2)
        {
            if (clear)
            {
                hero->set0 &= ~(1 << flag);
            }
            else
            {
                bits = hero->set0;
                bits |= 1 << flag;
                hero->set0 = bits;
            }
        }
        else if (flag <= 5)
        {
            bitInSet = flag - 3;
            if (clear)
                hero->set1 &= ~(1 << ((s16)bitInSet));
            else
                hero->set1 |= 1 << ((s16)bitInSet);
        }
        else
        {
            bitInSet = flag - 6;
            if (clear)
                hero->set2 &= ~(1 << ((s16)bitInSet));
            else
                hero->set2 |= 1 << ((s16)bitInSet);
        }
    }
    return 1;
}

/* Script command: changes a party value and stores whether it succeeded in script variable
 * var_id (when var_id >= 0). op 0 is an item or stat (group from the high bits of sel,
 * index from the low 7 bits) and op 1 is money (u16 at gParty+0x88, capped at 9999).
 * op 2 is a flag bit in gParty+0xB2. Each op has an add/set and a subtract/clear variant. */
u32 cmd_update_and_store(void *ctx, struct ScriptThread *thread, s32 *cmd, u32 *vars)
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
            field = &gParty->gearCCount[sel & 0x7F];
            break;
        case 1:
            field = &gParty->gearCount[sel & 0x7F];
            break;
        case 3:
            field = &gParty->items[sel & 0x7F];
            break;
        case 2:
            field = &gParty->pieces[sel & 0x7F];
            break;
        case 5:
            field = &gParty->gear8Count[sel & 0x7F];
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
            give_reward(sel >> 7, sel & 0x7F, delta);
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
        field = &gParty->flagBits[(cmd[0] & 0x7F) / 8];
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
u32 cmd_read_store(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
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
            value = ((u8 *)gParty)[0xBA + (*args & 0x7F)];
            break;
        case 1:
            value = ((u8 *)gParty)[0xF2 + (*args & 0x7F)];
            break;
        case 3:
            value = ((u8 *)gParty)[0x8A + (*args & 0x7F)];
            break;
        case 2:
            value = ((u8 *)gParty)[0xAA + (*args & 0x7F)];
            break;
        case 5:
            value = ((u8 *)gParty)[0x12A + (*args & 0x7F)];
            break;
        case 4:
        {
            s32 item = *args;
            s32 rounded;
            u32 flagByte;

            /* bit (item % 8) of byte (item & 0x7F) / 8 */
            flagByte = ((u8 *)gParty)[0xB2 + ((item & 0x7F) >> 3)];
            rounded = item;
            if (item < 0)
            {
                rounded = item + 7;
            }
            value = ((s32)flagByte >> (item - ((rounded >> 3) << 3))) & 1;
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

struct CounterRec
{
    u32 word0;
    u8 op4;
    u8 filler5[3];
    u32 cmp8;
    u32 value;
};

/* Runs one counter record of a script object. The counter (4 bytes at +0x54 of the slot picked by countA6)
 * is stepped by the record's mode (3/4 before the test, 1/2 after it) and compared with the record's
 * operand. A true test sets the object's word0 to the record's value; the 0x10 and 0x18 flags then pop the
 * counter index, and a false test with the 0x18 flag does too. */
u32 counter_step_and_branch(void *ctx, struct ScriptThread *thread, struct CounterRec *rec)
{
    u8 *counterIdx = &thread->loopDepth;
    u8 *slot;
    u32 *counter;
    u32 mode;
    u32 cmpResult;

    slot = (u8 *)thread + (*counterIdx << 2);
    slot += 0x54;
    counter = (u32 *)slot;
    mode = rec->word0 & ~0x18;
    mode = (u8)mode;

    if (mode == 3)
    {
        *counter = *counter + 1;
    }
    else if (mode == 4)
    {
        *counter = *counter - 1;
    }
    cmpResult = (u8)compare_op(ctx, rec->op4, rec->cmp8, *counter);
    if (cmpResult != 0)
    {
        thread->pc = rec->value;
        if ((rec->word0 & 0x18) == 0x10)
        {
            (*counterIdx)--;
            *counter = 0;
            return 1;
        }
    }
    else if ((rec->word0 & 0x18) == 0x18)
    {
        (*counterIdx)--;
        *counter = cmpResult;
        return 1;
    }
    if (mode == 1)
    {
        *counter = *counter + 1;
    }
    else if (mode == 2)
    {
        *counter = *counter - 1;
    }
    return 1;
}

/* Stores the first parameter set in script object obj: word8, wordC, halfA2 and byteA5. */
void set_obj_params_a(void *ctx, struct ScriptThread *obj, u32 word8, u32 wordC, u16 halfA2, u8 byteA5)
{
    obj->nextPc = word8;
    obj->nextEnd = wordC;
    obj->nextFlags = halfA2;
    obj->nextCaller = byteA5;
}

/* Stores a new parameter set in script object obj: word0 and word4 (the object word0 names and its
 * second word), clears word10, and sets halfA0 and byteA4. */
void set_obj_params_b(void *ctx, struct ScriptThread *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4)
{
    obj->pc = word0;
    obj->end = word4;
    obj->returnPc = 0;
    obj->flags = halfA0;
    obj->caller = byteA4;
}

/* Clears obj's wordC, word8, byteA5 and halfA2. When obj's halfA0 bit 3 is set, it also clears bit 2
 * of linked, the object that obj's word0 points to. */
void clear_obj_fields(void *ctx, struct ScriptThread *obj, struct ScriptThread *linked)
{
    if ((obj->flags & 8) != 0)
    {
        linked->flags &= 0xFFFB;
    }
    obj->nextEnd = 0;
    obj->nextPc = 0;
    obj->nextCaller = 0;
    obj->nextFlags = 0;
}

/* Resets script object obj's first parameter set: clear_obj_fields (which also clears bit 2 of the
 * object `first` points at when obj's bit 3 is set), then set_obj_params_a stores first, second,
 * the u16 at 0xA2 and the byte at 0xA5. */
void reset_obj_params_a(void *ctx, struct ScriptThread *obj, u32 first, u32 second, u16 halfA2Value,
                        u8 byteA5Value)
{
    clear_obj_fields(ctx, obj, (struct ScriptThread *)first);
    set_obj_params_a(ctx, obj, first, second, halfA2Value, byteA5Value);
}

/* Resets obj's parameters for a new use: clear_obj_fields first (it may clear bit 2 of halfA0 in
 * the object word0 points to), then set_obj_params_b stores word0, word4, halfA0 and byteA4. */
void reset_obj_params_b(void *ctx, struct ScriptThread *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4)
{
    clear_obj_fields(ctx, obj, (struct ScriptThread *)word0);
    set_obj_params_b(ctx, obj, word0, word4, halfA0, byteA4);
}

struct FlagRecBits
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 b6 : 1;
    u8 b7 : 1;
    u8 lo1 : 1;
    u8 mode : 2;
    u8 hi5 : 5;
};

/* Sets the script record's wait state for one object. Toggles the record's flip bit (b6) with flip, then:
   a nonzero wait makes the script wait on the object (its word9C holds wait, halfA0 gets the animation-wait
   bit 0x20, mode 1); zero clears the wait (mode 0). Returns 1 when nothing is left to wait for. */
u8 flags_vars_set_obj_state(void *ctx, struct ScriptThread *obj, struct Sprite *sub, u8 wait, u8 flip)
{
    struct FlagRecBits *rec = (struct FlagRecBits *)sub;
    u8 prevFlip = rec->b6;

    rec->b6 = prevFlip ^ flip;
    if (wait != 0)
    {
        obj->waitTimer = wait;
        obj->flags |= 0x20;
        rec->mode = 1;
    }
    else
    {
        rec->mode = 0;
    }
    return wait == 0;
}

/* Which of the 8 headings (0..7, 45 degrees each) points from (from_x, from_y) to (to_x, to_y).
 * The offset is scaled down until it fits in 15 bits, then atan2_angle gives the angle.
 * `root` is not used here. */
u32 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y)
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
    if (t < 0)
        t += 0x1F;
    return (t >> 5) & 7;
}

/* Turns a script command's direction and distance (args[0], args[1]) into an X/Y/Z offset:
   directions 0-7 go clockwise from -Y (0 = -Y, 2 = +X, 4 = +Y, 6 = -X, odd ones diagonal),
   8 is +Z and 9 is -Z. A nonzero args[2] scales the offset by 16. ctx isn't used. */
void unpack_stream_values(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ)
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

/* Counts the script object's word at 0x9C down one step. When it reaches zero, clears flag 0x10 in the
   halfword at 0xA0. */
void tick_obj_timer(void *ctx, struct ScriptThread *thread)
{
    s32 t = thread->waitTimer - 1;

    thread->waitTimer = t;
    if (t == 0)
    {
        thread->flags &= 0xFFEF;
    }
}

/* Evaluates a script condition: whether `a OP b` holds for the CompareOp op (1 or 0). */
u32 compare_op(void *ctx, u32 op, u32 a, u32 b)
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

/* Script command: stores the system language (gSys.lang8C0) in the variable cmd->index, in the
 * variable bank midSlots. Only when cmd->word4 is 0: otherwise the value is left unset, as in the
 * original. Always returns 1 (the command is done). */
u32 cmd_set_var_lang(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    u32 lang;

    if (cmd->word4 == 0)
    {
        lang = gSys.lang;
    }
    set_var(vars, thread->vars, NULL, NULL, cmd->index, lang);
    return 1;
}

/* Script idle request (struct IdleRequest, read past its flag word): when the flag is 0, schedules the
   serial timer with its delay (a), frame count (b) and final state (c). Returns 1 either way. */
u32 request_if_idle(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
    {
        serial_schedule(rec[0], ((u16 *)rec)[2], rec[2]);
    }
    return 1;
}

/* Runs the link-mode step selected by *mode_ptr: 0 stops and resets DMA, 1-3 run the serial link phases
 * (start phase 2, clear the phase, enter phase 1). Other values do nothing. Always returns 1. */
u32 dispatch_obj_mode_call(void *ctx, void *unused, u32 *mode_ptr)
{
    s32 mode = *mode_ptr;

    switch (mode)
    {
    case 0:
        dma_stop_and_reset();
        break;
    case 1:
        serial_start_phase_2();
        break;
    case 2:
        serial_clear_phase();
        break;
    case 3:
        serial_enter_phase_1();
        break;
    }
    return 1;
}

/* Script command "set if": when the record's condition holds (its op on rec->a and obj->word98, see
 * compare_op), copies rec->value into obj->word0. Always returns 1 (done). */
u32 set_obj_if_cmp(void *ctx, struct ScriptThread *thread, struct CmpRecord *rec)
{
    if ((u8)compare_op(ctx, rec->op, rec->a, thread->switchValue))
    {
        thread->pc = rec->value;
    }
    return 1;
}

/* Pops the top entry off the object's entry stack: the count goes down by one and the freed entry is
 * cleared. */
u32 pop_obj_entry(void *ctx, struct ScriptThread *thread)
{
    u8 *count = &thread->loopDepth;
    u32 idx;

    *count = *count - 1;
    idx = thread->loopDepth;
    *(thread->loopCounters + idx) = 0;
    return 1;
}

/* Script command: stores the word at src in obj->word98, the value later set-if tests compare against (see
 * set_obj_if_cmp). Returns 1 (done). */
u32 set_obj_word_98(void *ctx, struct ScriptThread *thread, u32 *value)
{
    thread->switchValue = *value;
    return 1;
}

/* Appends the word at src to the object's entries table (the slot at countA6, 4 bytes each at +0x58) and
 * bumps countA6. Returns 1. */
u32 push_obj_entry(void *ctx, struct ScriptThread *thread, u32 *src)
{
    *(thread->loopCounters + thread->loopDepth) = *src;
    thread->loopDepth++;
    return 1;
}

/* table[0] is the number of entries, table[1..] the entries (0 = none). Picks one at random and, if it
 * isn't 0, writes it to *out. Always returns 1. */
u32 pick_random_entry(void *ctx, struct ScriptThread *thread, u32 *table)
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

/* Script command: stores a random number below cmd->word4 in the variable cmd->index (set_var on the
   object's variable block; mid selects the variable table). Always returns 1. */
u32 random_obj_placement(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    s32 range = cmd->word4;
    u32 rnd = mt19937_next();
    s32 pick = rand_below(range, rnd);

    set_var(vars, thread->vars, NULL, NULL, cmd->index, pick);
    return 1;
}

/* Script command 61: sets the link key mask (gLinkKeyMask, see set_link_slot_mask) from the halfword rec points
 * to. Returns 1. */
u32 call_b0c0(void *ctx, void *unused, u16 *rec)
{
    set_link_slot_mask(*rec);
    return 1;
}

/* Script key match: tests the keys held in gSys.keys2E against rec's mask (its kind picks the
 * form of the test; rec->flag bit 0 inverts it). When the test holds, stores rec->value in *out.
 * Always returns 1. */
u32 copy_on_key_match_a(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec)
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
u32 copy_on_key_match_b(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec)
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

/* Script command: sets the variable named by cmd->index to the keys held in gSys.keys2E. ctx is unused.
   Returns 1. */
u32 set_var_from_keys(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars)
{
    set_var(vars, thread->vars, NULL, NULL, cmd->index, gSys.keys[0].fired);
    return 1;
}

/* Script command: sets variable src->index to a key word picked by src->group: 0 takes keys2A, 1 takes keys28,
   any other group gives 0. Returns 1. */
u32 set_var_from_key_group(void *ctx, struct ScriptThread *thread, struct KeyGroupRecord *src, u32 *vars)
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

/* Script command: blocks the pad keys not in *src. The low 10 bits of the key word at gSys+0x78
 * (enable78, the blocked keys) get the complement of the keep mask in *src, then the keys are
 * polled. Returns 1 (done). */
u32 set_key_ignore_mask(void *ctx, void *unused, u32 *src)
{
    struct SysKeysRam
    {
        u8 filler0[0x78];
        struct KeyWord keys;
    };
    struct Sys *sys = &gSys;
    u16 blocked = ~*src & 0x3FF;

    sys->keyMask = blocked;
    poll_keys();
    return 1;
}

/* Stores the 2-bit key mode (bits 10-11 of the halfword at gSys + 0x78) from *mode. */
u32 set_key_mode_bits(void *ctx, void *unused, u8 *mode)
{
    struct KeyModeBits16
    {
        u16 lo10 : 10;
        u16 f2 : 2;
        u16 hi4 : 4;
    };
    struct Sys *sys = &gSys;

    sys->dpadTurns = *mode;
    return 1;
}

/* Script command: edits the game's key shadow words. args[0] is the operation: 0 ORs args[1] into
 * the one-frame keys (oneFrame7C), 1 ORs it into the keys the game sets (setByGame7A), 2 clears
 * those bits. Returns 1 (done). */
u32 set_shadow_bits(void *ctx, void *unused, u32 *src)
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

/* Script command: evaluates the record's comparison (compare_op on a and b). When the result equals
 * rec->expect, stores rec->value at dest. Always returns 1 (the command is done). */
u32 copy_if_cmp_match(void *ctx, struct ScriptThread *thread, struct CmpMatchRecord *rec)
{
    u8 matched = compare_op(ctx, rec->op, rec->a, rec->b);

    if (matched == rec->expect)
    {
        thread->pc = rec->value;
    }
    return 1;
}

/* Script command: applies args->op to args->value and args->operand, keeps the result in args->value
 * and stores it in script variable args->var. */
u32 binary_op_and_set_var(void *ctx, struct ScriptThread *thread, struct BinaryOpArgs *args, u32 *vars,
                          u32 *localFlags, u32 *threadFlags)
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
u32 cmd_store_obj_field(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    u32 varIndex = *args++;
    struct BroStats *partyMember = (struct BroStats *)gParty + *args++;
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

/* Script command: stores one field of the timer gCurObj (see timer_set_time) in script variable
   args[0]; args[1] picks it: 0 hours (0x22), 1 minutes (0x23), 2 hundredths (0x25), 3 the third
   value timer_set_time got (0x24). Returns 1 (go on). */
u32 store_obj_byte_to_var(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    s32 field = args[1];
    switch (field)
    {
    case 0:
        set_var(vars, thread->vars, NULL, NULL, *args, *(s8 *)(gCurObj + 0x22));
        break;
    case 1:
        set_var(vars, thread->vars, NULL, NULL, *args, *(s8 *)(gCurObj + 0x23));
        break;
    case 2:
        set_var(vars, thread->vars, NULL, NULL, *args, *(s8 *)(gCurObj + 0x25));
        break;
    case 3:
        set_var(vars, thread->vars, NULL, NULL, *args, *(s8 *)(gCurObj + 0x24));
        break;
    }
    return 1;
}

/* Script command for the on-screen timer gCurObj: stores args[0] in its byte 0x26 and args[1] in its
 * byte 0x27. Returns 1 (go on). */
u32 set_cur_obj_26_27(void *ctx, void *unused, u32 *args)
{
    u8 *timer = gCurObj;
    u32 first = *args++;
    u32 second;

    timer[0x26] = first;
    timer = gCurObj;
    second = *args;
    timer[0x27] = second;
    return 1;
}

/* Script command for the on-screen timer gCurObj: stores +1 in its byte 0x29 when args[0] is 0, otherwise
 * -1 (0xFF). */
u32 set_cur_obj_29(void *ctx, void *unused, u32 *args)
{
    u8 *cur;
    u8 value;

    if (*args == 0)
    {
        cur = gCurObj + 0x29;
        value = 1;
    }
    else
    {
        cur = gCurObj + 0x29;
        value = 0xFF;
    }
    *cur = value;
    return 1;
}

u32 cur_obj_bbf8(void *ctx, void *unused, u32 *args)
{
    /* Script command: sets the on-screen timer (gCurObj) to the hour, minute and second bytes of the
     * command's arguments (args 0, 4 and 8). Returns 1 to go on. */
    s8 *bytes = (s8 *)args;

    timer_set_time(gCurObj, bytes[0], bytes[4], bytes[8]);
    return 1;
}

/* Script command with nothing to do: returns 1 so the script moves on to the next command. */
u32 stub_return_1_080EB624(void)
{
    return 1;
}

/* Script command: waits while an entry of the slot table shows a sprite over slot object *id (0x3F: any
 * object): the command is run again and returns 0. Otherwise returns 1. */
u32 branch_if_list_entry(void *ctx, struct SlotTable *table, struct ScriptThread *thread, u32 *id)
{
    struct SlotEntry *entry;
    s16 slot;

    slot = 0;
    entry = table->entries;
    for (; slot < SLOT_TABLE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0)
        {
            if (entry->objIndex == *id || *id == 0x3F)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
        }
    }
    return 1;
}

// Hook that does nothing and reports 1 (done). Used where a callback slot only needs a "yes" answer.
u32 stub_return_1_b(void)
{
    return 1;
}

/* Script command: clears the slot table entry that shows a sprite over slot object *id (slot_obj_clear).
 * Always returns 1. */
u32 clear_list_entry(void *ctx, struct SlotTable *table, void *unused, u32 *id)
{
    struct SlotEntry *entry;
    s16 slot;

    slot = 0;
    entry = table->entries;
    for (; slot < SLOT_TABLE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && entry->objIndex == *id)
        {
            slot_obj_clear(table, slot);
            break;
        }
    }
    return 1;
}

/* Sets script variable *varIndex (in the object's variable block) to the text box's selected choice
 * (gTextBoxState->choice). */
u32 set_var_from_text_byte(void *ctx, struct ScriptThread *thread, s16 *varIndex, u32 *vars)
{
    set_var(vars, thread->vars, NULL, NULL, *varIndex, gTextBoxState->choice);
    return 1;
}

/* Text script command: if the text box's selected choice (gTextBoxState->choice) equals
   args[0], stores args[1] to *dst. Always returns 1. */
u32 store_if_text_byte(void *ctx, struct ScriptThread *thread, u32 *args)
{
    if (gTextBoxState->choice == args[0])
    {
        thread->pc = args[1];
    }
    return 1;
}

/* Script op: if text box args[0] is open, jumps to args[1]. Always
 * returns 1. */
u32 copy_if_slot_bit(void *ctx, struct TextHolder *text, struct ScriptThread *thread, u32 *args)
{
    s32 slotBits = text->obj->visibleSlots;

    if (((slotBits >> *args++) & 1) != 0)
    {
        thread->pc = *args;
    }
    return 1;
}

/* Script command 0x26: when the record's leading flag word is 0, sets ramp 0's level (byte 4) and period
   (byte 0) from the record. Always returns 1. */
u32 set_ramp0_if_zero(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
    {
        set_ramp0_target(((u8 *)rec)[4], rec[0]);
    }
    return 1;
}

/* Script command for the sound slots. Op 0 sets the slot's value to -1 (set_slot_value(id, -1)),
   op 1 stops song args[0] (or every song when it is 0), and op 2 waits while the sound args[0]
   is playing: then it jumps to state->word14 and ends this command with 0. Returns 1 to carry on
   with the script. */
u32 slot_value_cmd(void *ctx, struct ScriptThread *thread, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        set_slot_value(*args, -1);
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
        if ((u8)sound_is_playing(*args) != 0)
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
u32 set_slot_param(void *ctx, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        if (args[2] == 2)
        {
            args[2] = -1;
        }
        set_slot_target(args[0], args[1], args[2]);
        break;
    case 1:
        if (args[2] == 2)
        {
            args[2] = -1;
        }
        slot_set_mode(args[0], args[2], args[1]);
        break;
    case 2:
        set_slot_fields(args[0], args[2], args[1]);
        break;
    case 3:
        set_slot_fields_45(args[0], args[2], args[1]);
        break;
    }
    return 1;
}

/* Script command for the sound slots. Op 0 and 1 set the slot's song (volume -1 or 0xFF),
 * ops 2 and 3 set its level and period. Op 4 is a sub-command: 0 and 1 reset the slot, 2
 * jumps to state->word14 when the slot's bit is set and ends this command with 0.
 * Returns 1 to carry on with the script. */
u32 slot_target_cmd(void *ctx, struct ScriptThread *thread, u32 *args)
{
    u32 op = *args++;

    switch (op)
    {
    case 0:
        set_slot_target(args[0], args[1], -1);
        break;
    case 1:
        set_slot_target(args[0], args[1], 0xFF);
        break;
    case 2:
        set_slot_fields(args[0], 0xFF, args[1]);
        break;
    case 3:
        set_slot_fields(args[0], 0, args[1]);
        break;
    case 4:
    {
        s32 subOp = *args++;

        switch (subOp)
        {
        case 0:
        case 1:
            slot_reset(*args);
            break;
        case 2:
            if ((u8)slot_bit_test(*args) != 0)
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
u32 set_text_window_32(void *ctx, void *unused, u32 *arg)
{
    gTextBoxState->cancelChoice = *arg;
    return 1;
}

/* Script command: sel 0 lets the text of box *args go on (bump_record), sel 1 waits until it is paused: while
   it is not, the command is run again and returns 0. */
u32 bump_or_branch_record(void *unused, struct TextHolder *text, struct ScriptThread *thread, u32 *args)
{
    u32 sel = *args++;

    switch (sel)
    {
    case 0:
        bump_record(text, *args);
        break;
    case 1:
        if (!text->obj->slots[*args].paused)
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
u32 map_rects_cmd(void *ctx, struct TextHolder *text, void *unused, u32 *slotArg)
{
    if ((s32)*slotArg <= 4)
    {
        clear_slot_rect(text, *slotArg);
        copy_map_rects(text, (0x1000000 << *slotArg) >> 24);
    }
    else
    {
        clear_active_slot_rects(text);
        copy_map_rects(text, text->obj->mappedSlots);
    }
    gTextBoxState->count = 0;
    return 1;
}

/* Script command: waits until the text of box args[0] is over: while it is not, the command is run again
   and returns 0; then it returns 1. */
u32 branch_if_state_bit(void *ctx, struct TextHolder *text, struct ScriptThread *thread, u32 *args)
{
    s32 bits = text->obj->busySlots;

    if (((bits >> *args) & 1) != 0)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Draws one text item from its record: the size word gives the box width (high byte) and the glyph height
 * (low byte, looked up in gTextWidthTable), and the style word is repacked into the draw flags. */
u32 draw_text_item_raw(void *ctx, struct TextHolder *text, void *unused, struct TextItemRec *rec)
{
    u32 size = rec->wordC;
    u32 style = *(u32 *)((u8 *)rec + 0x14);
    u32 width = (u8)((s32)size >> 8);
    u32 height = (u8)gTextWidthTable[size & 0xFF];
    u16 flags;

    flags = ((style << 2) & 0x800) | (((style - 0x80) << 1) & 0x300) | ((style << 1) & 0xC0) | (style & 0x1F);
    draw_text_prim(text, rec->byte0, rec->half4, rec->half8, width, height, rec->half10, flags, rec->byte18,
                   (u8 **)rec->word1C);
    return 1;
}

/* Draws one text item from its record with the draw flags already stored in it (draw_text_item_raw repacks
 * the style word instead). */
u32 text_item_draw_stored_flags(void *ctx, struct TextHolder *text, void *unused, struct TextItemRec *rec)
{
    draw_text_prim(text, rec->byte0, rec->half4, rec->half8, (u8)(rec->wordC >> 8), (u8)rec->wordC,
                   rec->half10, rec->half14, rec->byte18, (u8 **)rec->word1C);
    return 1;
}

/* Starts a countdown on the script object from *count (its word9C). A nonzero count sets halfA0 bit 0x10 and
   returns 0 (the script waits); a zero count returns 1 (nothing to wait for). */
u32 set_obj_word9c_flag(void *ctx, struct ScriptThread *thread, u32 *count)
{
    u32 result;

    thread->waitTimer = *count;
    if (thread->waitTimer != 0)
    {
        thread->flags |= 0x10;
        result = 0;
    }
    else
    {
        result = 1;
    }
    return result;
}

/* Command handler: if record[0] is 1, stashes the current word0 in word10 first, then sets word0 to
 * record[1]. restore_obj_word0 undoes it. Always returns 1. */
u32 set_obj_word0_saved(void *ctx, struct ScriptThread *thread, u32 *record)
{
    if (record[0] == 1)
    {
        thread->returnPc = thread->pc;
    }
    thread->pc = record[1];
    return 1;
}

/* Undoes set_obj_word0_saved: if a word0 was stashed in word10, puts it back and clears the stash;
   otherwise copies the current word0 into word4. Always returns 1. */
u32 restore_obj_word0(void *ctx, struct ScriptThread *thread)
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

/* Sets the object's cursor (word4) to its current script position (word0) and clears the stash (word10).
   Always returns 1. */
u32 reset_cursor(void *ctx, struct ScriptThread *thread)
{
    thread->end = thread->pc;
    thread->returnPc = 0;
    return 1;
}

/* Runs one frame of the room's objects: first the script of each, then their tweens and what moves them: a scripted
   motion, their behaviour (ai.state) or, while the script waits for it, the camera. */
void update_owner_objects(struct ScriptTask *owner)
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
        set_var(gEffectState->vars, thread->vars, gSaveData->roomFlags, NULL, FIELD_VAR_OBJECT, i);
        scripted = *entry;
        if (SCRIPT_THREAD_IDLE(thread))
            continue;
        done = (u8)step_effect_slot(owner, scripted, thread);
        while (done == 0)
        {
            decode_stream_run(thread, cmdArgs, gSaveData, gEffectState->vars, gSaveData->roomFlags,
                              (u32 *)done);
            if ((u8)obj_command_dispatch(owner, scripted, thread, cmdArgs) == 0)
                break;
            done = (u8)step_effect_slot(owner, scripted, thread);
        }
    }

    i = SCRIPT_ROOM(owner)->entryCount;
    entry = SCRIPT_ROOM(owner)->entries;
    for (; i > 0; i--, entry++)
    {
        moved = *entry;
        thread = &moved->ai.thread;
        obj_advance_axes(moved);
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_WAIT_MOTION)) &&
            !(thread->flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)))
        {
            if (!(*entry)->disabled)
                advance_obj_motion(*entry, (struct FieldObj **)SCRIPT_ROOM(owner)->entries);
        }
        else if ((thread->flags & (FIELD_SCRIPT_BEHAVE | SCRIPT_SUSPENDED | SCRIPT_PAUSED)) ==
                 FIELD_SCRIPT_BEHAVE)
        {
            actor = *entry;
            if (actor->active &&
                (!actor->disabled || (actor->type == FIELD_OBJ_ENEMY && actor->u.enemy.body != NULL &&
                                      actor->u.enemy.body->active)) &&
                (actor->type != FIELD_OBJ_ENEMY || (FIELD_OBJ_BYTE(actor, 0x33C) & 7) == 1))
            {
                actor->ai.state(SCRIPT_ROOM(owner), actor);
            }
        }
        else if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            if (!(*entry)->disabled)
                sprites_obj_step_move(SCRIPT_ROOM(owner));
        }
    }
}

/* Counts how often the animation the thread waits for has played. After the last time the object stops waiting: it
 * goes back to state 0 (FIELD_SCRIPT_THEN_IDLE) or to the animation it had. */
void update_obj_sub_state(void *ctx, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj->sprite->flags.bits.mode != 1)
        obj->sprite->flags.bits.mode = 1;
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
            obj_apply_state_b(obj);
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }
        obj->sprite->flags.bits.mode = 0;
    }
}

/* Starts script `pc` on a thread that is free. mode: 0 the room's thread, 1 thread 3, 2 the first event thread, or,
 * when that is busy, 3 the second (only if eventsOverlap is set), 4 the thread of obj, any other: the first free one
 * of obj's, the event threads, thread 3 and the room's. */
void set_obj_mode(struct ScriptTask *owner, struct FieldObj *obj, u8 mode, u32 pc)
{
    struct ScriptThread *thread;

    switch (mode)
    {
    case 4:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
            reset_obj_params_b(owner->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 2:
        thread = &gEffectState->threads[FIELD_THREAD_EVENT_1];
        if (SCRIPT_THREAD_IDLE(thread))
        {
            struct Room *room;

            reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
            room = SCRIPT_ROOM(owner);
            if (room->entries[0]->stoppedByObjs)
            {
                gEffectState->brosMarked &= ~1;
                room->entries[0]->stoppedByObjs = 0;
            }
            if (room->entries[1]->stoppedByObjs)
            {
                gEffectState->brosMarked &= ~2;
                room->entries[1]->stoppedByObjs = 0;
            }
            if (!gEffectState->keysSet)
                apply_key_filter(SCRIPT_ROOM(owner), 0x3FF);
            break;
        }
        /* fall through */
    case 3:
    {
        struct FieldScriptState *state = gEffectState;

        thread = &state->threads[FIELD_THREAD_EVENT_2];
        if (SCRIPT_THREAD_IDLE(thread) && state->eventsOverlap)
            reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    }
    case 0:
        thread = &gEffectState->threads[FIELD_THREAD_ROOM];
        if (SCRIPT_THREAD_IDLE(thread))
            reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 1:
        thread = &gEffectState->threads[FIELD_THREAD_3];
        if (SCRIPT_THREAD_IDLE(thread))
            reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        break;
    default:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
        {
            reset_obj_params_b(owner->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
            break;
        }
        {
            struct FieldScriptState *state = gEffectState;

            thread = &state->threads[FIELD_THREAD_EVENT_1];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                struct Room *room;

                reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                room = SCRIPT_ROOM(owner);
                if (room->entries[0]->stoppedByObjs)
                {
                    gEffectState->brosMarked &= ~1;
                    room->entries[0]->stoppedByObjs = 0;
                }
                if (room->entries[1]->stoppedByObjs)
                {
                    gEffectState->brosMarked &= ~2;
                    room->entries[1]->stoppedByObjs = 0;
                }
                if (!gEffectState->keysSet)
                    apply_key_filter(SCRIPT_ROOM(owner), 0x3FF);
                break;
            }
            thread = &state->threads[FIELD_THREAD_EVENT_2];
            if (SCRIPT_THREAD_IDLE(thread) && state->eventsOverlap)
            {
                reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                break;
            }
        }
        {
            struct FieldScriptState *state = gEffectState;

            thread = &state->threads[FIELD_THREAD_3];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
                break;
            }
            thread = &state->threads[FIELD_THREAD_ROOM];
            if (SCRIPT_THREAD_IDLE(thread))
                reset_obj_params_b(owner->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
        }
        break;
    }
}

/* Ends the thread's script when it has reached its end: lets the thread that called it and the object that waited
 * for it go on, then takes the queued script. Without one the thread stops, and the bros and keys are freed again.
 * obj is the object it belongs to, NULL for the threads of gEffectState. Returns whether the thread is done for this
 * frame. */
u32 step_effect_slot(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread)
{
    struct FieldScriptState *state;
    struct FieldScriptState *keys;
    u8 cur;

    if (thread->pc != thread->end)
        return 0;
    if (thread->flags & SCRIPT_RESUME_CALLER)
    {
        struct ScriptThread *caller;
        u8 id = thread->caller;

        if (id < FIELD_THREAD_OBJECT)
            caller = &gEffectState->threads[id];
        else
            caller = &(*(SCRIPT_ROOM(owner)->entries + (id - FIELD_THREAD_OBJECT)))->ai.thread;
        caller->flags &= ~SCRIPT_PAUSED;
        thread->flags &= ~SCRIPT_RESUME_CALLER;
    }
    if (obj == NULL)
    {
        struct FieldScriptState *es = gEffectState;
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
                held->dir = gEffectState->heldHeading[n] >> 5;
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
    state = gEffectState;
    cur = state->curThread;
    if (cur == FIELD_THREAD_EVENT_1)
    {
        struct Room *room = SCRIPT_ROOM(owner);

        {
            struct FieldObj *bro = *(room->entries + 0);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (cur & ~state->brosMarked);
        }

        {
            struct FieldObj *bro = *(room->entries + 1);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (~gEffectState->brosMarked >> 1 & cur);
        }
    }
    keys = gEffectState;
    if (!keys->keysSet)
    {
        if (keys->curThread == FIELD_THREAD_EVENT_1)
            apply_key_filter(SCRIPT_ROOM(owner), 0);
    }
    else if (!keys->keysForAll && keys->keysThread == keys->curThread)
    {
        apply_key_filter(SCRIPT_ROOM(owner), keys->keys[0]);
        gEffectState->keysSet = gEffectState->keysForAll = gEffectState->keys[0] != 0;
        gEffectState->keysThread = 0;
    }
    return 1;
}

struct Room;

struct FieldObj;

u32 obj_command_dispatch(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                         u32 *args)
{
    u8 noOffset = 0;

    switch (thread->command)
    {
    case 0:
        return (s8)reset_cursor(owner->ctx, thread);
    case 1:
        return (s8)restore_obj_word0(owner->ctx, thread);
    case 2:
        return (s8)set_obj_word0_saved(owner->ctx, thread, args);
    case 3:
        return (s8)set_obj_word9c_flag(owner->ctx, thread, args);
    case 4:
        return (s8)effect_entry_step(owner, ent, thread, args, gEffectState->curThread);
    case 5:
        return (s8)cmd_set_clear_flag4(owner, thread, args);
    case 6:
        return (s8)cmd_find_slot(owner, ent, thread, args, gEffectState->curThread,
                                 SCRIPT_ROOM(owner)->entryCount);
    case 7:
        return (s8)cmd_stop_move(owner, thread, args);
    case 8:
        return (s8)cmd_set_global_flag(owner, thread, args);
    case 9:
        return (s8)register_effect_slot(owner, thread, args);
    case 10:
        return (s8)reset_state_slot_kind(owner, thread, args);
    case 11:
        return (s8)cmd_copy_if_flag(owner, thread, args);
    case 12:
        return (s8)cmd_set_var_from_flag(owner, thread, args, gEffectState->vars);
    case 13:
        return (s8)unpack_and_set_flags(owner, ent, thread, args);
    case 14:
        return (s8)probe_object_entry_plain(owner, ent, thread, args);
    case 15:
        return (s8)place_object_track(owner, ent, thread, args);
    case 16:
        return (s8)cmd_set_obj_state(owner, ent, thread, args);
    case 17:
        return (s8)obj_state_read_command(owner, ent, thread, args);
    case 18:
        return (s8)obj_state_entry_plain(owner, thread, args);
    case 19:
        return (s8)obj_reset_command(owner, thread, args);
    case 20:
        return (s8)reset_host_entry(owner, thread, args);
    case 21:
        return (s8)draw_text_item_raw(owner->ctx, gEffectTextHolder, thread, (struct TextItemRec *)args);
    case 23:
        return (s8)place_list_text(owner, thread, args);
    case 22:
        return (s8)draw_text_item(owner->ctx, gEffectTextHolder, thread, args);
    case 24:
        return (s8)branch_if_state_bit(owner->ctx, gEffectTextHolder, thread, args);
    case 25:
        return (s8)map_rects_cmd(owner->ctx, gEffectTextHolder, thread, args);
    case 26:
        return (s8)bump_or_branch_record(owner->ctx, gEffectTextHolder, thread, args);
    case 31:
        return (s8)set_text_window_32(owner->ctx, gEffectTextHolder, args);
    case 27:
        set_box_and_flags(gEffectTextHolder, args[0], args[1], args[2], args[3]);
        break;
    case 35:
        return (s8)slot_target_cmd(owner->ctx, thread, args);
    case 36:
        return (s8)set_slot_param(owner->ctx, thread, args);
    case 37:
        return (s8)slot_value_cmd(owner->ctx, thread, args);
    case 38:
        return (s8)set_ramp0_if_zero(owner->ctx, thread, args);
    case 28:
        return (s8)copy_if_slot_bit(owner->ctx, gEffectTextHolder, thread, args);
    case 29:
        return (s8)store_if_text_byte(owner->ctx, thread, args);
    case 30:
        return (s8)set_var_from_text_byte(owner->ctx, thread, (s16 *)args, gEffectState->vars);
    case 32:
        return (s8)clear_list_entry(owner->ctx, gEffectSlotTable, thread, args);
    case 33:
        return (s8)claim_effect_slot(owner, thread, args);
    case 34:
        return (s8)branch_if_list_entry(owner->ctx, gEffectSlotTable, thread, args);
    case 39:
        return (s8)cur_obj_bbf8(owner->ctx, thread, args);
    case 40:
        return (s8)set_cur_obj_29(owner->ctx, thread, args);
    case 41:
        return (s8)set_cur_obj_26_27(owner->ctx, thread, args);
    case 42:
        return (s8)apply_obj_mode(owner->ctx, thread, args);
    case 43:
        return (s8)store_obj_byte_to_var(owner->ctx, thread, args, gEffectState->vars);
    case 44:
        return (s8)obj_display_command(owner, thread, args);
    case 45:
        return (s8)set_object_mode_limit(owner, thread, args);
    case 46:
        return (s8)set_object_mode_block(owner, thread, args);
    case 47:
        return (s8)obj_mode_check_copy(owner, thread);
    case 48:
        return (s8)obj_fc_state_command(owner, thread, args);
    case 49:
        return (s8)update_obj_counters(owner->ctx, thread, args);
    case 50:
        return (s8)set_obj_flag(owner->ctx, thread, args);
    case 51:
        return (s8)cmd_store_obj_field(owner->ctx, thread, args, gEffectState->vars);
    case 52:
        return (s8)cmd_update_and_store(owner->ctx, thread, args, gEffectState->vars);
    case 53:
        return (s8)cmd_read_store(owner->ctx, thread, args, gEffectState->vars);
    case 54:
        return (s8)binary_op_and_set_var(owner->ctx, thread, (struct BinaryOpArgs *)args, gEffectState->vars,
                                         gSaveData->roomFlags, 0);
    case 55:
        return (s8)set_shadow_bits(owner->ctx, thread, args);
    case 57:
        return (s8)set_var_from_key_group(owner->ctx, thread, (struct KeyGroupRecord *)args,
                                          gEffectState->vars);
    case 58:
        return (s8)set_var_from_keys(owner->ctx, thread, (struct VarCmd *)args, gEffectState->vars);
    case 59:
        return (s8)copy_on_key_match_b(owner->ctx, thread, (struct KeyMatchRecord *)args);
    case 60:
        return (s8)copy_on_key_match_a(owner->ctx, thread, (struct KeyMatchRecord *)args);
    case 56:
        return (s8)set_key_mode_bits(owner->ctx, thread, (u8 *)args);
    case 61:
        return (s8)call_b0c0(owner->ctx, thread, (u16 *)args);
    case 63:
        return (s8)copy_if_cmp_match(owner->ctx, thread, (struct CmpMatchRecord *)args);
    case 65:
        return (s8)random_obj_placement(owner->ctx, thread, (struct VarCmd *)args, gEffectState->vars);
    case 66:
        return (s8)pick_random_entry(owner->ctx, thread, args);
    case 67:
        return (s8)push_obj_entry(owner->ctx, thread, args);
    case 70:
        return (s8)set_obj_word_98(owner->ctx, thread, args);
    case 68:
        return (s8)pop_obj_entry(owner->ctx, thread);
    case 69:
        return (s8)counter_step_and_branch(owner->ctx, thread, (struct CounterRec *)args);
    case 71:
        return (s8)set_obj_if_cmp(owner->ctx, thread, (struct CmpRecord *)args);
    case 72:
        return (s8)dispatch_obj_mode_call(owner->ctx, thread, args);
    case 73:
        return (s8)request_if_idle(owner->ctx, thread, args);
    case 74:
        return (s8)cmd_set_var_lang(owner->ctx, thread, (struct VarCmd *)args, gEffectState->vars);
    case 75:
        return (s8)cmd_copy_if_equal(owner, thread, args);
    case 76:
        return (s8)copy_word(owner, thread, args);
    case 80:
        return (s8)apply_object_command(owner, ent, thread, args);
    case 81:
        return (s8)dispatch_object_command(owner, ent, thread, args);
    case 82:
        return (s8)command_on_list_entry(owner, thread, args);
    case 83:
        return (s8)set_obj_flags_cmd(owner, thread, args);
    case 84:
        return (s8)cmd_set_obj_bit(owner, ent, thread, args);
    case 88:
        return (s8)cmd_set_sprite_slot(owner, ent, thread, args);
    case 89:
        return (s8)cmd_toggle_flag(owner, ent, thread, args);
    case 90:
        obj_set_part_sizes(ent, args[0], args[1], args[3], args[2]);
        break;
    case 91:
        return (s8)cmd_commit_or_activate(owner, ent, thread, args);
    case 92:
    {
        struct Room *room = SCRIPT_ROOM(owner);

        draw_desc_with_offset(room, room->entries[args[0]], args[1], (u8)(args[2] != 0), args[3], noOffset);
        break;
    }
    case 85:
        obj_set_sub_1f_bits(ent, args[0], args[1]);
        break;
    case 86:
        obj_mark_dirty(ent);
        break;
    case 87:
        free_slot_and_call_1588((s32)SCRIPT_ROOM(owner), 0, args[0], args[1]);
        break;
    case 109:
        obj_apply_state_a(ent);
        break;
    case 110:
        obj_set_state(ent, args[0]);
        break;
    case 111:
        return (s8)obj_sub_pair_command(owner, thread, args);
    case 112:
        return (s8)set_host_flags(owner, thread, args);
    case 105:
        return (s8)cmd_set_obj_state_b(owner, ent, thread, args);
    case 106:
        return (s8)cmd_place_object_toggle(owner, ent, thread, args);
    case 107:
        return (s8)cmd_place_list_entry(owner, thread, (struct ListEntryArgs *)args);
    case 108:
        return (s8)obj_routine_entry(owner, thread, args);
    case 113:
        return (s8)cmd_apply_list_entry(owner, thread, args);
    case 114:
        return (s8)obj_set_state_entry(owner, thread, args);
    case 115:
        return (s8)obj_state_direct(owner, ent, thread, args);
    case 116:
        return (s8)obj_state_entry(owner, thread, args);
    case 117:
        return (s8)set_obj_via_ptr(owner, ent, thread, (struct ObjStateArgs *)args);
    case 118:
        return (s8)set_list_obj_state(owner, thread, (struct ListObjArgs *)args);
    case 119:
        return (s8)set_record_from_args(owner, thread, args);
    case 120:
        return (s8)obj_request_halfword(owner, ent, thread, (u16 *)args);
    case 121:
        return (s8)obj_entry_mode(owner, ent, thread, args);
    case 122:
        return (s8)obj_request_command(owner, thread, args);
    case 123:
        return (s8)obj_entry_command(owner, thread, args);
    case 124:
        return (s8)set_effect_key(owner, ent, thread, args);
    case 125:
        return (s8)cmd_test_and_store(owner, thread, args);
    case 93:
        return (s8)scale_and_probe_block(owner, ent, thread, args);
    case 94:
        return (s8)cmd_move_toward(owner, ent, thread, (struct MoveTowardArgs *)args);
    case 95:
        return (s8)cmd_move_slot(owner, ent, thread, (struct MoveToSlotArgs *)args);
    case 96:
        return (s8)place_object_scaled(owner, ent, thread, args);
    case 97:
        return (s8)probe_object_entry(owner, ent, thread, args);
    case 98:
        return (s8)obj_motion_command(owner, ent, thread, args);
    case 99:
        return (s8)obj_top_bit_store(owner, ent, thread, args);
    case 100:
        return (s8)obj_top_bit_check(owner, thread, args);
    case 101:
        return (s8)apply_stage_command(owner, ent, thread, args);
    case 102:
        return (s8)set_motion_channels(owner, ent, thread, args);
    case 103:
        return (s8)set_move_params_block(owner, ent, thread, args);
    case 104:
        return (s8)obj_flags_command(owner, ent, thread, args);
    case 126:
        return (s8)set_entity_box(owner, ent, thread, args);
    case 127:
        return (s8)step_entity_track(owner, ent, thread, (struct Track *)args);
    case 128:
        return (s8)store_scaled_pair(owner, ent, thread, args);
    case 129:
        return (s8)set_quad_coords(owner, ent, thread, args);
    case 130:
        return (s8)set_entity_field(owner, ent, thread, args);
    case 131:
        return (s8)set_box_fields(owner, ent, thread, args);
    case 132:
        return (s8)store_param_block(owner, ent, thread, args);
    case 133:
        return (s8)set_entity_mode(owner, ent, thread, args);
    case 134:
        return (s8)set_entity_mode_and_link(owner, ent, thread, args);
    case 135:
        return (s8)reinit_object_block_scaled(owner, thread, (struct ReinitBlock *)args);
    case 136:
        return (s8)reinit_object_block(owner, thread, (struct ReinitBlock *)args);
    case 137:
        return (s8)start_move_params(owner, thread, args);
    case 138:
        return (s8)start_track_move(owner, thread, (struct Track *)args);
    case 139:
        return (s8)write_packed_entry(owner, thread, args);
    case 140:
        return (s8)start_move_to_target(owner, thread, args);
    case 141:
        return (s8)set_motion_slot(owner, ent, thread, args);
    case 142:
        return (s8)find_motion_slot(owner, ent, thread);
    case 143:
        return (s8)call_table_half_b(owner, thread, (u16 *)args);
    case 144:
        return (s8)call_table_half_a(owner, thread, (u16 *)args);
    case 145:
        return (s8)call_table_byte(owner, thread, (u8 *)args);
    case 146:
        return (s8)call_table_two_bytes(owner, thread, (u8 *)args);
    case 147:
        return (s8)set_effect_flags(owner, thread, args);
    case 148:
        return (s8)effect_flag_55f_set(owner, thread, args);
    case 149:
        return (s8)effect_idle_copy_word(owner, thread, args);
    case 150:
        return (s8)set_flag_from_row(owner, thread, args);
    case 151:
        return (s8)obj_set_bit2_f9(owner, thread, args);
    case 152:
    {
        struct Room *room = SCRIPT_ROOM(owner);
        u32 id = args[0];
        u8 index;

        if (args[1] != 0x3F)
            index = args[1];
        else
            index = gEffectState->vars[SCRIPT_VAR(FIELD_VAR_START_ARG)];
        obj_set_draw_attrs(room, id, index, 0, args[2], args[3], args[4], args[5] & 1,
                           ((s32)args[5] >> 1) & 1, ((s32)args[5] >> 2) & 1, args[6]);
        return 0;
    }
    case 153:
        set_scene_slot(SCRIPT_ROOM(owner), args[0]);
        return 0;
    case 156:
        set_obj_flags_12c_bit1(SCRIPT_ROOM(owner));
        return 0;
    case 154:
        return (s8)obj_12c_command(owner, thread, args);
    case 157:
        return (s8)scene_mode_command(owner, thread, args);
    case 158:
        return (s8)obj_status_check_copy(owner, thread, args);
    case 155:
        set_scene_state(SCRIPT_ROOM(owner), args[0], args[1]);
        return 0;
    case 159:
        return (s8)obj_set_bit0_208(owner, thread, args);
    case 160:
        return (s8)apply_anchor_command(owner, thread, args);
    case 161:
        return (s8)obj_bit4_copy_word(owner, thread, args);
    case 163:
        return (s8)obj_mode_dispatch(owner, thread, args);
    case 164:
        return (s8)obj_list_command(owner, thread, args);
    case 165:
        return (s8)obj_mode_notify(owner, thread, args);
    case 78:
    case 166:
        return (s8)check_object_condition(owner, thread, args);
    case 167:
        return (s8)obj_fc_command(owner, thread, args);
    case 168:
        return (s8)list_probe_copy_word(owner, thread);
    case 169:
        return (s8)apply_record_setting(owner, thread, args);
    case 170:
        obj_anim_tick_queue_tiles((struct FollowObj *)SCRIPT_ROOM(owner), args[0], args[1]);
        break;
    case 162:
        ((struct SceneBits20A *)SCRIPT_ROOM(owner))->mode = args[0];
        break;
    case 171:
        pair_kind8_step(SCRIPT_ROOM(owner), args[0], 0);
        break;
    case 172:
        call_faf8_pair(SCRIPT_ROOM(owner), args[0]);
        break;
    case 173:
        return (s8)list_query_copy_word(owner, thread);
    case 174:
        return (s8)entity_setup_set_flag_bit(owner, thread, args);
    case 175:
        return (s8)process_list_if_idle(owner, thread, args);
    case 176:
        gBldAlphaShadow = (args[1] << 8) | args[0];
        return 1;
    case 177:
    {
        u32 bld = (args[1] << 8) | args[0];

        if (args[1] != 0x10 && args[0] != 0x10)
            bld |= 0x40;
        gBldCntShadow = bld;
        break;
    }
    case 178:
        return (s8)set_var_from_entry(owner, thread, (s16 *)args, gEffectState->vars);
    case 179:
        return (s8)set_var_from_source(owner, thread, (struct EntityPropCmd *)args, gEffectState->vars);
    case 180:
        return (s8)cmd_set_var_direction(owner, thread, (struct VarDirCmd *)args, gEffectState->vars);
    case 181:
        return (s8)set_var_from_point(owner, thread, args, gEffectState->vars);
    case 182:
        return (s8)set_var_from_halfwords(owner, thread, (s16 *)args, gEffectState->vars);
    case 183:
        return (s8)setup_effect_record(owner, thread, args);
    case 184:
        return (s8)set_state_rect(owner, thread, args);
    case 185:
        return (s8)set_state_rect_ext(owner, thread, args);
    case 186:
        return (s8)set_state_slot(owner, ent, thread, args);
    case 187:
        return (s8)clear_effect_bit_54a(owner, ent, thread, args);
    case 188:
        return (s8)dispatch_kind_handler(owner, ent, thread, args);
    }
    return 1;
}

/* Script command: starts the script args[2] on entry args[1] of the room, or the commands from here to args[2], which
 * this thread then skips. args[0]: bit 0 set means this thread waits for it, bit 1 that args[2] is a script of its
 * own, bit 2 that it is queued behind the one the object runs instead of replacing it. */
u32 effect_entry_step(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *rec, u32 *args,
                      u8 cur)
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
            obj_finish_move_step(obj);
        if (thread->flags & SCRIPT_WAIT_MOTION)
            obj_stop_motion(obj);
        if (thread->flags & SCRIPT_WAIT_ANIM)
            obj_apply_state_a(obj);
        reset_obj_params_b(owner->ctx, thread, rec->pc, args[2], flags, cur);
        rec->pc = args[2];
        break;
    case 2:
    case 3:
        if (thread->flags & SCRIPT_WAIT_MOVE)
            obj_finish_move_step(obj);
        if (thread->flags & SCRIPT_WAIT_MOTION)
            obj_stop_motion(obj);
        if (thread->flags & SCRIPT_WAIT_ANIM)
            obj_apply_state_a(obj);
        reset_obj_params_b(owner->ctx, thread, args[2], 0, flags, cur);
        break;
    case 4:
    case 5:
        idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            if (thread->flags & SCRIPT_WAIT_MOVE)
                obj_finish_move_step(obj);
            if (thread->flags & SCRIPT_WAIT_MOTION)
                obj_stop_motion(obj);
            if (thread->flags & SCRIPT_WAIT_ANIM)
                obj_apply_state_a(obj);
            reset_obj_params_b(owner->ctx, thread, rec->pc, args[2], flags, cur);
        }
        else
            reset_obj_params_a(owner->ctx, thread, rec->pc, args[2], flags, cur);
        rec->pc = args[2];
        break;
    case 6:
    case 7:
        idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            if (thread->flags & SCRIPT_WAIT_MOVE)
                obj_finish_move_step(obj);
            if (thread->flags & SCRIPT_WAIT_MOTION)
                obj_stop_motion(obj);
            if (thread->flags & SCRIPT_WAIT_ANIM)
                obj_apply_state_a(obj);
            reset_obj_params_b(owner->ctx, thread, args[2], 0, flags, cur);
        }
        else
            reset_obj_params_a(owner->ctx, thread, args[2], 0, flags, cur);
        break;
    }
    return !(rec->flags & SCRIPT_PAUSED);
}
