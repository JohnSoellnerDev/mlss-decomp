/* Script owner: its per-frame step, script records and record commands, and create/destroy. */

#include "global.h"
#include "struct/text_obj.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "struct/slot_object_entry.h"
#include "struct/obj_list.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "scene/obj_blocks.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "scene/script_owner.h"
#include "gfx/sprite_parts.h"
#include "scene/scene_inline.h"
#include "menu/party_stats.h"
#include "text/text_box.h"
#include "globals.h"
#include "struct/cur_flags28.h"
#include "struct/sprite.h"

/* the menu screen a script runs in */
#define SCRIPT_SCREEN(script) ((struct ObjList *)(script)->task.parent)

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

// Runs one frame of a script owner: counts its threads' waits down, runs the main thread unless it
// is paused or waiting on a timer, then every slot thread that isn't paused or waiting (curSlot tells
// the script whose it is), and steps the text layer. When the owner keeps its own slot objects, each
// of the 4 text box sprites that follows one is moved onto it (raised by its unk3D).
void owner_step(struct MenuScript *owner)
{
    struct MenuScriptState *state = owner->state;
    u8 *cur = &state->curThread;
    struct ScriptThread *thread;
    struct ScriptThread *end;
    struct SlotEntry *entry;
    s16 i;

    state->handlesBusy = 0;
    owner_tick_records(owner);
    *cur = 0;
    thread = state->threads;
    if ((thread->flags & (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER)) == 0)
    {
        run_record(owner, thread);
    }
    *cur = *cur + 1;
    thread++;
    end = thread + 12;
    while (thread != end)
    {
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM)) == 0)
        {
            owner->state->vars[SCRIPT_VAR(MENU_VAR_SLOT)] = *cur - 1;
            run_record(owner, thread);
        }
        thread++;
        *cur = *cur + 1;
    }
    if (owner->text->obj->visibleSlots != 0)
    {
        owner->text->obj->visibleSlots = text_layer_step(owner->text);
    }
    if (owner->state->ownSlots != 0)
    {
        i = 0;
        entry = owner->slotTable->entries;
        do
        {
            if ((u8)slot_countdown(owner->slotTable, (u8)i) != 0)
            {
                if (entry->follow != 0)
                {
                    struct SlotObjectEntry *obj = &SCRIPT_SCREEN(owner)->slots[entry->objIndex];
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
                update_slot_bounds(owner->slotTable, i);
            }
            i++;
            entry++;
        } while (i < 4);
    }
}

void text_bubble_show_at(struct MenuScript *owner, s32 x, s32 y, u32 arg)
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
    idx = (((u32)((u8 *)SCRIPT_SCREEN(owner))[0x208]) << 29) >> 31;
    ent = ((u8 **)(((u8 *)SCRIPT_SCREEN(owner)) + 0x28))[idx];
    entity_camera_offset((struct Room *)SCRIPT_SCREEN(owner), idx, &cx, &cy);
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
                sx16 = ((sx16 << 16) - 0x180000) >> 16;
            }
        }
        else if (d > (-0x10))
        {
            attr = (u16)(attr | 0x40);
            sx16 = ((sx16 << 16) + 0x180000) >> 16;
        }
    }
    attr |= (u16)((mode << 8) & 0x300);
    if ((u16)(attr & 0x300) == 0x200)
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
            attr = (u16)(attr | 0x40);
        }
    }
    else if ((y + 0x2C) > 0x9F)
    {
        y = 0x78;
        if (attr & 0x200)
        {
            y = 0x68;
            attr = (u16)(attr | 0x40);
        }
    }
    w = (lang_table_pair(owner->text, (u8 **)arg) >> 16) & 0xFF;
    if (x < 0)
    {
        sx16 = 0x20;
        attr &= 0xFF7F;
        attr |= 0x40;
    }
    else if (x > 0xEF)
    {
        sx16 = 0xD0;
        attr |= 0xC0;
    }
    x = x - ((w << 2) + 0x10);
    if ((x + 0x18) > ((s16)sx16))
    {
        x = ((s16)sx16) - 0x18;
    }
    else if (((x + (w << 3)) + 8) < ((s16)sx16))
    {
        x = ((s16)sx16) - ((w << 3) + 8);
    }
    lim = (s16)sx16;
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
        tail = (((s16)sx16) - (w << 1)) - 0x18;
        if (x < tail)
        {
            x = tail;
        }
    }
    else if (lim > 0xD7)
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
        tail = ((s16)sx16) - 0x18;
        if (x > tail)
        {
            x = tail;
        }
    }
    if (x < 0)
    {
        x = 0;
    }
    else if (((x + (w << 3)) + 0x20) > 0xF0)
    {
        x = 0xD0 - (w << 3);
    }
    len = ((s16)sx16) - x;
    attr = (u16)(attr - 0x100);
    draw_text_prim(owner->text, 4, (s16)x, (s16)y, w, 3, (u16)len, attr, 0, (u8 **)arg);
}

extern const u8 gOwnerEntryTag[];
extern const u8 gOwnerAuxTag[];

/* Sets up the script's text: a text holder (VRAM destination vramAddr, textSize bytes, mode 0xA) with its
 * BG layer (layer, pal, gfx), and the sprites shown over it. Unless keep_slots is set, the screen's 12 slot
 * objects belong to the script and are cleared. Returns the holder's record chain. */
void *owner_init_entry(struct MenuScript *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize, void *gfx,
                       u16 bgArg, u32 curWord20, u8 curMid4, u8 keep_slots)
{
    struct MenuScriptState *state = owner->state;
    u8 *cur = gCurObj;
    u32 zero;
    s32 ownSlots;
    struct TextHolder *text;

    zero = 0;
    *(u16 *)(cur + 0x20) = curWord20;
    ((struct CurFlags28 *)(cur + 0x28))->mid4 = curMid4;
    text = init_text_obj(heap_alloc2(8, 0, gOwnerEntryTag, 0), vramAddr, textSize, 0xA);
    owner->text = text;
    flags_vars_setup_bg_layer(text, layer, pal, gfx, 2, bgArg, (u32)&state->vars[SCRIPT_VAR(52)], zero, zero);
    owner->text->obj->flags.bits.keepMap = 0;
    owner->slotTable = init_slot_table(heap_alloc2(4, 0, gOwnerAuxTag, 0));
    owner->state->ownSlots = keep_slots == 0;
    if (keep_slots == 0)
    {
        struct SlotObjectEntry *slot;
        s16 count;
        struct Sprite *none;
        s32 speed;

        count = 12;
        slot = SCRIPT_SCREEN(owner)->slots;
        none = NULL;
        speed = 0x100;
        for (; count > 0; count--, slot++)
        {
            slot->obj = none;
            slot->moveSpeed = speed;
            slot->flag0 = 1;
        }
    }
    return (void *)load_u32((u32 *)owner->text);
}

/* Counts a script owner's thread waits down by one frame: the main thread's timer, then for each of
 * the 12 slot threads that isn't paused, its tween, slot animation timer and timer waits. */
void owner_tick_records(struct MenuScript *owner)
{
    s16 i;
    struct ScriptThread *thread;
    u16 *flags;

    i = 1;
    thread = owner->state->threads;
    do
    {
        if ((thread->flags & SCRIPT_WAIT_TIMER) != 0)
        {
            tick_obj_timer(owner->ctx, thread);
        }
        i--;
        thread++;
    } while (i > 0);
    i = 0;
    flags = &thread->flags;
    do
    {
        if ((*flags & (SCRIPT_SUSPENDED | SCRIPT_PAUSED)) == 0)
        {
            if ((*flags & SCRIPT_WAIT_MOVE) != 0)
            {
                toggle_on_motion_done(owner, thread, i);
            }
            if ((*flags & SCRIPT_WAIT_ANIM) != 0)
            {
                tick_slot_timer(owner, thread, i);
            }
            if ((*flags & SCRIPT_WAIT_TIMER) != 0)
            {
                tick_obj_timer(owner->ctx, thread);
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
void owner_reset(struct MenuScript *owner)
{
    u8 *slot;
    s16 count;
    u16 scale;

    if (owner->state->ownSlots)
    {
        count = 12;
        slot = (u8 *)SCRIPT_SCREEN(owner)->slots;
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
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, &owner->state->localFlags,
                                                        sizeof owner->state->localFlags);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, owner->state->vars, sizeof owner->state->vars);
    owner->state->mode = 0;
}

/* Saves the settings of a slot's sprite (unkE, animSpeed and the four 2-bit priority fields of
 * unk1F) in its slot entry, or the defaults when the slot has no sprite yet, so that they survive the
 * sprite being set up again; slot_store_object writes them back. */
void slot_load_object(struct MenuScript *owner, u32 index)
{
    u32 shifted = index << 24;
    struct SlotObjectEntry **slots = &SCRIPT_SCREEN(owner)->slots;
    struct SlotObjectEntry *entry = (struct SlotObjectEntry *)((u8 *)*slots + (shifted >> 18));
    struct Sprite *sprite = entry->obj;

    if (sprite != NULL)
    {
        entry->spriteAttr0E = sprite->depth;
        entry->spriteByte20 = sprite->animSpeed;
        entry->spriteBits0 = sprite->priority.bits.prio0;
        entry->spriteBits2 = sprite->priority.bits.prio1;
        entry->spriteBits4 = sprite->priority.bits.prio2;
        entry->spriteBits6 = sprite->priority.bits.prio3;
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

/* Writes the sprite settings saved in slot entry idx (see slot_load_object) back into its sprite:
 * unkE, animSpeed and the four 2-bit priority fields of unk1F. */
void slot_store_object(struct MenuScript *owner, u32 idx)
{
    u32 offset = idx << 24;
    struct SlotObjectEntry **slots = &SCRIPT_SCREEN(owner)->slots;
    struct SlotObjectEntry *entry = (struct SlotObjectEntry *)((u8 *)*slots + (offset >> 18));
    struct Sprite *node = entry->obj;

    node->depth = entry->spriteAttr0E;
    node->animSpeed = entry->spriteByte20;
    node->priority.bits.prio0 = entry->spriteBits0;
    node->priority.bits.prio1 = entry->spriteBits2;
    node->priority.bits.prio2 = entry->spriteBits4;
    node->priority.bits.prio3 = entry->spriteBits6;
}

/* Called for a thread that may have reached the end of its script. Returns 0 while it hasn't, or when
 * a queued script was started in its place (the thread waits on nothing else). Otherwise the thread
 * stops (flags 0, unless it still waits on something) and 1 is returned. At the end it unpauses its
 * caller if SCRIPT_RESUME_CALLER asks for it; the main thread ending also clears mode9A1 unless it's 1. */
u32 record_advance(struct MenuScript *owner, struct ScriptThread *thread)
{
    struct MenuScriptState *state;
    u16 *flags;
    register u32 waits asm("r4");

    if (thread->pc != thread->end)
    {
        return 0;
    }
    flags = &thread->flags;
    if ((*flags & SCRIPT_RESUME_CALLER) != 0)
    {
        struct ScriptThread *caller = &owner->state->threads[thread->caller];

        caller->flags &= ~SCRIPT_PAUSED;
        *flags &= 0xFFFF ^ SCRIPT_RESUME_CALLER;
    }
    waits = *flags & ~SCRIPT_RUNNING;
    if (waits == 0)
    {
        if (thread->nextPc != 0)
        {
            /* start the queued script and empty the queue (waits is 0 here); the raw u16 access
             * to nextFlags keeps the original's register use */
            u8 *nextCaller;
            u8 zero;
            u16 nextFlags;

            thread->pc = thread->nextPc;
            thread->end = thread->nextEnd;
            nextFlags = thread->nextFlags;
            zero = 0;
            *flags = nextFlags;
            nextCaller = &thread->nextCaller;
            thread->caller = *nextCaller;
            thread->nextEnd = waits;
            thread->nextPc = waits;
            *&thread->nextFlags = waits;
            *nextCaller = zero;
            return 0;
        }
        *flags = 0;
    }
    state = owner->state;
    if (state->curThread == 0 && state->mode != 1)
    {
        state->mode = 0;
    }
    return 1;
}

// Runs the decoded command of a script record (opcode at +0xA7, arguments in args) by
// calling its handler. Returns the handler's result: 0 stops the record for this frame,
// nonzero keeps running it. Unknown opcodes are skipped (1).
u32 record_dispatch(struct MenuScript *owner, struct ScriptThread *thread, u32 *args)
{
    u32 result;

    switch (thread->command)
    {
    case RCMD_RESET_CURSOR:
        result = reset_cursor(owner->ctx, thread);
        break;
    case RCMD_RESTORE_OBJ_WORD0:
        result = restore_obj_word0(owner->ctx, thread);
        break;
    case RCMD_SET_OBJ_WORD0_SAVED:
        result = set_obj_word0_saved(owner->ctx, thread, args);
        break;
    case RCMD_SET_OBJ_WORD9C_FLAG:
        result = set_obj_word9c_flag(owner->ctx, thread, args);
        break;
    case RCMD_SET_VALUE:
        result = cmd_set_value(owner, thread, args, owner->state->curThread);
        break;
    case RCMD_SET_NEXT_FLAG4:
        result = cmd_set_next_flag4(owner, thread, args);
        break;
    case RCMD_FIND_RECORD:
        result = cmd_find_record(owner, thread, args, owner->state->curThread);
        break;
    case RCMD_RESET_NEXT_RECORD:
        result = cmd_reset_next_record(owner, thread, args);
        break;
    case RCMD_OBJ_SETUP_GLOBAL:
        result = cmd_obj_setup_global(owner, thread, args);
        break;
    case RCMD_START_MOVE:
        result = cmd_start_move(owner, thread, args);
        break;
    case RCMD_OBJECT_OP_CUR:
        result = cmd_object_op_cur(owner, thread, args);
        break;
    case RCMD_SET_POS_FOR_CURRENT:
        result = cmd_set_pos_for_current(owner, thread, args);
        break;
    case RCMD_OBJ_OP_AE49:
        result = cmd_obj_op_ae49(owner, thread, args);
        break;
    case RCMD_SET_OBJ_FLAGS_LIST2:
        result = cmd_set_obj_flags_list2(owner, thread, args);
        break;
    case RCMD_SET_OBJECT_FLAGS_LIST:
        result = cmd_set_object_flags_list(owner, thread, args);
        break;
    case RCMD_DRAW_TEXT_ITEM_RAW:
        result = draw_text_item_raw(owner->ctx, owner->text, thread, (struct TextItemRec *)args);
        break;
    case RCMD_PLACE_SPRITE:
        result = cmd_place_sprite(owner, owner->text, thread, args);
        break;
    case RCMD_DRAW_TEXT_ITEM:
        result = draw_text_item(owner->ctx, owner->text, thread, args);
        break;
    case RCMD_BRANCH_IF_STATE_BIT:
        result = branch_if_state_bit(owner->ctx, owner->text, thread, args);
        break;
    case RCMD_MAP_RECTS:
        result = map_rects_cmd(owner->ctx, owner->text, thread, args);
        break;
    case RCMD_BUMP_OR_BRANCH:
        result = bump_or_branch_record(owner->ctx, owner->text, thread, args);
        break;
    case RCMD_SET_TEXT_WINDOW_32:
        result = set_text_window_32(owner->ctx, owner->text, args);
        break;
    case RCMD_SLOT_TARGET:
        result = slot_target_cmd(owner->ctx, thread, args);
        break;
    case RCMD_SET_SLOT_PARAM:
        result = set_slot_param(owner->ctx, thread, args);
        break;
    case RCMD_SLOT_VALUE:
        result = slot_value_cmd(owner->ctx, thread, args);
        break;
    case RCMD_SET_RAMP0_IF_ZERO:
        result = set_ramp0_if_zero(owner->ctx, thread, args);
        break;
    case RCMD_COPY_IF_SLOT_BIT:
        result = copy_if_slot_bit(owner->ctx, owner->text, thread, args);
        break;
    case RCMD_STORE_IF_TEXT_BYTE:
        result = store_if_text_byte(owner->ctx, thread, args);
        break;
    case RCMD_SET_VAR_FROM_TEXT_BYTE:
        result = set_var_from_text_byte(owner->ctx, thread, (s16 *)args, owner->state->vars);
        break;
    case RCMD_CLEAR_LIST_ENTRY:
        result = clear_list_entry(owner->ctx, owner->slotTable, thread, args);
        break;
    case RCMD_AUX_ENTRY:
        result = cmd_aux_entry(owner, thread, args);
        break;
    case RCMD_BRANCH_IF_LIST_ENTRY:
        result = branch_if_list_entry(owner->ctx, owner->slotTable, thread, args);
        break;
    case RCMD_CUR_OBJ_BBF8:
        result = cur_obj_bbf8(owner->ctx, thread, args);
        break;
    case RCMD_SET_CUR_OBJ_29:
        result = set_cur_obj_29(owner->ctx, thread, args);
        break;
    case RCMD_SET_CUR_OBJ_26_27:
        result = set_cur_obj_26_27(owner->ctx, thread, args);
        break;
    case RCMD_APPLY_OBJ_MODE:
        result = apply_obj_mode(owner->ctx, thread, args);
        break;
    case RCMD_STORE_OBJ_BYTE_TO_VAR:
        result = store_obj_byte_to_var(owner->ctx, thread, args, owner->state->vars);
        break;
    case RCMD_LIST_TOGGLE:
        result = cmd_list_toggle(owner, thread, args);
        break;
    case RCMD_LATCH_WHEN_READY:
        result = cmd_latch_when_ready(owner, thread);
        break;
    case RCMD_UPDATE_OBJ_COUNTERS:
        result = update_obj_counters(owner->ctx, thread, args);
        break;
    case RCMD_SET_OBJ_FLAG:
        result = set_obj_flag(owner->ctx, thread, args);
        break;
    case RCMD_STORE_OBJ_FIELD:
        result = cmd_store_obj_field(owner->ctx, thread, args, owner->state->vars);
        break;
    case RCMD_UPDATE_AND_STORE:
        result = cmd_update_and_store(owner->ctx, thread, args, owner->state->vars);
        break;
    case RCMD_READ_STORE:
        result = cmd_read_store(owner->ctx, thread, args, owner->state->vars);
        break;
    case RCMD_BINARY_OP:
        result = binary_op_and_set_var(owner->ctx, thread, (struct BinaryOpArgs *)args, owner->state->vars,
                                       &owner->state->localFlags, 0);
        break;
    case RCMD_SET_SHADOW_BITS:
        result = set_shadow_bits(owner->ctx, thread, args);
        break;
    case RCMD_SET_VAR_FROM_KEY_GROUP:
        result =
            set_var_from_key_group(owner->ctx, thread, (struct KeyGroupRecord *)args, owner->state->vars);
        break;
    case RCMD_SET_VAR_FROM_KEYS:
        result = set_var_from_keys(owner->ctx, thread, (struct VarCmd *)args, owner->state->vars);
        break;
    case RCMD_COPY_ON_KEY_MATCH_B:
        result = copy_on_key_match_b(owner->ctx, thread, (struct KeyMatchRecord *)args);
        break;
    case RCMD_COPY_ON_KEY_MATCH_A:
        result = copy_on_key_match_a(owner->ctx, thread, (struct KeyMatchRecord *)args);
        break;
    case RCMD_SET_KEY_MODE_BITS:
        result = set_key_mode_bits(owner->ctx, thread, (u8 *)args);
        break;
    case RCMD_CALL_B0C0:
        result = call_b0c0(owner->ctx, thread, (u16 *)args);
        break;
    case RCMD_COPY_IF_CMP_MATCH:
        result = copy_if_cmp_match(owner->ctx, thread, (struct CmpMatchRecord *)args);
        break;
    case RCMD_RANDOM_OBJ_PLACEMENT:
        result = random_obj_placement(owner->ctx, thread, (struct VarCmd *)args, owner->state->vars);
        break;
    case RCMD_PICK_RANDOM_ENTRY:
        result = pick_random_entry(owner->ctx, thread, args);
        break;
    case RCMD_PUSH_OBJ_ENTRY:
        result = push_obj_entry(owner->ctx, thread, args);
        break;
    case RCMD_SET_OBJ_WORD_98:
        result = set_obj_word_98(owner->ctx, thread, args);
        break;
    case RCMD_POP_OBJ_ENTRY:
        result = pop_obj_entry(owner->ctx, thread);
        break;
    case RCMD_COUNTER_STEP_AND_BRANCH:
        result = counter_step_and_branch(owner->ctx, thread, (struct CounterRec *)args);
        break;
    case RCMD_SET_OBJ_IF_CMP:
        result = set_obj_if_cmp(owner->ctx, thread, (struct CmpRecord *)args);
        break;
    case RCMD_DISPATCH_OBJ_MODE_CALL:
        result = dispatch_obj_mode_call(owner->ctx, thread, args);
        break;
    case RCMD_REQUEST_IF_IDLE:
        result = request_if_idle(owner->ctx, thread, args);
        break;
    case RCMD_SET_VAR_LANG:
        result = cmd_set_var_lang(owner->ctx, thread, (struct VarCmd *)args, owner->state->vars);
        break;
    case RCMD_SLOT_VALUE_BY_KIND:
        result = cmd_slot_value_by_kind(owner, thread, args);
        break;
    case RCMD_SLOT_OP:
        result = cmd_slot_op(owner, thread, args);
        break;
    case RCMD_SET_SLOT_FLAG:
        result = cmd_set_slot_flag(owner, thread, args);
        break;
    case RCMD_SLOT_FIELD:
        result = cmd_slot_field(owner, thread, args);
        break;
    case RCMD_START_MOVE_LIST:
        result = cmd_start_move_list(owner, thread, args);
        break;
    case RCMD_SET_POSITION:
        result = cmd_set_position(owner, thread, args);
        break;
    case RCMD_PLACE_OBJ_FLAGS3:
        result = cmd_place_obj_flags3(owner, thread, args);
        break;
    case RCMD_PLACE_OBJ_SYNC:
        result = cmd_place_obj_sync(owner, thread, args);
        break;
    case RCMD_PLACE_OBJECT:
        result = cmd_place_object(owner, thread, args);
        break;
    case RCMD_PLACE_SLOT_FLAGS:
        result = cmd_place_slot_flags(owner, thread, args);
        break;
    case RCMD_SET_KEY_IGNORE_MASK:
        result = set_key_ignore_mask(owner->ctx, thread, args);
        break;
    case RCMD_PUSH_HANDLE:
        result = cmd_push_handle(owner, thread, args);
        break;
    case RCMD_LATCH_WHEN_FREE:
        result = cmd_latch_when_free(owner, thread);
        break;
    case RCMD_SET_MODE_1:
        result = cmd_set_mode_1(owner, thread, args);
        break;
    case RCMD_LIST_MODE:
        result = cmd_list_mode(owner, thread, args);
        break;
    default:
        goto invalid;
    }
    return (s8)result;
invalid:
    return 1;
}

struct ScreenView;

struct StatsCtx;
struct Sprite;

/*
 * Script command: starts script slot args[1] + 1 of the owner at address args[2]
 * (reset_obj_params_b sets the slot's main pair, reset_obj_params_a its alternate one).
 * Ops 0-1 and 4-5 also hand the running script's position to the slot and continue the
 * running script at args[2]; ops 4-7 use the alternate pair when the slot's flags bit 0
 * is set. Odd ops make the running script wait for the slot (CMD_FLAG_WAITING, slot mode 9
 * instead of 1). Returns 1 to go on with the next command, 0 while waiting.
 */
u32 cmd_set_value(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 caller)
{
    struct ScriptThread *slot = &(owner->state->threads + args[1])[1];
    u32 flags = SCRIPT_RUNNING;

    if (args[0] & 1)
    {
        thread->flags = thread->flags | SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }
    switch (args[0])
    {
    case 0:
    case 1:
        reset_obj_params_b(owner->ctx, slot, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;
    case 2:
    case 3:
        reset_obj_params_b(owner->ctx, slot, args[2], 0, flags, caller);
        break;
    case 4:
    case 5:
        if (SCRIPT_THREAD_IDLE(slot))
            reset_obj_params_b(owner->ctx, slot, thread->pc, args[2], flags, caller);
        else
            reset_obj_params_a(owner->ctx, slot, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;
    case 6:
    case 7:
        if (SCRIPT_THREAD_IDLE(slot))
            reset_obj_params_b(owner->ctx, slot, args[2], 0, flags, caller);
        else
            reset_obj_params_a(owner->ctx, slot, args[2], 0, flags, caller);
        break;
    default:
        break;
    }
    return !(thread->flags & SCRIPT_PAUSED);
}

/* Script command on the running script's slot (cur9A0 - 1): kind 0 or 1 sets the slot's flag bit 0 to
   the kind, kinds 2-4 store 0, 0xF000 or 0x8000 in the u16 at +0xE of the slot's object. Returns 1. */
u32 cmd_slot_value_by_kind(struct MenuScript *owner, void *unused, u32 *args)
{
    struct Sprite *obj;

    switch (args[0])
    {
    case 0:
    case 1:
        SCRIPT_SCREEN(owner)->slots[owner->state->curThread - 1].flag0 = args[0] & 1;
        break;
    case 2:
        obj = SCRIPT_SCREEN(owner)->slots[owner->state->curThread - 1].obj;
        {
            u32 value = 0;
            obj->depth = value;
        }
        break;
    case 3:
        obj = SCRIPT_SCREEN(owner)->slots[owner->state->curThread - 1].obj;
        {
            u32 value = 0xF000;
            obj->depth = value;
        }
        break;
    case 4:
        obj = SCRIPT_SCREEN(owner)->slots[owner->state->curThread - 1].obj;
        {
            u32 value = 0x8000;
            obj->depth = value;
        }
        break;
    }
    return 1;
}

// Script command on the current slot (cur9A0 - 1), chosen by its first word: 0 sets the move speed,
// 1 sets the sprite's animSpeed from the low or high nibble, 2 counts its unkE down and 3 counts it up
// (each taking the counter from another slot), 4 sets unk3D, 5 sets the priority bits prio0/prio1 of
// the sprite's unk1F. Returns 1.
u32 cmd_slot_op(struct MenuScript *owner, void *unused, u32 *args)
{
    u8 slot = owner->state->curThread - 1;
    u32 op = *args++;
    u16 frames;

    switch (op)
    {
    case 0:
    {
        u32 value = *args;

        if (value & 0x40)
            SCRIPT_SCREEN(owner)->slots[slot].moveSpeed = (value & 0xF) << 4;
        else
            SCRIPT_SCREEN(owner)->slots[slot].moveSpeed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[slot].obj;
            u32 low = value & 0xF;

            obj->animSpeed = low;
        }
        else
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[slot].obj;
            u32 high = value << 4;

            obj->animSpeed = high;
        }
        break;
    }
    case 2:
    {
        struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[slot].obj;
        struct Sprite *src = SCRIPT_SCREEN(owner)->slots[*args].obj;

        frames = src->depth;
        if (frames != 0)
            obj->depth = frames - 1;
        break;
    }
    case 3:
    {
        struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[slot].obj;
        struct Sprite *src = SCRIPT_SCREEN(owner)->slots[*args].obj;

        frames = src->depth;
        if (frames > 0xF000)
            obj->depth = frames + 1;
        break;
    }
    case 4:
        SCRIPT_SCREEN(owner)->slots[slot].unk3D = *args;
        break;
    case 5:
    {
        struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[slot].obj;
        u32 value = *args & 3;

        obj->priority.bits.prio1 = value;
        obj->priority.bits.prio0 = value;
        break;
    }
    }
    return 1;
}

/* Script command on one slot of the owner's object list. args[0] is the slot index, args[1] the field:
   0 sets the slot's move speed, 1 sets the byte at obj+0x20. In args[2], bit 6 picks the 4-bit form
   (low nibble, moved up 4 bits); without it the value is a whole byte (speed in 8.8 form). */
u32 cmd_slot_field(struct MenuScript *owner, void *unused, u32 *args)
{
    u8 index = *args++;
    u32 kind = *args++;

    switch (kind)
    {
    case 0:
    {
        u32 value = *args;

        if (value & 0x40)
            SCRIPT_SCREEN(owner)->slots[index].moveSpeed = (value & 0xF) << 4;
        else
            SCRIPT_SCREEN(owner)->slots[index].moveSpeed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[index].obj;
            u32 low = value & 0xF;

            obj->animSpeed = low;
        }
        else
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[index].obj;
            u32 high = value << 4;

            obj->animSpeed = high;
        }
        break;
    }
    }
    return 1;
}

/* Script command: puts an object into the given slot of the owner's list (loading it and its
   tween sprite), sets its tween animation and sprite parameters, and updates the owner's object state. */
u32 cmd_place_object(struct MenuScript *owner, struct ScriptThread *thread, u32 *args)
{
    struct Sprite *sprite;

    slot_load_object(owner, (u8)args[0]);
    ensure_tween_sprite((struct StatsCtx *)SCRIPT_SCREEN(owner), args[0], args[1]);
    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), args[0], args[2], 0);
    slot_store_object(owner, (u8)args[0]);
    sprite = SCRIPT_SCREEN(owner)->slots[args[0]].obj;
    sprite->flags.bits.hold = 0;
    sprite_set_flip(sprite, args[3]);
    return flags_vars_set_obj_state(owner->ctx, thread, sprite, args[4], 0);
}

/* Script command: moves the current slot's object (cur9A0 - 1) to (data[2], data[3]) pixels, in units
 * of 16 pixels when data[0] is nonzero, relative to where it is when data[1] bit 0 is set
 * (tween_move_to). data[1] bits 1-2 are the move mode: in mode 1, data[4] is the speed in whole
 * pixels per frame, or with bit 0x40 set its low 4 bits in sixteenths of a pixel, and a nonzero speed
 * becomes the slot's moveSpeed; in the other modes data[4] goes to tween_move_to as it is. Sets the
 * script record's flag 2 and returns 0. */
u32 cmd_start_move_list(struct MenuScript *owner, struct ScriptThread *thread, s32 *data)
{
    s32 mode = (data[1] >> 1) & 3;
    s32 relative = data[1] & 1;
    u8 index = owner->state->curThread - 1;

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
            SCRIPT_SCREEN(owner)->slots[index].moveSpeed = data[4];
    }
    tween_move_to((struct ScreenView *)SCRIPT_SCREEN(owner), index, mode, relative, data[2], data[3],
                  (s16)data[4]);
    thread->flags = thread->flags | SCRIPT_WAIT_MOVE;
    return 0;
}

/* Script command: sets the current slot's position from data[1] (x) and data[2] (y). Flag bit 1
 * means the values are in tiles (centred, +8, unless bit 0 is clear); bit 0 makes the move relative
 * to the slot's previous fixed-point position. The integer part goes to the slot's object. */
u32 cmd_set_position(struct MenuScript *owner, void *unused, u32 *data)
{
    u8 index = owner->state->curThread - 1;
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
        baseX = SCRIPT_SCREEN(owner)->slots[index].xFix;
        baseY = SCRIPT_SCREEN(owner)->slots[index].yFix;
    }
    else
    {
        baseY = 0;
        baseX = 0;
    }
    SCRIPT_SCREEN(owner)->slots[index].xFix = (data[1] << 8) + baseX;
    SCRIPT_SCREEN(owner)->slots[index].yFix = (data[2] << 8) + baseY;
    SCRIPT_SCREEN(owner)->slots[index].obj->x = data[1] + baseX / 0x100;
    SCRIPT_SCREEN(owner)->slots[index].obj->y = data[2] + baseY / 0x100;
    return 0;
}

/*
 * Script command: places a text box next to the slot args[1] (the box's x and y follow the slot's
 * position) and draws it with the text in args[0]. The box's size comes from args[2] (height from
 * gTextWidthTable, width from args[2] >> 8 or from the language table when that is 0). attr (args[3])
 * picks the frame style and the side and vertical placement; the box is moved to stay on screen.
 * Returns 1 to go on with the next command.
 */
u32 cmd_place_sprite(struct MenuScript *owner, struct TextHolder *unused1, void *unused2, u32 *args)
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

    x = SCRIPT_SCREEN(owner)->slots[args[1]].xFix / 0x100;
    y = SCRIPT_SCREEN(owner)->slots[args[1]].yFix / 0x100;
    slotOfs = SCRIPT_SCREEN(owner)->slots[args[1]].unk3D;
    boxX = x;
    tileH = gTextWidthTable[(u8)args[2]];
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
        width = (lang_table_pair(owner->text, (u8 **)args[5]) >> 16) & 0xFF;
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
            x = ((s16)boxX % 8);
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
                x2 = t + (((s16)boxX % 8) - 8);
            else
                x2 = t;
            x = x2;
        }
    }
    drawW = (s16)boxX - x;
    attr = (u16)(attr - 0x100);
    draw_text_prim(owner->text, (u8)args[0], (s16)x, (s16)y, tileW, tileH, (u16)drawW, attr, (u8)args[4],
                   (u8 **)args[5]);
    return 1;
}

/* Script command: claims an aux slot for the current object's entry in data. When data[2] is set, the aux
   entry follows the object's position (its whole-pixel x and y, the y less its unk3D offset). A data[5] of
   0xFF takes the claim kind from gClaimKindTable. */
u32 cmd_aux_entry(struct MenuScript *owner, void *unused, u32 *data)
{
    u8 slot;
    u8 index = owner->state->curThread - 1;
    u32 offY = 0;
    u32 offX = 0;

    if (data[2] != 0)
    {
        s32 t = SCRIPT_SCREEN(owner)->slots[index].xFix;

        if (t < 0)
            t += 0xFF;
        offX = t >> 8;
        t = SCRIPT_SCREEN(owner)->slots[index].yFix;
        if (t < 0)
            t += 0xFF;
        offY = (t >> 8) - SCRIPT_SCREEN(owner)->slots[index].unk3D;
    }
    if (data[5] == 0xFF)
        data[5] = gClaimKindTable[data[1]];
    slot = claim_table_slot(owner->slotTable, *(u8 *)data, (u8)data[1], *(u8 *)&data[2], *(s16 *)&data[3],
                            *(s16 *)&data[4], *(u8 *)&data[5]);
    if (slot != 0x3F)
    {
        struct SlotEntry *entry = &owner->slotTable->entries[slot];

        entry->offsetX = offX;
        entry->offsetY = offY;
        update_slot_bounds(owner->slotTable, slot);
    }
    return 1;
}

// Script command: waits until the list's object is busy (stats_sub_obj_busy nonzero). Then it copies cmd[5]
// into
// cmd[0] and returns 0 (done). Until then it returns 1 so the script keeps waiting.
u32 cmd_latch_when_ready(struct MenuScript *owner, struct ScriptThread *thread)
{
    if (stats_sub_obj_busy((struct StatsCtx *)SCRIPT_SCREEN(owner)) != 0)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Script command: bit 0 of args[0] picks the variant that starts the owner's list: set runs
   start_sub_obj, clear runs start_sub_obj_display. Always returns 1. */
u32 cmd_list_toggle(struct MenuScript *owner, void *unused, u32 *args)
{
    if (*args & 1)
        start_sub_obj((struct StatsCtx *)SCRIPT_SCREEN(owner));
    else
        start_sub_obj_display((struct StatsCtx *)SCRIPT_SCREEN(owner));
    return 1;
}

/* Command handler. If the owner's list check (stub_return_0, a placeholder that returns 0)
 * isn't 1, copies cmd[5] into cmd[0] and returns 0. Otherwise sets the owner state's mode9A1
 * to 2 and returns 1. */
u32 cmd_set_mode2_or_latch(struct MenuScript *owner, struct ScriptThread *thread)
{
    if ((u8)stub_return_0(SCRIPT_SCREEN(owner)) != 1)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    owner->state->mode = 2;
    return 1;
}

/* Script command start-move: reads x, y and h from the stream, then the mode (low 2 bits of the next word)
 * and a 16-bit speed, starts a relative tween of the current object to (x, y) in the list, and sets flag 2
 * in the command record. Returns 0. */
u32 cmd_start_move(struct MenuScript *owner, struct ScriptThread *thread, u32 *data)
{
    u32 x;
    u32 y;
    u32 h;
    u8 index = owner->state->curThread - 1;

    unpack_stream_values(owner->ctx, data, &x, &y, &h);
    data += 3;
    tween_move_to((struct ScreenView *)SCRIPT_SCREEN(owner), index, data[0] & 3, 1, x, y, *(s16 *)&data[1]);
    thread->flags = thread->flags | SCRIPT_WAIT_MOVE;
    return 0;
}

/* Script command: args[0] picks the list mode. 0 releases the list's slots, 1 updates its sprite objects.
 * Returns 1 to go on with the next command. */
u32 cmd_list_mode(struct MenuScript *owner, void *unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        release_obj_slots((struct StatsCtx *)SCRIPT_SCREEN(owner));
        break;
    case 1:
        update_sprite_obj((struct StatsCtx *)SCRIPT_SCREEN(owner));
        break;
    }
    return 1;
}

/* Script command: sets the owner's mode9A1 to 1, then restores the saved word0 of the owner's
 * script object (at +0x1C) from rec. Returns restore_obj_word0's result. */
u32 cmd_set_mode_1(struct MenuScript *owner, struct ScriptThread *thread, u32 *args)
{
    owner->state->mode = 1;
    return (u8)restore_obj_word0(owner->ctx, thread);
}

/*
 * Script command: goes on (returns 1) only when the unpack queue is empty (gUnpackQueueCount, the
 * number of jobs waiting) and the owner has no handles pending (OwnerState.busy9A2 bit 0). Otherwise
 * the script jumps back to the position saved in rec[5] and the command returns 0 to wait.
 */
u32 cmd_latch_when_free(struct MenuScript *owner, struct ScriptThread *thread)
{
    u32 handlesBusy = owner->state->handlesBusy;

    if ((gUnpackQueueCount | handlesBusy) != 0)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/*
 * Script command: creates an object of kind args[0], loads its record and appends its handle to
 * the owner's handle list (OwnerState.handles, counted in busy9A2 bits 1-7). Sets the list's busy bit.
 * Returns 0.
 */
u32 cmd_push_handle(struct MenuScript *owner, void *unused, u32 *args)
{
    struct MenuScriptState *state;
    u32 handle;

    handle = (u32)create_obj_de4(0, args[0], 1, -1, -1, -1, -1);
    obj_load_record((void *)handle, 0, -1, NULL, 0);
    state = owner->state;
    state->handles[state->handleCount++] = handle;
    owner->state->handlesBusy = 1;
    return 0;
}

/* Script command: for the slot cmd[0] in the owner's object list, keeps its current animation (the sprite's
 * unk24) and sets the tween argument to cmd[1], sets the mirror bit from cmd[2], and sets the sprite's hold
 * flag. Returns 1. */
u32 cmd_set_object_flags_list(struct MenuScript *owner, void *unused, u32 *cmd)
{
    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), cmd[0],
                   SCRIPT_SCREEN(owner)->slots[cmd[0]].obj->animCount, cmd[1]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->slots[cmd[0]].obj, cmd[2]);
    SCRIPT_SCREEN(owner)->slots[cmd[0]].obj->flags.bits.hold = 1;
    return 1;
}

/* Script command: starts a tween on slot cmd[0] of the owner's object list (with cmd[1] and cmd[2]), sets that slot's
 * mirror bit from cmd[3], and sets its sprite's hold flag. Returns 1. */
u32 cmd_set_obj_flags_list2(struct MenuScript *owner, void *unused, u32 *cmd)
{
    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), cmd[0], cmd[1], cmd[2]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->slots[cmd[0]].obj, cmd[3]);
    SCRIPT_SCREEN(owner)->slots[cmd[0]].obj->flags.bits.hold = 1;
    return 1;
}

/* Script command: sets the object in slot cmd[0] to tween animation cmd[1], sets its mirror bit from
 * cmd[2], clears its hold flag, then sets its flags state from cmd[3] and returns
 * that result (the script waits on the object when it is nonzero). */
u32 cmd_obj_op_ae49(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd)
{
    struct Sprite *spr;

    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), cmd[0], cmd[1], 0);
    spr = SCRIPT_SCREEN(owner)->slots[cmd[0]].obj;
    sprite_set_flip(spr, cmd[2]);
    spr->flags.bits.hold = 0;
    return flags_vars_set_obj_state(owner->ctx, thread, spr, cmd[3], 0);
}

/* Script command: loads slot cmd[0] into the owner's working object, makes sure it has a tween sprite,
   sets its tween animation (cmd[2], cmd[3]), stores the object back, then sets the sprite's b6 flag
   (cmd[4]) and bit 0x10 of byte 0x12. Returns 1. */
u32 cmd_place_slot_flags(struct MenuScript *owner, void *unused, u32 *cmd)
{
    slot_load_object(owner, (u8)cmd[0]);
    ensure_tween_sprite((struct StatsCtx *)SCRIPT_SCREEN(owner), cmd[0], cmd[1]);
    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), cmd[0], cmd[2], cmd[3]);
    slot_store_object(owner, (u8)cmd[0]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->slots[cmd[0]].obj, cmd[4]);
    SCRIPT_SCREEN(owner)->slots[cmd[0]].obj->flags.bits.hold = 1;
    return 1;
}

/* Script command: sets the current slot's object to tween animation cmd[0] with argument cmd[1],
 * sets its mirror bit from cmd[2] and sets its hold flag. Returns 1. */
u32 cmd_set_pos_for_current(struct MenuScript *owner, void *unused, u32 *cmd)
{
    u8 slot = owner->state->curThread - 1;

    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), slot, cmd[0], cmd[1]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->slots[slot].obj, cmd[2]);
    SCRIPT_SCREEN(owner)->slots[slot].obj->flags.bits.hold = 1;
    return 1;
}

/* Script command: sets the current slot's object to the animation cmd[0], clears its 0x10 flag bit, sets the
 * mirror bit from cmd[1] and then sets its flags state from cmd[2]. */
u32 cmd_object_op_cur(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd)
{
    u8 slot = owner->state->curThread - 1;
    struct Sprite *spr;

    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), slot, cmd[0], 0);
    spr = SCRIPT_SCREEN(owner)->slots[slot].obj;
    spr->flags.bits.hold = 0;
    sprite_set_flip(spr, cmd[1]);
    return flags_vars_set_obj_state(owner->ctx, thread, spr, cmd[2], 0);
}

/* Places the current slot's object at the position and animation given by cmd[0..3]: loads it, sets up
 * its tween sprite and animation, stores it back, and sets its sprite's hold flag. Returns 1. */
u32 cmd_place_obj_sync(struct MenuScript *owner, void *unused, u32 *cmd)
{
    u8 index = owner->state->curThread - 1;

    slot_load_object(owner, index);
    ensure_tween_sprite((struct StatsCtx *)SCRIPT_SCREEN(owner), index, cmd[0]);
    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), index, cmd[1], cmd[2]);
    slot_store_object(owner, index);
    sprite_set_flip(SCRIPT_SCREEN(owner)->slots[index].obj, cmd[3]);
    SCRIPT_SCREEN(owner)->slots[index].obj->flags.bits.hold = 1;
    return 1;
}

/* Script command: loads the current object into its slot, sets its tween sprite and animation,
 * clears its 0x10 flag, sets the mirror bit from cmd[2] and then sets its flags state from cmd[3]. */
u32 cmd_place_obj_flags3(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd)
{
    u8 slot = owner->state->curThread - 1;
    struct Sprite *spr;

    slot_load_object(owner, slot);
    ensure_tween_sprite((struct StatsCtx *)SCRIPT_SCREEN(owner), slot, cmd[0]);
    set_tween_anim((struct StatsCtx *)SCRIPT_SCREEN(owner), slot, cmd[1], 0);
    slot_store_object(owner, slot);
    spr = SCRIPT_SCREEN(owner)->slots[slot].obj;
    spr->flags.bits.hold = 0;
    sprite_set_flip(spr, cmd[2]);
    return flags_vars_set_obj_state(owner->ctx, thread, spr, cmd[3], 0);
}

/* Script command: resets the global effect slot at gEffectState + 0x1F8 with the object word cmd[1] (flags
 * 1, mask 0xFF). */
u32 cmd_obj_setup_global(struct MenuScript *owner, void *unused, u32 *cmd)
{
    reset_obj_params_b(owner->ctx, &gEffectState->threads[FIELD_THREAD_3], cmd[1], 0, SCRIPT_RUNNING, 0xFF);
    return 1;
}

/* Script command: for slot cmd[0] it clears the u16 at +0x148 of that slot's 0xA8-byte record and copies the
 * next record's second word into its first word. It also sets the slot sprite's animation end mode
 * to 1 (hold the last frame). Returns 1. */
u32 cmd_reset_next_record(struct MenuScript *owner, void *unused, u32 *cmd)
{
    u32 idx = cmd[0];
    struct ScriptThread *thread = &(&owner->state->threads[idx])[1];
    struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[idx].obj;

    thread->flags = 0;
    thread->pc = thread->end;
    obj->flags.bits.mode = 1;
    return 1;
}

extern u8 gOwnerTypeCreateDestroy[]; /* handler table of the Owner task (Owner.type) */
extern u8 gStateTag[];

/* Script command "set slot flag": cmd[0] is the slot's index in the owner's object list, cmd[1] the
 * value for the slot's flag0 bit. */
u32 cmd_set_slot_flag(struct MenuScript *owner, void *unused, u32 *cmd)
{
    SCRIPT_SCREEN(owner)->slots[cmd[0]].flag0 = cmd[1];
    return 1;
}

/* Script command: looks for an active record (bit 0 of +0xA0) whose key byte (+0xA4) is `key`. args[0] == 0
 * searches only record args[1]; otherwise all 12 records of the owner's state are searched. On a hit, cmd[0]
 * gets cmd[5] and the function returns 0; otherwise it returns 1. */
u32 cmd_find_record(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 key)
{
    struct ScriptThread *slot = &owner->state->threads[1];
    u32 count = 12;
    s16 remaining;

    if (args[0] == 0)
    {
        slot += args[1];
        count = 1;
    }
    remaining = count;
    if (remaining != 0)
    {
        do
        {
            if ((slot->flags & SCRIPT_RUNNING) != 0 && slot->caller == key)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            remaining--;
            slot++;
        } while (remaining > 0);
    }
    return 1;
}

/* Script command: cmd[0] == 0 sets bit 4 of record cmd[1]'s u16 flags at +0x148, 1 clears it; other values
 * do nothing. Returns 1. */
u32 cmd_set_next_flag4(struct MenuScript *owner, void *unused, u32 *cmd)
{
    u16 flagBit = SCRIPT_PAUSED;
    struct ScriptThread *thread = &owner->state->threads[cmd[1]];

    u16 *flags;

    switch (cmd[0])
    {
    case 0:
        flags = &thread[1].flags;
        *flags |= flagBit;
        break;
    case 1:
        flags = &thread[1].flags;
        *flags &= 0xFFFF ^ SCRIPT_PAUSED;
        break;
    default:
        return 1;
    }
    return 1;
}

/* Runs a script record while it is enabled (bit 0 of its flags at +0xA0): each step advances
   the record, decodes its next stream run into words, and dispatches it. Stops when the record
   ends or a dispatch returns 0. Returns 1 when the record ran, 0 when it's disabled. */
u32 run_record(struct MenuScript *owner, struct ScriptThread *thread)
{
    u32 words[13];
    u32 advanced;

    if (SCRIPT_THREAD_IDLE(thread))
        return 0;
    while ((advanced = (u8)record_advance(owner, thread)) == 0)
    {
        decode_stream_run(thread, words, gSaveData, owner->state->vars, &owner->state->localFlags,
                          (u32 *)advanced);
        if ((u8)record_dispatch(owner, thread, words) == 0)
            break;
    }
    return 1;
}

/* Releases the handles pushed for this owner (cmd_push_handle), then clears the handle count
 * and the busy bit in OwnerState.busy9A2. */
void owner_release_handles(struct MenuScript *owner)
{
    s16 remaining = owner->state->handleCount;
    u32 *handle = owner->state->handles;

    if (remaining != 0)
    {
        do
        {
            if (*handle != 0)
            {
                release_obj_131c((struct Sprite *)(*handle));
                *handle = 0;
            }
            remaining--;
            handle++;
        } while (remaining > 0);
    }
    owner->state->handleCount = 0;
    owner->state->handlesBusy = 0;
}

/* Zeroes the owner's 13 command records (0xA8 bytes each, from owner->state) with the RAM fill routine. */
void clear_command_records(struct MenuScript *owner)
{
    s16 remaining = 13;
    struct ScriptThread *thread = owner->state->threads;

    do
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, thread, sizeof *thread);
        thread++;
        remaining--;
    } while (remaining > 0);
}

/* Ticks the timer of the object in owner's slot[index]: sets its sprite's animation end mode to 1
 * (hold the last frame); once the animation is done, counts word9C down and sets the mode back to 0
 * (loop). At zero the sprite gets its hold flag and the timer's halfA0 bit 0x20 flips. */
void tick_slot_timer(struct MenuScript *owner, struct ScriptThread *thread, u8 index)
{
    struct Sprite *obj = SCRIPT_SCREEN(owner)->slots[index].obj;

    obj->flags.bits.mode = 1;
    if (obj->flags.bits.animDone)
    {
        if (--thread->waitTimer == 0)
        {
            obj->flags.bits.hold = 1;
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }
        obj->flags.bits.mode = 0;
    }
}

/* Flips bit 1 of the word at +0xA0 of the script thread once the tween of object slot `slot` has finished. */
void toggle_on_motion_done(struct MenuScript *owner, struct ScriptThread *thread, u8 slot)
{
    if (tween_step((struct ScreenView *)SCRIPT_SCREEN(owner), slot) == 1)
        thread->flags ^= SCRIPT_WAIT_MOVE;
}

/* Returns the owner state's mode byte (mode9A1): begin_state_mode sets it to 2, and the state scripts set
 * it to 1 or 2. */
u8 state_mode(struct MenuScript *owner)
{
    return owner->state->mode;
}

/* Stops the owner: resets it, releases its handles, and clears bit 0 of the word at +0x100 in the save
 * block (gSaveData). */
void owner_stop(struct MenuScript *owner)
{
    u32 *word;

    owner_reset(owner);
    owner_release_handles(owner);
    word = &gSaveData->flags[0x700 / 32];
    *word &= -2;
}

/* When the owner keeps its own 12 slot objects (flags9A3 bit 0), clears the animSpeed of each
 * one's sprite; then clears the owner's command records. */
void clear_slot_marks(struct MenuScript *owner)
{
    if (owner->state->ownSlots)
    {
        s16 remaining = 12;
        struct SlotObjectEntry *slot = SCRIPT_SCREEN(owner)->slots;

        do
        {
            if (slot->obj != NULL)
                slot->obj->animSpeed = 0;
            slot++;
            remaining--;
        } while (remaining > 0);
    }
    clear_command_records(owner);
}

void owner_reset_commands(struct MenuScript *owner)
{
    // Clears the owner's 13 command records, then resets its state.
    clear_command_records(owner);
    owner_reset(owner);
}

/* Starts the owner's state block on arg: resets the object parameters at owner+0x1C from the state,
 * then sets the state's mode to 2. */
void begin_state_mode(struct MenuScript *owner, u32 pc)
{
    reset_obj_params_b(owner->ctx, &owner->state->threads[0], pc, 0, SCRIPT_RUNNING, 0xFF);
    owner->state->mode = 2;
}

/* Clears the owner's entry rectangles: slot 4 of its entry block is cleared, then the map rects
   selected by mask 0x10 are copied. */
void owner_clear_entries(struct MenuScript *owner)
{
    clear_slot_rect(owner->text, 4);
    copy_map_rects(owner->text, 0x10);
}

/* Destructor of the Owner task (the counterpart of owner_create): stops it, releases its aux pair,
   its object parts and its state block, points the var block's text tables back at their default
   set (0) and takes the task out of the task list. */
void owner_destroy(struct MenuScript *owner, u32 arg)
{
    owner->task.vtable = gOwnerTypeCreateDestroy;
    owner_stop(owner);
    if (owner->slotTable != NULL)
    {
        free_ptr_pair((void **)owner->slotTable, 3);
        owner->slotTable = NULL;
    }
    if (owner->text != NULL)
    {
        release_obj_parts(owner->text, 3);
        owner->text = NULL;
    }
    heap_free(owner->state);
    set_script_commands(gSaveData, SCRIPT_COMMANDS_FIELD);
    task_remove(&owner->task, arg);
}

/* Constructor of the Owner task (the counterpart of owner_destroy): inserts it in the task list,
   allocates and clears its 0x9A8-byte state block and points the var block's text tables at
   set 2. */
struct MenuScript *owner_create(struct MenuScript *owner, u32 prio, u8 *arg)
{
    struct MenuScriptState *state;

    task_insert(&owner->task, prio, arg);
    owner->task.vtable = gOwnerTypeCreateDestroy;
    owner->text = NULL;
    owner->slotTable = NULL;
    state = heap_alloc_raw(1, sizeof *state, gStateTag);
    owner->state = state;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, state, sizeof *state);
    set_script_commands(gSaveData, SCRIPT_COMMANDS_MENU);
    return owner;
}
