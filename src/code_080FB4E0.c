#include "global.h"

struct OwnerState
{
    u8 filler0[0x888];
    u32 handles[0x46];
    u8 cur9A0;
    u8 mode9A1;
    u8 busy9A2;
    u8 flags9A3;
};

struct Slot
{
    u8 *obj;
    u8 filler4[0x14 - 4];
    s32 xFix;
    s32 yFix;
    u8 filler1C[0x3A - 0x1C];
    u16 scale;
    u8 flag0 : 1;
    u8 flagsRest : 7;
    u8 unk3D;
    u8 filler3E[0x40 - 0x3E];
};

struct ObjList
{
    u8 filler0[0x158];
    struct Slot *slots;
};

struct SlotTimer
{
    u8 filler0[0x9C];
    s32 word9C;
    u16 halfA0;
};

struct Owner
{
    u8 filler0[0x14];
    struct ObjList *list;
    u32 type;
    u8 filler1C[0x20 - 0x1C];
    u32 aux;
    struct OwnerState *state;
    u8 *entry;
};

/* The text tables in the var block gUnk_03000FC0: which of the sets in gText*Ptrs is in use */
struct VarBlockText
{
    u8 filler0[0x55C];
    u32 extraFlags; /* gTextExtraFlagPtrs[set] */
    u32 count;      /* gTextCountPtrs[set] */
    u32 kind;       /* gTextKindPtrs[set] */
    u32 mode;       /* gTextModePtrs[set] */
    u32 half;       /* gTextHalfPtrs[set] */
};

extern u8 *gUnk_03000FC0;
extern u8 gOwnerTypeCreateDestroy[]; /* handler table of the Owner task (Owner.type) */
extern u8 gStateTag[];
extern u32 gTextExtraFlagPtrs[];
extern u32 gTextCountPtrs[];
extern u32 gTextKindPtrs[];
extern u32 gTextModePtrs[];
extern u32 gTextHalfPtrs[];
extern u8 *gEffectState;
extern u8 *gMemRoutines;
extern u8 gUnk_03000C80[];
extern u8 gClaimKindTable[];

void clear_command_records(struct Owner *owner);
void owner_reset(struct Owner *owner);
void owner_release_handles(struct Owner *owner);
void clear_slot_rect(u8 *rect, u32 n);
void copy_map_rects(u8 *rects, u32 n);
void task_insert(struct Owner *owner, u32 prio, u32 arg);
void task_remove(struct Owner *owner, u32 arg);
u8 *heap_alloc_raw(u32 a, u32 size, u8 *tag);
void heap_free(u8 *p);
void free_ptr_pair(u8 *p, u32 n);
void release_obj_parts(u8 *p, u32 n);
void unpack_stream_values(u8 *a, u32 *stream, u32 *p1, u32 *p2, u32 *p3);
void tween_move_to(struct ObjList *list, u32 index, u32 flags, u32 one, u32 v1, u32 v2, s32 v3);
void release_obj_131c(u32 handle);
u32 claim_table_slot(u32 table, u32 a, u32 b, u32 c, s32 d, s32 e, u32 f);
void update_slot_bounds(u32 table, u32 index);

/* OwnerState.busy9A2: bit 0 set while handles are pushed, bits 1-7 the number of handles. */
struct HandleCount
{
    u8 busy : 1;
    u8 count : 7;
} __attribute__((packed));

struct SprBits11
{
    u8 lo : 6;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct FlagBit0
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct SpriteModeBits
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 hi5 : 5;
};

struct SprBits12
{
    u8 lo : 4;
    u8 b4 : 1;
    u8 hi : 3;
};

struct ObjBits20F
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

/* A field object as load_object_def fills it from its record and init_object_from_def copies it
   from another object: the flag bytes at 0x20C-0x20F (with a 3-bit field in bits 15-17 of the
   word) and the box sizes (8.8) from a gTeeheeValleyRodsAndOrbsAnim + 0x15E1E row. */
struct DefObj
{
    u8 filler0[0x55];
    u8 unk55;
    u8 filler56[0x20C - 0x56];
    u32 active : 1; /* 0x20C */
    u32 f20C_1 : 3;
    u32 f20C_4 : 1;
    u32 f20C_5 : 1;
    u32 f20C_6 : 1;
    u32 f20C_7 : 1;
    u32 f20D_0 : 1; /* 0x20D */
    u32 f20D_1 : 1;
    u32 f20D_2 : 1;
    u32 f20D_3 : 1;
    u32 f20D_4 : 1;
    u32 f20D_5 : 1;
    u32 f20D_6 : 1;
    u32 layers : 3; /* bits 15-17 */
    u32 f20E_2 : 1;
    u32 f20E_3 : 3;
    u32 f20E_6 : 1;
    u32 f20E_7 : 1;
    u32 f20F_0 : 1; /* 0x20F */
    u32 f20F_1 : 1;
    u32 f20F_2 : 1;
    u32 f20F_3 : 5;
    u8 filler210[0x216 - 0x210];
    u32 f216_0 : 1;
    u32 f216_1 : 1;
    u32 f216_2 : 6;
    u8 filler217[0x222 - 0x217];
    u8 unk222;
    u8 unk223;
    u8 filler224[0x228 - 0x224];
    u32 unk228;
    u32 unk22C;
    u8 filler230[0x272 - 0x230];
    u16 box272[6];
};

extern const u8 gTeeheeValleyRodsAndOrbsAnim[];

/* Sets the mirror bit (bit 6 of the sprite byte at +0x11). */
static inline void spr_set_b6(u8 *spr, u32 flag)
{
    ((struct SprBits11 *)(spr + 0x11))->b6 = flag;
}

void set_tween_anim(struct ObjList *list, u32 a, u32 b, u32 c);
void slot_load_object(struct Owner *owner, u32 index);
void slot_store_object(struct Owner *owner, u32 index);
void ensure_tween_sprite(struct ObjList *list, u32 a, u32 b);
u8 flags_vars_set_obj_state(u8 *owner1C, u32 a2, u8 *obj, u32 b, u32 c);
u32 sub_08122768(struct ObjList *list);
u32 tween_step(struct ObjList *list, u32 id);
void start_sub_obj(struct ObjList *list);
void start_sub_obj_display(struct ObjList *list);
void release_obj_slots(struct ObjList *list);
void update_sprite_obj(struct ObjList *list);
u32 restore_obj_word0(u8 *obj, u32 arg);
void reset_obj_params_b(u8 *obj, u8 *state, u32 arg, u32 zero, u32 one, u32 ff);
u32 record_advance(struct Owner *owner, u8 *rec);
u32 record_dispatch(struct Owner *owner, u8 *rec, u32 *buf);
void decode_stream_run(u8 *rec, u32 *buf, u8 *block, u8 *p3, u8 *p4, u32 advanced);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);

/* Script command "set slot flag": cmd[0] is the slot's index in the owner's object list, cmd[1] the
 * value for the slot's flag0 bit. */
u32 cmd_set_slot_flag(struct Owner *owner, u32 unused, u32 *cmd)
{
    owner->list->slots[cmd[0]].flag0 = cmd[1];
    return 1;
}

/* Script command: looks for an active record (bit 0 of +0xA0) whose key byte (+0xA4) is `key`. args[0] == 0
 * searches only record args[1]; otherwise all 12 records of the owner's state are searched. On a hit, cmd[0]
 * gets cmd[5] and the function returns 0; otherwise it returns 1. */
u32 cmd_find_record(struct Owner *owner, u32 *cmd, u32 *args, u8 key)
{
    u8 *rec = (u8 *)owner->state + 0xA8;
    u32 count = 12;
    s16 remaining;

    if (args[0] == 0)
    {
        rec += args[1] * 0xA8;
        count = 1;
    }
    remaining = count;
    if (remaining != 0)
    {
        do
        {
            if ((*(u16 *)(rec + 0xA0) & 1) != 0 && rec[0xA4] == key)
            {
                cmd[0] = cmd[5];
                return 0;
            }
            remaining--;
            rec += 0xA8;
        } while (remaining > 0);
    }
    return 1;
}

/* Script command: cmd[0] == 0 sets bit 4 of record cmd[1]'s u16 flags at +0x148, 1 clears it; other values do nothing. Returns 1. */
u32 cmd_set_next_flag4(struct Owner *owner, u32 unused, u32 *cmd)
{
    u16 flagBit = 4;
    u8 *rec = (u8 *)owner->state + (cmd[1] * 0xA8);

    u16 *flags;

    switch (cmd[0])
    {
    case 0:
        flags = (u16 *)(rec + 0x148);
        *flags |= flagBit;
        break;
    case 1:
        flags = (u16 *)(rec + 0x148);
        *flags &= 0xFFFB;
        break;
    default:
        return 1;
    }
    return 1;
}

/* Runs a script record while it is enabled (bit 0 of its flags at +0xA0): each step advances
   the record, decodes its next stream run into words, and dispatches it. Stops when the record
   ends or a dispatch returns 0. Returns 1 when the record ran, 0 when it's disabled. */
u32 run_record(struct Owner *owner, u8 *rec)
{
    u32 words[13];
    u32 advanced;

    if (((rec[0xA0] ^ 1) & 1) != 0)
        return 0;
    while ((advanced = (u8)record_advance(owner, rec)) == 0)
    {
        decode_stream_run(rec, words, gUnk_03000FC0, (u8 *)owner->state + 0x908,
                          (u8 *)owner->state + 0x99C, advanced);
        if ((u8)record_dispatch(owner, rec, words) == 0)
            break;
    }
    return 1;
}

/* Releases the handles pushed for this owner (cmd_push_handle), then clears the handle count
 * and the busy bit in OwnerState.busy9A2. */
void owner_release_handles(struct Owner *owner)
{
    s16 remaining = owner->state->busy9A2 >> 1;
    u32 *handle = owner->state->handles;

    if (remaining != 0)
    {
        do
        {
            if (*handle != 0)
            {
                release_obj_131c(*handle);
                *handle = 0;
            }
            remaining--;
            handle++;
        } while (remaining > 0);
    }
    owner->state->busy9A2 = owner->state->busy9A2 & 1;
    ((struct HandleCount *)&owner->state->busy9A2)->busy = 0;
}

/* Zeroes the owner's 13 command records (0xA8 bytes each, from owner->state) with the RAM fill routine. */
void clear_command_records(struct Owner *owner)
{
    s16 remaining = 13;
    u8 *rec = (u8 *)owner->state;

    do
    {
        ((void (*)(u32, u8 *, u32))gMemRoutines)(0, rec, 0xA8);
        rec += 0xA8;
        remaining--;
    } while (remaining > 0);
}

/* Ticks the timer of the object in owner's slot[index]: while the object's flag 0x08 is set, the
 * countdown at word9C runs; at zero the object gets flag 0x10 and the timer's halfA0 bit 0x20 flips. */
void tick_slot_timer(struct Owner *owner, struct SlotTimer *timer, u8 index)
{
    u8 *obj = owner->list->slots[index].obj;

    ((struct SpriteModeBits *)(obj + 0x12))->mode = 1;
    if (obj[0x12] & 8)
    {
        if (--timer->word9C == 0)
        {
            obj[0x12] |= 0x10;
            timer->halfA0 ^= 0x20;
        }
        ((struct SpriteModeBits *)(obj + 0x12))->mode = 0;
    }
}

/* Flips bit 1 of the word at +0xA0 of the script thread once the tween of object slot `slot` has finished. */
void toggle_on_motion_done(struct Owner *owner, u8 *thread, u8 slot)
{
    if ((u8)tween_step(owner->list, slot) == 1)
        *(u16 *)(thread + 0xA0) ^= 2;
}

/* Returns the owner state's mode byte (mode9A1): begin_state_mode sets it to 2, and the state scripts set it to 1 or 2. */
u8 state_mode(struct Owner *owner)
{
    return owner->state->mode9A1;
}

/* Stops the owner: resets it, releases its handles, and clears bit 0 of the word at +0x100 in the save block (gUnk_03000FC0). */
void owner_stop(struct Owner *owner)
{
    u32 *word;

    owner_reset(owner);
    owner_release_handles(owner);
    word = (u32 *)(gUnk_03000FC0 + 0x100);
    *word &= -2;
}

/* When the owner keeps its own 12 slot objects (flags9A3 bit 0), clears the mark byte 0x20 of each
 * one; then clears the owner's command records. */
void clear_slot_marks(struct Owner *owner)
{
    if (owner->state->flags9A3 & 1)
    {
        s16 remaining = 12;
        struct Slot *slot = owner->list->slots;

        do
        {
            if (slot->obj != 0)
                slot->obj[0x20] = 0;
            slot++;
            remaining--;
        } while (remaining > 0);
    }
    clear_command_records(owner);
}

void owner_reset_commands(struct Owner *owner)
{
    // Clears the owner's 13 command records, then resets its state.
    clear_command_records(owner);
    owner_reset(owner);
}

/* Starts the owner's state block on arg: resets the object parameters at owner+0x1C from the state,
 * then sets the state's mode to 2. */
void begin_state_mode(struct Owner *owner, u32 arg)
{
    reset_obj_params_b((u8 *)owner + 0x1C, (u8 *)owner->state, arg, 0, 1, 0xFF);
    owner->state->mode9A1 = 2;
}

/* Clears the owner's entry rectangles: slot 4 of its entry block is cleared, then the map rects
   selected by mask 0x10 are copied. */
void owner_clear_entries(struct Owner *owner)
{
    clear_slot_rect(owner->entry, 4);
    copy_map_rects(owner->entry, 0x10);
}

/* Destructor of the Owner task (the counterpart of owner_create): stops it, releases its aux pair,
   its object parts and its state block, points the var block's text tables back at their default
   set (0) and takes the task out of the task list. */
void owner_destroy(struct Owner *owner, u32 arg)
{
    struct VarBlockText *vars;

    owner->type = (u32)gOwnerTypeCreateDestroy;
    owner_stop(owner);
    if (owner->aux != 0)
    {
        free_ptr_pair((u8 *)owner->aux, 3);
        owner->aux = 0;
    }
    if (owner->entry != 0)
    {
        release_obj_parts(owner->entry, 3);
        owner->entry = 0;
    }
    heap_free((u8 *)owner->state);
    vars = (struct VarBlockText *)gUnk_03000FC0;
    vars->extraFlags = gTextExtraFlagPtrs[0];
    vars->count = gTextCountPtrs[0];
    vars->kind = gTextKindPtrs[0];
    vars->mode = gTextModePtrs[0];
    vars->half = gTextHalfPtrs[0];
    task_remove(owner, arg);
}

/* Constructor of the Owner task (the counterpart of owner_destroy): inserts it in the task list,
   allocates and clears its 0x9A8-byte state block and points the var block's text tables at
   set 2. */
struct Owner *owner_create(struct Owner *owner, u32 prio, u32 arg)
{
    u8 *state;
    struct VarBlockText *vars;

    task_insert(owner, (u8)prio, arg);
    owner->type = (u32)gOwnerTypeCreateDestroy;
    owner->entry = 0;
    owner->aux = 0;
    state = heap_alloc_raw(1, 0x9A8, gStateTag);
    owner->state = (struct OwnerState *)state;
    ((void (*)(u32, u8 *, u32))gMemRoutines)(0, state, 0x9A8);
    vars = (struct VarBlockText *)gUnk_03000FC0;
    vars->extraFlags = gTextExtraFlagPtrs[2];
    vars->count = gTextCountPtrs[2];
    vars->kind = gTextKindPtrs[2];
    vars->mode = gTextModePtrs[2];
    vars->half = gTextHalfPtrs[2];
    return owner;
}

extern const u32 gRecordPtrTable[];
void obj_set_or_add_pos(void *obj, s32 x, s32 y, s32 z, u32 copy, u32 add);
/* Fill an object from entry `index` of object definition `def`: its start position (each axis is a 4.8 fixed-point value: 11 bits of tile and 5 of fraction, with a sign bit), its flags and its layer count. */
struct DefObj *load_object_def(u16 def, u8 index, struct DefObj *obj)
{
    u8 *table_hdr;
    u8 *entry;
    s32 frac_x;
    s32 frac_y;
    s32 frac_z;
    s32 x;
    s32 y;
    s32 z;
    u32 enabled;
    u32 v;

    table_hdr = (u8 *)*(gRecordPtrTable + def);
    entry = table_hdr - ((table_hdr[7] << 8) | table_hdr[6]) + index * 20;
    frac_x = entry[3] & 0x1F;
    x = ((entry[0] << 4) + ((entry[3] & 0x10) ? (frac_x | ~0x1F) : frac_x)) << 8;
    frac_y = entry[4] & 0x1F;
    y = ((entry[1] << 4) + ((entry[4] & 0x10) ? (frac_y | ~0x1F) : frac_y)) << 8;
    frac_z = ((entry[4] >> 2) & 0x18) | (entry[3] >> 5);
    z = (((entry[2] & 0x7F) << 3) + ((entry[4] & 0x40) ? (frac_z | ~0x1F) : frac_z)) << 8;
    obj_set_or_add_pos(obj, x, y, z, 1, 0);
    enabled = entry[0x10] & 1;
    obj->active = enabled;
    obj->f20F_1 = enabled;
    obj->f20C_1 = (entry[0x10] >> 1) & 7;
    obj->f20C_4 = (entry[0x10] >> 4) & 1;
    obj->f20C_5 = (entry[0x10] >> 5) & 1;
    obj->f20C_6 = (entry[0x10] >> 6) & 1;
    obj->f20C_7 = (entry[0x10] >> 7) & 1;
    obj->f20D_0 = entry[0x11] & 1;
    obj->f20D_1 = (entry[0x11] >> 1) & 1;
    obj->f20D_3 = (entry[0x11] >> 2) & 1;
    obj->f20D_4 = (entry[0x11] >> 3) & 1;
    obj->f20D_2 = (entry[0x12] >> 7) & 1;
    obj->f20D_5 = (entry[0x11] >> 4) & 1;
    obj->f20D_6 = (entry[0x11] >> 5) & 1;
    obj->f20E_2 = (entry[0x11] >> 6) & 1;
    obj->f20E_3 = (entry[0x12] >> 3) & 7;
    obj->f20E_6 = (entry[0x11] >> 7) & 1;
    obj->f20E_7 = (entry[0x12] >> 6) & 1;
    v = entry[5] & 0x7F;
    obj->unk222 = (v == 0x7F) ? 0xFF : v;
    v = entry[6] & 0x3F;
    obj->unk223 = (v == 0x3F) ? 0xFF : v;
    obj->f216_1 = (entry[2] >> 7) & 1;
    obj->unk55 = entry[7];
    obj->unk228 = (entry[0xB] << 24) | (entry[0xA] << 16) | (entry[9] << 8) | entry[8];
    obj->unk22C = (entry[0xF] << 24) | (entry[0xE] << 16) | (entry[0xD] << 8) | entry[0xC];
    if ((obj->layers = entry[0x12] & 7) == 0)
    {
        obj->layers = 1;
        obj->f20F_2 = 0;
    }
    else
    {
        obj->f20F_2 = 1;
    }
    obj->f20F_0 = 1;
    return obj;
}

/* Sets obj up from definition entry `index` (9 bytes per entry in the table): six box limits in
   bytes 2-7 (each << 8), and the layer count in byte 0x12 (0 means one layer, not overlaid).
   The flags and values that don't come from the table are copied from `source`. */
void init_object_from_def(u8 index, struct DefObj *source, struct DefObj *obj)
{
    const u8 *entry;

    entry = gTeeheeValleyRodsAndOrbsAnim + 0x15E1E + index * 9;
    obj->active = 0;
    obj->f20F_1 = 0;
    obj->box272[3] = entry[5] << 8;
    obj->box272[4] = entry[6] << 8;
    obj->box272[5] = entry[7] << 8;
    obj->box272[0] = entry[2] << 8;
    obj->box272[1] = entry[3] << 8;
    obj->box272[2] = entry[4] << 8;
    obj->f20C_1 = source->f20C_1;
    obj->f20C_4 = source->f20C_4;
    obj->f20C_5 = source->f20C_5;
    obj->f20C_6 = source->f20C_6;
    obj->f20C_7 = source->f20C_7;
    obj->f20D_0 = source->f20D_0;
    obj->f20D_1 = source->f20D_1;
    obj->f20D_3 = source->f20D_3;
    obj->f20D_4 = source->f20D_4;
    obj->f20D_2 = source->f20D_2;
    obj->f20D_5 = source->f20D_5;
    obj->f20D_6 = source->f20D_6;
    obj->f20E_2 = source->f20E_2;
    obj->f20E_3 = source->f20E_3;
    obj->f20E_6 = source->f20E_6;
    obj->f20E_7 = source->f20E_7;
    obj->unk222 = source->unk222;
    obj->unk223 = source->unk223;
    obj->f216_1 = source->f216_1;
    obj->unk55 = source->unk55;
    obj->unk228 = source->unk228;
    obj->unk22C = source->unk22C;
    if ((obj->layers = entry[0x12] & 7) == 0)
    {
        obj->layers = 1;
        obj->f20F_2 = 0;
    }
    else
    {
        obj->f20F_2 = 1;
    }
    obj->f20F_0 = source->f20F_0;
}
