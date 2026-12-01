#include "global.h"

struct ObjList
{
    u8 filler0[0x28];
    void *entries[(0x208 - 0x28) / 4];
    u8 unk208;
    u8 filler209[0x25C - 0x209];
    u32 unk25C;
    u8 filler260[0x304 - 0x260];
    void *table304;
};

struct Bit0Only
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct Bit2Field
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

struct SpriteBits12
{
    u8 bit0 : 1;
    u8 field1 : 2;
    u8 rest : 5;
};

struct Flags8
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SubBits11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* One motion slot, 0x20 bytes each: four at gEffectState + 0x2A0. target is the entity it moves
 * (its list index + 4), or gEffectState's +0x548 byte for the scene's own target. */
struct MotionSlot
{
    u8 filler0[0x1C];
    u8 target;
    u8 filler1D[0x20 - 0x1D];
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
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

void obj_set_state(void *obj, u32 state);
void obj_sync_sub_slot(void *obj, u32 value);
void obj_set_cell_coord(void *ent, u32 cell, u32 arg);

struct OwnerObj
{
    u8 filler0[0x14];
    struct ObjList *list;
};

struct ObjEntry
{
    u8 filler0[0x25C];
    u32 unk25C;
};

struct TaskNode
{
    u8 filler0[0x18];
    void *desc;
};

struct TaskDesc
{
    u32 unk0;
    u32 unk4;
    u16 offset8;
    u16 unkA;
    void *callback;
};

extern const struct TaskDesc gTaskDescA;
extern const struct TaskDesc gDefaultTaskDesc;
extern void *gUnk_03000FD4;

void task_remove(void *node, u32 mode);
void task_insert(void *node, u32 kind, u32 data);
void heap_free_b(void *p);

void call_9a20_pair(struct ObjList *list, u32 mode);
void process_obj_item_list(struct ObjList *list);
void obj_request_entry(void *obj, u32 request);
void obj_apply_state_a(void *obj);
void obj_commit_sprite(void *obj);
void obj_activate_sprite(void *obj);
void create_state_sprite(void *table, u32 value);
void map_anim2_start_0805BCCC(void *table, u32 value);
void map_layer3_entry(void *table, u32 value);
void set_state_sprite_value(void *table, u32 a, u32 b);
u32 sub_0803C51C(struct ObjList *list);
u32 obj_flag_291_bit0(struct ObjList *list);
u32 object_mode_check(struct ObjList *list);
void set_obj_12c_field(struct ObjList *list, s32 value);
void set_obj_flags_12c_bit0(struct ObjList *list);
void set_obj_fc_state(struct ObjList *list, s32 value);
void call_7380_for_state(struct ObjList *list);
void set_scene_loaded(struct ObjList *list);
void set_scene_flag_20(struct ObjList *list);
void obj_set_sprite_slot(void *obj, u32 slot);
void obj_release_entry(void *obj, u32 flag);
void obj_entry_release(void *obj);
void obj_entry_activate(void *obj);
void set_sub_pair_action(struct ObjList *list, u32 a, u32 b);
void reset_obj_fc(struct ObjList *list, u32 b);
void finish_obj_fc(struct ObjList *list);
void obj_set_move_params(void *obj, u32 a, u32 b, s32 c, u32 d);
void set_var(u32 a, void *b, void *c, u32 d, s32 e, u32 f);
void set_object_mode(struct ObjList *list, u32 mode, u32 a, u32 packed, u32 x, u32 y);
void set_flag(u32 a, u32 b, u32 c, u32 d);
void obj_set_motion_a_08046AA4(void *obj, u32 a, u32 b, s32 c, u32 d);
void obj_set_motion_b(void *obj, u32 a, u32 b, s32 c, u32 d);
u32 build_menu_list(u32 a, u32 b, u32 c);
u32 char_menu_list(u32 a, u32 b, u32 c);
u32 obj_has_pending_bits(struct ObjList *list);
void tick_obj_timer(void *timer, void *state);
u32 contacts_obj_start_move(void *a, u32 b, u32 c, s32 d, s32 e, s32 f, u32 g);
void obj_set_move(void *obj, u32 v, u32 b);
void obj_set_limit(void *obj, s32 v);
void obj_stop_motion(void *obj);
void set_flag_a0_2(void *a, void *b, u8 *p, u32 c);
void *tile_ptr_at(void *table, s32 x, s32 y);
void obj_set_or_add_pos(void *obj, s32 a, s32 b, s32 c, u32 d, u32 e);
void camera_track_entity(void *list, u32 field, u32 zero);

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
void swap_sub_pair(struct ObjList *list, s32 a);
void start_sub_pair_step(struct ObjList *list, s32 a);
void set_208_bit1_copy_100(struct ObjList *list);
void clear_208_bit1_set_351_bit6(struct ObjList *list);
void pair_start_state_27(struct ObjList *list);
void pair_start_state_2a(struct ObjList *list);
u32 sub_0803C4B4(struct ObjList *list);
u32 sub_0803C47C(struct ObjList *list);
void shift_sub_pair_frames(struct ObjList *list);
void reset_sub_pair(struct ObjList *list);
void clear_sub_pair(struct ObjList *list);
void probe_sub_pair_target(struct ObjList *list, u32 level);
void apply_test_level(struct ObjList *list);
void advance_sub_a_state(struct ObjList *list);
void set_sub_pair_state_b2(struct ObjList *list);
void pair_set_mode(struct ObjList *list, u32 mode, u32 flag);
u32 direction_octant(void *root, s32 x0, s32 y0, s32 x1, s32 y1);
void set_half_23e(void *obj, s16 v);
void unpack_stream_values(void *src, s32 *block, s32 *a, s32 *b, s32 *c);
void entity_camera_offset(void *list, u32 mode, s32 *x, s32 *y);
void sprites_obj_set_move_target(void *list, u32 type, u32 one, s32 x, s32 y, s32 z);
void object_setup_wipe(void *list, u32 mode, u32 a, s32 x, s32 y);

typedef u32 (*KindHandler)(struct ObjList *list, void *slot);
extern const u32 gKindHandlerTable[];

extern u8 *gEffectState;
extern u8 *gUnk_03000FC0;
extern u8 gUnk_03000DD0[];
extern const u8 gLayer3Table[];

void obj_clear_flags_2b5_30(void *obj);
void obj_clear_flags_2b5_c0(void *obj);
void obj_clear_flags_2b6_30(void *obj);
u8 obj_flags_2b5_30_set(void *obj);
u8 obj_flags_2b5_c0_set(void *obj);
u8 obj_flags_2b6_30_set(void *obj);

u8 flags_vars_set_obj_state(void *root, void *dst, void *obj, u32 state, u32 zero);

typedef void (*ObjMethod)(void *self, u32 arg);

struct MethodEntry
{
    s16 offset;
    u16 unk2;
    ObjMethod fn;
};

struct SubObj
{
    u8 filler0[0x11];
    u8 unk11;
    u8 unk12;
    u8 filler13[0x21 - 0x13];
    u8 unk21;
};

struct Entity
{
    u8 filler0[0x214];
    u8 unk214;
    u8 unk215;
    u8 filler216[0x294 - 0x216];
    struct SubObj *sub294;
    u8 filler298[0x338 - 0x298];
    u8 *unk338;
};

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
    if ((*threadFlags & 0x100) && (u8)obj_has_pending_bits((*self)->list) == 0)
        *threadFlags ^= 0x100;
    if (*(u16 *)(thread + 0xa0) & 0x10)
        tick_obj_timer((u8 *)*self + 0x1c, thread);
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
        desc_words[4] = (u16)(slot - node_base + gTaskDescA.offset8);
    }
    if (flags & 2)
    {
        (*(struct TaskNode **)slot)->desc = (void *)&gDefaultTaskDesc;
        task_remove(*(struct TaskNode **)slot, 0);
    }
    if (flags & 1)
        heap_free_b(slot);
}

/* Attaches a task to a slot. With attach != 0 the slot holds a new node inside its own memory, linked to the
 * task list with the given kind and data. Either way the node takes descriptor A; without attach it gets a
 * stack copy of that descriptor, with its 16-bit offset field (index 4) rebased to the slot. Remembers the
 * slot in gUnk_03000FD4 and returns it. */
void *task_slot_attach(u8 *slot, u32 attach, u32 kind, u32 data)
{
    u8 kind_byte = kind;
    if (attach != 0)
    {
        struct TaskNode *node = (struct TaskNode *)(slot + 4);
        *(struct TaskNode **)slot = node;
        task_insert(node, kind_byte, data);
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
        desc_words[4] = (u16)(slot - node_base + gTaskDescA.offset8);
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
    register struct OwnerObj *self asm("r5") = owner;
    register s32 *cursor asm("r3") = args;
    register u8 **state asm("r2") = &gEffectState;
    register s32 offset asm("r0") = *cursor++ * 44 + 800;
    register u8 *baseState asm("r1") = *state;
    register u8 *record asm("r4") = baseState + offset;
    u32 flags = *cursor++;
    register u32 one asm("r2") = 1;
    u8 *slot = record + ((flags & one) * 16 + 12);

    if (flags & 2)
    {
        register u8 *listBytes asm("r0") = (u8 *)self->list;
        register u32 countOffset asm("r5") = 0x10B;
        register u8 *countByte asm("r1") = listBytes + countOffset;
        register s32 entryId asm("r0") = *cursor;
        if (entryId >= *countByte)
        {
            register u32 newBits asm("r2");
            register u32 oldBits asm("r1");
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
u32 set_var_from_halfwords(struct OwnerObj *owner, u8 *dst, s16 *args, u32 value)
{
    u8 *target = dst + 0x18;
    u8 *vars = gUnk_03000FC0 + 0x38C;
    set_var(value, target, vars, 0, args[0], *(u16 *)((u8 *)owner->list + 0x11E));
    return 1;
}

/* VM command 181: stores the map tile at the point (args[2], args[3]) of the owner's tile table
   in variable args[0]. The point is shifted down 4 bits first when args[1] is set. `state` is the
   effect state that set_var works on. */
u32 set_var_from_point(struct OwnerObj *owner, u8 *thread, s32 *args, u32 state)
{
    u8 *vars;
    void *tile;
    u8 *slot;

    if (args[1] != 0)
    {
        args[2] >>= 4;
        args[3] >>= 4;
    }
    tile = tile_ptr_at(owner->list->table304, ((s16 *)args)[4], ((s16 *)args)[6]);
    slot = thread + 0x18;
    vars = gUnk_03000FC0 + 0x38C;
    set_var(state, slot, vars, 0, ((s16 *)args)[0], (u32)tile);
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
u32 cmd_set_var_direction(struct OwnerObj *owner, u8 *dst, struct VarDirCmd *cmd, u32 var_mid)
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
    set_var(var_mid, slot, saveFlags, 0, cmd->var, direction);
    return 1;
}

/* Script command: while the word at flag_ref is clear (0), runs the owner's item list
 * (process_obj_item_list). Returns 1 either way, so the script goes on. */
u32 process_list_if_idle(struct OwnerObj *owner, void *unused, u32 *flag_ref)
{
    if (*flag_ref == 0)
        process_obj_item_list(owner->list);
    return 1;
}

/* Returns 1 when neither pair sub of the owner's list is busy (state past 12). Otherwise copies
 * record word 5 into word 0 and returns 0. */
u32 list_query_copy_word(struct OwnerObj *owner, u32 *record)
{
    u32 result;
    if ((u8)sub_0803C51C(owner->list) == 0)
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
    if ((u8)obj_flag_291_bit0(owner->list) == 0)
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
        set_sub_pair_action(owner->list, *args, 0);
        break;
    case 1:
        reset_obj_fc(owner->list, 0);
        break;
    case 2:
        finish_obj_fc(owner->list);
        break;
    }
    return 1;
}

/* Command handler: passes the command's mode to the owner's object list, except for mode 5 (which is skipped). Always returns 1. */
u32 obj_mode_notify(struct OwnerObj *owner, void *unused, u32 *cmd)
{
    u32 mode = *cmd;
    if (mode != 5)
        call_9a20_pair(owner->list, mode);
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
        shift_sub_pair_frames(owner->list);
        break;
    case 6:
        reset_sub_pair(owner->list);
        break;
    case 7:
        clear_sub_pair(owner->list);
        break;
    case 8:
        probe_sub_pair_target(owner->list, 1);
        break;
    case 9:
        apply_test_level(owner->list);
        break;
    case 10:
        advance_sub_a_state(owner->list);
        break;
    case 11:
        set_sub_pair_state_b2(owner->list);
        break;
    default:
        pair_set_mode(owner->list, mode, 0);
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
            pair_start_state_27(owner->list);
            break;
        case 1:
            /* 1 while the pair is still in state 0x27/0x28 */
            if ((u8)sub_0803C4B4(owner->list) != 0)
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
            pair_start_state_2a(owner->list);
            break;
        case 1:
            /* 1 while the pair is still in state 0x2A/0x2B */
            if ((u8)sub_0803C47C(owner->list) != 0)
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
        set_scene_loaded(owner->list);
        break;
    case 1:
        set_scene_flag_20(owner->list);
        break;
    }
    return 1;
}

/* Script command: args[0] is the value for the object's state12C field, except -0x20, which sets its bit 0 instead. */
u32 obj_12c_command(struct OwnerObj *owner, void *unused, s32 *args)
{
    s32 value = *args;
    if (value != -0x20)
        set_obj_12c_field(owner->list, value);
    else
        set_obj_flags_12c_bit0(owner->list);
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
        set_obj_fc_state(owner->list, mode);
        break;
    case 2:
        call_7380_for_state(owner->list);
        break;
    }
    return 1;
}

/* Command handler: if object_mode_check() reports 1 for the owner's list, copies args[5] to args[0] and
 * returns 0; otherwise returns 1. */
u32 obj_mode_check_copy(struct OwnerObj *owner, u32 *args)
{
    u32 result;
    if ((u8)object_mode_check(owner->list) != 1)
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
    set_object_mode(list, mode, drawArgA, drawArgB, ((u16 *)block)[10], ((u16 *)block)[12]);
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
    set_object_mode(list, mode, block[1], limit, ((u16 *)block)[4], ((u16 *)block)[6]);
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
        entity_camera_offset(owner->list, (*(u8 **)((u8 *)owner->list + 0x200))[ENTITY_LIST_INDEX], &x, &y);
        object_setup_wipe(owner->list, mode + 6, *args, (s16)x, (s16)(y - 16));
        return 1;
    default:
        mode = *args;
        break;
    }
    set_object_mode(owner->list, mode, *args, limit, 0xFFFF, 0xFFFF);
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
                if (obj[ENTITY_LIST_INDEX] + 4 == slot->target)
                {
                    dst[0] = dst[5];
                    return 0;
                }
            }
            else if (gEffectState[0x548] == slot->target)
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
    entity_camera_offset(owner->list, bit, &x, &y);
    sprites_obj_set_move_target(owner->list, args[0] + 1, 1, x - 0x78, y - 0x64, ((s16 *)args)[2]);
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
    register s32 *block asm("r5") = args;
    register s32 flags asm("r3");
    register s32 bits asm("r0");
    register u32 mode asm("r1");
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
    sprites_obj_set_move_target(owner->list, (flags >> 1) & 3, flags & 1,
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

void sprites_obj_set_move_target(void *list, u32 type, u32 one, s32 x, s32 y, s32 z);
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
    register u32 flags asm("r1") = block[0];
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
    obj_set_or_add_pos(obj, args->x << 8, args->y << 8, args->z << 8, args->warp, args->relative);
    listFocus = 0;
    if (*((u8 *)owner->list + 0xF8) & 0x40)
    {
        u32 field = ((u32)*(u16 *)((u8 *)owner->list + 0xFA) << 22) >> 27;
        if (field == *(obj + ENTITY_LIST_INDEX))
            listFocus = 1;
    }
    if (listFocus & args->warp)
        camera_track_entity(owner->list, *(obj + ENTITY_LIST_INDEX), 0);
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

/* Script command: block[0] is an index into the owner's list, block[1] the action on that object's
 * menu entry: 0 releases it and restores its palette, 1 releases its entry mark, 2 activates the
 * entry mark. Always returns 1. */
u32 obj_entry_command(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 index = *block++;
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    void *obj = *(void **)(base + 0x28);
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
u32 obj_request_command(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 entryIndex = *block++;
    u32 list = (u32)owner->list;
    u32 entryAddr = entryIndex * 4 + list;
    obj_request_entry(*(void **)(entryAddr + 0x28), *(u16 *)block);
    return 1;
}

/* Script command 121: runs the entry action picked by args[0]: 0 releases the entry with flag 1,
   1 releases it, 2 activates it. Always returns 1. */
u32 obj_entry_mode(void *unused0, void *obj, void *unused2, s32 *args)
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

/* Script command: passes the halfword at args[0] to obj_request_entry for obj. The first and third arguments are unused by it; returns 1. */
u32 obj_request_halfword(void *unused0, void *obj, void *unused2, u16 *args)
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
u32 obj_state_entry(struct OwnerObj *owner, void *unused, u32 *args)
{
    struct Entity *target;
    target = ((struct Entity **)((u8 *)owner->list + 0x28))[args[0]];
    obj_set_state(target, 1);
    obj_sync_sub_slot(target, args[3]);
    obj_set_cell_coord(target, args[1], 0);
    if (args[3] != 0)
        ((struct Flags8 *)&target->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&target->unk214)->bit7 = 0;
    {
        struct { u8 pad[0xF8]; u16 flags; } *fo = (void *)target;
        fo->flags |= 0x200;
    }
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (u8 *)target + 0x58, target->sub294, (u8)args[3], (u8)args[2]);
}

/* Sets an object's state from its setup block: block[0] is its cell coordinate, block[2]
   picks the sub slot (and which of the object's two flag bits is cleared), block[1] is passed
   on to flags_vars_set_obj_state. Marks the destination's flags 0x200 (bit 9) on the way. */
u32 obj_state_direct(struct OwnerObj *owner, struct Entity *obj, u8 *dst, s32 *block)
{
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, block[2]);
    obj_set_cell_coord(obj, block[0], 0);
    if (block[2] != 0)
        ((struct Flags8 *)&obj->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    {
        struct { u8 pad[0xA0]; u16 flags; } *fo = (void *)dst;
        fo->flags |= 0x200;
    }
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, dst, obj->sub294, (u8)block[2], (u8)block[1]);
}

/* Command: resets the object in slot args[0] of the owner's list to state 0 at cell args[1] (load flags
   args[2]), clears its bit7 and its sub-record's field1, and toggles the sub-record's bit6 by args[3]. Returns 1. */
u32 obj_reset_command(struct OwnerObj *owner, u32 unused, u32 *args)
{
    struct Entity *obj;
    u32 slot = args[0];
    u32 list = (u32)owner->list;
    u32 entry = slot * 4 + list;
    obj = *(struct Entity **)(entry + 0x28);
    obj_set_state(obj, 0);
    obj_sync_sub_slot(obj, 0);
    obj_set_cell_coord(obj, args[1], args[2]);
    ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    ((struct SpriteBits12 *)&obj->sub294->unk12)->field1 = 0;
    {
        u32 bit = ((struct SubBits11 *)obj->sub294)->bit6;
        bit ^= args[3];
        ((struct SubBits11 *)obj->sub294)->bit6 = bit;
    }
    return 1;
}

/* State-table entry: takes the object at index block[0] of the owner's list, sets it to state 1, puts it
 * at sub-slot block[3] and cell coordinate block[1], clears its bit (bit 0 of unk215 when block[3] is
 * set, bit 7 of unk214 otherwise), and returns the result of flags_vars_set_obj_state with block[2]. */
u32 obj_state_entry_plain(struct OwnerObj *owner, void *unused, u32 *block)
{
    struct Entity *obj;
    obj = ((struct Entity **)((u8 *)owner->list + 0x28))[block[0]];
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, block[3]);
    obj_set_cell_coord(obj, block[1], 0);
    if (block[3] != 0)
        ((struct Flags8 *)&obj->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (u8 *)obj + 0x58, obj->sub294, (u8)block[3], (u8)block[2]);
}

u8 flags_vars_set_obj_state(void *root, void *dst, void *obj, u32 state, u32 zero);
/* Script command: entry args[0] of the owner's object list is set to state 0 and synced; its placement
   method (0x90 table entry) runs with args[1]; it moves to cell args[2] / args[3]; then its sub-object's
   bit 6 is flipped when args[4] is set (XOR). Always returns 1. */
u32 obj_routine_entry(struct OwnerObj *owner, void *unused, s32 *args)
{
    u32 index = args[0];
    u32 list_addr = (u32)owner->list;
    u32 slot_addr = index * 4 + list_addr;
    struct Entity *entity = *(struct Entity **)(slot_addr + 0x28);
    struct MethodEntry *method;
    obj_set_state(entity, 0);
    obj_sync_sub_slot(entity, 0);
    method = (struct MethodEntry *)(entity->unk338 + 0x90);
    method->fn((u8 *)entity + method->offset, (u8)args[1]);
    obj_set_cell_coord(entity, args[2], args[3]);
    ((struct SpriteBits12 *)&entity->sub294->unk12)->field1 = 0;
    {
        u32 bit6 = ((struct SubBits11 *)entity->sub294)->bit6;
        bit6 ^= args[4];
        ((struct SubBits11 *)entity->sub294)->bit6 = bit6;
    }
    return 1;
}

/* Places the list entry args->index of the owner's object list: sets its state to 1, syncs its sub slot,
 * calls the placement method from its method table (the 0x98 entry when args->unk10 is set, else 0x90)
 * with args->unk4, sets its cell coordinate to args->unk8, then returns the flags_vars result. */
u32 cmd_place_list_entry(struct OwnerObj *owner, void *unused, struct ListEntryArgs *args)
{
    struct Entity *entity;
    u32 index = args->index;
    struct ObjList *list = owner->list;

    entity = *(struct Entity **)((u8 *)list + 0x28 + (index << 2));
    obj_set_state(entity, 1);
    obj_sync_sub_slot(entity, 0);
    if (args->unk10 != 0)
    {
        struct MethodEntry *method = (struct MethodEntry *)(entity->unk338 + 0x98);
        method->fn((u8 *)entity + method->offset, args->unk4);
    }
    else
    {
        struct MethodEntry *method = (struct MethodEntry *)(entity->unk338 + 0x90);
        method->fn((u8 *)entity + method->offset, args->unk4);
    }
    obj_set_cell_coord(entity, args->unk8, 0);
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (u8 *)entity + 0x58, entity->sub294, (u8)args->unk10, (u8)args->unkC);
}

/* Command handler: reads an entry index (u32) from the command block, then sets that entry's object state to the byte after it. */
u32 obj_set_state_entry(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 index = *block++;
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    obj_set_state(*(void **)(base + 0x28), *(u8 *)block);
    return 1;
}

/* Command handler: reads an entry index (u32) from the command block, then applies that entry's pending object state (obj_apply_state_a). Returns 1. */
u32 cmd_apply_list_entry(struct OwnerObj *owner, void *unused, u32 *cmd)
{
    u32 index = cmd[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    obj_apply_state_a(*(void **)(base + 0x28));
    return 1;
}

/* Effect command for a pair of subs. block[0] is the wanted state (0xFF clears it), block[1] the
   sub. When the pair's bit 1 differs from the wanted state, the pair is swapped if its bit 4 (moves
   together) is set, otherwise a sub step starts. The state is then stored in the effect state at
   0x528. Always returns 0. */
u32 obj_sub_pair_command(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 want = block[0];
    int bit4;
    u32 stored;
    u8 *state;

    if (want != 0xFF)
    {
        u32 pairFlags = owner->list->unk208;

        if (((pairFlags << 29) >> 31) != want)
        {
            bit4 = 0x10;
            bit4 = pairFlags & bit4;
            if (bit4 != 0)
            {
                swap_sub_pair(owner->list, block[1]);
            }
            else
            {
                start_sub_pair_step(owner->list, block[1]);
            }
        }
        stored = block[0];
        set_208_bit1_copy_100(owner->list);
    }
    else
    {
        stored = 0xFF;
        clear_208_bit1_set_351_bit6(owner->list);
    }
    state = gEffectState;
    *(u32 *)(state + 0x528) = stored;
    return 0;
}

/* Reads a state command from the script block: block[0] and block[1] are the
 * cell coordinates (block[0] == 0xFF means the sub-object's default value,
 * unk21), and block[2] toggles bit6 of the sub-object's flags. Returns 1. */
u32 obj_state_read_command(void *unused0, struct Entity *obj, void *unused2, u32 *block)
{
    obj_set_state(obj, 0);
    if (block[0] == 0xFF)
        block[0] = obj->sub294->unk21;
    obj_sync_sub_slot(obj, 0);
    obj_set_cell_coord(obj, block[0], block[1]);
    ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    {
        u32 bit = ((struct SubBits11 *)obj->sub294)->bit6;
        bit ^= block[2];
        ((struct SubBits11 *)obj->sub294)->bit6 = bit;
    }
    return 1;
}

/* Script command set-object-state. args: [0] cell (frame index), [1] flip, [2] wait. Puts the object on its
 * cell, syncs its sub-slot to the wait flag, clears the matching flag (bit 0 of unk215 when waiting, bit 7
 * of unk214 otherwise), and returns flags_vars_set_obj_state's result for the script. */
u32 cmd_set_obj_state(struct OwnerObj *owner, struct Entity *obj, u8 *dst, u32 *args)
{
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, args[2]);
    obj_set_cell_coord(obj, args[0], 0);
    if (args[2] != 0)
        ((struct Flags8 *)&obj->unk215)->bit0 = 0;
    else
        ((struct Flags8 *)&obj->unk214)->bit7 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, dst, obj->sub294, (u8)args[2], (u8)args[1]);
}

/* Script command place-object-toggle: sets the object to state 0 and saves its animation in sub-slot 0,
 * calls the object's method (table entry 0x90) with args[0] as a byte, puts the object on cell args[1]
 * with load flags args[2], and flips the sub-object's flip bit by args[3]. Returns 1. */
u32 cmd_place_object_toggle(struct OwnerObj *owner, struct Entity *obj, u8 *dst, u32 *args)
{
    struct MethodEntry *method;
    obj_set_state(obj, 0);
    obj_sync_sub_slot(obj, 0);
    method = (struct MethodEntry *)(obj->unk338 + 0x90);
    method->fn((u8 *)obj + method->offset, *(u8 *)args);
    obj_set_cell_coord(obj, args[1], args[2]);
    {
        u32 flip = ((struct SubBits11 *)obj->sub294)->bit6;
        flip ^= args[3];
        ((struct SubBits11 *)obj->sub294)->bit6 = flip;
    }
    return 1;
}

/*
 * Script command: sets the object to state 1 and syncs its sub slot to args[3]. Then it calls the
 * object's method (table entry 0x98 when args[3] is set, 0x90 otherwise) with the byte in args[0],
 * places the object at cell args[1], and returns flags_vars_set_obj_state's result for the script
 * (args[0xC] and args[8] are its value and bit).
 */
u32 cmd_set_obj_state_b(u8 *owner, u8 *obj, u32 *dst, u32 *args)
{
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, args[3]);
    if (args[3] != 0)
    {
        u8 *method = *(u8 **)(obj + 0x338) + 0x98;

        ((void (*)(void *, u32))*(void **)(method + 4))(obj + *(s16 *)method, ((u8 *)args)[0]);
    }
    else
    {
        u8 *method = *(u8 **)(obj + 0x338) + 0x90;

        ((void (*)(void *, u32))*(void **)(method + 4))(obj + *(s16 *)method, ((u8 *)args)[0]);
    }
    obj_set_cell_coord(obj, args[1], 0);
    return (u8)flags_vars_set_obj_state(owner + 0x1C, dst, *(void **)(obj + 0x294), ((u8 *)args)[0xC], ((u8 *)args)[8]);
}

/* Command handler: *kind 0 spends the hit block obj (obj_commit_sprite), *kind 1 makes it hittable
   again (obj_activate_sprite). Always returns 1. */
u32 cmd_commit_or_activate(void *unused0, void *obj, void *unused2, u32 *kind)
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
u32 cmd_toggle_flag(struct OwnerObj *owner, struct Entity *obj, void *unused, volatile u32 *block)
{
    u32 index = *block;
    if (index != 0x3F)
        obj = ((struct Entity **)((u8 *)owner->list + 0x28))[index];
    ++block;
    {
        u32 flip = ((struct SubBits11 *)obj->sub294)->bit6;
        flip ^= *block;
        ((struct SubBits11 *)obj->sub294)->bit6 = flip;
    }
    return 1;
}

void entity_camera_offset(void *list, u32 mode, s32 *x, s32 *y);
void object_setup_wipe(void *list, u32 mode, u32 a, s32 x, s32 y);
/* Script command "set sprite slot": block[0] picks the object (an index into the owner's object list;
 * 0x3F means the object passed in), block[1] is the sprite slot to give it (obj_set_sprite_slot). */
u32 cmd_set_sprite_slot(struct OwnerObj *owner, void *obj, void *unused, volatile u32 *block)
{
    register struct OwnerObj *self asm("r2") = owner;
    register void *target asm("r4") = obj;
    u32 listIndex = *block;
    if (listIndex != 0x3F)
        target = ((struct ObjList *)((u8 *)self->list + listIndex * 4))->entries[0];
    ++block;
    obj_set_sprite_slot(target, *block);
    return 1;
}

void obj_clear_flags_2b5_30(void *obj);
void obj_clear_flags_2b5_c0(void *obj);
void obj_clear_flags_2b6_30(void *obj);
u8 obj_flags_2b5_30_set(void *obj);
u8 obj_flags_2b5_c0_set(void *obj);
u8 obj_flags_2b6_30_set(void *obj);
/* Command 84: block[0] picks flags2B6 bit 7 (nonzero) or bit 6 (zero); block[1] is the bit's new value. */
u32 cmd_set_obj_bit(void *owner, u8 *obj, void *thread, u32 *block)
{
    if (*block++ != 0)
    {
        u32 on = *block;
        struct Flags8 *flags = (struct Flags8 *)(obj + 0x2B6);

        flags->bit7 = on;
    }
    else
    {
        u32 on = *block;
        struct Flags8 *flags = (struct Flags8 *)(obj + 0x2B6);

        flags->bit6 = on;
    }
    return 1;
}

/* Script command: copies one word from *src to *dst (the thread's variable) and continues. The owner is not used. */
u32 copy_word(void *unused, u32 *dst, u32 *src)
{
    *dst = *src;
    return 1;
}

/* Effect script command: if the id of the last started script (u16 at gEffectState + 0x54C) equals args[0], copies args[1] to *out. Always returns 1. */
u32 cmd_copy_if_equal(void *ctx, u32 *out, u32 *args)
{
    u32 cur = *(u16 *)((u8 *)gEffectState + 0x54C);
    u32 expect = *args++;
    if (cur == expect)
        *out = *args;
    return 1;
}

/* Script command: sets variable args[0] to bit 0 of the u16 at +0xA0 of the gEffectState block that
 * args[1] picks (0: gEffectState itself, 1: +0x1F8, 2: +0xA8, 3: +0x150). Returns 1. */
u32 cmd_set_var_from_flag(void *unused0, u8 *dst, s32 *args, u32 value)
{
    s32 kind = args[1];
    u8 *base;
    u8 *vars;
    u8 *target;
    switch (kind)
    {
    case 0:
        base = gEffectState;
        break;
    case 1:
        base = gEffectState + 0x1F8;
        break;
    case 2:
        base = gEffectState + 0xA8;
        break;
    case 3:
        base = gEffectState + 0x150;
        break;
    }
    target = dst + 0x18;
    vars = gUnk_03000FC0 + 0x38C;
    set_var(value, target, vars, 0, ((s16 *)args)[0], *(u16 *)(base + 0xA0) & 1);
    return 1;
}

/* Script command: copies the command's next word to *dst when bit 0 of the flags (+0xA0) of the chosen
 * script thread is set. The first word picks the thread: 0 is thread 0, 1 thread 3, 2 thread 1, 3 thread 2
 * (threads are 0xA8 bytes apart in gEffectState). Always returns 1, so the script goes on. */
u32 cmd_copy_if_flag(struct OwnerObj *owner, u32 *dst, s32 *args)
{
    u8 *thread = (u8 *)owner;
    s32 threadIndex = *args++;
    switch (threadIndex)
    {
    case 0:
        thread = gEffectState;
        break;
    case 1:
        thread = gEffectState + 0x1F8;
        break;
    case 2:
        thread = gEffectState + 0xA8;
        break;
    case 3:
        thread = gEffectState + 0x150;
        break;
    }
    if (*(u16 *)(thread + 0xA0) & 1)
        *dst = *args;
    return 1;
}
