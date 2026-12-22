/* Script commands on owner parts and slot nodes, with small text-entry and slot helpers. */

#include "global.h"
#include "struct/screen_timer.h"
#include "system/ram_routines.h"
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
#include "struct/sprite.h"

struct HeapOwner
{
    void *block;
};

extern const u8 gHeapTagBattleText[];
extern const u8 gHeapTagBattleEmotes[];

/* Script command: if the actor of battle slot args[0] moves (args[1] = 0) or stands still (1), jumps to args[2].
 * Returns 1. */
u32 cmd_branch_if_slot_still(struct BattleScript *script, struct BattleThread *thread, u32 *args)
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
   script_direction_offset), with slot_set_speed_or_time's value args[4] (mode 1 when the low bits of args[3] are 1), and
   makes the thread wait for the move. */
u32 cmd_own_move_in_direction(struct BattleScript *script, struct BattleThread *node, u32 *args)
{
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
    script_direction_offset(script->ctx, args, &posX, &posY, &posZ);
    value = args[4];
    valueMode = 0;
    if ((args[3] & 3) == 1)
    {
        valueMode = 1;
    }
    slot_set_speed_or_time(script, slot, value, valueMode);
    slot_set_target(slot, posX, posY, posZ, 0);
    slot_start_motion(slot, 1);
    node->thread.flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

/* Script command: waits as long as actors are listed in gWorld->blockingTasks (*args 0), a hit is reported (1: displayFlags bit
   1, which is cleared) or perfect is set (2). */
u32 cmd_wait_battle(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 flag;

    switch ((s32)*args)
    {
    case 0:
        flag = (u32)gWorld->blockingTasks;
        break;
    case 1:
        flag = gWorld->displayFlags.bits.popupBusy;
        gWorld->displayFlags.bits.popupBusy = 0;
        break;
    case 2:
        flag = gWorld->displayFlags.bits.perfect;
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
u32 cmd_branch_if_thread_busy(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u8 id = *args++ + 1;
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

/* Script command: ends the thread's script or returns from its call (cmd_return). args[0] nonzero also
 * sets scriptOver. */
u8 cmd_battle_return(struct BattleScript *script, struct ScriptThread *thread, u32 *args)
{
    if (args[0] != 0)
    {
        gWorld->turnFlags.bits.scriptOver = 1;
    }
    return cmd_return(script->ctx, thread);
}

/* Script command: sets variable args[0] to 1 when a thread is running, else 0. args[1] is 0 for the main
   thread, 1 for part args[2]. */
u32 cmd_battle_set_var_thread_runs(struct BattleScript *script, struct BattleThread *node, u32 *args,
                                   u32 *vars)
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
u32 cmd_battle_branch_if_thread_runs(struct BattleScript *script, struct BattleThread *thread, u32 *args)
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
u32 cmd_battle_stop_thread(struct BattleScript *script, struct BattleThread *node, u32 *args)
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
u32 cmd_battle_start_thread(struct BattleScript *script, struct BattleThread *unused, u32 *args, u8 slot)
{
    struct BattleThread *part;

    switch (*args++)
    {
    case 0:
        part = &script->state->main;
        thread_start_script(script->ctx, &part->thread, *args, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 1:
        if (slot <= 5)
        {
            part = &script->state->parts[slot];
            if (SCRIPT_THREAD_IDLE(&part->thread))
            {
                thread_start_script(script->ctx, &part->thread, *args, 0, SCRIPT_RUNNING, 0xFF);
                part->slot = slot;
            }
        }
        break;
    }
    return 1;
}

/* Script command: stops the thread of slot args[0] and ends its script. */
u32 cmd_stop_slot_script(struct BattleScript *script, void *unused, u32 *args)
{
    struct BattleThread *threads = &script->state->main + args[0];

    threads[BATTLE_THREAD_SLOTS].thread.flags = 0;
    threads[BATTLE_THREAD_SLOTS].thread.pc = threads[BATTLE_THREAD_SLOTS].thread.end;
    return 1;
}

/* Script command: runs the command again next frame while a slot's thread started by thread `caller` runs: any
   of the 16, or only args[1]'s when args[0] is 0. */
u32 cmd_wait_slot_script(struct BattleScript *script, struct ScriptThread *thread, u32 *args, u8 caller)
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
    while (remaining > 0)
    {
        if ((node->thread.flags & SCRIPT_RUNNING) != 0 && node->thread.caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        remaining--;
        node++;
    }
    return 1;
}

/* Script command: pauses (args[0] == 0) or continues (1) the thread of slot args[1]. */
u32 cmd_pause_slot_script(struct BattleScript *script, void *unused, u32 *args)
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
u32 battle_script_run_thread(struct BattleScript *script, struct BattleThread *node)
{
    u32 args[13];

    if (SCRIPT_THREAD_IDLE(&node->thread))
    {
        return 0;
    }
    while (battle_script_next_command(script, node) == 0)
    {
        script_fetch_command(&node->thread, args, gGameVars, script->state->vars, &script->state->localFlags,
                             &node->localFlags);
        if (battle_script_run_command(script, node, args) == 0)
        {
            return 1;
        }
    }
    return 1;
}

/* The thread stops waiting for the move once the actor of battle slot `slot` has arrived. */
void battle_script_check_move(struct BattleScript *script, struct BattleThread *thread, u8 slot)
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
void battle_script_check_level(struct BattleScript *script, struct BattleThread *node, u8 idx)
{
    s32 i;
    u32 canClear;
    s32 nodeLevel;
    s32 partLevel;
    struct BattleThread *part = script->state->parts;

    canClear = 1;
    for (i = 0; i <= 5; i++, part++)
    {
        if (part != node)
        {
            if (part->thread.flags & BATTLE_SCRIPT_WAIT_LEVEL)
            {
                nodeLevel = node->level;
                partLevel = part->level;
                if (idx > i ? partLevel < nodeLevel + 1 : partLevel < nodeLevel)
                {
                    canClear = 0;
                    break;
                }
            }
            else if (part->thread.flags & 0xFF7)
            {
                canClear = 0;
                break;
            }
        }
    }
    if (canClear)
    {
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_LEVEL;
    }
}

/* Ends the thread's wait for flag 0x4000 of the state's flag variable once that is set. */
void battle_script_check_attack(struct BattleScript *script, struct BattleThread *node)
{
    if (script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] & 0x4000)
    {
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_FLAG_4000;
    }
}

/* Ends the thread's wait for its linked slot once that slot's thread doesn't wait for an animation. */
void battle_script_check_slot(struct BattleScript *script, struct BattleThread *node)
{
    if ((node->linkedSlot[script->state->slots].thread.flags & SCRIPT_WAIT_ANIM) == 0)
    {
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_SLOT;
    }
}

/* Gives text idx (see battle_script_create_text) a BG layer (layer, pal, gfx, bgArg, mode 2) and makes it the
   script's bgText, sets the on-screen timer's tile and palette, and gives the script a fresh slot table. */
void battle_script_init_text_layer(struct BattleScript *script, u8 idx, u8 layer, u8 pal, void *gfx,
                                   u16 bgArg, u16 timerTile, u8 timerPalette)
{
    struct BattleScriptState *state = script->state;
    struct TextLayer *text;

    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    text = script->texts[idx];
    script->bgText = text;
    text_layer_set_bg(text, layer, pal, gfx, 2, bgArg, &state->vars[SCRIPT_VAR(52)], NULL, NULL);
    script->emotes = battle_emotes_init(heap_new(sizeof(struct Emotes), 0, gHeapTagBattleEmotes, 0));
}

/* Makes a text holder over the region [regionBase, regionBase + regionSize) with recordCount
 * records (text_layer_init), stores it in the script's texts[idx] and returns its tile heap. */
struct TileHeap *battle_script_create_text(struct BattleScript *script, u8 idx, u32 regionBase,
                                           u32 regionSize, u32 recordCount)
{
    struct TextLayer **slot;
    u32 ofs = idx * sizeof *slot;

    slot = script->texts;
    slot = (struct TextLayer **)((u8 *)slot + ofs);
    *slot = text_layer_init(heap_new(8, 0, gHeapTagBattleText, 0), regionBase, regionSize, recordCount);
    return text_layer_heap(*slot);
}

/* Returns part idx's thread flags (nonzero while its script runs or waits). */
u16 battle_script_part_flags(struct BattleScript *script, u8 idx)
{
    struct BattleThread *part = &script->state->main + idx;

    return part[BATTLE_THREAD_PARTS].thread.flags;
}

/* Sets script variable BATTLE_VAR_49. */
void battle_script_set_var_49(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_49)] = value;
}

/* Sets script variable BATTLE_VAR_SLOT. */
void battle_script_set_slot_var(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_SLOT)] = value;
}

/* Sets script variable BATTLE_VAR_48. */
void battle_script_set_enemies_left(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_48)] = value;
}

/* Sets the bits in mask in the script's flag variable for one frame (flagsToClear). */
void battle_script_raise_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
    script->state->flagsToClear |= mask;
}

/* Clears the bits in mask in the script's flag variable. */
void battle_script_clear_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] &= ~mask;
}

/* Sets the bits in mask in the script's flag variable. */
void battle_script_set_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
}

/* Clears part idx's thread and slot idx's. */
void battle_script_clear_slot(struct BattleScript *script, u8 idx)
{
    struct BattleThread *node;

    node = &script->state->parts[idx];
    MEM_FILL(0, node, sizeof *node);
    node = &script->state->slots[idx];
    MEM_FILL(0, node, sizeof *node);
}

/* Stops part idx's thread and starts script pc in it. */
void battle_script_start_part(struct BattleScript *script, u8 idx, u32 pc)
{
    u32 args[2];

    args[0] = 1;
    args[1] = pc;
    idx[script->state->parts].thread.flags = 0;
    cmd_battle_start_thread(script, &script->state->main, args, idx);
}

/* Starts script pc in the main thread. */
void battle_script_start_main(struct BattleScript *script, u32 pc)
{
    thread_start_script(script->ctx, &script->state->main.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
}

/* Moves slot idx's sprite to its base position plus its offset, and sets its draw order: 0x7FFF - y. */
void battle_emote_place(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    struct Sprite *sprite = entry->sprite;

    sprite->x = entry->baseX + entry->offsetX;
    sprite->y = entry->baseY + entry->offsetY;
    sprite->depth = 0x7FFF - sprite->y;
}

/* Counts down the lifetime of slot idx. Returns 0 when the slot is free or its lifetime has just ended, in
 * which case its sprite is detached and the slot is freed; returns 1 while it is still counting. */
u32 battle_emote_countdown(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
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
        struct Emote *entry = &table->entries[idx];

        sprite_hide(entry->sprite);
        entry->inUse = left;
    }
    return 0;
}

/* Detaches the sprite of slot idx from the active list and frees the slot. */
void battle_emote_hide(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];

    sprite_hide(entry->sprite);
    entry->inUse = 0;
}

/* Frees the owner's heap block. With bit 0 of flags set, also frees the owner struct itself. */
void battle_emotes_destroy(struct HeapOwner *owner, u32 flags)
{
    heap_free(owner->block);
    if (flags & 1)
    {
        heap_delete(owner);
    }
}
