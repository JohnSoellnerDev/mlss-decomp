/* Scene task: its setup, per-frame update, object ticking and move-node commands. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "struct/entry.h"
#include "struct/slot.h"
#include "struct/owner.h"
#include "struct/owner_state.h"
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
#include "struct/status_bits.h"
#include "struct/script_slot_nibbles.h"
#include "struct/script_slot.h"
#include "struct/obj_bits1_f.h"
#include "struct/work_slot.h"
#include "script/part_cmds.h"
#include "script/slot_values.h"

extern const u8 gObjTaskHandler[];
extern const u8 gOwnerStateTag[];

/* The task owner_init_state sets up and free_task_state tears down. */
struct ObjTask
{
    u8 filler0[0x18];
    const u8 *handler;    /* gObjTaskHandler while it runs */
    u8 filler1C[0x20 - 0x1C];
    u32 parts[2];         /* objects freed with release_obj_parts */
    u8 **slotTable;       /* a block whose first word is a block of its own */
    u8 *state;            /* the 0x17A0-byte state owner_init_state allocates */
    u32 unk30;
};

/* Sets up an object task (the counterpart of free_task_state): inserts it into the task list, gives
   it gObjTaskHandler and a zeroed 0x17A0-byte state block, points the text tables at
   gSaveData + 0x55C at their second set and clears its two object parts and its slot table. */
struct ObjTask *owner_init_state(struct ObjTask *task, u8 prio, u8 *data)
{
    u8 *state;
    u32 size;
    u32 *part;
    u8 *text;
    s16 i;

    task_insert((struct ListNode *)task, prio, data);
    task->handler = gObjTaskHandler;
    size = 0x17A0;
    state = heap_alloc_raw(1, size, gOwnerStateTag);
    task->state = state;
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, state, size);
    text = gSaveData;
    *(u32 *)(text + 0x55C) = gTextExtraFlagPtrs[1];
    *(u32 *)(text + 0x560) = gTextCountPtrs[1];
    *(u32 *)(text + 0x564) = gTextKindPtrs[1];
    *(u32 *)(text + 0x568) = gTextModePtrs[1];
    *(u32 *)(text + 0x56C) = gTextHalfPtrs[1];
    i = 2;
    part = task->parts;
    for (; i > 0; i--)
    {
        *part = 0;
        part++;
    }
    task->unk30 = 0;
    task->slotTable = NULL;
    return task;
}

/* Tears down a task set up by owner_init_state: releases its two object parts, frees its slot table
   and its state block, points the text tables at gSaveData + 0x55C back at their first set
   (owner_init_state picks the second) and removes the task (task_remove with `kind`). */
void free_task_state(struct ObjTask *task, u32 kind)
{
    u8 **table;
    u8 *text;
    u32 *part;
    s16 i;

    task->handler = gObjTaskHandler;
    i = 2;
    part = task->parts;
    for (; i > 0; i--)
    {
        if (*part != 0)
        {
            release_obj_parts((struct TextHolder *)*part, 3);
        }
        *part = 0;
        part++;
    }
    table = task->slotTable;
    if (table != NULL)
    {
        heap_free(*table);
        heap_free_b(table);
        task->slotTable = NULL;
    }
    if (task->state != NULL)
    {
        heap_free(task->state);
        task->state = NULL;
    }
    task->unk30 = 0;
    text = gSaveData;
    *(u32 *)(text + 0x55C) = gTextExtraFlagPtrs[0];
    *(u32 *)(text + 0x560) = gTextCountPtrs[0];
    *(u32 *)(text + 0x564) = gTextKindPtrs[0];
    *(u32 *)(text + 0x568) = gTextModePtrs[0];
    *(u32 *)(text + 0x56C) = gTextHalfPtrs[0];
    task_remove((struct ListNode *)task, kind);
}

/* Inline copies of slot_countdown and update_slot_bounds (text/text_window.c): a slot table's
   sprite entries are 0x10 bytes (+0 sprite, +4/+6 base, +8/+0xA offset, +0xC object index,
   +0xD lifetime, +0xE follow, +0xF in use). */
static inline u8 slot_countdown_inline(u8 **table, u8 idx)
{
    u32 off = idx << 4;
    u8 *entry = *table + off;
    u8 left;

    if (entry[0xF] == 0)
        return 0;
    if (entry[0xD] != 0)
    {
        left = --entry[0xD];
        if (left == 0)
        {
            u8 *slot = *table + off;

            obj_detach_active(*(void **)slot);
            slot[0xF] = left;
            return 0;
        }
    }
    return 1;
}

static inline void update_slot_bounds_inline(u8 **table, u8 idx)
{
    u8 *entry = *table + (idx << 4);
    u16 *obj = *(u16 **)entry;
    u32 sum;

    obj[0] = *(u16 *)(entry + 4) + *(u16 *)(entry + 8);
    sum = *(u16 *)(entry + 0xA);
    entry = (u8 *)(u32) * (u16 *)(entry + 6);
    sum += (u32)entry;
    obj[1] = sum;
    obj[7] = 0x7FFF - sum;
}

/* One frame of the scene task: runs the command nodes of the three slot groups (the first always, the others when their
 * busy bits are clear), moves the text layer and the four HUD entries to their objects, and clears the redraw flags. */
void task_update(u8 *task)
{
    u8 *scene;
    u8 *visited;
    u8 *nodeEnd;
    u8 *hudEntry;
    u8 *slotObj;
    s16 i;
    s32 x;
    s32 y;

    scene = *(u8 **)(task + 0x2C);
    visited = scene + 0x179C;
    task_tick_objects(task);
    *visited = 0;
    if ((*(u16 *)(scene + 0xA0) & 0xC14) == 0)
        cmd_node_stream((struct OwnerObj *)task, scene);
    *visited = *visited + 1;
    scene += 0x100;
    nodeEnd = *(u8 **)(task + 0x2C) + 0x700;
    while (scene != nodeEnd)
    {
        if ((*(u16 *)(scene + 0xA0) & 0x1E34) == 0)
        {
            *(u32 *)(*(u8 **)(task + 0x2C) + 0x177C) = ((struct {
                                                           u8 filler0[0xFD];
                                                           u8 slot : 4;
                                                       } *)scene)
                                                           ->slot;
            cmd_node_stream((struct OwnerObj *)task, scene);
        }
        scene += 0x100;
        *visited = *visited + 1;
    }
    nodeEnd = *(u8 **)(task + 0x2C) + 0x1700;
    while (scene != nodeEnd)
    {
        if ((*(u16 *)(scene + 0xA0) & 0x436) == 0)
        {
            *(u32 *)(*(u8 **)(task + 0x2C) + 0x178C) = ((struct {
                                                           u8 filler0[0xFD];
                                                           u8 slot : 4;
                                                       } *)scene)
                                                           ->slot;
            cmd_node_stream((struct OwnerObj *)task, scene);
        }
        scene += 0x100;
        *visited = *visited + 1;
    }
    world_target_motion(task);
    if (*(*(u8 **)(*(u8 **)(task + 0x30) + 4) + 0x1B2) != 0)
        *(*(u8 **)(*(u8 **)(task + 0x30) + 4) + 0x1B2) =
            text_layer_step((struct TextHolder *)(*(u8 **)(task + 0x30)));
    i = 0;
    hudEntry = **(u8 ***)(task + 0x28);
    do
    {
        if (slot_countdown_inline(*(u8 ***)(task + 0x28), i) != 0)
        {
            if (hudEntry[0xE] != 0)
            {
                slot_pos_offset(task, hudEntry[0xC], &x, &y, NULL);
                if (hudEntry[0xC] <= 7)
                    slotObj = ((u8 *)gWorld->slots[hudEntry[0xC]]) + 8;
                else
                    slotObj = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + hudEntry[0xC] - 8);
                y -= *(s8 *)(slotObj + 0xC5);
                ((struct {
                    u8 filler0[8];
                    u16 offsetX;
                    u16 offsetY;
                } *)hudEntry)
                    ->offsetX = x;
                ((struct {
                    u8 filler0[8];
                    u16 offsetX;
                    u16 offsetY;
                } *)hudEntry)
                    ->offsetY = y;
            }
            update_slot_bounds_inline(*(u8 ***)(task + 0x28), i);
        }
        i++;
        hudEntry += 0x10;
    } while (i < 4);
    *(u32 *)(*(u8 **)(task + 0x2C) + 0x1788) &= ~*(u32 *)(*(u8 **)(task + 0x2C) + 0x1798);
    *(u32 *)(*(u8 **)(task + 0x2C) + 0x1798) = 0;
}

/* Starts script `script` on the task's part `slot` (cmd_reset_obj_part, mode 1) like a call: if the
   part is running one (flags at +0xA0) and has no return saved yet (+0x8 == 0), its script start and
   cursor (+0x0, +0x4), flags and key (+0xA4) are kept as the return (+0x8, +0xC, +0xA2, +0xA5), and
   its context (+0x10/+0x14, +0x98/+0x9C, +0xA6, the 0x20 bytes at +0x58) is copied to the save area
   (+0xAC/+0xB0, +0xF4/+0xF8, +0xFC, +0xB4). A return already saved stays. */
void task_slot_write(u8 *task, u8 slot, u32 script)
{
    u8 *base; /* task state + slot * 0x100: part records start at +0x100 */
    u8 *part;
    u32 params[2];
    u32 retStart;
    u32 retCursor;
    u8 retKey;
    u32 savedByte;
    u16 retFlags;

    base = *(u8 **)(task + 0x2C) + (slot << 8);
    part = base + 0x100;
    retCursor = 1;
    params[0] = retCursor; /* mode 1: one part */
    params[1] = script;
    retFlags = *(u16 *)(base + 0x1A0);
    if (retFlags != 0)
    {
        if (*(u32 *)(part + 8) == 0)
        {
            retStart = *(u32 *)part;
            retCursor = *(u32 *)(part + 4);
            retKey = base[0x1A4];
            *(u32 *)(base + 0x1AC) = *(u32 *)(part + 0x10);
            *(u32 *)(base + 0x1B0) = *(u32 *)(part + 0x14);
            *(u32 *)(base + 0x1F4) = *(u32 *)(base + 0x198);
            *(u32 *)(base + 0x1F8) = *(u32 *)(base + 0x19C);
            savedByte = base[0x1A6];
            base[0x1FC] = savedByte;
            cpu_set(base + 0x158, base + 0x1B4, 0x20);
        }
        else
        {
            retStart = *(u32 *)(part + 8);
            retCursor = *(u32 *)(part + 0xC);
            retKey = base[0x1A5];
            retFlags = *(u16 *)(base + 0x1A2);
        }
        /* idle, so cmd_reset_obj_part restarts it */
        *(u16 *)(part + 0xA0) = 0;
        cmd_reset_obj_part((struct OwnerObj *)task, *(u8 **)(task + 0x2C), params, slot);
        *(u32 *)(part + 8) = retStart;
        *(u32 *)(part + 0xC) = retCursor;
        *(u16 *)(part + 0xA2) = retFlags;
        part[0xA5] = retKey;
    }
    else
    {
        cmd_reset_obj_part((struct OwnerObj *)task, *(u8 **)(task + 0x2C), params, slot);
    }
}

/* Runs the per-frame steps of the object slots (0x100 bytes each, flags word at +0xA0): slot 0 (the
   world), the six part slots and the sixteen others, each step when its flag bit is set. */
void task_tick_objects(u8 *task)
{
    u8 *slot;
    s16 index;
    u16 *flags;

    index = 1;
    slot = *(u8 **)(task + 0x2C);
    for (; index > 0; index--, slot += 0x100)
    {
        flags = (u16 *)(slot + 0xA0);
        if (*flags & 0x800)
        {
            slot_clear_flag800_if_idle((struct OwnerObj *)task, slot);
        }
        if (*flags & 0x200)
        {
            clear_node_bit9((struct OwnerObj *)task, slot);
        }
        if (*flags & 0x100)
        {
            world_scroll_step(task, slot);
        }
        if (*flags & 0x10)
        {
            tick_obj_timer(task + 0x1C, (struct ScriptObj *)slot);
        }
    }
    for (index = 0; index < 6; index++, slot += 0x100)
    {
        flags = (u16 *)(slot + 0xA0);
        if (*flags & 0x200)
        {
            clear_node_bit9((struct OwnerObj *)task, slot);
        }
        if (*flags & 0x1000)
        {
            cmd_part_scan((struct OwnerObj *)task, slot, index);
        }
        if (*flags & 0x20)
        {
            cmd_update_kind(task, slot, index);
        }
        if (*flags & 0x800)
        {
            slot_clear_flag800_if_idle((struct OwnerObj *)task, slot);
        }
        if (*flags & 0x100)
        {
            world_scroll_step(task, slot);
        }
        if (*flags & 0x10)
        {
            tick_obj_timer(task + 0x1C, (struct ScriptObj *)slot);
        }
    }
    for (index = 0; index < 16; index++, slot += 0x100)
    {
        flags = (u16 *)(slot + 0xA0);
        if ((*flags & 0x84) == 0)
        {
            if (*flags & 2)
            {
                cmd_slot_clear_flag2((struct OwnerObj *)task, slot, index);
            }
            if (*flags & 0x20)
            {
                cmd_update_kind(task, slot, index);
            }
            if (*flags & 0x100)
            {
                world_scroll_step(task, slot);
            }
            if (*flags & 0x10)
            {
                tick_obj_timer(task + 0x1C, (struct ScriptObj *)slot);
            }
        }
    }
}

/* Per-frame update of the sub-state of the object in slot `kind` (world slots 0-7, then the fixed
 * slots of gWorkBuf): its sprite is put in mode 1, and while the sprite's animation has played out
 * (animDone) the object's countdown (arg's word at 0x9C) runs. When it ends, slot_apply_anim runs for the slot
 * and the 0x20 bit of arg's flags toggles; the sprite is then held in mode 0. */
void cmd_update_kind(u8 *owner, u8 *arg, u8 kind)
{
    u8 *entry;
    struct Sprite *obj;

    if (kind <= 7)
        entry = (u8 *)gWorld->slots[kind] + 8;
    else
        entry = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + kind - 8);
    obj = *(struct Sprite **)(entry + 8);
    if (obj != NULL)
    {
        if (obj->flags.bits.mode != 1)
            obj->flags.bits.mode = 1;
        if (obj->flags.bits.animDone)
        {
            if (--*(s32 *)(arg + 0x9C) == 0)
            {
                slot_apply_anim(owner, kind);
                *(u16 *)(arg + 0xA0) ^= 0x20;
            }
            obj->flags.bits.mode = 0;
        }
    }
}

#define WORLD_SCROLL_SPEED 0x35C     /* u16, 12.4 fixed point: distance per frame */
#define WORLD_SCROLL_PROGRESS 0x35E  /* u16, 12.4 fixed point: distance so far */

/* One frame of the world map object's straight-line scroll: the distance covered grows by the
 * speed, and the target is put that far along (dx, -dy) from the start; at the end it is put on
 * start + (dx, -dy), the scroll is reset and the task's scroll flags (0x100, 0x400) are cleared. */
void world_scroll_step(u8 *owner, u8 *obj)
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
        set_obj_target((struct MapObj *)(*&gWorld->focus24C), gWorld->scrollStartX + dx,
                       gWorld->scrollStartY - dy);
        world = (u8 *)gWorld;
        *(u16 *)(world + WORLD_SCROLL_PROGRESS) = zero;
        *(u16 *)(world + WORLD_SCROLL_SPEED) = zero;
        *(u16 *)(obj + 0xA0) &= 0xFAFF; /* ~(TASK_FLAG_SCROLL | 0x400) */
    }
}

/*
 * Shakes the world's map object: each frame its target moves by the amplitude
 * along x (or y), the amplitude flips sign every swing, and after the last swing
 * the target is put back to 0,0 and the shake ends.
 */
void world_target_motion(u8 *task)
{
    u8 *state = *(u8 **)(task + 0x2C);
    u8 *ctrl;
    u8 *cur_state;
    s16 dx;
    s16 dy;
    u32 period;

    /* stop == 0 && swings == 0: no shake running */
    if ((state[SHAKE_CTRL] & 0x7F) == 0)
    {
        return;
    }
    if (state[SHAKE_CTRL] & 0x80) /* vertical */
    {
        dx = 0;
        dy = ((struct ShakeAmp *)(state + SHAKE_TIMING))->amplitude;
    }
    else
    {
        dy = 0;
        dx = ((struct ShakeAmp *)(state + SHAKE_TIMING))->amplitude;
    }
    add_obj_target_offset((*&gWorld->focus24C), dx, dy);
    if (--((struct ShakeTimer *)(*(u8 **)(task + 0x2C) + SHAKE_TIMING))->timer == 0)
    {
        ctrl = *(u8 **)(task + 0x2C) + SHAKE_CTRL;
        if (((struct ShakeCtrl *)ctrl)->swings != 0)
        {
            if (--((struct ShakeCtrl *)ctrl)->swings == 0)
            {
                ((struct ShakeCtrl *)(*(u8 **)(task + 0x2C) + SHAKE_CTRL))->stop = 1;
            }
        }
        period = ((struct ShakePeriod *)(*(u8 **)(task + 0x2C) + SHAKE_PERIOD))->period;
        ((struct ShakeTimer *)(*(u8 **)(task + 0x2C) + SHAKE_TIMING))->timer = period;
        ((struct ShakeAmp *)(*(u8 **)(task + 0x2C) + SHAKE_TIMING))->amplitude =
            -((struct ShakeAmp *)(*(u8 **)(task + 0x2C) + SHAKE_TIMING))->amplitude;
    }
    cur_state = *(u8 **)(task + 0x2C);
    /* stopping, and a swing has just ended */
    if (((struct ShakeCtrl *)(cur_state + SHAKE_CTRL))->stop == 1 &&
        ((struct ShakeTimer *)(cur_state + SHAKE_TIMING))->timer ==
            ((struct ShakePeriod *)(cur_state + SHAKE_PERIOD))->period)
    {
        set_obj_target((*&gWorld->focus24C), 0, 0);
        ((struct ShakeCtrl *)(*(u8 **)(task + 0x2C) + SHAKE_CTRL))->stop = 0;
    }
}

/* Advances one move node of the task's state by one step. A node is done when its two
 * position words are equal (returns 0). Flag 8 cancels the pending request in the state's
 * node table. When the node is idle and has a queued move (node + 8), that move is copied
 * into the node's current-move fields and the queue is cleared. Returns 1 while the node
 * is still busy with a move, 0 once it is finished. Offsets are kept as they were found;
 * the node's fields have no struct yet. */
u32 node_step(u8 *task, u8 *node)
{
    u8 *state;
    u8 *entry;
    u32 flags;
    u32 index;
    u32 savedByte;
    s16 i;

    if (*(u32 *)node != *(u32 *)(node + 4))
    {
    done:
        return 0;
    }
    if (*(u16 *)(node + 0xA0) & 8)
    {
        *(u16 *)(*(u8 **)(task + 0x2C) + (node[0xA4] << 8) + 0xA0) &= 0xFFFB;
        *(u16 *)(node + 0xA0) &= 0xFFF7;
    }
    if ((*(u16 *)(node + 0xA0) & ~1) == 0)
    {
        if (*(u32 *)(node + 8) != 0)
        {
            *(u32 *)node = *(u32 *)(node + 8);
            *(u32 *)(node + 4) = *(u32 *)(node + 0xC);
            *(u16 *)(node + 0xA0) = *(u16 *)(node + 0xA2);
            index = node[0xA5];
            node[0xA4] = index;
            *(u32 *)(node + 0x10) = *(u32 *)(node + 0xAC);
            *(u32 *)(node + 0x14) = *(u32 *)(node + 0xB0);
            *(u32 *)(node + 0x98) = *(u32 *)(node + 0xF4);
            *(u32 *)(node + 0x9C) = *(u32 *)(node + 0xF8);
            savedByte = node[0xFC];
            node[0xA6] = savedByte;
            cpu_set(node + 0xB4, node + 0x58, 0x20);
            if ((u8)((*(u8 **)(task + 0x2C))[0x179C] - 1) < 12)
            {
                if ((*(u8 **)(task + 0x2C))[0x179C] - 1 <= 7)
                    entry = ((u8 *)gWorld->slots[(*(u8 **)(task + 0x2C))[0x179C] - 1]) + 8;
                else
                    entry = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) +
                                   ((*(u8 **)(task + 0x2C))[0x179C] - 1) - 8);
                flags = *(u16 *)(node + 0xA0);
                if (*(u32 *)(entry + 0x4C) == 0 || (entry[0x76] & 6) != 4)
                {
                    flags &= ~0x200;
                }
                *(u16 *)(node + 0xA0) = flags;
            }
            *(u32 *)(node + 0xB0) = 0;
            *(u32 *)(node + 0xAC) = 0;
            *(u32 *)(node + 0xC) = 0;
            *(u32 *)(node + 8) = 0;
            *(u32 *)(node + 0xF8) = 0;
            *(u32 *)(node + 0xF4) = 0;
            *(u16 *)(node + 0xA2) = 0;
            node[0xFC] = 0;
            node[0xA5] = 0;
            if (*(u16 *)(node + 0xA0) & 0xE34)
            {
                goto busy;
            }
            goto done;
        }
        *(u16 *)(node + 0xA0) = 0;
    }
    state = *(u8 **)(task + 0x2C);
    if ((u8)(state[0x179C] - 1) < 6)
    {
        node = state + 0x100;
        for (i = 6; i > 0; i--)
        {
            if (*(u16 *)(node + 0xA0) & 1)
            {
                goto busy;
            }
            node += 0x100;
        }
        ((struct {
             u8 lo : 2;
             u8 bit2 : 1;
         } *)&gWorld->flags2BF.byte)
            ->bit2 = 0;
    }
busy:
    return 1;
}

/* Runs one command of a node record. The opcode is the byte at node[0xA7]; the handler's
 * result is returned, and unknown opcodes return 1. */
s8 run_node_command(u8 *owner, u8 *node, u32 *buf)
{
    switch (node[0xA7])
    {
    case 0x00:
        return reset_cursor(owner + 0x1C, (struct ScriptObj *)node);
    case 0x01:
        return restore_obj_word0(owner + 0x1C, (struct ScriptObj *)node);
    case 0x02:
        return set_obj_word0_saved(owner + 0x1C, (struct ScriptObj *)node, buf);
    case 0x03:
        return set_obj_word9c_flag(owner + 0x1C, (struct ScriptObj *)node, buf);
    case 0x04:
        return cmd_reset_slot_node((struct Owner *)owner, (struct ScriptSlot *)node, (struct Cmd *)buf,
                                   (*(u8 **)(owner + 0x2C))[0x179C]);
    case 0x05:
        return cmd_part_flag4((struct OwnerObj *)owner, node, buf);
    case 0x06:
        return cmd_find_part_copy((struct OwnerObj *)owner, (u32 *)node, buf,
                                  (*(u8 **)(owner + 0x2C))[0x179C]);
    case 0x07:
        return cmd_part_shift((struct OwnerObj *)owner, node, buf);
    case 0x09:
        return cmd_reset_obj_part((struct OwnerObj *)owner, node, buf, 0xFF);
    case 0x0A:
        return cmd_owner_part_reset((struct OwnerObj *)owner, node, buf);
    case 0x0B:
        return cmd_owner_part_copy((struct OwnerObj *)owner, (u32 *)node, buf);
    case 0x0C:
        return cmd_owner_set_var((struct OwnerObj *)owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x0D:
        return cmd_slot_set_stream((struct OwnerObj *)owner, node, buf);
    case 0x0E:
        return cmd_slot_restart((struct Owner *)owner, (struct ScriptSlot *)node, (struct Cmd *)buf);
    case 0x0F:
        return cmd_slot_resync_pos((struct OwnerObj *)owner, node, (s16 *)buf);
    case 0x10:
        return cmd_slot_apply_state((struct Owner *)owner, node, (struct SlotActionWaitCmd *)buf);
    case 0x11:
        return cmd_slot_reset_record((struct Owner *)owner, node, (struct SlotRecordCmd *)buf);
    case 0x12:
        return cmd_slot_set_cmd_state((struct Owner *)owner, node, (struct SlotStateCmd *)buf);
    case 0x13:
        return cmd_slot_reload_flagged((struct Owner *)owner, node, (struct SlotReloadCmd *)buf);
    case 0x14:
        return cmd_slot_refresh((struct OwnerObj *)owner, node, (s16 *)buf);
    case 0x15:
        return draw_text_item_raw(owner + 0x1C, *(u8 **)(owner + 0x30), node, (struct TextItemRec *)buf);
    case 0x17:
        return draw_list_item(owner, (u32)(*(u8 **)(owner + 0x30)), (u32)node, buf);
    case 0x16:
        return draw_text_item(owner + 0x1C, *(u8 **)(owner + 0x30), node, buf);
    case 0x18:
        return branch_if_state_bit(owner + 0x1C, (struct ScriptObj *)(*(u8 **)(owner + 0x30)),
                                   (struct BranchState *)node, buf);
    case 0x19:
        return map_rects_cmd(owner + 0x1C, (struct ScriptObj *)(*(u8 **)(owner + 0x30)), node, buf);
    case 0x1A:
        return bump_or_branch_record(owner + 0x1C, (u32 *)(*(u8 **)(owner + 0x30)), (u32 *)node, buf);
    case 0x1F:
        return set_text_window_32(owner + 0x1C, *(u8 **)(owner + 0x30), buf);
    case 0x23:
        return slot_target_cmd(owner + 0x1C, (struct BranchState *)node, buf);
    case 0x24:
        return set_slot_param(owner + 0x1C, node, buf);
    case 0x25:
        return slot_value_cmd(owner + 0x1C, (struct BranchState *)node, buf);
    case 0x26:
        return set_ramp0_if_zero(owner + 0x1C, node, buf);
    case 0x1C:
        return copy_if_slot_bit(owner + 0x1C, (struct ScriptObj *)(*(u8 **)(owner + 0x30)), (u32 *)node, buf);
    case 0x1D:
        return store_if_text_byte(owner + 0x1C, (u32 *)node, buf);
    case 0x1E:
        return set_var_from_text_byte(owner + 0x1C, (struct ScriptObj *)node, (s16 *)buf,
                                      (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x20:
        return ring_release_key((struct Actor *)owner, node, buf);
    case 0x21:
        return cmd_spawn_item(owner, (u32)node, buf);
    case 0x22:
        return ring_find_entry((struct Actor *)owner, (struct CopyNode *)node, buf);
    case 0x27:
        return cur_obj_bbf8(owner + 0x1C, node, buf);
    case 0x28:
        return set_cur_obj_29(owner + 0x1C, node, buf);
    case 0x29:
        return set_cur_obj_26_27(owner + 0x1C, node, buf);
    case 0x2A:
        return apply_obj_mode((u32)(owner + 0x1C), (u32)node, buf);
    case 0x2B:
        return store_obj_byte_to_var(owner + 0x1C, (struct ScriptObj *)node, buf,
                                     (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x2C:
        return cmd_sub_start(owner, node, (struct SubStartCmd *)buf);
    case 0x2D:
        return cmd_sub_start_ext(owner, node, (struct SubStartCmd *)buf);
    case 0x2F:
        return world_state_copy(owner, (struct CopyNode *)node);
    case 0x30:
        return cmd_mode_switch(owner, node, buf);
    case 0x31:
        return update_obj_counters((u32)(owner + 0x1C), (u32)node, buf);
    case 0x32:
        return set_obj_flag(owner + 0x1C, node, buf);
    case 0x33:
        return cmd_store_obj_field(owner + 0x1C, (struct ScriptObj *)node, buf,
                                   (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x34:
        return cmd_reward_or_update((struct OwnerObj *)owner, (u32)node, buf,
                                    (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x35:
        return cmd_read_store(owner + 0x1C, (struct ScriptObj *)node, buf,
                              (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x36:
        return binary_op_and_set_var(owner + 0x1C, node, (struct BinaryOpArgs *)buf,
                                     (u32)(*(u8 **)(owner + 0x2C) + 0x1700), *(u8 **)(owner + 0x2C) + 0x1794,
                                     (u32)(node + 0xA8));
    case 0x37:
        return set_shadow_bits(owner + 0x1C, node, buf);
    case 0x38:
        return set_key_mode_bits(owner + 0x1C, node, (u8 *)buf);
    case 0x39:
        return set_var_from_key_group(owner + 0x1C, (struct ScriptObj *)node, (struct KeyGroupRecord *)buf,
                                      (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x3A:
        return set_var_from_keys(owner + 0x1C, (struct ScriptObj *)node, (struct VarCmd *)buf,
                                 (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x3B:
        return copy_on_key_match_b(owner + 0x1C, (u32 *)node, (struct KeyMatchRecord *)buf);
    case 0x3C:
        return copy_on_key_match_a(owner + 0x1C, (u32 *)node, (struct KeyMatchRecord *)buf);
    case 0x3D:
        return cmd_world_flag_2b4(owner, node, buf);
    case 0x3F:
        return copy_if_cmp_match(owner + 0x1C, (u32 *)node, (struct CmpMatchRecord *)buf);
    case 0x41:
        return random_obj_placement(owner + 0x1C, (struct ScriptObj *)node, (struct VarCmd *)buf,
                                    (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x42:
        return pick_random_entry(owner + 0x1C, (u32 *)node, buf);
    case 0x43:
        return push_obj_entry(owner + 0x1C, (struct ScriptObj *)node, buf);
    case 0x46:
        return set_obj_word_98(owner + 0x1C, (struct ScriptObj *)node, buf);
    case 0x44:
        return pop_obj_entry(owner + 0x1C, (struct ScriptObj *)node);
    case 0x45:
        return counter_step_and_branch(owner + 0x1C, (struct ScriptObj *)node, (struct CounterRec *)buf);
    case 0x47:
        return set_obj_if_cmp(owner + 0x1C, (struct ScriptObj *)node, (struct CmpRecord *)buf);
    case 0x48:
        return dispatch_obj_mode_call(owner + 0x1C, node, buf);
    case 0x49:
        return request_if_idle(owner + 0x1C, node, buf);
    case 0x4A:
        return cmd_set_var_lang(owner + 0x1C, (struct ScriptObj *)node, (struct VarCmd *)buf,
                                (u32)(*(u8 **)(owner + 0x2C) + 0x1700));
    case 0x4D:
        return cmd_restore_word0(owner, node, buf);
    case 0x4E:
        return cmd_copy_if_active((struct Owner *)owner, (u32 *)node, buf);
    case 0x4F:
        return cmd_owner_flag_copy((struct OwnerObj *)owner, (u32 *)node, buf);
    case 0x50:
        return cmd_wait_flag_copy((struct OwnerObj *)owner, (u32 *)node, buf);
    case 0x51:
        return entry_flag_command((struct Owner *)owner, node, (struct Cmd *)buf);
    case 0x52:
        return entry_value_command((struct Owner *)owner, node, buf);
    case 0x53:
        return entry_mode_command(owner, node, (struct Cmd *)buf);
    case 0x54:
        return entry_flag_store((struct Owner *)owner, node, buf);
    case 0x56:
        return owner_entry_cmds_cmd_slot_set_motion((struct Owner *)owner, (struct ScriptSlot *)node,
                                                    (struct Cmd *)buf);
    case 0x57:
        return cmd_slot_set_position((struct Owner *)owner, (u32)node, (struct Cmd *)buf);
    case 0x59:
        return cmd_slot_set_step((struct Owner *)owner, node, buf);
    case 0x5A:
        return cmd_copy_slot_flag((struct Owner *)owner, (u32 *)node, buf);
    case 0x5B:
        return cmd_slot_flag_copy((struct OwnerObj *)owner, (u32 *)node, buf);
    case 0x58:
        return cmd_slot_shift_pos((struct OwnerObj *)owner, node, buf);
    case 0x5C:
        return cmd_slot_set_object_state((struct Owner *)owner, node, (struct SlotStateCmd *)buf);
    case 0x5D:
        return cmd_slot_set_flags((struct Owner *)owner, node, (struct SlotActionCmd *)buf);
    case 0x5E:
        return cmd_slot_set_record_state((struct Owner *)owner, node, (struct Cmd *)buf);
    case 0x5F:
        return cmd_slot_reload_object((struct Owner *)owner, node, (struct Cmd *)buf);
    case 0x60:
        return cmd_slot_mode_owner((struct Owner *)owner, node, (struct Cmd *)buf);
    case 0x61:
        return cmd_slot_mode_cmd((struct Owner *)owner, node, buf);
    case 0x55:
        return cmd_slot_copy_tile((struct Owner *)owner, (struct ScriptSlot *)node, (struct Cmd *)buf);
    case 0x62:
        return cmd_world_flag_2f8(owner, node, buf);
    case 0x63:
        return cmd_flag_op((struct OwnerObj *)owner, (u32 *)node, buf);
    case 0x64:
        return cmd_slot_get_set_var((struct OwnerObj *)owner, node, (s16 *)buf,
                                    *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x65:
        return cmd_set_var_distance((struct Owner *)owner, node, (struct Cmd *)buf,
                                    *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x66:
        return cmd_set_var_from_source((struct Owner *)owner, node, (struct Cmd *)buf,
                                       *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x67:
        return cmd_find_slot_set_var((struct OwnerObj *)owner, node, (s16 *)buf,
                                     *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x68:
        return cmd_set_var_from_slot_field((struct Owner *)owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x69:
        return cmd_slot_set_field((u32)owner, (u32)node, buf);
    case 0x6A:
        return cmd_slot_link_list((u32)owner, (u32)node, buf);
    case 0x6B:
        return slot_cmds_cmd_slot_set_motion((u32)owner, (u32)node, buf);
    case 0x6C:
        return cmd_effect_mode(owner, node, buf);
    case 0x6D:
        return world_cmds_cmd_world_mode(owner, node, buf);
    case 0x6E:
        return cmd_swap_slots(owner, node, buf);
    case 0x6F:
        return cmd_key_word(owner, node, buf);
    case 0x71:
        return cmd_slot_spawn_a((struct Owner *)owner, (struct ScriptThread *)node, buf);
    case 0x72:
        return cmd_slot_spawn_b((struct Owner *)owner, (struct ScriptThread *)node, buf);
    case 0x73:
        return cmd_obj_chain((struct OwnerObj *)owner, node, buf);
    case 0x74:
        return cmd_call_cf0(owner, node, buf);
    case 0x75:
        return obj_slot_set_fields((struct OwnerObj *)owner, node, buf);
    case 0x76:
        return cmd_slot_set_fields((struct OwnerObj *)owner, node, buf);
    case 0x77:
        return cmd_slot_release((u32)owner, (struct ScriptThread *)node, buf);
    case 0x78:
        return cmd_slot_move_step((u32)owner, (struct ScriptThread *)node, buf);
    case 0x79:
        return cmd_slot_flag_20(owner, node, buf);
    case 0x7A:
        return cmd_slot_set_bits((u32)owner, (u32)node, buf);
    case 0x7B:
        return cmd_call_ca04(owner, node, buf);
    case 0x7C:
        return buf_obj_call_if_state(owner, node, buf);
    case 0x7D:
        return cmd_slot_ring_pos(owner, node, buf);
    case 0x7E:
        return cmd_slot_copy_pos(owner, node, buf);
    case 0x7F:
        return cmd_slot_offset_row(owner, node, buf);
    case 0x80:
        return cmd_slot_set_bit_pair((u32)owner, node, buf);
    case 0x81:
        return cmd_world_bits318(owner, node, buf);
    case 0x82:
        return cmd_obj_flags(owner, (struct ObjFlags *)node, buf);
    case 0x83:
        return cmd_effect_set(owner, node, buf);
    case 0x84:
        return cmd_world_set_byte350(owner, node, buf);
    case 0x85:
        return cmd_world_slot((u32)owner, (u32)node, buf);
    case 0x86:
        return cmd_slot_table((u32)owner, (u32)node, buf);
    case 0x87:
        return busy_state_copy(owner, (struct CopyNode *)node);
    case 0x88:
        return cmd_noop(owner, node, buf);
    case 0x89:
        return cmd_slot_start_table(owner, node, buf);
    case 0x8A:
        effect_spawn_at(buf[0], buf[1], buf[2], buf[3], NULL);
        return 1;
    case 0x8B:
        return cmd_slot_place(owner, node, buf);
    case 0x8C:
        return slot_follow_source((struct Owner *)owner, node, buf);
    case 0x8D:
        ((u16 *)gWorld->oldEffect)[3] = buf[0];
        return 1;
    case 0x8E:
        return cmd_set_ctx_fields((struct Owner *)owner, node, buf);
    case 0x8F:
        return owner_state_set((struct Owner *)owner, node);
    case 0x90:
        return owner_state_copy((struct Owner *)owner, (struct CopyNode *)node);
    case 0x91:
        return cmd_world_scroll((u32)owner, node, buf);
    case 0x92:
        return cmd_set_scroll((u32)owner, node, buf);
    case 0x93:
        return cmd_flags_show((u32)owner, (u32)node, buf);
    case 0x94:
        return list_slot_ops_cmd_world_mode((u32)owner, (u32)node, buf);
    }
    return 1;
}

struct FlagBit0At79
{
    u8 filler0[0x79];
    u8 bit0 : 1;
    u8 hi7 : 7;
};

struct FlagBit7At110
{
    u8 filler0[0x110];
    u8 lo7 : 7;
    u8 bit7 : 1;
};

#define WORLD_SLOT_ENTRY(idx) ((struct Entry *)((u8 *)gWorld->slots[idx] + 8))
#define WORK_SLOT_ENTRY(idx) ((struct Entry *)((struct WorkSlot *)(gWorkBuf + 0x980) + (idx) - 8))

/* Script arguments for a fixed-point value: either a whole number, or ARG_FRACTION | n for n/16. */
#define ARG_FRACTION 0x40
#define ARG_FRACTION_MASK 0xF

/* Runs one reset command on a script node: stores the node's own slot number in its slot record,
 * then resets the slot's parameters from the command's kind (0-1 reset from the node's current
 * value and store the new one, 2-3 reset to the command value, 4-7 pick the _a or _b reset by
 * the record's flag). Returns 1 while the node's bit 2 is clear (the reset is not pending). */
u32 cmd_reset_slot_node(struct Owner *owner, struct ScriptSlot *node, struct Cmd *cmd, u8 sub)
{
    u16 resetMode;
    u8 *slot;

    slot = (u8 *)owner->unk2C + (cmd->unk4 << 8) + 0x700;
    resetMode = 1;
    ((struct ScriptSlotNibbles *)((u8 *)owner->unk2C + (cmd->unk4 << 8) + 0x700))->ownSlot = cmd->unk4;
    if ((cmd->unk0 & 1) != 0)
    {
        node->unkA0 |= 4;
        resetMode = 9;
    }
    switch (cmd->unk0)
    {
    case 0:
    case 1:
        reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, *(u32 *)node, cmd->unk8, resetMode,
                           sub);
        *(u32 *)node = cmd->unk8;
        break;
    case 2:
    case 3:
        reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, cmd->unk8, 0, resetMode, sub);
        break;
    case 4:
    case 5:
        if (((slot[0xA0] ^ 1) & 1) != 0)
            reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, *(u32 *)node, cmd->unk8,
                               resetMode, sub);
        else
            reset_obj_params_a((u8 *)owner + 0x1C, (struct ScriptObj *)slot, *(u32 *)node, cmd->unk8,
                               resetMode, sub);
        *(u32 *)node = cmd->unk8;
        break;
    case 6:
    case 7:
        if (((slot[0xA0] ^ 1) & 1) != 0)
            reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, cmd->unk8, 0, resetMode, sub);
        else
            reset_obj_params_a((u8 *)owner + 0x1C, (struct ScriptObj *)slot, cmd->unk8, 0, resetMode, sub);
        break;
    }
    return !(node->unkA0 & 4);
}

/* Script command 0x4E: reads a condition; for 0, the flag is 1 when the owner's slot is in use
 * (unkC6 or both flag7F7 and flag80 set) and the object in it has a nonzero unk21, else 0. If the
 * flag equals the next argument, the one after that is copied into *dst. Returns 1. */
u32 cmd_copy_if_active(struct Owner *owner, u32 *dst, u32 *args)
{
    u8 slotIdx;
    struct Slot *slot;
    u8 *entry;
    u32 cond;
    u32 active;
    u32 cmp;
    if (owner->unk2C->slotCode <= 6)
        slotIdx = owner->unk2C->slotCode - 1;
    else
        slotIdx = owner->unk2C->slotCode - 7;
    cond = *args++;
    if (cond == 0)
    {
        slot = (struct Slot *)gWorld->slots[slotIdx];
        entry = (u8 *)slot + 8;
        active = 0;
        if (slot->unkC6 != 0 || (slot->flag7F7 & slot->flag80) != 0)
        {
            if (((struct Entry *)entry)->obj8->anim != 0)
                active = 1;
        }
        cmp = active;
    }
    if (cmp == *args)
        *dst = args[1];
    return 1;
}

/* Script command on the running script's own slot: cmd[0] >> 1 picks what to set, bit 0 is the
 * on/off value. 0: show the sprite again (re-run its current action, keeping status bit 4) or
 * take it off the active list; 1: clear (on) or set (off) the entry's flag bit at +0x79;
 * 2: the slot's flag bit 7 at +0x110. */
u32 entry_flag_command(struct Owner *owner, void *unused, struct Cmd *cmd)
{
    u8 idx;
    u32 arg;

    idx = owner->unk2C->slotCode <= 6 ? owner->unk2C->slotCode - 1 : owner->unk2C->slotCode - 7;
    arg = cmd->unk0;
    switch ((s32)arg >> 1)
    {
    case 0:
        if ((arg & 1) != 0)
        {
            struct Entry *entry;
            u32 keepBit4;

            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            keepBit4 = ((u32)entry->obj8->flags.byte << 27) >> 31;
            sprite_set_action((struct Actor *)entry, entry->obj8->anim, 0, 0);
            ((struct StatusBits *)&entry->obj8->flags.byte)->bit4 = keepBit4;
        }
        else
        {
            struct Entry *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            obj_detach_active(entry->obj8);
        }
        break;
    case 1:
    {
        struct Entry *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ENTRY(idx);
        else
            entry = WORK_SLOT_ENTRY(idx);
        ((struct FlagBit0At79 *)entry)->bit0 = (cmd->unk0 & 1) ^ 1;
    }
    break;
    case 2:
        ((struct FlagBit7At110 *)gWorld->slots[idx])->bit7 = arg & 1;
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
u32 entry_value_command(struct Owner *owner, void *unused, u32 *args)
{
    u8 idx;
    s32 op;
    u32 value;

    idx = owner->unk2C->slotCode <= 6 ? owner->unk2C->slotCode - 1 : owner->unk2C->slotCode - 7;
    op = *args++;
    switch (op)
    {
    case 1:
    {
        struct Entry *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ENTRY(idx);
        else
            entry = WORK_SLOT_ENTRY(idx);
        if (entry->obj8 != NULL)
        {
            value = *args;
            if (value & ARG_FRACTION)
                value &= ARG_FRACTION_MASK;
            else
                value <<= 4;
            entry->obj8->animSpeed = value;
        }
        break;
    }
    case 0:
        if ((*args & ARG_FRACTION) != 0)
        {
            struct Entry *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            entry->unk90 = (*args & ARG_FRACTION_MASK) << 4;
        }
        else
        {
            struct Entry *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            entry->unk90 = *args << 8;
        }
        break;
    case 2:
    {
        struct Sprite *obj;
        struct Entry *entry;

        if (idx <= 0xF)
        {
            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            obj = entry->obj8;
        }
        else if (idx == 0x10)
        {
            entry = (struct Entry *)gWorld->obj278;
            obj = entry->obj8;
        }
        else if (idx <= 0x12)
        {
            entry = (struct Entry *)gWorld->slotObjs[idx - 0x11];
            obj = entry->obj8;
        }
        else if (idx == 0x13)
        {
            obj = (struct Sprite *)gWorld->marker368;
        }
        else
        {
            obj = NULL;
        }
        if (obj != NULL)
        {
            value = *args & 3;
            ((struct ObjBits1F *)obj)->a = value;
            ((struct ObjBits1F *)obj)->b = value;
            ((struct ObjBits1F *)obj)->c = value;
        }
        break;
    }
    case 3:
        slot_set_bias(owner, idx, (s8)*args);
        break;
    case 4:
    {
        struct Entry *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ENTRY(idx);
        else
            entry = WORK_SLOT_ENTRY(idx);
        entry->unk74 = (s32)*args > 1 ? 1 : (*args == 1 ? 0 : -1);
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
            struct Entry *entry;
            u32 keepBit4;

            if (cmd->unk4 <= 7)
                entry = WORLD_SLOT_ENTRY(cmd->unk4);
            else
                entry = WORK_SLOT_ENTRY(cmd->unk4);
            keepBit4 = ((u32)entry->obj8->flags.byte << 27) >> 31;
            sprite_set_action((struct Actor *)entry, entry->obj8->anim, 0, 0);
            ((struct StatusBits *)&entry->obj8->flags.byte)->bit4 = keepBit4;
        }
        else
        {
            struct Entry *entry;

            if (cmd->unk4 <= 7)
                entry = WORLD_SLOT_ENTRY(cmd->unk4);
            else
                entry = WORK_SLOT_ENTRY(cmd->unk4);
            obj_detach_active(entry->obj8);
        }
        break;
    case 1:
    {
        struct Entry *entry;

        if (cmd->unk4 <= 7)
            entry = WORLD_SLOT_ENTRY(cmd->unk4);
        else
            entry = WORK_SLOT_ENTRY(cmd->unk4);
        ((struct FlagBit0At79 *)entry)->bit0 = (cmd->unk0 & 1) ^ 1;
    }
    break;
    case 2:
        ((struct FlagBit7At110 *)gWorld->slots[cmd->unk4])->bit7 = arg & 1;
        break;
    }
    return 1;
}
