/* Scene task: its setup, per-frame update, object ticking and move-node commands. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/sprite.h"
#include "struct/battle_params.h"
#include "struct/world.h"
#include "struct/slot.h"
#include "struct/script.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "script/scene_task.h"
#include "script/slot_cmds.h"
#include "system/agb_main.h"
#include "text/text_box.h"
#include "gfx/sprite_objects.h"
#include "text/text_window.h"
#include "world_shake.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/cmd.h"
#include "script/part_cmds.h"
#include "script/slot_values.h"
#include "struct/task.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"
#include "struct/task_node.h"

extern const u8 gObjTaskHandler[];
extern const u8 gOwnerStateTag[];

/* Sets up a battle script task (the counterpart of free_task_state): puts it into the task list with a
 * cleared state and makes the scripts read their commands with the battle's tables. */
struct BattleScript *owner_init_state(struct BattleScript *script, u8 prio, u8 *data)
{
    struct BattleScriptState *state;
    u32 size;
    struct TextHolder **text;
    s16 i;

    task_insert(&script->task, prio, data);
    script->task.vtable = gObjTaskHandler;
    size = sizeof *state;
    state = heap_alloc_raw(1, size, gOwnerStateTag);
    script->state = state;
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, state, size);
    set_script_commands(gSaveData, SCRIPT_COMMANDS_BATTLE);
    i = 2;
    text = script->texts;
    for (; i > 0; i--)
    {
        *text = NULL;
        text++;
    }
    script->bgText = NULL;
    script->slotTable = NULL;
    return script;
}

/* Tears down a battle script task: frees its texts, slot table and state, goes back to the field
 * scripts' command tables and removes the task (task_remove with `kind`). */
void free_task_state(struct BattleScript *script, u32 kind)
{
    struct SlotTable *table;
    struct TextHolder **text;
    s16 i;

    script->task.vtable = gObjTaskHandler;
    i = 2;
    text = script->texts;
    for (; i > 0; i--)
    {
        if (*text != NULL)
        {
            release_obj_parts(*text, 3);
        }
        *text = NULL;
        text++;
    }
    table = script->slotTable;
    if (table != NULL)
    {
        heap_free(table->entries);
        heap_free_b(table);
        script->slotTable = NULL;
    }
    if (script->state != NULL)
    {
        heap_free(script->state);
        script->state = NULL;
    }
    script->bgText = NULL;
    set_script_commands(gSaveData, SCRIPT_COMMANDS_FIELD);
    task_remove(&script->task, kind);
}

/* Inline copies of slot_countdown and update_slot_bounds (text/text_window.c). */
static inline u8 slot_countdown_inline(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = &table->entries[idx];
    u8 left;

    if (entry->inUse == 0)
        return 0;
    if (entry->lifetime != 0)
    {
        left = --entry->lifetime;
        if (left == 0)
        {
            struct SlotEntry *slot = &table->entries[idx];

            obj_detach_active(slot->obj);
            slot->inUse = left;
            return 0;
        }
    }
    return 1;
}

static inline void update_slot_bounds_inline(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = &table->entries[idx];
    struct Sprite *obj = entry->obj;
    u32 y;

    obj->x = entry->baseX + entry->offsetX;
    y = entry->offsetY;
    entry = (struct SlotEntry *)(u32)entry->baseY;
    y += (u32)entry;
    obj->y = y;
    obj->depth = 0x7FFF - y;
}

/* One frame of the battle's scripts: the waits of all threads, then the main thread, the parts' and the
 * slots' threads that wait for nothing, the screen shake, the text, and the sprites shown over it. */
void task_update(struct BattleScript *script)
{
    struct BattleThread *thread;
    u8 *curThread;
    struct BattleThread *end;
    struct SlotEntry *entry;
    struct Actor *followed;
    s16 i;
    s32 x;
    s32 y;

    thread = &script->state->main;
    curThread = &script->state->curThread;
    task_tick_objects(script);
    *curThread = 0;
    if ((thread->thread.flags &
         (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | BATTLE_SCRIPT_HOLD | BATTLE_SCRIPT_WAIT_SLOT)) == 0)
        cmd_node_stream(script, thread);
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
            cmd_node_stream(script, thread);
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
            cmd_node_stream(script, thread);
        }
        thread++;
        *curThread = *curThread + 1;
    }
    world_target_motion(script);
    if (script->bgText->obj->visibleSlots != 0)
        script->bgText->obj->visibleSlots = text_layer_step(script->bgText);
    i = 0;
    entry = script->slotTable->entries;
    do
    {
        if (slot_countdown_inline(script->slotTable, i) != 0)
        {
            if (entry->follow != 0)
            {
                slot_pos_offset(script, entry->objIndex, &x, &y, NULL);
                if (entry->objIndex <= 7)
                    followed = WORLD_SLOT_ACTOR(entry->objIndex);
                else
                    followed = WORK_SLOT_ACTOR(entry->objIndex);
                y -= ((s8 *)followed)[0xC5];
                entry->offsetX = x;
                entry->offsetY = y;
            }
            update_slot_bounds_inline(script->slotTable, i);
        }
        i++;
        entry++;
    } while (i < SLOT_TABLE_COUNT);
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] &= ~script->state->flagsToClear;
    script->state->flagsToClear = 0;
}

/* Runs script pc in part `slot`'s thread, like a call: if the thread is running a script and has none
 * saved yet, what it is doing is kept to go on with it afterwards (node_step). */
void task_slot_write(struct BattleScript *script, u8 slot, u32 pc)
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
            cpu_set(part->thread.loopCounters, part->savedLoopCounters, 0x20);
        }
        else
        {
            savedPc = part->thread.nextPc;
            savedEnd = part->thread.nextEnd;
            savedCaller = part->thread.nextCaller;
            savedFlags = part->thread.nextFlags;
        }
        /* idle, so cmd_reset_obj_part restarts it */
        part->thread.flags = 0;
        cmd_reset_obj_part(script, &script->state->main, args, slot);
        part->thread.nextPc = savedPc;
        part->thread.nextEnd = savedEnd;
        part->thread.nextFlags = savedFlags;
        part->thread.nextCaller = savedCaller;
    }
    else
    {
        cmd_reset_obj_part(script, &script->state->main, args, slot);
    }
}

/* Checks what the battle's script threads wait for: the main thread, the parts' and the slots'. */
void task_tick_objects(struct BattleScript *script)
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
            slot_clear_flag800_if_idle(script, thread);
        }
        if (*flags & BATTLE_SCRIPT_WAIT_FLAG_4000)
        {
            clear_node_bit9(script, thread);
        }
        if (*flags & SCRIPT_WAIT_SCROLL)
        {
            world_scroll_step(script, thread);
        }
        if (*flags & SCRIPT_WAIT_TIMER)
        {
            tick_obj_timer(script->ctx, &thread->thread);
        }
    }
    for (index = 0; index < 6; index++, thread++)
    {
        flags = &thread->thread.flags;
        if (*flags & BATTLE_SCRIPT_WAIT_FLAG_4000)
        {
            clear_node_bit9(script, thread);
        }
        if (*flags & BATTLE_SCRIPT_WAIT_LEVEL)
        {
            cmd_part_scan(script, thread, index);
        }
        if (*flags & SCRIPT_WAIT_ANIM)
        {
            cmd_update_kind(script, thread, index);
        }
        if (*flags & BATTLE_SCRIPT_WAIT_SLOT)
        {
            slot_clear_flag800_if_idle(script, thread);
        }
        if (*flags & SCRIPT_WAIT_SCROLL)
        {
            world_scroll_step(script, thread);
        }
        if (*flags & SCRIPT_WAIT_TIMER)
        {
            tick_obj_timer(script->ctx, &thread->thread);
        }
    }
    for (index = 0; index < 16; index++, thread++)
    {
        flags = &thread->thread.flags;
        if ((*flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)) == 0)
        {
            if (*flags & SCRIPT_WAIT_MOVE)
            {
                cmd_slot_clear_flag2(script, thread, index);
            }
            if (*flags & SCRIPT_WAIT_ANIM)
            {
                cmd_update_kind(script, thread, index);
            }
            if (*flags & SCRIPT_WAIT_SCROLL)
            {
                world_scroll_step(script, thread);
            }
            if (*flags & SCRIPT_WAIT_TIMER)
            {
                tick_obj_timer(script->ctx, &thread->thread);
            }
        }
    }
}

/* SCRIPT_WAIT_ANIM: counts waitTimer down each time the animation of battle slot `slot` has played, and
 * at 0 goes back to the slot's own animation and ends the wait. */
void cmd_update_kind(struct BattleScript *script, struct BattleThread *thread, u8 slot)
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
        if (obj->flags.bits.mode != 1)
            obj->flags.bits.mode = 1;
        if (obj->flags.bits.animDone)
        {
            if (--thread->thread.waitTimer == 0)
            {
                slot_apply_anim(script, slot);
                thread->thread.flags ^= SCRIPT_WAIT_ANIM;
            }
            obj->flags.bits.mode = 0;
        }
    }
}

#define WORLD_SCROLL_SPEED 0x35C     /* u16, 12.4 fixed point: distance per frame */
#define WORLD_SCROLL_PROGRESS 0x35E  /* u16, 12.4 fixed point: distance so far */

/* One frame of the world map object's straight-line scroll: the distance covered grows by the
 * speed, and the target is put that far along (dx, -dy) from the start; at the end it is put on
 * start + (dx, -dy), the scroll is reset and the task's scroll flags (0x100, BATTLE_SCRIPT_HOLD) are cleared. */
void world_scroll_step(struct BattleScript *script, struct BattleThread *thread)
{
    u32 zero;
    u8 *progress;
    u8 *world;
    s32 dx;
    s32 dy;
    s32 covered;
    s32 dist;
    s32 length;
    u32 mapObj;
    s32 x;
    s32 y;
    u16 sum;

    dx = gWorld->scrollDX;
    dy = gWorld->scrollDY;
    progress = ((u8 *)gWorld) + WORLD_SCROLL_PROGRESS;
    sum = *(u16 *)progress + gWorld->scrollSpeed;
    zero = 0;
    *(u16 *)progress = sum;
    covered = *(s16 *)progress;
    if (covered < 0)
    {
        covered += 0xF;
    }
    dist = covered >> 4;
    length = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    if (dist < length)
    {
        mapObj = *(u32 *)&gWorld->focus24C;
        x = gWorld->scrollStartX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * dist, length);
        y = gWorld->scrollStartY - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * dist, length);
        set_obj_target((struct MapObj *)mapObj, x, y);
    }
    else
    {
        set_obj_target(gWorld->focus24C, gWorld->scrollStartX + dx, gWorld->scrollStartY - dy);
        world = (u8 *)gWorld;
        *(u16 *)(world + WORLD_SCROLL_PROGRESS) = zero;
        *(u16 *)(world + WORLD_SCROLL_SPEED) = zero;
        thread->thread.flags &= ~(SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD);
    }
}

/* Shakes the screen: each frame the camera target moves by the amplitude along x (or y), the amplitude
 * flips sign every swing, and after the last swing the target goes back to 0,0 and the shake ends. */
void world_target_motion(struct BattleScript *script)
{
    struct BattleScriptState *state = script->state;
    struct BattleScriptState *cur;
    s16 dx;
    s16 dy;
    u32 period;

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
    add_obj_target_offset(gWorld->focus24C, dx, dy);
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
        period = script->state->shake.period;
        script->state->shake.timer = period;
        script->state->shake.amplitude = -script->state->shake.amplitude;
    }
    cur = script->state;
    /* stopping, and a swing has just ended */
    if (cur->shakeCtrl.bits.stop == 1 && cur->shake.timer == cur->shake.period)
    {
        set_obj_target(gWorld->focus24C, 0, 0);
        script->state->shakeCtrl.bits.stop = 0;
    }
}

/* Called before each command of a thread. Returns 0 when it is to run a command. At the end of its
 * script it unpauses the thread that started it and goes on with the queued script, or with the one
 * interrupted by task_slot_write, if there is one; returns 1 when the thread has to wait or is done. */
u32 node_step(struct BattleScript *script, struct BattleThread *thread)
{
    struct BattleScriptState *state;
    struct Actor *entry;
    u32 flags;
    u32 caller;
    u32 savedLoopDepth;
    s16 i;

    if (thread->thread.pc != thread->thread.end)
    {
    done:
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
            savedLoopDepth = thread->savedLoopDepth;
            thread->thread.loopDepth = savedLoopDepth;
            cpu_set(thread->savedLoopCounters, thread->thread.loopCounters, 0x20);
            if ((u8)(script->state->curThread - 1) < 12)
            {
                if (script->state->curThread - 1 <= 7)
                    entry = WORLD_SLOT_ACTOR(script->state->curThread - 1);
                else
                    entry = WORK_SLOT_ACTOR(script->state->curThread - 1);
                flags = thread->thread.flags;
                if (*(u32 *)((u8 *)entry + 0x4C) == 0 || (((u8 *)entry)[0x76] & 6) != 4)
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
                goto busy;
            }
            goto done;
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
                goto busy;
            }
            thread++;
        }
        gWorld->flags2BF.bits.bit2 = 0;
    }
busy:
    return 1;
}

/* Runs one command of a node record. The opcode is the byte at node[0xA7]; the handler's
 * result is returned, and unknown opcodes return 1. */
s8 run_node_command(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    switch (thread->thread.command)
    {
    case 0x00:
        return reset_cursor(script->ctx, &thread->thread);
    case 0x01:
        return restore_obj_word0(script->ctx, &thread->thread);
    case 0x02:
        return set_obj_word0_saved(script->ctx, &thread->thread, args);
    case 0x03:
        return set_obj_word9c_flag(script->ctx, &thread->thread, args);
    case 0x04:
        return cmd_reset_slot_node(script, &thread->thread, (struct Cmd *)args, script->state->curThread);
    case 0x05:
        return cmd_part_flag4(script, &thread->thread, args);
    case 0x06:
        return cmd_find_part_copy(script, &thread->thread, args, script->state->curThread);
    case 0x07:
        return cmd_part_shift(script, &thread->thread, args);
    case 0x09:
        return cmd_reset_obj_part(script, thread, args, 0xFF);
    case 0x0A:
        return cmd_owner_part_reset(script, thread, args);
    case 0x0B:
        return cmd_owner_part_copy(script, thread, args);
    case 0x0C:
        return cmd_owner_set_var(script, thread, args, script->state->vars);
    case 0x0D:
        return cmd_slot_set_stream(script, thread, args);
    case 0x0E:
        return cmd_slot_restart(script, &thread->thread, (struct Cmd *)args);
    case 0x0F:
        return cmd_slot_resync_pos(script, &thread->thread, (s16 *)args);
    case 0x10:
        return cmd_slot_apply_state(script, &thread->thread, (struct SlotActionWaitCmd *)args);
    case 0x11:
        return cmd_slot_reset_record(script, &thread->thread, (struct SlotRecordCmd *)args);
    case 0x12:
        return cmd_slot_set_cmd_state(script, thread, (struct SlotStateCmd *)args);
    case 0x13:
        return cmd_slot_reload_flagged(script, &thread->thread, (struct SlotReloadCmd *)args);
    case 0x14:
        return cmd_slot_refresh(script, &thread->thread, (s16 *)args);
    case 0x15:
        return draw_text_item_raw(script->ctx, script->bgText, &thread->thread, (struct TextItemRec *)args);
    case 0x17:
        return draw_list_item(script, script->bgText, &thread->thread, args);
    case 0x16:
        return draw_text_item(script->ctx, script->bgText, &thread->thread, args);
    case 0x18:
        return branch_if_state_bit(script->ctx, script->bgText, &thread->thread, args);
    case 0x19:
        return map_rects_cmd(script->ctx, script->bgText, &thread->thread, args);
    case 0x1A:
        return bump_or_branch_record(script->ctx, script->bgText, &thread->thread, args);
    case 0x1F:
        return set_text_window_32(script->ctx, script->bgText, args);
    case 0x23:
        return slot_target_cmd(script->ctx, &thread->thread, args);
    case 0x24:
        return set_slot_param(script->ctx, &thread->thread, args);
    case 0x25:
        return slot_value_cmd(script->ctx, &thread->thread, args);
    case 0x26:
        return set_ramp0_if_zero(script->ctx, &thread->thread, args);
    case 0x1C:
        return copy_if_slot_bit(script->ctx, script->bgText, &thread->thread, args);
    case 0x1D:
        return store_if_text_byte(script->ctx, &thread->thread, args);
    case 0x1E:
        return set_var_from_text_byte(script->ctx, &thread->thread, (s16 *)args, script->state->vars);
    case 0x20:
        return ring_release_key(script, &thread->thread, args);
    case 0x21:
        return cmd_spawn_item(script, &thread->thread, args);
    case 0x22:
        return ring_find_entry(script, &thread->thread, args);
    case 0x27:
        return cur_obj_bbf8(script->ctx, &thread->thread, args);
    case 0x28:
        return set_cur_obj_29(script->ctx, &thread->thread, args);
    case 0x29:
        return set_cur_obj_26_27(script->ctx, &thread->thread, args);
    case 0x2A:
        return apply_obj_mode(script->ctx, &thread->thread, args);
    case 0x2B:
        return store_obj_byte_to_var(script->ctx, &thread->thread, args, script->state->vars);
    case 0x2C:
        return cmd_sub_start(script, &thread->thread, (struct SubStartCmd *)args);
    case 0x2D:
        return cmd_sub_start_ext(script, &thread->thread, (struct SubStartCmd *)args);
    case 0x2F:
        return world_state_copy(script, &thread->thread);
    case 0x30:
        return cmd_mode_switch(script, &thread->thread, args);
    case 0x31:
        return update_obj_counters(script->ctx, &thread->thread, args);
    case 0x32:
        return set_obj_flag(script->ctx, &thread->thread, args);
    case 0x33:
        return cmd_store_obj_field(script->ctx, &thread->thread, args, script->state->vars);
    case 0x34:
        return cmd_reward_or_update(script, &thread->thread, args, script->state->vars);
    case 0x35:
        return cmd_read_store(script->ctx, &thread->thread, args, script->state->vars);
    case 0x36:
        return binary_op_and_set_var(script->ctx, &thread->thread, (struct BinaryOpArgs *)args,
                                     script->state->vars, &script->state->localFlags, &thread->localFlags);
    case 0x37:
        return set_shadow_bits(script->ctx, &thread->thread, args);
    case 0x38:
        return set_key_mode_bits(script->ctx, &thread->thread, (u8 *)args);
    case 0x39:
        return set_var_from_key_group(script->ctx, &thread->thread, (struct KeyGroupRecord *)args,
                                      script->state->vars);
    case 0x3A:
        return set_var_from_keys(script->ctx, &thread->thread, (struct VarCmd *)args, script->state->vars);
    case 0x3B:
        return copy_on_key_match_b(script->ctx, &thread->thread, (struct KeyMatchRecord *)args);
    case 0x3C:
        return copy_on_key_match_a(script->ctx, &thread->thread, (struct KeyMatchRecord *)args);
    case 0x3D:
        return cmd_world_flag_2b4(script, &thread->thread, args);
    case 0x3F:
        return copy_if_cmp_match(script->ctx, &thread->thread, (struct CmpMatchRecord *)args);
    case 0x41:
        return random_obj_placement(script->ctx, &thread->thread, (struct VarCmd *)args, script->state->vars);
    case 0x42:
        return pick_random_entry(script->ctx, &thread->thread, args);
    case 0x43:
        return push_obj_entry(script->ctx, &thread->thread, args);
    case 0x46:
        return set_obj_word_98(script->ctx, &thread->thread, args);
    case 0x44:
        return pop_obj_entry(script->ctx, &thread->thread);
    case 0x45:
        return counter_step_and_branch(script->ctx, &thread->thread, (struct CounterRec *)args);
    case 0x47:
        return set_obj_if_cmp(script->ctx, &thread->thread, (struct CmpRecord *)args);
    case 0x48:
        return dispatch_obj_mode_call(script->ctx, &thread->thread, args);
    case 0x49:
        return request_if_idle(script->ctx, &thread->thread, args);
    case 0x4A:
        return cmd_set_var_lang(script->ctx, &thread->thread, (struct VarCmd *)args, script->state->vars);
    case 0x4D:
        return cmd_restore_word0(script, &thread->thread, args);
    case 0x4E:
        return cmd_copy_if_active(script, &thread->thread, args);
    case 0x4F:
        return cmd_owner_flag_copy(script, thread, args);
    case 0x50:
        return cmd_wait_flag_copy(script, thread, args);
    case 0x51:
        return entry_flag_command(script, &thread->thread, (struct Cmd *)args);
    case 0x52:
        return entry_value_command(script, &thread->thread, args);
    case 0x53:
        return entry_mode_command(script, &thread->thread, (struct Cmd *)args);
    case 0x54:
        return entry_flag_store(script, &thread->thread, args);
    case 0x56:
        return owner_entry_cmds_cmd_slot_set_motion(script, &thread->thread, (struct Cmd *)args);
    case 0x57:
        return cmd_slot_set_position(script, &thread->thread, (struct Cmd *)args);
    case 0x59:
        return cmd_slot_set_step(script, &thread->thread, args);
    case 0x5A:
        return cmd_copy_slot_flag(script, &thread->thread, args);
    case 0x5B:
        return cmd_slot_flag_copy(script, thread, args);
    case 0x58:
        return cmd_slot_shift_pos(script, &thread->thread, args);
    case 0x5C:
        return cmd_slot_set_object_state(script, &thread->thread, (struct SlotStateCmd *)args);
    case 0x5D:
        return cmd_slot_set_flags(script, &thread->thread, (struct SlotActionCmd *)args);
    case 0x5E:
        return cmd_slot_set_record_state(script, thread, (struct Cmd *)args);
    case 0x5F:
        return cmd_slot_reload_object(script, &thread->thread, (struct Cmd *)args);
    case 0x60:
        return cmd_slot_mode_owner(script, &thread->thread, (struct Cmd *)args);
    case 0x61:
        return cmd_slot_mode_cmd(script, &thread->thread, args);
    case 0x55:
        return cmd_slot_copy_tile(script, thread, (struct Cmd *)args);
    case 0x62:
        return cmd_world_flag_2f8(script, &thread->thread, args);
    case 0x63:
        return cmd_flag_op(script, &thread->thread, args);
    case 0x64:
        return cmd_slot_get_set_var(script, thread, (s16 *)args, script->state->vars);
    case 0x65:
        return cmd_set_var_distance(script, thread, (struct Cmd *)args, script->state->vars);
    case 0x66:
        return cmd_set_var_from_source(script, thread, (struct Cmd *)args, script->state->vars);
    case 0x67:
        return cmd_find_slot_set_var(script, thread, (s16 *)args, script->state->vars);
    case 0x68:
        return cmd_set_var_from_slot_field(script, thread, args, script->state->vars);
    case 0x69:
        return cmd_slot_set_field(script, &thread->thread, args);
    case 0x6A:
        return cmd_slot_link_list(script, &thread->thread, args);
    case 0x6B:
        return slot_cmds_cmd_slot_set_motion(script, &thread->thread, args);
    case 0x6C:
        return cmd_effect_mode(script, &thread->thread, args);
    case 0x6D:
        return world_cmds_cmd_world_mode(script, &thread->thread, args);
    case 0x6E:
        return cmd_swap_slots(script, &thread->thread, args);
    case 0x6F:
        return cmd_key_word(script, &thread->thread, args);
    case 0x71:
        return cmd_slot_spawn_a(script, thread, args);
    case 0x72:
        return cmd_slot_spawn_b(script, &thread->thread, args);
    case 0x73:
        return cmd_obj_chain(script, thread, args);
    case 0x74:
        return cmd_call_cf0(script, &thread->thread, args);
    case 0x75:
        return obj_slot_set_fields(script, thread, args);
    case 0x76:
        return cmd_slot_set_fields(script, &thread->thread, args);
    case 0x77:
        return cmd_slot_release(script, &thread->thread, args);
    case 0x78:
        return cmd_slot_move_step(script, &thread->thread, args);
    case 0x79:
        return cmd_slot_flag_20(script, &thread->thread, args);
    case 0x7A:
        return cmd_slot_set_bits(script, &thread->thread, args);
    case 0x7B:
        return cmd_call_ca04(script, &thread->thread, args);
    case 0x7C:
        return buf_obj_call_if_state(script, &thread->thread, args);
    case 0x7D:
        return cmd_slot_ring_pos(script, &thread->thread, args);
    case 0x7E:
        return cmd_slot_copy_pos(script, &thread->thread, args);
    case 0x7F:
        return cmd_slot_offset_row(script, &thread->thread, args);
    case 0x80:
        return cmd_slot_set_bit_pair(script, thread, args);
    case 0x81:
        return cmd_world_bits318(script, &thread->thread, args);
    case 0x82:
        return cmd_obj_flags(script, thread, args);
    case 0x83:
        return cmd_effect_set(script, &thread->thread, args);
    case 0x84:
        return cmd_world_set_byte350(script, &thread->thread, args);
    case 0x85:
        return cmd_world_slot(script, &thread->thread, args);
    case 0x86:
        return cmd_slot_table(script, &thread->thread, args);
    case 0x87:
        return busy_state_copy(script, &thread->thread);
    case 0x88:
        return cmd_noop(script, &thread->thread, args);
    case 0x89:
        return cmd_slot_start_table(script, &thread->thread, args);
    case 0x8A:
        effect_spawn_at(args[0], args[1], args[2], args[3], NULL);
        return 1;
    case 0x8B:
        return cmd_slot_place(script, &thread->thread, args);
    case 0x8C:
        return slot_follow_source(script, thread, args);
    case 0x8D:
        gWorld->params->scriptValue = args[0];
        return 1;
    case 0x8E:
        return cmd_set_ctx_fields(script, &thread->thread, args);
    case 0x8F:
        return owner_state_set(script, &thread->thread);
    case 0x90:
        return owner_state_copy(script, &thread->thread);
    case 0x91:
        return cmd_world_scroll(script, &thread->thread, args);
    case 0x92:
        return cmd_set_scroll(script, &thread->thread, args);
    case 0x93:
        return cmd_flags_show(script, &thread->thread, args);
    case 0x94:
        return list_slot_ops_cmd_world_mode(script, &thread->thread, args);
    }
    return 1;
}

struct FlagBit0At79
{
    u8 filler0[0x79];
    u8 bit0 : 1;
    u8 hi7 : 7;
};

/* Script arguments for a fixed-point value: either a whole number, or ARG_FRACTION | n for n/16. */
#define ARG_FRACTION 0x40
#define ARG_FRACTION_MASK 0xF

/* Runs one reset command on a script node: stores the node's own slot number in its slot record,
 * then resets the slot's parameters from the command's kind (0-1 reset from the node's current
 * value and store the new one, 2-3 reset to the command value, 4-7 pick the _a or _b reset by
 * the record's flag). Returns 1 while the node's bit 2 is clear (the reset is not pending). */
u32 cmd_reset_slot_node(struct BattleScript *script, struct ScriptThread *thread, struct Cmd *cmd, u8 caller)
{
    u16 flags;
    struct BattleThread *slot;

    slot = &script->state->main + cmd->unk4 + BATTLE_THREAD_SLOTS;
    flags = SCRIPT_RUNNING;
    script->state->slots[cmd->unk4].slot = cmd->unk4;
    if ((cmd->unk0 & 1) != 0)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }
    switch (cmd->unk0)
    {
    case 0:
    case 1:
        reset_obj_params_b(script->ctx, &slot->thread, thread->pc, cmd->unk8, flags, caller);
        thread->pc = cmd->unk8;
        break;
    case 2:
    case 3:
        reset_obj_params_b(script->ctx, &slot->thread, cmd->unk8, 0, flags, caller);
        break;
    case 4:
    case 5:
        if (SCRIPT_THREAD_IDLE(&slot->thread))
            reset_obj_params_b(script->ctx, &slot->thread, thread->pc, cmd->unk8, flags, caller);
        else
            reset_obj_params_a(script->ctx, &slot->thread, thread->pc, cmd->unk8, flags, caller);
        thread->pc = cmd->unk8;
        break;
    case 6:
    case 7:
        if (SCRIPT_THREAD_IDLE(&slot->thread))
            reset_obj_params_b(script->ctx, &slot->thread, cmd->unk8, 0, flags, caller);
        else
            reset_obj_params_a(script->ctx, &slot->thread, cmd->unk8, 0, flags, caller);
        break;
    }
    return !(thread->flags & SCRIPT_PAUSED);
}

/* Script command 0x4E: reads a condition; for 0, the flag is 1 when the owner's slot is in use
 * (unkC6 or both flag7F7 and flag80 set) and the object in it has a nonzero unk21, else 0. If the
 * flag equals the next argument, the one after that is copied into *dst. Returns 1. */
u32 cmd_copy_if_active(struct BattleScript *owner, struct ScriptThread *thread, u32 *args)
{
    u8 slotIdx;
    struct Slot *slot;
    u8 *entry;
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
        slot = (struct Slot *)gWorld->slots[slotIdx];
        entry = (u8 *)slot + 8;
        active = 0;
        if (slot->unkC6 != 0 || (slot->flag7F7 & slot->flag80) != 0)
        {
            if (((struct Actor *)entry)->sprite->anim != 0)
                active = 1;
        }
        cmp = active;
    }
    if (cmp == *args)
        thread->pc = args[1];
    return 1;
}

/* Script command on the running script's own slot: cmd[0] >> 1 picks what to set, bit 0 is the
 * on/off value. 0: show the sprite again (re-run its current action, keeping status bit 4) or
 * take it off the active list; 1: clear (on) or set (off) the entry's flag bit at +0x79;
 * 2: the slot's flag bit 7 at +0x110. */
u32 entry_flag_command(struct BattleScript *owner, void *unused, struct Cmd *cmd)
{
    u8 idx;
    u32 arg;

    idx = owner->state->curThread <= 6 ? owner->state->curThread - 1 : owner->state->curThread - 7;
    arg = cmd->unk0;
    switch ((s32)arg >> 1)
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
            sprite_set_action((struct Actor *)entry, entry->sprite->anim, 0, 0);
            entry->sprite->flags.bits.hold = keepBit4;
        }
        else
        {
            struct Actor *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ACTOR(idx);
            else
                entry = WORK_SLOT_ACTOR(idx);
            obj_detach_active(entry->sprite);
        }
        break;
    case 1:
    {
        struct Actor *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ACTOR(idx);
        else
            entry = WORK_SLOT_ACTOR(idx);
        ((struct FlagBit0At79 *)entry)->bit0 = (cmd->unk0 & 1) ^ 1;
    }
    break;
    case 2:
        gWorld->slots[idx]->flags110.bits.hadTurn = arg & 1;
        break;
    }
    return 1;
}

/*
 * Script command that sets one value of the slot the owner runs on. The first argument picks what:
 * 0 sets the entry's 8.8 value (unk90), 1 the object's unk20 (a fraction in sixteenths, or a whole
 * number shifted left 4), 2 the object's three 2-bit fields, 3 the slot's bias, 4 the entry's
 * direction (unk74: -1, 0 or 1). Slots 0-7 live in gWorld, the rest in the work buffer. Returns 1
 * so the script carries on.
 */
u32 entry_value_command(struct BattleScript *owner, void *unused, u32 *args)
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
            entry->unk90 = (*args & ARG_FRACTION_MASK) << 4;
        }
        else
        {
            struct Actor *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ACTOR(idx);
            else
                entry = WORK_SLOT_ACTOR(idx);
            entry->unk90 = *args << 8;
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
            obj = gWorld->cursorObj->sprite;
        }
        else if (idx <= 0x12)
        {
            obj = gWorld->slotObjs[idx - 0x11]->obj;
        }
        else if (idx == 0x13)
        {
            obj = gWorld->markerSprite;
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
        slot_set_bias(owner, idx, (s8)*args);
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

/* Script command like entry_flag_command, on the slot cmd[1] names instead of the script's own:
 * cmd[0] >> 1 picks what to set, bit 0 is the on/off value. 0: show the sprite again (re-run its
 * current action, keeping status bit 4) or take it off the active list; 1: clear (on) or set (off)
 * the entry's flag bit at +0x79; 2: the slot's flag bit 7 at +0x110. */
u32 entry_mode_command(void *unused0, void *unused1, struct Cmd *cmd)
{
    u32 arg;
    s32 what;

    arg = cmd->unk0;
    what = (s32)arg >> 1;
    switch (what)
    {
    case 0:
        if ((arg & 1) != 0)
        {
            struct Actor *entry;
            u32 keepBit4;

            if (cmd->unk4 <= 7)
                entry = WORLD_SLOT_ACTOR(cmd->unk4);
            else
                entry = WORK_SLOT_ACTOR(cmd->unk4);
            keepBit4 = entry->sprite->flags.bits.hold;
            sprite_set_action((struct Actor *)entry, entry->sprite->anim, 0, 0);
            entry->sprite->flags.bits.hold = keepBit4;
        }
        else
        {
            struct Actor *entry;

            if (cmd->unk4 <= 7)
                entry = WORLD_SLOT_ACTOR(cmd->unk4);
            else
                entry = WORK_SLOT_ACTOR(cmd->unk4);
            obj_detach_active(entry->sprite);
        }
        break;
    case 1:
    {
        struct Actor *entry;

        if (cmd->unk4 <= 7)
            entry = WORLD_SLOT_ACTOR(cmd->unk4);
        else
            entry = WORK_SLOT_ACTOR(cmd->unk4);
        ((struct FlagBit0At79 *)entry)->bit0 = (cmd->unk0 & 1) ^ 1;
    }
    break;
    case 2:
        gWorld->slots[cmd->unk4]->flags110.bits.hadTurn = arg & 1;
        break;
    }
    return 1;
}
