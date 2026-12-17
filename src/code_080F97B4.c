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

struct CurFlags28
{
    u8 lo2 : 2;
    u8 mid4 : 4;
    u8 hi2 : 2;
};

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

struct EffectMode
{
    u8 filler0[5];
    u8 mode : 2;
};

u32 cmd_update_and_store(u8 *dst, u32 arg, u32 *p, u32 arg3);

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
// Runs one frame of a script owner: counts its threads' waits down, runs the main thread unless it
// is paused or waiting on a timer, then every slot thread that isn't paused or waiting (curSlot tells
// the script whose it is), and steps the text layer. When the owner keeps its own slot objects, each
// of the 4 text box sprites that follows one is moved onto it (raised by its unk3D).
void owner_step(struct Owner *owner)
{
    struct OwnerState *state = owner->unk24;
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
            owner->unk24->curSlot = *cur - 1;
            run_record(owner, thread);
        }
        thread++;
        *cur = *cur + 1;
    }
    if (((struct TextEntry *)owner->entry)->layer->busy != 0)
    {
        ((struct TextEntry *)owner->entry)->layer->busy = text_layer_step((u8 *)owner->entry);
    }
    if ((owner->unk24->flags9A3 & 1) != 0)
    {
        i = 0;
        entry = (struct SlotEntry *)((struct SlotTable *)owner->aux)->entries;
        do
        {
            if ((u8)slot_countdown(((struct SlotTable *)owner->aux), (u8)i) != 0)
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
                update_slot_bounds(((struct SlotTable *)owner->aux), (u8)i);
            }
            i++;
            entry++;
        } while (i < 4);
    }
}

u32 lang_table_pair(struct TextEntry *entry, u32 arg);
void draw_text_prim(void *a, u32 b, s32 c, s32 d, u32 e, u32 f, u32 g, u32 h, u32 i, u32 j);
void unknown_thumb_080f98d8(struct Owner *owner, s32 x, s32 y, u32 arg)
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
  s32 lim;
  s32 tail;
  s32 len;
  sx16 = x;
  attr = 9;
  idx = (((u32) ((u8 *) owner->list)[0x208]) << 29) >> 31;
  ent = ((u8 **) (((u8 *) owner->list) + 0x28))[idx];
  entity_camera_offset((struct SceneObj *)owner->list, idx, &cx, &cy);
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
  attr |= (u16) ((mode << 8) & 0x300);
  if ((u16) (attr & 0x300) == 0x200)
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
  w = (lang_table_pair(((struct TextEntry *)owner->entry), arg) >> 16) & 0xFF;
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
  lim = (s16) sx16;
  if (lim <= 0x17)
  {
    register u32 side asm("r1") = 0xC0;
    if ((attr & side) == 0xC0)
    {
      sx16 = lim + 0x30;
    }
    else
    {
      sx16 = 0x18;
    }
    x = 0;
    attr = (attr & 0xFF7F) | 0x40;
    tail = (((s16) sx16) - (w << 1)) - 0x18;
    if (x < tail)
    {
      x = tail;
    }
  }
  else
    if (lim > 0xD7)
  {
    register u32 side asm("r1") = 0xC0;
    if ((attr & side) == 0x40)
    {
      sx16 = lim - 0x30;
    }
    else
    {
      sx16 = 0xC8;
    }
    x = 0xD0 - (w << 3);
    attr |= 0xC0;
    tail = ((s16) sx16) - 0x18;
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
  len = ((s16) sx16) - x;
  attr = (u16) (attr - 0x100);
  draw_text_prim(owner->entry, 4, (s16) x, (s16) y, w, 3, (u16) len, attr, 0, arg);
}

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

/* Sets up the owner's text entry: a text holder (VRAM destination vramAddr, textSize bytes, mode 0xA)
 * at owner+0x28 with its BG layer (layer, pal, gfx), and a fresh slot table at owner+0x20. Unless
 * keep_slots is set, the state is marked fresh and the 12 0x40-byte slots are reset (cleared, scale
 * 0x100, enabled). Returns the holder's record chain. */
u32 owner_init_entry(u8 *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize, void *gfx, u16 bgArg, u32 curWord20, u8 curMid4, u8 keep_slots)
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
    flags_vars_setup_bg_layer(holder, layer, pal, gfx, 2, bgArg, state + 0x998, (void *)zero, (void *)zero);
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
    thread = owner->unk24->threads;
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

    if (owner->unk24->flags9A3 & 1)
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
    gMemRoutines(0, owner->unk24->params, sizeof(owner->unk24->params));
    gMemRoutines(0, owner->unk24->vars, 0x99C - 0x908);
    owner->unk24->mode9A1 = 0;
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

    if ((u32)thread->start != thread->end)
    {
        return 0;
    }
    flags = &thread->flags;
    if ((*flags & THREAD_RESUME_CALLER) != 0)
    {
        u8 *caller = (u8 *)owner->unk24 + thread->caller * 0xA8;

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
            u8 *nextCaller;
            u8 zero;
            u16 nextFlags;

            thread->start = (u8 *)thread->nextPc;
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
    state = owner->unk24;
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
        result = cmd_object_op_cur(owner, (struct ScriptObj *)rec, args);
        break;
    case RCMD_SET_POS_FOR_CURRENT:
        result = cmd_set_pos_for_current(owner, rec, args);
        break;
    case RCMD_OBJ_OP_AE49:
        result = cmd_obj_op_ae49(owner, (struct ScriptObj *)rec, args);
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
        result = cmd_place_obj_flags3(owner, (struct ScriptObj *)rec, args);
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
