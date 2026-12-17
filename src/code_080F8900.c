#include "global.h"
#include "structs.h"
#include "struct/owner.h"
#include "struct/owner_obj.h"
#include "struct/slot_table.h"
#include "struct/slot_pos.h"
#include "struct/script_thread.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "menu/result_screen.h"
#include "scene/obj_blocks.h"
#include "scene/scene_modes.h"
#include "script/object_cmds.h"
#include "script/part_cmds.h"
#include "script/scene_task.h"
#include "system/agb_main.h"

struct ScriptObj;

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
u32 cmd_obj_op_ae49(void *, struct ScriptObj *, void *);
u32 cmd_obj_setup_global(void *, void *, void *);
u32 cmd_object_op_cur(void *, struct ScriptObj *, void *);
u32 cmd_place_obj_flags3(void *, struct ScriptObj *, void *);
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

struct PartCtl
{
    u8 filler0[0x1A0];
    u16 unk1A0;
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
void flags_vars_setup_bg_layer(void *holder, u32 zero, u32 flags, void *block, u32 a4, u32 a5, void *a6, void *a7, void *a8);
extern u8 gSys[];
extern u8 *gWorkBuf;
void slot_read_pos(void *obj, s32 idx, s16 *a, s16 *b, s16 *c);
void slot_set_pos_abs(void *obj, u32 idx, s32 x, s32 y, s32 z);
void refresh_slot_view(void *obj, s32 idx);
void slot_reload_record(void *obj, s32 idx, s32 value);
void slot_set_flag6(void *obj, s32 idx, s32 flag);
void set_var(u8 *mid, u8 *low, u8 *flagsA, u8 *flagsB, s16 index, u32 value);
void start_timer_display(void);
void voice_message_step(void);
u32 slot_find_max_key(void *unused0, s32 threshold);
u32 slot_find_min_key(void *unused0, s32 threshold);
u32 slot_widest_span(void *unused0, s32 threshold);
s32 slot_get_field(void *obj, s32 idx, s32 field);

void *init_text_obj(void *mem, u32 a, u32 b, u32 c);
u32 load_u32(void *p);
void reset_obj_params_b(void *ctx, void *obj, u32 a, u32 b, u16 s5, u8 s6);
u32 restore_obj_word0(void *ctx, void *obj);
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
            set_targets_from_record((struct Actor *)(rec + 8));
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
        u16 *flags;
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
u32 cmd_find_slot_set_var(struct OwnerObj *obj, u8 *var, s16 *rec, u8 *ctx)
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
    set_var(ctx, var + 0x18, obj->state + 0x1794, var + 0xA8, rec[0], value);
    return 1;
}

/* Script command 0x64: sets the variable named by args[0] to one field of a slot (slot index in
   args[2], the field selector a 32-bit value at args + 4), then returns 1 to carry on. */
u32 cmd_slot_get_set_var(struct OwnerObj *obj, u8 *thread, s16 *args, u8 *frame)
{
    u32 value = slot_get_field(obj, args[2], *(s32 *)(args + 4));

    set_var(frame, thread + 0x18, obj->state + 0x1794, thread + 0xA8, args[0], value);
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
    s32 slot;

    refresh_slot_view(obj, args[0]);
    slot_reload_record(obj, args[0], args[2]);
    slot_set_flag6(obj, args[0], ((s8 *)args)[8]);
    slot = *(s32 *)args;
    if (slot < 8)
    {
        struct WorldSlotTable *world = (struct WorldSlotTable *)gWorld;
        u8 *offset = (u8 *)(slot * sizeof(u8 *));
        u32 slots;
        slots = (u32)world->slots;
        slots += (u32)offset;
        entry = *(u8 **)slots + 8;
    }
    else
    {
        u32 offset;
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

void unpack_stream_values(u8 *a, u32 *stream, u32 *p1, u32 *p2, u32 *p3);
void slot_set_value(struct OwnerObj *obj, u32 idx, s32 value, u32 flag);
void slot_set_vec(u32 idx, s32 x, s32 y, s32 z, u32 flag);
void slot_start_motion(u32 idx, u32 flag);

u32 slot_find_max_key(void *unused0, s32 threshold);
u32 slot_find_min_key(void *unused0, s32 threshold);
u32 slot_widest_span(void *unused0, s32 threshold);
s32 slot_get_field(void *obj, s32 idx, s32 field);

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

/* a part's byte 0xFE: its level in the low 3 bits */
struct PartLevelFE
{
    u8 filler0[0xFE];
    u8 level : 3;
    u8 hi5 : 5;
};

void set_mark_callbacks(void);
void spawn_slot_markers(void);
void set_world_flag0(u8 flag);
void update_slot_markers(void);
void release_slot_objects(void);
void release_timer_tiles(void);

struct Owner;
struct ScriptThread;
void owner_tick_records(struct Owner *owner);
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

u32 run_record(struct Owner *owner, struct ScriptThread *thread);
u8 text_layer_step(u8 *owner);
u32 slot_countdown(struct SlotTable *table, u8 idx);
void update_slot_bounds(struct SlotTable *table, u8 idx);

u32 lang_table_pair(struct TextEntry *entry, u32 arg);
void draw_text_prim(void *a, u32 b, s32 c, s32 d, u32 e, u32 f, u32 g, u32 h, u32 i, u32 j);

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
