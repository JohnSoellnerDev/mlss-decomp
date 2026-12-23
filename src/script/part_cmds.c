/* Commands and helpers of the battle scripts for their threads: start, stop, pause and wait for them, plus
 * what the battle calls to start scripts, set their variables and tell them about events. */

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
#include "script/battle_slots.h"
#include "script/var_cmds.h"
#include "text/text_box.h"
#include "text/text_window.h"
#include "struct/world.h"
#include "struct/sprite.h"

extern const u8 gHeapTagBattleText[];
extern const u8 gHeapTagBattleEmotes[];

/* Jumps to args[2] if whether the actor of slot args[0] stands still is args[1]. */
u32 cmd_branch_if_slot_still(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 still = 0;

    if (slot_actor(args[0])->dhStep == 0)
        still = 1;
    if (still != args[1])
        thread->thread.pc = args[2];
    return 1;
}

/* The own actor walks off in a direction (args[0..2], script_direction_offset) and the thread waits until it
 * is there. args[4] is its speed if args[3] is 1, else the time it takes. */
u32 cmd_own_move_in_direction(struct BattleScript *owner, struct BattleThread *node, u32 *args)
{
    u8 slot = OWN_SLOT(owner);
    u32 posX;
    u32 posY;
    u32 posZ;

    script_direction_offset(owner->ctx, args, &posX, &posY, &posZ);
    slot_set_speed_or_time(owner, slot, args[4], (args[3] & 3) == 1);
    slot_set_target(slot, posX, posY, posZ, 0);
    slot_start_motion(slot, 1);
    node->thread.flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

/* Waits while tasks hold the battle up (args[0] = 0), damage numbers are shown (1) or the perfect sign is up
 * (2). */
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

/* Jumps to args[3] if whether thread args[0] + 1 is busy is args[2]. args[1] is always 0. */
u32 cmd_branch_if_thread_busy(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u8 id = *args++ + 1;
    u32 mode = *args++;
    u32 busy;

    if (mode == 0)
    {
        struct BattleThread *threads = &script->state->main;

        threads += id;
        busy = (threads->thread.flags & BATTLE_SCRIPT_BUSY) ? 1 : 0;
    }
    if (busy != *args)
        return 1;
    thread->thread.pc = args[1];
    return 1;
}

/* cmd_return; args[0] != 0 also tells the turn that the script is over. */
u8 cmd_battle_return(struct BattleScript *script, struct ScriptThread *thread, u32 *args)
{
    if (args[0] != 0)
    {
        gWorld->turnFlags.bits.scriptOver = 1;
    }
    return cmd_return(script->ctx, thread);
}

/* Sets variable args[0] to whether the main thread (args[1] = 0) or that of part args[2] (1) runs. */
u32 cmd_battle_set_var_thread_runs(struct BattleScript *script, struct BattleThread *node, u32 *args,
                                   u32 *vars)
{
    struct BattleThread *part;

    switch (args[1])
    {
    case 0:
        part = &script->state->main;
        break;
    case 1:
        part = &script->state->parts[args[2]];
        break;
    }
    set_var(vars, node->thread.vars, &script->state->localFlags, &node->localFlags, *args,
            part->thread.flags & SCRIPT_RUNNING);
    return 1;
}

/* Jumps to args[1] if the main thread (args[0] = 0) or that of part args[2] (1) runs. */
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

/* Ends the script of the main thread (args[0] = 0), of part args[1] (1) or its own. */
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
        part = &(&script->state->main)[(u8)(*args + 1)];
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

/* Starts script args[1] in the main thread (args[0] = 0) or in that of part `slot` if it is idle (1). */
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

/* Ends the script of slot args[0]. */
u32 cmd_stop_slot_script(struct BattleScript *script, void *unused, u32 *args)
{
    struct ScriptThread *thread = SLOT_THREAD(script, args[0]);

    thread->flags = 0;
    thread->pc = thread->end;
    return 1;
}

/* Waits while a script that thread `caller` started runs in slot args[1] (args[0] = 0) or in any slot (1). */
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
    for (remaining = count; remaining > 0; remaining--, node++)
    {
        if ((node->thread.flags & SCRIPT_RUNNING) != 0 && node->thread.caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }
    return 1;
}

/* Pauses the script of slot args[1] (args[0] = 0) or lets it go on (1). */
u32 cmd_pause_slot_script(struct BattleScript *script, void *unused, u32 *args)
{
    struct ScriptThread *thread = SLOT_THREAD(script, args[1]);

    switch (args[0])
    {
    case 0:
        thread->flags |= SCRIPT_PAUSED;
        break;
    case 1:
        thread->flags &= ~SCRIPT_PAUSED;
        break;
    }
    return 1;
}

/* Runs the commands of a thread until its script ends or waits. Returns 0 when it has no script. */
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

/* SCRIPT_WAIT_MOVE: the wait is over when the actor of the slot has arrived. */
void battle_script_check_move(struct BattleScript *script, struct BattleThread *thread, u8 slot)
{
    struct Actor *actor;

    actor = own_slot_actor(slot);
    if (actor->motionLeft == 0)
        thread->thread.flags &= ~SCRIPT_WAIT_MOVE;
}

/* BATTLE_SCRIPT_WAIT_LEVEL: the wait is over when no other part is busy and none waits at a lower level. Of
 * those at the same level the first goes on first. */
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
            else if (part->thread.flags & BATTLE_SCRIPT_BUSY)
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

/* BATTLE_SCRIPT_WAIT_ATTACK: the wait is over when the battle says that the attack is. */
void battle_script_check_attack(struct BattleScript *script, struct BattleThread *node)
{
    if (script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] & BATTLE_EVENT_ENEMY_ATTACK_OVER)
    {
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_ATTACK;
    }
}

/* BATTLE_SCRIPT_WAIT_SLOT: the wait is over when the linked slot's animation is. */
void battle_script_check_slot(struct BattleScript *script, struct BattleThread *node)
{
    if (((&script->state->slots[node->linkedSlot].thread)->flags & SCRIPT_WAIT_ANIM) == 0)
    {
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_SLOT;
    }
}

/* Shows text idx on a BG layer, where the scripts' text boxes then are, sets up the on-screen timer and
 * makes the emotes. */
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

/* Makes text idx with its own VRAM region for tiles and returns the heap of that region. */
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

/* The flags of a part's thread: 0 when it runs no script. */
u16 battle_script_part_flags(struct BattleScript *script, u8 idx)
{
    struct BattleThread *part = &script->state->main + idx;

    return part[BATTLE_THREAD_PARTS].thread.flags;
}

/* Not used. */
void battle_script_set_var_49(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_49)] = value;
}

void battle_script_set_slot_var(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_SLOT)] = value;
}

void battle_script_set_enemies_left(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_ENEMIES_LEFT)] = value;
}

/* Sets events (bits of BATTLE_VAR_FLAGS) for one frame. */
void battle_script_raise_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
    script->state->flagsToClear |= mask;
}

void battle_script_clear_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] &= ~mask;
}

/* Sets events until they are cleared. */
void battle_script_set_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
}

/* Clears the threads of part idx and slot idx. */
void battle_script_clear_slot(struct BattleScript *script, u8 idx)
{
    struct BattleThread *node;

    node = &script->state->parts[idx];
    MEM_FILL(0, node, sizeof *node);
    node = &script->state->slots[idx];
    MEM_FILL(0, node, sizeof *node);
}

/* Starts script pc in a part's thread, whatever it was doing. */
void battle_script_start_part(struct BattleScript *script, u8 idx, u32 pc)
{
    u32 args[2];

    args[0] = 1;
    args[1] = pc;
    PART_THREAD(script, idx)->flags = 0;
    cmd_battle_start_thread(script, &script->state->main, args, idx);
}

/* Starts script pc in the main thread. */
void battle_script_start_main(struct BattleScript *script, u32 pc)
{
    thread_start_script(script->ctx, &script->state->main.thread, pc, 0, SCRIPT_RUNNING, 0xFF);
}

void battle_emote_place(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    struct Sprite *sprite = entry->sprite;

    sprite->x = entry->baseX + entry->offsetX;
    sprite->y = entry->baseY + entry->offsetY;
    sprite->depth = 0x7FFF - sprite->y;
}

/* Counts the time of an emote down and hides it at the end. Returns 0 when it isn't shown any more. */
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

void battle_emote_hide(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];

    sprite_hide(entry->sprite);
    entry->inUse = 0;
}

/* Frees the emotes, with bit 0 of flags also the table itself. */
void battle_emotes_destroy(struct Emotes *table, u32 flags)
{
    heap_free(table->entries);
    if (flags & 1)
        heap_delete(table);
}
