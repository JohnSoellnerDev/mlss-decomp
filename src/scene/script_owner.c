/* Script owner: its per-frame step, script records and record commands, and create/destroy. */

#include "global.h"
#include "struct/owner.h"
#include "struct/slot_table.h"
#include "struct/script_thread.h"
#include "struct/slot_entry.h"
#include "struct/owner_state.h"
#include "struct/slot_object_entry.h"
#include "struct/obj_list.h"
#include "struct/spr_bits12.h"
#include "struct/spr_bits1_f.h"
#include "struct/sprite_mode_bits.h"
#include "structs.h"
#include "ram_routines.h"
#include "scene/obj_blocks.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "scene/script_owner.h"
#include "gfx/sprite_parts.h"
#include "scene/scene_inline.h"
#include "menu/party_stats.h"
#include "text/text_box.h"

struct ScriptObj;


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

struct OwnerFlag9A2
{
    u8 b0 : 1;
    u8 rest : 7;
};
extern u8 *gCurObj;
struct TextHolder;
void flags_vars_setup_bg_layer(struct TextHolder *holder, u8 layer, u8 palette, u32 a3, u8 a4, u16 a5, u32 a6, u32 a7, u32 a8);

struct TextHolder *init_text_obj(struct TextHolder *holder, u32 regionBase, u32 regionSize, u32 recordCount);

struct NodeFlags1F
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct CurFlags28
{
    u8 lo2 : 2;
    u8 mid4 : 4;
    u8 hi2 : 2;
};


struct Owner;
struct ScriptThread;
void owner_tick_records(struct Owner *owner);
void toggle_on_motion_done(struct Owner *owner, u8 *thread, u8 slot);
struct SlotTimer;
void tick_slot_timer(struct Owner *owner, struct SlotTimer *timer, u8 index);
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

u32 run_record(struct Owner *owner, u8 *rec);
u16 text_layer_step(struct TextHolder *holder);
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
        run_record(owner, (u8 *)thread);
    }
    *cur = *cur + 1;
    thread++;
    end = thread + 12;
    while (thread != end)
    {
        if ((thread->flags & (THREAD_WAIT_TWEEN | THREAD_PAUSED | THREAD_WAIT_TIMER | THREAD_WAIT_SLOT_TIMER)) == 0)
        {
            owner->unk24->curSlot = *cur - 1;
            run_record(owner, (u8 *)thread);
        }
        thread++;
        *cur = *cur + 1;
    }
    if (((struct TextEntry *)owner->entry)->layer->busy != 0)
    {
        ((struct TextEntry *)owner->entry)->layer->busy = text_layer_step((struct TextHolder *)(u8 *)owner->entry);
    }
    if ((owner->unk24->flags9A3 & 1) != 0)
    {
        i = 0;
        entry = (struct SlotEntry *)((struct SlotTable *)owner->aux)->entries;
        do
        {
            if ((u8)slot_countdown((u8 **)((struct SlotTable *)owner->aux), (u8)i) != 0)
            {
                if (entry->follow != 0)
                {
                    struct SlotObjectEntry *obj = &owner->list->slots[entry->objIndex];
                    s32 v = obj->xFix;
                    if (v < 0)
                    {
                        v += 0xFF;
                    }
                    entry->offsetX = v >> 8;
                    v = obj->yFix;
                    if (v < 0)
                    {
                        v += 0xFF;
                    }
                    entry->offsetY = (v >> 8) - obj->unk3D;
                }
                update_slot_bounds((u8 **)((struct SlotTable *)owner->aux), (u8)i);
            }
            i++;
            entry++;
        } while (i < 4);
    }
}

void draw_text_prim(struct TextHolder *holder, s32 slotIndex, s32 left, s32 top, s32 width, s32 height, s32 a6, s32 flags, s32 sound, u8 **langTable);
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
  w = (lang_table_pair((u32)((struct TextEntry *)owner->entry), (u8 **)arg) >> 16) & 0xFF;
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
  draw_text_prim((struct TextHolder *)owner->entry, 4, (s16) x, (s16) y, w, 3, (u16) len, attr, 0, (u8 **)arg);
}
extern const u8 gOwnerEntryTag[];
extern const u8 gOwnerAuxTag[];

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
    holder = (u8 *)init_text_obj(heap_alloc2(8, 0, gOwnerEntryTag, 0), vramAddr, textSize, 0xA);
    *(u8 **)(owner + 0x28) = holder;
    flags_vars_setup_bg_layer((struct TextHolder *)holder, layer, pal, (u32)gfx, 2, bgArg, (u32)(state + 0x998), (u32)(void *)zero, (u32)(void *)zero);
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
    return load_u32((u32 *)(*(u8 **)(owner + 0x28)));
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
            tick_obj_timer(owner->unk1C, (struct ScriptObj *)thread);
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
                toggle_on_motion_done(owner, (u8 *)thread, i);
            }
            if ((*flags & THREAD_WAIT_SLOT_TIMER) != 0)
            {
                tick_slot_timer(owner, (struct SlotTimer *)thread, i);
            }
            if ((*flags & THREAD_WAIT_TIMER) != 0)
            {
                tick_obj_timer(owner->unk1C, (struct ScriptObj *)thread);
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
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, owner->unk24->params, sizeof(owner->unk24->params));
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, owner->unk24->vars, 0x99C - 0x908);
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
    u8 *sprite = entry->obj;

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
        result = reset_cursor(rd_ctx(owner), (struct ScriptObj *)rec);
        break;
    case RCMD_RESTORE_OBJ_WORD0:
        result = restore_obj_word0(rd_ctx(owner), (struct ScriptObj *)rec);
        break;
    case RCMD_SET_OBJ_WORD0_SAVED:
        result = set_obj_word0_saved(rd_ctx(owner), (struct ScriptObj *)rec, args);
        break;
    case RCMD_SET_OBJ_WORD9C_FLAG:
        result = set_obj_word9c_flag(rd_ctx(owner), (struct ScriptObj *)rec, args);
        break;
    case RCMD_SET_VALUE:
        result = cmd_set_value((struct Owner *)owner, (struct CmdRec *)rec, args, rd_cur(owner));
        break;
    case RCMD_SET_NEXT_FLAG4:
        result = cmd_set_next_flag4((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_FIND_RECORD:
        result = cmd_find_record((struct Owner *)owner, (u32 *)rec, args, rd_cur(owner));
        break;
    case RCMD_RESET_NEXT_RECORD:
        result = cmd_reset_next_record((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_OBJ_SETUP_GLOBAL:
        result = cmd_obj_setup_global((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_START_MOVE:
        result = cmd_start_move((struct Owner *)owner, (struct CmdRec *)rec, args);
        break;
    case RCMD_OBJECT_OP_CUR:
        result = cmd_object_op_cur((struct Owner *)owner, (struct ScriptObj *)rec, args);
        break;
    case RCMD_SET_POS_FOR_CURRENT:
        result = cmd_set_pos_for_current((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_OBJ_OP_AE49:
        result = cmd_obj_op_ae49((struct Owner *)owner, (struct ScriptObj *)rec, args);
        break;
    case RCMD_SET_OBJ_FLAGS_LIST2:
        result = cmd_set_obj_flags_list2((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_SET_OBJECT_FLAGS_LIST:
        result = cmd_set_object_flags_list((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_DRAW_TEXT_ITEM_RAW:
        result = draw_text_item_raw(rd_ctx(owner), rd_entry(owner), rec, (struct TextItemRec *)args);
        break;
    case RCMD_PLACE_SPRITE:
        result = cmd_place_sprite((struct Owner *)owner, (u32)rd_entry(owner), (u32)rec, args);
        break;
    case RCMD_DRAW_TEXT_ITEM:
        result = draw_text_item(rd_ctx(owner), rd_entry(owner), rec, args);
        break;
    case RCMD_BRANCH_IF_STATE_BIT:
        result = branch_if_state_bit(rd_ctx(owner), (struct ScriptObj *)rd_entry(owner), (struct BranchState *)rec, args);
        break;
    case RCMD_MAP_RECTS:
        result = map_rects_cmd(rd_ctx(owner), (struct ScriptObj *)rd_entry(owner), rec, args);
        break;
    case RCMD_BUMP_OR_BRANCH:
        result = bump_or_branch_record(rd_ctx(owner), (u32 *)rd_entry(owner), (u32 *)rec, args);
        break;
    case RCMD_SET_TEXT_WINDOW_32:
        result = set_text_window_32(rd_ctx(owner), rd_entry(owner), args);
        break;
    case RCMD_SLOT_TARGET:
        result = slot_target_cmd(rd_ctx(owner), (struct BranchState *)rec, args);
        break;
    case RCMD_SET_SLOT_PARAM:
        result = set_slot_param(rd_ctx(owner), rec, args);
        break;
    case RCMD_SLOT_VALUE:
        result = slot_value_cmd(rd_ctx(owner), (struct BranchState *)rec, args);
        break;
    case RCMD_SET_RAMP0_IF_ZERO:
        result = set_ramp0_if_zero(rd_ctx(owner), rec, args);
        break;
    case RCMD_COPY_IF_SLOT_BIT:
        result = copy_if_slot_bit(rd_ctx(owner), (struct ScriptObj *)rd_entry(owner), (u32 *)rec, args);
        break;
    case RCMD_STORE_IF_TEXT_BYTE:
        result = store_if_text_byte(rd_ctx(owner), (u32 *)rec, args);
        break;
    case RCMD_SET_VAR_FROM_TEXT_BYTE:
        result = set_var_from_text_byte(rd_ctx(owner), (struct ScriptObj *)rec, (s16 *)args, (u32)rd_vars(owner));
        break;
    case RCMD_CLEAR_LIST_ENTRY:
        result = clear_list_entry(rd_ctx(owner), (struct ListEntry **)rd_aux(owner), (u32 *)rec, args);
        break;
    case RCMD_AUX_ENTRY:
        result = cmd_aux_entry((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_BRANCH_IF_LIST_ENTRY:
        result = branch_if_list_entry(rd_ctx(owner), (struct ListEntry **)rd_aux(owner), (struct BranchState *)rec, args);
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
        result = apply_obj_mode((u32)rd_ctx(owner), (u32)rec, (s32 *)args);
        break;
    case RCMD_STORE_OBJ_BYTE_TO_VAR:
        result = store_obj_byte_to_var(rd_ctx(owner), (struct ScriptObj *)rec, args, (u32)rd_vars(owner));
        break;
    case RCMD_LIST_TOGGLE:
        result = cmd_list_toggle((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_LATCH_WHEN_READY:
        result = cmd_latch_when_ready((struct Owner *)owner, (u32 *)rec);
        break;
    case RCMD_UPDATE_OBJ_COUNTERS:
        result = update_obj_counters((u32)rd_ctx(owner), (u32)rec, args);
        break;
    case RCMD_SET_OBJ_FLAG:
        result = set_obj_flag(rd_ctx(owner), rec, args);
        break;
    case RCMD_STORE_OBJ_FIELD:
        result = cmd_store_obj_field(rd_ctx(owner), (struct ScriptObj *)rec, args, (u32)rd_vars(owner));
        break;
    case RCMD_UPDATE_AND_STORE:
        result = cmd_update_and_store(rd_ctx(owner), (struct ScriptObj *)(u32)rec, (s32 *)args, (u32)rd_vars(owner));
        break;
    case RCMD_READ_STORE:
        result = cmd_read_store(rd_ctx(owner), (struct ScriptObj *)rec, args, (u32)rd_vars(owner));
        break;
    case RCMD_BINARY_OP:
        result = binary_op_and_set_var(rd_ctx(owner), rec, (struct BinaryOpArgs *)args, (u32)rd_vars(owner), rd_params(owner), 0);
        break;
    case RCMD_SET_SHADOW_BITS:
        result = set_shadow_bits(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_VAR_FROM_KEY_GROUP:
        result = set_var_from_key_group(rd_ctx(owner), (struct ScriptObj *)rec, (struct KeyGroupRecord *)args, (u32)rd_vars(owner));
        break;
    case RCMD_SET_VAR_FROM_KEYS:
        result = set_var_from_keys(rd_ctx(owner), (struct ScriptObj *)rec, (struct VarCmd *)args, (u32)rd_vars(owner));
        break;
    case RCMD_COPY_ON_KEY_MATCH_B:
        result = copy_on_key_match_b(rd_ctx(owner), (u32 *)rec, (struct KeyMatchRecord *)args);
        break;
    case RCMD_COPY_ON_KEY_MATCH_A:
        result = copy_on_key_match_a(rd_ctx(owner), (u32 *)rec, (struct KeyMatchRecord *)args);
        break;
    case RCMD_SET_KEY_MODE_BITS:
        result = set_key_mode_bits(rd_ctx(owner), rec, (u8 *)args);
        break;
    case RCMD_CALL_B0C0:
        result = call_b0c0(rd_ctx(owner), rec, (u16 *)args);
        break;
    case RCMD_COPY_IF_CMP_MATCH:
        result = copy_if_cmp_match(rd_ctx(owner), (u32 *)rec, (struct CmpMatchRecord *)args);
        break;
    case RCMD_RANDOM_OBJ_PLACEMENT:
        result = random_obj_placement(rd_ctx(owner), (struct ScriptObj *)rec, (struct VarCmd *)args, (u32)rd_vars(owner));
        break;
    case RCMD_PICK_RANDOM_ENTRY:
        result = pick_random_entry(rd_ctx(owner), (u32 *)rec, args);
        break;
    case RCMD_PUSH_OBJ_ENTRY:
        result = push_obj_entry(rd_ctx(owner), (struct ScriptObj *)rec, args);
        break;
    case RCMD_SET_OBJ_WORD_98:
        result = set_obj_word_98(rd_ctx(owner), (struct ScriptObj *)rec, args);
        break;
    case RCMD_POP_OBJ_ENTRY:
        result = pop_obj_entry(rd_ctx(owner), (struct ScriptObj *)rec);
        break;
    case RCMD_COUNTER_STEP_AND_BRANCH:
        result = counter_step_and_branch(rd_ctx(owner), (struct ScriptObj *)rec, (struct CounterRec *)args);
        break;
    case RCMD_SET_OBJ_IF_CMP:
        result = set_obj_if_cmp(rd_ctx(owner), (struct ScriptObj *)rec, (struct CmpRecord *)args);
        break;
    case RCMD_DISPATCH_OBJ_MODE_CALL:
        result = dispatch_obj_mode_call(rd_ctx(owner), rec, args);
        break;
    case RCMD_REQUEST_IF_IDLE:
        result = request_if_idle(rd_ctx(owner), rec, args);
        break;
    case RCMD_SET_VAR_LANG:
        result = cmd_set_var_lang(rd_ctx(owner), (struct ScriptObj *)rec, (struct VarCmd *)args, (u32)rd_vars(owner));
        break;
    case RCMD_SLOT_VALUE_BY_KIND:
        result = cmd_slot_value_by_kind((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_SLOT_OP:
        result = cmd_slot_op((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_SET_SLOT_FLAG:
        result = cmd_set_slot_flag((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_SLOT_FIELD:
        result = cmd_slot_field((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_START_MOVE_LIST:
        result = cmd_start_move_list((struct Owner *)owner, (struct CmdRec *)rec, (s32 *)args);
        break;
    case RCMD_SET_POSITION:
        result = cmd_set_position((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_PLACE_OBJ_FLAGS3:
        result = cmd_place_obj_flags3((struct Owner *)owner, (struct ScriptObj *)rec, args);
        break;
    case RCMD_PLACE_OBJ_SYNC:
        result = cmd_place_obj_sync((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_PLACE_OBJECT:
        result = cmd_place_object((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_PLACE_SLOT_FLAGS:
        result = cmd_place_slot_flags((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_SET_KEY_IGNORE_MASK:
        result = set_key_ignore_mask(rd_ctx(owner), rec, args);
        break;
    case RCMD_PUSH_HANDLE:
        result = cmd_push_handle((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_LATCH_WHEN_FREE:
        result = cmd_latch_when_free((struct Owner *)owner, (u32 *)rec);
        break;
    case RCMD_SET_MODE_1:
        result = cmd_set_mode_1((struct Owner *)owner, (u32)rec, args);
        break;
    case RCMD_LIST_MODE:
        result = cmd_list_mode((struct Owner *)owner, (u32)rec, args);
        break;
    default:
        goto invalid;
    }
    return (s8)result;
invalid:
    return 1;
}


struct CmdRec
{
    u8 filler0[0xA0];
    u16 flagsA0;
};

/* Size of one script slot (CmdRec / ScriptObj); OwnerState holds them back to back. */
#define SCRIPT_SLOT_SIZE 0xA8

/* CmdRec.flagsA0 bit: the script is waiting for a slot it started; its command returns 0. */
#define CMD_FLAG_WAITING 4

extern u8 gUnk_03000C80[];
extern u8 gClaimKindTable[];
extern u8 gTextWidthTable[];

void unpack_stream_values(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ);
struct ScreenView;
void tween_move_to(struct ScreenView *screen, s32 index, u32 mode, u32 relative, s32 x, s32 y, s32 speed);
u8 claim_table_slot(void *table, s32 objIndex, s32 record, s32 follow, s32 x, s32 y, s32 lifetime);
void update_slot_bounds(u8 **table, u8 idx);

/* A Slot with its flags byte (0x3C) seen as bits. */
struct SlotFlagBits
{
    u8 filler0[0x3C];
    u8 b0 : 1;
    u8 rest : 7;
};

struct StatsCtx;
void set_tween_anim(struct StatsCtx *ctx, u8 tweenIndex, u32 animId, s32 cell);
void ensure_tween_sprite(struct StatsCtx *ctx, u8 idx, s32 spriteId);
struct FlagRec;
u8 flags_vars_set_obj_state(void *ctx, struct ScriptObj *obj, struct FlagRec *sub, u8 wait, u8 flip);
u8 sub_08122768(struct StatsCtx *ctx);
void start_sub_obj(struct StatsCtx *ctx);
void start_sub_obj_display(struct StatsCtx *ctx);
void release_obj_slots(struct StatsCtx *ctx);
void update_sprite_obj(struct StatsCtx *ctx);
u32 restore_obj_word0(void *ctx, struct ScriptObj *obj);
void reset_obj_params_b(void *ctx, struct ScriptObj *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4);
void reset_obj_params_a(void *ctx, struct ScriptObj *obj, u32 first, u32 second, u16 halfA2Value, u8 byteA5Value);
u32 lang_table_pair(u32 unused0, u8 **table);

/*
 * Script command: starts script slot args[1] + 1 of the owner at address args[2]
 * (reset_obj_params_b sets the slot's main pair, reset_obj_params_a its alternate one).
 * Ops 0-1 and 4-5 also hand the running script's position to the slot and continue the
 * running script at args[2]; ops 4-7 use the alternate pair when the slot's flags bit 0
 * is set. Odd ops make the running script wait for the slot (CMD_FLAG_WAITING, slot mode 9
 * instead of 1). Returns 1 to go on with the next command, 0 while waiting.
 */
u32 cmd_set_value(struct Owner *owner, struct CmdRec *rec, u32 *args, u8 cur)
{
    u8 *slot = (u8 *)owner->unk24 + args[1] * SCRIPT_SLOT_SIZE + SCRIPT_SLOT_SIZE;
    u32 mode = 1;

    if (args[0] & 1)
    {
        rec->flagsA0 = rec->flagsA0 | CMD_FLAG_WAITING;
        mode = 9;
    }
    switch (args[0])
    {
    case 0:
    case 1:
        reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, *(u32 *)rec, args[2], mode, cur);
        *(u32 *)rec = args[2];
        break;
    case 2:
    case 3:
        reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, args[2], 0, mode, cur);
        break;
    case 4:
    case 5:
        if ((((slot[0xA0] ^ 1) & 1)))
            reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, *(u32 *)rec, args[2], mode, cur);
        else
            reset_obj_params_a((u8 *)owner + 0x1C, (struct ScriptObj *)slot, *(u32 *)rec, args[2], mode, cur);
        *(u32 *)rec = args[2];
        break;
    case 6:
    case 7:
        if ((((slot[0xA0] ^ 1) & 1)))
            reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)slot, args[2], 0, mode, cur);
        else
            reset_obj_params_a((u8 *)owner + 0x1C, (struct ScriptObj *)slot, args[2], 0, mode, cur);
        break;
    default:
        break;
    }
    return !(rec->flagsA0 & CMD_FLAG_WAITING);
}

/* Script command on the running script's slot (cur9A0 - 1): kind 0 or 1 sets the slot's flag bit 0 to
   the kind, kinds 2-4 store 0, 0xF000 or 0x8000 in the u16 at +0xE of the slot's object. Returns 1. */
u32 cmd_slot_value_by_kind(struct Owner *owner, u32 unused, u32 *args)
{
    u8 *obj;

    switch (args[0])
    {
    case 0:
    case 1:
        ((struct SlotFlagBits *)&owner->list->slots[owner->unk24->cur9A0 - 1])->b0 = args[0] & 1;
        break;
    case 2:
        obj = owner->list->slots[owner->unk24->cur9A0 - 1].obj;
        {
            u32 value = 0;
            *(u16 *)(obj + 0xE) = value;
        }
        break;
    case 3:
        obj = owner->list->slots[owner->unk24->cur9A0 - 1].obj;
        {
            u32 value = 0xF000;
            *(u16 *)(obj + 0xE) = value;
        }
        break;
    case 4:
        obj = owner->list->slots[owner->unk24->cur9A0 - 1].obj;
        {
            u32 value = 0x8000;
            *(u16 *)(obj + 0xE) = value;
        }
        break;
    }
    return 1;
}

// Script command on the current slot (cur9A0 - 1), chosen by its first word: 0 sets the move speed,
// 1 sets obj+0x20 from the low or high nibble, 2 counts obj+0xE down and 3 counts it up (each taking
// the counter from another slot), 4 sets unk3D, 5 sets the two-bit fields at obj+0x1F. Returns 1.
u32 cmd_slot_op(struct Owner *owner, u32 unused, u32 *args)
{
    u8 slot = owner->unk24->cur9A0 - 1;
    u32 op = *args++;
    u16 frames;

    switch (op)
    {
    case 0:
    {
        u32 value = *args;

        if (value & 0x40)
            owner->list->slots[slot].moveSpeed = (value & 0xF) << 4;
        else
            owner->list->slots[slot].moveSpeed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            u8 *obj = owner->list->slots[slot].obj;
            u32 low = value & 0xF;

            obj[0x20] = low;
        }
        else
        {
            u8 *obj = owner->list->slots[slot].obj;
            u32 high = value << 4;

            obj[0x20] = high;
        }
        break;
    }
    case 2:
    {
        u8 *obj = owner->list->slots[slot].obj;
        u8 *src = owner->list->slots[*args].obj;

        frames = *(u16 *)(src + 0xE);
        if (frames != 0)
            *(u16 *)(obj + 0xE) = frames - 1;
        break;
    }
    case 3:
    {
        u8 *obj = owner->list->slots[slot].obj;
        u8 *src = owner->list->slots[*args].obj;

        frames = *(u16 *)(src + 0xE);
        if (frames > 0xF000)
            *(u16 *)(obj + 0xE) = frames + 1;
        break;
    }
    case 4:
        owner->list->slots[slot].unk3D = *args;
        break;
    case 5:
    {
        u8 *obj = owner->list->slots[slot].obj;
        u32 value = *args & 3;

        ((struct SprBits1F *)(obj + 0x1F))->mid = value;
        ((struct SprBits1F *)(obj + 0x1F))->lo = value;
        break;
    }
    }
    return 1;
}

/* Script command on one slot of the owner's object list. args[0] is the slot index, args[1] the field:
   0 sets the slot's move speed, 1 sets the byte at obj+0x20. In args[2], bit 6 picks the 4-bit form
   (low nibble, moved up 4 bits); without it the value is a whole byte (speed in 8.8 form). */
u32 cmd_slot_field(struct Owner *owner, u32 unused, u32 *args)
{
    u8 index = *args++;
    u32 kind = *args++;

    switch (kind)
    {
    case 0:
    {
        u32 value = *args;

        if (value & 0x40)
            owner->list->slots[index].moveSpeed = (value & 0xF) << 4;
        else
            owner->list->slots[index].moveSpeed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            u8 *obj = owner->list->slots[index].obj;
            u32 low = value & 0xF;

            obj[0x20] = low;
        }
        else
        {
            u8 *obj = owner->list->slots[index].obj;
            u32 high = value << 4;

            obj[0x20] = high;
        }
        break;
    }
    }
    return 1;
}

/* Script command: puts an object into the given slot of the owner's list (loading it and its
   tween sprite), sets its tween animation and sprite parameters, and updates the owner's object state. */
u32 cmd_place_object(struct Owner *owner, u32 a2, u32 *args)
{
    u8 *sprite;

    slot_load_object(owner, (u8)args[0]);
    ensure_tween_sprite((struct StatsCtx *)owner->list, (u8)args[0], args[1]);
    set_tween_anim((struct StatsCtx *)owner->list, (u8)args[0], args[2], 0);
    slot_store_object(owner, (u8)args[0]);
    sprite = owner->list->slots[args[0]].obj;
    ((struct SprBits12 *)(sprite + 0x12))->b4 = 0;
    spr_set_b6(sprite, args[3]);
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)a2, (struct FlagRec *)sprite, (u8)args[4], 0);
}

/* Script command: moves the current slot's object (cur9A0 - 1) to (data[2], data[3]) pixels, in units
 * of 16 pixels when data[0] is nonzero, relative to where it is when data[1] bit 0 is set
 * (tween_move_to). data[1] bits 1-2 are the move mode: in mode 1, data[4] is the speed in whole
 * pixels per frame, or with bit 0x40 set its low 4 bits in sixteenths of a pixel, and a nonzero speed
 * becomes the slot's moveSpeed; in the other modes data[4] goes to tween_move_to as it is. Sets the
 * script record's flag 2 and returns 0. */
u32 cmd_start_move_list(struct Owner *owner, struct CmdRec *rec, s32 *data)
{
    s32 mode = (data[1] >> 1) & 3;
    s32 relative = data[1] & 1;
    u8 index = owner->unk24->cur9A0 - 1;

    if (data[0] != 0)
    {
        data[2] = data[2] << 4;
        data[3] = data[3] << 4;
    }
    if (mode == 1)
    {
        if (data[4] & 0x40)
            data[4] = (data[4] & 0xF) << 4;
        else
            data[4] = data[4] << 8;
        if (data[4] != 0)
            owner->list->slots[index].moveSpeed = data[4];
    }
    tween_move_to((struct ScreenView *)owner->list, index, mode, relative, data[2], data[3], (s16)data[4]);
    rec->flagsA0 = rec->flagsA0 | 2;
    return 0;
}

/* Script command: sets the current slot's position from data[1] (x) and data[2] (y). Flag bit 1
 * means the values are in tiles (centred, +8, unless bit 0 is clear); bit 0 makes the move relative
 * to the slot's previous fixed-point position. The integer part goes to the slot's object. */
u32 cmd_set_position(struct Owner *owner, u32 unused, u32 *data)
{
    u8 index = owner->unk24->cur9A0 - 1;
    u32 flags;
    s32 baseX;
    s32 baseY;

    flags = data[0];
    if (flags & 2)
    {
        data[1] <<= 4;
        data[2] <<= 4;
        if ((flags & 1) == 0)
        {
            data[1] += 8;
            data[2] += 8;
        }
    }
    if (data[0] & 1)
    {
        baseX = owner->list->slots[index].xFix;
        baseY = owner->list->slots[index].yFix;
    }
    else
    {
        baseY = 0;
        baseX = 0;
    }
    owner->list->slots[index].xFix = (data[1] << 8) + baseX;
    owner->list->slots[index].yFix = (data[2] << 8) + baseY;
    *(u16 *)owner->list->slots[index].obj = data[1] + baseX / 0x100;
    *(u16 *)((*(struct ObjList *volatile *)&owner->list)->slots[index].obj + 2) = data[2] + baseY / 0x100;
    return 0;
}

/*
 * Script command: places a text box next to the slot args[1] (the box's x and y follow the slot's
 * position) and draws it with the text in args[0]. The box's size comes from args[2] (height from
 * gTextWidthTable, width from args[2] >> 8 or from the language table when that is 0). attr (args[3])
 * picks the frame style and the side and vertical placement; the box is moved to stay on screen.
 * Returns 1 to go on with the next command.
 */
u32 cmd_place_sprite(struct Owner *owner, u32 unused1, u32 unused2, u32 *args)
{
    s32 t;
    s32 x;
    s32 y;
    s32 slotOfs;
    u16 boxX;
    u8 tileH;
    u32 attr;
    u32 mode;
    s32 packedSize;
    u16 width;
    u8 tileW;
    s32 dir;
    s16 shift;
    s32 limX;
    s32 x2;
    s32 drawW;

    x = owner->list->slots[args[1]].xFix / 0x100;
    y = owner->list->slots[args[1]].yFix / 0x100;
    slotOfs = owner->list->slots[args[1]].unk3D;
    boxX = x;
    tileH = gTextWidthTable[(u8)args[2] << 1];
    attr = (u16)((args[3] & 0x1F) | ((args[3] << 1) & 0x3C0) | ((args[3] << 2) & 0x800));
    mode = attr & 3;
    packedSize = args[2];
    if (mode == 2)
    {
        if (tileH <= 3)
            tileH = 4;
        else
            tileH = (tileH + 1) & ~1;
    }
    if ((attr & 0x300) == 0)
    {
        dir = 2;
        if (y - slotOfs - ((s16)(tileH + 3) << 3) < 0)
            dir = 1;
        attr |= (dir << 8) & 0x300;
    }
    else if (attr & 0x40)
    {
        s32 v;

        shift = (attr & 0x80) ? -0x18 : 0x18;
        v = (s16)boxX;
        v += shift;
        boxX = v;
    }
    if ((attr & 0x300) == 0x200)
        y = y - ((((tileH + 2) << 3) + slotOfs) + 0xD);
    else
        y -= 2;
    if (y < 0)
    {
        y = 0;
        if (attr & 0x100)
        {
            y = 0x10;
            attr = (u16)(attr | 0x40);
        }
    }
    else if (y + (tileH << 3) + 0x14 > 0x9F)
    {
        y = 0x90 - (tileH << 3);
        if (attr & 0x200)
        {
            y -= 0x10;
            attr = (u16)(attr | 0x40);
        }
    }
    width = (packedSize >> 8) & 0xFF;
    if (width == 0)
        width = (lang_table_pair((u32)((u8 *)owner->entry), (u8 **)args[5]) >> 16) & 0xFF;
    if ((attr & 3) == 2)
    {
        width = ((width + 2) / 3) * 3;
        if (width & 1)
            x += 4;
    }
    tileW = width;
    if (tileW == 0)
    {
        width = 2;
        tileW = 2;
    }
    if (x < 0)
    {
        boxX = 0x20;
        attr &= 0xFF7F;
        attr |= 0x40;
    }
    else if (x > 0xEF)
    {
        boxX = 0xD0;
        attr |= 0xC0;
    }
    x = x - ((width << 2) + 0x10);
    if (x + 0x18 > (s16)boxX)
        x = (s16)boxX - 0x18;
    else if (x + (width << 3) + 8 < (s16)boxX)
        x = (s16)boxX - ((width << 3) + 8);
    limX = (s16)boxX;
    if (limX <= 0x17)
    {
        if ((u16)(attr & 0xC0) == 0xC0)
            boxX = limX + 0x30;
        else
            boxX = 0x18;
        x = 0;
        attr &= 0xFF7F;
        attr |= 0x40;
        if (x < (s16)boxX - (width << 1) - 0x18)
            x = (s16)boxX - (width << 1) - 0x18;
    }
    else if (limX > 0xD7)
    {
        if ((u16)(attr & 0xC0) == 0x40)
            boxX = limX - 0x30;
        else
            boxX = 0xD8;
        x = 0xD0 - (width << 3);
        attr |= 0xC0;
        if (x > (s16)boxX - 0x18)
            x = (s16)boxX - 0x18;
    }
    if (x < 0)
    {
        if ((attr & 3) == 2)
            x = (s16)((s16)boxX % 8);
        else
            x = 0;
    }
    else
    {
        t = width << 3;
        if (x + t + 0x20 > 0xF0)
        {
            t = 0xD0 - t;
            if ((attr & 3) == 2)
                x2 = t + ((s16)((s16)boxX % 8) - 8);
            else
                x2 = t;
            x = x2;
        }
    }
    drawW = (s16)boxX - x;
    attr = (u16)(attr - 0x100);
    draw_text_prim((struct TextHolder *)owner->entry, (u8)args[0], (s16)x, (s16)y, tileW, tileH, (u16)drawW, attr,
                   (u8)args[4], (u8 **)args[5]);
    return 1;
}

/* Script command: claims an aux slot for the current object's entry in data. When data[2] is set, the aux
   entry follows the object's position (its whole-pixel x and y, the y less its unk3D offset). A data[5] of
   0xFF takes the claim kind from gClaimKindTable. */
u32 cmd_aux_entry(struct Owner *owner, u32 unused, u32 *data)
{
    u8 slot;
    u8 index = owner->unk24->cur9A0 - 1;
    u32 offY = 0;
    u32 offX = 0;

    if (data[2] != 0)
    {
        s32 t = owner->list->slots[index].xFix;

        if (t < 0)
            t += 0xFF;
        offX = t >> 8;
        t = owner->list->slots[index].yFix;
        if (t < 0)
            t += 0xFF;
        offY = (t >> 8) - owner->list->slots[index].unk3D;
    }
    if (data[5] == 0xFF)
        data[5] = gClaimKindTable[data[1]];
    slot = claim_table_slot((void *)owner->aux, *(u8 *)data, (u8)data[1], *(u8 *)&data[2],
                            *(s16 *)&data[3], *(s16 *)&data[4], *(u8 *)&data[5]);
    if (slot != 0x3F)
    {
        struct SlotEntry *entry = (struct SlotEntry *)(*(u8 **)owner->aux + (slot << 4));

        entry->offsetX = offX;
        entry->offsetY = offY;
        update_slot_bounds((u8 **)owner->aux, slot);
    }
    return 1;
}

// Script command: waits until the list's object is busy (sub_08122768 nonzero). Then it copies cmd[5] into
// cmd[0] and returns 0 (done). Until then it returns 1 so the script keeps waiting.
u32 cmd_latch_when_ready(struct Owner *owner, u32 *cmd)
{
    if ((u8)sub_08122768((struct StatsCtx *)owner->list) != 0)
    {
        cmd[0] = cmd[5];
        return 0;
    }
    return 1;
}

/* Script command: bit 0 of args[0] picks the variant that starts the owner's list: set runs
   start_sub_obj, clear runs start_sub_obj_display. Always returns 1. */
u32 cmd_list_toggle(struct Owner *owner, u32 unused, u32 *args)
{
    if (*args & 1)
        start_sub_obj((struct StatsCtx *)owner->list);
    else
        start_sub_obj_display((struct StatsCtx *)owner->list);
    return 1;
}

u32 stub_return_0(struct ObjList *list);

/* Command handler. If the owner's list check (stub_return_0, a placeholder that returns 0)
 * isn't 1, copies cmd[5] into cmd[0] and returns 0. Otherwise sets the owner state's mode9A1
 * to 2 and returns 1. */
u32 cmd_set_mode2_or_latch(struct Owner *owner, u32 *cmd)
{
    if ((u8)stub_return_0(owner->list) != 1)
    {
        cmd[0] = cmd[5];
        return 0;
    }
    owner->unk24->mode9A1 = 2;
    return 1;
}

/* Script command start-move: reads x, y and h from the stream, then the mode (low 2 bits of the next word)
 * and a 16-bit speed, starts a relative tween of the current object to (x, y) in the list, and sets flag 2
 * in the command record. Returns 0. */
u32 cmd_start_move(struct Owner *owner, struct CmdRec *rec, u32 *data)
{
    u32 x;
    u32 y;
    u32 h;
    u8 index = owner->unk24->cur9A0 - 1;

    unpack_stream_values(owner->unk1C, data, &x, &y, &h);
    data += 3;
    tween_move_to((struct ScreenView *)owner->list, index, data[0] & 3, 1, x, y, *(s16 *)&data[1]);
    rec->flagsA0 = rec->flagsA0 | 2;
    return 0;
}

/* Script command: args[0] picks the list mode. 0 releases the list's slots, 1 updates its sprite objects. Returns 1 to go on with the next command. */
u32 cmd_list_mode(struct Owner *owner, u32 unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        release_obj_slots((struct StatsCtx *)owner->list);
        break;
    case 1:
        update_sprite_obj((struct StatsCtx *)owner->list);
        break;
    }
    return 1;
}

/* Script command: sets the owner's mode9A1 to 1, then restores the saved word0 of the owner's
 * script object (at +0x1C) from rec. Returns restore_obj_word0's result. */
u32 cmd_set_mode_1(struct Owner *owner, u32 rec, u32 *args)
{
    owner->unk24->mode9A1 = 1;
    return (u8)restore_obj_word0(owner->unk1C, (struct ScriptObj *)rec);
}

/*
 * Script command: goes on (returns 1) only when the unpack queue is empty (gUnk_03000C80, the
 * number of jobs waiting) and the owner has no handles pending (OwnerState.busy9A2 bit 0). Otherwise
 * the script jumps back to the position saved in rec[5] and the command returns 0 to wait.
 */
u32 cmd_latch_when_free(struct Owner *owner, u32 *rec)
{
    u32 handles_busy = ((u32)owner->unk24->busy9A2 << 31) >> 31;

    if ((gUnk_03000C80[0] | handles_busy) != 0)
    {
        rec[0] = rec[5];
        return 0;
    }
    return 1;
}

/*
 * Script command: creates an object of kind args[0], loads its record and appends its handle to
 * the owner's handle list (OwnerState.handles, counted in busy9A2 bits 1-7). Sets the list's busy bit.
 * Returns 0.
 */
u32 cmd_push_handle(struct Owner *owner, u32 unused, u32 *args)
{
    struct OwnerState *state;
    u32 handle;

    handle = (u32)create_obj_de4(0, args[0], 1, -1, -1, -1, -1);
    obj_load_record((void *)handle, 0, -1, 0, 0);
    state = owner->unk24;
    state->handles[((struct HandleCount *)&state->busy9A2)->count++] = handle;
    ((struct HandleCount *)&owner->unk24->busy9A2)->busy = 1;
    return 0;
}
extern u8 *gEffectState;


/* Script command: for the slot cmd[0] in the owner's object list, keeps its current animation (the object's
 * +0x24 value) and sets the tween argument to cmd[1], sets the mirror bit from cmd[2], and marks bit 0x10 of
 * its flag byte at 0x12. Returns 1. */
u32 cmd_set_object_flags_list(struct Owner *owner, u32 unused, u32 *cmd)
{
    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], owner->list->slots[cmd[0]].obj[0x24], cmd[1]);
    spr_set_b6(owner->list->slots[cmd[0]].obj, cmd[2]);
    owner->list->slots[cmd[0]].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: starts a tween on slot cmd[0] of the owner's object list (with cmd[1] and cmd[2]), sets that slot's
 * b6 flag from cmd[3], and sets bit 4 of the slot object's byte 0x12. Returns 1. */
u32 cmd_set_obj_flags_list2(struct Owner *owner, u32 unused, u32 *cmd)
{
    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[1], cmd[2]);
    spr_set_b6(owner->list->slots[cmd[0]].obj, cmd[3]);
    owner->list->slots[cmd[0]].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: sets the object in slot cmd[0] to tween animation cmd[1], sets its mirror bit from
 * cmd[2], clears bit 4 of its flag byte at 0x12, then sets its flags state from cmd[3] and returns
 * that result (the script waits on the object when it is nonzero). */
u32 cmd_obj_op_ae49(struct Owner *owner, struct ScriptObj *rec, u32 *cmd)
{
    u8 *spr;

    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[1], 0);
    spr = owner->list->slots[cmd[0]].obj;
    spr_set_b6(spr, cmd[2]);
    ((struct SprBits12 *)(spr + 0x12))->b4 = 0;
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, rec, (struct FlagRec *)spr, (u8)cmd[3], 0);
}

/* Script command: loads slot cmd[0] into the owner's working object, makes sure it has a tween sprite,
   sets its tween animation (cmd[2], cmd[3]), stores the object back, then sets the sprite's b6 flag
   (cmd[4]) and bit 0x10 of byte 0x12. Returns 1. */
u32 cmd_place_slot_flags(struct Owner *owner, u32 unused, u32 *cmd)
{
    slot_load_object(owner, (u8)cmd[0]);
    ensure_tween_sprite((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[1]);
    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[2], cmd[3]);
    slot_store_object(owner, (u8)cmd[0]);
    spr_set_b6(owner->list->slots[cmd[0]].obj, cmd[4]);
    owner->list->slots[cmd[0]].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: sets the current slot's object to tween animation cmd[0] with argument cmd[1],
 * sets its mirror bit from cmd[2] and marks bit 0x10 of its flag byte at 0x12. Returns 1. */
u32 cmd_set_pos_for_current(struct Owner *owner, u32 unused, u32 *cmd)
{
    u8 slot = owner->unk24->cur9A0 - 1;

    set_tween_anim((struct StatsCtx *)owner->list, slot, cmd[0], cmd[1]);
    spr_set_b6(owner->list->slots[slot].obj, cmd[2]);
    owner->list->slots[slot].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: sets the current slot's object to the animation cmd[0], clears its 0x10 flag bit, sets the
 * mirror bit from cmd[1] and then sets its flags state from cmd[2]. */
u32 cmd_object_op_cur(struct Owner *owner, struct ScriptObj *rec, u32 *cmd)
{
    u8 slot = owner->unk24->cur9A0 - 1;
    u8 *spr;

    set_tween_anim((struct StatsCtx *)owner->list, slot, cmd[0], 0);
    spr = owner->list->slots[slot].obj;
    ((struct SprBits12 *)(spr + 0x12))->b4 = 0;
    spr_set_b6(spr, cmd[1]);
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, rec, (struct FlagRec *)spr, (u8)cmd[2], 0);
}

/* Places the current slot's object at the position and animation given by cmd[0..3]: loads it, sets up
 * its tween sprite and animation, stores it back, and marks its +0x12 flag bit 4. Returns 1. */
u32 cmd_place_obj_sync(struct Owner *owner, u32 unused, u32 *cmd)
{
    u8 index = owner->unk24->cur9A0 - 1;

    slot_load_object(owner, index);
    ensure_tween_sprite((struct StatsCtx *)owner->list, index, cmd[0]);
    set_tween_anim((struct StatsCtx *)owner->list, index, cmd[1], cmd[2]);
    slot_store_object(owner, index);
    spr_set_b6(owner->list->slots[index].obj, cmd[3]);
    owner->list->slots[index].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: loads the current object into its slot, sets its tween sprite and animation,
 * clears its 0x10 flag, sets the mirror bit from cmd[2] and then sets its flags state from cmd[3]. */
u32 cmd_place_obj_flags3(struct Owner *owner, struct ScriptObj *rec, u32 *cmd)
{
    u8 slot = owner->unk24->cur9A0 - 1;
    u8 *spr;

    slot_load_object(owner, slot);
    ensure_tween_sprite((struct StatsCtx *)owner->list, slot, cmd[0]);
    set_tween_anim((struct StatsCtx *)owner->list, slot, cmd[1], 0);
    slot_store_object(owner, slot);
    spr = owner->list->slots[slot].obj;
    ((struct SprBits12 *)(spr + 0x12))->b4 = 0;
    spr_set_b6(spr, cmd[2]);
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, rec, (struct FlagRec *)spr, (u8)cmd[3], 0);
}

/* Script command: resets the global effect slot at gEffectState + 0x1F8 with the object word cmd[1] (flags 1, mask 0xFF). */
u32 cmd_obj_setup_global(struct Owner *owner, u32 unused, u32 *cmd)
{
    reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)(gEffectState + 0x1F8), cmd[1], 0, 1, 0xFF);
    return 1;
}

/* Script command: for slot cmd[0] it clears the u16 at +0x148 of that slot's 0xA8-byte record and copies the
 * next record's second word into its first word. It also sets bit 1 of the slot object's flag byte at 0x12
 * and clears bits 0-2. Returns 1. */
u32 cmd_reset_next_record(struct Owner *owner, u32 unused, u32 *cmd)
{
    u32 idx = cmd[0];
    u8 *rec = (u8 *)owner->unk24 + idx * 0xA8;
    u8 *nextRec = rec + 0xA8;
    u8 *obj = owner->list->slots[idx].obj;
    s32 v;

    *(u16 *)(rec + 0x148) = 0;
    *(u32 *)nextRec = *(u32 *)(nextRec + 4);
    v = obj[0x12];
    v = (-7 & v) | 2;
    obj[0x12] = v;
    return 1;
}


struct SlotTimer
{
    u8 filler0[0x9C];
    s32 word9C;
    u16 halfA0;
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
extern u8 *gMemRoutines;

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
    u8 *rec = (u8 *)owner->unk24 + 0xA8;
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
    u8 *rec = (u8 *)owner->unk24 + (cmd[1] * 0xA8);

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
    while ((advanced = (u8)record_advance(owner, (struct ScriptThread *)rec)) == 0)
    {
        decode_stream_run(rec, words, gUnk_03000FC0, (u8 *)owner->unk24 + 0x908,
                          (u8 *)owner->unk24 + 0x99C, advanced);
        if ((u8)record_dispatch((u8 *)owner, rec, words) == 0)
            break;
    }
    return 1;
}

/* Releases the handles pushed for this owner (cmd_push_handle), then clears the handle count
 * and the busy bit in OwnerState.busy9A2. */
void owner_release_handles(struct Owner *owner)
{
    s16 remaining = owner->unk24->busy9A2 >> 1;
    u32 *handle = owner->unk24->handles;

    if (remaining != 0)
    {
        do
        {
            if (*handle != 0)
            {
                release_obj_131c((struct ObjNode *)(*handle));
                *handle = 0;
            }
            remaining--;
            handle++;
        } while (remaining > 0);
    }
    owner->unk24->busy9A2 = owner->unk24->busy9A2 & 1;
    ((struct HandleCount *)&owner->unk24->busy9A2)->busy = 0;
}

/* Zeroes the owner's 13 command records (0xA8 bytes each, from owner->state) with the RAM fill routine. */
void clear_command_records(struct Owner *owner)
{
    s16 remaining = 13;
    u8 *rec = (u8 *)owner->unk24;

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
    if ((u8)tween_step((struct ScreenView *)owner->list, slot) == 1)
        *(u16 *)(thread + 0xA0) ^= 2;
}

/* Returns the owner state's mode byte (mode9A1): begin_state_mode sets it to 2, and the state scripts set it to 1 or 2. */
u8 state_mode(struct Owner *owner)
{
    return owner->unk24->mode9A1;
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
    if (owner->unk24->flags9A3 & 1)
    {
        s16 remaining = 12;
        struct SlotObjectEntry *slot = owner->list->slots;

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
    reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)owner->unk24, arg, 0, 1, 0xFF);
    owner->unk24->mode9A1 = 2;
}

/* Clears the owner's entry rectangles: slot 4 of its entry block is cleared, then the map rects
   selected by mask 0x10 are copied. */
void owner_clear_entries(struct Owner *owner)
{
    clear_slot_rect((struct ObjWithState *)owner->entry, 4);
    copy_map_rects((struct ObjWithState *)owner->entry, 0x10);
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
        free_ptr_pair((void **)owner->aux, 3);
        owner->aux = 0;
    }
    if (owner->entry != 0)
    {
        release_obj_parts((struct TextHolder *)owner->entry, 3);
        owner->entry = 0;
    }
    heap_free((u8 *)owner->unk24);
    vars = (struct VarBlockText *)gUnk_03000FC0;
    vars->extraFlags = gTextExtraFlagPtrs[0];
    vars->count = gTextCountPtrs[0];
    vars->kind = gTextKindPtrs[0];
    vars->mode = gTextModePtrs[0];
    vars->half = gTextHalfPtrs[0];
    task_remove((struct ListNode *)owner, arg);
}

/* Constructor of the Owner task (the counterpart of owner_destroy): inserts it in the task list,
   allocates and clears its 0x9A8-byte state block and points the var block's text tables at
   set 2. */
struct Owner *owner_create(struct Owner *owner, u32 prio, u8 *arg)
{
    u8 *state;
    struct VarBlockText *vars;

    task_insert((struct ListNode *)owner, (u8)prio, arg);
    owner->type = (u32)gOwnerTypeCreateDestroy;
    owner->entry = 0;
    owner->aux = 0;
    state = heap_alloc_raw(1, 0x9A8, gStateTag);
    owner->unk24 = (struct OwnerState *)state;
    ((void (*)(u32, u8 *, u32))gMemRoutines)(0, state, 0x9A8);
    vars = (struct VarBlockText *)gUnk_03000FC0;
    vars->extraFlags = gTextExtraFlagPtrs[2];
    vars->count = gTextCountPtrs[2];
    vars->kind = gTextKindPtrs[2];
    vars->mode = gTextModePtrs[2];
    vars->half = gTextHalfPtrs[2];
    return owner;
}
