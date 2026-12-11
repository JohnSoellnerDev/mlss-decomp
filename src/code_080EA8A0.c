#include "global.h"

struct ScriptObj
{
    u32 word0;
    u32 word4;
    u32 word8;
    u32 wordC;
    u32 word10;
    u8 filler14[0x58 - 0x14];
    u32 entries[4];
    u8 filler68[0x98 - 0x68];
    u32 word98;
    u32 word9C;
    u16 halfA0;
    u16 halfA2;
    u8 byteA4;
    u8 byteA5;
    u8 countA6;
};

struct IdleRequest
{
    u32 flag;
    u16 a;
    u8 filler6[2];
    u16 b;
    u8 fillerA[2];
    u32 c;
};

struct RampRequest
{
    u32 flag;
    u8 byte4;
    u8 filler5[3];
    u8 byte8;
};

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

struct BranchState
{
    u32 word0;     /* the script's next position; a command that jumps copies word14 here */
    u8 filler4[0x10];
    u32 word14;    /* the jump target a waiting command branches to */
};

struct ListEntry
{
    u8 filler0[0xC];
    u8 id;
    u8 filler1[2];
    u8 active;
};

struct KeyRam
{
    u8 filler0[0x28];
    u16 keys28;
    u16 keys2A;
    u8 filler2C[2];
    u16 keys2E;
    u8 filler30[0x78 - 0x30];
    u16 enable78;
    u16 setByGame7A;
    u16 oneFrame7C;
    u8 filler7E[0x8C0 - 0x7E];
    u8 lang8C0;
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

struct FieldObj
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10[2];
    u16 unk12;
    u16 unk14;
    u8 filler16[2];
    u16 unk18;
    u8 filler1A[0x3C - 0x1A];
};

struct FlagRec
{
    u8 filler0[0x11];
    u8 unk11;
    u8 unk12;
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

extern u8 *gUnk_03000FB8;
void set_link_slot_mask(u32 mask);
void serial_schedule(u32 a, u32 b, u32 c);
void set_ramp0_target(u32 a, u32 b);
extern struct KeyRam gSys;
extern u8 *gCurObj;
extern u8 *gParty;
void draw_text_prim(void *holder, u32 slotIndex, s32 left, s32 top, u32 width, u32 height, u32 a6, u32 flags, u32 sound, u32 langTable);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 value);
u32 compare_op(void *ctx, u32 op, u32 a, u32 b);
u32 atan2_angle(s32 x, s32 y);
void set_var(u32 a, void *b, void *c, u32 d, s32 e, u32 f);
void poll_keys(void);
void slot_obj_clear(struct ListEntry **list, u8 index);
void dma_stop_and_reset(void);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
void sound_stop_all(void);
u32 sound_is_playing(u32 song);
void bump_record(void *st, u32 a1);
void set_slot_target(u32 a, u32 b, u32 c);
void slot_set_mode(u32 a, u32 b, u32 c);
void set_slot_fields(u32 a, u32 b, u32 c);
void set_slot_fields_45(u32 a, u32 b, u32 c);
void clear_slot_rect(void *obj, u32 idx);
void clear_active_slot_rects(void *obj);
void copy_map_rects(void *obj, u32 arg);
void slot_reset(u32 a);
u32 slot_bit_test(u32 a);
void serial_start_phase_2(void);
void serial_clear_phase(void);
void serial_enter_phase_1(void);
void give_reward(u32 item, u32 amount, u32 flag);

/* Script command: set or clear one of a hero's 9 per-hero flags. args: 0 (anything else does
   nothing), 1 to clear or 0 to set, index 0-8 for Mario or 9-17 for Luigi. Index i is bit i % 3
   of 6-bit set i / 3. The three sets lie just before the open0-2/done0-2 sets of PartyHero
   (code_0807ED70.c), which use the same index layout. */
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
    hero = (void *) gParty;
    clear = *(args++);
    index = (u16) *args;
    if ((s16) index > 8)
    {
      hero = (void *) (((u8 *) hero) + 0x3C); /* Luigi's record */
      index = (s16) index - 9;
      index = (u16) index;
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
        hero->set1 &= ~(1 << ((s16) bitInSet));
      else
        hero->set1 |= 1 << ((s16) bitInSet);
    }
    else
    {
      bitInSet = flag - 6;
      if (clear)
        hero->set2 &= ~(1 << ((s16) bitInSet));
      else
        hero->set2 |= 1 << ((s16) bitInSet);
    }
  }
  return 1;
}

/* Script command: changes a party value and stores whether it succeeded in script variable
 * var_id (when var_id >= 0). op 0 is an item or stat (group from the high bits of sel,
 * index from the low 7 bits) and op 1 is money (u16 at gParty+0x88, capped at 9999).
 * op 2 is a flag bit in gParty+0xB2. Each op has an add/set and a subtract/clear variant. */
u32 cmd_update_and_store(void *ctx, struct ScriptObj *obj, s32 *cmd, u32 mid)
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
            field = gParty + 0xBA + (sel & 0x7F);
            break;
        case 1:
            field = gParty + 0xF2 + (sel & 0x7F);
            break;
        case 3:
            field = gParty + 0x8A + (sel & 0x7F);
            break;
        case 2:
            field = gParty + 0xAA + (sel & 0x7F);
            break;
        case 5:
            field = gParty + 0x12A + (sel & 0x7F);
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
                give_reward((u8)(sel >> 7), sel & 0x7F, (u8)delta);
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
            value = *(u16 *)(gParty + 0x88) + *cmd;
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
            value = *(u16 *)(gParty + 0x88) - *cmd;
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
        *(u16 *)(gParty + 0x88) = value;
        break;
    case 2:
    bit_path:
        field = &gParty[(cmd[0] & 0x7F) / 8 + 0xB2];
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
        set_var(mid, (u8 *)obj + 0x18, 0, 0, (s16)var_id, ok);
    }
    return 1;
}

/* Script command: reads a party inventory value into script variable args[0]. args[1] is 0xFF
   for the coins (the u16 at gParty + 0x88), else kind << 7 | slot: kinds 1-4 and 6 are count
   tables at gParty + 0xBA, 0xF2, 0xAA, 0x8A and 0x12A, kind 5 the bit flags at gParty + 0xB2.
   A count of 0xFF (empty) reads as 0. */
u32 cmd_read_store(void *ctx, struct ScriptObj *obj, u32 *args, u32 mid)
{
    u32 value;
    u32 varIndex = *args++;

    if (*args == 0xFF)
    {
        value = *(u16 *)(gParty + 0x88);
    }
    else
    {
        switch (((s32)*args >> 7) - 1)
        {
        case 0:
            value = gParty[0xBA + (*args & 0x7F)];
            break;
        case 1:
            value = gParty[0xF2 + (*args & 0x7F)];
            break;
        case 3:
            value = gParty[0x8A + (*args & 0x7F)];
            break;
        case 2:
            value = gParty[0xAA + (*args & 0x7F)];
            break;
        case 5:
            value = gParty[0x12A + (*args & 0x7F)];
            break;
        case 4:
        {
            s32 item = *args;
            s32 rounded;
            u32 flagByte;

            /* bit (item % 8) of byte (item & 0x7F) / 8 */
            flagByte = gParty[0xB2 + ((item & 0x7F) >> 3)];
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
    set_var(mid, (u8 *)obj + 0x18, 0, 0, (s16)varIndex, value);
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
u32 counter_step_and_branch(void *ctx, struct ScriptObj *obj, struct CounterRec *rec)
{
    u8 *counterIdx = &obj->countA6;
    register u8 *slot asm("r0");
    u32 *counter;
    u32 mode;
    u32 cmpResult;

    slot = (u8 *)obj + (*counterIdx << 2);
    counter = (u32 *)(slot + 0x54);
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
        obj->word0 = rec->value;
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
void set_obj_params_a(void *ctx, struct ScriptObj *obj, u32 word8, u32 wordC, u16 halfA2, u8 byteA5)
{
    obj->word8 = word8;
    obj->wordC = wordC;
    obj->halfA2 = halfA2;
    obj->byteA5 = byteA5;
}

/* Stores a new parameter set in script object obj: word0 and word4 (the object word0 names and its
 * second word), clears word10, and sets halfA0 and byteA4. */
void set_obj_params_b(void *ctx, struct ScriptObj *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4)
{
    obj->word0 = word0;
    obj->word4 = word4;
    obj->word10 = 0;
    obj->halfA0 = halfA0;
    obj->byteA4 = byteA4;
}

/* Clears obj's wordC, word8, byteA5 and halfA2. When obj's halfA0 bit 3 is set, it also clears bit 2
 * of linked, the object that obj's word0 points to. */
void clear_obj_fields(void *ctx, struct ScriptObj *obj, struct ScriptObj *linked)
{
    if ((obj->halfA0 & 8) != 0)
    {
        linked->halfA0 &= 0xFFFB;
    }
    obj->wordC = 0;
    obj->word8 = 0;
    obj->byteA5 = 0;
    obj->halfA2 = 0;
}

/* Resets script object obj's first parameter set: clear_obj_fields (which also clears bit 2 of the
 * object `first` points at when obj's bit 3 is set), then set_obj_params_a stores first, second,
 * the u16 at 0xA2 and the byte at 0xA5. */
void reset_obj_params_a(void *ctx, struct ScriptObj *obj, u32 first, u32 second, u16 halfA2Value, u8 byteA5Value)
{
    clear_obj_fields(ctx, obj, (struct ScriptObj *)first);
    set_obj_params_a(ctx, obj, first, second, halfA2Value, byteA5Value);
}

/* Resets obj's parameters for a new use: clear_obj_fields first (it may clear bit 2 of halfA0 in
 * the object word0 points to), then set_obj_params_b stores word0, word4, halfA0 and byteA4. */
void reset_obj_params_b(void *ctx, struct ScriptObj *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4)
{
    clear_obj_fields(ctx, obj, (struct ScriptObj *)word0);
    set_obj_params_b(ctx, obj, word0, word4, halfA0, byteA4);
}

struct SpriteModeBits
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 hi5 : 5;
};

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
u8 flags_vars_set_obj_state(void *ctx, struct ScriptObj *obj, struct FlagRec *sub, u8 wait, u8 flip)
{
    struct FlagRecBits *rec = (struct FlagRecBits *)sub;
    u8 prevFlip = rec->b6;

    rec->b6 = prevFlip ^ flip;
    if (wait != 0)
    {
        obj->word9C = wait;
        obj->halfA0 |= 0x20;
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
void tick_obj_timer(void *ctx, struct ScriptObj *obj)
{
    s32 t = obj->word9C - 1;

    obj->word9C = t;
    if (t == 0)
    {
        obj->halfA0 &= 0xFFEF;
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
u32 cmd_set_var_lang(void *ctx, struct ScriptObj *script, struct VarCmd *cmd, u32 midSlots)
{
    u32 lang;

    if (cmd->word4 == 0)
    {
        lang = gSys.lang8C0;
    }
    set_var(midSlots, (u8 *)script + 0x18, 0, 0, cmd->index, lang);
    return 1;
}

/* Script idle request (struct IdleRequest, read past its flag word): when the flag is 0, schedules the
   serial timer with its delay (a), frame count (b) and final state (c). Returns 1 either way. */
u32 request_if_idle(void *ctx, void *unused, u32 *rec)
{
    u32 flag = *rec++;

    if (flag == 0)
    {
        serial_schedule(((u16 *)rec)[0], ((u16 *)rec)[2], rec[2]);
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
u32 set_obj_if_cmp(void *ctx, struct ScriptObj *obj, struct CmpRecord *rec)
{
    if ((u8)compare_op(ctx, rec->op, rec->a, obj->word98))
    {
        obj->word0 = rec->value;
    }
    return 1;
}

/* Pops the top entry off the object's entry stack: the count goes down by one and the freed entry is cleared. */
u32 pop_obj_entry(void *ctx, struct ScriptObj *obj)
{
    u8 *count = &obj->countA6;
    u32 idx;

    *count = *count - 1;
    idx = obj->countA6;
    *(u32 *)((u8 *)obj + 0x58 + (idx << 2)) = 0;
    return 1;
}

/* Script command: stores the word at src in obj->word98, the value later set-if tests compare against (see set_obj_if_cmp). Returns 1 (done). */
u32 set_obj_word_98(void *ctx, struct ScriptObj *obj, u32 *value)
{
    obj->word98 = *value;
    return 1;
}

/* Appends the word at src to the object's entries table (the slot at countA6, 4 bytes each at +0x58) and bumps countA6. Returns 1. */
u32 push_obj_entry(void *ctx, struct ScriptObj *obj, u32 *src)
{
    *(u32 *)((u8 *)obj + 0x58 + (obj->countA6 << 2)) = *src;
    obj->countA6++;
    return 1;
}

/* table[0] is the number of entries, table[1..] the entries (0 = none). Picks one at random and, if it isn't 0, writes it to *out. Always returns 1. */
u32 pick_random_entry(void *ctx, u32 *out, u32 *table)
{
    s32 count = table[0];
    u32 rnd = mt19937_next();
    s32 index = rand_below(count, rnd);
    u32 entry = table[index + 1];

    if (entry != 0)
    {
        *out = entry;
    }
    return 1;
}

/* Script command: stores a random number below cmd->word4 in the variable cmd->index (set_var on the
   object's variable block; mid selects the variable table). Always returns 1. */
u32 random_obj_placement(void *ctx, struct ScriptObj *obj, struct VarCmd *cmd, u32 mid)
{
    s32 range = cmd->word4;
    u32 rnd = mt19937_next();
    s32 pick = rand_below(range, rnd);

    set_var(mid, (u8 *)obj + 0x18, 0, 0, cmd->index, pick);
    return 1;
}

/* Script command 61: sets the link key mask (gUnk_03000D3C, see set_link_slot_mask) from the halfword rec points
 * to. Returns 1. */
u32 call_b0c0(void *ctx, void *unused, u16 *rec)
{
    set_link_slot_mask(*rec);
    return 1;
}

/* Script key match: tests the keys held in gSys.keys2E against rec's mask (its kind picks the
 * form of the test; rec->flag bit 0 inverts it). When the test holds, stores rec->value in *out.
 * Always returns 1. */
u32 copy_on_key_match_a(void *ctx, u32 *out, struct KeyMatchRecord *rec)
{
    u32 held = gSys.keys2E;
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
            *out = rec->value;
        }
    }
    else if ((test & held) == mask)
    {
        *out = rec->value;
    }
    return 1;
}

/* Script command: copies rec->value to *out when the key state matches rec. rec->flag bit 1 picks the
   key word (keys28, or keys2A when flag is 0 or 1); rec->kind 0 tests that none of the masked keys is
   held, kind 1 that every key outside the mask is held; rec->flag bit 0 inverts the test. Returns 1. */
u32 copy_on_key_match_b(void *ctx, u32 *out, struct KeyMatchRecord *rec)
{
    u32 keys = gSys.keys28;
    u32 mask;
    u32 want;
    u32 kind;

    if (((s32)rec->flag >> 1) == 0)
        keys = gSys.keys2A;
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
            *out = rec->value;
        }
    }
    else if ((want & keys) == mask)
    {
        *out = rec->value;
    }
    return 1;
}

/* Script command: sets the variable named by cmd->index to the keys held in gSys.keys2E. ctx is unused.
   Returns 1. */
u32 set_var_from_keys(void *ctx, struct ScriptObj *script, struct VarCmd *cmd, u32 midSlots)
{
    set_var(midSlots, (u8 *)script + 0x18, 0, 0, cmd->index, gSys.keys2E);
    return 1;
}

/* Script command: sets variable src->index to a key word picked by src->group: 0 takes keys2A, 1 takes keys28,
   any other group gives 0. Returns 1. */
u32 set_var_from_key_group(void *ctx, struct ScriptObj *obj, struct KeyGroupRecord *src, u32 mid)
{
    u16 keys = src->group;

    if (keys == 0)
    {
        keys = gSys.keys2A;
    }
    else if (keys == 1)
    {
        keys = gSys.keys28;
    }
    else
    {
        keys = 0;
    }
    set_var(mid, (u8 *)obj + 0x18, 0, 0, src->index, keys);
    return 1;
}

/* Script command: blocks the pad keys not in *src. The low 10 bits of the key word at gSys+0x78
 * (enable78, the blocked keys) get the complement of the keep mask in *src, then the keys are
 * polled. Returns 1 (done). */
u32 set_key_ignore_mask(void *ctx, void *unused, u32 *src)
{
    struct KeyWord
    {
        u16 low : 10;
        u16 high : 6;
    };
    struct SysKeysRam
    {
        u8 filler0[0x78];
        struct KeyWord keys;
    };
    struct SysKeysRam *sys = (struct SysKeysRam *)&gSys;
    u16 blocked = ~*src & 0x3FF;

    sys->keys.low = blocked;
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
    u8 *sys = (u8 *)&gSys;

    ((struct KeyModeBits16 *)(sys + 0x78))->f2 = *mode;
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
        gSys.oneFrame7C |= *src;
        break;
    case 1:
        gSys.setByGame7A |= *src;
        break;
    case 2:
        gSys.setByGame7A &= ~*src;
        break;
    }
    return 1;
}

/* Script command: evaluates the record's comparison (compare_op on a and b). When the result equals
 * rec->expect, stores rec->value at dest. Always returns 1 (the command is done). */
u32 copy_if_cmp_match(void *ctx, u32 *dest, struct CmpMatchRecord *rec)
{
    u8 matched = compare_op(ctx, rec->op, rec->a, rec->b);

    if (matched == rec->expect)
    {
        *dest = rec->value;
    }
    return 1;
}

/* Script command: applies args->op to args->value and args->operand, keeps the result in args->value
 * and stores it in script variable args->var. */
u32 binary_op_and_set_var(void *ctx, u8 *obj, struct BinaryOpArgs *args, u32 vars, void *flagsA, u32 flagsB)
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
    set_var(vars, obj + 0x18, flagsA, flagsB, args->var, args->value);
    return 1;
}

/* Script command: copies one field of a party member into a script variable. args holds the variable index,
 * the party slot and the field selector: 0 = unkE, 1 = unk12, 2 = unk14, 3 = unk18. The result is stored with
 * set_var in the variable table vars, and the command returns 1 (done). */
u32 cmd_store_obj_field(void *ctx, struct ScriptObj *obj, u32 *args, u32 vars)
{
    u32 varIndex = *args++;
    struct FieldObj *partyMember = (struct FieldObj *)gParty + *args++;
    u32 value;

    switch ((s32)*args)
    {
    case 0:
        value = partyMember->unkE;
        break;
    case 1:
        value = partyMember->unk12;
        break;
    case 2:
        value = partyMember->unk14;
        break;
    case 3:
        value = partyMember->unk18;
        break;
    }
    set_var(vars, (u8 *)obj + 0x18, 0, 0, (s16)varIndex, value);
    return 1;
}

/* Script command: stores one field of the timer gCurObj (see timer_set_time) in script variable
   args[0]; args[1] picks it: 0 hours (0x22), 1 minutes (0x23), 2 hundredths (0x25), 3 the third
   value timer_set_time got (0x24). Returns 1 (go on). */
u32 store_obj_byte_to_var(void *ctx, struct ScriptObj *obj, u32 *args, u32 vars)
{
    s32 field = args[1];
    switch (field)
    {
    case 0:
        set_var(vars, (u8 *)obj + 0x18, 0, 0, *(s16 *)args, *(s8 *)(gCurObj + 0x22));
        break;
    case 1:
        set_var(vars, (u8 *)obj + 0x18, 0, 0, *(s16 *)args, *(s8 *)(gCurObj + 0x23));
        break;
    case 2:
        set_var(vars, (u8 *)obj + 0x18, 0, 0, *(s16 *)args, *(s8 *)(gCurObj + 0x25));
        break;
    case 3:
        set_var(vars, (u8 *)obj + 0x18, 0, 0, *(s16 *)args, *(s8 *)(gCurObj + 0x24));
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

/* Script command for the on-screen timer gCurObj: stores +1 in its byte 0x29 when args[0] is 0, otherwise -1 (0xFF). */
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

void timer_set_time(void *obj, s8 h, s8 m, s8 s);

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

/* Script command: if an active entry in the four-entry list has id *id (0x3F matches any entry),
 * the script jumps to state->word14. Otherwise it falls through. Returns 0 on a jump, 1 otherwise. */
u32 branch_if_list_entry(void *ctx, struct ListEntry **list, struct BranchState *state, u32 *id)
{
    struct ListEntry *entry;
    s16 slot;

    slot = 0;
    entry = *list;
    for (; slot <= 3; slot++, entry++)
    {
        if (entry->active != 0)
        {
            if (entry->id == *id || *id == 0x3F)
            {
                state->word0 = state->word14;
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

/* Script command: finds the active entry in the four-entry list whose id is *id and clears it
 * (slot_obj_clear), then stops. Always returns 1 so the script moves on. */
u32 clear_list_entry(void *ctx, struct ListEntry **list, u32 *unused, u32 *id)
{
    struct ListEntry *entry;
    s16 slot;

    slot = 0;
    entry = *list;
    for (; slot <= 3; slot++, entry++)
    {
        if (entry->active != 0 && entry->id == *id)
        {
            slot_obj_clear(list, slot);
            break;
        }
    }
    return 1;
}

/* Sets script variable *varIndex (in the object's variable block) to the text box's selected choice
 * (the cursor byte at +0x30 of gUnk_03000FB8). */
u32 set_var_from_text_byte(void *ctx, struct ScriptObj *obj, s16 *varIndex, u32 midSlot)
{
    set_var(midSlot, (u8 *)obj + 0x18, 0, 0, *varIndex, gUnk_03000FB8[0x30]);
    return 1;
}

/* Text script command: if the text box's selected choice (the byte at +0x30 of gUnk_03000FB8) equals
   args[0], stores args[1] to *dst. Always returns 1. */
u32 store_if_text_byte(void *ctx, u32 *dst, u32 *args)
{
    if (gUnk_03000FB8[0x30] == args[0])
    {
        *dst = args[1];
    }
    return 1;
}

/* Script op: if bit args[0] of the state's slot-flag byte (0x1B2) is set, copies args[1] to *dst. Always returns 1. */
u32 copy_if_slot_bit(void *ctx, struct ScriptObj *obj, u32 *dst, u32 *args)
{
    u8 *state = (u8 *)obj->word4;
    s32 slotBits = state[0x1B2];

    if (((slotBits >> *args++) & 1) != 0)
    {
        *dst = *args;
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
        set_ramp0_target(((u8 *)rec)[4], ((u8 *)rec)[0]);
    }
    return 1;
}

/* Script command for the sound slots. Op 0 sets the slot's value to -1 (set_slot_value(id, -1)),
   op 1 stops song args[0] (or every song when it is 0), and op 2 waits while the sound args[0]
   is playing: then it jumps to state->word14 and ends this command with 0. Returns 1 to carry on
   with the script. */
u32 slot_value_cmd(void *ctx, struct BranchState *state, u32 *args)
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
            state->word0 = state->word14;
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
        slot_set_mode(args[0], args[2], (u8)args[1]);
        break;
    case 2:
        set_slot_fields(args[0], (u8)args[2], (u8)args[1]);
        break;
    case 3:
        set_slot_fields_45(args[0], (u8)args[2], (u8)args[1]);
        break;
    }
    return 1;
}

/* Script command for the sound slots. Op 0 and 1 set the slot's song (volume -1 or 0xFF),
 * ops 2 and 3 set its level and period. Op 4 is a sub-command: 0 and 1 reset the slot, 2
 * jumps to state->word14 when the slot's bit is set and ends this command with 0.
 * Returns 1 to carry on with the script. */
u32 slot_target_cmd(void *ctx, struct BranchState *state, u32 *args)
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
        set_slot_fields(args[0], 0xFF, (u8)args[1]);
        break;
    case 3:
        set_slot_fields(args[0], 0, (u8)args[1]);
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
                state->word0 = state->word14;
                return 0;
            }
            break;
        }
        break;
    }
    }
    return 1;
}

/* Script command: stores the argument in the text box state's unk32 byte (offset 0x32 of gUnk_03000FB8). */
u32 set_text_window_32(void *ctx, void *unused, u32 *arg)
{
    u8 *box = gUnk_03000FB8;
    u32 value = *arg;

    box[0x32] = value;
    return 1;
}

/* Runs one step of a command's record list. Sel 0 bumps record *args (see bump_record). Sel 1 looks at
   record *args of the table at st[1]: if it is not pending, the thread jumps to its saved target
   (thread[5] goes to thread[0]) and the command returns 0; otherwise it returns 1. */
u32 bump_or_branch_record(void *unused, u32 *st, u32 *thread, u32 *args)
{
    u32 sel = *args++;
    u8 *rec;

    switch (sel)
    {
    case 0:
        bump_record(st, (u16)*args);
        break;
    case 1:
        rec = (u8 *)st[1];
        rec += *args * 0x4C;
        if ((rec[0x42] << 29) >= 0)
        {
            thread[0] = thread[5];
            return 0;
        }
        break;
    }
    return 1;
}

/* Script command: copies the map rectangles to VRAM. The argument is a slot number 0-4 (that slot's
 * rectangle is cleared, then copied); anything larger clears all active slots and copies the
 * rectangles named by the block's mask at 0x1B3. Ends by clearing the cursor flag at 0x31. */
u32 map_rects_cmd(void *ctx, struct ScriptObj *obj, void *unused, u32 *slotArg)
{
    if ((s32)*slotArg <= 4)
    {
        clear_slot_rect(obj, (u16)*slotArg);
        copy_map_rects(obj, (u8)((0x1000000 << *slotArg) >> 24));
    }
    else
    {
        clear_active_slot_rects(obj);
        copy_map_rects(obj, *((u8 *)obj->word4 + 0x1B3));
    }
    gUnk_03000FB8[0x31] = 0;
    return 1;
}

/* Tests bit args[0] of the byte at 0x1B4 in the object's block. If it is set, moves the branch state to its
   word14 target (word0 = word14) and returns 0; otherwise returns 1. */
u32 branch_if_state_bit(void *ctx, struct ScriptObj *obj, struct BranchState *state, u32 *args)
{
    u8 *block = (u8 *)obj->word4;
    s32 bits = block[0x1B4];

    if (((bits >> *args) & 1) != 0)
    {
        state->word0 = state->word14;
        return 0;
    }
    return 1;
}

extern u8 gTextWidthTable[];

/* Draws one text item from its record: the size word gives the box width (high byte) and the glyph height (low byte, looked up in gTextWidthTable), and the style word is repacked into the draw flags. */
u32 draw_text_item_raw(void *ctx, void *obj, void *unused, struct TextItemRec *rec)
{
    u32 size = rec->wordC;
    u32 style = *(u32 *)((u8 *)rec + 0x14);
    u32 width = (u8)((s32)size >> 8);
    u32 height = gTextWidthTable[(size & 0xFF) << 1];
    u16 flags;

    flags = ((style << 2) & 0x800) | (((style - 0x80) << 1) & 0x300) | ((style << 1) & 0xC0) | (style & 0x1F);
    draw_text_prim(obj, rec->byte0, rec->half4, rec->half8, width, height, rec->half10, flags, rec->byte18, rec->word1C);
    return 1;
}

/* Draws one text item from its record with the draw flags already stored in it (draw_text_item_raw repacks the style word instead). */
u32 unknown_thumb_080eb9e0(void *ctx, void *holder, void *unused, struct TextItemRec *rec)
{
    draw_text_prim(holder, rec->byte0, rec->half4, rec->half8, (u8)(rec->wordC >> 8), (u8)rec->wordC, rec->half10, rec->half14, rec->byte18, rec->word1C);
    return 1;
}

/* Starts a countdown on the script object from *count (its word9C). A nonzero count sets halfA0 bit 0x10 and
   returns 0 (the script waits); a zero count returns 1 (nothing to wait for). */
u32 set_obj_word9c_flag(void *ctx, struct ScriptObj *obj, u32 *count)
{
    u32 result;

    obj->word9C = *count;
    if (obj->word9C != 0)
    {
        obj->halfA0 |= 0x10;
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
u32 set_obj_word0_saved(void *ctx, struct ScriptObj *obj, u32 *record)
{
    if (record[0] == 1)
    {
        obj->word10 = obj->word0;
    }
    obj->word0 = record[1];
    return 1;
}

/* Undoes set_obj_word0_saved: if a word0 was stashed in word10, puts it back and clears the stash;
   otherwise copies the current word0 into word4. Always returns 1. */
u32 restore_obj_word0(void *ctx, struct ScriptObj *obj)
{
    register u32 saved asm("r2") = obj->word10;

    if (saved == 0)
    {
        obj->word4 = obj->word0;
    }
    else
    {
        obj->word0 = saved;
        obj->word10 = 0;
    }
    return 1;
}

/* Sets the object's cursor (word4) to its current script position (word0) and clears the stash (word10).
   Always returns 1. */
u32 reset_cursor(void *ctx, struct ScriptObj *obj)
{
    obj->word4 = obj->word0;
    obj->word10 = 0;
    return 1;
}

u8 step_effect_slot(u8 *owner, u32 index, u8 *state);
extern u8 *gEffectState;
extern u8 *gUnk_03000FC0;
void decode_stream_run(u8 *record, u32 *buf, u8 *gfx, u8 *vars, u8 *extra, u32 kind);
u32 obj_command_dispatch(u8 *owner, u8 *obj, u8 *record, u32 *buf);
void obj_advance_axes(u8 *obj);
void advance_obj_motion(u8 *obj, u8 **objs);
void sprites_obj_step_move(u8 *list);
/* Runs one frame for the objects in the owner's list (list at owner + 0x14, object count at + 0x10B,
   object pointers from + 0x28): first each object's effect stream, dispatching its commands until it
   finishes, then each object's axes and its motion, actor callback or sprite step, by its state flags. */
void update_owner_objects(u8 *owner)
{
    u8 *objList;
    s16 count;
    s16 i;
    u8 *obj;
    u8 *objPtr;
    u8 *state;
    u32 done;
    u32 cmdArgs[13];
    u8 **objs;
    u8 *moved;
    u8 *actor;

    objList = *(u8 **)(owner + 0x14);
    count = objList[0x10B];
    for (i = 0, objs = (u8 **)(objList + 0x28); i < count; i++, objs++)
    {
        obj = *objs;
        if (obj[0x216] & 0x20)
            continue;
        state = obj + 0x58;
        if (*(u16 *)(state + 0xA0) & 0x1B6)
            continue;
        set_var((u32)(gEffectState + 0x4B0), obj + 0x70, gUnk_03000FC0 + 0x38C, 0, 0x33, i);
        objPtr = *objs;
        if ((state[0xA0] ^ 1) & 1)
            continue;
        done = (u8)step_effect_slot(owner, (u32)objPtr, state);
        while (done == 0)
        {
            decode_stream_run(state, cmdArgs, gUnk_03000FC0, gEffectState + 0x4B0, gUnk_03000FC0 + 0x38C, done);
            if ((u8)obj_command_dispatch(owner, objPtr, state, cmdArgs) == 0)
                break;
            done = (u8)step_effect_slot(owner, (u32)objPtr, state);
        }
    }

    i = (*(u8 **)(owner + 0x14))[0x10B];
    objs = (u8 **)(*(u8 **)(owner + 0x14) + 0x28);
    for (; i > 0; i--, objs++)
    {
        moved = *objs;
        state = moved + 0x58;
        obj_advance_axes(moved);
        if ((*(u16 *)(state + 0xA0) & 0x42) && !(*(u16 *)(state + 0xA0) & 0x84))
        {
            if (!((*objs)[0x216] & 0x20))
                advance_obj_motion(*objs, (u8 **)(*(u8 **)(owner + 0x14) + 0x28));
        }
        else if ((*(u16 *)(state + 0xA0) & 0x484) == 0x400)
        {
            actor = *objs;
            if ((actor[0x20C] & 1)
                && (!(actor[0x216] & 0x20)
                    || ((actor[0x20E] & 0x38) == 0x18 && *(u8 **)(actor + 0x344) != NULL
                        && ((*(u8 **)(actor + 0x344))[0x20C] & 1)))
                && ((actor[0x20E] & 0x38) != 0x18 || (actor[0x33C] & 7) == 1))
            {
                (*(void (**)(u8 *, u8 *))(actor + 0x198))(*(u8 **)(owner + 0x14), actor);
            }
        }
        else if (*(u16 *)(state + 0xA0) & 0x100)
        {
            if (!((*objs)[0x216] & 0x20))
                sprites_obj_step_move(*(u8 **)(owner + 0x14));
        }
    }
}

struct ObjSubState
{
    u8 filler0[0x214];
    u8 unk214;
    u8 filler215[0x294 - 0x215];
    struct FlagRec *sub;
};

struct Lo3Bits
{
    u8 lo3 : 3;
    u8 hi5 : 5;
};

void obj_apply_state_b(void *obj);

/* Per-frame update of an object's animation sub-state. Unless its sprite is in pose mode 2 it is put
 * in play mode 1. While the sprite's bit 3 is set, the script object's countdown (word9C) runs: when
 * it reaches 0, an animation-then-idle entity (halfA0 bit 0x200, REC_ANIM_THEN_IDLE) goes back to
 * state 0 and clears its flags, anything else applies state B and toggles the 0x20 bit. Until then
 * the sprite is held in mode 0. */
void update_obj_sub_state(void *ctx, struct ObjSubState *obj, struct ScriptObj *other)
{
    if ((obj->sub->unk12 & 6) != 2)
        ((struct SpriteModeBits *)&obj->sub->unk12)->mode = 1;
    if (obj->sub->unk12 & 8)
    {
        if (--other->word9C == 0)
        {
            if (other->halfA0 & 0x200)
            {
                ((struct Lo3Bits *)&obj->unk214)->lo3 = 0;
                other->halfA0 &= 0xFDDF;
                return;
            }
            obj_apply_state_b(obj);
            other->halfA0 ^= 0x20;
        }
        ((struct SpriteModeBits *)&obj->sub->unk12)->mode = 0;
    }
}

/* gEffectState + 0x544..0x55A as step_effect_slot uses them (struct EffectKeyState in code_080EDB40.c) */
struct EffectSlotState
{
    u8 filler0[0x544];
    u8 slotObj[2];   /* owner list index of the object each motion slot moves */
    u8 slotValue[2]; /* the byte the object gets (bits 5-7 also go to its +0x24 low bits) */
    u8 unk548;
    u8 filler549[0x550 - 0x549];
    u32 motionMask;  /* motion slots in use */
    u16 keys[3];
    u8 bit0 : 1;
    u8 keySet : 1;   /* a key filter is set */
    u8 slot0 : 1;    /* the key was set for slot 0 */
    u8 mode : 3;
    u8 bros : 2;     /* bros 0 and 1 marked themselves */
};

/* the object's flag byte +0x20D, bit 0 */
struct ObjFlag20D
{
    u8 filler0[0x20D];
    u8 bit0 : 1;
    u8 rest : 7;
};

/* the object fields step_effect_slot gives a finished motion slot's value */
struct EffectSlotObj
{
    u8 filler0[2];
    u8 unk2;
    u8 filler3[0x24 - 0x3];
    u8 unk24;
    u8 filler25[0x2A - 0x25];
    u8 unk2A;
    u8 filler2B[0xF8 - 0x2B];
    u16 unkF8;
    u8 fillerFA[0x20C - 0xFA];
    u8 unk20C;
    u8 filler20D[0x214 - 0x20D];
    u8 unk214;
};

void apply_key_filter(u8 *list, u32 keep);

/* Reset the object for `mode` (0-4, anything else takes the fallback path below): each mode names one of the effect state's object slots, and the slot's bit in the effect flags decides whether it is reset. Mode 2 also clears the link flags of the two objects it pairs with. */
void set_obj_mode(u8 *owner, u8 *obj, u8 mode, u32 arg)
{
    u8 *slot;

    switch (mode)
    {
    case 4:
        if (obj != NULL && ((obj[0xF8] ^ 1) & 1))
            reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)(obj + 0x58), arg, 0, 1, 0xFF);
        break;
    case 2:
    {
        u8 *effect = gEffectState;

        slot = effect + 0xA8;
        if ((effect[0x148] ^ 1) & 1)
        {
            u8 *pair;

            reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)slot, arg, 0, 1, 0xFF);
            pair = *(u8 **)(owner + 0x14);
            if ((*(u8 **)(pair + 0x28))[0x20D] & 1)
            {
                u8 *flags_byte = gEffectState + 0x55A;
                u32 hi_bits = *flags_byte >> 6;

                hi_bits &= 0xFFFE;
                hi_bits <<= 6;
                *flags_byte = (*flags_byte & 0x3F) | hi_bits;
                ((struct ObjFlag20D *)*(u8 **)(pair + 0x28))->bit0 = 0;
            }
            if ((*(u8 **)(pair + 0x2C))[0x20D] & 1)
            {
                u8 *flags_byte = gEffectState + 0x55A;
                u32 hi_bits = *flags_byte >> 6;

                hi_bits &= 0xFFFD;
                hi_bits <<= 6;
                *flags_byte = (*flags_byte & 0x3F) | hi_bits;
                ((struct ObjFlag20D *)*(u8 **)(pair + 0x2C))->bit0 = 0;
            }
            if (!(gEffectState[0x55A] & 2))
                apply_key_filter(*(u8 **)(owner + 0x14), 0x3FF);
            break;
        }
    }
        /* fall through */
    case 3:
    {
        u8 *effect = gEffectState;

        slot = effect + 0x150;
        if (((effect[0x1F0] ^ 1) & 1) && (effect[0x55A] & 1))
            reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)slot, arg, 0, 1, 0xFF);
        break;
    }
    case 0:
        slot = gEffectState;
        if ((slot[0xA0] ^ 1) & 1)
            reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)slot, arg, 0, 1, 0xFF);
        break;
    case 1:
    {
        u8 *effect = gEffectState;

        slot = effect + 0x1F8;
        if ((effect[0x298] ^ 1) & 1)
            reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)slot, arg, 0, 1, 0xFF);
        break;
    }
    default:
        if (obj != NULL && ((obj[0xF8] ^ 1) & 1))
        {
            reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)(obj + 0x58), arg, 0, 1, 0xFF);
            break;
        }
        {
            u8 *effect = gEffectState;

            slot = effect + 0xA8;
            if ((effect[0x148] ^ 1) & 1)
            {
                u8 *pair;

                reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)slot, arg, 0, 1, 0xFF);
                pair = *(u8 **)(owner + 0x14);
                if ((*(u8 **)(pair + 0x28))[0x20D] & 1)
                {
                    u8 *flags_byte = gEffectState + 0x55A;
                    u32 hi_bits = *flags_byte >> 6;

                    hi_bits &= 0xFFFE;
                    hi_bits <<= 6;
                    *flags_byte = (*flags_byte & 0x3F) | hi_bits;
                    ((struct ObjFlag20D *)*(u8 **)(pair + 0x28))->bit0 = 0;
                }
                if ((*(u8 **)(pair + 0x2C))[0x20D] & 1)
                {
                    u8 *flags_byte = gEffectState + 0x55A;
                    u32 hi_bits = *flags_byte >> 6;

                    hi_bits &= 0xFFFD;
                    hi_bits <<= 6;
                    *flags_byte = (*flags_byte & 0x3F) | hi_bits;
                    ((struct ObjFlag20D *)*(u8 **)(pair + 0x2C))->bit0 = 0;
                }
                if (!(gEffectState[0x55A] & 2))
                    apply_key_filter(*(u8 **)(owner + 0x14), 0x3FF);
                break;
            }
            slot = effect + 0x150;
            if (((effect[0x1F0] ^ 1) & 1) && (effect[0x55A] & 1))
            {
                reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)slot, arg, 0, 1, 0xFF);
                break;
            }
        }
        {
            u8 *effect = gEffectState;

            slot = effect + 0x1F8;
            if ((effect[0x298] ^ 1) & 1)
            {
                reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)slot, arg, 0, 1, 0xFF);
                break;
            }
            if ((effect[0xA0] ^ 1) & 1)
                reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)effect, arg, 0, 1, 0xFF);
        }
        break;
    }
}

u8 step_effect_slot(u8 *owner, u32 index, u8 *state)
{
    struct ScriptObj *slot = (struct ScriptObj *)state;
    struct EffectSlotState *st;
    struct EffectSlotState *ks;
    u8 cur;

    if (slot->word0 != slot->word4)
        return 0;
    if (slot->halfA0 & 8)
    {
        u8 *other;
        u8 k = slot->byteA4;

        if (k <= 3)
            other = gEffectState + k * 0xA8;
        else
            other = *(u8 **)(*(u8 **)(owner + 0x14) + k * 4 + 0x18) + 0x58;
        ((struct ScriptObj *)other)->halfA0 &= ~4;
        slot->halfA0 &= ~8;
    }
    if (index == 0)
    {
        struct EffectSlotState *es = (struct EffectSlotState *)gEffectState;
        u16 n = es->unk548 - 1;
        u32 *mask = &es->motionMask;
        u32 bit = 1 << n;

        if (*mask & bit)
        {
            struct EffectSlotObj *obj;

            *mask &= ~bit;
            obj = *(struct EffectSlotObj **)(*(u8 **)(owner + 0x14) + es->slotObj[n] * 4 + 0x28);
            obj->unkF8 &= ~0x80;
            obj->unk2A = es->slotValue[n];
            obj->unk2 = es->slotValue[n];
            if ((obj->unk20C & 0x10) || (obj->unk214 & 7) == 3 || (obj->unk214 & 7) == 4)
                ((struct Lo3Bits *)&obj->unk24)->lo3 = ((struct EffectSlotState *)gEffectState)->slotValue[n] >> 5;
        }
    }
    if (slot->halfA0 & ~0x403)
        return 1;
    if (slot->word8 != 0)
    {
        slot->word0 = slot->word8;
        slot->word4 = slot->wordC;
        slot->halfA0 = slot->halfA2;
        slot->byteA4 = slot->byteA5;
        slot->wordC = 0;
        slot->word8 = 0;
        slot->halfA2 = 0;
        slot->byteA5 = 0;
        return 0;
    }
    slot->halfA0 &= ~1;
    if (index != 0)
        return 1;
    st = (struct EffectSlotState *)gEffectState;
    cur = st->unk548;
    if (cur == 1)
    {
        u8 *list = *(u8 **)(owner + 0x14);

        {
            struct ObjFlag20D *bro = (struct ObjFlag20D *)*(u8 **)(list + 0x28);
            u8 old = bro->bit0;

            bro->bit0 = old | (cur & ~st->bros);
        }
        {
            struct ObjFlag20D *bro = (struct ObjFlag20D *)*(u8 **)(list + 0x2C);
            u8 old = bro->bit0;

            bro->bit0 = old | (~((struct EffectSlotState *)gEffectState)->bros >> 1 & cur);
        }
    }
    ks = (struct EffectSlotState *)gEffectState;
    if (!ks->keySet)
    {
        if (ks->unk548 == 1)
            apply_key_filter(*(u8 **)(owner + 0x14), 0);
    }
    else if (!ks->slot0 && ks->mode == ks->unk548)
    {
        struct EffectSlotState *after;
        u32 x;
        s8 *flags;
        s32 bit2;
        s32 bit1;

        apply_key_filter(*(u8 **)(owner + 0x14), ks->keys[0]);
        after = (struct EffectSlotState *)gEffectState;
        x = after->keys[0] != 0;
        flags = (s8 *)after + 0x55A;
        bit2 = x << 2;
        *flags = (*flags & ~4) | bit2;
        bit1 = x << 1;
        *flags = (*flags & ~2) | bit1;
        ((struct EffectSlotState *)gEffectState)->mode = 0;
    }
    return 1;
}
