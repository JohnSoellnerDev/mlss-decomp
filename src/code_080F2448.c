#include "global.h"
#include "ram_routines.h"

extern u8 *gEffectState;
extern u8 *gUnk_03000FC0;
extern u8 *gWorld;
extern u8 *gWorkBuf;
extern const u8 gDefaultTaskDesc[];
extern const u8 gSlotTableTag[];
extern const u8 gObjTaskHandler[];
extern const u8 gOwnerStateTag[];
extern u32 gTextExtraFlagPtrs[];
extern u32 gTextCountPtrs[];
extern u32 gTextKindPtrs[];
extern u32 gTextModePtrs[];
extern u32 gTextHalfPtrs[];
extern u8 *gMemRoutines;

void task_insert(void *node, u8 kind, u32 data);
void task_remove(void *node, u32 kind);
u32 flag_2b5_bit3(void *obj);
u32 obj_flags_2b5_07_set(void *obj);
u32 obj_has_pending_bits(void *obj);
void reset_obj_params_b(u8 *dst, u8 *obj, u32 a, u32 b, u32 c, u32 d);
void obj_finish_move_step(void *obj);
void obj_stop_motion(void *obj);
u32 step_effect_slot(u8 *owner, u8 *arg, u8 *obj);
u32 obj_command_dispatch(u8 *owner, u8 *arg, u8 *obj, u32 *buf);
void decode_stream_run(u8 *rec, u32 *buf, u8 *block, u8 *p3, u8 *p4, u32 advanced);
void slot_apply_anim(u8 *owner, u32 kind);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
void ensure_code_entry(u32 code);
void release_obj_parts(u8 *p, u32 n);
void heap_free(void *p);
void heap_free_b(void *p);
void obj_setup_load(void *obj, u32 code);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_entry_update(void *obj);
void cpu_set(const void *src, void *dst, u32 ctl);
void set_obj_target(u32 item, s32 a, s32 b);
void cmd_update_kind(u8 *owner, u8 *arg, u8 kind);
void cmd_part_scan(u8 *owner, u8 *node, u32 idx);
void cmd_slot_clear_flag2(u8 *owner, u8 *node, u32 idx);
void clear_node_bit9(u8 *owner, u8 *node);
void slot_clear_flag800_if_idle(u8 *owner, u8 *node);
void tick_obj_timer(void *timer, void *state);
void world_scroll_step(u8 *owner, u8 *obj);
u32 cmd_reset_obj_part(u8 *obj, u8 *state, u32 *params, u8 idx);
void alloc_code_entry(u32 code);
u32 create_obj_de4(u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);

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

struct ObjFlags12
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
} __attribute__((packed));

/* Script command: sets bit 0 of the global flags byte (gEffectState + 0x55A) to the low bit of args[0]. Returns 1. */
u32 cmd_set_global_flag(u32 unused0, u32 unused1, u8 *args)
{
    u8 *flags = gEffectState + 0x55A;
    register u8 mask asm("r0") = 1;
    u32 bit = mask & *args;
    u32 old = *flags;
    register s32 value asm("r0") = ~1;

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
        obj_finish_move_step(obj);
    }
    if (*flags & 0x40)
    {
        obj_stop_motion(*slot);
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
u32 unknown_thumb_080f2570(u32 unused, u8 *obj)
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
void sub_080F25D0(u8 *owner, u8 *state)
{
    if (*(u32 *)(state + 8) != 0 && ((state[0xA0] ^ 1) & 1))
    {
        reset_obj_params_b(owner + 0x1C, state, *(u32 *)(state + 8), *(u32 *)(state + 0xC),
                           *(u16 *)(state + 0xA2), state[0xA5]);
    }
}

/* Toggles the thread's flag 0x40 (its flags are at 0xA0) unless flag_2b5_bit3 holds for obj. */
void sub_080F2610(u32 unused, u8 *obj, u8 *thread)
{
    if ((u8)flag_2b5_bit3(obj) == 0)
    {
        *(u16 *)(thread + 0xA0) ^= 0x40;
    }
}

/* Toggles the thread's flag 0x02 (its flags are at 0xA0) unless obj_flags_2b5_07_set holds for obj. */
void sub_080F2634(u32 unused, u8 *obj, u8 *thread)
{
    if ((u8)obj_flags_2b5_07_set(obj) == 0)
    {
        *(u16 *)(thread + 0xA0) ^= 2;
    }
}

/* Flips the thread's flag 0x100 (its flags are at 0xA0) once the owner's pending-bit list is empty. */
void sub_080F2658(u8 *owner, u32 unused, u8 *thread)
{
    if ((u8)obj_has_pending_bits(*(void **)(owner + 0x14)) == 0)
    {
        *(u16 *)(thread + 0xA0) ^= 0x100;
    }
}

/* Runs one script thread (its flags at 0xA0, bit 0 = running). When it is running, steps it and,
 * while it isn't done, decodes its next record and dispatches the command. Returns 0 when the
 * thread isn't running, 1 otherwise (also when a command yields, dispatch returns 0). */
u32 sub_080F2680(u8 *owner, u8 *arg, u8 *thread)
{
    u32 cmdArgs[13];
    u8 done;

    if (((thread[0xA0] ^ 1) & 1) != 0)
    {
        return 0;
    }
    done = step_effect_slot(owner, arg, thread);
    while (done == 0)
    {
        decode_stream_run(thread, cmdArgs, gUnk_03000FC0, gEffectState + 0x4B0, gUnk_03000FC0 + 0x38C, done);
        if ((u8)obj_command_dispatch(owner, arg, thread, cmdArgs) == 0)
        {
            return 1;
        }
        done = step_effect_slot(owner, arg, thread);
    }
    return 1;
}

void sub_080F26F4(u8 *task, u32 flags)
{
    // Clears the task's description to the default one, then unlinks it from the task list
    // (flags bit 0 also frees it).
    *(const u8 **)(task + 0x18) = gDefaultTaskDesc;
    task_remove(task, flags);
}

/* Inserts obj into the task list with priority kind and data, then sets its description (+0x18) to the default task desc. */
u8 *sub_080F2708(u8 *obj, u8 kind, u32 data)
{
    task_insert(obj, kind, data);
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
        *(u32 *)slot = create_obj_de4(0, none, 1, none, none, none, none);
        i--;
        slot += 0x10;
    }
    return out;
}

/* The sprite of a slot table entry (create_obj_de4 in init_obj_slot_table). */
struct SlotSprite
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10[0x16 - 0x10];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 flags1F;
};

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

struct FlagPairs
{
    u8 b01 : 2;
    u8 b23 : 2;
    u8 b45 : 2;
    u8 b67 : 2;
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
            if ((sprite->unk16 | ((((u32)sprite->unk1E << 28) >> 16) + 0x1000)) != 0x8004)
            {
                obj_setup_load(sprite, 0x8004);
            }
            obj_load_record(sprite, record, -1, 0, 0);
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
            sprite_entry_update(sprite);
            return slot;
        }
    }
    return 0xFF;
}

/* Sets up an object task (the counterpart of free_task_state): inserts it into the task list, gives
   it gObjTaskHandler and a zeroed 0x17A0-byte state block, points the text tables at
   gUnk_03000FC0 + 0x55C at their second set and clears its two object parts and its slot table. */
struct ObjTask *owner_init_state(struct ObjTask *task, u8 prio, u32 data)
{
    u8 *state;
    u32 size;
    u32 *part;
    u8 *text;
    s16 i;

    task_insert(task, prio, data);
    task->handler = gObjTaskHandler;
    size = 0x17A0;
    state = heap_alloc_raw(1, size, gOwnerStateTag);
    task->state = state;
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, state, size);
    text = gUnk_03000FC0;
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
   and its state block, points the text tables at gUnk_03000FC0 + 0x55C back at their first set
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
            release_obj_parts((u8 *)*part, 3);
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
    text = gUnk_03000FC0;
    *(u32 *)(text + 0x55C) = gTextExtraFlagPtrs[0];
    *(u32 *)(text + 0x560) = gTextCountPtrs[0];
    *(u32 *)(text + 0x564) = gTextKindPtrs[0];
    *(u32 *)(text + 0x568) = gTextModePtrs[0];
    *(u32 *)(text + 0x56C) = gTextHalfPtrs[0];
    task_remove(task, kind);
}

void cmd_node_stream(u8 *task, u8 *node);
u8 text_layer_step(u8 *owner);
void slot_pos_offset(u8 *obj, s32 idx, s32 *x, s32 *y, s32 z);
void obj_detach_active(void *obj);

/* Inline copies of slot_countdown and update_slot_bounds (code_080E9020.c): a slot table's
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
    entry = (u8 *)(u32)*(u16 *)(entry + 6);
    sum += (u32)entry;
    obj[1] = sum;
    obj[7] = 0x7FFF - sum;
}

void task_tick_objects(u8 *task);
void world_target_motion(u8 *task);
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
        cmd_node_stream(task, scene);
    *visited = *visited + 1;
    scene += 0x100;
    nodeEnd = *(u8 **)(task + 0x2C) + 0x700;
    while (scene != nodeEnd)
    {
        if ((*(u16 *)(scene + 0xA0) & 0x1E34) == 0)
        {
            *(u32 *)(*(u8 **)(task + 0x2C) + 0x177C) = ((struct { u8 filler0[0xFD]; u8 slot : 4; } *)scene)->slot;
            cmd_node_stream(task, scene);
        }
        scene += 0x100;
        *visited = *visited + 1;
    }
    nodeEnd = *(u8 **)(task + 0x2C) + 0x1700;
    while (scene != nodeEnd)
    {
        if ((*(u16 *)(scene + 0xA0) & 0x436) == 0)
        {
            *(u32 *)(*(u8 **)(task + 0x2C) + 0x178C) = ((struct { u8 filler0[0xFD]; u8 slot : 4; } *)scene)->slot;
            cmd_node_stream(task, scene);
        }
        scene += 0x100;
        *visited = *visited + 1;
    }
    world_target_motion(task);
    if (*(*(u8 **)(*(u8 **)(task + 0x30) + 4) + 0x1B2) != 0)
        *(*(u8 **)(*(u8 **)(task + 0x30) + 4) + 0x1B2) = text_layer_step(*(u8 **)(task + 0x30));
    i = 0;
    hudEntry = **(u8 ***)(task + 0x28);
    do
    {
        if (slot_countdown_inline(*(u8 ***)(task + 0x28), i) != 0)
        {
            if (hudEntry[0xE] != 0)
            {
                slot_pos_offset(task, hudEntry[0xC], &x, &y, 0);
                if (hudEntry[0xC] <= 7)
                    slotObj = ((struct { u8 filler0[0x58]; u8 *slots[8]; } *)gWorld)->slots[hudEntry[0xC]] + 8;
                else
                    slotObj = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + hudEntry[0xC] - 8);
                y -= *(s8 *)(slotObj + 0xC5);
                ((struct { u8 filler0[8]; u16 offsetX; u16 offsetY; } *)hudEntry)->offsetX = x;
                ((struct { u8 filler0[8]; u16 offsetX; u16 offsetY; } *)hudEntry)->offsetY = y;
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
        cmd_reset_obj_part(task, *(u8 **)(task + 0x2C), params, slot);
        *(u32 *)(part + 8) = retStart;
        *(u32 *)(part + 0xC) = retCursor;
        *(u16 *)(part + 0xA2) = retFlags;
        part[0xA5] = retKey;
    }
    else
    {
        cmd_reset_obj_part(task, *(u8 **)(task + 0x2C), params, slot);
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
            slot_clear_flag800_if_idle(task, slot);
        }
        if (*flags & 0x200)
        {
            clear_node_bit9(task, slot);
        }
        if (*flags & 0x100)
        {
            world_scroll_step(task, slot);
        }
        if (*flags & 0x10)
        {
            tick_obj_timer(task + 0x1C, slot);
        }
    }
    for (index = 0; index < 6; index++, slot += 0x100)
    {
        flags = (u16 *)(slot + 0xA0);
        if (*flags & 0x200)
        {
            clear_node_bit9(task, slot);
        }
        if (*flags & 0x1000)
        {
            cmd_part_scan(task, slot, (u8)index);
        }
        if (*flags & 0x20)
        {
            cmd_update_kind(task, slot, (u8)index);
        }
        if (*flags & 0x800)
        {
            slot_clear_flag800_if_idle(task, slot);
        }
        if (*flags & 0x100)
        {
            world_scroll_step(task, slot);
        }
        if (*flags & 0x10)
        {
            tick_obj_timer(task + 0x1C, slot);
        }
    }
    for (index = 0; index < 16; index++, slot += 0x100)
    {
        flags = (u16 *)(slot + 0xA0);
        if ((*flags & 0x84) == 0)
        {
            if (*flags & 2)
            {
                cmd_slot_clear_flag2(task, slot, (u8)index);
            }
            if (*flags & 0x20)
            {
                cmd_update_kind(task, slot, (u8)index);
            }
            if (*flags & 0x100)
            {
                world_scroll_step(task, slot);
            }
            if (*flags & 0x10)
            {
                tick_obj_timer(task + 0x1C, slot);
            }
        }
    }
}

/* Per-frame update of the sub-state of the object in slot `kind` (world slots 0-7, then the fixed
 * slots of gWorkBuf): its sprite is put in mode 1, and while the sprite's bit 3 is set the
 * object's countdown (arg's word at 0x9C) runs. When it ends, slot_apply_anim runs for the slot
 * and the 0x20 bit of arg's flags toggles; the sprite is then held in mode 0. */
void cmd_update_kind(u8 *owner, u8 *arg, u8 kind)
{
    u8 *entry;
    u8 *obj;

    if (kind <= 7)
        entry = ((struct { u8 filler0[0x58]; u8 *slots[8]; } *)gWorld)->slots[kind] + 8;
    else
        entry = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + kind - 8);
    obj = *(u8 **)(entry + 8);
    if (obj != 0)
    {
        struct ObjFlags12 *flags = (struct ObjFlags12 *)(obj + 0x12);

        if (flags->mode != 1)
            flags->mode = 1;
        if (flags->bit3)
        {
            if (--*(s32 *)(arg + 0x9C) == 0)
            {
                slot_apply_anim(owner, kind);
                *(u16 *)(arg + 0xA0) ^= 0x20;
            }
            flags->mode = 0;
        }
    }
}

/* Straight-line scroll of the world's map object, in gWorld. */
#define WORLD_MAP_OBJ 0x24C          /* u32: the map object that is scrolled (and shaken) */
#define WORLD_SCROLL_START_X 0x354   /* s16: where the scroll starts */
#define WORLD_SCROLL_START_Y 0x356   /* s16 (y grows the other way: the target is start - dy) */
#define WORLD_SCROLL_DX 0x358        /* s16: the whole move */
#define WORLD_SCROLL_DY 0x35A        /* s16 */
#define WORLD_SCROLL_SPEED 0x35C     /* u16, 12.4 fixed point: distance per frame */
#define WORLD_SCROLL_PROGRESS 0x35E  /* u16, 12.4 fixed point: distance so far */

/* Task flags at obj + 0xA0: 0x100 runs world_scroll_step every frame. */
#define TASK_FLAG_SCROLL 0x100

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

    dx = *(s16 *)(gWorld + WORLD_SCROLL_DX);
    dy = *(s16 *)(gWorld + WORLD_SCROLL_DY);
    progress = gWorld + WORLD_SCROLL_PROGRESS;
    sum = *(u16 *)progress + *(u16 *)(gWorld + WORLD_SCROLL_SPEED);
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
        mapObj = *(u32 *)(gWorld + WORLD_MAP_OBJ);
        x = *(s16 *)(gWorld + WORLD_SCROLL_START_X) + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * dist, length);
        y = *(s16 *)(gWorld + WORLD_SCROLL_START_Y) - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * dist, length);
        set_obj_target(mapObj, x, y);
    }
    else
    {
        set_obj_target(*(u32 *)(gWorld + WORLD_MAP_OBJ), *(s16 *)(gWorld + WORLD_SCROLL_START_X) + dx,
                       *(s16 *)(gWorld + WORLD_SCROLL_START_Y) - dy);
        world = gWorld;
        *(u16 *)(world + WORLD_SCROLL_PROGRESS) = zero;
        *(u16 *)(world + WORLD_SCROLL_SPEED) = zero;
        *(u16 *)(obj + 0xA0) &= 0xFAFF; /* ~(TASK_FLAG_SCROLL | 0x400) */
    }
}

#include "world_shake.h"

void add_obj_target_offset(u32 item, s32 a, s32 b);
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
    add_obj_target_offset(*(u32 *)(gWorld + WORLD_MAP_OBJ), dx, dy);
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
        ((struct ShakeAmp *)(*(u8 **)(task + 0x2C) + SHAKE_TIMING))->amplitude = -((struct ShakeAmp *)(*(u8 **)(task + 0x2C) + SHAKE_TIMING))->amplitude;
    }
    cur_state = *(u8 **)(task + 0x2C);
    /* stopping, and a swing has just ended */
    if (((struct ShakeCtrl *)(cur_state + SHAKE_CTRL))->stop == 1
        && ((struct ShakeTimer *)(cur_state + SHAKE_TIMING))->timer == ((struct ShakePeriod *)(cur_state + SHAKE_PERIOD))->period)
    {
        set_obj_target(*(u32 *)(gWorld + WORLD_MAP_OBJ), 0, 0);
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
                    entry = ((struct { u8 filler0[0x58]; u8 *slots[8]; } *)gWorld)->slots[(*(u8 **)(task + 0x2C))[0x179C] - 1] + 8;
                else
                    entry = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + ((*(u8 **)(task + 0x2C))[0x179C] - 1) - 8);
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
        ((struct { u8 lo : 2; u8 bit2 : 1; } *)(gWorld + 0x2BF))->bit2 = 0;
    }
busy:
    return 1;
}

/* Node command handlers run by run_node_command */
u32 reset_cursor();
u32 restore_obj_word0();
u32 set_obj_word0_saved();
u32 set_obj_word9c_flag();
u32 cmd_reset_slot_node();
u32 cmd_part_flag4();
u32 cmd_find_part_copy();
u32 cmd_part_shift();
u32 cmd_owner_part_reset();
u32 cmd_owner_part_copy();
u32 cmd_owner_set_var();
u32 cmd_slot_set_stream();
u32 cmd_slot_restart();
u32 cmd_slot_resync_pos();
u32 cmd_slot_apply_state();
u32 cmd_slot_reset_record();
u32 cmd_slot_set_cmd_state();
u32 cmd_slot_reload_flagged();
u32 cmd_slot_refresh();
u32 draw_text_item_raw();
u32 draw_list_item();
u32 draw_text_item();
u32 branch_if_state_bit();
u32 map_rects_cmd();
u32 bump_or_branch_record();
u32 set_text_window_32();
u32 slot_target_cmd();
u32 set_slot_param();
u32 slot_value_cmd();
u32 set_ramp0_if_zero();
u32 copy_if_slot_bit();
u32 store_if_text_byte();
u32 set_var_from_text_byte();
u32 ring_release_key();
u32 cmd_spawn_item();
u32 ring_find_entry();
u32 cur_obj_bbf8();
u32 set_cur_obj_29();
u32 set_cur_obj_26_27();
u32 apply_obj_mode();
u32 store_obj_byte_to_var();
u32 cmd_sub_start();
u32 cmd_sub_start_ext();
u32 world_state_copy();
u32 cmd_mode_switch();
u32 update_obj_counters();
u32 set_obj_flag();
u32 cmd_store_obj_field();
u32 cmd_reward_or_update();
u32 cmd_read_store();
u32 binary_op_and_set_var();
u32 set_shadow_bits();
u32 set_key_mode_bits();
u32 set_var_from_key_group();
u32 set_var_from_keys();
u32 copy_on_key_match_b();
u32 copy_on_key_match_a();
u32 cmd_world_flag_2b4();
u32 copy_if_cmp_match();
u32 random_obj_placement();
u32 pick_random_entry();
u32 push_obj_entry();
u32 set_obj_word_98();
u32 pop_obj_entry();
u32 counter_step_and_branch();
u32 set_obj_if_cmp();
u32 dispatch_obj_mode_call();
u32 request_if_idle();
u32 cmd_set_var_lang();
u32 cmd_restore_word0();
u32 cmd_copy_if_active();
u32 cmd_owner_flag_copy();
u32 cmd_wait_flag_copy();
u32 entry_flag_command();
u32 entry_value_command();
u32 entry_mode_command();
u32 entry_flag_store();
u32 owner_entry_cmds_cmd_slot_set_motion();
u32 cmd_slot_set_position();
u32 cmd_slot_set_step();
u32 cmd_copy_slot_flag();
u32 cmd_slot_flag_copy();
u32 cmd_slot_shift_pos();
u32 cmd_slot_set_object_state();
u32 cmd_slot_set_flags();
u32 cmd_slot_set_record_state();
u32 cmd_slot_reload_object();
u32 cmd_slot_mode_owner();
u32 cmd_slot_mode_cmd();
u32 cmd_slot_copy_tile();
u32 cmd_world_flag_2f8();
u32 cmd_flag_op();
u32 cmd_slot_get_set_var();
u32 cmd_set_var_distance();
u32 cmd_set_var_from_source();
u32 cmd_find_slot_set_var();
u32 cmd_set_var_from_slot_field();
u32 cmd_slot_set_field();
u32 cmd_slot_link_list();
u32 slot_cmds_cmd_slot_set_motion();
u32 cmd_effect_mode();
u32 world_cmds_cmd_world_mode();
u32 cmd_swap_slots();
u32 cmd_key_word();
u32 cmd_slot_spawn_a();
u32 cmd_slot_spawn_b();
u32 cmd_obj_chain();
u32 cmd_call_cf0();
u32 obj_slot_set_fields();
u32 cmd_slot_set_fields();
u32 cmd_slot_release();
u32 cmd_slot_move_step();
u32 cmd_slot_flag_20();
u32 cmd_slot_set_bits();
u32 cmd_call_ca04();
u32 buf_obj_call_if_state();
u32 cmd_slot_ring_pos();
u32 cmd_slot_copy_pos();
u32 cmd_slot_offset_row();
u32 cmd_slot_set_bit_pair();
u32 cmd_world_bits318();
u32 cmd_obj_flags();
u32 cmd_effect_set();
u32 cmd_world_set_byte350();
u32 cmd_world_slot();
u32 cmd_slot_table();
u32 busy_state_copy();
u32 cmd_noop();
u32 cmd_slot_start_table();
void effect_spawn_at();
u32 cmd_slot_place();
u32 slot_follow_source();
u32 cmd_set_ctx_fields();
u32 owner_state_set();
u32 owner_state_copy();
u32 cmd_world_scroll();
u32 cmd_set_scroll();
u32 cmd_flags_show();
u32 list_slot_ops_cmd_world_mode();

/* Runs one command of a node record. The opcode is the byte at node[0xA7]; the handler's
 * result is returned, and unknown opcodes return 1. */
s8 run_node_command(u8 *owner, u8 *node, u32 *buf)
{
    switch (node[0xA7])
    {
    case 0x00: return reset_cursor(owner + 0x1C, node);
    case 0x01: return restore_obj_word0(owner + 0x1C, node);
    case 0x02: return set_obj_word0_saved(owner + 0x1C, node, buf);
    case 0x03: return set_obj_word9c_flag(owner + 0x1C, node, buf);
    case 0x04: return cmd_reset_slot_node(owner, node, buf, (*(u8 **)(owner + 0x2C))[0x179C]);
    case 0x05: return cmd_part_flag4(owner, node, buf);
    case 0x06: return cmd_find_part_copy(owner, node, buf, (*(u8 **)(owner + 0x2C))[0x179C]);
    case 0x07: return cmd_part_shift(owner, node, buf);
    case 0x09: return cmd_reset_obj_part(owner, node, buf, 0xFF);
    case 0x0A: return cmd_owner_part_reset(owner, node, buf);
    case 0x0B: return cmd_owner_part_copy(owner, node, buf);
    case 0x0C: return cmd_owner_set_var(owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x0D: return cmd_slot_set_stream(owner, node, buf);
    case 0x0E: return cmd_slot_restart(owner, node, buf);
    case 0x0F: return cmd_slot_resync_pos(owner, node, buf);
    case 0x10: return cmd_slot_apply_state(owner, node, buf);
    case 0x11: return cmd_slot_reset_record(owner, node, buf);
    case 0x12: return cmd_slot_set_cmd_state(owner, node, buf);
    case 0x13: return cmd_slot_reload_flagged(owner, node, buf);
    case 0x14: return cmd_slot_refresh(owner, node, buf);
    case 0x15: return draw_text_item_raw(owner + 0x1C, *(u8 **)(owner + 0x30), node, buf);
    case 0x17: return draw_list_item(owner, *(u8 **)(owner + 0x30), node, buf);
    case 0x16: return draw_text_item(owner + 0x1C, *(u8 **)(owner + 0x30), node, buf);
    case 0x18: return branch_if_state_bit(owner + 0x1C, *(u8 **)(owner + 0x30), node, buf);
    case 0x19: return map_rects_cmd(owner + 0x1C, *(u8 **)(owner + 0x30), node, buf);
    case 0x1A: return bump_or_branch_record(owner + 0x1C, *(u8 **)(owner + 0x30), node, buf);
    case 0x1F: return set_text_window_32(owner + 0x1C, *(u8 **)(owner + 0x30), buf);
    case 0x23: return slot_target_cmd(owner + 0x1C, node, buf);
    case 0x24: return set_slot_param(owner + 0x1C, node, buf);
    case 0x25: return slot_value_cmd(owner + 0x1C, node, buf);
    case 0x26: return set_ramp0_if_zero(owner + 0x1C, node, buf);
    case 0x1C: return copy_if_slot_bit(owner + 0x1C, *(u8 **)(owner + 0x30), node, buf);
    case 0x1D: return store_if_text_byte(owner + 0x1C, node, buf);
    case 0x1E: return set_var_from_text_byte(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x20: return ring_release_key(owner, node, buf);
    case 0x21: return cmd_spawn_item(owner, node, buf);
    case 0x22: return ring_find_entry(owner, node, buf);
    case 0x27: return cur_obj_bbf8(owner + 0x1C, node, buf);
    case 0x28: return set_cur_obj_29(owner + 0x1C, node, buf);
    case 0x29: return set_cur_obj_26_27(owner + 0x1C, node, buf);
    case 0x2A: return apply_obj_mode(owner + 0x1C, node, buf);
    case 0x2B: return store_obj_byte_to_var(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x2C: return cmd_sub_start(owner, node, buf);
    case 0x2D: return cmd_sub_start_ext(owner, node, buf);
    case 0x2F: return world_state_copy(owner, node);
    case 0x30: return cmd_mode_switch(owner, node, buf);
    case 0x31: return update_obj_counters(owner + 0x1C, node, buf);
    case 0x32: return set_obj_flag(owner + 0x1C, node, buf);
    case 0x33: return cmd_store_obj_field(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x34: return cmd_reward_or_update(owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x35: return cmd_read_store(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x36:
        return binary_op_and_set_var(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700,
                                     *(u8 **)(owner + 0x2C) + 0x1794, node + 0xA8);
    case 0x37: return set_shadow_bits(owner + 0x1C, node, buf);
    case 0x38: return set_key_mode_bits(owner + 0x1C, node, buf);
    case 0x39: return set_var_from_key_group(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x3A: return set_var_from_keys(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x3B: return copy_on_key_match_b(owner + 0x1C, node, buf);
    case 0x3C: return copy_on_key_match_a(owner + 0x1C, node, buf);
    case 0x3D: return cmd_world_flag_2b4(owner, node, buf);
    case 0x3F: return copy_if_cmp_match(owner + 0x1C, node, buf);
    case 0x41: return random_obj_placement(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x42: return pick_random_entry(owner + 0x1C, node, buf);
    case 0x43: return push_obj_entry(owner + 0x1C, node, buf);
    case 0x46: return set_obj_word_98(owner + 0x1C, node, buf);
    case 0x44: return pop_obj_entry(owner + 0x1C, node);
    case 0x45: return counter_step_and_branch(owner + 0x1C, node, buf);
    case 0x47: return set_obj_if_cmp(owner + 0x1C, node, buf);
    case 0x48: return dispatch_obj_mode_call(owner + 0x1C, node, buf);
    case 0x49: return request_if_idle(owner + 0x1C, node, buf);
    case 0x4A: return cmd_set_var_lang(owner + 0x1C, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x4D: return cmd_restore_word0(owner, node, buf);
    case 0x4E: return cmd_copy_if_active(owner, node, buf);
    case 0x4F: return cmd_owner_flag_copy(owner, node, buf);
    case 0x50: return cmd_wait_flag_copy(owner, node, buf);
    case 0x51: return entry_flag_command(owner, node, buf);
    case 0x52: return entry_value_command(owner, node, buf);
    case 0x53: return entry_mode_command(owner, node, buf);
    case 0x54: return entry_flag_store(owner, node, buf);
    case 0x56: return owner_entry_cmds_cmd_slot_set_motion(owner, node, buf);
    case 0x57: return cmd_slot_set_position(owner, node, buf);
    case 0x59: return cmd_slot_set_step(owner, node, buf);
    case 0x5A: return cmd_copy_slot_flag(owner, node, buf);
    case 0x5B: return cmd_slot_flag_copy(owner, node, buf);
    case 0x58: return cmd_slot_shift_pos(owner, node, buf);
    case 0x5C: return cmd_slot_set_object_state(owner, node, buf);
    case 0x5D: return cmd_slot_set_flags(owner, node, buf);
    case 0x5E: return cmd_slot_set_record_state(owner, node, buf);
    case 0x5F: return cmd_slot_reload_object(owner, node, buf);
    case 0x60: return cmd_slot_mode_owner(owner, node, buf);
    case 0x61: return cmd_slot_mode_cmd(owner, node, buf);
    case 0x55: return cmd_slot_copy_tile(owner, node, buf);
    case 0x62: return cmd_world_flag_2f8(owner, node, buf);
    case 0x63: return cmd_flag_op(owner, node, buf);
    case 0x64: return cmd_slot_get_set_var(owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x65: return cmd_set_var_distance(owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x66: return cmd_set_var_from_source(owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x67: return cmd_find_slot_set_var(owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x68: return cmd_set_var_from_slot_field(owner, node, buf, *(u8 **)(owner + 0x2C) + 0x1700);
    case 0x69: return cmd_slot_set_field(owner, node, buf);
    case 0x6A: return cmd_slot_link_list(owner, node, buf);
    case 0x6B: return slot_cmds_cmd_slot_set_motion(owner, node, buf);
    case 0x6C: return cmd_effect_mode(owner, node, buf);
    case 0x6D: return world_cmds_cmd_world_mode(owner, node, buf);
    case 0x6E: return cmd_swap_slots(owner, node, buf);
    case 0x6F: return cmd_key_word(owner, node, buf);
    case 0x71: return cmd_slot_spawn_a(owner, node, buf);
    case 0x72: return cmd_slot_spawn_b(owner, node, buf);
    case 0x73: return cmd_obj_chain(owner, node, buf);
    case 0x74: return cmd_call_cf0(owner, node, buf);
    case 0x75: return obj_slot_set_fields(owner, node, buf);
    case 0x76: return cmd_slot_set_fields(owner, node, buf);
    case 0x77: return cmd_slot_release(owner, node, buf);
    case 0x78: return cmd_slot_move_step(owner, node, buf);
    case 0x79: return cmd_slot_flag_20(owner, node, buf);
    case 0x7A: return cmd_slot_set_bits(owner, node, buf);
    case 0x7B: return cmd_call_ca04(owner, node, buf);
    case 0x7C: return buf_obj_call_if_state(owner, node, buf);
    case 0x7D: return cmd_slot_ring_pos(owner, node, buf);
    case 0x7E: return cmd_slot_copy_pos(owner, node, buf);
    case 0x7F: return cmd_slot_offset_row(owner, node, buf);
    case 0x80: return cmd_slot_set_bit_pair(owner, node, buf);
    case 0x81: return cmd_world_bits318(owner, node, buf);
    case 0x82: return cmd_obj_flags(owner, node, buf);
    case 0x83: return cmd_effect_set(owner, node, buf);
    case 0x84: return cmd_world_set_byte350(owner, node, buf);
    case 0x85: return cmd_world_slot(owner, node, buf);
    case 0x86: return cmd_slot_table(owner, node, buf);
    case 0x87: return busy_state_copy(owner, node);
    case 0x88: return cmd_noop(owner, node, buf);
    case 0x89: return cmd_slot_start_table(owner, node, buf);
    case 0x8A:
        effect_spawn_at(buf[0], buf[1], buf[2], buf[3], 0);
        return 1;
    case 0x8B: return cmd_slot_place(owner, node, buf);
    case 0x8C: return slot_follow_source(owner, node, buf);
    case 0x8D:
        (*(u16 **)(gWorld + 0x2D8))[3] = buf[0];
        return 1;
    case 0x8E: return cmd_set_ctx_fields(owner, node, buf);
    case 0x8F: return owner_state_set(owner, node);
    case 0x90: return owner_state_copy(owner, node);
    case 0x91: return cmd_world_scroll(owner, node, buf);
    case 0x92: return cmd_set_scroll(owner, node, buf);
    case 0x93: return cmd_flags_show(owner, node, buf);
    case 0x94: return list_slot_ops_cmd_world_mode(owner, node, buf);
    }
    return 1;
}
