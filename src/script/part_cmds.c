/* Script commands on owner parts and slot nodes, with small text-entry and slot helpers. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "gfx/sprite_objects.h"
#include "script/object_cmds.h"
#include "script/part_cmds.h"
#include "script/scene_task.h"
#include "system/agb_main.h"
#include "script/slot_values.h"
#include "text/text_box.h"
#include "text/text_window.h"
#include "struct/world.h"
#include "globals.h"
#include "struct/cur_flags28.h"
#include "struct/slot_entry.h"
#include "struct/sprite.h"

struct HeapOwner
{
    void *block;
};

extern void (*gMemRoutines)(u32 a, void *b, u32 c);
extern const u8 gTextEntryTag[];
extern const u8 gLayerEntryTag[];

/* Script command: if the actor of battle slot args[0] moves (args[1] = 0) or stands still (1), jumps to args[2].
 * Returns 1. */
u32 cmd_slot_flag_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 still = 0;
    s32 slot = args[0];
    struct Actor *actor;

    if (slot < 8)
        actor = WORLD_SLOT_ACTOR(slot);
    else
        actor = WORK_SLOT_ACTOR(slot);
    if (actor->dhStep == 0)
        still = 1;
    if (still != args[1])
        thread->thread.pc = args[2];
    return 1;
}

/* Script command: moves the slot the state's curThread belongs to by the vector args[0..2] says (see
   unpack_stream_values), with slot_set_value's value args[4] (mode 1 when the low bits of args[3] are 1), and
   makes the thread wait for the move. */
u32 cmd_slot_set_stream(struct BattleScript *script, struct BattleThread *node, u32 *args)
{
    s32 waitMove = SCRIPT_WAIT_MOVE;
    u8 thread = script->state->curThread;
    u8 slot;
    u32 posX;
    u32 posY;
    u32 posZ;
    u32 valueMode;
    s32 value;

    if (thread < 7)
    {
        slot = thread - 1;
    }
    else
    {
        slot = thread - 7;
    }
    unpack_stream_values(script->ctx, args, &posX, &posY, &posZ);
    value = args[4];
    valueMode = 0;
    if ((args[3] & 3) == 1)
    {
        valueMode = 1;
    }
    slot_set_value(script, slot, value, valueMode);
    slot_set_vec(slot, posX, posY, posZ, 0);
    slot_start_motion(slot, 1);
    node->thread.flags |= waitMove;
    return 0;
}

/* Script command: waits as long as actors are listed in gWorld->list40 (*args 0), a hit is reported (1: flags0B bit
   1, which is cleared) or flags0B bit 0 is set (2). */
u32 cmd_wait_flag_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 flag;

    switch ((s32)*args)
    {
    case 0:
        flag = (u32)gWorld->list40;
        break;
    case 1:
        flag = gWorld->flags0B.bits.popupBusy;
        gWorld->flags0B.bits.popupBusy = 0;
        break;
    case 2:
        flag = gWorld->flags0B.bits.perfect;
        break;
    }
    if (flag != 0)
    {
        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }
    return 1;
}

/* Script command: args[0] is a thread (0: main, 1-22). When whether it runs or waits (SCRIPT_RESUME_CALLER
 * doesn't count) is what args[2] says, jumps to args[3]. */
u32 cmd_owner_flag_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 id = (u8)(*args++ + 1);
    u32 mode = *args++;
    u32 busy;

    if (mode == 0)
    {
        struct BattleThread *threads = &script->state->main;
        u32 flags;

        threads += id;
        flags = threads->thread.flags & 0xFF7;
        busy = ((-flags) | flags) >> 31;
    }
    if (busy != *args)
    {
        return 1;
    }
    thread->thread.pc = args[1];
    return 1;
}

/* Script command: ends the thread's script or returns from its call (restore_obj_word0). args[0] nonzero also
 * sets bit 1 of the world's flags2BF. */
u8 cmd_restore_word0(struct BattleScript *script, struct ScriptThread *thread, u32 *args)
{
    if (args[0] != 0)
    {
        gWorld->flags2BF.bits.scriptOver = 1;
    }
    return restore_obj_word0(script->ctx, thread);
}

/* Script command: sets variable args[0] to 1 when a thread is running, else 0. args[1] is 0 for the main
   thread, 1 for part args[2]. */
u32 cmd_owner_set_var(struct BattleScript *script, struct BattleThread *node, u32 *args, u32 *vars)
{
    struct BattleThread *part;
    struct BattleScriptState *state;

    switch (args[1])
    {
    case 0:
        part = &script->state->main;
        state = (struct BattleScriptState *)part;
        break;
    case 1:
        part = &script->state->parts[args[2]];
        state = script->state;
        break;
    default:
        state = script->state;
        break;
    }
    set_var(vars, node->thread.vars, &state->localFlags, &node->localFlags, *args,
            part->thread.flags & SCRIPT_RUNNING);
    return 1;
}

/* Script command: jumps to args[1] while a thread is running: the main one (args[0] == 0) or part args[2]
   (args[0] == 1). */
u32 cmd_owner_part_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 sel = *args++;
    struct BattleThread *part;

    switch (sel)
    {
    case 0:
        part = &script->state->main;
        break;
    case 1:
        part = &script->state->parts[args[1]];
        break;
    }
    if (part->thread.flags & SCRIPT_RUNNING)
    {
        thread->thread.pc = *args;
    }
    return 1;
}

/* Script command: ends a thread's script: the main one's (args[0] == 0), part args[1]'s (1) or its own. */
u32 cmd_owner_part_reset(struct BattleScript *script, struct BattleThread *node, u32 *args)
{
    struct BattleThread *part;
    s16 count;

    switch (*args++)
    {
    case 0:
        part = &script->state->main;
        break;
    case 1:
        part = (struct BattleThread *)((u8 *)script->state + (((*args + 1) << 24) >> 16));
        break;
    default:
        part = node;
        break;
    }
    part->thread.end = part->thread.pc;
    part->thread.flags = SCRIPT_RUNNING;
    for (count = 23; count > 0; count--)
    {
    }
    return 1;
}

/* Script command: starts script args[1] in the main thread (args[0] == 0) or, when it's idle, in part `slot`
 * (args[0] == 1). */
u32 cmd_reset_obj_part(struct BattleScript *script, struct BattleThread *unused, u32 *args, u8 slot)
{
    struct BattleThread *part;

    switch (*args++)
    {
    case 0:
        part = &script->state->main;
        reset_obj_params_b(script->ctx, &part->thread, *args, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 1:
        if (slot <= 5)
        {
            part = &script->state->parts[slot];
            if (SCRIPT_THREAD_IDLE(&part->thread))
            {
                reset_obj_params_b(script->ctx, &part->thread, *args, 0, SCRIPT_RUNNING, 0xFF);
                part->slot = slot;
            }
        }
        break;
    }
    return 1;
}

/* Script command: stops the thread of slot args[0] and ends its script. */
u32 cmd_part_shift(struct BattleScript *script, void *unused, u32 *args)
{
    struct BattleThread *threads = &script->state->main + args[0];

    threads[BATTLE_THREAD_SLOTS].thread.flags = 0;
    threads[BATTLE_THREAD_SLOTS].thread.pc = threads[BATTLE_THREAD_SLOTS].thread.end;
    return 1;
}

/* Script command: runs the command again next frame while a slot's thread started by thread `caller` runs: any
   of the 16, or only args[1]'s when args[0] is 0. */
u32 cmd_find_part_copy(struct BattleScript *script, struct ScriptThread *thread, u32 *args, u8 caller)
{
    struct BattleThread *node = script->state->slots;
    u32 count = 16;
    s16 remaining;

    if (args[0] == 0)
    {
        node += args[1];
        count = 1;
    }
    remaining = count;
    if (remaining != 0)
    {
        do
        {
            if ((node->thread.flags & SCRIPT_RUNNING) != 0 && node->thread.caller == caller)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            remaining--;
            node++;
        } while (remaining > 0);
    }
    return 1;
}

/* Script command: pauses (args[0] == 0) or continues (1) the thread of slot args[1]. */
u32 cmd_part_flag4(struct BattleScript *script, void *unused, u32 *args)
{
    u16 paused = SCRIPT_PAUSED;
    struct BattleThread *threads = &script->state->main + args[1];
    u16 *flags;

    switch (args[0])
    {
    case 0:
        flags = &threads[BATTLE_THREAD_SLOTS].thread.flags;
        *flags |= paused;
        break;
    case 1:
        flags = &threads[BATTLE_THREAD_SLOTS].thread.flags;
        *flags &= ~SCRIPT_PAUSED;
        break;
    default:
        return 1;
    }
    return 1;
}

/* Runs a thread's commands until its script ends or one of them waits. Returns 0 when the thread isn't
 * running, otherwise 1. */
u32 cmd_node_stream(struct BattleScript *script, struct BattleThread *node)
{
    u32 args[13];

    if (SCRIPT_THREAD_IDLE(&node->thread))
    {
        return 0;
    }
    while ((u8)node_step(script, node) == 0)
    {
        decode_stream_run(&node->thread, args, gSaveData, script->state->vars, &script->state->localFlags,
                          &node->localFlags);
        if (run_node_command(script, node, args) == 0)
        {
            return 1;
        }
    }
    return 1;
}

/* The thread stops waiting for the move once the actor of battle slot `slot` has arrived. */
void cmd_slot_clear_flag2(struct BattleScript *script, struct BattleThread *thread, u8 slot)
{
    struct Actor *actor;

    if (slot < 8)
        actor = WORLD_SLOT_ACTOR(slot);
    else
        actor = WORK_SLOT_ACTOR(slot);
    if (actor->motionLeft == 0)
        thread->thread.flags &= ~SCRIPT_WAIT_MOVE;
}

/* Checks the 6 parts of the owner's state (0x100 bytes apart) against node: a part still in level mode
   (flag 0x1000) must not be below node's level (one level higher when idx is past it), and a part not in
   it must have no busy bits (0xFF7). When every part passes, node's level mode (0x1000) is cleared. */
void cmd_part_scan(struct BattleScript *script, struct BattleThread *node, u8 idx)
{
    struct BattleThread *part;
    s32 i;
    s32 canClear;
    u16 levelBit;
    u16 busyMask;
    s32 nodeLevel;
    s32 partLevel;

    part = script->state->parts;
    canClear = 1;
    i = 0;
    levelBit = BATTLE_SCRIPT_WAIT_LEVEL;
    busyMask = 0xFF7;
    for (; i <= 5; i++, part++)
    {
        if (part != node)
        {
            if (levelBit & part->thread.flags)
            {
                nodeLevel = node->level;
                partLevel = part->level;
                if (idx > i ? partLevel < nodeLevel + 1 : partLevel < nodeLevel)
                {
                    canClear = 0;
                    break;
                }
            }
            else
            {
                register u32 busy asm("r0") = busyMask & part->thread.flags;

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
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_LEVEL;
    }
}

/* Ends the thread's wait for flag 0x4000 of the state's flag variable once that is set. */
void clear_node_bit9(struct BattleScript *script, struct BattleThread *node)
{
    if (script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] & 0x4000)
    {
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_FLAG_4000;
    }
}

/* Ends the thread's wait for its linked slot once that slot's thread doesn't wait for an animation. */
void slot_clear_flag800_if_idle(struct BattleScript *script, struct BattleThread *node)
{
    u32 linked = node->linkedSlot;
    struct BattleScriptState *state = script->state;

    if ((linked[state->slots].thread.flags & SCRIPT_WAIT_ANIM) == 0)
    {
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_SLOT;
    }
}

/* Gives text idx (see create_text_entry) a BG layer (layer, pal, gfx, bgArg, mode 2) and makes it the
 * script's bgText, after setting gCurObj's halfword 0x20 (curWord20) and the 4-bit field at 0x28 (curMid4).
 * Then gives the script a fresh slot table. */
void setup_bg_entry(struct BattleScript *script, u8 idx, u8 layer, u8 pal, void *gfx, u16 bgArg,
                    u16 curWord20, u8 curMid4)
{
    struct BattleScriptState *state = script->state;
    u8 *cur = gCurObj;
    struct TextHolder *text;
    u32 zero;

    zero = 0;
    *(u16 *)(cur + 0x20) = curWord20;
    ((struct CurFlags28 *)(cur + 0x28))->mid4 = curMid4;
    text = script->texts[idx];
    script->bgText = text;
    flags_vars_setup_bg_layer(text, layer, pal, gfx, 2, bgArg, (u32)&state->vars[SCRIPT_VAR(52)], zero, zero);
    script->slotTable = init_obj_slot_table(heap_alloc2(4, 0, gLayerEntryTag, 0));
}

/* Makes a text holder over the region [regionBase, regionBase + regionSize) with recordCount
 * records (init_text_obj), stores it in the script's texts[idx] and returns its records pointer. */
u32 create_text_entry(struct BattleScript *script, u8 idx, u32 regionBase, u32 regionSize, u32 recordCount)
{
    struct TextHolder **slot;
    struct TextHolder *holder;
    u32 off = idx << 2;

    slot = script->texts;
    slot = (struct TextHolder **)((u8 *)slot + off);

    holder = heap_alloc2(8, 0, gTextEntryTag, 0);
    holder = init_text_obj(holder, regionBase, regionSize, recordCount);
    *slot = holder;
    return load_u32((u32 *)holder);
}

/* Returns part idx's thread flags (nonzero while its script runs or waits). */
u16 read_entry_half_1a0(struct BattleScript *script, u8 idx)
{
    struct BattleThread *part = &script->state->main + idx;

    return part[BATTLE_THREAD_PARTS].thread.flags;
}

/* Sets script variable BATTLE_VAR_49. */
void set_state_word_1784(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_49)] = value;
}

/* Sets script variable BATTLE_VAR_SLOT. */
void owner_set_slot_number(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_SLOT)] = value;
}

/* Sets script variable BATTLE_VAR_48. */
void set_state_word_1780(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_48)] = value;
}

/* Sets the bits in mask in the script's flag variable for one frame (flagsToClear). */
void owner_set_flags_both(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
    script->state->flagsToClear |= mask;
}

/* Clears the bits in mask in the script's flag variable. */
void owner_clear_flags_1788(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] &= ~mask;
}

/* Sets the bits in mask in the script's flag variable. */
void owner_set_flags_1788(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
}

/* Clears part idx's thread and slot idx's. */
void owner_clear_slot_buffers(struct BattleScript *script, u8 idx)
{
    struct BattleThread *node;

    node = &script->state->parts[idx];
    gMemRoutines(0, node, sizeof *node);
    node = &script->state->slots[idx];
    gMemRoutines(0, node, sizeof *node);
}

/* Stops part idx's thread and starts script pc in it. */
void reset_entry_part(struct BattleScript *script, u8 idx, u32 pc)
{
    u32 args[2];
    struct BattleScriptState *state;

    args[0] = 1;
    args[1] = pc;
    state = script->state;
    idx[state->parts].thread.flags = 0;
    cmd_reset_obj_part(script, &script->state->main, args, idx);
}

/* Starts script pc in the main thread. */
void reset_root_params(struct BattleScript *script, u32 pc)
{
    reset_obj_params_b(script->ctx, &script->state->main.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
}

/* Moves slot idx's sprite to its base position plus its offset, and sets its draw order: 0x7FFF - y. */
void slot_place_sprite(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = &table->entries[idx];
    struct Sprite *sprite = entry->obj;
    u32 y;

    sprite->x = entry->baseX + entry->offsetX;
    y = entry->offsetY;
    entry = (struct SlotEntry *)(u32)entry->baseY;
    y += (u32)entry;
    sprite->y = y;
    sprite->depth = 0x7FFF - y;
}

/* Counts down the lifetime of slot idx. Returns 0 when the slot is free or its lifetime has just ended, in
 * which case its sprite is detached and the slot is freed; returns 1 while it is still counting. */
u32 slot_countdown_step(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = &table->entries[idx];
    u8 left;

    if (entry->inUse == 0)
    {
        return 0;
    }
    if (entry->lifetime == 0)
    {
        return 1;
    }
    left = --entry->lifetime;
    if (left != 0)
    {
        return 1;
    }
    {
        struct SlotEntry *entry = &table->entries[idx];

        obj_detach_active(entry->obj);
        entry->inUse = left;
    }
    return 0;
}

/* Detaches the sprite of slot idx from the active list and frees the slot. */
void slot_detach_entry(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = &table->entries[idx];

    obj_detach_active(entry->obj);
    entry->inUse = 0;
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
