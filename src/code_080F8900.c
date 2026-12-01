#include "global.h"

u32 apply_obj_mode(void *, void *, void *);
u32 binary_op_and_set_var(void *, void *, void *, void *, void *, void *);
u32 branch_if_list_entry(void *, void *, void *, void *);
u32 branch_if_state_bit(void *, void *, void *, void *);
u32 bump_or_branch_record(void *, void *, void *, void *);
u32 call_b0c0(void *, void *, void *);
u32 clear_list_entry(void *, void *, void *, void *);
u32 cmd_aux_entry(void *, void *, void *);
u32 cmd_find_record(void *, void *, void *, u32);
u32 cmd_latch_when_free(void *, void *);
u32 cmd_latch_when_ready(void *, void *);
u32 cmd_list_mode(void *, void *, void *);
u32 cmd_list_toggle(void *, void *, void *);
u32 cmd_obj_op_ae49(void *, void *, void *);
u32 cmd_obj_setup_global(void *, void *, void *);
u32 cmd_object_op_cur(void *, void *, void *);
u32 cmd_place_obj_flags3(void *, void *, void *);
u32 cmd_place_obj_sync(void *, void *, void *);
u32 cmd_place_object(void *, void *, void *);
u32 cmd_place_slot_flags(void *, void *, void *);
u32 cmd_place_sprite(void *, void *, void *, void *);
u32 cmd_push_handle(void *, void *, void *);
u32 cmd_read_store(void *, void *, void *, void *);
u32 cmd_reset_next_record(void *, void *, void *);
u32 cmd_set_mode_1(void *, void *, void *);
u32 cmd_set_next_flag4(void *, void *, void *);
u32 cmd_set_obj_flags_list2(void *, void *, void *);
u32 cmd_set_object_flags_list(void *, void *, void *);
u32 cmd_set_pos_for_current(void *, void *, void *);
u32 cmd_set_position(void *, void *, void *);
u32 cmd_set_slot_flag(void *, void *, void *);
u32 cmd_set_value(void *, void *, void *, u32);
u32 cmd_set_var_lang(void *, void *, void *, void *);
u32 cmd_slot_field(void *, void *, void *);
u32 cmd_slot_op(void *, void *, void *);
u32 cmd_slot_value_by_kind(void *, void *, void *);
u32 cmd_start_move(void *, void *, void *);
u32 cmd_start_move_list(void *, void *, void *);
u32 cmd_store_obj_field(void *, void *, void *, void *);
u32 copy_if_cmp_match(void *, void *, void *);
u32 copy_if_slot_bit(void *, void *, void *, void *);
u32 copy_on_key_match_a(void *, void *, void *);
u32 copy_on_key_match_b(void *, void *, void *);
u32 counter_step_and_branch(void *, void *, void *);
u32 cur_obj_bbf8(void *, void *, void *);
u32 dispatch_obj_mode_call(void *, void *, void *);
u32 draw_text_item(void *, void *, void *, void *);
u32 draw_text_item_raw(void *, void *, void *, void *);
u32 map_rects_cmd(void *, void *, void *, void *);
u32 pick_random_entry(void *, void *, void *);
u32 pop_obj_entry(void *, void *);
u32 push_obj_entry(void *, void *, void *);
u32 random_obj_placement(void *, void *, void *, void *);
u32 request_if_idle(void *, void *, void *);
u32 reset_cursor(void *, void *);
u32 restore_obj_word0(void *, void *);
u32 set_cur_obj_26_27(void *, void *, void *);
u32 set_cur_obj_29(void *, void *, void *);
u32 set_key_ignore_mask(void *, void *, void *);
u32 set_key_mode_bits(void *, void *, void *);
u32 set_obj_flag(void *, void *, void *);
u32 set_obj_if_cmp(void *, void *, void *);
u32 set_obj_word0_saved(void *, void *, void *);
u32 set_obj_word9c_flag(void *, void *, void *);
u32 set_obj_word_98(void *, void *, void *);
u32 set_ramp0_if_zero(void *, void *, void *);
u32 set_shadow_bits(void *, void *, void *);
u32 set_slot_param(void *, void *, void *);
u32 set_text_window_32(void *, void *, void *);
u32 set_var_from_key_group(void *, void *, void *, void *);
u32 set_var_from_keys(void *, void *, void *, void *);
u32 set_var_from_text_byte(void *, void *, void *, void *);
u32 slot_target_cmd(void *, void *, void *);
u32 slot_value_cmd(void *, void *, void *);
u32 store_if_text_byte(void *, void *, void *);
u32 store_obj_byte_to_var(void *, void *, void *, void *);
u32 update_obj_counters(void *, void *, void *);

static inline u8 *rd_ctx(u8 *owner)
{
    return owner + 0x1C;
}

static inline u8 *rd_state(u8 *owner)
{
    return *(u8 **)(owner + 0x24);
}

static inline u8 *rd_entry(u8 *owner)
{
    return *(u8 **)(owner + 0x28);
}

static inline u8 *rd_aux(u8 *owner)
{
    return *(u8 **)(owner + 0x20);
}

static inline u8 *rd_vars(u8 *owner)
{
    return rd_state(owner) + 0x908;
}

static inline u8 *rd_params(u8 *owner)
{
    return rd_state(owner) + 0x99C;
}

static inline u8 rd_cur(u8 *owner)
{
    return rd_state(owner)[0x9A0];
}

// Script command opcodes, the byte at +0xA7 of a command record; record_dispatch
// runs them. Names follow their handlers.
enum RecordCmd
{
    RCMD_RESET_CURSOR = 0x00,
    RCMD_RESTORE_OBJ_WORD0 = 0x01,
    RCMD_SET_OBJ_WORD0_SAVED = 0x02,
    RCMD_SET_OBJ_WORD9C_FLAG = 0x03,
    RCMD_SET_VALUE = 0x04,
    RCMD_SET_NEXT_FLAG4 = 0x05,
    RCMD_FIND_RECORD = 0x06,
    RCMD_RESET_NEXT_RECORD = 0x07,
    RCMD_OBJ_SETUP_GLOBAL = 0x09,
    RCMD_START_MOVE = 0x0D,
    RCMD_OBJECT_OP_CUR = 0x10,
    RCMD_SET_POS_FOR_CURRENT = 0x11,
    RCMD_OBJ_OP_AE49 = 0x12,
    RCMD_SET_OBJ_FLAGS_LIST2 = 0x13,
    RCMD_SET_OBJECT_FLAGS_LIST = 0x14,
    RCMD_DRAW_TEXT_ITEM_RAW = 0x15,
    RCMD_DRAW_TEXT_ITEM = 0x16,
    RCMD_PLACE_SPRITE = 0x17,
    RCMD_BRANCH_IF_STATE_BIT = 0x18,
    RCMD_MAP_RECTS = 0x19,
    RCMD_BUMP_OR_BRANCH = 0x1A,
    RCMD_COPY_IF_SLOT_BIT = 0x1C,
    RCMD_STORE_IF_TEXT_BYTE = 0x1D,
    RCMD_SET_VAR_FROM_TEXT_BYTE = 0x1E,
    RCMD_SET_TEXT_WINDOW_32 = 0x1F,
    RCMD_CLEAR_LIST_ENTRY = 0x20,
    RCMD_AUX_ENTRY = 0x21,
    RCMD_BRANCH_IF_LIST_ENTRY = 0x22,
    RCMD_SLOT_TARGET = 0x23,
    RCMD_SET_SLOT_PARAM = 0x24,
    RCMD_SLOT_VALUE = 0x25,
    RCMD_SET_RAMP0_IF_ZERO = 0x26,
    RCMD_CUR_OBJ_BBF8 = 0x27,
    RCMD_SET_CUR_OBJ_29 = 0x28,
    RCMD_SET_CUR_OBJ_26_27 = 0x29,
    RCMD_APPLY_OBJ_MODE = 0x2A,
    RCMD_STORE_OBJ_BYTE_TO_VAR = 0x2B,
    RCMD_LIST_TOGGLE = 0x2C,
    RCMD_LATCH_WHEN_READY = 0x2F,
    RCMD_UPDATE_OBJ_COUNTERS = 0x31,
    RCMD_SET_OBJ_FLAG = 0x32,
    RCMD_STORE_OBJ_FIELD = 0x33,
    RCMD_UPDATE_AND_STORE = 0x34,
    RCMD_READ_STORE = 0x35,
    RCMD_BINARY_OP = 0x36,
    RCMD_SET_SHADOW_BITS = 0x37,
    RCMD_SET_KEY_MODE_BITS = 0x38,
    RCMD_SET_VAR_FROM_KEY_GROUP = 0x39,
    RCMD_SET_VAR_FROM_KEYS = 0x3A,
    RCMD_COPY_ON_KEY_MATCH_B = 0x3B,
    RCMD_COPY_ON_KEY_MATCH_A = 0x3C,
    RCMD_CALL_B0C0 = 0x3D,
    RCMD_COPY_IF_CMP_MATCH = 0x3F,
    RCMD_RANDOM_OBJ_PLACEMENT = 0x41,
    RCMD_PICK_RANDOM_ENTRY = 0x42,
    RCMD_PUSH_OBJ_ENTRY = 0x43,
    RCMD_POP_OBJ_ENTRY = 0x44,
    RCMD_COUNTER_STEP_AND_BRANCH = 0x45,
    RCMD_SET_OBJ_WORD_98 = 0x46,
    RCMD_SET_OBJ_IF_CMP = 0x47,
    RCMD_DISPATCH_OBJ_MODE_CALL = 0x48,
    RCMD_REQUEST_IF_IDLE = 0x49,
    RCMD_SET_VAR_LANG = 0x4A,
    RCMD_SLOT_VALUE_BY_KIND = 0x4D,
    RCMD_SLOT_OP = 0x4E,
    RCMD_SET_SLOT_FLAG = 0x4F,
    RCMD_SLOT_FIELD = 0x50,
    RCMD_START_MOVE_LIST = 0x51,
    RCMD_SET_POSITION = 0x52,
    RCMD_PLACE_OBJ_FLAGS3 = 0x53,
    RCMD_PLACE_OBJ_SYNC = 0x54,
    RCMD_PLACE_OBJECT = 0x55,
    RCMD_PLACE_SLOT_FLAGS = 0x56,
    RCMD_SET_KEY_IGNORE_MASK = 0x57,
    RCMD_PUSH_HANDLE = 0x58,
    RCMD_LATCH_WHEN_FREE = 0x59,
    RCMD_SET_MODE_1 = 0x5A,
    RCMD_LIST_MODE = 0x5B,
};


struct OwnerObj
{
    u8 filler0[0x20];
    u8 *textEntries[2]; /* text holders made by create_text_entry */
    void *slotTable;    /* init_obj_slot_table, see setup_bg_entry */
    u8 *state;
    u8 *bgEntry;        /* the text entry setup_bg_entry gave a BG layer */
};

struct SlotTable
{
    u8 *entries;
};

struct SlotEntry
{
    void *sprite;
    u16 unk4;
    u16 unk6;
    u16 unk8;
    u16 unkA;
    u8 objIndex; /* the slot object (0-11) the sprite follows while `follow` is set */
    u8 count0D;
    u8 follow;
    u8 flag0F;
};

struct SlotPos
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0xA];
    u16 unkE;
};

struct PartCtl
{
    u8 filler0[0x1A0];
    u16 unk1A0;
};

struct KeyWord
{
    u16 low : 10;
    u16 high : 6;
};

struct SysKeys78
{
    u8 filler0[0x78];
    struct KeyWord keys;
};

struct OwnerFlag9A2
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct HeapOwner
{
    void *block;
};

struct WorldSlotTable
{
    u8 filler0[0x58];
    u8 *slots[8];
};

extern u8 *gWorld;
extern void (*gMemRoutines)(u32 a, void *b, u32 c);
extern const u8 gTextEntryTag[];
extern const u8 gLayerEntryTag[];
extern u8 *gCurObj;
void *init_obj_slot_table(void *block);
void flags_vars_setup_bg_layer(void *holder, u32 zero, u32 flags, void *block, u32 a4, u32 a5, void *a6, void *a7, void *a8);
extern u8 gSys[];
extern u8 *gWorkBuf;
void state_apply_hero_stats(struct OwnerObj *owner);
void slot_read_pos(void *obj, s32 idx, s16 *a, s16 *b, s16 *c);
void slot_set_pos_abs(void *obj, u32 idx, s32 x, s32 y, s32 z);
void refresh_slot_view(void *obj, s32 idx);
void slot_reload_record(void *obj, s32 idx, s32 value);
void slot_set_flag6(void *obj, s32 idx, s32 flag);
void set_var(u8 *mid, u8 *low, u8 *flagsA, u8 *flagsB, s16 index, u32 value);
void set_text_ptrs(u32 a);
void start_timer_display(void);
void voice_message_step(void);
u32 slot_find_max_key(void *unused0, s32 threshold);
u32 slot_find_min_key(void *unused0, s32 threshold);
u32 slot_widest_span(void *unused0, s32 threshold);
s32 slot_get_field(void *obj, s32 idx, s32 field);

void heap_free(void *p);
void heap_free_b(void *p);
void obj_detach_active(void *sprite);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *init_text_obj(void *mem, u32 a, u32 b, u32 c);
u32 load_u32(void *p);
void reset_obj_params_b(void *ctx, void *obj, u32 a, u32 b, u16 s5, u8 s6);
u32 restore_obj_word0(void *ctx, void *obj);
u32 cmd_reset_obj_part(struct OwnerObj *obj, u8 *state, u32 *params, u8 idx);
void set_targets_from_record(void *obj);
void change_item_count(u8 item, s16 count);
void unpack_stream_values(u8 *a, u32 *stream, u32 *p1, u32 *p2, u32 *p3);
void slot_set_value(struct OwnerObj *obj, u32 idx, s32 value, u32 flag);
void slot_set_vec(u32 idx, s32 x, s32 y, s32 z, u32 flag);
void slot_start_motion(u32 idx, u32 flag);
void set_mark_callbacks(void);
void spawn_slot_markers(void);
void set_world_flag0(u8 flag);
void update_slot_markers(void);
void release_slot_objects(void);
void release_timer_tiles(void);
extern u8 *gUnk_03000FC0;
u32 node_step(struct OwnerObj *obj, u8 *node);
u32 run_node_command(struct OwnerObj *obj, u8 *node, u32 *buf);
void decode_stream_run(u8 *rec, u32 *buf, u8 *block, u8 *p3, u8 *p4, u8 *advanced);

struct Flags110
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct NodeFlags1F
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct SlotObjectEntry
{
    u8 *node;
    u8 unk04[0xB];
    u8 spriteByte20; /* copy of the sprite's byte 0x20 (default 0x10) */
    u16 : 3;
    u16 spriteBits0 : 2; /* copies of the four 2-bit fields of the sprite's byte 0x1F (default 1) */
    u16 spriteBits2 : 2;
    u16 spriteBits4 : 2;
    u16 spriteBits6 : 2;
    u16 spriteAttr0E; /* copy of the sprite's halfword 0x0E (default 0x8000) */
    s32 xFix; /* position, 8.8 fixed point */
    s32 yFix;
    u8 filler1C[0x3A - 0x1C];
    u16 scale;
    u8 flags3C;
    u8 unk3D;
    u8 filler3E[0x40 - 0x3E];
};

struct SlotObjectFlags
{
    u16 : 3;
    u16 f3 : 2;
    u16 f5 : 2;
    u16 f7 : 2;
    u16 f9 : 2;
};

/* Script command 0x79: sets bit 5 of the byte at +0x110 of slot args[1] to 1 when args[0] is 0, else to 0. Returns 1 (done). */
u32 cmd_slot_flag_20(void *obj, u32 unused, u32 *args)
{
    u8 *slot = ((struct WorldSlotTable *)gWorld)->slots[args[1]];
    u32 flag = 0;

    if (args[0] == 0)
    {
        flag = 1;
    }
    ((struct Flags110 *)(slot + 0x110))->bit5 = flag;
    return 1;
}

struct CurFlags28
{
    u8 lo2 : 2;
    u8 mid4 : 4;
    u8 hi2 : 2;
};

struct Lo7Bits
{
    u8 lo7 : 7;
    u8 bit7 : 1;
};

/* Script command: picks the slot entry by args[0], then sets its halfword at +0xD0 to args[1], its 7-bit field
 * at +0xD4 to args[2] with bit 7 set, and its halfword at +0xD2 to args[3]. Returns 1 (done). */
u32 cmd_slot_set_fields(struct OwnerObj *obj, u32 unused, u32 *p)
{
    u8 *entry = ((struct WorldSlotTable *)gWorld)->slots[*(p++)];
    long value = *(p++);
    u32 halfword;
    u16 *dst;
    u32 flagsByte;
    u8 *flags;

    *((u16 *)(entry + 0xD0)) = value;
    flagsByte = (0, *p);
    halfword = flagsByte;
    ;
    flags = entry + 0xD4;
    ((struct Lo7Bits *)flags)->lo7 = (*(p++)) & 0x7F;
    halfword = (0, *p);
    *(dst = (u16 *)(entry + 0xD2)) = halfword;
    ((struct Lo7Bits *)flags)->bit7 = 1;
    return 1;
}

/* Script command: sets the slot that node's index byte (+0xFD) picks in the world's slot table. Writes
 * args[0] to the slot's halfword at +0xD0, args[1] (7 bits) to the flags at +0xD4 with bit 7 set, and
 * args[2] to the halfword at +0xD2. Returns 1 (done). */
u32 obj_slot_set_fields(struct OwnerObj *owner, u8 *node, u32 *args)
{
    u8 *entry = ((struct WorldSlotTable *)gWorld)->slots[((u32)node[0xFD] << 28) >> 28];
    u32 value = *args++;
    u32 field;
    u32 value2;
    u8 *flags;

    *(u16 *)(entry + 0xD0) = value;
    field = *args;
    value2 = field;
    flags = entry + 0xD4;
    ((struct Lo7Bits *)flags)->lo7 = *args++ & 0x7F;
    value2 = *args;
    *(u16 *)(entry + 0xD2) = value2;
    ((struct Lo7Bits *)flags)->bit7 = 1;
    return 1;
}

/* Script command 0x74: when args[0] is negative, takes the current record (world +0x7C); otherwise
 * takes slot args[0] of the world's slot table. If that record's +0x54 word is set, its target at +8
 * goes to set_targets_from_record. Always returns 1. */
u32 cmd_call_cf0(void *obj, u32 unused, s32 *args)
{
    u8 *world = gWorld;
    u8 *cur = *(u8 **)(world + 0x7C);

    if (cur != 0)
    {
        s32 slot = args[0];
        u8 *rec;

        if (slot < 0)
        {
            rec = cur;
        }
        else
        {
            rec = ((struct WorldSlotTable *)world)->slots[slot];
        }
        if (*(u32 *)(rec + 0x54) != 0)
        {
            set_targets_from_record(rec + 8);
        }
    }
    return 1;
}

/* Object-chain command. Opcode 0 waits until an entry in the record's slot chain (the list that starts at
 * slot + 8 and links through each entry's first word) has its +0x4C word set, then sets bit 0x200 in the
 * record's flags at +0xA0. Opcode 1 waits until the slot's +0x54 word is set, then copies the record's saved
 * word at +0x14 over its first word. Returns 1 while it has to wait, 0 when done. */
u32 cmd_obj_chain(struct OwnerObj *owner, u8 *rec, u32 *args)
{
    switch (args[0])
    {
    case 0:
    {
        u8 *entry = ((struct WorldSlotTable *)gWorld)->slots[((u32)rec[0xFD] << 28) >> 28] + 8;
        register u16 *flags asm("r2");
        register u16 oldFlags asm("r1");
        register u32 bit asm("r3");
        register u32 newFlags asm("r0");

        while (entry != 0)
        {
            if (*(u32 *)(entry + 0x4C) != 0)
                break;
            entry = *(u8 **)entry;
        }
        if (entry == 0)
            return 1;
        flags = (u16 *)(rec + 0xA0);
        oldFlags = *flags;
        bit = 0x200;
        newFlags = bit | oldFlags;
        *flags = newFlags;
        break;
    }
    case 1:
    {
        u8 *slot = ((struct WorldSlotTable *)gWorld)->slots[((u32)rec[0xFD] << 28) >> 28];

        if (*(u32 *)(slot + 0x54) != 0)
        {
            *(u32 *)rec = *(u32 *)(rec + 0x14);
            break;
        }
        return 1;
    }
    }
    return 0;
}

/* Script command: stores args[0] in the u16 at gWorld + 0x2B4 and sets bit 3 of the byte at gWorld + 0x2C1. Always returns 1. */
u32 cmd_world_flag_2b4(void *obj, u32 unused, u32 *args)
{
    u8 *world = gWorld;
    u32 value = args[0];

    *(u16 *)(world + 0x2B4) = value;
    world[0x2C1] |= 8;
    return 1;
}

/* Script command: sets which of the 10 key bits are enabled from args[0]. A set bit in args[0] means
 * that key is disabled, so the stored enable mask is its inverse. */
u32 cmd_key_word(void *obj, u32 unused, u32 *args)
{
    struct SysKeys78 *sys = (struct SysKeys78 *)gSys;
    u16 enable = ~*args & 0x3FF;

    sys->keys.low = enable;
    return 1;
}

/* Script command: swaps two of the world's 8 slots, args[0] and args[1] (slot pointers at gWorld + 0x58),
 * and stores each object's new slot index at its byte 0xF4. */
u32 cmd_swap_slots(void *obj, u32 unused, u32 *args)
{
    u8 *world = gWorld;
    u32 indexA = args[0];
    u32 off = indexA << 2;
    u8 **table = (u8 **)(world + 0x58);
    u8 **slotA = (u8 **)((u8 *)table + off);
    u8 *oldA = *slotA;
    u8 **slotB = table + args[1];
    u8 *oldB = *slotB;

    *slotA = oldB;
    *slotB = oldA;
    (*slotA)[0xF4] = indexA;
    ((struct WorldSlotTable *)gWorld)->slots[args[1]][0xF4] = args[1];
    return 1;
}

struct WorkRec
{
    u8 filler0[0xD0];
};

struct SlotIdxLo4
{
    u8 filler0[0xFD];
    u8 lo4 : 4;
};

struct WorldFlagsB
{
    u8 filler0[0xB];
    u8 bit0 : 1;
    u8 bit1 : 1;
};

struct WorldBit3
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
};

struct WorldBit4
{
    u8 filler0[0x2BF];
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

/* World-mode script command: the first word is the sub-op and the word after it the value. Sub-op 0
   spawns the slot markers (or only sets their callbacks when the value is 0), 1 sets the world flag,
   2 stores (value == 0) in gWorld bit 3 and updates or releases the slot objects, 3 starts or
   releases the timer display, 4 stores the value in gWorld bit 4. Returns 1. */
u32 world_cmds_cmd_world_mode(void *obj, u32 unused, u32 *args)
{
    switch (*args++)
    {
    case 0:
        if (args[0] != 0)
        {
            spawn_slot_markers();
        }
        else
        {
            set_mark_callbacks();
        }
        break;
    case 1:
        set_world_flag0((u8)args[0]);
        break;
    case 2:
        ((struct WorldBit3 *)(gWorld + 0xB))->bit3 = (args[0] == 0);
        if (args[0] != 0)
        {
            update_slot_markers();
        }
        else
        {
            release_slot_objects();
        }
        break;
    case 3:
        if (args[0] != 0)
        {
            start_timer_display();
        }
        else
        {
            release_timer_tiles();
        }
        break;
    case 4:
        ((struct WorldBit4 *)gWorld)->bit4 = args[0];
        break;
    }
    return 1;
}

struct EffectMode
{
    u8 filler0[5];
    u8 mode : 2;
};

/* Script command 0x6C: sets the effect's 2-bit mode from the command's first argument: mode 0 when
   bit 0 is set, otherwise mode 1 when bit 1 is set and mode 2 when it isn't. Then makes the world
   apply the hero stats again (state_apply_hero_stats). */
u32 cmd_effect_mode(void *obj, u32 unused, u32 *args)
{
    u8 *effect = *(u8 **)(gWorld + 0x2D8);
    u32 op = *args;
    u32 mode;

    if ((((u8)op ^ 1) & 1) != 0)
    {
        u32 bit = op & 2;

        mode = 2;
        if (bit != 0)
        {
            mode = 1;
        }
    }
    else
    {
        mode = 0;
    }
    ((struct EffectMode *)effect)->mode = mode;
    *(void **)(gWorld + 0x24) = state_apply_hero_stats;
    return 1;
}

u32 cmd_update_and_store(u8 *dst, u32 arg, u32 *p, u32 arg3);

/* Script command 0x34 (reward / item change): a record whose first field is 0 and whose kind
 * (bits 7 and up of the flag word) is 4 changes an item count. The item is the flag word's low
 * 7 bits, the amount is the record's word 4 (negated when word 3 is set), and the change goes
 * through change_item_count. Any other record is handed to cmd_update_and_store. */
u8 cmd_reward_or_update(struct OwnerObj *obj, u32 rec, u32 *cmd, u32 vars)
{
    if (cmd[1] == 0)
    {
        if ((s32)cmd[2] >> 7 == 4)
        {
            cmd[2] &= 0x7F;
            if (cmd[3] != 0)
            {
                cmd[4] = -cmd[4];
            }
            change_item_count(((u8 *)cmd)[8], *(s16 *)((u8 *)cmd + 0x10));
            return 1;
        }
    }
    return cmd_update_and_store((u8 *)obj + 0x1C, rec, cmd, vars);
}

/* Script command: find a slot by the record's key (the largest key for mode 0,
   the smallest for mode 1, the widest span for mode 2) and store its result in
   the record's variable. */
u32 cmd_find_slot_set_var(struct OwnerObj *obj, u8 *var, s16 *rec, u32 ctx)
{
    u32 value;

    switch (*(s32 *)(rec + 2))
    {
    case 0:
        value = slot_find_max_key(obj, *(s32 *)(rec + 4));
        break;
    case 1:
        value = slot_find_min_key(obj, *(s32 *)(rec + 4));
        break;
    case 2:
        value = slot_widest_span(obj, *(s32 *)(rec + 4));
        break;
    }
    set_var((u8 *)ctx, var + 0x18, obj->state + 0x1794, var + 0xA8, rec[0], value);
    return 1;
}

/* Script command 0x64: sets the variable named by args[0] to one field of a slot (slot index in
   args[2], the field selector a 32-bit value at args + 4), then returns 1 to carry on. */
u32 cmd_slot_get_set_var(struct OwnerObj *obj, u8 *thread, s16 *args, u32 frame)
{
    u32 value = slot_get_field(obj, args[2], *(s32 *)(args + 4));

    set_var((u8 *)frame, thread + 0x18, obj->state + 0x1794, thread + 0xA8, args[0], value);
    return 1;
}

/* Runs one flag record command. The opcode at *p selects the action: 0 ORs the operand into the world's
   flag word unless world[0x2F8] is set; 1 ends the record (copies dst[5] to dst[0]) when the state's
   flag word lacks the operand's bit; 2 sets the text pointers, then runs the voice message or the timer
   display. Returns 0 when the record ends, 1 to carry on. */
u32 cmd_flag_op(struct OwnerObj *obj, u32 *dst, u32 *p)
{
    switch ((s32)*p++)
    {
    case 0:
    {
        u8 *world = gWorld;

        if (world[0x2F8] == 0)
        {
            *(u32 *)(world + 0x2F4) |= p[0];
        }
        break;
    }
    case 1:
        if ((*(u32 *)(obj->state + 0x1788) & p[0]) == 0)
        {
            dst[0] = dst[5];
            return 0;
        }
        break;
    case 2:
        set_text_ptrs(p[0]);
        if (*(u32 *)(gWorld + 0x290) != 0)
        {
            voice_message_step();
        }
        else
        {
            start_timer_display();
        }
        break;
    }
    return 1;
}

/* Script command: sets the world's flag at gWorld + 0x2F8 (flag2F8) to 1 when args[0] is 0, and to 0
 * when args[0] is 1. Other values leave it alone. Always returns 1. */
u32 cmd_world_flag_2f8(void *obj, u32 unused, u32 *args)
{
    u8 *dst;
    u8 val;

    switch (args[0])
    {
    case 0:
        dst = gWorld + 0x2F8;
        val = 1;
        break;
    case 1:
        dst = gWorld + 0x2F8;
        val = 0;
        break;
    default:
        return 1;
    }
    *dst = val;
    return 1;
}

// Script command: refreshes slot args[0] (its view, record and flag 6), then marks the slot's
// entry as changed (bit 4 of the byte at +0x12). Slots below 8 live in the world's slot table;
// higher numbers index the work buffer. Returns 1.
u32 cmd_slot_refresh(struct OwnerObj *obj, u32 unused, s16 *args)
{
    u8 *entry;
    register s32 slot asm("r4");

    refresh_slot_view(obj, args[0]);
    slot_reload_record(obj, args[0], args[2]);
    slot_set_flag6(obj, args[0], ((s8 *)args)[8]);
    slot = *(s32 *)args;
    if (slot < 8)
    {
        struct WorldSlotTable *world = (struct WorldSlotTable *)gWorld;
        register u8 *offset asm("r1") = (u8 *)(slot * sizeof(u8 *));
        register u32 slots asm("r0");
        slots = (u32)world->slots;
        slots += (u32)offset;
        entry = *(u8 **)slots + 8;
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = (u8 **)&gWorkBuf;
        offset = sizeof(struct WorkRec) * slot;
        offset += (u32)*work;
        entry = (u8 *)offset + 0x300;
    }
    ((u8 *)*(u8 **)(entry + 8))[0x12] |= 0x10;
    return 1;
}

/*
 * Script command: moves slot `args[0]`'s position by the offsets args[1..3] and sets the owner's
 * slot for the current base (state byte 0x179C: 1-6 map to slots 0-5, 7 and up to 0-5 as well)
 * to that position. Returns 0.
 */
u32 cmd_slot_shift_pos(struct OwnerObj *obj, u32 unused, s32 *args)
{
    u8 slotBase = obj->state[0x179C];
    u8 slot;
    s16 curX, curY, curZ;

    if (slotBase < 7)
    {
        slot = slotBase - 1;
    }
    else
    {
        slot = slotBase - 7;
    }
    slot_read_pos(obj, (s16)args[0], &curX, &curY, &curZ);
    slot_set_pos_abs(obj, slot, args[1] + curX, args[2] + curY, args[3] + curZ);
    return 0;
}

/*
 * Script command: reads the position of slot args[0] and sets the owner's slot for the current base
 * (state byte 0x179C: 1-6 map to slots 0-5, 7 and up to 0-5 as well) to that position. Returns 0.
 */
u32 cmd_slot_resync_pos(struct OwnerObj *obj, u32 unused, s16 *args)
{
    u8 slotBase = obj->state[0x179C];
    u8 slot;
    s16 x, y, z;

    if (slotBase < 7)
    {
        slot = slotBase - 1;
    }
    else
    {
        slot = slotBase - 7;
    }
    slot_read_pos(obj, args[0], &x, &y, &z);
    slot_set_pos_abs(obj, slot, x, y, z);
    return 0;
}

/*
 * Script command: args[0] picks a slot record (slots 0-7 come from the world's slot table, the others from
 * the work buffer's pool). When the record's word at +0x94 being zero differs from args[1], stores args[2]
 * into *out. Returns 1.
 */
u32 cmd_slot_flag_copy(struct OwnerObj *obj, u32 *out, u32 *args)
{
    u32 isZero = 0;
    register s32 idx asm("r3") = args[0];
    u8 *entry;

    if (idx < 8)
    {
        struct WorldSlotTable *world = (struct WorldSlotTable *)gWorld;
        register u32 offset asm("r1") = idx * sizeof(u8 *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        entry = *(u8 **)slots + 8;
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = (u8 **)&gWorkBuf;
        offset = sizeof(struct WorkRec) * idx;
        offset += (u32)*work;
        entry = (u8 *)offset + 0x300;
    }
    if (*(u32 *)(entry + 0x94) == 0)
        isZero = 1;
    if (isZero != args[1])
        *out = args[2];
    return 1;
}

/* Script command: unpacks a position from the owner's stream (at 0x1C) and sets the slot it addresses, a
   value taken from stream word 4 (mode 1 when the low bits of word 3 are 1) and a motion start, then marks
   the node done in its bit 1 (0xA0). The slot index is the state byte 0x179C minus 1, or minus 7 from 7 on. */
u32 cmd_slot_set_stream(struct OwnerObj *obj, u8 *node, u32 *stream)
{
    s32 doneBit = 2;
    u8 base = obj->state[0x179C];
    u8 slot;
    u32 posX;
    u32 posY;
    u32 posZ;
    u32 valueMode;
    s32 value;

    if (base < 7)
    {
        slot = base - 1;
    }
    else
    {
        slot = base - 7;
    }
    unpack_stream_values((u8 *)obj + 0x1C, stream, &posX, &posY, &posZ);
    value = stream[4];
    valueMode = 0;
    if ((stream[3] & 3) == 1)
    {
        valueMode = 1;
    }
    slot_set_value(obj, slot, value, valueMode);
    slot_set_vec(slot, posX, posY, posZ, 0);
    slot_start_motion(slot, 1);
    *(u16 *)(node + 0xA0) |= doneBit;
    return 0;
}

/* Wait command: the source selects a world flag (0: the word at gWorld + 0x40; 1: bit 1 of the world's
   flagsB, which is cleared when read; 2: bit 0 of flagsB). Once it is set, copies rec[5] into rec[0] and
   finishes (returns 0); until then the script keeps waiting (returns 1). */
u32 cmd_wait_flag_copy(struct OwnerObj *obj, u32 *rec, u32 *p, u32 flag)
{
    switch ((s32)*p)
    {
    case 0:
        flag = *(u32 *)(gWorld + 0x40);
        break;
    case 1:
    {
        struct WorldFlagsB *bits = (struct WorldFlagsB *)gWorld;

        flag = bits->bit1;
        bits->bit1 = 0;
        break;
    }
    case 2:
        flag = ((struct WorldFlagsB *)gWorld)->bit0;
        break;
    }
    if (flag != 0)
    {
        rec[0] = rec[5];
        return 0;
    }
    return 1;
}

/* Script command: reads a slot selector and a mode word. In mode 0 it tests the slot's flags (+0xA0 of the
 * slot's 0x100-byte block in the owner's state, bit 3 ignored) and copies the next word to *dst when the
 * result matches the expected bit that follows. */
u32 cmd_owner_flag_copy(struct OwnerObj *owner, u32 *dst, u32 *args)
{
    u32 slot = (u8)(*args++ + 1);
    u32 mode = *args++;
    u32 bit;

    if (mode == 0)
    {
        u8 *base = owner->state;
        u32 flags;

        base += slot << 8;
        flags = *(u16 *)(base + 0xA0) & 0xFF7;
        bit = ((-flags) | flags) >> 31;
    }
    if (bit != *args)
    {
        return 1;
    }
    *dst = args[1];
    return 1;
}

/* Script command 0x4D: if args[0] is set, marks bit 1 of the world's byte 0x2BF, then restores the
 * owner's saved word0 (restore_obj_word0 on the owner's script object at +0x1C) from rec. */
u8 cmd_restore_word0(void *owner, void *rec, u32 *args)
{
    if (args[0] != 0)
    {
        gWorld[0x2BF] |= 2;
    }
    return restore_obj_word0((u8 *)owner + 0x1C, rec);
}

/* Record command: sets a variable of the vars block from the 16-bit argument args[0]. args[1]
   picks the part whose flag bit (word +0xA0, bit 0) is stored with it: 0 the object's state
   itself, 1 the part at index args[2] (0x100 + args[2] << 8 into the state). */
u32 cmd_owner_set_var(struct OwnerObj *obj, u8 *vars, u32 *args, u32 ctx)
{
    s32 varBase = 0x100;
    u8 *part;
    u8 *state;

    switch (args[1])
    {
    case 0:
        part = obj->state;
        state = part;
        break;
    case 1:
    {
        u32 off = (args[2] << 8) + varBase;
        u8 *st = obj->state;

        part = st + off;
        state = st;
        break;
    }
    default:
        state = obj->state;
        break;
    }
    set_var((u8 *)ctx, vars + 0x18, state + 0x1794, vars + 0xA8, *(s16 *)args, *(u16 *)(part + 0xA0) & 1);
    return 1;
}

/* VM command: picks the owner's part to test, either its state (sel 0) or the part at offset
   ((args[1] << 8) + 0x100) into the state (sel 1). If that part's flags at +0xA0 have bit 0 set, the
   command's value (args[0]) is copied to dst. Returns 1. */
u32 cmd_owner_part_copy(struct OwnerObj *owner, u32 *dst, u32 *args)
{
    u32 sel = *args++;
    u8 *part;

    switch (sel)
    {
    case 0:
        part = owner->state;
        break;
    case 1:
        part = owner->state + ((args[1] << 8) + 0x100);
        break;
    }
    if (*(u16 *)(part + 0xA0) & 1)
    {
        *dst = *args;
    }
    return 1;
}

void unpack_stream_values(u8 *a, u32 *stream, u32 *p1, u32 *p2, u32 *p3);
void slot_set_value(struct OwnerObj *obj, u32 idx, s32 value, u32 flag);
void slot_set_vec(u32 idx, s32 x, s32 y, s32 z, u32 flag);
void slot_start_motion(u32 idx, u32 flag);
/* Command: resets one of the owner's part records. Arg 0 picks the owner's base record, arg 1 picks
 * the record at the offset given by the next word, anything else uses `addr` directly. The record's
 * first word is copied to the one after it, its ready flag (+0xA0) is set, then a short delay runs. */
u32 cmd_owner_part_reset(struct OwnerObj *obj, u32 addr, u32 *args)
{
    u8 *part;
    s16 count;

    switch (*args++)
    {
    case 0:
        part = obj->state;
        break;
    case 1:
        part = obj->state + (((*args + 1) << 24) >> 16);
        break;
    default:
        part = (u8 *)addr;
        break;
    }
    *(u32 *)(part + 4) = *(u32 *)part;
    *(u16 *)(part + 0xA0) = 1;
    for (count = 0x17; count > 0; count--)
    {
    }
    return 1;
}

/* Script command for resetting an object's params. Parameter 0 resets the owner's own state. Parameter 1
 * resets slot `slot`'s state when that slot's flag bit is clear, and records the slot number in its low nibble.
 * Always returns 1. */
u32 cmd_reset_obj_part(struct OwnerObj *obj, u8 *state, u32 *params, u8 slot)
{
    u8 *part;

    switch (*params++)
    {
    case 0:
        part = obj->state;
        reset_obj_params_b((u8 *)obj + 0x1C, part, *params, 0, 1, 0xFF);
        break;
    case 1:
        if (slot <= 5)
        {
            part = obj->state + ((slot << 8) + 0x100);
            if (((part[0xA0] ^ 1) & 1) != 0)
            {
                reset_obj_params_b((u8 *)obj + 0x1C, part, *params, 0, 1, 0xFF);
                ((struct SlotIdxLo4 *)part)->lo4 = slot;
            }
        }
        break;
    }
    return 1;
}

/* Command handler: for part p[0] of the owner's state (0x100 bytes per part), clears the u16 at +0x7A0
   and shifts the u32 at +0x704 down into +0x700 (the previous value is dropped). Returns 1 (done). */
u32 cmd_part_shift(struct OwnerObj *obj, u32 unused, u32 *p)
{
    u8 *part = obj->state + (p[0] << 8);
    u8 *base = part + 0x700;

    *(u16 *)(part + 0x7A0) = 0;
    *(u32 *)base = *(u32 *)(base + 4);
    return 1;
}

/* Script command: searches the owner's part table (16 records of 0x100 bytes from state+0x700, or
   the one record args[1] when args[0] is 0) for an active record whose key byte is `key`. On a hit it
   copies the record's dst[5] word into dst[0] and returns 0; otherwise returns 1. */
u32 cmd_find_part_copy(struct OwnerObj *obj, u32 *dst, u32 *args, u8 key)
{
    u8 *rec = obj->state + 0x700;
    u32 count = 16;
    s16 remaining;

    if (args[0] == 0)
    {
        rec += args[1] * 0x100;
        count = 1;
    }
    remaining = count;
    if (remaining != 0)
    {
        do
        {
            if ((*(u16 *)(rec + 0xA0) & 1) != 0 && rec[0xA4] == key)
            {
                dst[0] = dst[5];
                return 0;
            }
            remaining--;
            rec += 0x100;
        } while (remaining > 0);
    }
    return 1;
}

u32 slot_find_max_key(void *unused0, s32 threshold);
u32 slot_find_min_key(void *unused0, s32 threshold);
u32 slot_widest_span(void *unused0, s32 threshold);
s32 slot_get_field(void *obj, s32 idx, s32 field);
/* Script command: args[0] == 0 sets, == 1 clears, bit 0x4 of the u16 flags at +0x7A0 of part record
 * args[1] (records are 0x100 bytes from the owner's state). Any other op does nothing. Returns 1. */
u32 cmd_part_flag4(struct OwnerObj *obj, u32 unused, u32 *args)
{
    u16 flagBit = 4;
    u8 *part = obj->state + (args[1] << 8);

    u16 *flags;

    switch (args[0])
    {
    case 0:
        flags = (u16 *)(part + 0x7A0);
        *flags |= flagBit;
        break;
    case 1:
        flags = (u16 *)(part + 0x7A0);
        *flags &= 0xFFFB;
        break;
    default:
        return 1;
    }
    return 1;
}

/* Runs a record's command stream: while node_step has more to do, decodes the next command into args
 * and runs it, stopping early when a command reports it is done. Returns 0 if the record is inactive
 * (bit 0 of byte 0xA0 clear), otherwise 1. */
u32 cmd_node_stream(struct OwnerObj *obj, u8 *rec)
{
    u32 args[13];

    if (((rec[0xA0] ^ 1) & 1) != 0)
    {
        return 0;
    }
    while ((u8)node_step(obj, rec) == 0)
    {
        decode_stream_run(rec, args, gUnk_03000FC0, obj->state + 0x1700, obj->state + 0x1794, rec + 0xA8);
        if ((u8)run_node_command(obj, rec, args) == 0)
        {
            return 1;
        }
    }
    return 1;
}

/* a slot object's word at 0x80: its flags (set by the slot flag commands) */
struct SlotObjFlags80
{
    u8 filler0[0x80];
    u32 flags80;
};

/* a slot node's halfword at 0xA0: its flags */
struct NodeFlagsA0
{
    u8 filler0[0xA0];
    u16 flags;
};

/* Clears flag 0x2 of a slot node once its slot object's flags word (+0x80) is zero. The node is
   slot `idx` of the owner's 16 slot nodes; the slot object is the world's slot idx for idx < 8, else
   the work buffer's object for that index. */
void cmd_slot_clear_flag2(struct OwnerObj *owner, u8 *node, u8 idx)
{
    u8 *slotObj;
    register u32 slotIdx asm("r2") = idx;

    if (slotIdx < 8)
    {
        struct WorldSlotTable *world = (struct WorldSlotTable *)gWorld;
        register u32 offset asm("r1") = slotIdx * sizeof(u8 *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        slotObj = *(u8 **)slots + 8;
    }
    else
    {
        register u32 offset asm("r0");
        u8 **workBuf = (u8 **)&gWorkBuf;
        offset = sizeof(struct WorkRec) * slotIdx;
        offset += (u32)*workBuf;
        slotObj = (u8 *)offset + 0x300;
    }
    if (((struct SlotObjFlags80 *)slotObj)->flags80 == 0)
        ((struct NodeFlagsA0 *)node)->flags &= 0xFFFD;
}

/* a part's byte 0xFE: its level in the low 3 bits */
struct PartLevelFE
{
    u8 filler0[0xFE];
    u8 level : 3;
    u8 hi5 : 5;
};

/* Checks the 6 parts of the owner's state (0x100 bytes apart) against node: a part still in level mode
   (flag 0x1000) must not be below node's level (one level higher when idx is past it), and a part not in
   it must have no busy bits (0xFF7). When every part passes, node's level mode (0x1000) is cleared. */
void cmd_part_scan(struct OwnerObj *obj, u8 *node, u8 idx)
{
    u8 *part;
    s32 i;
    s32 canClear;
    u16 levelBit;
    u16 busyMask;
    s32 nodeLevel;
    s32 partLevel;

    part = obj->state + 0x100;
    canClear = 1;
    i = 0;
    levelBit = 0x1000;
    busyMask = 0xFF7;
    for (; i <= 5; i++, part += 0x100)
    {
        if (part != node)
        {
            if (levelBit & *(u16 *)(part + 0xA0))
            {
                nodeLevel = ((struct PartLevelFE *)node)->level;
                partLevel = ((struct PartLevelFE *)part)->level;
                if (idx > i ? partLevel < nodeLevel + 1 : partLevel < nodeLevel)
                {
                    canClear = 0;
                    break;
                }
            }
            else
            {
                register u32 busy asm("r0") = busyMask & *(u16 *)(part + 0xA0);

                if (busy)
                {
                    canClear = 0;
                    break;
                }
            }
        }
    }
    if (canClear)
    {
        *(u16 *)(node + 0xA0) &= 0xEFFF;
    }
}

/* If the owner's state word at +0x1788 has flag 0x4000 set, clears flag 0x200 of the node's flags
 * (the u16 at +0xA0). */
void clear_node_bit9(struct OwnerObj *obj, u8 *node)
{
    if (*(u32 *)(obj->state + 0x1788) & 0x4000)
    {
        *(u16 *)(node + 0xA0) &= ~0x200;
    }
}

/* Clears flag 0x800 of the node's flags (u16 at +0xA0) once the part that the node's slot (high nibble
 * of byte 0xFD) names has no busy bit (0x20 in its flags at +0x7A0). Parts are 0x100 bytes each, from obj->state. */
void slot_clear_flag800_if_idle(struct OwnerObj *obj, u8 *node)
{
    u32 partIdx = node[0xFD] >> 4;
    u8 *state = obj->state;

    if ((*(u16 *)((partIdx << 8) + (u32)state + 0x7A0) & 0x20) == 0)
    {
        *(u16 *)(node + 0xA0) &= 0xF7FF;
    }
}

/* Gives the owner's text entry idx (see create_text_entry) a BG layer (layer, pal, gfx, bgArg,
 * mode 2, state at state+0x1790) and makes it the owner's bgEntry, after setting gCurObj's
 * halfword 0x20 (curWord20) and the 4-bit field at 0x28 (curMid4). Then gives the owner a fresh
 * slot table. */
void setup_bg_entry(struct OwnerObj *obj, u8 idx, u8 layer, u8 pal, u32 gfx, u16 bgArg, u16 curWord20, u8 curMid4)
{
    u8 *state = obj->state;
    u8 *cur = gCurObj;
    u8 **entries;
    u8 *entry;
    u8 *mem;
    u32 zero;
    s32 off;

    zero = 0;
    *(u16 *)(cur + 0x20) = curWord20;
    ((struct CurFlags28 *)(cur + 0x28))->mid4 = curMid4;
    off = idx << 2;
    entries = obj->textEntries;
    entry = *(u8 **)((u8 *)entries + off);
    obj->bgEntry = entry;
    flags_vars_setup_bg_layer(entry, layer, pal, (void *)gfx, 2, bgArg, state + 0x1790, (void *)zero, (void *)zero);
    mem = heap_alloc2(4, 0, gLayerEntryTag, 0);
    obj->slotTable = init_obj_slot_table(mem);
}

void set_mark_callbacks(void);
void spawn_slot_markers(void);
void set_world_flag0(u8 flag);
void update_slot_markers(void);
void release_slot_objects(void);
void release_timer_tiles(void);
/* Makes a text holder over the region [regionBase, regionBase + regionSize) with recordCount
 * records (init_text_obj), stores it in the owner's textEntries[idx] and returns its records pointer. */
u32 create_text_entry(u8 *owner, u8 idx, u32 regionBase, u32 regionSize, u32 recordCount)
{
    u32 *slot;
    struct TextHolder *holder;
    u32 off = (u32)idx << 2;

    owner += 0x20;
    slot = (u32 *)(owner + off);

    holder = heap_alloc2(8, 0, gTextEntryTag, 0);
    holder = init_text_obj(holder, regionBase, regionSize, recordCount);
    *slot = (u32)holder;
    return load_u32(holder);
}

/* Returns the halfword at offset 0x1A0 of entry idx of the owner's state block (entries are 0x100 bytes apart). */
u16 read_entry_half_1a0(struct OwnerObj *owner, u8 idx)
{
    return *(u16 *)(owner->state + ((u32)idx << 8) + 0x1A0);
}

/* Stores value as a 32-bit word at offset 0x1784 of the owner's state block. */
void unknown_thumb_080f95f2(struct OwnerObj *owner, u8 value)
{
    *(u32 *)(owner->state + 0x1784) = value;
}

/* Sets the owner state's word at +0x177C to value: the slot number the scene also copies
 * there (see code_080F2448.c, near line 556). */
void sub_080F9608(struct OwnerObj *obj, u8 value)
{
    *(u32 *)(obj->state + 0x177C) = value;
}

/* Stores value as a 32-bit word at offset 0x1780 of the owner's state block (field not yet named). */
void set_state_word_1780(struct OwnerObj *obj, u8 value)
{
    *(u32 *)(obj->state + 0x1780) = value;
}

/* Sets the bits in mask in both of obj's owner-state flag words (+0x1788 and +0x1798). Same as set_cur_flags_both, for an owner given as a parameter. */
void unknown_thumb_080f962c(struct OwnerObj *obj, u32 mask)
{
    *(u32 *)(obj->state + 0x1788) |= mask;
    *(u32 *)(obj->state + 0x1798) |= mask;
}

/* Clears the bits in mask in obj's owner-state flag word at +0x1788 (the counterpart of owner_set_flags_1788). */
void owner_clear_flags_1788(struct OwnerObj *obj, u32 mask)
{
    *(u32 *)(obj->state + 0x1788) &= ~mask;
}

/* Sets the bits in mask in obj's state flag word at +0x1788 (the same word owner_clear_flags_1788 clears). */
void owner_set_flags_1788(struct OwnerObj *obj, u32 mask)
{
    *(u32 *)(obj->state + 0x1788) |= mask;
}

/* Zeroes slot idx's two 256-byte buffers in obj's state block, at +0x100 and +0x700 past the slot's
 * 256-byte offset, with the RAM fill routine (value 0). */
void sub_080F9674(struct OwnerObj *obj, u8 idx)
{
    u32 offset = idx << 8;
    u8 *buf;

    buf = obj->state + (offset + 0x100);
    gMemRoutines(0, buf, 0x100);
    buf = obj->state + (offset + 0x700);
    gMemRoutines(0, buf, 0x100);
}

/* Clears the part slot's unk1A0 field and restarts the slot's script from the top, as a mode-1 call
   with arg as its parameter. */
void reset_entry_part(struct OwnerObj *obj, u8 idx, u32 arg)
{
    u32 params[2];
    u8 *state;
    struct PartCtl *part;

    params[0] = 1;
    params[1] = arg;
    state = obj->state;
    part = (struct PartCtl *)(((u32)idx << 8) + (u32)state);
    part->unk1A0 = 0;
    cmd_reset_obj_part(obj, obj->state, params, idx);
}

/* Resets the root parameter block of owner (at +0x1C, on owner's state) for a new use, with arg as its first word. */
void reset_root_params(struct OwnerObj *owner, u32 arg)
{
    reset_obj_params_b((u8 *)owner + 0x1C, owner->state, arg, 0, 1, 0xFF);
}

/* Places slot idx's sprite: its first position word is unk4 + unk8, its second is unkA + unk6, and its
 * unkE is 0x7FFF minus the second (ordering value). */
void unknown_thumb_080f970e(struct SlotTable *table, u8 idx)
{
    u32 off = (u8)idx << 4;
    u8 *base = table->entries;
    struct SlotPos *sprite;
    struct SlotEntry *entry;
    u32 pos;

    base += off;
    entry = (struct SlotEntry *)base;
    sprite = entry->sprite;
    sprite->unk0 = entry->unk4 + entry->unk8;
    pos = entry->unkA;
    base = (u8 *)(u32)entry->unk6;
    pos += (u32)base;
    sprite->unk2 = pos;
    sprite->unkE = 0x7FFF - pos;
}

/* Counts down a slot entry's count0D one step. Returns 0 when the entry is free (flag0F clear) or its
 * countdown has just ended, in which case its sprite is detached and the entry is freed; returns 1
 * while it is still counting. */
u32 slot_countdown_step(struct SlotTable *table, u8 idx)
{
    u32 off = (u32)idx << 4;
    u32 count;
    u8 remaining;

    if (((struct SlotEntry *)(table->entries + off))->flag0F == 0)
    {
        return 0;
    }
    count = ((struct SlotEntry *)(table->entries + off))->count0D;
    if (count == 0)
    {
        return 1;
    }
    count = count - 1;
    ((struct SlotEntry *)(table->entries + off))->count0D = count;
    remaining = count;
    if (remaining != 0)
    {
        return 1;
    }
    {
        struct SlotEntry *entry = (struct SlotEntry *)(table->entries + off);

        obj_detach_active(entry->sprite);
        entry->flag0F = remaining;
    }
    return 0;
}

/* Detaches the sprite of slot idx from the active list and marks the slot as free (flag0F = 0). */
void slot_detach_entry(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = (struct SlotEntry *)(table->entries + ((u32)idx << 4));

    obj_detach_active(entry->sprite);
    entry->flag0F = 0;
}

/* Frees the owner's heap block. With bit 0 of flags set, also frees the owner struct itself. */
void heap_free_owner(struct HeapOwner *owner, u32 flags)
{
    heap_free(owner->block);
    if (flags & 1)
    {
        heap_free_b(owner);
    }
}

struct Owner;
struct ScriptThread;
void owner_tick_records(struct Owner *owner);
void release_obj_131c(void *p);
void tick_obj_timer(void *ctx, struct ScriptThread *thread);
void toggle_on_motion_done(struct Owner *owner, struct ScriptThread *thread, u8 slot);
void tick_slot_timer(struct Owner *owner, struct ScriptThread *thread, u8 slot);
// Flags of a script thread (+0xA0). run_record runs a thread only while THREAD_ACTIVE is set;
// owner_tick_records counts the waits down.
enum ScriptThreadFlags
{
    THREAD_ACTIVE = 0x01,
    THREAD_WAIT_TWEEN = 0x02,      /* until its slot object's tween ends (toggle_on_motion_done) */
    THREAD_PAUSED = 0x04,
    THREAD_RESUME_CALLER = 0x08,   /* unpause thread `caller` when the script ends (record_advance) */
    THREAD_WAIT_TIMER = 0x10,      /* until waitTimer runs out (tick_obj_timer) */
    THREAD_WAIT_SLOT_TIMER = 0x20, /* until its slot object's animation timer ends (tick_slot_timer) */
    THREAD_UNK80 = 0x80,           /* like THREAD_PAUSED, stops a slot thread's waits counting down */
};

struct ScriptThread
{
    u32 pc;      /* next command */
    u32 end;     /* end of the script */
    u32 nextPc;  /* script queued to run once this one ends (0: none) */
    u32 nextEnd;
    u8 filler10[0x9C - 0x10];
    u32 waitTimer; /* frames left of a THREAD_WAIT_TIMER or THREAD_WAIT_SLOT_TIMER wait */
    u16 flags;     /* enum ScriptThreadFlags */
    u16 nextFlags; /* flags of the queued script */
    u8 caller;     /* thread to unpause, with THREAD_RESUME_CALLER */
    u8 nextCaller;
    u8 fillerA6[0xA8 - 0xA6];
};

// A script owner's state: thread 0 runs the main script, threads 1-12 one slot object each.
struct OwnerState
{
    struct ScriptThread threads[13];
    u8 filler888[0x908 - 0x888];
    u8 vars[0x994 - 0x908]; /* script variables (rd_vars) */
    u32 curSlot; /* slot of the thread being run (a script variable) */
    u8 bgArg998[4]; /* given to flags_vars_setup_bg_layer by owner_init_entry */
    u8 params[4];   /* rd_params */
    u8 cur9A0;   /* thread being run */
    u8 mode9A1;
    u8 busy9A2;
    u8 flags9A3; /* bit 0: the owner keeps its own 12 slot objects */
};

struct TextLayer
{
    u8 filler0[0x1B2];
    u8 busy; /* nonzero while text_layer_step has work to do */
};

struct TextEntry
{
    u32 unk0;
    struct TextLayer *layer;
};

struct ObjList
{
    u8 filler0[0x158];
    struct SlotObjectEntry *slots; /* 12 slot objects */
};

// A script owner (struct Owner in code_080FB4E0.c): the object list, the slot table of the
// text box's sprites (aux), the script state and the text entry.
struct Owner
{
    u8 filler0[0x14];
    struct ObjList *list;
    u32 type;
    u8 unk1C[0x20 - 0x1C]; /* handed to tick_obj_timer, which ignores it */
    struct SlotTable *aux;
    struct OwnerState *state;
    struct TextEntry *entry;
};

u32 run_record(struct Owner *owner, struct ScriptThread *thread);
u8 text_layer_step(u8 *owner);
u32 slot_countdown(struct SlotTable *table, u8 idx);
void update_slot_bounds(struct SlotTable *table, u8 idx);
// Runs one frame of a script owner: counts its threads' waits down, runs the main thread unless it
// is paused or waiting on a timer, then every slot thread that isn't paused or waiting (curSlot tells
// the script whose it is), and steps the text layer. When the owner keeps its own slot objects, each
// of the 4 text box sprites that follows one is moved onto it (raised by its unk3D).
void owner_step(struct Owner *owner)
{
    struct OwnerState *state = owner->state;
    u8 *cur = &state->cur9A0;
    struct ScriptThread *thread;
    struct ScriptThread *end;
    struct SlotEntry *entry;
    s16 i;

    ((struct OwnerFlag9A2 *)&state->busy9A2)->b0 = 0;
    owner_tick_records(owner);
    *cur = 0;
    thread = state->threads;
    if ((thread->flags & (THREAD_PAUSED | THREAD_WAIT_TIMER)) == 0)
    {
        run_record(owner, thread);
    }
    *cur = *cur + 1;
    thread++;
    end = thread + 12;
    while (thread != end)
    {
        if ((thread->flags & (THREAD_WAIT_TWEEN | THREAD_PAUSED | THREAD_WAIT_TIMER | THREAD_WAIT_SLOT_TIMER)) == 0)
        {
            owner->state->curSlot = *cur - 1;
            run_record(owner, thread);
        }
        thread++;
        *cur = *cur + 1;
    }
    if (owner->entry->layer->busy != 0)
    {
        owner->entry->layer->busy = text_layer_step((u8 *)owner->entry);
    }
    if ((owner->state->flags9A3 & 1) != 0)
    {
        i = 0;
        entry = (struct SlotEntry *)owner->aux->entries;
        do
        {
            if ((u8)slot_countdown(owner->aux, (u8)i) != 0)
            {
                if (entry->follow != 0)
                {
                    struct SlotObjectEntry *obj = &owner->list->slots[entry->objIndex];
                    s32 v = obj->xFix;
                    if (v < 0)
                    {
                        v += 0xFF;
                    }
                    entry->unk8 = v >> 8;
                    v = obj->yFix;
                    if (v < 0)
                    {
                        v += 0xFF;
                    }
                    entry->unkA = (v >> 8) - obj->unk3D;
                }
                update_slot_bounds(owner->aux, (u8)i);
            }
            i++;
            entry++;
        } while (i < 4);
    }
}

void entity_camera_offset(struct ObjList *list, u32 idx, s32 *x, s32 *y);
u32 lang_table_pair(struct TextEntry *entry, u32 arg);
void draw_text_prim(void *a, u32 b, s32 c, s32 d, u32 e, u32 f, u32 g, u32 h, u32 i, u32 j);
NONMATCH("asm/code_080F8900/unknown_thumb_080f98d8.s", void unknown_thumb_080f98d8(struct Owner *owner, s32 x, s32 y, u32 arg))
{
  u16 sx16;
  u32 attr;
  u32 idx;
  u8 *ent;
  s32 cx;
  s32 cy;
  u32 mode;
  s32 d;
  s32 w;
  s32 fix16;
  s32 lim;
  s32 tail;
  sx16 = x;
  attr = 9;
  idx = (((u32) ((u8 *) owner->list)[0x208]) << 29) >> 31;
  ent = ((u8 **) (((u8 *) owner->list) + 0x28))[idx];
  entity_camera_offset(owner->list, idx, &cx, &cy);
  if (y > 0x54)
  {
    mode = 2;
    if (((y - 8) + ent[0x283]) > cy)
    {
      mode = 0x82;
      if ((0xA0 - y) > 0x30)
      {
        mode = 1;
      }
    }
  }
  else
  {
    mode = 1;
    if (y < cy)
    {
      mode = 0x81;
      if ((y - 8) > 0x30)
      {
        mode = 2;
      }
    }
  }
  if (mode & 0x80)
  {
    d = cx - x;
    if (d >= 0)
    {
      if (d <= 0xF)
      {
        attr |= 0xC0;
        sx16 = (((u32) (sx16 << 16)) - 0x180000) >> 16;
      }
    }
    else
      if (d > (-0x10))
    {
      attr = (u16) (attr | 0x40);
      sx16 = (((u32) (sx16 << 16)) + 0x180000) >> 16;
    }
  }
  attr |= (mode << 8) & 0x300;
  if ((attr & 0x300) == 0x200)
  {
    y -= 0x3D;
  }
  else
  {
    y -= 2;
  }
  if (y < 0)
  {
    y = 0;
    if (attr & 0x100)
    {
      y = 0x10;
      attr = (u16) (attr | 0x40);
    }
  }
  else
    if ((y + 0x2C) > 0x9F)
  {
    y = 0x78;
    if (attr & 0x200)
    {
      y = 0x68;
      attr = (u16) (attr | 0x40);
    }
  }
  w = (lang_table_pair(owner->entry, arg) >> 16) & 0xFF;
  if (x < 0)
  {
    sx16 = 0x20;
    attr &= 0xFF7F;
    attr |= 0x40;
  }
  else
    if (x > 0xEF)
  {
    sx16 = 0xD0;
    attr |= 0xC0;
  }
  x = x - ((w << 2) + 0x10);
  if ((x + 0x18) > ((s16) sx16))
  {
    x = ((s16) sx16) - 0x18;
  }
  else
    if (((x + (w << 3)) + 8) < ((s16) sx16))
  {
    x = ((s16) sx16) - ((w << 3) + 8);
  }
  fix16 = sx16 << 16;
  lim = fix16 >> 16;
  if (lim <= 0x17)
  {
    if ((attr & 0xC0) == 0xC0)
    {
      sx16 = lim + 0x30;
    }
    else
    {
      sx16 = 0x18;
    }
    x = 0;
    attr = (attr & 0xFF7F) | 0x40;
    fix16 = sx16 << 16;
    tail = ((fix16 >> 16) - (w << 1)) - 0x18;
    if (x < tail)
    {
      x = tail;
    }
  }
  else
    if (lim > 0xD7)
  {
    if ((attr & 0xC0) == 0x40)
    {
      sx16 = lim - 0x30;
    }
    else
    {
      sx16 = 0xC8;
    }
    x = 0xD0 - (w << 3);
    attr |= 0xC0;
    tail = (cy = ((s16) sx16) - 0x18);
    fix16 = sx16 << 16;
    if (x > tail)
    {
      x = tail;
    }
  }
  if (x < 0)
  {
    x = 0;
  }
  else
    if (((x + (w << 3)) + 0x20) > 0xF0)
  {
    x = 0xD0 - (w << 3);
  }
  lim = (fix16 >> 16) - x;
  attr = (u16) (attr - 0x100);
  draw_text_prim(owner->entry, 4, (s16) x, (s16) y, w, 3, (u16) lim, attr, 0, arg);
}
END_NONMATCH

extern u8 *gCurObj;
extern const u8 gOwnerEntryTag[];
extern const u8 gOwnerAuxTag[];
void *init_slot_table(void *state);
void flags_vars_setup_bg_layer(void *holder, u32 zero, u32 flags, void *block, u32 a4, u32 a5, void *a6, void *a7, void *a8);

struct Bit1Byte
{
    u8 lo1 : 1;
    u8 bit1 : 1;
    u8 hi6 : 6;
};

struct Bit0Byte
{
    u8 bit0 : 1;
    u8 rest : 7;
};

/* Sets up the owner's text entry: a text holder (VRAM destination vramAddr, textSize bytes, mode 0xA)
 * at owner+0x28 with its BG layer (layer, pal, gfx), and a fresh slot table at owner+0x20. Unless
 * keep_slots is set, the state is marked fresh and the 12 0x40-byte slots are reset (cleared, scale
 * 0x100, enabled). Returns the holder's record chain. */
u32 owner_init_entry(u8 *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize, u32 gfx, u16 bgArg, u32 curWord20, u8 curMid4, u8 keep_slots)
{
    u8 *state = *(u8 **)(owner + 0x24);
    u8 *cur = gCurObj;
    u32 zero;
    s32 fresh;
    u8 *holder;

    zero = 0;
    *(u16 *)(cur + 0x20) = curWord20;
    ((struct CurFlags28 *)(cur + 0x28))->mid4 = curMid4;
    holder = init_text_obj(heap_alloc2(8, 0, gOwnerEntryTag, 0), vramAddr, textSize, 0xA);
    *(u8 **)(owner + 0x28) = holder;
    flags_vars_setup_bg_layer(holder, layer, pal, (void *)gfx, 2, bgArg, state + 0x998, (void *)zero, (void *)zero);
    ((struct Bit1Byte *)(*(u8 **)(*(u8 **)(owner + 0x28) + 4) + 0x1B8))->bit1 = 0;
    *(void **)(owner + 0x20) = init_slot_table(heap_alloc2(4, 0, gOwnerAuxTag, 0));
    {
        u8 *st = *(u8 **)(owner + 0x24);

        fresh = 0;
        if (keep_slots == 0)
        {
            fresh = 1;
        }
        ((struct Bit0Byte *)(st + 0x9A3))->bit0 = fresh;
    }
    if (keep_slots == 0)
    {
        u8 *slot;
        s16 count;
        u32 zeroWord;
        s32 scale;

        count = 12;
        slot = *(u8 **)(*(u8 **)(owner + 0x14) + 0x158);
        zeroWord = 0;
        scale = 0x100;
        for (; count > 0; count--, slot += 0x40)
        {
            *(u32 *)slot = zeroWord;
            *(u16 *)(slot + 0x3A) = scale;
            ((struct Bit0Byte *)(slot + 0x3C))->bit0 = 1;
        }
    }
    return load_u32(*(u8 **)(owner + 0x28));
}

/* Counts a script owner's thread waits down by one frame: the main thread's timer, then for each of
 * the 12 slot threads that isn't paused, its tween, slot animation timer and timer waits. */
void owner_tick_records(struct Owner *owner)
{
    s16 i;
    struct ScriptThread *thread;
    u16 *flags;

    i = 1;
    thread = owner->state->threads;
    do
    {
        if ((thread->flags & THREAD_WAIT_TIMER) != 0)
        {
            tick_obj_timer(owner->unk1C, thread);
        }
        i--;
        thread++;
    } while (i > 0);
    i = 0;
    flags = &thread->flags;
    do
    {
        if ((*flags & (THREAD_UNK80 | THREAD_PAUSED)) == 0)
        {
            if ((*flags & THREAD_WAIT_TWEEN) != 0)
            {
                toggle_on_motion_done(owner, thread, i);
            }
            if ((*flags & THREAD_WAIT_SLOT_TIMER) != 0)
            {
                tick_slot_timer(owner, thread, i);
            }
            if ((*flags & THREAD_WAIT_TIMER) != 0)
            {
                tick_obj_timer(owner->unk1C, thread);
            }
        }
        i++;
        flags += sizeof(struct ScriptThread) / sizeof(u16);
        thread++;
    } while (i <= 11);
}

/* Resets a script owner: when it keeps its own 12 slot objects, destroys each one's sprite node
 * (release_obj_131c) and resets the slot (scale 0x100, enabled); then clears the params and the
 * script variables (through curSlot and bgArg998) and the mode. */
void owner_reset(struct Owner *owner)
{
    u8 *slot;
    s16 count;
    u16 scale;

    if (owner->state->flags9A3 & 1)
    {
        count = 12;
        slot = (u8 *)owner->list->slots;
        do
        {
            if (*(u32 *)slot != 0)
            {
                release_obj_131c(*(void **)slot);
                *(u32 *)slot = 0;
                scale = 0x100;
                *(u16 *)(slot + 0x3A) = scale;
                slot[0x3C] |= 1;
            }
            slot += 0x40;
            count--;
        } while (count > 0);
    }
    gMemRoutines(0, owner->state->params, sizeof(owner->state->params));
    gMemRoutines(0, owner->state->vars, 0x99C - 0x908);
    owner->state->mode9A1 = 0;
}

/* Saves the settings of a slot's sprite (halfword 0x0E, byte 0x20 and the four 2-bit fields of byte
 * 0x1F) in its slot entry, or the defaults when the slot has no sprite yet, so that they survive the
 * sprite being set up again; slot_store_object writes them back. */
void slot_load_object(struct Owner *owner, u32 index)
{
    u32 shifted = index << 24;
    struct SlotObjectEntry **slots = &owner->list->slots;
    struct SlotObjectEntry *entry = (struct SlotObjectEntry *)((u8 *)*slots + (shifted >> 18));
    u8 *sprite = entry->node;

    if (sprite != NULL)
    {
        entry->spriteAttr0E = *(u16 *)(sprite + 0xE);
        entry->spriteByte20 = sprite[0x20];
        entry->spriteBits0 = ((u32)sprite[0x1F] << 30) >> 30;
        entry->spriteBits2 = ((u32)sprite[0x1F] << 28) >> 30;
        entry->spriteBits4 = ((u32)sprite[0x1F] << 26) >> 30;
        entry->spriteBits6 = (u32)sprite[0x1F] >> 6;
    }
    else
    {
        entry->spriteAttr0E = 0x8000;
        entry->spriteByte20 = 0x10;
        entry->spriteBits6 = 1;
        entry->spriteBits4 = 1;
        entry->spriteBits2 = 1;
        entry->spriteBits0 = 1;
    }
}

/* Copies table entry idx (0x40 bytes each, from the owner's table at +0x158) into the node it points to:
 * the 16-bit field at +0x12 goes to node+0xE, byte +0xF to node+0x20, and the four bit fields of +0x10/+0x11
 * go to the flag bits at node+0x1F. */
void slot_store_object(void *owner, u32 idx)
{
    u32 offset = idx << 24;
    u8 **table = (u8 **)(*(u8 **)((u8 *)owner + 0x14) + 0x158);
    u8 *entry = *table + (offset >> 18);
    u8 *node = *(u8 **)entry;

    *(u16 *)(node + 0xE) = *(u16 *)(entry + 0x12);
    {
        u32 a = entry[0xF];
        node[0x20] = a;
    }
    ((struct NodeFlags1F *)(node + 0x1F))->f0 = ((u32)entry[0x10] << 27) >> 30;
    ((struct NodeFlags1F *)(node + 0x1F))->f2 = ((u32)entry[0x10] << 25) >> 30;
    ((struct NodeFlags1F *)(node + 0x1F))->f4 = ((u32)*(u16 *)(entry + 0x10) << 23) >> 30;
    ((struct NodeFlags1F *)(node + 0x1F))->f6 = ((u32)entry[0x11] << 29) >> 30;
}

/* Called for a thread that may have reached the end of its script. Returns 0 while it hasn't, or when
 * a queued script was started in its place (the thread waits on nothing else). Otherwise the thread
 * stops (flags 0, unless it still waits on something) and 1 is returned. At the end it unpauses its
 * caller if THREAD_RESUME_CALLER asks for it; the main thread ending also clears mode9A1 unless it's 1. */
u32 record_advance(struct Owner *owner, struct ScriptThread *thread)
{
    struct OwnerState *state;
    u16 *flags;
    register u32 waits asm("r4");

    if (thread->pc != thread->end)
    {
        return 0;
    }
    flags = &thread->flags;
    if ((*flags & THREAD_RESUME_CALLER) != 0)
    {
        u8 *caller = (u8 *)owner->state + thread->caller * 0xA8;

        ((struct ScriptThread *)caller)->flags &= 0xFFFB;
        *flags &= 0xFFF7;
    }
    waits = *flags & ~THREAD_ACTIVE;
    if (waits == 0)
    {
        if (thread->nextPc != 0)
        {
            /* start the queued script and empty the queue (waits is 0 here); the raw u16 access
             * to nextFlags keeps the original's register use */
            register u8 *nextCaller asm("r12");
            u8 zero;
            u16 nextFlags;

            thread->pc = thread->nextPc;
            thread->end = thread->nextEnd;
            nextFlags = *(u16 *)((u8 *)thread + 0xA2);
            zero = 0;
            *flags = nextFlags;
            nextCaller = &thread->nextCaller;
            thread->caller = *nextCaller;
            thread->nextEnd = waits;
            thread->nextPc = waits;
            *(u16 *)((u8 *)thread + 0xA2) = waits;
            *nextCaller = zero;
            return 0;
        }
        *flags = 0;
    }
    state = owner->state;
    if (state->cur9A0 == 0 && state->mode9A1 != 1)
    {
        state->mode9A1 = 0;
    }
    return 1;
}

// Runs the decoded command of a script record (opcode at +0xA7, arguments in args) by
// calling its handler. Returns the handler's result: 0 stops the record for this frame,
// nonzero keeps running it. Unknown opcodes are skipped (1).
u32 record_dispatch(u8 *owner, u8 *rec, u32 *args)
{
    u32 result;

    switch (rec[0xA7])
    {
    case RCMD_RESET_CURSOR:
        result = reset_cursor(rd_ctx(owner), rec);
        break;
    case RCMD_RESTORE_OBJ_WORD0:
        result = restore_obj_word0(rd_ctx(owner), rec);
        break;
    case RCMD_SET_OBJ_WORD0_SAVED:
        result = set_obj_word0_saved(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_OBJ_WORD9C_FLAG:
        result = set_obj_word9c_flag(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_VALUE:
        result = cmd_set_value(owner, rec, args, rd_cur(owner));
        break;
    case RCMD_SET_NEXT_FLAG4:
        result = cmd_set_next_flag4(owner, rec, args);
        break;
    case RCMD_FIND_RECORD:
        result = cmd_find_record(owner, rec, args, rd_cur(owner));
        break;
    case RCMD_RESET_NEXT_RECORD:
        result = cmd_reset_next_record(owner, rec, args);
        break;
    case RCMD_OBJ_SETUP_GLOBAL:
        result = cmd_obj_setup_global(owner, rec, args);
        break;
    case RCMD_START_MOVE:
        result = cmd_start_move(owner, rec, args);
        break;
    case RCMD_OBJECT_OP_CUR:
        result = cmd_object_op_cur(owner, rec, args);
        break;
    case RCMD_SET_POS_FOR_CURRENT:
        result = cmd_set_pos_for_current(owner, rec, args);
        break;
    case RCMD_OBJ_OP_AE49:
        result = cmd_obj_op_ae49(owner, rec, args);
        break;
    case RCMD_SET_OBJ_FLAGS_LIST2:
        result = cmd_set_obj_flags_list2(owner, rec, args);
        break;
    case RCMD_SET_OBJECT_FLAGS_LIST:
        result = cmd_set_object_flags_list(owner, rec, args);
        break;
    case RCMD_DRAW_TEXT_ITEM_RAW:
        result = draw_text_item_raw(rd_ctx(owner), rd_entry(owner), rec, args);
        break;
    case RCMD_PLACE_SPRITE:
        result = cmd_place_sprite(owner, rd_entry(owner), rec, args);
        break;
    case RCMD_DRAW_TEXT_ITEM:
        result = draw_text_item(rd_ctx(owner), rd_entry(owner), rec, args);
        break;
    case RCMD_BRANCH_IF_STATE_BIT:
        result = branch_if_state_bit(rd_ctx(owner), rd_entry(owner), rec, args);
        break;
    case RCMD_MAP_RECTS:
        result = map_rects_cmd(rd_ctx(owner), rd_entry(owner), rec, args);
        break;
    case RCMD_BUMP_OR_BRANCH:
        result = bump_or_branch_record(rd_ctx(owner), rd_entry(owner), rec, args);
        break;
    case RCMD_SET_TEXT_WINDOW_32:
        result = set_text_window_32(rd_ctx(owner), rd_entry(owner), args);
        break;
    case RCMD_SLOT_TARGET:
        result = slot_target_cmd(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_SLOT_PARAM:
        result = set_slot_param(rd_ctx(owner), rec, args);
        break;
    case RCMD_SLOT_VALUE:
        result = slot_value_cmd(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_RAMP0_IF_ZERO:
        result = set_ramp0_if_zero(rd_ctx(owner), rec, args);
        break;
    case RCMD_COPY_IF_SLOT_BIT:
        result = copy_if_slot_bit(rd_ctx(owner), rd_entry(owner), rec, args);
        break;
    case RCMD_STORE_IF_TEXT_BYTE:
        result = store_if_text_byte(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_VAR_FROM_TEXT_BYTE:
        result = set_var_from_text_byte(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_CLEAR_LIST_ENTRY:
        result = clear_list_entry(rd_ctx(owner), rd_aux(owner), rec, args);
        break;
    case RCMD_AUX_ENTRY:
        result = cmd_aux_entry(owner, rec, args);
        break;
    case RCMD_BRANCH_IF_LIST_ENTRY:
        result = branch_if_list_entry(rd_ctx(owner), rd_aux(owner), rec, args);
        break;
    case RCMD_CUR_OBJ_BBF8:
        result = cur_obj_bbf8(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_CUR_OBJ_29:
        result = set_cur_obj_29(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_CUR_OBJ_26_27:
        result = set_cur_obj_26_27(rd_ctx(owner), rec, args);
        break;
    case RCMD_APPLY_OBJ_MODE:
        result = apply_obj_mode(rd_ctx(owner), rec, args);
        break;
    case RCMD_STORE_OBJ_BYTE_TO_VAR:
        result = store_obj_byte_to_var(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_LIST_TOGGLE:
        result = cmd_list_toggle(owner, rec, args);
        break;
    case RCMD_LATCH_WHEN_READY:
        result = cmd_latch_when_ready(owner, rec);
        break;
    case RCMD_UPDATE_OBJ_COUNTERS:
        result = update_obj_counters(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_OBJ_FLAG:
        result = set_obj_flag(rd_ctx(owner), rec, args);
        break;
    case RCMD_STORE_OBJ_FIELD:
        result = cmd_store_obj_field(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_UPDATE_AND_STORE:
        result = cmd_update_and_store(rd_ctx(owner), (u32)rec, args, (u32)rd_vars(owner));
        break;
    case RCMD_READ_STORE:
        result = cmd_read_store(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_BINARY_OP:
        result = binary_op_and_set_var(rd_ctx(owner), rec, args, rd_vars(owner), rd_params(owner), 0);
        break;
    case RCMD_SET_SHADOW_BITS:
        result = set_shadow_bits(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_VAR_FROM_KEY_GROUP:
        result = set_var_from_key_group(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_SET_VAR_FROM_KEYS:
        result = set_var_from_keys(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_COPY_ON_KEY_MATCH_B:
        result = copy_on_key_match_b(rd_ctx(owner), rec, args);
        break;
    case RCMD_COPY_ON_KEY_MATCH_A:
        result = copy_on_key_match_a(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_KEY_MODE_BITS:
        result = set_key_mode_bits(rd_ctx(owner), rec, args);
        break;
    case RCMD_CALL_B0C0:
        result = call_b0c0(rd_ctx(owner), rec, args);
        break;
    case RCMD_COPY_IF_CMP_MATCH:
        result = copy_if_cmp_match(rd_ctx(owner), rec, args);
        break;
    case RCMD_RANDOM_OBJ_PLACEMENT:
        result = random_obj_placement(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_PICK_RANDOM_ENTRY:
        result = pick_random_entry(rd_ctx(owner), rec, args);
        break;
    case RCMD_PUSH_OBJ_ENTRY:
        result = push_obj_entry(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_OBJ_WORD_98:
        result = set_obj_word_98(rd_ctx(owner), rec, args);
        break;
    case RCMD_POP_OBJ_ENTRY:
        result = pop_obj_entry(rd_ctx(owner), rec);
        break;
    case RCMD_COUNTER_STEP_AND_BRANCH:
        result = counter_step_and_branch(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_OBJ_IF_CMP:
        result = set_obj_if_cmp(rd_ctx(owner), rec, args);
        break;
    case RCMD_DISPATCH_OBJ_MODE_CALL:
        result = dispatch_obj_mode_call(rd_ctx(owner), rec, args);
        break;
    case RCMD_REQUEST_IF_IDLE:
        result = request_if_idle(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_VAR_LANG:
        result = cmd_set_var_lang(rd_ctx(owner), rec, args, rd_vars(owner));
        break;
    case RCMD_SLOT_VALUE_BY_KIND:
        result = cmd_slot_value_by_kind(owner, rec, args);
        break;
    case RCMD_SLOT_OP:
        result = cmd_slot_op(owner, rec, args);
        break;
    case RCMD_SET_SLOT_FLAG:
        result = cmd_set_slot_flag(owner, rec, args);
        break;
    case RCMD_SLOT_FIELD:
        result = cmd_slot_field(owner, rec, args);
        break;
    case RCMD_START_MOVE_LIST:
        result = cmd_start_move_list(owner, rec, args);
        break;
    case RCMD_SET_POSITION:
        result = cmd_set_position(owner, rec, args);
        break;
    case RCMD_PLACE_OBJ_FLAGS3:
        result = cmd_place_obj_flags3(owner, rec, args);
        break;
    case RCMD_PLACE_OBJ_SYNC:
        result = cmd_place_obj_sync(owner, rec, args);
        break;
    case RCMD_PLACE_OBJECT:
        result = cmd_place_object(owner, rec, args);
        break;
    case RCMD_PLACE_SLOT_FLAGS:
        result = cmd_place_slot_flags(owner, rec, args);
        break;
    case RCMD_SET_KEY_IGNORE_MASK:
        result = set_key_ignore_mask(rd_ctx(owner), rec, args);
        break;
    case RCMD_PUSH_HANDLE:
        result = cmd_push_handle(owner, rec, args);
        break;
    case RCMD_LATCH_WHEN_FREE:
        result = cmd_latch_when_free(owner, rec);
        break;
    case RCMD_SET_MODE_1:
        result = cmd_set_mode_1(owner, rec, args);
        break;
    case RCMD_LIST_MODE:
        result = cmd_list_mode(owner, rec, args);
        break;
    default:
        goto invalid;
    }
    return (s8)result;
invalid:
    return 1;
}
