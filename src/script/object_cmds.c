/* Script commands on object-list entries, object modes and thread flags. */

#include "global.h"
#include "struct/flags8.h"
#include "struct/owner_obj.h"
#include "struct/entity.h"
#include "struct/sprite_bits12.h"
#include "struct/method_entry.h"
#include "struct/sub_obj.h"
#include "struct/slot_sprite.h"
#include "structs.h"
#include "field/hit_block.h"
#include "field/obj_state.h"
#include "scene/scene_obj_state.h"
#include "text/text_window.h"
#include "hero/hero_follow.h"
#include "system/ram_routines.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "globals.h"

struct ObjList
{
    u8 filler0[0x28];
    void *entries[(0x208 - 0x28) / 4];
    u8 unk208;
    u8 filler209[0x25C - 0x209];
    u32 unk25C;
    u8 filler260[0x304 - 0x260];
    void *table304;
};
void obj_request_entry(struct FieldObj *obj, u32 spriteKey);
void obj_release_entry(struct FieldObj *obj, u8 restorePalette);
void obj_entry_release(struct FieldObj *obj);
void obj_entry_activate(struct FieldObj *obj);

extern u8 *gUnk_03000FC0;


typedef void (*ObjMethod)(void *self, u32 arg);

struct ListEntryArgs
{
    u32 index;
    u8 unk4;
    u8 filler5[3];
    u32 unk8;
    u8 unkC;
    u8 filler0D[3];
    u32 unk10;
};

/* Script command: block[0] is an index into the owner's list, block[1] the action on that object's
 * menu entry: 0 releases it and restores its palette, 1 releases its entry mark, 2 activates the
 * entry mark. Always returns 1. */
u32 obj_entry_command(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 index = *block++;
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    void *obj = *(void **)(base + 0x28);
    s32 action = *block;

    switch (action)
    {
    case 0:
        obj_release_entry(obj, 1);
        break;
    case 1:
        obj_entry_release(obj);
        break;
    case 2:
        obj_entry_activate(obj);
        break;
    }
    return 1;
}

/* Script command: reads an entry index and a sprite key from block (u32 index, then u16 key) and
   requests the sprite key on the owner's list entry at that index. Always returns 1. */
u32 obj_request_command(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 entryIndex = *block++;
    u32 list = (u32)owner->list;
    u32 entryAddr = entryIndex * 4 + list;
    obj_request_entry(*(void **)(entryAddr + 0x28), *(u16 *)block);
    return 1;
}

/* Script command 121: runs the entry action picked by args[0]: 0 releases the entry with flag 1,
   1 releases it, 2 activates it. Always returns 1. */
u32 obj_entry_mode(void *unused0, void *obj, void *unused2, s32 *args)
{
    s32 mode = *args;
    switch (mode)
    {
    case 0:
        obj_release_entry(obj, 1);
        break;
    case 1:
        obj_entry_release(obj);
        break;
    case 2:
        obj_entry_activate(obj);
        break;
    }
    return 1;
}

/* Script command: passes the halfword at args[0] to obj_request_entry for obj. The first and third arguments are unused by it; returns 1. */
u32 obj_request_halfword(void *unused0, void *obj, void *unused2, u16 *args)
{
    obj_request_entry(obj, *args);
    return 1;
}

/*
 * Puts one object of the owner's list into state 1 for a script command.
 * args: [0] list index, [1] cell (frame), [2] flag bit value, [3] sub slot.
 * Sets the cell and sub slot, clears the matching idle flag, sets flag 0x200,
 * then updates the object's flag variables and returns the result.
 */
u32 obj_state_entry(struct OwnerObj *owner, void *unused, u32 *args)
{
    struct Entity *target;
    target = ((struct Entity **)((u8 *)owner->list + 0x28))[args[0]];
    obj_set_state((struct FieldObj *)target, 1);
    obj_sync_sub_slot((struct FieldObj *)target, args[3]);
    obj_set_cell_coord((struct FieldObj *)target, args[1], 0);
    if (args[3] != 0)
        ((struct Flags8 *)&target->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&target->unk214)->bit7 = 0;
    {
        struct { u8 pad[0xF8]; u16 flags; } *fo = (void *)target;
        fo->flags |= 0x200;
    }
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)((u8 *)target + 0x58), (struct FlagRec *)target->sub294, (u8)args[3], (u8)args[2]);
}

/* Sets an object's state from its setup block: block[0] is its cell coordinate, block[2]
   picks the sub slot (and which of the object's two flag bits is cleared), block[1] is passed
   on to flags_vars_set_obj_state. Marks the destination's flags 0x200 (bit 9) on the way. */
u32 obj_state_direct(struct OwnerObj *owner, struct Entity *obj, u8 *dst, s32 *block)
{
    obj_set_state((struct FieldObj *)obj, 1);
    obj_sync_sub_slot((struct FieldObj *)obj, block[2]);
    obj_set_cell_coord((struct FieldObj *)obj, block[0], 0);
    if (block[2] != 0)
        ((struct Flags8 *)&obj->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    {
        struct { u8 pad[0xA0]; u16 flags; } *fo = (void *)dst;
        fo->flags |= 0x200;
    }
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)dst, (struct FlagRec *)obj->sub294, (u8)block[2], (u8)block[1]);
}

/* Command: resets the object in slot args[0] of the owner's list to state 0 at cell args[1] (load flags
   args[2]), clears its bit7 and its sub-record's field1, and toggles the sub-record's bit6 by args[3]. Returns 1. */
u32 obj_reset_command(struct OwnerObj *owner, u32 unused, u32 *args)
{
    struct Entity *obj;
    u32 slot = args[0];
    u32 list = (u32)owner->list;
    u32 entry = slot * 4 + list;
    obj = *(struct Entity **)(entry + 0x28);
    obj_set_state((struct FieldObj *)obj, 0);
    obj_sync_sub_slot((struct FieldObj *)obj, 0);
    obj_set_cell_coord((struct FieldObj *)obj, args[1], args[2]);
    ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    ((struct SpriteBits12 *)&obj->sub294->unk12)->field1 = 0;
    {
        u32 bit = ((struct SubBits11 *)obj->sub294)->bit6;
        bit ^= args[3];
        ((struct SubBits11 *)obj->sub294)->bit6 = bit;
    }
    return 1;
}

/* State-table entry: takes the object at index block[0] of the owner's list, sets it to state 1, puts it
 * at sub-slot block[3] and cell coordinate block[1], clears its bit (bit 0 of unk215 when block[3] is
 * set, bit 7 of unk214 otherwise), and returns the result of flags_vars_set_obj_state with block[2]. */
u32 obj_state_entry_plain(struct OwnerObj *owner, void *unused, u32 *block)
{
    struct Entity *obj;
    obj = ((struct Entity **)((u8 *)owner->list + 0x28))[block[0]];
    obj_set_state((struct FieldObj *)obj, 1);
    obj_sync_sub_slot((struct FieldObj *)obj, block[3]);
    obj_set_cell_coord((struct FieldObj *)obj, block[1], 0);
    if (block[3] != 0)
        ((struct Flags8 *)&obj->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)((u8 *)obj + 0x58), (struct FlagRec *)obj->sub294, (u8)block[3], (u8)block[2]);
}

/* Script command: entry args[0] of the owner's object list is set to state 0 and synced; its placement
   method (0x90 table entry) runs with args[1]; it moves to cell args[2] / args[3]; then its sub-object's
   bit 6 is flipped when args[4] is set (XOR). Always returns 1. */
u32 obj_routine_entry(struct OwnerObj *owner, void *unused, s32 *args)
{
    u32 index = args[0];
    u32 list_addr = (u32)owner->list;
    u32 slot_addr = index * 4 + list_addr;
    struct Entity *entity = *(struct Entity **)(slot_addr + 0x28);
    struct MethodEntry *method;
    obj_set_state((struct FieldObj *)entity, 0);
    obj_sync_sub_slot((struct FieldObj *)entity, 0);
    method = (struct MethodEntry *)(entity->unk338 + 0x90);
    ((ObjMethod)method->fn)((u8 *)entity + method->offset, (u8)args[1]);
    obj_set_cell_coord((struct FieldObj *)entity, args[2], args[3]);
    ((struct SpriteBits12 *)&entity->sub294->unk12)->field1 = 0;
    {
        u32 bit6 = ((struct SubBits11 *)entity->sub294)->bit6;
        bit6 ^= args[4];
        ((struct SubBits11 *)entity->sub294)->bit6 = bit6;
    }
    return 1;
}

/* Places the list entry args->index of the owner's object list: sets its state to 1, syncs its sub slot,
 * calls the placement method from its method table (the 0x98 entry when args->unk10 is set, else 0x90)
 * with args->unk4, sets its cell coordinate to args->unk8, then returns the flags_vars result. */
u32 cmd_place_list_entry(struct OwnerObj *owner, void *unused, struct ListEntryArgs *args)
{
    struct Entity *entity;
    u32 index = args->index;
    struct ObjList *list = owner->list;

    entity = *(struct Entity **)((u8 *)list + 0x28 + (index << 2));
    obj_set_state((struct FieldObj *)entity, 1);
    obj_sync_sub_slot((struct FieldObj *)entity, 0);
    if (args->unk10 != 0)
    {
        struct MethodEntry *method = (struct MethodEntry *)(entity->unk338 + 0x98);
        ((ObjMethod)method->fn)((u8 *)entity + method->offset, args->unk4);
    }
    else
    {
        struct MethodEntry *method = (struct MethodEntry *)(entity->unk338 + 0x90);
        ((ObjMethod)method->fn)((u8 *)entity + method->offset, args->unk4);
    }
    obj_set_cell_coord((struct FieldObj *)entity, args->unk8, 0);
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)((u8 *)entity + 0x58), (struct FlagRec *)entity->sub294, (u8)args->unk10, (u8)args->unkC);
}

/* Command handler: reads an entry index (u32) from the command block, then sets that entry's object state to the byte after it. */
u32 obj_set_state_entry(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 index = *block++;
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    obj_set_state(*(void **)(base + 0x28), *(u8 *)block);
    return 1;
}

/* Command handler: reads an entry index (u32) from the command block, then applies that entry's pending object state (obj_apply_state_a). Returns 1. */
u32 cmd_apply_list_entry(struct OwnerObj *owner, void *unused, u32 *cmd)
{
    u32 index = cmd[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    obj_apply_state_a(*(void **)(base + 0x28));
    return 1;
}

/* Effect command for a pair of subs. block[0] is the wanted state (0xFF clears it), block[1] the
   sub. When the pair's bit 1 differs from the wanted state, the pair is swapped if its bit 4 (moves
   together) is set, otherwise a sub step starts. The state is then stored in the effect state at
   0x528. Always returns 0. */
u32 obj_sub_pair_command(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 want = block[0];
    int bit4;
    u32 stored;
    u8 *state;

    if (want != 0xFF)
    {
        u32 pairFlags = owner->list->unk208;

        if (((pairFlags << 29) >> 31) != want)
        {
            bit4 = 0x10;
            bit4 = pairFlags & bit4;
            if (bit4 != 0)
            {
                swap_sub_pair((struct SceneObj *)owner->list, block[1]);
            }
            else
            {
                start_sub_pair_step((struct SceneObj *)owner->list, block[1]);
            }
        }
        stored = block[0];
        set_208_bit1_copy_100((struct SceneObj *)owner->list);
    }
    else
    {
        stored = 0xFF;
        clear_208_bit1_set_351_bit6((struct SceneObj *)owner->list);
    }
    state = gEffectState;
    *(u32 *)(state + 0x528) = stored;
    return 0;
}

/* Reads a state command from the script block: block[0] and block[1] are the
 * cell coordinates (block[0] == 0xFF means the sub-object's default value,
 * unk21), and block[2] toggles bit6 of the sub-object's flags. Returns 1. */
u32 obj_state_read_command(void *unused0, struct Entity *obj, void *unused2, u32 *block)
{
    obj_set_state((struct FieldObj *)obj, 0);
    if (block[0] == 0xFF)
        block[0] = obj->sub294->unk21;
    obj_sync_sub_slot((struct FieldObj *)obj, 0);
    obj_set_cell_coord((struct FieldObj *)obj, block[0], block[1]);
    ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    {
        u32 bit = ((struct SubBits11 *)obj->sub294)->bit6;
        bit ^= block[2];
        ((struct SubBits11 *)obj->sub294)->bit6 = bit;
    }
    return 1;
}

/* Script command set-object-state. args: [0] cell (frame index), [1] flip, [2] wait. Puts the object on its
 * cell, syncs its sub-slot to the wait flag, clears the matching flag (bit 0 of unk215 when waiting, bit 7
 * of unk214 otherwise), and returns flags_vars_set_obj_state's result for the script. */
u32 cmd_set_obj_state(struct OwnerObj *owner, struct Entity *obj, u8 *dst, u32 *args)
{
    obj_set_state((struct FieldObj *)obj, 1);
    obj_sync_sub_slot((struct FieldObj *)obj, args[2]);
    obj_set_cell_coord((struct FieldObj *)obj, args[0], 0);
    if (args[2] != 0)
        ((struct Flags8 *)&obj->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)dst, (struct FlagRec *)obj->sub294, (u8)args[2], (u8)args[1]);
}

/* Script command place-object-toggle: sets the object to state 0 and saves its animation in sub-slot 0,
 * calls the object's method (table entry 0x90) with args[0] as a byte, puts the object on cell args[1]
 * with load flags args[2], and flips the sub-object's flip bit by args[3]. Returns 1. */
u32 cmd_place_object_toggle(struct OwnerObj *owner, struct Entity *obj, u8 *dst, u32 *args)
{
    struct MethodEntry *method;
    obj_set_state((struct FieldObj *)obj, 0);
    obj_sync_sub_slot((struct FieldObj *)obj, 0);
    method = (struct MethodEntry *)(obj->unk338 + 0x90);
    ((ObjMethod)method->fn)((u8 *)obj + method->offset, *(u8 *)args);
    obj_set_cell_coord((struct FieldObj *)obj, args[1], args[2]);
    {
        u32 flip = ((struct SubBits11 *)obj->sub294)->bit6;
        flip ^= args[3];
        ((struct SubBits11 *)obj->sub294)->bit6 = flip;
    }
    return 1;
}

/*
 * Script command: sets the object to state 1 and syncs its sub slot to args[3]. Then it calls the
 * object's method (table entry 0x98 when args[3] is set, 0x90 otherwise) with the byte in args[0],
 * places the object at cell args[1], and returns flags_vars_set_obj_state's result for the script
 * (args[0xC] and args[8] are its value and bit).
 */
u32 cmd_set_obj_state_b(u8 *owner, u8 *obj, u32 *dst, u32 *args)
{
    obj_set_state((struct FieldObj *)obj, 1);
    obj_sync_sub_slot((struct FieldObj *)obj, args[3]);
    if (args[3] != 0)
    {
        u8 *method = *(u8 **)(obj + 0x338) + 0x98;

        ((void (*)(void *, u32))*(void **)(method + 4))(obj + *(s16 *)method, ((u8 *)args)[0]);
    }
    else
    {
        u8 *method = *(u8 **)(obj + 0x338) + 0x90;

        ((void (*)(void *, u32))*(void **)(method + 4))(obj + *(s16 *)method, ((u8 *)args)[0]);
    }
    obj_set_cell_coord((struct FieldObj *)obj, args[1], 0);
    return (u8)flags_vars_set_obj_state(owner + 0x1C, (struct ScriptObj *)dst, *(void **)(obj + 0x294), ((u8 *)args)[0xC], ((u8 *)args)[8]);
}

/* Command handler: *kind 0 spends the hit block obj (obj_commit_sprite), *kind 1 makes it hittable
   again (obj_activate_sprite). Always returns 1. */
u32 cmd_commit_or_activate(void *unused0, void *obj, void *unused2, u32 *kind)
{
    switch (*kind)
    {
    case 0:
        obj_commit_sprite(obj);
        break;
    case 1:
        obj_activate_sprite(obj);
        break;
    }
    return 1;
}

/* Script command: XORs the flip bit (bit 6 of byte 0x11) of an entity's sub-object with the next word.
 * The first word selects the entity: 0x3F is the current one, anything else an entry of the owner's list. */
u32 cmd_toggle_flag(struct OwnerObj *owner, struct Entity *obj, void *unused, volatile u32 *block)
{
    u32 index = *block;
    if (index != 0x3F)
        obj = ((struct Entity **)((u8 *)owner->list + 0x28))[index];
    ++block;
    {
        u32 flip = ((struct SubBits11 *)obj->sub294)->bit6;
        flip ^= *block;
        ((struct SubBits11 *)obj->sub294)->bit6 = flip;
    }
    return 1;
}
/* Script command "set sprite slot": block[0] picks the object (an index into the owner's object list;
 * 0x3F means the object passed in), block[1] is the sprite slot to give it (obj_set_sprite_slot). */
u32 cmd_set_sprite_slot(struct OwnerObj *owner, void *obj, void *unused, volatile u32 *block)
{
    struct OwnerObj *self = owner;
    register void *target asm("r4") = obj;
    u32 listIndex = *block;
    if (listIndex != 0x3F)
        target = ((struct ObjList *)((u8 *)self->list + listIndex * 4))->entries[0];
    ++block;
    obj_set_sprite_slot(target, *block);
    return 1;
}
/* Command 84: block[0] picks flags2B6 bit 7 (nonzero) or bit 6 (zero); block[1] is the bit's new value. */
u32 cmd_set_obj_bit(void *owner, u8 *obj, void *thread, u32 *block)
{
    if (*block++ != 0)
    {
        u32 on = *block;
        struct Flags8 *flags = (struct Flags8 *)(obj + 0x2B6);

        flags->bit7 = on;
    }
    else
    {
        u32 on = *block;
        struct Flags8 *flags = (struct Flags8 *)(obj + 0x2B6);

        flags->bit6 = on;
    }
    return 1;
}

/* Script command: copies one word from *src to *dst (the thread's variable) and continues. The owner is not used. */
u32 copy_word(void *unused, u32 *dst, u32 *src)
{
    *dst = *src;
    return 1;
}

/* Effect script command: if the id of the last started script (u16 at gEffectState + 0x54C) equals args[0], copies args[1] to *out. Always returns 1. */
u32 cmd_copy_if_equal(void *ctx, u32 *out, u32 *args)
{
    u32 cur = *(u16 *)((u8 *)gEffectState + 0x54C);
    u32 expect = *args++;
    if (cur == expect)
        *out = *args;
    return 1;
}

/* Script command: sets variable args[0] to bit 0 of the u16 at +0xA0 of the gEffectState block that
 * args[1] picks (0: gEffectState itself, 1: +0x1F8, 2: +0xA8, 3: +0x150). Returns 1. */
u32 cmd_set_var_from_flag(void *unused0, u8 *dst, s32 *args, u8 *value)
{
    s32 kind = args[1];
    u8 *base;
    u8 *vars;
    u8 *target;
    switch (kind)
    {
    case 0:
        base = gEffectState;
        break;
    case 1:
        base = gEffectState + 0x1F8;
        break;
    case 2:
        base = gEffectState + 0xA8;
        break;
    case 3:
        base = gEffectState + 0x150;
        break;
    }
    target = dst + 0x18;
    vars = gUnk_03000FC0 + 0x38C;
    set_var(value, target, vars, (u8 *)0, ((s16 *)args)[0], *(u16 *)(base + 0xA0) & 1);
    return 1;
}

/* Script command: copies the command's next word to *dst when bit 0 of the flags (+0xA0) of the chosen
 * script thread is set. The first word picks the thread: 0 is thread 0, 1 thread 3, 2 thread 1, 3 thread 2
 * (threads are 0xA8 bytes apart in gEffectState). Always returns 1, so the script goes on. */
u32 cmd_copy_if_flag(struct OwnerObj *owner, u32 *dst, s32 *args)
{
    u8 *thread = (u8 *)owner;
    s32 threadIndex = *args++;
    switch (threadIndex)
    {
    case 0:
        thread = gEffectState;
        break;
    case 1:
        thread = gEffectState + 0x1F8;
        break;
    case 2:
        thread = gEffectState + 0xA8;
        break;
    case 3:
        thread = gEffectState + 0x150;
        break;
    }
    if (*(u16 *)(thread + 0xA0) & 1)
        *dst = *args;
    return 1;
}
extern const u8 gDefaultTaskDesc[];
extern const u8 gSlotTableTag[];

/* Script command: sets bit 0 of the global flags byte (gEffectState + 0x55A) to the low bit of args[0]. Returns 1. */
u32 cmd_set_global_flag(u32 unused0, u32 unused1, u8 *args)
{
    u8 *flags = gEffectState + 0x55A;
    register u8 mask asm("r0") = 1;
    u32 bit = mask & *args;
    u32 old = *flags;
    s32 value = ~1;

    value &= old;
    value |= bit;
    *flags = value;
    return 1;
}

/* Script command: stops the move of the object in slot cmd[0] of the owner's list. If the object has
   a step running (flags bit 1) it finishes that step, and if it has a motion running (bit 6) it stops
   it. Then it clears the flags, copies the value at +0x5C into +0x58 and zeroes +0x68. Returns 1. */
u32 cmd_stop_move(u8 *owner, u32 unused, u32 *cmd)
{
    u32 zero;
    u32 off = (cmd[0] << 2) + 0x28;
    u8 **slot = (u8 **)(*(u8 **)(owner + 0x14) + off);
    u8 *obj = *slot;
    u8 *block = obj + 0x58;
    u16 *flags = (u16 *)(obj + 0xF8);

    if (*flags & 2)
    {
        obj_finish_move_step((struct FieldObj *)obj);
    }
    if (*flags & 0x40)
    {
        obj_stop_motion((struct FieldObj *)(*slot));
    }
    zero = 0;
    *flags = zero;
    *(u32 *)(obj + 0x58) = *(u32 *)(block + 4);
    *(u32 *)(block + 0x10) = zero;
    return 1;
}

/* Script command: searches the owner's slot table for a live object (flags 0xF8 bit 0) of the wanted kind. The
   kind comes from objRef (its byte 0x54 + 4) when given, else from kindArg. The search starts at the table's
   start or, when rec[0] is 0, at entry rec[1], and covers countArg entries (1 in the second case). Returns 0
   when one is found (and sets *out from it), 1 when none is. */
u32 cmd_find_slot(u8 *owner, u8 *objRef, u32 *out, u32 *rec, u32 kindArg, u32 countArg)
{
    u8 kind;
    u16 count;
    u32 *entry;
    u8 *obj;
    s32 next;
    s16 n;

    kind = kindArg;
    count = countArg;
    entry = (u32 *)(*(u32 *)(owner + 0x14) + 0x28);
    if (objRef != 0)
    {
        kind = objRef[0x54] + 4;
    }
    if (rec[0] == 0)
    {
        entry += rec[1];
        count = 1;
    }
    n = count;
    if ((s16)n > 0)
    {
        do
        {
            obj = (u8 *)*entry;
            if ((*(u16 *)(obj + 0xF8) & 1) != 0 && obj[0xFC] == kind)
            {
                *out = *(u32 *)((u8 *)out + 0x14);
                return 0;
            }
            next = ((u32)n << 16) - 0x10000;
            entry++;
            n = next >> 16;
        } while (next > 0);
    }
    return 1;
}

/* Effect script command 5: looks up the object at index cmd[1] in the owner's object list, then sets
 * (cmd[0] == 0) or clears (cmd[0] == 1) bit 2 (0x4) of its u16 flags at 0xF8. Always returns 1. */
u32 cmd_set_clear_flag4(u8 *owner, u32 unused, u32 *cmd)
{
    u32 index = cmd[1];
    u32 list = *(u32 *)(owner + 0x14);
    register u8 *obj asm("r0") = *(u8 **)(list + 4 * index + 0x28);
    u16 *flags;

    switch (cmd[0])
    {
    case 0:
        flags = (u16 *)(obj + 0xF8);
        ((struct { u16 v; } *)flags)->v |= 4;
        break;
    case 1:
        flags = (u16 *)(obj + 0xF8);
        *flags &= 0xFFFB;
        break;
    }
    return 1;
}

/* Returns 1 when the object is ready for its next step, 0 otherwise. Its flags at 0x2B5, 0x2B6,
 * 0x24 and 0x25 decide: the low 3 bits of 0x2B5 must be set, and bits 0x78 of 0x24 (when 0x40 of
 * 0x2B6 is set) or 0x25 must be clear as the flags say. */
u32 obj_ready_for_step(u32 unused, u8 *obj)
{
    if ((obj[0x2B5] & 7) == 0)
    {
        return 0;
    }
    if (obj[0x2B6] & 0x40)
    {
        if (obj[0x24] & 0x78)
        {
            return 0;
        }
    }
    if ((obj[0x2B6] & 0x80) == 0)
    {
        return 1;
    }
    if ((obj[0x25] & 0x78) == 0)
    {
        return 1;
    }
    return 0;
}

/* Resets owner's parameter block (owner + 0x1C) from the object state when its first word (+8) is set
   and its flag byte at +0xA0 has bit 0 clear, using the words at +8 and +0xC, the half at +0xA2 and
   the byte at +0xA5. */
void owner_reset_params_from_state(u8 *owner, u8 *state)
{
    if (*(u32 *)(state + 8) != 0 && ((state[0xA0] ^ 1) & 1))
    {
        reset_obj_params_b(owner + 0x1C, (struct ScriptObj *)state, *(u32 *)(state + 8), *(u32 *)(state + 0xC),
                           *(u16 *)(state + 0xA2), state[0xA5]);
    }
}

/* Toggles the thread's flag 0x40 (its flags are at 0xA0) unless flag_2b5_bit3 holds for obj. */
void thread_toggle_flag40_unless_2b5(u32 unused, u8 *obj, u8 *thread)
{
    if ((u8)flag_2b5_bit3((struct FieldObj *)obj) == 0)
    {
        *(u16 *)(thread + 0xA0) ^= 0x40;
    }
}

/* Toggles the thread's flag 0x02 (its flags are at 0xA0) unless obj_flags_2b5_07_set holds for obj. */
void thread_toggle_flag02_unless_07(u32 unused, u8 *obj, u8 *thread)
{
    if ((u8)obj_flags_2b5_07_set((struct FieldObj *)obj) == 0)
    {
        *(u16 *)(thread + 0xA0) ^= 2;
    }
}

/* Flips the thread's flag 0x100 (its flags are at 0xA0) once the owner's pending-bit list is empty. */
void thread_toggle_flag100_if_idle(u8 *owner, u32 unused, u8 *thread)
{
    if ((u8)obj_has_pending_bits(*(void **)(owner + 0x14)) == 0)
    {
        *(u16 *)(thread + 0xA0) ^= 0x100;
    }
}

/* Runs one script thread (its flags at 0xA0, bit 0 = running). When it is running, steps it and,
 * while it isn't done, decodes its next record and dispatches the command. Returns 0 when the
 * thread isn't running, 1 otherwise (also when a command yields, dispatch returns 0). */
u32 script_thread_run_step(u8 *owner, u8 *arg, u8 *thread)
{
    u32 cmdArgs[13];
    u8 done;

    if (((thread[0xA0] ^ 1) & 1) != 0)
    {
        return 0;
    }
    done = step_effect_slot(owner, (u32)arg, thread);
    while (done == 0)
    {
        decode_stream_run(thread, cmdArgs, gUnk_03000FC0, gEffectState + 0x4B0, gUnk_03000FC0 + 0x38C, done);
        if ((u8)obj_command_dispatch(owner, arg, (struct ScriptThread *)thread, cmdArgs) == 0)
        {
            return 1;
        }
        done = step_effect_slot(owner, (u32)arg, thread);
    }
    return 1;
}

void task_unlink_reset_desc(u8 *task, u32 flags)
{
    // Clears the task's description to the default one, then unlinks it from the task list
    // (flags bit 0 also frees it).
    *(const u8 **)(task + 0x18) = gDefaultTaskDesc;
    task_remove((struct ListNode *)task, flags);
}

/* Inserts obj into the task list with priority kind and data, then sets its description (+0x18) to the default task desc. */
u8 *task_insert_default_desc(u8 *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    *(const u8 **)(obj + 0x18) = gDefaultTaskDesc;
    return obj;
}

/*
 * Allocates the object slot table in *out: 0x40 bytes, cleared, as four 16-byte entries. Each
 * entry gets a new object (create_obj_de4, index -1) at +0 and 0xFF at +0xC. Reserves object
 * slots for 0x8001 and code entry 0x8004 first. Returns out.
 */
void *init_obj_slot_table(u8 **out)
{
    u8 *table;
    u8 *slot;
    u32 slotMask;
    u32 none;
    s16 i;

    table = heap_alloc_raw(1, 0x40, gSlotTableTag);
    *out = table;
    slot = table;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, table, 0x40);
    find_or_alloc_obj_slots(7, 0x8001, 1, 0, 0, &slotMask, 0xF);
    ensure_code_entry(0x8004);
    alloc_code_entry(0x8004);
    i = 4;
    none = 0xFFFFFFFF;
    for (; i > 0; )
    {
        slot[0xC] = 0xFF;
        *(u32 *)slot = (u32)create_obj_de4(0, none, 1, none, none, none, none);
        i--;
        slot += 0x10;
    }
    return out;
}

/* One of the 4 sprite slots of a slot table (init_obj_slot_table). */
struct SlotEntry
{
    struct SlotSprite *obj;
    u16 baseX;    /* the sprite's position: base + offset */
    u16 baseY;
    u16 offsetX;
    u16 offsetY;
    u8 objIndex;  /* the slot object the sprite follows while `follow` is set */
    u8 lifetime;  /* frames left, 0: until cleared */
    u8 follow;
    u8 inUse;
};

/* Puts a new sprite into the first free slot of a slot table: loads its record, places it at
   baseX, baseY with the given lifetime and makes it visible. Returns the slot index, or 0xFF if all 4 are in use. */
u8 cmd_spawn_obj(void *table, u8 objIndex, u8 record, u8 follow, u16 baseX, u16 baseY, u8 lifetime)
{
    struct SlotEntry *entry;
    struct SlotSprite *sprite;
    s16 slot;

    slot = 0;
    entry = *(struct SlotEntry **)table;
    for (; slot <= 3; slot++, entry++)
    {
        if (entry->inUse == 0)
        {
            sprite = entry->obj;
            if ((sprite->animId | ((sprite->animBank << 12) + 0x1000)) != 0x8004)
            {
                obj_setup_load((struct SpriteObj *)sprite, 0x8004);
            }
            obj_load_record((struct RecObj *)sprite, record, -1, (void (*)(void *, s32))0, 0);
            entry->objIndex = objIndex;
            entry->follow = follow;
            entry->baseX = baseX;
            entry->baseY = baseY;
            entry->offsetX = 0;
            entry->offsetY = 0;
            entry->lifetime = lifetime;
            entry->inUse = 1;
            ((struct FlagPairs *)&sprite->flags1F)->b67 = 1;
            ((struct FlagPairs *)&sprite->flags1F)->b45 = 1;
            ((struct FlagPairs *)&sprite->flags1F)->b23 = 1;
            ((struct FlagPairs *)&sprite->flags1F)->b01 = 1;
            sprite->unkE = 0;
            sprite_entry_update((struct SpriteEnt *)sprite);
            return slot;
        }
    }
    return 0xFF;
}
