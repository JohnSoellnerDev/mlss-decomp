/* Scene task: its setup, per-frame update, object ticking and move-node commands. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/sprite.h"
#include "struct/battle_params.h"
#include "struct/world.h"
#include "struct/script.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "script/scene_task.h"
#include "script/slot_cmds.h"
#include "script/script_commands.h"
#include "system/agb_main.h"
#include "text/text_box.h"
#include "gfx/sprite_objects.h"
#include "text/text_window.h"
#include "struct/world_shake.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "script/part_cmds.h"
#include "script/slot_values.h"
#include "struct/task.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"

extern const u8 gBattleScriptClass[];
extern const u8 gHeapTagBattleScriptState[];

/* Sets up a battle script task (the counterpart of battle_script_destroy): puts it into the task list with a
 * cleared state and makes the scripts read their commands with the battle's tables. */
struct BattleScript *battle_script_init(struct BattleScript *script, u8 prio, const u8 *tag)
{
    struct BattleScriptState *state;
    u32 size;
    struct TextLayer **text;
    s16 i;

    task_insert(&script->task, prio, tag);
    script->task.vtable = gBattleScriptClass;
    size = sizeof *state;
    state = heap_alloc_block(1, size, gHeapTagBattleScriptState);
    script->state = state;
    MEM_FILL(0, state, size);
    set_script_commands(gGameVars, SCRIPT_COMMANDS_BATTLE);
    i = 2;
    text = script->texts;
    for (; i > 0; i--)
    {
        *text = NULL;
        text++;
    }
    script->bgText = NULL;
    script->emotes = NULL;
    return script;
}

/* Tears down a battle script task: frees its texts, slot table and state, goes back to the field
 * scripts' command tables and removes the task (task_remove with `kind`). */
void battle_script_destroy(struct BattleScript *script, u32 kind)
{
    struct Emotes *table;
    struct TextLayer **text;
    s16 i;

    script->task.vtable = gBattleScriptClass;
    i = 2;
    text = script->texts;
    for (; i > 0; i--)
    {
        if (*text != NULL)
        {
            text_layer_destroy(*text, 3);
        }
        *text = NULL;
        text++;
    }
    table = script->emotes;
    if (table != NULL)
    {
        heap_free(table->entries);
        heap_delete(table);
        script->emotes = NULL;
    }
    if (script->state != NULL)
    {
        heap_free(script->state);
        script->state = NULL;
    }
    script->bgText = NULL;
    set_script_commands(gGameVars, SCRIPT_COMMANDS_FIELD);
    task_remove(&script->task, kind);
}

/* Inline copies of emote_countdown and emote_place (text/text_window.c). */
static inline u8 slot_countdown_inline(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    u8 left;

    if (entry->inUse == 0)
        return 0;
    if (entry->lifetime != 0)
    {
        left = --entry->lifetime;
        if (left == 0)
        {
            struct Emote *slot = &table->entries[idx];

            sprite_hide(slot->sprite);
            slot->inUse = left;
            return 0;
        }
    }
    return 1;
}

static inline void update_slot_bounds_inline(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    struct Sprite *obj = entry->sprite;

    obj->x = entry->baseX + entry->offsetX;
    obj->y = entry->baseY + entry->offsetY;
    obj->depth = 0x7FFF - obj->y;
}

/* One frame of the battle's scripts: the waits of all threads, then the main thread, the parts' and the
 * slots' threads that wait for nothing, the screen shake, the text, and the sprites shown over it. */
void battle_script_update(struct BattleScript *script)
{
    struct BattleThread *thread;
    u8 *curThread;
    struct BattleThread *end;
    struct Emote *entry;
    struct Actor *followed;
    s16 i;
    s32 x;
    s32 y;

    thread = &script->state->main;
    curThread = &script->state->curThread;
    battle_script_update_waits(script);
    *curThread = 0;
    if ((thread->thread.flags &
         (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | BATTLE_SCRIPT_HOLD | BATTLE_SCRIPT_WAIT_SLOT)) == 0)
        battle_script_run_thread(script, thread);
    *curThread = *curThread + 1;
    thread++;
    end = script->state->slots;
    while (thread != end)
    {
        if ((thread->thread.flags &
             (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM | BATTLE_SCRIPT_WAIT_FLAG_4000 |
              BATTLE_SCRIPT_HOLD | BATTLE_SCRIPT_WAIT_SLOT | BATTLE_SCRIPT_WAIT_LEVEL)) == 0)
        {
            script->state->vars[SCRIPT_VAR(BATTLE_VAR_SLOT)] = thread->slot;
            battle_script_run_thread(script, thread);
        }
        thread++;
        *curThread = *curThread + 1;
    }
    end = (struct BattleThread *)script->state->vars;
    while (thread != end)
    {
        if ((thread->thread.flags & (SCRIPT_WAIT_MOVE | SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM |
                                     BATTLE_SCRIPT_HOLD)) == 0)
        {
            script->state->vars[SCRIPT_VAR(BATTLE_VAR_OWN_SLOT)] = thread->slot;
            battle_script_run_thread(script, thread);
        }
        thread++;
        *curThread = *curThread + 1;
    }
    battle_script_step_shake(script);
    if (script->bgText->state->openBoxes != 0)
        script->bgText->state->openBoxes = text_layer_update(script->bgText);
    i = 0;
    entry = script->emotes->entries;
    do
    {
        if (slot_countdown_inline(script->emotes, i) != 0)
        {
            if (entry->follow != 0)
            {
                slot_screen_pos(script, entry->entity, &x, &y, NULL);
                if (entry->entity <= 7)
                    followed = WORLD_SLOT_ACTOR(entry->entity);
                else
                    followed = WORK_SLOT_ACTOR(entry->entity);
                y -= ((s8 *)followed)[0xC5];
                entry->offsetX = x;
                entry->offsetY = y;
            }
            update_slot_bounds_inline(script->emotes, i);
        }
        i++;
        entry++;
    } while (i < EMOTE_COUNT);
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] &= ~script->state->flagsToClear;
    script->state->flagsToClear = 0;
}

/* Runs script pc in part `slot`'s thread, like a call: if the thread is running a script and has none
 * saved yet, what it is doing is kept to go on with it afterwards (battle_script_next_command). */
void battle_script_interrupt_part(struct BattleScript *script, u8 slot, u32 pc)
{
    struct BattleThread *part;
    u32 args[2];
    u32 savedPc;
    u32 savedEnd;
    u8 savedCaller;
    u16 savedFlags;

    part = &script->state->main + slot + BATTLE_THREAD_PARTS;
    savedEnd = 1;
    args[0] = savedEnd;
    args[1] = pc;
    savedFlags = part->thread.flags;
    if (savedFlags != 0)
    {
        if (part->thread.nextPc == 0)
        {
            savedPc = part->thread.pc;
            savedEnd = part->thread.end;
            savedCaller = part->thread.caller;
            part->savedReturnPc = part->thread.returnPc;
            part->savedCmdStart = part->thread.cmdStart;
            part->savedSwitchValue = part->thread.switchValue;
            part->savedWaitTimer = part->thread.waitTimer;
            part->savedLoopDepth = part->thread.loopDepth;
            CpuCopy16(part->thread.loopCounters, part->savedLoopCounters, 0x40);
        }
        else
        {
            savedPc = part->thread.nextPc;
            savedEnd = part->thread.nextEnd;
            savedCaller = part->thread.nextCaller;
            savedFlags = part->thread.nextFlags;
        }
        /* idle, so cmd_battle_start_thread restarts it */
        part->thread.flags = 0;
        cmd_battle_start_thread(script, &script->state->main, args, slot);
        part->thread.nextPc = savedPc;
        part->thread.nextEnd = savedEnd;
        part->thread.nextFlags = savedFlags;
        part->thread.nextCaller = savedCaller;
    }
    else
    {
        cmd_battle_start_thread(script, &script->state->main, args, slot);
    }
}

/* Checks what the battle's script threads wait for: the main thread, the parts' and the slots'. */
void battle_script_update_waits(struct BattleScript *script)
{
    struct BattleThread *thread;
    s16 index;
    u16 *flags;

    index = 1;
    thread = &script->state->main;
    for (; index > 0; index--, thread++)
    {
        flags = &thread->thread.flags;
        if (*flags & BATTLE_SCRIPT_WAIT_SLOT)
        {
            battle_script_check_slot(script, thread);
        }
        if (*flags & BATTLE_SCRIPT_WAIT_FLAG_4000)
        {
            battle_script_check_attack(script, thread);
        }
        if (*flags & SCRIPT_WAIT_SCROLL)
        {
            battle_script_step_scroll(script, thread);
        }
        if (*flags & SCRIPT_WAIT_TIMER)
        {
            thread_count_wait(script->ctx, &thread->thread);
        }
    }
    for (index = 0; index < 6; index++, thread++)
    {
        flags = &thread->thread.flags;
        if (*flags & BATTLE_SCRIPT_WAIT_FLAG_4000)
        {
            battle_script_check_attack(script, thread);
        }
        if (*flags & BATTLE_SCRIPT_WAIT_LEVEL)
        {
            battle_script_check_level(script, thread, index);
        }
        if (*flags & SCRIPT_WAIT_ANIM)
        {
            battle_script_count_anim(script, thread, index);
        }
        if (*flags & BATTLE_SCRIPT_WAIT_SLOT)
        {
            battle_script_check_slot(script, thread);
        }
        if (*flags & SCRIPT_WAIT_SCROLL)
        {
            battle_script_step_scroll(script, thread);
        }
        if (*flags & SCRIPT_WAIT_TIMER)
        {
            thread_count_wait(script->ctx, &thread->thread);
        }
    }
    for (index = 0; index < 16; index++, thread++)
    {
        flags = &thread->thread.flags;
        if ((*flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)) == 0)
        {
            if (*flags & SCRIPT_WAIT_MOVE)
            {
                battle_script_check_move(script, thread, index);
            }
            if (*flags & SCRIPT_WAIT_ANIM)
            {
                battle_script_count_anim(script, thread, index);
            }
            if (*flags & SCRIPT_WAIT_SCROLL)
            {
                battle_script_step_scroll(script, thread);
            }
            if (*flags & SCRIPT_WAIT_TIMER)
            {
                thread_count_wait(script->ctx, &thread->thread);
            }
        }
    }
}

/* SCRIPT_WAIT_ANIM: counts waitTimer down each time the animation of battle slot `slot` has played, and
 * at 0 goes back to the slot's own animation and ends the wait. */
void battle_script_count_anim(struct BattleScript *script, struct BattleThread *thread, u8 slot)
{
    struct Actor *entry;
    struct Sprite *obj;

    if (slot <= 7)
        entry = WORLD_SLOT_ACTOR(slot);
    else
        entry = WORK_SLOT_ACTOR(slot);
    obj = entry->sprite;
    if (obj != NULL)
    {
        if (obj->flags.bits.mode != ANIM_HOLD_LAST)
            obj->flags.bits.mode = ANIM_HOLD_LAST;
        if (obj->flags.bits.animDone)
        {
            if (--thread->thread.waitTimer == 0)
            {
                slot_restore_anim(script, slot);
                thread->thread.flags ^= SCRIPT_WAIT_ANIM;
            }
            obj->flags.bits.mode = ANIM_LOOP;
        }
    }
}

/* One frame of the world map object's straight-line scroll: the distance covered grows by the
 * speed, and the target is put that far along (dx, -dy) from the start; at the end it is put on
 * start + (dx, -dy), the scroll is reset and the task's scroll flags (0x100, BATTLE_SCRIPT_HOLD) are cleared. */
void battle_script_step_scroll(struct BattleScript *script, struct BattleThread *thread)
{
    s32 dx;
    s32 dy;
    s32 dist;
    s32 length;
    struct BattleMap *map;
    s32 x;
    s32 y;

    dx = gWorld->scrollDX;
    dy = gWorld->scrollDY;
    gWorld->scrollProgress += gWorld->scrollSpeed;
    dist = ((s16)gWorld->scrollProgress) / 0x10;
    length = SQRT(dx * dx + dy * dy);
    if (dist < length)
    {
        map = gWorld->battleMap;
        x = gWorld->scrollStartX + DIV(dx * dist, length);
        y = gWorld->scrollStartY - DIV(dy * dist, length);
        battle_map_set_camera(map, x, y);
    }
    else
    {
        battle_map_set_camera(gWorld->battleMap, gWorld->scrollStartX + dx, gWorld->scrollStartY - dy);
        gWorld->scrollProgress = 0;
        gWorld->scrollSpeed = 0;
        thread->thread.flags &= ~(SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD);
    }
}

/* Shakes the screen: each frame the camera target moves by the amplitude along x (or y), the amplitude
 * flips sign every swing, and after the last swing the target goes back to 0,0 and the shake ends. */
void battle_script_step_shake(struct BattleScript *script)
{
    struct BattleScriptState *state = script->state;
    struct BattleScriptState *cur;
    s16 dx;
    s16 dy;

    /* stop == 0 && swings == 0: no shake running */
    if ((state->shakeCtrl.byte & 0x7F) == 0)
    {
        return;
    }
    if (state->shakeCtrl.byte & 0x80) /* vertical */
    {
        dx = 0;
        dy = state->shake.amplitude;
    }
    else
    {
        dy = 0;
        dx = state->shake.amplitude;
    }
    battle_map_move_camera(gWorld->battleMap, dx, dy);
    if (--script->state->shake.timer == 0)
    {
        struct ShakeCtrl *ctrl = &script->state->shakeCtrl.bits;

        if (ctrl->swings != 0)
        {
            if (--ctrl->swings == 0)
            {
                script->state->shakeCtrl.bits.stop = 1;
            }
        }
        script->state->shake.timer = script->state->shake.period;
        script->state->shake.amplitude = -script->state->shake.amplitude;
    }
    cur = script->state;
    /* stopping, and a swing has just ended */
    if (cur->shakeCtrl.bits.stop == 1 && cur->shake.timer == cur->shake.period)
    {
        battle_map_set_camera(gWorld->battleMap, 0, 0);
        script->state->shakeCtrl.bits.stop = 0;
    }
}

/* Called before each command of a thread. Returns 0 when it is to run a command. At the end of its
 * script it unpauses the thread that started it and goes on with the queued script, or with the one
 * interrupted by battle_script_interrupt_part, if there is one; returns 1 when the thread has to wait or is done. */
u8 battle_script_next_command(struct BattleScript *script, struct BattleThread *thread)
{
    struct BattleScriptState *state;
    struct Actor *entry;
    u32 flags;
    u32 caller;
    s16 i;

    if (thread->thread.pc != thread->thread.end)
    {
        return 0;
    }
    if (thread->thread.flags & SCRIPT_RESUME_CALLER)
    {
        struct BattleThread *caller = &script->state->main + thread->thread.caller;

        caller->thread.flags &= ~SCRIPT_PAUSED;
        thread->thread.flags &= 0xFFFF ^ SCRIPT_RESUME_CALLER;
    }
    if ((thread->thread.flags & ~SCRIPT_RUNNING) == 0)
    {
        if (thread->thread.nextPc != 0)
        {
            thread->thread.pc = thread->thread.nextPc;
            thread->thread.end = thread->thread.nextEnd;
            thread->thread.flags = thread->thread.nextFlags;
            caller = thread->thread.nextCaller;
            thread->thread.caller = caller;
            thread->thread.returnPc = thread->savedReturnPc;
            thread->thread.cmdStart = thread->savedCmdStart;
            thread->thread.switchValue = thread->savedSwitchValue;
            thread->thread.waitTimer = thread->savedWaitTimer;
            thread->thread.loopDepth = thread->savedLoopDepth;
            CpuCopy16(thread->savedLoopCounters, thread->thread.loopCounters, 0x40);
            if ((u8)(script->state->curThread - 1) < 12)
            {
                if (script->state->curThread - 1 <= 7)
                    entry = WORLD_SLOT_ACTOR(script->state->curThread - 1);
                else
                    entry = WORK_SLOT_ACTOR(script->state->curThread - 1);
                flags = thread->thread.flags;
                if (entry->state == NULL || entry->mode.bits.side != SIDE_ENEMY)
                {
                    flags &= ~BATTLE_SCRIPT_WAIT_FLAG_4000;
                }
                thread->thread.flags = flags;
            }
            thread->savedCmdStart = 0;
            thread->savedReturnPc = 0;
            thread->thread.nextEnd = 0;
            thread->thread.nextPc = 0;
            thread->savedWaitTimer = 0;
            thread->savedSwitchValue = 0;
            thread->thread.nextFlags = 0;
            thread->savedLoopDepth = 0;
            thread->thread.nextCaller = 0;
            if (thread->thread.flags &
                (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM | BATTLE_SCRIPT_WAIT_FLAG_4000 |
                 BATTLE_SCRIPT_HOLD | BATTLE_SCRIPT_WAIT_SLOT))
            {
                return 1;
            }
            return 0;
        }
        thread->thread.flags = 0;
    }
    state = script->state;
    if ((u8)(state->curThread - 1) < 6)
    {
        thread = state->parts;
        for (i = 6; i > 0; i--)
        {
            if (thread->thread.flags & SCRIPT_RUNNING)
            {
                return 1;
            }
            thread++;
        }
        gWorld->turnFlags.bits.scriptBusy = 0;
    }
    return 1;
}

/* Runs one command of a node record. The opcode is the byte at node[0xA7]; the handler's
 * result is returned, and unknown opcodes return 1. */
s8 battle_script_run_command(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    switch (thread->thread.command)
    {
    case CMD_END:
        return cmd_end(script->ctx, &thread->thread);
    case CMD_RETURN:
        return cmd_return(script->ctx, &thread->thread);
    case CMD_BRANCH_OR_CALL:
        return cmd_branch_or_call(script->ctx, &thread->thread, args);
    case CMD_WAIT:
        return cmd_wait(script->ctx, &thread->thread, args);
    case CMD_START_SCRIPT:
        return cmd_start_slot_script(script, &thread->thread, (struct SlotStartCmd *)args,
                                     script->state->curThread);
    case CMD_PAUSE_SCRIPT:
        return cmd_pause_slot_script(script, &thread->thread, args);
    case CMD_WAIT_SCRIPT:
        return cmd_wait_slot_script(script, &thread->thread, args, script->state->curThread);
    case CMD_STOP_SCRIPT:
        return cmd_stop_slot_script(script, &thread->thread, args);
    case CMD_START_THREAD:
        return cmd_battle_start_thread(script, thread, args, 0xFF);
    case CMD_STOP_THREAD:
        return cmd_battle_stop_thread(script, thread, args);
    case CMD_BRANCH_IF_THREAD_RUNS:
        return cmd_battle_branch_if_thread_runs(script, thread, args);
    case CMD_SET_VAR_THREAD_RUNS:
        return cmd_battle_set_var_thread_runs(script, thread, args, script->state->vars);
    case CMD_MOVE_IN_DIRECTION:
        return cmd_own_move_in_direction(script, thread, args);
    case CMD_MOVE_TO:
        return cmd_own_move_to_slot(script, &thread->thread, (s16 *)args);
    case CMD_PLACE_AT:
        return cmd_own_place_at_slot(script, &thread->thread, (s16 *)args);
    case CMD_PLAY_ANIM:
        return cmd_own_play_anim(script, &thread->thread, (struct SlotActionWaitCmd *)args);
    case CMD_SHOW_ANIM:
        return cmd_own_show_anim(script, &thread->thread, (struct SlotRecordCmd *)args);
    case CMD_OTHER_PLAY_ANIM:
        return cmd_slot_play_anim(script, thread, (struct SlotStateCmd *)args);
    case CMD_OTHER_SHOW_ANIM:
        return cmd_slot_show_anim(script, &thread->thread, (struct SlotReloadCmd *)args);
    case CMD_OTHER_SHOW_FRAME:
        return cmd_slot_show_frame(script, &thread->thread, (s16 *)args);
    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(script->ctx, script->bgText, &thread->thread, (struct TextItemRec *)args);
    case CMD_SPEECH_BOX:
        return cmd_slot_speech_box(script, script->bgText, &thread->thread, args);
    case CMD_TEXT_BOX:
        return cmd_text_box(script->ctx, script->bgText, &thread->thread, args);
    case CMD_WAIT_TEXT:
        return cmd_wait_text(script->ctx, script->bgText, &thread->thread, args);
    case CMD_CLOSE_TEXT:
        return cmd_close_text(script->ctx, script->bgText, &thread->thread, args);
    case CMD_TEXT_PAUSE:
        return cmd_text_pause(script->ctx, script->bgText, &thread->thread, args);
    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(script->ctx, script->bgText, args);
    case CMD_MUSIC:
        return cmd_music(script->ctx, &thread->thread, args);
    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(script->ctx, &thread->thread, args);
    case CMD_SOUND:
        return cmd_sound(script->ctx, &thread->thread, args);
    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(script->ctx, &thread->thread, args);
    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(script->ctx, script->bgText, &thread->thread, args);
    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(script->ctx, &thread->thread, args);
    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(script->ctx, &thread->thread, (s16 *)args, script->state->vars);
    case CMD_HIDE_EMOTE:
        return cmd_battle_hide_emote(script, &thread->thread, args);
    case CMD_SHOW_EMOTE:
        return cmd_battle_show_emote(script, &thread->thread, args);
    case CMD_WAIT_EMOTE:
        return cmd_battle_wait_emote(script, &thread->thread, args);
    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(script->ctx, &thread->thread, args);
    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(script->ctx, &thread->thread, args);
    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(script->ctx, &thread->thread, args);
    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(script->ctx, &thread->thread, args);
    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(script->ctx, &thread->thread, args, script->state->vars);
    case CMD_FADE:
        return cmd_battle_fade_background(script, &thread->thread, (struct SubStartCmd *)args);
    case CMD_FADE_PALETTES:
        return cmd_battle_fade_palettes(script, &thread->thread, (struct SubStartCmd *)args);
    case CMD_WAIT_FADE:
        return cmd_battle_wait_fade(script, &thread->thread);
    case CMD_CONTROL_FADE:
        return cmd_battle_control_fade(script, &thread->thread, args);
    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(script->ctx, &thread->thread, args);
    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(script->ctx, &thread->thread, args);
    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(script->ctx, &thread->thread, args, script->state->vars);
    case CMD_CHANGE_GOODS:
        return cmd_battle_change_goods(script, &thread->thread, args, script->state->vars);
    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(script->ctx, &thread->thread, args, script->state->vars);
    case CMD_SET_VAR:
        return cmd_set_var(script->ctx, &thread->thread, (struct BinaryOpArgs *)args, script->state->vars,
                           &script->state->localFlags, &thread->localFlags);
    case CMD_PRESS_KEYS:
        return cmd_press_keys(script->ctx, &thread->thread, args);
    case CMD_TURN_DPAD:
        return cmd_turn_dpad(script->ctx, &thread->thread, (u8 *)args);
    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(script->ctx, &thread->thread, (struct KeyGroupRecord *)args,
                                script->state->vars);
    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(script->ctx, &thread->thread, (struct VarCmd *)args,
                                      script->state->vars);
    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(script->ctx, &thread->thread, (struct KeyMatchRecord *)args);
    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(script->ctx, &thread->thread, (struct KeyMatchRecord *)args);
    case BATTLE_CMD_BLOCK_KEYS:
        return cmd_block_battle_keys(script, &thread->thread, args);
    case CMD_BRANCH_IF:
        return cmd_branch_if(script->ctx, &thread->thread, (struct CmpMatchRecord *)args);
    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(script->ctx, &thread->thread, (struct VarCmd *)args, script->state->vars);
    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(script->ctx, &thread->thread, args);
    case CMD_LOOP_START:
        return cmd_loop_start(script->ctx, &thread->thread, args);
    case CMD_SWITCH:
        return cmd_switch(script->ctx, &thread->thread, args);
    case CMD_LOOP_LEAVE:
        return cmd_loop_leave(script->ctx, &thread->thread);
    case CMD_LOOP_NEXT:
        return cmd_loop_next(script->ctx, &thread->thread, (struct CounterRec *)args);
    case CMD_CASE:
        return cmd_case(script->ctx, &thread->thread, (struct CmpRecord *)args);
    case CMD_SYSTEM:
        return cmd_system(script->ctx, &thread->thread, args);
    case CMD_RUMBLE:
        return cmd_rumble(script->ctx, &thread->thread, args);
    case CMD_SET_VAR_LANGUAGE:
        return cmd_set_var_language(script->ctx, &thread->thread, (struct VarCmd *)args, script->state->vars);
    case BATTLE_CMD_RETURN:
        return cmd_battle_return(script, &thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_HIT:
        return cmd_branch_if_hit(script, &thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_THREAD_BUSY:
        return cmd_branch_if_thread_busy(script, thread, args);
    case BATTLE_CMD_WAIT_BATTLE:
        return cmd_wait_battle(script, thread, args);
    case BATTLE_CMD_OWN_SET_FLAG:
        return cmd_own_set_flag(script, &thread->thread, args);
    case BATTLE_CMD_OWN_SET_VALUE:
        return cmd_own_set_value(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_SET_FLAG:
        return cmd_slot_set_flag(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_SET_VALUE:
        return cmd_slot_set_value(script, &thread->thread, args);
    case BATTLE_CMD_OWN_MOVE:
        return cmd_own_move(script, &thread->thread, (struct SlotMoveCmd *)args);
    case BATTLE_CMD_OWN_SET_POSITION:
        return cmd_own_set_position(script, &thread->thread, (struct SlotPosCmd *)args);
    case BATTLE_CMD_OWN_SLIDE_TO_STOP:
        return cmd_own_slide_to_stop(script, &thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_OWN_STILL:
        return cmd_branch_if_own_still(script, &thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_SLOT_STILL:
        return cmd_branch_if_slot_still(script, thread, args);
    case BATTLE_CMD_OWN_PLACE_NEAR_SLOT:
        return cmd_own_place_near_slot(script, &thread->thread, args);
    case BATTLE_CMD_OWN_PLAY_SPRITE_ANIM:
        return cmd_own_play_sprite_anim(script, &thread->thread, (struct SlotStateCmd *)args);
    case BATTLE_CMD_OWN_SHOW_SPRITE_ANIM:
        return cmd_own_show_sprite_anim(script, &thread->thread, (struct SlotActionCmd *)args);
    case BATTLE_CMD_SLOT_PLAY_SPRITE_ANIM:
        return cmd_slot_play_sprite_anim(script, thread, (struct SlotAnimStateCmd *)args);
    case BATTLE_CMD_SLOT_SHOW_SPRITE_ANIM:
        return cmd_slot_show_sprite_anim(script, &thread->thread, (struct SlotAnimReloadCmd *)args);
    case BATTLE_CMD_OWN_HOLD_SPRITE:
        return cmd_own_hold_sprite(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_HOLD_SPRITE:
        return cmd_slot_hold_sprite(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_LOAD_PALETTE:
        return cmd_slot_load_palette(script, thread, args);
    case BATTLE_CMD_PAUSE_BATTLE:
        return cmd_pause_battle(script, &thread->thread, args);
    case BATTLE_CMD_EVENT:
        return cmd_battle_event(script, &thread->thread, args);
    case BATTLE_CMD_SET_VAR_SLOT_VALUE:
        return cmd_set_var_slot_value(script, thread, (s16 *)args, script->state->vars);
    case BATTLE_CMD_SET_VAR_DISTANCE:
        return cmd_set_var_distance(script, thread, (struct DistanceVarCmd *)args, script->state->vars);
    case BATTLE_CMD_SET_VAR_BATTLE_VALUE:
        return cmd_set_var_battle_value(script, thread, (struct SourceVarCmd *)args, script->state->vars);
    case BATTLE_CMD_SET_VAR_SLOT_BY_HP:
        return cmd_set_var_slot_by_hp(script, thread, (s16 *)args, script->state->vars);
    case BATTLE_CMD_SET_VAR_SLOT_PLACE:
        return cmd_set_var_slot_place(script, thread, args, script->state->vars);
    case BATTLE_CMD_SLOT_SET_STAT:
        return cmd_slot_set_stat(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_EFFECT_OR_JOIN:
        return cmd_slot_effect_or_join(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_SCALE_STAT:
        return cmd_slot_scale_stat(script, &thread->thread, args);
    case BATTLE_CMD_END_BATTLE:
        return cmd_end_battle(script, &thread->thread, args);
    case BATTLE_CMD_DISPLAY:
        return cmd_battle_display(script, &thread->thread, args);
    case BATTLE_CMD_SWAP_SLOTS:
        return cmd_swap_slots(script, &thread->thread, args);
    case BATTLE_CMD_ALLOW_BATTLE_KEYS:
        return cmd_allow_battle_keys(script, &thread->thread, args);
    case BATTLE_CMD_OWN_ATTACK:
        return cmd_own_attack(script, thread, args);
    case BATTLE_CMD_SLOT_ATTACK:
        return cmd_slot_attack(script, &thread->thread, args);
    case BATTLE_CMD_OWN_WAIT_ATTACK:
        return cmd_own_wait_attack(script, thread, args);
    case BATTLE_CMD_SLOT_GO_HOME:
        return cmd_slot_go_home(script, &thread->thread, args);
    case BATTLE_CMD_OWN_SET_HIT_STATUS:
        return cmd_own_set_hit_status(script, thread, args);
    case BATTLE_CMD_SLOT_SET_HIT_STATUS:
        return cmd_slot_set_hit_status(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_REMOVE:
        return cmd_slot_remove(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_CHANGE_HP:
        return cmd_slot_change_hp(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_SET_TARGETABLE:
        return cmd_slot_set_targetable(script, &thread->thread, args);
    case BATTLE_CMD_PAUSE_ACTIVE:
        return cmd_pause_active(script, &thread->thread, args);
    case BATTLE_CMD_INIT_EXTRA_SLOT:
        return cmd_init_extra_slot(script, &thread->thread, args);
    case BATTLE_CMD_FREE_EXTRA_SLOT:
        return cmd_free_extra_slot(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_SET_HOME:
        return cmd_slot_set_home(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_COPY_HOME:
        return cmd_slot_copy_home(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_MOVE_TILES:
        return cmd_slot_move_tiles(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_SET_HIT_FLAGS:
        return cmd_slot_set_hit_flags(script, thread, args);
    case BATTLE_CMD_SET_BROS_LEVEL:
        return cmd_set_bros_level(script, &thread->thread, args);
    case BATTLE_CMD_COUNT_BEATEN_OR_WAIT:
        return cmd_count_beaten_or_wait(script, thread, args);
    case BATTLE_CMD_SET_NEXT_BATTLE:
        return cmd_set_next_battle(script, &thread->thread, args);
    case BATTLE_CMD_SET_LAST_TARGET:
        return cmd_set_last_target(script, &thread->thread, args);
    case BATTLE_CMD_PLACE_PART:
        return cmd_place_part(script, &thread->thread, args);
    case BATTLE_CMD_LOAD_OR_SWAP_PARTS:
        return cmd_load_or_swap_parts(script, &thread->thread, args);
    case BATTLE_CMD_WAIT_UNPACKING:
        return cmd_wait_unpacking(script, &thread->thread);
    case BATTLE_CMD_NOOP:
        return cmd_noop(script, &thread->thread, args);
    case BATTLE_CMD_SLOT_REPLACE_BEATEN:
        return cmd_slot_replace_beaten(script, &thread->thread, args);
    case BATTLE_CMD_SPAWN_EFFECT:
        effect_spawn_at(args[0], args[1], args[2], args[3], NULL);
        return 1;
    case BATTLE_CMD_SLOT_SPAWN_EFFECT:
        return cmd_slot_spawn_effect(script, &thread->thread, args);
    case BATTLE_CMD_OWN_PASS_DAMAGE:
        return cmd_own_pass_damage(script, thread, args);
    case BATTLE_CMD_SET_MENU_AFTER:
        gWorld->params->menu = args[0];
        return 1;
    case BATTLE_CMD_START_SHAKE:
        return cmd_battle_start_shake(script, &thread->thread, args);
    case BATTLE_CMD_STOP_SHAKE:
        return cmd_battle_stop_shake(script, &thread->thread);
    case BATTLE_CMD_WAIT_SHAKE:
        return cmd_battle_wait_shake(script, &thread->thread);
    case BATTLE_CMD_SCROLL_IN_DIRECTION:
        return cmd_battle_scroll_in_direction(script, &thread->thread, args);
    case BATTLE_CMD_SCROLL:
        return cmd_battle_scroll(script, &thread->thread, args);
    case BATTLE_CMD_OPEN_MENU_OR_FADE:
        return cmd_open_menu_or_fade(script, &thread->thread, args);
    case BATTLE_CMD_TURN:
        return cmd_battle_turn(script, &thread->thread, args);
    }
    return 1;
}

/* Script arguments for a fixed-point value: either a whole number, or ARG_FRACTION | n for n/16. */
#define ARG_FRACTION 0x40
#define ARG_FRACTION_MASK 0xF

/* Arguments of cmd_start_slot_script. */
struct SlotStartCmd
{
    u32 mode; /* bit 0: this script waits for the slot's; bit 1: the slot's script is at pc, else it is what comes up
               * to pc and this script goes on there; bit 2: it is queued if the slot's thread runs one */
    s32 slot;
    u32 pc;
};

/* Script command: starts a script in a slot's thread. */
u32 cmd_start_slot_script(struct BattleScript *script, struct ScriptThread *thread, struct SlotStartCmd *cmd,
                          u8 caller)
{
    u16 flags;
    struct BattleThread *slot;

    slot = &script->state->main + cmd->slot + BATTLE_THREAD_SLOTS;
    flags = SCRIPT_RUNNING;
    script->state->slots[cmd->slot].slot = cmd->slot;
    if ((cmd->mode & 1) != 0)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }
    switch (cmd->mode)
    {
    case 0:
    case 1:
        thread_start_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        thread->pc = cmd->pc;
        break;
    case 2:
    case 3:
        thread_start_script(script->ctx, &slot->thread, cmd->pc, 0, flags, caller);
        break;
    case 4:
    case 5:
        if (SCRIPT_THREAD_IDLE(&slot->thread))
            thread_start_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        else
            thread_queue_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        thread->pc = cmd->pc;
        break;
    case 6:
    case 7:
        if (SCRIPT_THREAD_IDLE(&slot->thread))
            thread_start_script(script->ctx, &slot->thread, cmd->pc, 0, flags, caller);
        else
            thread_queue_script(script->ctx, &slot->thread, cmd->pc, 0, flags, caller);
        break;
    }
    return !(thread->flags & SCRIPT_PAUSED);
}

/* Script command 0x4E: reads a condition; for 0, whether the script's battler was hit (its number
 * is shown, or it takes no damage and shows none) and its sprite isn't in animation 0. If that equals the next
 * argument, the script jumps to the one after it. Returns 1. */
u32 cmd_branch_if_hit(struct BattleScript *owner, struct ScriptThread *thread, u32 *args)
{
    u8 slotIdx;
    struct ActorPart *part;
    struct Actor *actor;
    u32 cond;
    u32 active;
    u32 cmp;
    if (owner->state->curThread <= 6)
        slotIdx = owner->state->curThread - 1;
    else
        slotIdx = owner->state->curThread - 7;
    cond = *args++;
    if (cond == 0)
    {
        part = gWorld->slots[slotIdx];
        actor = &part->body;
        active = 0;
        if ((part->body.popupY.start != 0 ||
             (part->body.touchFlags.bits.noDamage & part->body.showFlags.bits.noPopup) != 0) &&
            actor->sprite->anim != 0)
            active = 1;
        cmp = active;
    }
    if (cmp == *args)
        thread->pc = args[1];
    return 1;
}

/* Script command on the running script's own slot: args[0] >> 1 picks what to set, bit 0 is the
 * on/off value. 0: show the sprite again (re-run its current action, keeping status bit 4) or
 * take it off the active list; 1: clear (on) or set (off) the entry's flag bit at +0x79;
 * 2: the slot's flag bit 7 at +0x110. */
u32 cmd_own_set_flag(struct BattleScript *owner, void *unused, s32 *args)
{
    u8 idx;
    s32 arg;

    idx = owner->state->curThread <= 6 ? owner->state->curThread - 1 : owner->state->curThread - 7;
    arg = args[0];
    switch (arg >> 1)
    {
    case 0:
        if ((arg & 1) != 0)
        {
            struct Actor *entry;
            u32 keepBit4;

            if (idx <= 7)
                entry = WORLD_SLOT_ACTOR(idx);
            else
                entry = WORK_SLOT_ACTOR(idx);
            keepBit4 = entry->sprite->flags.bits.hold;
            sprite_set_action(entry, entry->sprite->anim, 0, 0);
            entry->sprite->flags.bits.hold = keepBit4;
        }
        else
        {
            struct Actor *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ACTOR(idx);
            else
                entry = WORK_SLOT_ACTOR(idx);
            sprite_hide(entry->sprite);
        }
        break;
    case 1:
    {
        struct Actor *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ACTOR(idx);
        else
            entry = WORK_SLOT_ACTOR(idx);
        entry->flags.bits.noShadow = (args[0] & 1) ^ 1;
    }
    break;
    case 2:
        gWorld->slots[idx]->attackFlags.bits.hadTurn = arg & 1;
        break;
    }
    return 1;
}

/*
 * Script command that sets one value of the slot the owner runs on. The first argument picks what:
 * 0 sets the entry's baseSpeed (8.8), 1 its sprite's animSpeed (a fraction in sixteenths, or a whole
 * number shifted left 4), 2 the sprite's three priorities, 3 the slot's bias, 4 the entry's
 * drawGroup (-1, 0 or 1). Slots 0-7 live in gWorld, the rest in the work buffer. Returns 1
 * so the script carries on.
 */
u32 cmd_own_set_value(struct BattleScript *owner, void *unused, u32 *args)
{
    u8 idx;
    s32 op;
    u32 value;

    idx = owner->state->curThread <= 6 ? owner->state->curThread - 1 : owner->state->curThread - 7;
    op = *args++;
    switch (op)
    {
    case 1:
    {
        struct Actor *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ACTOR(idx);
        else
            entry = WORK_SLOT_ACTOR(idx);
        if (entry->sprite != NULL)
        {
            value = *args;
            if (value & ARG_FRACTION)
                value &= ARG_FRACTION_MASK;
            else
                value <<= 4;
            entry->sprite->animSpeed = value;
        }
        break;
    }
    case 0:
        if ((*args & ARG_FRACTION) != 0)
        {
            struct Actor *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ACTOR(idx);
            else
                entry = WORK_SLOT_ACTOR(idx);
            entry->baseSpeed = (*args & ARG_FRACTION_MASK) << 4;
        }
        else
        {
            struct Actor *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ACTOR(idx);
            else
                entry = WORK_SLOT_ACTOR(idx);
            entry->baseSpeed = *args << 8;
        }
        break;
    case 2:
    {
        struct Sprite *obj;
        struct Actor *entry;

        if (idx <= 0xF)
        {
            if (idx <= 7)
                entry = WORLD_SLOT_ACTOR(idx);
            else
                entry = WORK_SLOT_ACTOR(idx);
            obj = entry->sprite;
        }
        else if (idx == 0x10)
        {
            obj = gWorld->cursor->sprite;
        }
        else if (idx <= 0x12)
        {
            obj = gWorld->dodgeSigns[idx - 0x11]->obj;
        }
        else if (idx == 0x13)
        {
            obj = gWorld->nameSign;
        }
        else
        {
            obj = NULL;
        }
        if (obj != NULL)
        {
            value = *args & 3;
            obj->priority.bits.prio2 = value;
            obj->priority.bits.prio1 = value;
            obj->priority.bits.prio0 = value;
        }
        break;
    }
    case 3:
        slot_set_ofs_z(owner, idx, (s8)*args);
        break;
    case 4:
    {
        struct Actor *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ACTOR(idx);
        else
            entry = WORK_SLOT_ACTOR(idx);
        entry->drawGroup = (s32)*args > 1 ? 1 : (*args == 1 ? 0 : -1);
        break;
    }
    }
    return 1;
}

/* Script command like cmd_own_set_flag, on the slot args[1] names instead of the script's own:
 * args[0] >> 1 picks what to set, bit 0 is the on/off value. 0: show the sprite again (re-run its
 * current action, keeping status bit 4) or take it off the active list; 1: clear (on) or set (off)
 * the entry's flag bit at +0x79; 2: the slot's flag bit 7 at +0x110. */
u32 cmd_slot_set_flag(void *unused0, void *unused1, s32 *args)
{
    s32 arg;
    s32 what;

    arg = args[0];
    what = arg >> 1;
    switch (what)
    {
    case 0:
        if ((arg & 1) != 0)
        {
            struct Actor *entry;
            u32 keepBit4;

            if (args[1] <= 7)
                entry = WORLD_SLOT_ACTOR(args[1]);
            else
                entry = WORK_SLOT_ACTOR(args[1]);
            keepBit4 = entry->sprite->flags.bits.hold;
            sprite_set_action(entry, entry->sprite->anim, 0, 0);
            entry->sprite->flags.bits.hold = keepBit4;
        }
        else
        {
            struct Actor *entry;

            if (args[1] <= 7)
                entry = WORLD_SLOT_ACTOR(args[1]);
            else
                entry = WORK_SLOT_ACTOR(args[1]);
            sprite_hide(entry->sprite);
        }
        break;
    case 1:
    {
        struct Actor *entry;

        if (args[1] <= 7)
            entry = WORLD_SLOT_ACTOR(args[1]);
        else
            entry = WORK_SLOT_ACTOR(args[1]);
        entry->flags.bits.noShadow = (args[0] & 1) ^ 1;
    }
    break;
    case 2:
        gWorld->slots[args[1]]->attackFlags.bits.hadTurn = arg & 1;
        break;
    }
    return 1;
}
