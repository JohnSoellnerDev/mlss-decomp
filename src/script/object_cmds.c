/* Script commands on object-list entries, object modes and thread flags. */

#include "global.h"
#include "struct/flags8.h"
#include "struct/script.h"
#include "struct/sprite_bits12.h"
#include "struct/method_entry.h"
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
#include "struct/slot_entry.h"
#include "script/object_cmds.h"
#include "struct/room.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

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
u32 obj_entry_command(struct ScriptTask *owner, void *unused, u32 *block)
{
    u32 index = *block++;
    struct Room *list = SCRIPT_ROOM(owner);
    u32 base = index * 4 + ((u32)list);
    struct FieldObj *obj = *(void **)(base + 0x28);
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
u32 obj_request_command(struct ScriptTask *owner, void *unused, u32 *block)
{
    u32 entryIndex = *block++;
    struct Room *list = SCRIPT_ROOM(owner);
    u32 entryAddr = entryIndex * 4 + ((u32)list);
    obj_request_entry(*(void **)(entryAddr + 0x28), *(u16 *)block);
    return 1;
}

/* Script command 121: runs the entry action picked by args[0]: 0 releases the entry with flag 1,
   1 releases it, 2 activates it. Always returns 1. */
u32 obj_entry_mode(void *unused0, struct FieldObj *obj, void *unused2, s32 *args)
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

/* Script command: passes the halfword at args[0] to obj_request_entry for obj. The first and third
 * arguments are unused by it; returns 1. */
u32 obj_request_halfword(void *unused0, struct FieldObj *obj, void *unused2, u16 *args)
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
u32 obj_state_entry(struct ScriptTask *owner, void *unused, u32 *args)
{
    struct FieldObj *target;
    target = *(SCRIPT_ROOM(owner)->entries + args[0]);
    obj_set_state(target, 1);
    obj_sync_sub_slot(target, args[3]);
    obj_set_cell_coord(target, args[1], 0);
    if (args[3] != 0)
        target->prevIdOverridden = 0;
    else
        target->idOverridden = 0;
    {
        struct
        {
            u8 pad[0xF8];
            u16 flags;
        } *fo = (void *)target;

        fo->flags |= 0x200;
    }
    return flags_vars_set_obj_state(owner->ctx, (struct ScriptThread *)((u8 *)target + 0x58), target->sprite,
                                    args[3], args[2]);
}

/* Sets an object's state from its setup block: block[0] is its cell coordinate, block[2]
   picks the sub slot (and which of the object's two flag bits is cleared), block[1] is passed
   on to flags_vars_set_obj_state. Marks the destination's flags 0x200 (bit 9) on the way. */
u32 obj_state_direct(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, s32 *block)
{
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, block[2]);
    obj_set_cell_coord(obj, block[0], 0);
    if (block[2] != 0)
        obj->prevIdOverridden = 0;
    else
        obj->idOverridden = 0;
    {
        struct
        {
            u8 pad[0xA0];
            u16 flags;
        } *fo = (void *)thread;

        fo->flags |= 0x200;
    }
    return flags_vars_set_obj_state(owner->ctx, thread, obj->sprite, block[2], block[1]);
}

/* Command: resets the object in slot args[0] of the owner's list to state 0 at cell args[1] (load flags
   args[2]), clears its bit7 and its sub-record's field1, and toggles the sub-record's bit6 by args[3]. Returns 1. */
u32 obj_reset_command(struct ScriptTask *owner, void *unused, u32 *args)
{
    struct FieldObj *obj;
    u32 slot = args[0];
    struct Room *list = SCRIPT_ROOM(owner);
    u32 entry = slot * 4 + ((u32)list);
    obj = *(struct FieldObj **)(entry + 0x28);
    obj_set_state(obj, 0);
    obj_sync_sub_slot(obj, 0);
    obj_set_cell_coord(obj, args[1], args[2]);
    obj->idOverridden = 0;
    obj->sprite->flags.bits.mode = 0;
    {
        u32 bit = obj->sprite->oam.flip.x;
        bit ^= args[3];
        obj->sprite->oam.flip.x = bit;
    }
    return 1;
}

/* State-table entry: takes the object at index block[0] of the owner's list, sets it to state 1, puts it
 * at sub-slot block[3] and cell coordinate block[1], clears its bit (bit 0 of unk215 when block[3] is
 * set, bit 7 of unk214 otherwise), and returns the result of flags_vars_set_obj_state with block[2]. */
u32 obj_state_entry_plain(struct ScriptTask *owner, void *unused, u32 *block)
{
    struct FieldObj *obj;
    obj = *(SCRIPT_ROOM(owner)->entries + block[0]);
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, block[3]);
    obj_set_cell_coord(obj, block[1], 0);
    if (block[3] != 0)
        obj->prevIdOverridden = 0;
    else
        obj->idOverridden = 0;
    return flags_vars_set_obj_state(owner->ctx, (struct ScriptThread *)((u8 *)obj + 0x58), obj->sprite,
                                    block[3], block[2]);
}

/* Script command: entry args[0] of the owner's object list is set to state 0 and synced; its placement
   method (0x90 table entry) runs with args[1]; it moves to cell args[2] / args[3]; then its sub-object's
   bit 6 is flipped when args[4] is set (XOR). Always returns 1. */
u32 obj_routine_entry(struct ScriptTask *owner, void *unused, s32 *args)
{
    u32 index = args[0];
    struct Room *list_addr = SCRIPT_ROOM(owner);
    u32 slot_addr = index * 4 + ((u32)list_addr);
    struct FieldObj *entity = *(struct FieldObj **)(slot_addr + 0x28);
    struct MethodEntry *method;
    obj_set_state(entity, 0);
    obj_sync_sub_slot(entity, 0);
    OBJ_CALL(entity, setTableIdFlag7, (u8)args[1]);
    obj_set_cell_coord(entity, args[2], args[3]);
    entity->sprite->flags.bits.mode = 0;
    {
        u32 bit6 = entity->sprite->oam.flip.x;
        bit6 ^= args[4];
        entity->sprite->oam.flip.x = bit6;
    }
    return 1;
}

/* Places the list entry args->index of the owner's object list: sets its state to 1, syncs its sub slot,
 * calls the placement method from its method table (the 0x98 entry when args->unk10 is set, else 0x90)
 * with args->unk4, sets its cell coordinate to args->unk8, then returns the flags_vars result. */
u32 cmd_place_list_entry(struct ScriptTask *owner, void *unused, struct ListEntryArgs *args)
{
    struct FieldObj *entity;
    u32 index = args->index;
    struct Room *room = SCRIPT_ROOM(owner);

    entity = *(room->entries + index);
    obj_set_state(entity, 1);
    obj_sync_sub_slot(entity, 0);
    if (args->unk10 != 0)
    {
        OBJ_CALL(entity, setTableId, args->unk4);
    }
    else
    {
        OBJ_CALL(entity, setTableIdFlag7, args->unk4);
    }
    obj_set_cell_coord(entity, args->unk8, 0);
    return flags_vars_set_obj_state(owner->ctx, (struct ScriptThread *)((u8 *)entity + 0x58), entity->sprite,
                                    args->unk10, args->unkC);
}

/* Command handler: reads an entry index (u32) from the command block, then sets that entry's object state
 * to the byte after it. */
u32 obj_set_state_entry(struct ScriptTask *owner, void *unused, u32 *block)
{
    u32 index = *block++;
    struct Room *list = SCRIPT_ROOM(owner);
    u32 base = index * 4 + ((u32)list);
    obj_set_state(*(void **)(base + 0x28), *block);
    return 1;
}

/* Command handler: reads an entry index (u32) from the command block, then applies that entry's pending
 * object state (obj_apply_state_a). Returns 1. */
u32 cmd_apply_list_entry(struct ScriptTask *owner, void *unused, u32 *cmd)
{
    u32 index = cmd[0];
    struct Room *list = SCRIPT_ROOM(owner);
    u32 base = index * 4 + ((u32)list);
    obj_apply_state_a(*(void **)(base + 0x28));
    return 1;
}

/* Effect command for a pair of subs. block[0] is the wanted state (0xFF clears it), block[1] the
   sub. When the pair's bit 1 differs from the wanted state, the pair is swapped if its bit 4 (moves
   together) is set, otherwise a sub step starts. The state is then stored in the effect state at
   0x528. Always returns 0. */
u32 obj_sub_pair_command(struct ScriptTask *owner, void *unused, u32 *block)
{
    u32 want = block[0];
    int bit4;
    u32 stored;

    if (want != 0xFF)
    {
        u32 pairFlags = SCRIPT_ROOM(owner)->flags208;

        if (((pairFlags << 29) >> 31) != want)
        {
            bit4 = 0x10;
            bit4 = pairFlags & bit4;
            if (bit4 != 0)
            {
                swap_sub_pair(SCRIPT_ROOM(owner), block[1]);
            }
            else
            {
                start_sub_pair_step(SCRIPT_ROOM(owner), block[1]);
            }
        }
        stored = block[0];
        set_208_bit1_copy_100(SCRIPT_ROOM(owner));
    }
    else
    {
        stored = 0xFF;
        clear_208_bit1_set_351_bit6(SCRIPT_ROOM(owner));
    }
    gEffectState->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = stored;
    return 0;
}

/* Reads a state command from the script block: block[0] and block[1] are the
 * cell coordinates (block[0] == 0xFF means the sub-object's default value,
 * unk21), and block[2] toggles bit6 of the sub-object's flags. Returns 1. */
u32 obj_state_read_command(void *unused0, struct FieldObj *obj, void *unused2, u32 *block)
{
    obj_set_state(obj, 0);
    if (block[0] == 0xFF)
        block[0] = obj->sprite->anim;
    obj_sync_sub_slot(obj, 0);
    obj_set_cell_coord(obj, block[0], block[1]);
    obj->idOverridden = 0;
    {
        u32 bit = obj->sprite->oam.flip.x;
        bit ^= block[2];
        obj->sprite->oam.flip.x = bit;
    }
    return 1;
}

/* Script command set-object-state. args: [0] cell (frame index), [1] flip, [2] wait. Puts the object on its
 * cell, syncs its sub-slot to the wait flag, clears the matching flag (bit 0 of unk215 when waiting, bit 7
 * of unk214 otherwise), and returns flags_vars_set_obj_state's result for the script. */
u32 cmd_set_obj_state(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, args[2]);
    obj_set_cell_coord(obj, args[0], 0);
    if (args[2] != 0)
        obj->prevIdOverridden = 0;
    else
        obj->idOverridden = 0;
    return flags_vars_set_obj_state(owner->ctx, thread, obj->sprite, args[2], args[1]);
}

/* Script command place-object-toggle: sets the object to state 0 and saves its animation in sub-slot 0,
 * calls the object's method (table entry 0x90) with args[0] as a byte, puts the object on cell args[1]
 * with load flags args[2], and flips the sub-object's flip bit by args[3]. Returns 1. */
u32 cmd_place_object_toggle(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                            u32 *args)
{
    struct MethodEntry *method;
    obj_set_state(obj, 0);
    obj_sync_sub_slot(obj, 0);
    OBJ_CALL(obj, setTableIdFlag7, *(u8 *)args);
    obj_set_cell_coord(obj, args[1], args[2]);
    {
        u32 flip = obj->sprite->oam.flip.x;
        flip ^= args[3];
        obj->sprite->oam.flip.x = flip;
    }
    return 1;
}

/*
 * Script command: sets the object to state 1 and syncs its sub slot to args[3]. Then it calls the
 * object's method (table entry 0x98 when args[3] is set, 0x90 otherwise) with the byte in args[0],
 * places the object at cell args[1], and returns flags_vars_set_obj_state's result for the script
 * (args[0xC] and args[8] are its value and bit).
 */
u32 cmd_set_obj_state_b(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                        u32 *args)
{
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, args[3]);
    if (args[3] != 0)
    {
        OBJ_CALL(obj, setTableId, *(u8 *)args);
    }
    else
    {
        OBJ_CALL(obj, setTableIdFlag7, *(u8 *)args);
    }
    obj_set_cell_coord(obj, args[1], 0);
    return flags_vars_set_obj_state(owner->ctx, thread, obj->sprite, ((u8 *)args)[0xC], ((u8 *)args)[8]);
}

/* Command handler: *kind 0 spends the hit block obj (obj_commit_sprite), *kind 1 makes it hittable
   again (obj_activate_sprite). Always returns 1. */
u32 cmd_commit_or_activate(void *unused0, struct FieldObj *obj, void *unused2, u32 *kind)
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
u32 cmd_toggle_flag(struct ScriptTask *owner, struct FieldObj *obj, void *unused, volatile u32 *block)
{
    u32 index = *block;
    if (index != 0x3F)
        obj = *(SCRIPT_ROOM(owner)->entries + index);
    ++block;
    {
        u32 flip = obj->sprite->oam.flip.x;
        flip ^= *block;
        obj->sprite->oam.flip.x = flip;
    }
    return 1;
}

/* Script command "set sprite slot": block[0] picks the object (an index into the owner's object list;
 * 0x3F means the object passed in), block[1] is the sprite slot to give it (obj_set_sprite_slot). */
u32 cmd_set_sprite_slot(struct ScriptTask *owner, struct FieldObj *obj, void *unused, volatile u32 *block)
{
    struct ScriptTask *self = owner;
    register void *target asm("r4") = obj;
    u32 listIndex = *block;
    if (listIndex != 0x3F)
        target = *(SCRIPT_ROOM(self)->entries + listIndex);
    ++block;
    obj_set_sprite_slot(target, *block);
    return 1;
}

/* Command 84: block[0] picks flags2B6 bit 7 (nonzero) or bit 6 (zero); block[1] is the bit's new value. */
u32 cmd_set_obj_bit(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *block)
{
    if (*block++ != 0)
    {
        u32 on = *block;
        struct Flags8 *flags = (struct Flags8 *)((u8 *)obj + 0x2B6);

        flags->bit7 = on;
    }
    else
    {
        u32 on = *block;
        struct Flags8 *flags = (struct Flags8 *)((u8 *)obj + 0x2B6);

        flags->bit6 = on;
    }
    return 1;
}

/* Script command: copies one word from *src to *dst (the thread's variable) and continues. The owner is
 * not used. */
u32 copy_word(void *unused, struct ScriptThread *thread, u32 *src)
{
    thread->pc = *src;
    return 1;
}

/* Script command: if the script an object started last (scriptId) is args[0], jumps to args[1]. Always returns 1. */
u32 cmd_copy_if_equal(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args)
{
    u32 cur = gEffectState->scriptId;
    u32 expect = *args++;
    if (cur == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: stores in variable args[0] whether thread args[1] (as register_effect_slot numbers them) runs a
 * script. Returns 1. */
u32 cmd_set_var_from_flag(void *unused0, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    s32 kind = args[1];
    struct ScriptThread *asked;
    u32 *flags;
    u32 *threadVars;
    switch (kind)
    {
    case 0:
        asked = &gEffectState->threads[FIELD_THREAD_ROOM];
        break;
    case 1:
        asked = &gEffectState->threads[FIELD_THREAD_3];
        break;
    case 2:
        asked = &gEffectState->threads[FIELD_THREAD_EVENT_1];
        break;
    case 3:
        asked = &gEffectState->threads[FIELD_THREAD_EVENT_2];
        break;
    }
    threadVars = thread->vars;
    flags = gSaveData->roomFlags;
    set_var(vars, threadVars, flags, NULL, args[0], asked->flags & SCRIPT_RUNNING);
    return 1;
}

/* Script command: jumps to args[1] if thread args[0] (as register_effect_slot numbers them) runs a script. Always
 * returns 1. */
u32 cmd_copy_if_flag(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args)
{
    struct ScriptThread *asked = (struct ScriptThread *)owner;
    s32 kind = *args++;
    switch (kind)
    {
    case 0:
        asked = &gEffectState->threads[FIELD_THREAD_ROOM];
        break;
    case 1:
        asked = &gEffectState->threads[FIELD_THREAD_3];
        break;
    case 2:
        asked = &gEffectState->threads[FIELD_THREAD_EVENT_1];
        break;
    case 3:
        asked = &gEffectState->threads[FIELD_THREAD_EVENT_2];
        break;
    }
    if (asked->flags & SCRIPT_RUNNING)
        thread->pc = *args;
    return 1;
}

extern const u8 gSlotTableTag[];

/* Script command: allows (args[0] = 1) or forbids a second event script while one runs. Returns 1. */
u32 cmd_set_global_flag(void *unused0, void *unused1, u32 *args)
{
    gEffectState->eventsOverlap = *args;
    return 1;
}

/* Script command: ends the move and the script of entry cmd[0] of the room. Returns 1. */
u32 cmd_stop_move(struct ScriptTask *owner, struct ScriptThread *unused, u32 *cmd)
{
    struct FieldObj **entry = (struct FieldObj **)&SCRIPT_ROOM(owner)->entries[cmd[0]];
    struct FieldObj *obj = *entry;
    struct ScriptThread *thread = &obj->ai.thread;

    if (thread->flags & SCRIPT_WAIT_MOVE)
    {
        obj_finish_move_step(obj);
    }
    if (thread->flags & SCRIPT_WAIT_MOTION)
    {
        obj_stop_motion(*entry);
    }
    thread->flags = 0;
    thread->pc = thread->end;
    thread->returnPc = 0;
    return 1;
}

/* Script command: waits while an object started by thread `caller` runs its script. That is the thread of objRef when
   given. All countArg entries of the room are looked at (rec[0] nonzero), or only entry rec[1]. */
u32 cmd_find_slot(struct ScriptTask *owner, struct FieldObj *objRef, struct ScriptThread *thread, u32 *rec,
                  u32 callerArg, u32 countArg)
{
    u8 caller;
    u16 count;
    struct FieldObj **entry;
    struct FieldObj *obj;
    s32 next;
    s16 n;

    caller = callerArg;
    count = countArg;
    entry = (struct FieldObj **)SCRIPT_ROOM(owner)->entries;
    if (objRef != NULL)
    {
        caller = objRef->index + FIELD_THREAD_OBJECT;
    }
    if (rec[0] == 0)
    {
        entry += rec[1];
        count = 1;
    }
    n = count;
    if (n > 0)
    {
        do
        {
            obj = *entry;
            if ((obj->ai.thread.flags & SCRIPT_RUNNING) != 0 && obj->ai.thread.caller == caller)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            next = (n << 16) - 0x10000;
            entry++;
            n = next >> 16;
        } while (next > 0);
    }
    return 1;
}

/* Script command: pauses (cmd[0] = 0) the script of entry cmd[1] of the room or lets it go on (1). Returns 1. */
u32 cmd_set_clear_flag4(struct ScriptTask *owner, struct ScriptThread *unused, u32 *cmd)
{
    struct FieldObj *obj = *(SCRIPT_ROOM(owner)->entries + cmd[1]);

    switch (cmd[0])
    {
    case 0:
        obj->ai.thread.flags |= SCRIPT_PAUSED;
        break;
    case 1:
        obj->ai.thread.flags &= ~SCRIPT_PAUSED;
        break;
    }
    return 1;
}

/* Whether the object is moving to its goal, and nothing its move command said should stop it is in the way: another
 * object (unk2B6_6) or a map cell (unless unk2B6_7). */
u32 obj_ready_for_step(void *unused, struct FieldObj *obj)
{
    if (obj->moveMode == 0)
    {
        return 0;
    }
    if (obj->unk2B6_6)
    {
        if (FIELD_OBJ_BYTE(obj, 0x24) & 0x78)
        {
            return 0;
        }
    }
    if (!obj->unk2B6_7)
    {
        return 1;
    }
    if ((FIELD_OBJ_BYTE(obj, 0x25) & 0x78) == 0)
    {
        return 1;
    }
    return 0;
}

/* Starts the script queued behind the one the thread has finished, if any. */
void owner_reset_params_from_state(struct ScriptTask *owner, struct ScriptThread *thread)
{
    if (thread->nextPc != 0 && SCRIPT_THREAD_IDLE(thread))
    {
        reset_obj_params_b(owner->ctx, thread, thread->nextPc, thread->nextEnd, thread->nextFlags,
                           thread->nextCaller);
    }
}

/* Ends the thread's wait for a motion once its object's motion is over. */
void thread_toggle_flag40_unless_2b5(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    if ((u8)flag_2b5_bit3(obj) == 0)
    {
        thread->flags ^= SCRIPT_WAIT_MOTION;
    }
}

/* Ends the thread's wait for a move once its object's move is over. */
void thread_toggle_flag02_unless_07(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj_flags_2b5_07_set(obj) == 0)
    {
        thread->flags ^= SCRIPT_WAIT_MOVE;
    }
}

/* Ends the thread's wait for the camera once it has arrived. */
void thread_toggle_flag100_if_idle(struct ScriptTask *owner, void *unused, struct ScriptThread *thread)
{
    if ((u8)obj_has_pending_bits(SCRIPT_ROOM(owner)) == 0)
    {
        thread->flags ^= SCRIPT_WAIT_SCROLL;
    }
}

/* Runs one script thread: its commands until one yields or the script is over. Returns 0 when the thread isn't
 * running, 1 otherwise. */
u32 script_thread_run_step(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread)
{
    u32 cmdArgs[13];
    u8 done;

    if (SCRIPT_THREAD_IDLE(thread))
    {
        return 0;
    }
    done = step_effect_slot(owner, obj, thread);
    while (done == 0)
    {
        decode_stream_run(thread, cmdArgs, gSaveData, gEffectState->vars, gSaveData->roomFlags,
                          (u32 *)(u32)done);
        if ((u8)obj_command_dispatch(owner, obj, thread, cmdArgs) == 0)
        {
            return 1;
        }
        done = step_effect_slot(owner, obj, thread);
    }
    return 1;
}

void task_unlink_reset_desc(u8 *task, u32 flags)
{
    // Clears the task's description to the default one, then unlinks it from the task list
    // (flags bit 0 also frees it).
    *(const struct TaskDesc **)(task + 0x18) = &gDefaultTaskDesc;
    task_remove((struct Task *)task, flags);
}

/* Inserts obj into the task list with priority kind and data, then sets its description (+0x18) to the
 * default task desc. */
u8 *task_insert_default_desc(u8 *obj, u8 kind, u8 *data)
{
    task_insert((struct Task *)obj, kind, data);
    *(const struct TaskDesc **)(obj + 0x18) = &gDefaultTaskDesc;
    return obj;
}

/* Allocates the entries of a slot table, clears them and gives each its own sprite and no slot object
 * (objIndex 0xFF). Reserves object slots for 0x8001 and code entry 0x8004 first. Returns table. */
struct SlotTable *init_obj_slot_table(struct SlotTable *table)
{
    struct SlotEntry *entries;
    struct SlotEntry *entry;
    u32 slotMask;
    u32 none;
    s16 i;

    entries = heap_alloc_raw(1, 0x40, gSlotTableTag);
    table->entries = entries;
    entry = entries;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, entries, 0x40);
    find_or_alloc_obj_slots(7, 0x8001, 1, 0, 0, &slotMask, 0xF);
    ensure_code_entry(0x8004);
    alloc_code_entry(0x8004);
    i = SLOT_TABLE_COUNT;
    none = 0xFFFFFFFF;
    for (; i > 0;)
    {
        entry->objIndex = 0xFF;
        entry->obj = create_obj_de4(0, none, 1, none, none, none, none);
        i--;
        entry++;
    }
    return table;
}

/* Puts a new sprite into the first free slot of a slot table: loads its record, places it at
   baseX, baseY with the given lifetime and makes it visible. Returns the slot index, or 0xFF if all 4 are in use. */
u8 cmd_spawn_obj(struct SlotTable *table, u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY,
                 u8 lifetime)
{
    struct SlotEntry *entry;
    struct Sprite *sprite;
    s16 slot;

    slot = 0;
    entry = table->entries;
    for (; slot < SLOT_TABLE_COUNT; slot++, entry++)
    {
        if (entry->inUse == 0)
        {
            sprite = entry->obj;
            if (SPRITE_ID(sprite) != 0x8004)
            {
                obj_setup_load(sprite, 0x8004);
            }
            obj_load_record(sprite, record, -1, NULL, 0);
            entry->objIndex = objIndex;
            entry->follow = follow;
            entry->baseX = baseX;
            entry->baseY = baseY;
            entry->offsetX = 0;
            entry->offsetY = 0;
            entry->lifetime = lifetime;
            entry->inUse = 1;
            sprite->priority.bits.prio3 = 1;
            sprite->priority.bits.prio2 = 1;
            sprite->priority.bits.prio1 = 1;
            sprite->priority.bits.prio0 = 1;
            sprite->depth = 0;
            sprite_entry_update(sprite);
            return slot;
        }
    }
    return 0xFF;
}
