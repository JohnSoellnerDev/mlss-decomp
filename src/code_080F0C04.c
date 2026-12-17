#include "global.h"
#include "structs.h"
#include "struct/flags8.h"
#include "struct/sub_obj.h"
#include "struct/owner_obj.h"
#include "struct/entity.h"
#include "struct/motion_slot.h"
#include "struct/sprite_bits12.h"
#include "struct/task_desc.h"
#include "struct/task_node.h"
#include "struct/method_entry.h"
#include "effect/effect_state.h"
#include "field/hit_block.h"
#include "field/map_loader.h"
#include "field/obj_entry_update.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/pair_setup.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "scene/pair_frame.h"
#include "scene/scene_obj_state.h"
#include "script/object_cmds.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "hero/hero_follow.h"

struct ObjList
{
    u8 filler0[0x28 - 0x0];
    struct Entity *entries[120];
    u8 unk208;
    u8 filler209[0x25C - 0x209];
    u32 unk25C;
    u8 filler260[0x304 - 0x260];
    void *table304;
};

struct Bit2Field
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

void obj_reinit(void *list, u16 id, u32 flag, u8 b, s32 x, s32 y, s32 z, s32 zero, s32 w, s32 v, ByteArg f);

/* Parameter block of the reinit script commands. flags: bit 0 is obj_reinit's flag, bit 1 its keep argument. */
struct ReinitBlock
{
    u16 id;
    u16 unk2;
    u32 flags;
    u8 b8; /* obj_reinit's dir */
    u8 filler9[3];
    s32 x;
    s32 y;
    s32 z;
    s8 v;
    u8 filler19[3];
    s32 w;
};


struct ObjEntry
{
    u8 filler0[0x25C];
    u32 unk25C;
};

extern const struct TaskDesc gTaskDescA;
extern const struct TaskDesc gDefaultTaskDesc;
extern void *gUnk_03000FD4;


struct FieldObj;
void obj_request_entry(struct FieldObj *obj, u32 spriteKey);
struct SceneObj;
u32 object_mode_check(struct SceneObj *obj);
void set_scene_loaded(struct SceneObj *obj);
void set_scene_flag_20(struct SceneObj *obj);
void obj_release_entry(struct FieldObj *obj, u8 restorePalette);
void obj_entry_release(struct FieldObj *obj);
void obj_entry_activate(struct FieldObj *obj);
u32 obj_set_move_params(struct FieldObj *obj, u32 mode, s32 angle, s32 dir, s32 stepOrFrames);
void set_object_mode(struct SceneObj *obj, u32 mode, u32 drawArgA, s32 drawArgB, s32 blockMaskLo, s32 blockMaskHi);
void obj_set_motion_a_08046AA4(void *obj, u32 a, u32 b, s32 c, u32 d);
void obj_set_motion_b(void *obj, u32 a, u32 b, s32 c, u32 d);
u16 obj_has_pending_bits(struct SceneObj *obj);
void obj_set_move(struct FieldObj *obj, u32 mode, u32 value);
void obj_set_limit(struct FieldObj *obj, s32 limit);
void obj_set_or_add_pos(struct FieldObj *obj, s32 x, s32 y, s32 z, u32 copyPos, u32 addOffset);
struct SceneObj;
void camera_track_entity(struct SceneObj *obj, s32 idx, u32 snap);

#define SCENE_CAMERA_FLAGS 0xF8  /* u8: bit 6 (SCENE_CAMERA_FOLLOW) makes the camera follow an entity */
#define SCENE_CAMERA_FOLLOW 0x40
#define SCENE_CAMERA_TARGET 0xFA /* u16: bits 5-9 are the index of the entity the camera follows */
#define ENTITY_LIST_INDEX 0x54   /* u8: the entity's index in its owner's list */

/* Arguments of place_object_scaled's script command. */
struct PlaceArgs
{
    s32 inTiles;   /* nonzero: x/y/z are in 16-pixel tiles; low 4 bits clear: on the tile's centre */
    s32 x;
    s32 y;
    s32 z;
    s32 unk10;
    s32 warp;      /* obj_set_or_add_pos's copy flag: the position becomes the object's base too */
    s32 relative;  /* add to the object's position instead of setting it */
};
struct FieldObj;
void set_half_23e(struct FieldObj *obj, s16 speed);
void entity_camera_offset(struct SceneObj *obj, u32 index, s32 *screenX, s32 *screenY);
void sprites_obj_set_move_target(struct SceneObj *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed);
void object_setup_wipe(struct SceneObj *obj, u32 mode, u32 duration, s32 x, s32 y);

typedef u32 (*KindHandler)(struct ObjList *list, void *slot);
struct EffectWatch;
extern u32 (*const gKindHandlerTable[])(u8 *list, struct EffectWatch *watch);

extern u8 *gEffectState;
extern u8 *gUnk_03000FC0;
extern u8 gUnk_03000DD0[];
extern const u8 gLayer3Table[];

void obj_clear_flags_2b5_30(struct FieldObj *obj);
void obj_clear_flags_2b5_c0(struct FieldObj *obj);
void obj_clear_flags_2b6_30(struct FieldObj *obj);
u8 obj_flags_2b5_30_set(struct FieldObj *obj);
u8 obj_flags_2b5_c0_set(struct FieldObj *obj);
u8 obj_flags_2b6_30_set(struct FieldObj *obj);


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

/* One frame of the effect thread at gEffectState + 0x1f8: drops its 0x100 wait flag once the owner's list has no pending bits, and counts its wait timer down while the 0x10 flag is set. */
void step_status_1f8(struct OwnerObj **self)
{
    u8 *effectState = gEffectState;
    u8 *thread = effectState + 0x1f8;
    u16 *threadFlags = (u16 *)(thread + 0xa0);
    if ((*threadFlags & 0x100) && (u8)obj_has_pending_bits((struct SceneObj *)(*self)->list) == 0)
        *threadFlags ^= 0x100;
    if (*(u16 *)(thread + 0xa0) & 0x10)
        tick_obj_timer((u8 *)*self + 0x1c, (struct ScriptObj *)thread);
}

/* Releases a task slot. The node in the slot first takes descriptor A. When flags is 0 it gets a stack copy
   of that descriptor instead, with its 16-bit offset field (index 4) rebased to the slot. flags & 2 points the
   node at the default descriptor and removes the task; flags & 1 frees the slot's memory. */
void task_slot_release(u8 *slot, u32 flags)
{
    struct TaskNode *node = *(struct TaskNode **)slot;
    node->desc = (void *)&gTaskDescA;
    if (flags == 0)
    {
        struct TaskDesc local_desc = gTaskDescA;
        u16 *desc_words;
        u8 *node_base;
        node->desc = &local_desc;
        desc_words = (u16 *)&local_desc;
        node_base = (u8 *)node - 4;
        desc_words[4] = (slot - node_base + gTaskDescA.thisOffset);
    }
    if (flags & 2)
    {
        (*(struct TaskNode **)slot)->desc = (void *)&gDefaultTaskDesc;
        task_remove((struct ListNode *)(*(struct TaskNode **)slot), 0);
    }
    if (flags & 1)
        heap_free_b(slot);
}

/* Attaches a task to a slot. With attach != 0 the slot holds a new node inside its own memory, linked to the
 * task list with the given kind and data. Either way the node takes descriptor A; without attach it gets a
 * stack copy of that descriptor, with its 16-bit offset field (index 4) rebased to the slot. Remembers the
 * slot in gUnk_03000FD4 and returns it. */
void *task_slot_attach(u8 *slot, u32 attach, u32 kind, u8 *data)
{
    u8 kind_byte = kind;
    if (attach != 0)
    {
        struct TaskNode *node = (struct TaskNode *)(slot + 4);
        *(struct TaskNode **)slot = node;
        task_insert((struct ListNode *)node, kind_byte, data);
        node->desc = (void *)&gDefaultTaskDesc;
    }
    (*(struct TaskNode **)slot)->desc = (void *)&gTaskDescA;
    if (attach == 0)
    {
        struct TaskDesc local_desc = gTaskDescA;
        u16 *desc_words;
        u8 *node_base;
        (*(struct TaskNode **)slot)->desc = &local_desc;
        desc_words = (u16 *)&local_desc;
        node_base = (u8 *)*(struct TaskNode **)slot - 4;
        desc_words[4] = (slot - node_base + gTaskDescA.thisOffset);
    }
    gUnk_03000FD4 = slot;
    return slot;
}

/* Marks the record's move as running: sets REC_MOVE_RUNNING (0x02) in the flags at +0xA0. Called when a script command starts a move. */
void set_flag_a0_2(void *owner, void *ent, u8 *rec, u32 unused)
{
    struct { u8 pad[0xA0]; u16 flags; } *obj = (void *)rec;
    obj->flags |= 2;
}

/* Stores value into the effect state's slot at +0x480 (when nonzero), calls the kind handler that
   block[0] selects with the owner's list and that slot, and if the handler's low byte equals
   block[1], writes block[2] to *dst. Always returns 1. */
u32 dispatch_kind_handler(struct OwnerObj *owner, u32 value, u32 *dst, u32 *block)
{
    u32 *slot = (u32 *)(gEffectState + 0x480);
    KindHandler *table;
    u32 result;
    if (value != 0)
        *slot = value;
    table = (KindHandler *)gKindHandlerTable;
    result = table[block[0]](owner->list, slot);
    if ((u8)result == block[1])
        *dst = block[2];
    return 1;
}

/* Script command: when the first argument is 0, clears the bit named by the second argument in the
 * effect state's flag halfword at +0x54A. The owner, entity and thread parameters are unused. Always returns 1. */
u32 clear_effect_bit_54a(void *owner, void *ent, void *thread, u32 *args)
{
    u32 flag = *args++;
    if (flag == 0)
    {
        u16 *flags = (u16 *)((u8 *)gEffectState + 0x54A);
        u32 mask = 1 << *args;
        *flags &= ~mask;
    }
    return 1;
}

/* Script command: sets up one 44-byte effect record in gEffectState (records start at +0x320).
 * The first arg picks the record; the flags arg says where its entry goes. Flag bit 0 picks the
 * slot (+12 or +28) that takes the entry id. Flag bit 1 looks the id up in the owner's list:
 * an id at or past the list's entry count is stored as 255 and its low bit goes into the
 * record's byte 11 (bit 1). Without bit 1 the record points straight at list entry `index`. */
u32 setup_effect_record(struct OwnerObj *owner, void *unused, s32 *args)
{
    struct OwnerObj *self = owner;
    register s32 *cursor asm("r3") = args;
    u8 **state = &gEffectState;
    s32 offset = *cursor++ * 44 + 800;
    u8 *baseState = *state;
    u8 *record = baseState + offset;
    u32 flags = *cursor++;
    u32 one = 1;
    u8 *slot = record + ((flags & one) * 16 + 12);

    if (flags & 2)
    {
        u8 *listBytes = (u8 *)self->list;
        u32 countOffset = 0x10B;
        u8 *countByte = listBytes + countOffset;
        register s32 entryId asm("r0") = *cursor;
        if (entryId >= *countByte)
        {
            u32 newBits;
            u32 oldBits;
            register u32 updated asm("r0");
            entryId &= one;
            newBits = entryId << 1;
            oldBits = record[11];
            updated = -3;
            updated &= oldBits;
            updated |= newBits;
            record[11] = updated;
            entryId = 255;
        }
        slot[12] = entryId;
    }
    else
    {
        s32 index = *cursor;
        *(void **)record = ((struct ObjList *)((u8 *)self->list + index * 4))->entries[0];
    }
    return 1;
}

/* VM command helper: stores into the script variable named by the halfword args[0] (in the global
   variable block gUnk_03000FC0 + 0x38C) through the thread's variable slot at dst + 0x18, taking the
   value from the owner's list (+0x11E). Returns 1. */
u32 set_var_from_halfwords(struct OwnerObj *owner, u8 *dst, s16 *args, u8 *value)
{
    u8 *target = dst + 0x18;
    u8 *vars = gUnk_03000FC0 + 0x38C;
    set_var(value, target, vars, (u8 *)0, args[0], *(u16 *)((u8 *)owner->list + 0x11E));
    return 1;
}

/* VM command 181: stores the map tile at the point (args[2], args[3]) of the owner's tile table
   in variable args[0]. The point is shifted down 4 bits first when args[1] is set. `state` is the
   effect state that set_var works on. */
u32 set_var_from_point(struct OwnerObj *owner, u8 *thread, s32 *args, u8 *state)
{
    u8 *vars;
    void *tile;
    u8 *slot;

    if (args[1] != 0)
    {
        args[2] >>= 4;
        args[3] >>= 4;
    }
    tile = (void *)tile_ptr_at(owner->list->table304, ((s16 *)args)[4], ((s16 *)args)[6]);
    slot = thread + 0x18;
    vars = gUnk_03000FC0 + 0x38C;
    set_var(state, slot, vars, (u8 *)0, ((s16 *)args)[0], (u32)tile);
    return 1;
}

struct ObjPos
{
    u8 filler0[0xC];
    s32 x;
    s32 y;
};

/* Script command args for cmd_set_var_direction: from and to are entry indexes in the owner's list. */
struct VarDirCmd
{
    s16 var;
    u16 unk2;
    u32 flag;
    u32 from;
    u32 to;
};

/* Stores the octant of the line from entry cmd->from to entry cmd->to (both in the owner's list) in
 * the save variable cmd->var, through set_var at var_mid. The octant is only computed when cmd->flag is 0. */
u32 cmd_set_var_direction(struct OwnerObj *owner, u8 *dst, struct VarDirCmd *cmd, u8 *var_mid)
{
    struct ObjPos *from = (struct ObjPos *)owner->list->entries[cmd->from];
    struct ObjPos *to = (struct ObjPos *)owner->list->entries[cmd->to];
    u32 direction;
    u8 *slot;
    u8 *saveFlags;
    if (cmd->flag == 0)
    {
        direction = (u8)direction_octant((u8 *)owner + 0x1C, from->x, from->y, to->x, to->y);
    }
    slot = dst + 0x18;
    saveFlags = gUnk_03000FC0 + 0x38C;
    set_var(var_mid, slot, saveFlags, (u8 *)0, cmd->var, direction);
    return 1;
}

/* Script command: while the word at flag_ref is clear (0), runs the owner's item list
 * (process_obj_item_list). Returns 1 either way, so the script goes on. */
u32 process_list_if_idle(struct OwnerObj *owner, void *unused, u32 *flag_ref)
{
    if (*flag_ref == 0)
        process_obj_item_list((struct SceneObj *)owner->list);
    return 1;
}

/* Returns 1 when neither pair sub of the owner's list is busy (state past 12). Otherwise copies
 * record word 5 into word 0 and returns 0. */
u32 list_query_copy_word(struct OwnerObj *owner, u32 *record)
{
    u32 result;
    if ((u8)sub_0803C51C((struct PairObj *)owner->list) == 0)
    {
        result = 1;
    }
    else
    {
        record[0] = record[5];
        result = 0;
    }
    return result;
}

/* Returns 1 when the owner's list has its flag bit 0 clear (nothing to copy). Otherwise copies dst[5]
   into dst[0] and returns 0. */
u32 list_probe_copy_word(struct OwnerObj *owner, u32 *dst)
{
    u32 result;
    if ((u8)obj_flag_291_bit0((struct PairObj *)owner->list) == 0)
    {
        result = 1;
    }
    else
    {
        dst[0] = dst[5];
        result = 0;
    }
    return result;
}

/* Script command 167: runs one fc sub-command on the owner's object list. Op 0 sets the
 * sub-pair action from the next argument, op 1 resets fc, op 2 finishes it. */
u32 obj_fc_command(struct OwnerObj *owner, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        set_sub_pair_action((struct PairObj *)owner->list, *args, 0);
        break;
    case 1:
        reset_obj_fc((struct SceneObj *)owner->list, 0);
        break;
    case 2:
        finish_obj_fc((struct SceneObj *)owner->list);
        break;
    }
    return 1;
}

/* Command handler: passes the command's mode to the owner's object list, except for mode 5 (which is skipped). Always returns 1. */
u32 obj_mode_notify(struct OwnerObj *owner, void *unused, u32 *cmd)
{
    u32 mode = *cmd;
    if (mode != 5)
        call_9a20_pair((struct PairObj *)owner->list, mode);
    return 1;
}

/* Script command on an owner's sub-pair list. args[0] picks the operation: 5 shifts the frames, 6 resets,
 * 7 clears, 8 probes the target at level 1, 9 applies the test level, 10 advances sub A's state, 11 sets
 * state B2; any other value is the pair mode. Returns 1. */
u32 obj_list_command(struct OwnerObj *owner, void *unused, u32 *args)
{
    u32 mode = *args;
    switch (mode)
    {
    case 5:
        shift_sub_pair_frames((struct PairObj *)owner->list);
        break;
    case 6:
        reset_sub_pair((struct PairObj *)owner->list);
        break;
    case 7:
        clear_sub_pair((struct PairObj *)owner->list);
        break;
    case 8:
        probe_sub_pair_target((struct PairObj *)owner->list, 1);
        break;
    case 9:
        apply_test_level((struct SceneObj *)owner->list);
        break;
    case 10:
        advance_sub_a_state((struct PairObj *)owner->list);
        break;
    case 11:
        set_sub_pair_state_b2((struct PairObj *)owner->list);
        break;
    default:
        pair_set_mode((struct SceneObj *)owner->list, mode, 0);
        break;
    }
    return 1;
}

/* Runs one object mode command. Mode 0 and 1 start a pair state (0x27 or 0x2A) on the owner's list,
 * or, once the pair has left that state, copy out[5] to out[0] and finish (return 0).
 * Any other command returns 1 and leaves the thread running. */
u32 obj_mode_dispatch(struct OwnerObj *owner, u32 *out, s32 *cmd)
{
    s32 cmd_word = *cmd;
    s32 mode = (cmd_word >> 1) & 0xF;

    switch (mode)
    {
    case 0:
        switch (cmd_word & 1)
        {
        case 0:
            pair_start_state_27((struct PairObj *)owner->list);
            break;
        case 1:
            /* 1 while the pair is still in state 0x27/0x28 */
            if ((u8)sub_0803C4B4((struct PairObj *)owner->list) != 0)
            {
                out[0] = out[5];
                return 0;
            }
            break;
        }
        break;
    case 1:
        switch (mode & cmd_word)
        {
        case 0:
            pair_start_state_2a((struct PairObj *)owner->list);
            break;
        case 1:
            /* 1 while the pair is still in state 0x2A/0x2B */
            if ((u8)sub_0803C47C((struct PairObj *)owner->list) != 0)
            {
                out[0] = out[5];
                return 0;
            }
            break;
        }
        break;
    }
    return 1;
}

/* Script command: waits (returns 1) while the pair moves together (ObjList.unk208 bit 4). Otherwise copies
 * out[5] to out[0] and finishes (returns 0). */
u32 obj_bit4_copy_word(struct OwnerObj *owner, u32 *out)
{
    u32 result;
    if (owner->list->unk208 & 0x10)
    {
        result = 1;
    }
    else
    {
        out[0] = out[5];
        result = 0;
    }
    return result;
}

/* Script command: stores the flag at *flag (0 or 1) in bit 0 of the owner's list unk208, then finishes (returns 1). */
u32 obj_set_bit0_208(struct OwnerObj *owner, u32 unused, u32 *flag)
{
    struct ObjList *list = owner->list;
    u32 value = *flag;
    ((struct Bit0Only *)&list->unk208)->b0 = value;
    return 1;
}

// Script command 158. Checks whether the three menu queries (build_menu_list over mask 3, then
// both char_menu_list calls) all come back empty: match is 1 then, else 0. If match equals
// args[0], stores args[1] in *dst. Always returns 1.
u32 obj_status_check_copy(void *unused0, u32 *dst, u32 *args)
{
    u32 found = (u8)build_menu_list(0, 3, 0);
    u32 match;
    u32 expect;
    if (found == 0)
    {
        found = (u8)char_menu_list(0, 0, 1);
        if (found == 0)
            found = (u8)char_menu_list(1, 0, 1);
    }
    match = 0;
    if (found == 0)
        match = 1;
    expect = *args++;
    if (match == expect)
        *dst = *args;
    return 1;
}

// Script command: args[0] picks the scene flag to set on the owner's object. 0 sets the loaded flag (0x10),
// 1 sets flag 0x20. Other values do nothing. Always returns 1.
u32 scene_mode_command(struct OwnerObj *owner, void *unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        set_scene_loaded((struct SceneObj *)owner->list);
        break;
    case 1:
        set_scene_flag_20((struct SceneObj *)owner->list);
        break;
    }
    return 1;
}

/* Script command: args[0] is the value for the object's state12C field, except -0x20, which sets its bit 0 instead. */
u32 obj_12c_command(struct OwnerObj *owner, void *unused, s32 *args)
{
    s32 value = *args;
    if (value != -0x20)
        set_obj_12c_field((struct SceneObj *)owner->list, value);
    else
        set_obj_flags_12c_bit0((struct SceneObj *)owner->list);
    return 0;
}

/* Script command: the block's value picks the list object's fc mode. 0 or 1 sets it through
 * set_obj_fc_state; 2 runs the object's step (call_7380_for_state). Always returns 1. */
u32 obj_fc_state_command(struct OwnerObj *owner, void *unused, s32 *args)
{
    s32 mode = *args;

    switch (mode)
    {
    case 0:
    case 1:
        set_obj_fc_state((struct SceneObj *)owner->list, mode);
        break;
    case 2:
        call_7380_for_state((struct SceneObj *)owner->list);
        break;
    }
    return 1;
}

/* Command handler: if object_mode_check() reports 1 for the owner's list, copies args[5] to args[0] and
 * returns 0; otherwise returns 1. */
u32 obj_mode_check_copy(struct OwnerObj *owner, u32 *args)
{
    u32 result;
    if ((u8)object_mode_check((struct SceneObj *)owner->list) != 1)
    {
        result = 1;
    }
    else
    {
        args[0] = args[5];
        result = 0;
    }
    return result;
}

/* Script command for set_object_mode. A nonzero block[0] picks mode 2 (else 1). block[1] is the first
 * draw argument; block[2], block[3] << 5 and block[4] << 10 pack the second one (kept to 16 bits). The
 * u16s at bytes 0x14 and 0x18 are the two block masks. */
u32 set_object_mode_block(struct OwnerObj *owner, void *unused, u32 *block)
{
    struct ObjList *list = owner->list;
    u32 flags = block[0];
    u32 mode = 1;
    u32 drawArgA;
    u32 drawArgB;
    if (flags != 0)
        mode = 2;
    drawArgA = block[1];
    drawArgB = block[2];
    drawArgB |= block[3] << 5;
    drawArgB |= block[4] << 10;
    drawArgB <<= 16;
    drawArgB >>= 16;
    set_object_mode((struct SceneObj *)list, mode, drawArgA, drawArgB, ((u16 *)block)[10], ((u16 *)block)[12]);
    return 1;
}

/* Script command for set_object_mode: bit 0 of block[0] picks mode 2 (else 1), and bit 1 sets the
 * limit to 0x7FFF (else 0). block[1] is the draw argument; the u16s at byte 8 and 12 are the masks. */
u32 set_object_mode_limit(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 flags = block[0];
    u32 limitFlag = flags & 2;
    u32 modeFlag;
    u32 limit = 0;
    u32 mode;
    struct ObjList *list;
    if (limitFlag)
        limit = 0x7FFF;
    list = owner->list;
    modeFlag = flags & 1;
    mode = 1;
    if (modeFlag)
        mode = 2;
    set_object_mode((struct SceneObj *)list, mode, block[1], limit, ((u16 *)block)[4], ((u16 *)block)[6]);
    return 1;
}

/* Script command for the display: its first arg picks the display mode and limit (0-3); 4 and 5 start a
 * wipe at the entity's screen position, and any other value is used as the mode itself. */
u32 obj_display_command(struct OwnerObj *owner, void *unused, u32 *args)
{
    u16 mode = 0;
    u32 limit;
    s32 x;
    s32 y;
    switch (*args++)
    {
    case 0:
        mode = 1;
        limit = 0;
        break;
    case 1:
        mode = 2;
        limit = 0;
        break;
    case 2:
        mode = 1;
        limit = 0xFFFF;
        break;
    case 3:
        mode = 2;
        limit = 0xFFFF;
        break;
    case 5:
        mode = 1;
    case 4:
        entity_camera_offset((struct SceneObj *)owner->list, (*(u8 **)((u8 *)owner->list + 0x200))[ENTITY_LIST_INDEX], &x, &y);
        object_setup_wipe((struct SceneObj *)owner->list, mode + 6, *args, (s16)x, (s16)(y - 16));
        return 1;
    default:
        mode = *args;
        break;
    }
    set_object_mode((struct SceneObj *)owner->list, mode, *args, limit, 0xFFFF, 0xFFFF);
    return 1;
}

/* Command handler: copies bit 0 of args[0] into bit 2 of the list's flag byte at +0xF9, unless bit 1 of args[0] is set (then nothing changes). Returns 1. */
u32 obj_set_bit2_f9(struct OwnerObj *owner, u32 unused, u32 *args)
{
    if ((((s32)*args >> 1) & 1) == 0)
    {
        ((struct Bit2Field *)((u8 *)owner->list + 0xF9))->b2 = *args & 1;
    }
    return 1;
}

/* Script command: sets the event flag of row args[0] in the current map's layer 3 change list
   (gLayer3Table, picked by map variant gUnk_03000DD0[0xA]) to the byte at args + 4. The flag is
   0x720 + the row's flags field (bits 0-14). Returns 1. */
u32 set_flag_from_row(void *unused0, void *unused1, s32 *args)
{
    const u8 *layer3Table = gLayer3Table;
    u8 *entry;
    u8 *row;
    u32 index;
    u32 flags;
    u32 flag;
    entry = (u8 *)layer3Table + (gUnk_03000DD0[0xA] << 3);
    index = args[0];
    row = *(u8 **)entry;
    flags = *(u16 *)(row + index * 20 + 0x10);
    flags = flags << 17;
    flags = flags >> 1;
    flag = flags + (0x720 << 16);
    flag = flag >> 16;
    set_flag(0, 0, flag, *((u8 *)args + 4));
    return 1;
}

/* Effect idle check: while any of the effect state's flags at 0x55E (mask 0x603F) are set, copies dst[5]
 * into dst[0] and returns 0; otherwise returns 1. */
u32 effect_idle_copy_word(void *unused, u32 *dst)
{
    if ((*(u16 *)((u8 *)gEffectState + 0x55E) & 0x603F) != 0)
    {
        dst[0] = dst[5];
        return 0;
    }
    return 1;
}

/* Sets the screen shake's mode (BobbingState.mode, bits 5-6 of the byte at gEffectState+0x55F) to
 * settle (1): the shake stops once the offset is back near 0. Returns 1. */
u32 effect_flag_55f_set(void)
{
    u8 *modeByte = gEffectState + 0x55F;
    u32 mode = *modeByte;
    mode = (mode & -0x61) | 0x20;
    *modeByte = mode;
    return 1;
}

/* Script command: sets state sprite slot args[0] of the owner's table to args[4]. */
u32 call_table_two_bytes(struct OwnerObj *owner, void *unused, u8 *args)
{
    set_state_sprite_value(owner->list->table304, args[0], args[4]);
    return 1;
}

/* Command handler: creates the state sprite for the entry whose index is the command's first byte. */
u32 call_table_byte(struct OwnerObj *owner, void *unused, u8 *args)
{
    create_state_sprite(owner->list->table304, args[0]);
    return 1;
}

/* Script command: starts map animation args[0] on the owner's table (table304). Returns 0. */
u32 call_table_half_a(struct OwnerObj *owner, void *unused, u16 *args)
{
    map_anim2_start_0805BCCC(owner->list->table304, args[0]);
    return 0;
}

/* Script command: runs layer-3 entry args[0] of the owner's table (table304). Returns 0. */
u32 call_table_half_b(struct OwnerObj *owner, void *unused, u16 *args)
{
    map_layer3_entry(owner->list->table304, args[0]);
    return 0;
}

/* Finds the motion slot in use (gEffectState's motion mask at 0x55B, bits 1-4) that moves obj (or
 * the scene's target when obj is NULL). Its value goes to dst[0] and 0 is returned; 1 when no slot
 * moves it. */
u32 find_motion_slot(void *unused, u8 *obj, u32 *dst)
{
    struct MotionSlot *slot = (struct MotionSlot *)(gEffectState + 0x2A0);
    s32 i;
    for (i = 0; i < 4; i++)
    {
        if (((s32)((u32)(gEffectState[0x55B] << 27) >> 28) >> i) & 1)
        {
            if (obj != NULL)
            {
                if (obj[ENTITY_LIST_INDEX] + 4 == slot->unk1C)
                {
                    dst[0] = dst[5];
                    return 0;
                }
            }
            else if (gEffectState[0x548] == slot->unk1C)
            {
                dst[0] = dst[5];
                return 0;
            }
        }
        slot++;
    }
    return 1;
}

/* Script command: moves the owner's list object toward the camera-relative point (x - 0x78, y - 0x64)
   as move type args[0] + 1, at the speed in args[2]. When args[0] is 0, args[1] is the speed in
   1/16 px (low nibble, if bit 0x40 is set) or in px (<< 8 otherwise). Then flags the thread's word
   at 0xA0 with 0x100 and returns 0. */
u32 start_move_to_target(struct OwnerObj *owner, u8 *thread, s32 *args)
{
    s32 x;
    s32 y;
    u32 bit;
    if (args[0] == 0)
        args[1] = (args[1] & 0x40) ? ((args[1] & 0xF) << 4) : (args[1] << 8);
    bit = ((u32)owner->list->unk208 << 29) >> 31;
    entity_camera_offset((struct SceneObj *)owner->list, bit, &x, &y);
    sprites_obj_set_move_target((struct SceneObj *)owner->list, args[0] + 1, 1, x - 0x78, y - 0x64, ((s16 *)args)[2]);
    {
        struct { u8 pad[0xA0]; u16 flags; } *fo = (void *)thread;
        fo->flags |= 0x100;
    }
    return 0;
}

static inline u16 packed_top_bits(s32 b)
{
    return (b << 6) | 0xE000;
}

static inline u16 packed_mid_bits(s32 a)
{
    return a << 8;
}

/* Packs a move command into the u16 at +0xC of the list's record. args[1] gives the mid field
   (bits 8-9) and args[2] the top field (bits 6-7, plus 0xE000). A field with bit 6 set holds its
   value in bits 2-5; otherwise it's 3 when above 1, else 0. args[0] sets bit 0 and bit 3. */
u32 write_packed_entry(struct OwnerObj *owner, void *unused, s32 *args)
{
    s32 mid;
    s32 top;
    u8 *record;

    mid = args[1];
    if (mid & 0x40)
    {
        mid &= 0x3F;
        mid = (u32)mid >> 2;
    }
    else
    {
        mid = (mid > 1) ? 3 : 0;
    }
    top = args[2];
    if (top & 0x40)
    {
        top &= 0x3F;
        top = (u32)top >> 2;
    }
    else
    {
        top = (top > 1) ? 3 : 0;
    }
    record = *(u8 **)((u8 *)owner->list + 0xD4);
    *(u16 *)(record + 12) = (packed_mid_bits(mid) | packed_top_bits(top)) | (args[0] << 3) | args[0];
    return 0;
}

/* Applies a move command's argument block to the owner's object list: when block[0] is set the
 * x and y are scaled by 16, block[1] packs the move mode (bits 1-2) and the relative flag (bit 0),
 * a mode 1 speed is unpacked from block[4] (4 bits shifted by 4 when bit 6 is set, else shifted by 8),
 * and the record's flags get 0x100 so the move is picked up. */
u32 start_move_params(struct OwnerObj *owner, u8 *rec, s32 *args)
{
    s32 *block = args;
    s32 flags;
    s32 bits;
    u32 mode;
    if (block[0] != 0)
    {
        block[2] <<= 4;
        block[3] <<= 4;
    }
    bits = block[1];
    mode = (bits >> 1) & 3;
    flags = bits;
    if (mode == 1)
    {
        u32 packed = block[4];
        u32 speed;
        if (packed & 0x40)
            speed = (packed & 0xF) << 4;
        else
            speed = packed << 8;
        block[4] = speed;
    }
    sprites_obj_set_move_target((struct SceneObj *)owner->list, (flags >> 1) & 3, flags & 1,
        block[2], block[3], ((s16 *)block)[8]);
    {
        struct { u8 pad[0xA0]; u16 flags; } *fo = (void *)rec;
        fo->flags |= 0x100;
    }
    return 0;
}

/* Script command: re-initialises an object from a parameter block. Shifts the position (x, y, z) left by 8 bits, turns a w of -1 into 0, and passes the block's flags on to obj_reinit: bit 0 as its flag, bit 1 as its keep argument. Returns 0. */
u32 reinit_object_block(struct OwnerObj *owner, void *unused, struct ReinitBlock *block)
{
    s32 flags;
    s32 one;

    block->x = block->x << 8;
    block->y = block->y << 8;
    block->z = block->z << 8;
    if (block->w == -1)
        block->w = 0;
    obj_reinit(owner->list, block->id, (flags = block->flags) & (one = 1), block->b8, block->x, block->y, block->z, 0, block->w, block->v, (u8)((flags >> 1) & one));
    return 0;
}

/* Script command: re-initialises an object from a parameter block, like reinit_object_block but with
   the position in 12-bit fixed point (z scaled by 2048 / 5). A w of -1 becomes 0. The block's flags
   bit 0 is passed as obj_reinit's flag argument and bit 1 as its last argument. Returns 0. */
u32 reinit_object_block_scaled(struct OwnerObj *owner, void *unused, struct ReinitBlock *block)
{
    s32 flags;
    s32 one;
    block->x = block->x << 12;
    block->y = block->y << 12;
    block->z = (block->z << 11) / 5;
    if (block->w == -1)
        block->w = 0;
    obj_reinit(owner->list, block->id, (flags = block->flags) & (one = 1), block->b8, block->x, block->y, block->z, 0, block->w, block->v, (u8)((flags >> 1) & one));
    return 0;
}

/* Script command 132: copies a parameter block into the entity's fields at +0x2BC..+0x2D0. Block words:
   [0] nonzero: write into the entity linked at +0x344 instead; [1] kind, where bit 0 set means the three
   words after it are shifted left 4 first; kinds 0/1 fill +0x2BC, +0x2C0 and +0x2C8, kinds 2/3 fill
   +0x2CC and +0x2D0. */
u32 store_param_block(void *unused0, u8 *ent, void *unused2, u32 *block)
{
    if (*block++ != 0)
        ent = *(u8 **)(ent + 0x344);
    if ((*block & 1) != 0)
    {
        block[1] <<= 4;
        block[2] <<= 4;
        block[3] <<= 4;
    }
    switch ((s32)*block++)
    {
    case 0:
    case 1:
        *(u32 *)(ent + 0x2BC) = *block++;
        *(u32 *)(ent + 0x2C0) = *block++;
        *(u32 *)(ent + 0x2C8) = *block;
        break;
    case 2:
    case 3:
        *(u32 *)(ent + 0x2CC) = *block++;
        *(u32 *)(ent + 0x2D0) = *block;
        break;
    }
    return 1;
}

struct ScaledPair
{
    u8 filler0[0x30];
    u16 unk30;
    u16 unk32;
};

/* Script command: writes two values into the pair at +0x130 of an entity, each multiplied by 16 when bit 0 of
   the block's first word is set. Bit 1 of that word means: write into the entity linked at +0x344 instead. */
u32 store_scaled_pair(void *unused0, u8 *ent, void *unused2, u32 *block)
{
    u32 flags = block[0];
    u32 scale;
    register u32 mult asm("r1");
    struct ScaledPair *pair;

    if ((flags & 2) != 0)
        ent = *(u8 **)(ent + 0x344);
    scale = 1;
    flags &= 1;
    block++;
    if (flags != 0)
        scale = 0x10;
    pair = (struct ScaledPair *)(ent + 0x100);
    mult = scale;
    pair->unk30 = *block++ * mult;
    pair->unk32 = *block * mult;
    return 1;
}

/* Script command 104: clears the entity's 2b5/2b6 flags for opcodes 2, 4, 6 and 16. The test opcodes
 * (3, 5, 7, 17) check one of them: when it is set, thread[0] takes thread[5] and the command returns 0
 * (the script branches). Opcode 6 clears the 2b5 flags of both kinds (it falls through to 2). */
u32 obj_flags_command(void *owner, void *ent, u32 *thread, s32 *args)
{
    switch (args[0])
    {
    case 6:
        obj_clear_flags_2b5_c0(ent);
    case 2:
        obj_clear_flags_2b5_30(ent);
        break;
    case 4:
        obj_clear_flags_2b5_c0(ent);
        break;
    case 16:
        obj_clear_flags_2b6_30(ent);
        break;
    case 7:
        if (!obj_flags_2b5_c0_set(ent))
            break;
    case 3:
        if (obj_flags_2b5_30_set(ent))
        {
            thread[0] = thread[5];
            return 0;
        }
        break;
    case 5:
        if (obj_flags_2b5_c0_set(ent))
        {
            thread[0] = thread[5];
            return 0;
        }
        break;
    case 17:
        if (obj_flags_2b6_30_set(ent))
        {
            thread[0] = thread[5];
            return 0;
        }
        break;
    }
    return 1;
}

/* Script command: starts an object move from a parameter block. Block: flags word (bit 0 set = move
 * the other way, bit 1 picks mode 1 or 2), u16 angle at +4, u16 step or frame count at +8. */
u32 set_move_params_block(void *unused0, void *obj, void *unused2, s32 *block)
{
    s32 flags = block[0];
    u32 mode = ((flags >> 1) & 1) + 1;
    u32 angle = ((u16 *)block)[2];
    s32 dir = (flags & 1) ? -1 : 1;
    obj_set_move_params(obj, mode, angle, dir, ((u16 *)block)[4]);
    return 1;
}

/* Runs the motion command block of a script call on obj: bit 2 of its first word starts motion A,
   bit 3 starts motion B. Bit 1 picks the motion mode (1 or 2), bit 0 whether the target is relative,
   the s16 at +4 is the target value and the u16 at +8 the speed. Always returns 1. */
u32 set_motion_channels(void *unused0, void *obj, void *unused2, s32 *block)
{
    s32 flags = block[0];
    if (flags & 4)
        obj_set_motion_a_08046AA4(obj, ((flags >> 1) & 1) + 1, flags & 1, ((s16 *)block)[2], ((u16 *)block)[4]);
    flags = block[0];
    if (flags & 8)
        obj_set_motion_b(obj, ((flags >> 1) & 1) + 1, flags & 1, ((s16 *)block)[2], ((u16 *)block)[4]);
    return 1;
}

/* Script command 100. args: the entry's index in the owner's list, the bit the test expects (0 or 1), and the
 * word to store. If bit 31 of the entry's unk25C equals the expected bit, the word is stored in *dst.
 * Always returns 1 so the script goes on. */
u32 obj_top_bit_check(struct OwnerObj *owner, u32 *dst, u32 *args)
{
    u32 index = *args++;
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    struct ObjEntry *obj = *(struct ObjEntry **)(base + 0x28);
    u32 bit = (~obj->unk25C) >> 31;
    u32 expect = *args++;
    if (bit == expect)
        *dst = *args;
    return 1;
}

/* Reads a (flag, value) pair from block. When the inverted top bit of obj->unk25C equals flag, stores
 * value in *dst. Always returns 1. */
u32 obj_top_bit_store(void *unused0, struct ObjEntry *obj, u32 *dst, u32 *block)
{
    u32 topBit = (~obj->unk25C) >> 31;
    u32 flag = *block++;
    if (topBit == flag)
        *dst = *block;
    return 1;
}

/* Script command for a motion: a mode without bit 1 starts a move to block[0] and sets 0x42 in the thread's
 * flags; mode 2 sets the limit from the halfword in block; any other mode stops the object's motion.
 * Returns 1 so the script continues. */
u32 obj_motion_command(void *unused0, void *obj, void *thread, u32 *args)
{
    u32 mode = *args++;
    if ((mode & 2) == 0)
    {
        obj_set_move(obj, mode, args[0]);
        {
            u16 *thread_flags = (u16 *)((u8 *)thread + 0xA0);
            s16 bits = 0x42;
            bits |= *thread_flags;
            *thread_flags = bits;
        }
    }
    else if (mode == 2)
    {
        obj_set_limit(obj, *(s16 *)args);
    }
    else
    {
        obj_stop_motion(obj);
    }
    return 1;
}

/* Starts a one-frame move of ent to the list entry at block[0], shifted by block[1..3] pixels. If the move
 * started, rec is marked as moving and this returns 0; otherwise it returns 1. */
u32 probe_object_entry(struct OwnerObj *owner, void *ent, void *rec, s32 *block)
{
    u32 index = block[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    s32 *entry = *(s32 **)(base + 0x28);
    u32 result;
    u32 started = contacts_obj_start_move(ent, 2, 0, (entry[3] >> 8) + block[1], (entry[4] >> 8) + block[2], (entry[5] >> 8) + block[3], 1);
    if ((u8)started == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, ent, rec, 0);
        result = 0;
    }
    return result;
}

/* Places an entity at the position of the list entry its place block names (block[0] indexes
 * owner->list->entries), at that entry's x, y and height plus its offset. If the scene camera
 * follows an entity and this one is that entity, the camera tracks it. */
u32 place_object_track(struct OwnerObj *owner, void *entity, void *unused2, s32 *block)
{
    u32 index = block[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    s32 *entry = *(s32 **)(base + 0x28);
    obj_set_or_add_pos(entity, entry[3], entry[4], entry[5] + entry[6], 1, 0);
    {
        u32 cur = (u32)owner->list;
        if (*(u8 *)(cur + SCENE_CAMERA_FLAGS) & SCENE_CAMERA_FOLLOW)
        {
            u32 half = *(u16 *)(cur + SCENE_CAMERA_TARGET);
            u32 field = (half << 22) >> 27;
            if (field == *((u8 *)entity + ENTITY_LIST_INDEX))
                camera_track_entity((void *)cur, field, 0);
        }
    }
    return 0;
}

/* Places an object from a script block (struct PlaceArgs). A nonzero inTiles means x, y and z
 * are in 16-pixel tiles, converted to 1/256-pixel positions; with the tile-centre flag clear,
 * the position lands on the centre of its tile. If the object is the camera's target and the
 * block says so (warp), the camera moves to it at once. */
u32 place_object_scaled(struct OwnerObj *owner, u8 *obj, void *unused2, s32 *block)
{
    struct PlaceArgs *args = (struct PlaceArgs *)block;
    s32 flags = args->inTiles;
    s32 listFocus;
    if (flags != 0)
    {
        s32 x = args->x << 4;
        args->x = x;
        args->y <<= 4;
        args->z <<= 4;
        if ((flags & 0xF) == 0)
        {
            args->x = x + 8;
            args->y = (args->y >> 4 << 4) + 8;
        }
    }
    obj_set_or_add_pos((struct FieldObj *)obj, args->x << 8, args->y << 8, args->z << 8, args->warp, args->relative);
    listFocus = 0;
    if (*((u8 *)owner->list + 0xF8) & 0x40)
    {
        u32 field = ((u32)*(u16 *)((u8 *)owner->list + 0xFA) << 22) >> 27;
        if (field == *(obj + ENTITY_LIST_INDEX))
            listFocus = 1;
    }
    if (listFocus & args->warp)
        camera_track_entity((struct SceneObj *)owner->list, *(obj + ENTITY_LIST_INDEX), 0);
    return 0;
}

/* Starts a move of ent to the list entry at block[0], to that entry's x, y and height in pixels (no
 * offset). If the move started, rec is marked as moving and this returns 0; otherwise it returns 1. */
u32 probe_object_entry_plain(struct OwnerObj *owner, void *ent, void *rec, s32 *block)
{
    u32 index = block[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    s32 *entry = *(s32 **)(base + 0x28);
    u32 result;
    u32 started = contacts_obj_start_move(ent, 1, 0, entry[3] >> 8, entry[4] >> 8, entry[5] >> 8, 0);
    if ((u8)started == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, ent, rec, 0);
        result = 0;
    }
    return result;
}

/* Reads one start-move command from a stream: three position values (from owner + 0x1C), a move kind
 * in the low 2 bits of the next word, and the speed or frame count after it. Kind 1 takes a short
 * speed (bit 6 set: 4 bits, shifted by 4; otherwise shifted by 8). Then starts obj's move and sets its flag. */
u32 unpack_and_set_flags(struct OwnerObj *owner, void *obj, void *third, s32 *block)
{
    s32 x;
    s32 y;
    s32 z;
    s32 flags;
    unpack_stream_values((u8 *)owner + 0x1C, block, &x, &y, &z);
    block += 3;
    flags = *block++;
    if ((flags & 3) == 1)
    {
        s32 speed = *block;
        *block = (speed & 0x40) ? ((speed & 0xF) << 4) : (speed << 8);
        if (*block != 0)
            set_half_23e(obj, (s16)*block);
    }
    contacts_obj_start_move(obj, flags & 3, 1, x, y, z, ((u16 *)block)[0]);
    set_flag_a0_2(owner, obj, third, 0);
    return 0;
}

/* Script move block: if block[0] is set, its three positions are scaled by 16. Mode 1 decodes block[5] into a half-word value. Starts the move on obj; returns 1 when the contact probe is clear, otherwise sets flag a0 bit 2 on the owner and returns 0. */
u32 scale_and_probe_block(struct OwnerObj *owner, void *obj, void *rec, s32 *block)
{
    u32 hit;
    u32 result;
    if (block[0] != 0)
    {
        block[2] <<= 4;
        block[3] <<= 4;
        block[4] <<= 4;
    }
    if (((block[1] >> 1) & 3) == 1)
    {
        s32 value = block[5];
        block[5] = (value & 0x40) ? ((value & 0xF) << 4) : (value << 8);
        if (block[5] != 0)
            set_half_23e(obj, (s16)block[5]);
    }
    hit = contacts_obj_start_move(obj, (block[1] >> 1) & 3, block[1] & 1, block[2], block[3], block[4], ((u16 *)block)[10]);
    if ((u8)hit == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, obj, rec, 0);
        result = 0;
    }
    return result;
}


