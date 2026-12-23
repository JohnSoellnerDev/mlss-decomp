/* The tasks of the field's scripts: the main one with its waits and shakes, and the side script. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/field_map.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_camera.h"
#include "field/room_state.h"
#include "script/field_object_cmds.h"
#include "script/field_script.h"
#include "script/field_threads.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/room.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_system.h"

extern const u8 gHeapTagFieldEmotes[];
extern const struct TaskDesc gFieldScriptClass;
extern const u8 gHeapTagFieldText[];
extern const u8 gHeapTagFieldTextMap[];
extern const u8 gHeapTagFieldScript[];
extern const struct TaskDesc gSideScriptClass;
extern struct FieldScript *gSideScript;

/* Runs commands of a thread until one of them yields, or the script is over (cmd and done are scratch
 * variables) */
#define RUN_SCRIPT_THREAD(owner, thread, cmd, done)                                                          \
    done = field_script_next_command(owner, NULL, thread);                                                   \
    while (done == 0)                                                                                        \
    {                                                                                                        \
        script_fetch_command(thread, cmd, gGameVars, gFieldScript->vars, gGameVars->roomFlags, (u32 *)done); \
        if (field_script_run_command(owner, NULL, thread, cmd) == 0)                                         \
        {                                                                                                    \
            break;                                                                                           \
        }                                                                                                    \
        done = field_script_next_command(owner, NULL, thread);                                               \
    }

/* Runs the side thread for one frame. While it waits for the camera, it keeps scrolling the camera
 * instead. */
void side_script_update(struct FieldScript *script)
{
    u8 *curThread = &gFieldScript->curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    u32 cmd[13];
    u32 done;
    u8 idle;

    side_script_update_waits(script);
    *curThread = FIELD_THREAD_SIDE;
    thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
    if ((thread->flags & SCRIPT_WAIT_SCROLL) != 0)
    {
        room_step_scroll(SCRIPT_ROOM(script->base));
        return;
    }
    if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) != 0)
        return;
    owner = script->base;
    idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
    if (idle)
        return;
    RUN_SCRIPT_THREAD(owner, thread, cmd, done);
}

/* Constructor of the field's script task. With inCharge set it builds its virtual base (the task) too;
 * otherwise a derived constructor owns the base, and the class gets a stack copy whose offset fits this
 * object. */
struct FieldScript *field_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag)
{
    struct TaskDesc vtblCopy;
    struct Task *baseTask;
    u8 *copy;
    u8 *taskStart;
    u8 prio;

    prio = kind;
    if (inCharge != 0)
    {
        baseTask = &script->task.task;
        script->base = (struct ScriptTask *)baseTask;
        task_insert(baseTask, prio, tag);
        baseTask->vtable = &gDefaultTaskDesc;
    }
    script->base->task.vtable = &gFieldScriptClass;
    if (inCharge == 0)
    {
        vtblCopy = gFieldScriptClass;
        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u32)script - (u32)taskStart + gFieldScriptClass.thisOffset;
    }

    gFieldScript = heap_alloc_block(1, sizeof(struct FieldScriptState), gHeapTagFieldScript);
    MEM_FILL(0, gFieldScript, sizeof(struct FieldScriptState));
    gGameVars->cmdHasExtraArg = gScriptHasExtraArg[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgCount = gScriptArgCounts[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgWidth = gScriptArgWidths[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgSigned = gScriptArgSigned[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdFirstArg = gScriptFirstArgs[SCRIPT_COMMANDS_FIELD];

    gFieldText = NULL;
    gFieldEmotes = NULL;
    gScreenTimer->x = gScreenTimer->y = 0;
    return script;
}

/* Runs the field's scripts for one frame: the waits and watches, the room's and the event threads, the
 * objects' own threads, then the shake, the motions and the text. */
void field_script_update(struct FieldScript *script)
{
    u8 *curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    u32 cmd[13];
    u32 done;
    u8 idle;

    curThread = &gFieldScript->curThread;
    field_script_update_waits(script);
    *curThread = 0;
    thread = gFieldScript->threads;
    do
    {
        if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            room_step_scroll(SCRIPT_ROOM(script->base));
        }
        else if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) == 0)
        {
            owner = script->base;
            idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
            if (!idle)
            {
                RUN_SCRIPT_THREAD(owner, thread, cmd, done);
            }
        }
        (*curThread)++;
        thread++;
    } while (*curThread <= FIELD_THREAD_EVENT_2);
    field_script_update_objects(script->base);
    field_script_step_shake(script);
    field_script_step_motions(script);
    if (gFieldText->state->openBoxes != 0)
    {
        gFieldText->state->openBoxes = text_layer_update(gFieldText);
        text_layer_scroll_step(gFieldText);
    }
}

/* Shows text in a window that is centred on the screen at height y and as wide as the text, or as `width`
 * tiles. */
void field_script_show_window(u32 unused, u16 y, u8 *text, u16 width)
{
    s32 top = y;
    u16 lines = gTextBoxHeights[0];
    s32 x;
    const u8 *pal;

    if (width == 0)
        width = (((text_box_text_size(gFieldText, text, 0) >> 16) & 0xFF) + 7) >> 3;
    x = 0x70 - (width + 2) * 4;
    if (x < 0)
        x = 10;
    else if (x > 0xE8 - width * 8)
        x = 0xE8 - width * 8;
    if (top < 0)
        top = 10;
    else if (top > 0x94 - lines * 8)
        top = 0x94 - lines * 8;
    pal = gTextPalettes;
    if (gSys.gbPlayer != 0)
        pal += 0x20;
    CpuFastCopy(pal, BG_PALETTE(15), 0x20);
    gSys.bgPalDirty |= 0x8000;
    text_box_open_text(gFieldText, 4, x, top, width, lines, 0, 0x803, 0, text - 2);
}

/* Counts down the sprites shown over the text box and keeps those that follow an object above its head. */
void field_script_update_sprites(struct FieldScript *script)
{
    struct Emote *slot;
    s16 i;
    s32 x;
    s32 y;
    u8 idx;

    i = 0;
    slot = gFieldEmotes->entries;
    for (; i < EMOTE_COUNT; i++, slot++)
    {
        if (emote_countdown(gFieldEmotes, (idx = i)) != 0)
        {
            if (slot->follow != 0)
            {
                struct Room *room = SCRIPT_ROOM(script->base);
                struct FieldObj *obj = room->entries[slot->object];

                room_entry_screen_pos(room, slot->object, &x, &y);
                y = y - obj->spriteHeight;
                slot->offsetX = x;
                slot->offsetY = y;
            }
            emote_place(gFieldEmotes, idx);
        }
    }
}

/* Starts the scripts of a new room: each object's own one, and script `pc` in the room's thread. The
 * watches are held back for 16 frames. */
void field_script_start_room(struct FieldScript *script, u32 pc)
{
    struct Room *room;
    struct FieldObj **entry;
    s16 left;
    const struct TaskDesc *vtbl;

    gFieldScript->keysSet = 0;
    gFieldScript->keysThread = 0;
    gFieldScript->keys[2] = 0;
    gFieldScript->keys[1] = 0;
    gFieldScript->keys[0] = 0;
    gFieldScript->watchDelay = 16;
    ((void (*)(struct Room *))room_block_keys)(SCRIPT_ROOM(script->base)); /* called without its key mask */
    room = SCRIPT_ROOM(script->base);
    left = room->entryCount;
    entry = room->entries;
    while (left > 0)
    {
        struct FieldObj *obj = *entry;

        thread_start_script(script->base->ctx, &(*entry)->ai.thread, (*entry)->defWord0, 0, SCRIPT_RUNNING,
                            0xFF);
        entry++;
        left--;
    }
    vtbl = script->base->task.vtable;
    vtbl->run((u8 *)script->base + vtbl->thisOffset);
    thread_start_script(script->base->ctx, &gFieldScript->threads[FIELD_THREAD_ROOM], pc, 0, SCRIPT_RUNNING,
                        0xFF);
}

/* cmd_start_thread kind: event thread 1, else 2 */
#define START_THREAD_1_OR_2 2

/* Starts script `pc` for entry `index` of the room on a free event thread. The object waits meanwhile,
 * and FIELD_VAR_STAGE tells the script how it was touched (stage, or varArg + 7). */
void field_script_start_object_event(struct FieldScript *script, u8 index, u32 pc, u8 stage, u8 varArg,
                                     u8 stageMask, u16 scriptId)
{
    struct FieldObj *obj;
    u32 startArgs[2];
    struct FieldScriptState *state;
    s32 held;
    u16 flags;

    obj = *(SCRIPT_ROOM(script->base)->entries + index);
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    state = gFieldScript;
    held = 0;
    if (state->threads[FIELD_THREAD_EVENT_1].flags & SCRIPT_RUNNING)
    {
        if (state->threads[FIELD_THREAD_EVENT_2].flags & SCRIPT_RUNNING)
            return;
        if (!state->eventsOverlap)
            return;
        held = 1;
    }
    state->heldMask |= 1 << held;
    state->heldObj[held] = index;
    gFieldScript->heldHeading[held] = obj->heading;
    flags = SCRIPT_SUSPENDED | obj->ai.thread.flags;
    obj->ai.thread.flags = flags;
    obj->speedY = 0;
    obj->speedX = 0;
    if (varArg != 0)
    {
        set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_STAGE, varArg + 7);
    }
    else
    {
        if (obj->turnsToBro & stageMask)
            obj_set_dir(obj, stage);
        set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_STAGE, stage);
    }
    set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_START_ARG, index);
    cmd_start_thread(script->base, &gFieldScript->threads[FIELD_THREAD_EVENT_1], startArgs);
    gFieldScript->scriptId = scriptId;
}

/* Sets BG0 up as the text layer, with its tile map and tiles at the given offsets in VRAM. */
void field_script_init_text(struct FieldScript *script, u16 screenOfs, u16 charOfs)
{
    struct FieldScriptState *state = gFieldScript;
    u16 *mapBuf;
    u32 zero;

    REG_BUF_BG0HOFS = zero = 0;
    REG_BUF_BG0VOFS = zero;
    REG_BUF_BG0CNT = (((screenOfs >> 11) & 0x1F) << 8) | (((charOfs >> 14) & 3) << 2);
    gFieldText = text_layer_init(heap_new(sizeof(struct TextLayer), 0, gHeapTagFieldText, zero),
                                 0x06000020 + charOfs, 0x4AE0, 6);
    MEM_FILL(0x01800180, (void *)(0x06000000 + screenOfs), 0x800);
    MEM_FILL(0, (void *)(0x06000000 + charOfs), 0x20);
    mapBuf = heap_alloc_block(1, 0x800, gHeapTagFieldTextMap);
    gFieldScript->mapBuf = mapBuf;
    MEM_FILL(0x01800180, mapBuf, 0x800);
    text_layer_set_bg(gFieldText, 0, 0xF, gFieldScript->mapBuf, 2, 0x180, &state->vars[SCRIPT_VAR(52)],
                      (u16 *)&state->vars[SCRIPT_VAR(50)], &state->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)]);
}

/* Clears the state of the scripts for a new room, except for the side thread. */
void field_script_reset(struct FieldScript *script)
{
    struct ScriptThread *thread = gFieldScript->threads;
    s16 i;
    vu16 zero;

    for (i = 0; i <= 3; i++)
    {
        if (i != FIELD_THREAD_SIDE)
        {
            MEM_FILL(0, thread, sizeof(struct ScriptThread));
        }
        thread++;
    }
    zero = 0;
    cpu_set((void *)&zero, gFieldScript->heldObj, CPU_SET_SRC_FIXED | 2 / 2);
    MEM_FILL(0, gGameVars->roomFlags, 8);
    zero = 0;
    cpu_set((void *)&zero, gGameVars->roomVars8, CPU_SET_SRC_FIXED | 0x20 / 2);
    gFieldScript->eventsOverlap = 0;
    gFieldScript->brosMarked = 0;
    gFieldScript->heldMask = 0;
    gFieldScript->watchMask = 0;
    gFieldScript->watchDelay = 0;
    gFieldScript->unk55B_5 = 0;
    gFieldScript->shakeMode = SHAKE_OFF;
}

/* Lets the threads and objects go on whose waits are over, and starts the script of each watch whose
 * condition holds. */
void field_script_update_waits(struct FieldScript *script)
{
    s16 i = 3;
    struct ScriptThread *thread = gFieldScript->threads;
    u16 *flags = &thread->flags;
    struct ScriptThread *objThread;
    struct Room *room;
    struct FieldObj **entry;
    struct ScriptWatch *watch;
    struct ScriptWatch *next;
    u32 mask;
    struct FieldObj *obj;

    for (; i > 0; i--, flags += sizeof(struct ScriptThread) / 2, thread++)
    {
        if ((*flags & SCRIPT_WAIT_SCROLL) && (u8)room_is_scrolling(SCRIPT_ROOM(script->base)) == 0)
            *flags ^= SCRIPT_WAIT_SCROLL;
        if (*flags & SCRIPT_WAIT_TIMER)
            thread_count_wait(script->base->ctx, thread);
    }

    room = SCRIPT_ROOM(script->base);
    i = room->entryCount;
    entry = room->entries;
    for (; i > 0; i--, entry++)
    {
        objThread = &(*entry)->ai.thread;
        if ((objThread->flags & (SCRIPT_SUSPENDED | SCRIPT_PAUSED)) == 0)
        {
            if ((objThread->flags & SCRIPT_WAIT_MOVE) && obj_move_running(*entry) == 0)
                objThread->flags ^= SCRIPT_WAIT_MOVE;
            if ((objThread->flags & SCRIPT_WAIT_MOTION) && obj_jump_running(*entry) == 0)
                objThread->flags ^= SCRIPT_WAIT_MOTION;
            if (objThread->flags & SCRIPT_WAIT_ANIM)
                field_script_count_anim(script->base, *entry, objThread);
            if ((objThread->flags & SCRIPT_WAIT_SCROLL) &&
                (u8)room_is_scrolling(SCRIPT_ROOM(script->base)) == 0)
                objThread->flags ^= SCRIPT_WAIT_SCROLL;
            if (objThread->flags & SCRIPT_WAIT_TIMER)
                thread_count_wait(script->base->ctx, objThread);
        }
    }

    if (gFieldScript->watchDelay != 0)
    {
        gFieldScript->watchDelay--;
        return;
    }
    next = gFieldScript->watches;
    mask = gFieldScript->watchMask;
    for (i = 0; mask != 0; i++)
    {
        if (mask & 1)
        {
            watch = next;
            obj = watch->obj;
            if (obj == NULL || obj->type != FIELD_OBJ_ENEMY ||
                (obj->u.enemy.behaves && obj->u.enemy.afterBattle == 0))
            {
                if (watch->delay != 0)
                {
                    watch->delay--;
                }
                else if ((u8)gScriptConditions[watch->kind](SCRIPT_ROOM(script->base), next) ==
                             watch->expect &&
                         (obj == NULL || (!obj->ai.busy && obj->active)))
                {
                    field_script_start_on_free(script->base, obj, watch->mode, watch->script);
                    gFieldScript->watchMask &= ~(1 << i);
                    obj->ai.thread.flags &= 0xF3FF;
                }
            }
        }
        mask >>= 1;
        next++;
    }
}

/* Shakes the screen for one frame: the room's x or y offset swings between -shakeAmp and shakeAmp. */
void field_script_step_shake(struct FieldScript *script)
{
    u16 edge;
    s16 magnitude;
    s16 *offset;
    s16 value;

    if (gFieldScript->shakeCount == 0 && gFieldScript->shakeMode == SHAKE_OFF)
        return;
    if (gFieldScript->shakeVertical)
        offset = &SCRIPT_ROOM(script->base)->shakeY;
    else
        offset = &SCRIPT_ROOM(script->base)->shakeX;
    *offset += gFieldScript->shakeStep;
    if (*offset >= 0)
    {
        magnitude = *offset;
        edge = gFieldScript->shakeAmp;
    }
    else
    {
        magnitude = -*offset;
        edge = -gFieldScript->shakeAmp;
    }
    if (magnitude >= gFieldScript->shakeAmp)
    {
        if (gFieldScript->shakeCount != 0)
        {
            if (--gFieldScript->shakeCount == 0)
                gFieldScript->shakeMode = SHAKE_SETTLE;
        }
        do
        {
            *offset = edge;
        } while (0);
        gFieldScript->shakeStep *= -1;
    }
    /* the same variable holds the offset of the mode's byte */
    edge = 0x55F;
    if ((((u8 *)gFieldScript)[edge] & (3 << 5)) == SHAKE_SETTLE << 5)
    {
        edge = gFieldScript->shakeStep;
        magnitude = *offset;
        value = *offset;
        if (value < 0)
            magnitude = value * -1;
        if ((s16)edge < 0)
            edge = (s16)edge * -1;
        if (magnitude - (s16)edge <= 0)
        {
            SCRIPT_ROOM(script->base)->shakeY = 0;
            SCRIPT_ROOM(script->base)->shakeX = 0;
            (*(struct FieldScriptState *volatile *)&gFieldScript)->shakeMode = SHAKE_OFF;
        }
    }
}

/* Moves each running motion one step toward its target; it ends when both axes have arrived. Motions 1
 * and 2 are the offsets of the map's layers. */
void field_script_step_motions(struct FieldScript *script)
{
    struct MotionSlot *slot;
    s32 i;
    s16 arrived;
    s32 pixelMask;

    slot = gFieldScript->motions;
    i = 0;
    pixelMask = ~0xFF;
    for (; i <= 3; slot++, i++)
    {
        if (((gFieldScript->motionMask >> i) & 1) != 0)
        {
            /* bit 0: x has arrived, bit 1: y has */
            arrived = 0;
            if (slot->vx >= 0)
            {
                if (slot->x - slot->xBase > 0xFF)
                    slot->xBase = slot->x & pixelMask;
                slot->x = slot->x + slot->vx;
                if ((slot->xLim << 8) <= slot->x)
                {
                    slot->x = slot->xLim << 8;
                    arrived = 1;
                }
            }
            else
            {
                if (slot->xBase - slot->x > 0xFF)
                    slot->xBase = slot->x & pixelMask;
                slot->x = slot->x + slot->vx;
                if ((slot->xLim << 8) >= slot->x)
                {
                    slot->x = slot->xLim << 8;
                    arrived = 1;
                }
            }
            if (slot->vy >= 0)
            {
                if (slot->y - slot->yBase > 0xFF)
                    slot->yBase = slot->y & pixelMask;
                slot->y = slot->y + slot->vy;
                if ((slot->yLim << 8) <= slot->y)
                {
                    slot->y = slot->yLim << 8;
                    arrived = arrived | 2;
                }
            }
            else
            {
                if (slot->yBase - slot->y > 0xFF)
                    slot->yBase = slot->y & pixelMask;
                slot->y = slot->y + slot->vy;
                if ((slot->yLim << 8) >= slot->y)
                {
                    slot->y = slot->yLim << 8;
                    arrived = arrived | 2;
                }
            }
            switch (i)
            {
            case 1:
            case 2:
            {
                struct Room *room = SCRIPT_ROOM(script->base);
                void *map = room->map;
                u8 kind = i - 1;
                s32 dx = slot->x - slot->xBase;
                s32 dy;
                s32 dxPixels;
                s32 dyPixels;

                if (dx < 0)
                    dx += 0xFF;
                dxPixels = (dx << 8) >> 16; /* (s16)(dx / 0x100) */
                dy = slot->y - slot->yBase;
                if (dy < 0)
                    dy += 0xFF;
                dyPixels = (dy << 8) >> 16;
                field_map_move_layer(map, kind, dxPixels, dyPixels);
            }
            }
            if (arrived == 3)
                gFieldScript->motionMask &= ~(1 << i);
        }
    }
}

/* Frees the text layer and the sprites shown over the text box. */
void field_script_free_text(struct FieldScript *script)
{
    heap_free(gFieldScript->mapBuf);
    gFieldScript->mapBuf = NULL;
    if (gFieldText != NULL)
    {
        text_layer_destroy(gFieldText, 3);
        gFieldText = NULL;
    }
    if (gFieldEmotes != NULL)
    {
        emotes_destroy(gFieldEmotes, 3);
        gFieldEmotes = NULL;
    }
}

/* Makes the table of the sprites shown over the text box, and says which tiles the script timer is drawn
 * with. */
void field_script_init_sprites(struct FieldScript *script, u16 timerTile, u8 timerPalette)
{
    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    gFieldEmotes = emotes_init(heap_new(sizeof(struct Emotes), 0, gHeapTagFieldEmotes, 0));
}

/* Ends what entry idx of the room is doing for its script and starts script `pc` in its thread. */
void field_script_restart_object(struct FieldScript *script, u8 idx, u32 pc)
{
    struct FieldObj *obj = *(SCRIPT_ROOM(script->base)->entries + idx);
    struct ScriptThread *thread = &obj->ai.thread;

    if (thread->flags & SCRIPT_WAIT_MOVE)
        obj_end_move(obj);
    if (thread->flags & SCRIPT_WAIT_MOTION)
        obj_end_jump(obj);
    if (thread->flags & SCRIPT_WAIT_ANIM)
        obj_undo_override_0(obj);
    thread_start_script(script->base->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
}

/* Starts script `pc` on a free event thread, with `arg` in FIELD_VAR_START_ARG. */
void field_script_start_event(struct FieldScript *script, u32 pc, u8 arg, u16 scriptId)
{
    u32 startArgs[2];

    if (gFieldScript->threads[FIELD_THREAD_EVENT_1].flags & SCRIPT_RUNNING)
    {
        if (gFieldScript->threads[FIELD_THREAD_EVENT_2].flags & SCRIPT_RUNNING)
            return;
        if (!gFieldScript->eventsOverlap)
            return;
    }
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_START_ARG, arg);
    cmd_start_thread(script->base, &gFieldScript->threads[FIELD_THREAD_EVENT_1], startArgs);
    gFieldScript->scriptId = scriptId;
}

/* Removes the field's message (text box 4) from the screen. */
void field_script_clear_text_box(struct FieldScript *script)
{
    text_box_close(gFieldText, 4);
    text_layer_copy_maps(gFieldText, 0x10);
}

/* Destructor of the field's script task. flags bit 1: destroy its virtual base too, bit 0: free it. See
 * field_script_init for flags == 0. */
void field_script_destroy(struct FieldScript *script, u32 flags)
{
    struct TaskDesc vtblCopy;
    u8 *taskStart;
    u8 *copy;

    script->base->task.vtable = &gFieldScriptClass;
    if (flags == 0)
    {
        vtblCopy = gFieldScriptClass;
        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u8 *)script - taskStart + gFieldScriptClass.thisOffset;
    }

    text_system_close();
    heap_free(gFieldScript);
    if (flags & 2)
    {
        script->base->task.vtable = &gDefaultTaskDesc;
        task_remove(&script->base->task, 0);
    }
    if (flags & 1)
        heap_delete(script);
}

/* Updates the waits of the side thread. */
void side_script_update_waits(struct FieldScript *script)
{
    struct ScriptThread *thread = &gFieldScript->threads[FIELD_THREAD_SIDE];

    if ((thread->flags & SCRIPT_WAIT_SCROLL) && (u8)room_is_scrolling(SCRIPT_ROOM(script->base)) == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
    if (thread->flags & SCRIPT_WAIT_TIMER)
        thread_count_wait(script->base->ctx, thread);
}

/* Destructor of the task that runs the side thread; flags as for field_script_destroy. */
void side_script_destroy(struct FieldScript *script, u32 flags)
{
    script->base->task.vtable = &gSideScriptClass;
    if (flags == 0)
    {
        struct TaskDesc vtblCopy = gSideScriptClass;
        u8 *copy;
        u8 *taskStart;

        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u8 *)script - taskStart + gSideScriptClass.thisOffset;
    }
    if (flags & 2)
    {
        script->base->task.vtable = &gDefaultTaskDesc;
        task_remove(&script->base->task, 0);
    }
    if (flags & 1)
        heap_delete(script);
}

/* Constructor of the task that runs the side thread; inCharge as for field_script_init. */
struct FieldScript *side_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag)
{
    u8 prio = kind;

    if (inCharge != 0)
    {
        struct Task *baseTask = &script->task.task;

        script->base = (struct ScriptTask *)baseTask;
        task_insert(baseTask, prio, tag);
        baseTask->vtable = &gDefaultTaskDesc;
    }
    script->base->task.vtable = &gSideScriptClass;
    if (inCharge == 0)
    {
        struct TaskDesc vtblCopy = gSideScriptClass;
        u8 *copy;
        u8 *taskStart;

        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u8 *)script - taskStart + gSideScriptClass.thisOffset;
    }
    gSideScript = script;
    return script;
}
