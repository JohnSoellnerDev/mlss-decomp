/* Script commands on owner parts and slot nodes, with small text-entry and slot helpers. */

#include "global.h"
#include "struct/owner_obj.h"
#include "struct/slot_table.h"
#include "struct/slot_pos.h"
#include "gfx/sprite_objects.h"
#include "script/object_cmds.h"
#include "script/part_cmds.h"
#include "script/scene_task.h"
#include "system/agb_main.h"

u32 restore_obj_word0(void *, void *);

struct SlotEntry
{
    void *sprite;
    u16 unk4;
    u16 unk6;
    u16 unk8;
    u16 unkA;
    u8 objIndex; /* the slot object (0-11) the sprite follows while `follow` is set */
    u8 count0D;
    u8 follow;
    u8 flag0F;
};

struct PartCtl
{
    u8 filler0[0x1A0];
    u16 unk1A0;
};

struct HeapOwner
{
    void *block;
};

struct WorldSlotTable
{
    u8 filler0[0x58];
    u8 *slots[8];
};

extern u8 *gWorld;
extern void (*gMemRoutines)(u32 a, void *b, u32 c);
extern const u8 gTextEntryTag[];
extern const u8 gLayerEntryTag[];
extern u8 *gCurObj;
void flags_vars_setup_bg_layer(void *holder, u32 zero, u32 flags, void *block, u32 a4, u32 a5, void *a6, void *a7, void *a8);
extern u8 *gWorkBuf;
void set_var(u8 *mid, u8 *low, u8 *flagsA, u8 *flagsB, s16 index, u32 value);

void *init_text_obj(void *mem, u32 a, u32 b, u32 c);
u32 load_u32(void *p);
void reset_obj_params_b(void *ctx, void *obj, u32 a, u32 b, u16 s5, u8 s6);
u32 restore_obj_word0(void *ctx, void *obj);
void unpack_stream_values(u8 *a, u32 *stream, u32 *p1, u32 *p2, u32 *p3);
void slot_set_value(struct OwnerObj *obj, u32 idx, s32 value, u32 flag);
void slot_set_vec(u32 idx, s32 x, s32 y, s32 z, u32 flag);
void slot_start_motion(u32 idx, u32 flag);
extern u8 *gUnk_03000FC0;
void decode_stream_run(u8 *rec, u32 *buf, u8 *block, u8 *p3, u8 *p4, u8 *advanced);

struct CurFlags28
{
    u8 lo2 : 2;
    u8 mid4 : 4;
    u8 hi2 : 2;
};

struct WorkRec
{
    u8 filler0[0xD0];
};

struct SlotIdxLo4
{
    u8 filler0[0xFD];
    u8 lo4 : 4;
};

struct WorldFlagsB
{
    u8 filler0[0xB];
    u8 bit0 : 1;
    u8 bit1 : 1;
};

/*
 * Script command: args[0] picks a slot record (slots 0-7 come from the world's slot table, the others from
 * the work buffer's pool). When the record's word at +0x94 being zero differs from args[1], stores args[2]
 * into *out. Returns 1.
 */
u32 cmd_slot_flag_copy(struct OwnerObj *obj, u32 *out, u32 *args)
{
    u32 isZero = 0;
    s32 idx = args[0];
    u8 *entry;

    if (idx < 8)
    {
        struct WorldSlotTable *world = (struct WorldSlotTable *)gWorld;
        u32 offset = idx * sizeof(u8 *);
        u32 slots = (u32)world->slots;
        slots += offset;
        entry = *(u8 **)slots + 8;
    }
    else
    {
        u32 offset;
        u8 **work = (u8 **)&gWorkBuf;
        offset = sizeof(struct WorkRec) * idx;
        offset += (u32)*work;
        entry = (u8 *)offset + 0x300;
    }
    if (*(u32 *)(entry + 0x94) == 0)
        isZero = 1;
    if (isZero != args[1])
        *out = args[2];
    return 1;
}

/* Script command: unpacks a position from the owner's stream (at 0x1C) and sets the slot it addresses, a
   value taken from stream word 4 (mode 1 when the low bits of word 3 are 1) and a motion start, then marks
   the node done in its bit 1 (0xA0). The slot index is the state byte 0x179C minus 1, or minus 7 from 7 on. */
u32 cmd_slot_set_stream(struct OwnerObj *obj, u8 *node, u32 *stream)
{
    s32 doneBit = 2;
    u8 base = obj->state[0x179C];
    u8 slot;
    u32 posX;
    u32 posY;
    u32 posZ;
    u32 valueMode;
    s32 value;

    if (base < 7)
    {
        slot = base - 1;
    }
    else
    {
        slot = base - 7;
    }
    unpack_stream_values((u8 *)obj + 0x1C, stream, &posX, &posY, &posZ);
    value = stream[4];
    valueMode = 0;
    if ((stream[3] & 3) == 1)
    {
        valueMode = 1;
    }
    slot_set_value(obj, slot, value, valueMode);
    slot_set_vec(slot, posX, posY, posZ, 0);
    slot_start_motion(slot, 1);
    *(u16 *)(node + 0xA0) |= doneBit;
    return 0;
}

/* Wait command: the source selects a world flag (0: the word at gWorld + 0x40; 1: bit 1 of the world's
   flagsB, which is cleared when read; 2: bit 0 of flagsB). Once it is set, copies rec[5] into rec[0] and
   finishes (returns 0); until then the script keeps waiting (returns 1). */
u32 cmd_wait_flag_copy(struct OwnerObj *obj, u32 *rec, u32 *p, u32 flag)
{
    switch ((s32)*p)
    {
    case 0:
        flag = *(u32 *)(gWorld + 0x40);
        break;
    case 1:
    {
        struct WorldFlagsB *bits = (struct WorldFlagsB *)gWorld;

        flag = bits->bit1;
        bits->bit1 = 0;
        break;
    }
    case 2:
        flag = ((struct WorldFlagsB *)gWorld)->bit0;
        break;
    }
    if (flag != 0)
    {
        rec[0] = rec[5];
        return 0;
    }
    return 1;
}

/* Script command: reads a slot selector and a mode word. In mode 0 it tests the slot's flags (+0xA0 of the
 * slot's 0x100-byte block in the owner's state, bit 3 ignored) and copies the next word to *dst when the
 * result matches the expected bit that follows. */
u32 cmd_owner_flag_copy(struct OwnerObj *owner, u32 *dst, u32 *args)
{
    u32 slot = (u8)(*args++ + 1);
    u32 mode = *args++;
    u32 bit;

    if (mode == 0)
    {
        u8 *base = owner->state;
        u32 flags;

        base += slot << 8;
        flags = *(u16 *)(base + 0xA0) & 0xFF7;
        bit = ((-flags) | flags) >> 31;
    }
    if (bit != *args)
    {
        return 1;
    }
    *dst = args[1];
    return 1;
}

/* Script command 0x4D: if args[0] is set, marks bit 1 of the world's byte 0x2BF, then restores the
 * owner's saved word0 (restore_obj_word0 on the owner's script object at +0x1C) from rec. */
u8 cmd_restore_word0(void *owner, void *rec, u32 *args)
{
    if (args[0] != 0)
    {
        gWorld[0x2BF] |= 2;
    }
    return restore_obj_word0((u8 *)owner + 0x1C, rec);
}

/* Record command: sets a variable of the vars block from the 16-bit argument args[0]. args[1]
   picks the part whose flag bit (word +0xA0, bit 0) is stored with it: 0 the object's state
   itself, 1 the part at index args[2] (0x100 + args[2] << 8 into the state). */
u32 cmd_owner_set_var(struct OwnerObj *obj, u8 *vars, u32 *args, u32 ctx)
{
    s32 varBase = 0x100;
    u8 *part;
    u8 *state;

    switch (args[1])
    {
    case 0:
        part = obj->state;
        state = part;
        break;
    case 1:
    {
        u32 off = (args[2] << 8) + varBase;
        u8 *st = obj->state;

        part = st + off;
        state = st;
        break;
    }
    default:
        state = obj->state;
        break;
    }
    set_var((u8 *)ctx, vars + 0x18, state + 0x1794, vars + 0xA8, *(s16 *)args, *(u16 *)(part + 0xA0) & 1);
    return 1;
}

/* VM command: picks the owner's part to test, either its state (sel 0) or the part at offset
   ((args[1] << 8) + 0x100) into the state (sel 1). If that part's flags at +0xA0 have bit 0 set, the
   command's value (args[0]) is copied to dst. Returns 1. */
u32 cmd_owner_part_copy(struct OwnerObj *owner, u32 *dst, u32 *args)
{
    u32 sel = *args++;
    u8 *part;

    switch (sel)
    {
    case 0:
        part = owner->state;
        break;
    case 1:
        part = owner->state + ((args[1] << 8) + 0x100);
        break;
    }
    if (*(u16 *)(part + 0xA0) & 1)
    {
        *dst = *args;
    }
    return 1;
}
/* Command: resets one of the owner's part records. Arg 0 picks the owner's base record, arg 1 picks
 * the record at the offset given by the next word, anything else uses `addr` directly. The record's
 * first word is copied to the one after it, its ready flag (+0xA0) is set, then a short delay runs. */
u32 cmd_owner_part_reset(struct OwnerObj *obj, u32 addr, u32 *args)
{
    u8 *part;
    s16 count;

    switch (*args++)
    {
    case 0:
        part = obj->state;
        break;
    case 1:
        part = obj->state + (((*args + 1) << 24) >> 16);
        break;
    default:
        part = (u8 *)addr;
        break;
    }
    *(u32 *)(part + 4) = *(u32 *)part;
    *(u16 *)(part + 0xA0) = 1;
    for (count = 0x17; count > 0; count--)
    {
    }
    return 1;
}

/* Script command for resetting an object's params. Parameter 0 resets the owner's own state. Parameter 1
 * resets slot `slot`'s state when that slot's flag bit is clear, and records the slot number in its low nibble.
 * Always returns 1. */
u32 cmd_reset_obj_part(struct OwnerObj *obj, u8 *state, u32 *params, u8 slot)
{
    u8 *part;

    switch (*params++)
    {
    case 0:
        part = obj->state;
        reset_obj_params_b((u8 *)obj + 0x1C, part, *params, 0, 1, 0xFF);
        break;
    case 1:
        if (slot <= 5)
        {
            part = obj->state + ((slot << 8) + 0x100);
            if (((part[0xA0] ^ 1) & 1) != 0)
            {
                reset_obj_params_b((u8 *)obj + 0x1C, part, *params, 0, 1, 0xFF);
                ((struct SlotIdxLo4 *)part)->lo4 = slot;
            }
        }
        break;
    }
    return 1;
}

/* Command handler: for part p[0] of the owner's state (0x100 bytes per part), clears the u16 at +0x7A0
   and shifts the u32 at +0x704 down into +0x700 (the previous value is dropped). Returns 1 (done). */
u32 cmd_part_shift(struct OwnerObj *obj, u32 unused, u32 *p)
{
    u8 *part = obj->state + (p[0] << 8);
    u8 *base = part + 0x700;

    *(u16 *)(part + 0x7A0) = 0;
    *(u32 *)base = *(u32 *)(base + 4);
    return 1;
}

/* Script command: searches the owner's part table (16 records of 0x100 bytes from state+0x700, or
   the one record args[1] when args[0] is 0) for an active record whose key byte is `key`. On a hit it
   copies the record's dst[5] word into dst[0] and returns 0; otherwise returns 1. */
u32 cmd_find_part_copy(struct OwnerObj *obj, u32 *dst, u32 *args, u8 key)
{
    u8 *rec = obj->state + 0x700;
    u32 count = 16;
    s16 remaining;

    if (args[0] == 0)
    {
        rec += args[1] * 0x100;
        count = 1;
    }
    remaining = count;
    if (remaining != 0)
    {
        do
        {
            if ((*(u16 *)(rec + 0xA0) & 1) != 0 && rec[0xA4] == key)
            {
                dst[0] = dst[5];
                return 0;
            }
            remaining--;
            rec += 0x100;
        } while (remaining > 0);
    }
    return 1;
}
/* Script command: args[0] == 0 sets, == 1 clears, bit 0x4 of the u16 flags at +0x7A0 of part record
 * args[1] (records are 0x100 bytes from the owner's state). Any other op does nothing. Returns 1. */
u32 cmd_part_flag4(struct OwnerObj *obj, u32 unused, u32 *args)
{
    u16 flagBit = 4;
    u8 *part = obj->state + (args[1] << 8);

    u16 *flags;

    switch (args[0])
    {
    case 0:
        flags = (u16 *)(part + 0x7A0);
        *flags |= flagBit;
        break;
    case 1:
        flags = (u16 *)(part + 0x7A0);
        *flags &= 0xFFFB;
        break;
    default:
        return 1;
    }
    return 1;
}

/* Runs a record's command stream: while node_step has more to do, decodes the next command into args
 * and runs it, stopping early when a command reports it is done. Returns 0 if the record is inactive
 * (bit 0 of byte 0xA0 clear), otherwise 1. */
u32 cmd_node_stream(struct OwnerObj *obj, u8 *rec)
{
    u32 args[13];

    if (((rec[0xA0] ^ 1) & 1) != 0)
    {
        return 0;
    }
    while ((u8)node_step((u8 *)obj, rec) == 0)
    {
        decode_stream_run(rec, args, gUnk_03000FC0, obj->state + 0x1700, obj->state + 0x1794, rec + 0xA8);
        if ((u8)run_node_command((u8 *)obj, rec, args) == 0)
        {
            return 1;
        }
    }
    return 1;
}

/* a slot object's word at 0x80: its flags (set by the slot flag commands) */
struct SlotObjFlags80
{
    u8 filler0[0x80];
    u32 flags80;
};

/* a slot node's halfword at 0xA0: its flags */
struct NodeFlagsA0
{
    u8 filler0[0xA0];
    u16 flags;
};

/* Clears flag 0x2 of a slot node once its slot object's flags word (+0x80) is zero. The node is
   slot `idx` of the owner's 16 slot nodes; the slot object is the world's slot idx for idx < 8, else
   the work buffer's object for that index. */
void cmd_slot_clear_flag2(struct OwnerObj *owner, u8 *node, u8 idx)
{
    u8 *slotObj;
    u32 slotIdx = idx;

    if (slotIdx < 8)
    {
        struct WorldSlotTable *world = (struct WorldSlotTable *)gWorld;
        u32 offset = slotIdx * sizeof(u8 *);
        u32 slots = (u32)world->slots;
        slots += offset;
        slotObj = *(u8 **)slots + 8;
    }
    else
    {
        u32 offset;
        u8 **workBuf = (u8 **)&gWorkBuf;
        offset = sizeof(struct WorkRec) * slotIdx;
        offset += (u32)*workBuf;
        slotObj = (u8 *)offset + 0x300;
    }
    if (((struct SlotObjFlags80 *)slotObj)->flags80 == 0)
        ((struct NodeFlagsA0 *)node)->flags &= 0xFFFD;
}

/* a part's byte 0xFE: its level in the low 3 bits */
struct PartLevelFE
{
    u8 filler0[0xFE];
    u8 level : 3;
    u8 hi5 : 5;
};

/* Checks the 6 parts of the owner's state (0x100 bytes apart) against node: a part still in level mode
   (flag 0x1000) must not be below node's level (one level higher when idx is past it), and a part not in
   it must have no busy bits (0xFF7). When every part passes, node's level mode (0x1000) is cleared. */
void cmd_part_scan(struct OwnerObj *obj, u8 *node, u8 idx)
{
    u8 *part;
    s32 i;
    s32 canClear;
    u16 levelBit;
    u16 busyMask;
    s32 nodeLevel;
    s32 partLevel;

    part = obj->state + 0x100;
    canClear = 1;
    i = 0;
    levelBit = 0x1000;
    busyMask = 0xFF7;
    for (; i <= 5; i++, part += 0x100)
    {
        if (part != node)
        {
            if (levelBit & *(u16 *)(part + 0xA0))
            {
                nodeLevel = ((struct PartLevelFE *)node)->level;
                partLevel = ((struct PartLevelFE *)part)->level;
                if (idx > i ? partLevel < nodeLevel + 1 : partLevel < nodeLevel)
                {
                    canClear = 0;
                    break;
                }
            }
            else
            {
                register u32 busy asm("r0") = busyMask & *(u16 *)(part + 0xA0);

                if (busy)
                {
                    canClear = 0;
                    break;
                }
            }
        }
    }
    if (canClear)
    {
        *(u16 *)(node + 0xA0) &= 0xEFFF;
    }
}

/* If the owner's state word at +0x1788 has flag 0x4000 set, clears flag 0x200 of the node's flags
 * (the u16 at +0xA0). */
void clear_node_bit9(struct OwnerObj *obj, u8 *node)
{
    if (*(u32 *)(obj->state + 0x1788) & 0x4000)
    {
        *(u16 *)(node + 0xA0) &= ~0x200;
    }
}

/* Clears flag 0x800 of the node's flags (u16 at +0xA0) once the part that the node's slot (high nibble
 * of byte 0xFD) names has no busy bit (0x20 in its flags at +0x7A0). Parts are 0x100 bytes each, from obj->state. */
void slot_clear_flag800_if_idle(struct OwnerObj *obj, u8 *node)
{
    u32 partIdx = node[0xFD] >> 4;
    u8 *state = obj->state;

    if ((*(u16 *)((partIdx << 8) + (u32)state + 0x7A0) & 0x20) == 0)
    {
        *(u16 *)(node + 0xA0) &= 0xF7FF;
    }
}

/* Gives the owner's text entry idx (see create_text_entry) a BG layer (layer, pal, gfx, bgArg,
 * mode 2, state at state+0x1790) and makes it the owner's bgEntry, after setting gCurObj's
 * halfword 0x20 (curWord20) and the 4-bit field at 0x28 (curMid4). Then gives the owner a fresh
 * slot table. */
void setup_bg_entry(struct OwnerObj *obj, u8 idx, u8 layer, u8 pal, u32 gfx, u16 bgArg, u16 curWord20, u8 curMid4)
{
    u8 *state = obj->state;
    u8 *cur = gCurObj;
    u8 **entries;
    u8 *entry;
    u8 *mem;
    u32 zero;
    s32 off;

    zero = 0;
    *(u16 *)(cur + 0x20) = curWord20;
    ((struct CurFlags28 *)(cur + 0x28))->mid4 = curMid4;
    off = idx << 2;
    entries = obj->textEntries;
    entry = *(u8 **)((u8 *)entries + off);
    obj->bgEntry = entry;
    flags_vars_setup_bg_layer(entry, layer, pal, (void *)gfx, 2, bgArg, state + 0x1790, (void *)zero, (void *)zero);
    mem = heap_alloc2(4, 0, gLayerEntryTag, 0);
    obj->slotTable = init_obj_slot_table((u8 **)mem);
}
/* Makes a text holder over the region [regionBase, regionBase + regionSize) with recordCount
 * records (init_text_obj), stores it in the owner's textEntries[idx] and returns its records pointer. */
u32 create_text_entry(u8 *owner, u8 idx, u32 regionBase, u32 regionSize, u32 recordCount)
{
    u32 *slot;
    struct TextHolder *holder;
    u32 off = (u32)idx << 2;

    owner += 0x20;
    slot = (u32 *)(owner + off);

    holder = heap_alloc2(8, 0, gTextEntryTag, 0);
    holder = init_text_obj(holder, regionBase, regionSize, recordCount);
    *slot = (u32)holder;
    return load_u32(holder);
}

/* Returns the halfword at offset 0x1A0 of entry idx of the owner's state block (entries are 0x100 bytes apart). */
u16 read_entry_half_1a0(struct OwnerObj *owner, u8 idx)
{
    return *(u16 *)(owner->state + ((u32)idx << 8) + 0x1A0);
}

/* Stores value as a 32-bit word at offset 0x1784 of the owner's state block. */
void unknown_thumb_080f95f2(struct OwnerObj *owner, u8 value)
{
    *(u32 *)(owner->state + 0x1784) = value;
}

/* Sets the owner state's word at +0x177C to value: the slot number the scene also copies
 * there (see code_080F2448.c, near line 556). */
void sub_080F9608(struct OwnerObj *obj, u8 value)
{
    *(u32 *)(obj->state + 0x177C) = value;
}

/* Stores value as a 32-bit word at offset 0x1780 of the owner's state block (field not yet named). */
void set_state_word_1780(struct OwnerObj *obj, u8 value)
{
    *(u32 *)(obj->state + 0x1780) = value;
}

/* Sets the bits in mask in both of obj's owner-state flag words (+0x1788 and +0x1798). Same as set_cur_flags_both, for an owner given as a parameter. */
void unknown_thumb_080f962c(struct OwnerObj *obj, u32 mask)
{
    *(u32 *)(obj->state + 0x1788) |= mask;
    *(u32 *)(obj->state + 0x1798) |= mask;
}

/* Clears the bits in mask in obj's owner-state flag word at +0x1788 (the counterpart of owner_set_flags_1788). */
void owner_clear_flags_1788(struct OwnerObj *obj, u32 mask)
{
    *(u32 *)(obj->state + 0x1788) &= ~mask;
}

/* Sets the bits in mask in obj's state flag word at +0x1788 (the same word owner_clear_flags_1788 clears). */
void owner_set_flags_1788(struct OwnerObj *obj, u32 mask)
{
    *(u32 *)(obj->state + 0x1788) |= mask;
}

/* Zeroes slot idx's two 256-byte buffers in obj's state block, at +0x100 and +0x700 past the slot's
 * 256-byte offset, with the RAM fill routine (value 0). */
void sub_080F9674(struct OwnerObj *obj, u8 idx)
{
    u32 offset = idx << 8;
    u8 *buf;

    buf = obj->state + (offset + 0x100);
    gMemRoutines(0, buf, 0x100);
    buf = obj->state + (offset + 0x700);
    gMemRoutines(0, buf, 0x100);
}

/* Clears the part slot's unk1A0 field and restarts the slot's script from the top, as a mode-1 call
   with arg as its parameter. */
void reset_entry_part(struct OwnerObj *obj, u8 idx, u32 arg)
{
    u32 params[2];
    u8 *state;
    struct PartCtl *part;

    params[0] = 1;
    params[1] = arg;
    state = obj->state;
    part = (struct PartCtl *)(((u32)idx << 8) + (u32)state);
    part->unk1A0 = 0;
    cmd_reset_obj_part(obj, obj->state, params, idx);
}

/* Resets the root parameter block of owner (at +0x1C, on owner's state) for a new use, with arg as its first word. */
void reset_root_params(struct OwnerObj *owner, u32 arg)
{
    reset_obj_params_b((u8 *)owner + 0x1C, owner->state, arg, 0, 1, 0xFF);
}

/* Places slot idx's sprite: its first position word is unk4 + unk8, its second is unkA + unk6, and its
 * unkE is 0x7FFF minus the second (ordering value). */
void unknown_thumb_080f970e(struct SlotTable *table, u8 idx)
{
    u32 off = (u8)idx << 4;
    u8 *base = table->entries;
    struct SlotPos *sprite;
    struct SlotEntry *entry;
    u32 pos;

    base += off;
    entry = (struct SlotEntry *)base;
    sprite = entry->sprite;
    sprite->x = entry->unk4 + entry->unk8;
    pos = entry->unkA;
    base = (u8 *)(u32)entry->unk6;
    pos += (u32)base;
    sprite->y = pos;
    sprite->depth = 0x7FFF - pos;
}

/* Counts down a slot entry's count0D one step. Returns 0 when the entry is free (flag0F clear) or its
 * countdown has just ended, in which case its sprite is detached and the entry is freed; returns 1
 * while it is still counting. */
u32 slot_countdown_step(struct SlotTable *table, u8 idx)
{
    u32 off = (u32)idx << 4;
    u32 count;
    u8 remaining;

    if (((struct SlotEntry *)(table->entries + off))->flag0F == 0)
    {
        return 0;
    }
    count = ((struct SlotEntry *)(table->entries + off))->count0D;
    if (count == 0)
    {
        return 1;
    }
    count = count - 1;
    ((struct SlotEntry *)(table->entries + off))->count0D = count;
    remaining = count;
    if (remaining != 0)
    {
        return 1;
    }
    {
        struct SlotEntry *entry = (struct SlotEntry *)(table->entries + off);

        obj_detach_active(entry->sprite);
        entry->flag0F = remaining;
    }
    return 0;
}

/* Detaches the sprite of slot idx from the active list and marks the slot as free (flag0F = 0). */
void slot_detach_entry(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = (struct SlotEntry *)(table->entries + ((u32)idx << 4));

    obj_detach_active(entry->sprite);
    entry->flag0F = 0;
}

/* Frees the owner's heap block. With bit 0 of flags set, also frees the owner struct itself. */
void heap_free_owner(struct HeapOwner *owner, u32 flags)
{
    heap_free(owner->block);
    if (flags & 1)
    {
        heap_free_b(owner);
    }
}
