/* Script owner: its per-frame step, script records and record commands, and create/destroy. */

#include "global.h"
#include "struct/screen_timer.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/field_obj.h"
#include "struct/text_obj.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "struct/obj_list.h"
#include "system/ram_routines.h"
#include "scene/obj_blocks.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "scene/script_owner.h"
#include "script/script_commands.h"
#include "script/var_cmds.h"
#include "gfx/sprite_parts.h"
#include "menu/party_stats.h"
#include "text/text_box.h"
#include "text/speech_box.h"
#include "struct/sprite.h"

// Sets the sprite's mirror bit.
static inline void sprite_set_flip(struct Sprite *spr, u32 flag)
{
    spr->oam.bits.flipX = flag;
}

/* the menu screen a script runs in */
#define SCRIPT_SCREEN(script) ((struct PauseMenu *)(script)->task.parent)

// Runs one frame of a script owner: counts its threads' waits down, runs the main thread unless it
// is paused or waiting on a timer, then every slot thread that isn't paused or waiting (curSlot tells
// the script whose it is), and steps the text layer. When the owner keeps its own slot objects, each
// of the 4 text box sprites that follows one is moved onto it (raised by its height).
void menu_script_update(struct MenuScript *owner)
{
    struct MenuScriptState *state = owner->state;
    u8 *cur = &state->curThread;
    struct ScriptThread *thread;
    struct ScriptThread *end;
    struct Emote *entry;
    s16 i;

    state->handlesBusy = 0;
    menu_script_update_waits(owner);
    *cur = 0;
    thread = state->threads;
    if ((thread->flags & (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER)) == 0)
    {
        menu_script_run_thread(owner, thread);
    }
    *cur = *cur + 1;
    thread++;
    end = thread + 12;
    while (thread != end)
    {
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM)) == 0)
        {
            owner->state->vars[SCRIPT_VAR(MENU_VAR_SLOT)] = *cur - 1;
            menu_script_run_thread(owner, thread);
        }
        thread++;
        *cur = *cur + 1;
    }
    if (owner->text->state->openBoxes != 0)
    {
        owner->text->state->openBoxes = text_layer_update(owner->text);
    }
    if (owner->state->ownSlots != 0)
    {
        i = 0;
        entry = owner->slotTable->entries;
        do
        {
            if (emote_countdown(owner->slotTable, i) != 0)
            {
                if (entry->follow != 0)
                {
                    struct TweenEntry *obj = &SCRIPT_SCREEN(owner)->tweens[entry->entity];
                    entry->offsetX = obj->x / 0x100;
                    entry->offsetY = obj->y / 0x100 - obj->height;
                }
                emote_place(owner->slotTable, i);
            }
            i++;
            entry++;
        } while (i < 4);
    }
}

void menu_script_speech_box_at(struct MenuScript *owner, s32 x, s32 y, u32 text)
{
    s16 tailX;
    u32 flags;
    u32 leadIdx;
    struct FieldObj *leader;
    s32 leadX;
    s32 leadY;
    s32 cols;
    s32 tailOfs;

    tailX = x;
    flags = 9; /* frame style 1, tail style 1 */
    leadIdx = ((struct Room *)SCRIPT_SCREEN(owner))->leader;
    leader = *(((struct Room *)SCRIPT_SCREEN(owner))->entries + leadIdx);
    room_entry_screen_pos((struct Room *)SCRIPT_SCREEN(owner), leadIdx, &leadX, &leadY);
    SPEECH_BOX_AVOID_LEADER(x, y, 3, 8, leadX, leadY, leader->spriteHeight, tailX, flags);
    SPEECH_BOX_PLACE_Y(y, 3, 8, flags, (u16)(flags & SPEECH_BOX_SIDE));
    cols = (lang_text_size(owner->text, (u8 **)text) >> 16) & 0xFF;
    SPEECH_BOX_PLACE_X(x, tailX, cols, flags, 0xC8);
    if (x < 0)
        x = 0;
    else if (x + (cols << 3) + 0x20 > 0xF0)
        x = 0xD0 - (cols << 3);
    tailOfs = tailX - x;
    flags = (u16)(flags - SPEECH_BOX_BELOW);
    TEXT_BOX_OPEN_WORD_FLAGS(owner->text, 4, (s16)x, (s16)y, cols, 3, (u16)tailOfs, flags, 0, (u8 **)text);
}

extern const u8 gHeapTagMenuText[];
extern const u8 gHeapTagMenuEmotes[];

/* Sets up the script's text: a text holder (VRAM destination vramAddr, textSize bytes, mode 0xA) with its
 * BG layer (layer, pal, gfx), and the sprites shown over it. Unless keep_slots is set, the screen's 12 slot
 * objects belong to the script and are cleared. Returns the holder's record chain. */
struct TileHeap *menu_script_init_text(struct MenuScript *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize,
                                       void *gfx, u16 bgArg, u32 timerTile, u8 timerPalette, u8 keep_slots)
{
    struct MenuScriptState *state = owner->state;
    struct TextLayer *text;

    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    text =
        text_layer_init(heap_new(sizeof(struct TextLayer), 0, gHeapTagMenuText, 0), vramAddr, textSize, 0xA);
    owner->text = text;
    text_layer_set_bg(text, layer, pal, gfx, 2, bgArg, &state->vars[SCRIPT_VAR(52)], NULL, NULL);
    owner->text->state->flags.bits.keepMap = 0;
    owner->slotTable = emotes_init(heap_new(sizeof(struct Emotes), 0, gHeapTagMenuEmotes, 0));
    owner->state->ownSlots = keep_slots == 0;
    if (keep_slots == 0)
    {
        struct TweenEntry *slot;
        s16 count;

        count = 12;
        slot = SCRIPT_SCREEN(owner)->tweens;
        for (; count > 0; count--, slot++)
        {
            slot->sprite = NULL;
            slot->speed = 0x100;
            slot->shown = 1;
        }
    }
    return text_layer_heap(owner->text);
}

/* Counts a script owner's thread waits down by one frame: the main thread's timer, then for each of
 * the 12 slot threads that isn't paused, its tween, slot animation timer and timer waits. */
void menu_script_update_waits(struct MenuScript *owner)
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
            thread_count_wait(owner->ctx, thread);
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
                menu_script_step_move(owner, thread, i);
            }
            if ((*flags & SCRIPT_WAIT_ANIM) != 0)
            {
                menu_script_count_anim(owner, thread, i);
            }
            if ((*flags & SCRIPT_WAIT_TIMER) != 0)
            {
                thread_count_wait(owner->ctx, thread);
            }
        }
        i++;
        flags += sizeof(struct ScriptThread) / sizeof(u16);
        thread++;
    } while (i <= 11);
}

/* Resets a script owner: when it keeps its own 12 slot objects, destroys each one's sprite node
 * (sprite_delete) and resets the slot (scale 0x100, enabled); then clears the params and the
 * script variables (through curSlot and bgArg998) and the mode. */
void menu_script_reset(struct MenuScript *owner)
{
    u8 *slot;
    s16 count;
    u16 scale;

    if (owner->state->ownSlots)
    {
        count = 12;
        slot = (u8 *)SCRIPT_SCREEN(owner)->tweens;
        do
        {
            if (*(u32 *)slot != 0)
            {
                sprite_delete(*(void **)slot);
                *(u32 *)slot = 0;
                scale = 0x100;
                *(u16 *)(slot + 0x3A) = scale;
                slot[0x3C] |= 1;
            }
            slot += 0x40;
            count--;
        } while (count > 0);
    }
    MEM_FILL(0, &owner->state->localFlags, sizeof owner->state->localFlags);
    MEM_FILL(0, owner->state->vars, sizeof owner->state->vars);
    owner->state->mode = 0;
}

/* Saves the settings of a slot's sprite (depth, animSpeed and the four priorities) in
 * its entry, or the defaults when the slot has no sprite yet, so that they survive the
 * sprite being set up again; menu_slot_restore_sprite writes them back. */
void menu_slot_save_sprite(struct MenuScript *owner, u8 index)
{
    struct TweenEntry *entry = &SCRIPT_SCREEN(owner)->tweens[index];
    struct Sprite *sprite = entry->sprite;

    if (sprite != NULL)
    {
        entry->savedDepth = sprite->depth;
        entry->savedAnimSpeed = sprite->animSpeed;
        entry->savedPrio0 = sprite->priority.bits.prio0;
        entry->savedPrio1 = sprite->priority.bits.prio1;
        entry->savedPrio2 = sprite->priority.bits.prio2;
        entry->savedPrio3 = sprite->priority.bits.prio3;
    }
    else
    {
        entry->savedDepth = 0x8000;
        entry->savedAnimSpeed = 0x10;
        entry->savedPrio3 = 1;
        entry->savedPrio2 = 1;
        entry->savedPrio1 = 1;
        entry->savedPrio0 = 1;
    }
}

/* Writes the sprite settings saved in slot entry idx (see menu_slot_save_sprite) back into its sprite. */
void menu_slot_restore_sprite(struct MenuScript *owner, u8 idx)
{
    struct TweenEntry *entry = &SCRIPT_SCREEN(owner)->tweens[idx];
    struct Sprite *node = entry->sprite;

    node->depth = entry->savedDepth;
    node->animSpeed = entry->savedAnimSpeed;
    node->priority.bits.prio0 = entry->savedPrio0;
    node->priority.bits.prio1 = entry->savedPrio1;
    node->priority.bits.prio2 = entry->savedPrio2;
    node->priority.bits.prio3 = entry->savedPrio3;
}

/* Called for a thread that may have reached the end of its script. Returns 0 while it hasn't, or when
 * a queued script was started in its place (the thread waits on nothing else). Otherwise the thread
 * stops (flags 0, unless it still waits on something) and 1 is returned. At the end it unpauses its
 * caller if SCRIPT_RESUME_CALLER asks for it; the main thread ending also clears mode9A1 unless it's 1. */
u8 menu_script_next_command(struct MenuScript *owner, struct ScriptThread *thread)
{
    struct MenuScriptState *state;
    u32 waits;

    if (thread->pc != thread->end)
        return 0;
    if ((thread->flags & SCRIPT_RESUME_CALLER) != 0)
    {
        struct ScriptThread *caller = &owner->state->threads[thread->caller];

        caller->flags &= ~SCRIPT_PAUSED;
        thread->flags &= 0xFFFF ^ SCRIPT_RESUME_CALLER;
    }
    waits = thread->flags & ~SCRIPT_RUNNING;
    if (waits == 0)
    {
        if (thread->nextPc != 0)
        {
            /* start the queued script and empty the queue (waits is 0 here); the raw u16 access
             * to nextFlags keeps the original's register use */

            thread->pc = thread->nextPc;
            thread->end = thread->nextEnd;
            thread->flags = thread->nextFlags;
            thread->caller = thread->nextCaller;
            thread->nextEnd = waits;
            thread->nextPc = waits;
            *&thread->nextFlags = waits;
            thread->nextCaller = 0;
            return 0;
        }
        thread->flags = 0;
    }
    state = owner->state;
    if (state->curThread == 0 && state->mode != 1)
        state->mode = 0;
    return 1;
}

// Runs the decoded command of a script record (opcode at +0xA7, arguments in args) by
// calling its handler. Returns the handler's result: 0 stops the record for this frame,
// nonzero keeps running it. Unknown opcodes are skipped (1).
s8 menu_script_run_command(struct MenuScript *owner, struct ScriptThread *thread, u32 *args)
{
    switch (thread->command)
    {
    case CMD_END:
        return cmd_end(owner->ctx, thread);
    case CMD_RETURN:
        return cmd_return(owner->ctx, thread);
    case CMD_BRANCH_OR_CALL:
        return cmd_branch_or_call(owner->ctx, thread, args);
    case CMD_WAIT:
        return cmd_wait(owner->ctx, thread, args);
    case CMD_START_SCRIPT:
        return cmd_menu_start_slot_script(owner, thread, args, owner->state->curThread);
    case CMD_PAUSE_SCRIPT:
        return cmd_menu_pause_slot_script(owner, thread, args);
    case CMD_WAIT_SCRIPT:
        return cmd_menu_wait_slot_script(owner, thread, args, owner->state->curThread);
    case CMD_STOP_SCRIPT:
        return cmd_menu_stop_slot_script(owner, thread, args);
    case CMD_START_THREAD:
        return cmd_menu_start_side_script(owner, thread, args);
    case CMD_MOVE_IN_DIRECTION:
        return cmd_menu_own_move_in_direction(owner, thread, args);
    case CMD_PLAY_ANIM:
        return cmd_menu_own_play_anim(owner, thread, args);
    case CMD_SHOW_ANIM:
        return cmd_menu_own_show_anim(owner, thread, args);
    case CMD_OTHER_PLAY_ANIM:
        return cmd_menu_slot_play_anim(owner, thread, args);
    case CMD_OTHER_SHOW_ANIM:
        return cmd_menu_slot_show_anim(owner, thread, args);
    case CMD_OTHER_SHOW_FRAME:
        return cmd_menu_slot_show_frame(owner, thread, args);
    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(owner->ctx, owner->text, thread, (struct TextBoxCmd *)args);
    case CMD_SPEECH_BOX:
        return cmd_menu_speech_box(owner, owner->text, thread, args);
    case CMD_TEXT_BOX:
        return cmd_text_box(owner->ctx, owner->text, thread, args);
    case CMD_WAIT_TEXT:
        return cmd_wait_text(owner->ctx, owner->text, thread, args);
    case CMD_CLOSE_TEXT:
        return cmd_close_text(owner->ctx, owner->text, thread, args);
    case CMD_TEXT_PAUSE:
        return cmd_text_pause(owner->ctx, owner->text, thread, args);
    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(owner->ctx, owner->text, args);
    case CMD_MUSIC:
        return cmd_music(owner->ctx, thread, args);
    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(owner->ctx, thread, args);
    case CMD_SOUND:
        return cmd_sound(owner->ctx, thread, args);
    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(owner->ctx, thread, args);
    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(owner->ctx, owner->text, thread, args);
    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(owner->ctx, thread, args);
    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(owner->ctx, thread, (s16 *)args, owner->state->vars);
    case CMD_HIDE_EMOTE:
        return cmd_hide_emote(owner->ctx, owner->slotTable, thread, args);
    case CMD_SHOW_EMOTE:
        return cmd_menu_own_show_emote(owner, thread, args);
    case CMD_WAIT_EMOTE:
        return cmd_wait_emote(owner->ctx, owner->slotTable, thread, args);
    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(owner->ctx, thread, args);
    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(owner->ctx, thread, args);
    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(owner->ctx, thread, args);
    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(owner->ctx, thread, args);
    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(owner->ctx, thread, args, owner->state->vars);
    case CMD_FADE:
        return cmd_menu_fade(owner, thread, args);
    case CMD_WAIT_FADE:
        return cmd_menu_wait_fade(owner, thread);
    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(owner->ctx, thread, args);
    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(owner->ctx, thread, args);
    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(owner->ctx, thread, args, owner->state->vars);
    case CMD_CHANGE_GOODS:
        return cmd_change_goods(owner->ctx, thread, args, owner->state->vars);
    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(owner->ctx, thread, args, owner->state->vars);
    case CMD_SET_VAR:
        return cmd_set_var(owner->ctx, thread, (struct SetVarCmd *)args, owner->state->vars,
                           &owner->state->localFlags, NULL);
    case CMD_PRESS_KEYS:
        return cmd_press_keys(owner->ctx, thread, args);
    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(owner->ctx, thread, (struct SetVarKeysCmd *)args, owner->state->vars);
    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(owner->ctx, thread, (struct VarCmd *)args, owner->state->vars);
    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(owner->ctx, thread, (struct BranchIfKeysCmd *)args);
    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(owner->ctx, thread, (struct BranchIfKeysCmd *)args);
    case CMD_TURN_DPAD:
        return cmd_turn_dpad(owner->ctx, thread, (u8 *)args);
    case CMD_SET_KEY_SOUNDS:
        return cmd_set_key_sounds(owner->ctx, thread, (u16 *)args);
    case CMD_BRANCH_IF:
        return cmd_branch_if(owner->ctx, thread, (struct BranchIfCmd *)args);
    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(owner->ctx, thread, (struct VarCmd *)args, owner->state->vars);
    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(owner->ctx, thread, args);
    case CMD_LOOP_START:
        return cmd_loop_start(owner->ctx, thread, args);
    case CMD_SWITCH:
        return cmd_switch(owner->ctx, thread, args);
    case CMD_LOOP_LEAVE:
        return cmd_loop_leave(owner->ctx, thread);
    case CMD_LOOP_NEXT:
        return cmd_loop_next(owner->ctx, thread, (struct LoopNextCmd *)args);
    case CMD_CASE:
        return cmd_case(owner->ctx, thread, (struct CaseCmd *)args);
    case CMD_SYSTEM:
        return cmd_system(owner->ctx, thread, args);
    case CMD_RUMBLE:
        return cmd_rumble(owner->ctx, thread, args);
    case CMD_SET_VAR_LANGUAGE:
        return cmd_set_var_language(owner->ctx, thread, (struct VarCmd *)args, owner->state->vars);
    case MENU_CMD_OWN_SET_SHOWN:
        return cmd_menu_own_set_shown(owner, thread, args);
    case MENU_CMD_OWN_SET_VALUE:
        return cmd_menu_own_set_value(owner, thread, args);
    case MENU_CMD_SLOT_SET_SHOWN:
        return cmd_menu_slot_set_shown(owner, thread, args);
    case MENU_CMD_SLOT_SET_VALUE:
        return cmd_menu_slot_set_value(owner, thread, args);
    case MENU_CMD_OWN_MOVE:
        return cmd_menu_own_move(owner, thread, args);
    case MENU_CMD_OWN_SET_POSITION:
        return cmd_menu_own_set_position(owner, thread, args);
    case MENU_CMD_OWN_PLAY_SPRITE_ANIM:
        return cmd_menu_own_play_sprite_anim(owner, thread, args);
    case MENU_CMD_OWN_SHOW_SPRITE_ANIM:
        return cmd_menu_own_show_sprite_anim(owner, thread, args);
    case MENU_CMD_SLOT_PLAY_SPRITE_ANIM:
        return cmd_menu_slot_play_sprite_anim(owner, thread, args);
    case MENU_CMD_SLOT_SHOW_SPRITE_ANIM:
        return cmd_menu_slot_show_sprite_anim(owner, thread, args);
    case MENU_CMD_ALLOW_KEYS:
        return cmd_menu_allow_keys(owner->ctx, thread, args);
    case MENU_CMD_LOAD_SPRITE:
        return cmd_menu_load_sprite(owner, thread, args);
    case MENU_CMD_WAIT_UNPACKING:
        return cmd_menu_wait_unpacking(owner, thread);
    case MENU_CMD_RETURN:
        return cmd_menu_return(owner, thread, args);
    case MENU_CMD_SHOW_CURSOR:
        return cmd_menu_show_cursor(owner, thread, args);
    default:
        return 1;
    }
}

struct PauseMenu;

struct Sprite;

/*
 * Script command: starts script slot args[1] + 1 of the owner at address args[2]
 * (thread_start_script sets the slot's main pair, thread_queue_script its alternate one).
 * Ops 0-1 and 4-5 also hand the running script's position to the slot and continue the
 * running script at args[2]; ops 4-7 use the alternate pair when the slot's flags bit 0
 * is set. Odd ops make the running script wait for the slot (CMD_FLAG_WAITING, slot mode 9
 * instead of 1). Returns 1 to go on with the next command, 0 while waiting.
 */
u32 cmd_menu_start_slot_script(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 caller)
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
        thread_start_script(owner->ctx, slot, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;
    case 2:
    case 3:
        thread_start_script(owner->ctx, slot, args[2], 0, flags, caller);
        break;
    case 4:
    case 5:
        if (SCRIPT_THREAD_IDLE(slot))
            thread_start_script(owner->ctx, slot, thread->pc, args[2], flags, caller);
        else
            thread_queue_script(owner->ctx, slot, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;
    case 6:
    case 7:
        if (SCRIPT_THREAD_IDLE(slot))
            thread_start_script(owner->ctx, slot, args[2], 0, flags, caller);
        else
            thread_queue_script(owner->ctx, slot, args[2], 0, flags, caller);
        break;
    default:
        break;
    }
    return !(thread->flags & SCRIPT_PAUSED);
}

/* Script command on the running script's slot (cur9A0 - 1): kind 0 or 1 sets the slot's flag bit 0 to
   the kind, kinds 2-4 store 0, 0xF000 or 0x8000 in the u16 at +0xE of the slot's object. Returns 1. */
u32 cmd_menu_own_set_shown(struct MenuScript *owner, void *unused, u32 *args)
{
    struct Sprite *obj;

    switch (args[0])
    {
    case 0:
    case 1:
        SCRIPT_SCREEN(owner)->tweens[owner->state->curThread - 1].shown = args[0] & 1;
        break;
    case 2:
        obj = SCRIPT_SCREEN(owner)->tweens[owner->state->curThread - 1].sprite;
        {
            u32 value = 0;
            obj->depth = value;
        }
        break;
    case 3:
        obj = SCRIPT_SCREEN(owner)->tweens[owner->state->curThread - 1].sprite;
        {
            u32 value = 0xF000;
            obj->depth = value;
        }
        break;
    case 4:
        obj = SCRIPT_SCREEN(owner)->tweens[owner->state->curThread - 1].sprite;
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
// (each taking the counter from another slot), 4 sets the height, 5 sets the sprite's priorities prio0
// and prio1. Returns 1.
u32 cmd_menu_own_set_value(struct MenuScript *owner, void *unused, u32 *args)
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
            SCRIPT_SCREEN(owner)->tweens[slot].speed = (value & 0xF) << 4;
        else
            SCRIPT_SCREEN(owner)->tweens[slot].speed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[slot].sprite;
            u32 low = value & 0xF;

            obj->animSpeed = low;
        }
        else
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[slot].sprite;
            u32 high = value << 4;

            obj->animSpeed = high;
        }
        break;
    }
    case 2:
    {
        struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[slot].sprite;
        struct Sprite *src = SCRIPT_SCREEN(owner)->tweens[*args].sprite;

        frames = src->depth;
        if (frames != 0)
            obj->depth = frames - 1;
        break;
    }
    case 3:
    {
        struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[slot].sprite;
        struct Sprite *src = SCRIPT_SCREEN(owner)->tweens[*args].sprite;

        frames = src->depth;
        if (frames > 0xF000)
            obj->depth = frames + 1;
        break;
    }
    case 4:
        SCRIPT_SCREEN(owner)->tweens[slot].height = *args;
        break;
    case 5:
    {
        struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[slot].sprite;
        u32 value = *args & 3;

        obj->priority.bits.prio1 = value;
        obj->priority.bits.prio0 = value;
        break;
    }
    }
    return 1;
}

/* Script command on one slot of the owner's object list. args[0] is the slot index, args[1] the field:
   0 sets the slot's move speed, 1 its sprite's animation speed. In args[2], bit 6 picks the 4-bit form
   (low nibble, moved up 4 bits); without it the value is a whole byte (speed in 8.8 form). */
u32 cmd_menu_slot_set_value(struct MenuScript *owner, void *unused, u32 *args)
{
    u8 index = *args++;
    u32 kind = *args++;

    switch (kind)
    {
    case 0:
    {
        u32 value = *args;

        if (value & 0x40)
            SCRIPT_SCREEN(owner)->tweens[index].speed = (value & 0xF) << 4;
        else
            SCRIPT_SCREEN(owner)->tweens[index].speed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[index].sprite;
            u32 low = value & 0xF;

            obj->animSpeed = low;
        }
        else
        {
            struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[index].sprite;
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
u32 cmd_menu_slot_play_sprite_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *args)
{
    struct Sprite *sprite;

    menu_slot_save_sprite(owner, args[0]);
    tween_set_sprite(SCRIPT_SCREEN(owner), args[0], args[1]);
    tween_set_anim(SCRIPT_SCREEN(owner), args[0], args[2], 0);
    menu_slot_restore_sprite(owner, args[0]);
    sprite = SCRIPT_SCREEN(owner)->tweens[args[0]].sprite;
    sprite->flags.bits.hold = 0;
    sprite_set_flip(sprite, args[3]);
    return thread_wait_for_anim(owner->ctx, thread, sprite, args[4], 0);
}

/* Script command: moves the current slot's object (cur9A0 - 1) to (data[2], data[3]) pixels, in units
 * of 16 pixels when data[0] is nonzero, relative to where it is when data[1] bit 0 is set
 * (tween_move_to). data[1] bits 1-2 are the move mode: in mode 1, data[4] is the speed in whole
 * pixels per frame, or with bit 0x40 set its low 4 bits in sixteenths of a pixel, and a nonzero speed
 * becomes the slot's moveSpeed; in the other modes data[4] goes to tween_move_to as it is. Sets the
 * script record's flag 2 and returns 0. */
u32 cmd_menu_own_move(struct MenuScript *owner, struct ScriptThread *thread, s32 *data)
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
            SCRIPT_SCREEN(owner)->tweens[index].speed = data[4];
    }
    tween_move_to(SCRIPT_SCREEN(owner), index, mode, relative, data[2], data[3], (s16)data[4]);
    thread->flags = thread->flags | SCRIPT_WAIT_MOVE;
    return 0;
}

/* Script command: sets the current slot's position from data[1] (x) and data[2] (y). Flag bit 1
 * means the values are in tiles (centred, +8, unless bit 0 is clear); bit 0 makes the move relative
 * to the slot's previous fixed-point position. The integer part goes to the slot's object. */
u32 cmd_menu_own_set_position(struct MenuScript *owner, void *unused, u32 *data)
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
        baseX = SCRIPT_SCREEN(owner)->tweens[index].x;
        baseY = SCRIPT_SCREEN(owner)->tweens[index].y;
    }
    else
    {
        baseY = 0;
        baseX = 0;
    }
    SCRIPT_SCREEN(owner)->tweens[index].x = (data[1] << 8) + baseX;
    SCRIPT_SCREEN(owner)->tweens[index].y = (data[2] << 8) + baseY;
    SCRIPT_SCREEN(owner)->tweens[index].sprite->x = data[1] + baseX / 0x100;
    SCRIPT_SCREEN(owner)->tweens[index].sprite->y = data[2] + baseY / 0x100;
    return 0;
}

/*
 * Script command: places a text box next to the slot args[1] (the box's x and y follow the slot's
 * position) and draws it with the text in args[0]. The box's size comes from args[2] (height from
 * gTextBoxHeights, width from args[2] >> 8 or from the language table when that is 0). attr (args[3])
 * picks the frame style and the side and vertical placement; the box is moved to stay on screen.
 * Returns 1 to go on with the next command.
 */
u32 cmd_menu_speech_box(struct MenuScript *owner, struct TextLayer *unused1, void *unused2, u32 *args)
{
    s32 x;
    s32 y;
    s32 height;
    s16 tailX;
    u8 rows;
    u32 flags;

    x = SCRIPT_SCREEN(owner)->tweens[args[1]].x / 0x100;
    y = SCRIPT_SCREEN(owner)->tweens[args[1]].y / 0x100;
    height = SCRIPT_SCREEN(owner)->tweens[args[1]].height;
    tailX = x;
    rows = gTextBoxHeights[(u8)args[2]];
    flags = SPEECH_BOX_FLAGS(args[3]);
    SPEECH_BOX_FIT_ROWS(rows, flags);
    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        SPEECH_BOX_PICK_SIDE(y, rows, height, flags);
    }
    else if (flags & SPEECH_BOX_TAIL_SLANTED)
    {
        SPEECH_BOX_SLANT_TAIL(tailX, flags);
    }
    SPEECH_BOX_SHOW(owner->text, args, x, y, tailX, rows, height, flags, 0xD8);
    return 1;
}

/* Script command: claims an aux slot for the current object's entry in data. When data[2] is set, the aux
   entry follows the object's position (its whole-pixel x and y, the y less its height). A data[5] of
   0xFF takes the claim kind from gEmoteDurations. */
u32 cmd_menu_own_show_emote(struct MenuScript *owner, void *unused, u32 *data)
{
    u8 slot;
    u8 index = owner->state->curThread - 1;
    u32 offY = 0;
    u32 offX = 0;

    if (data[2] != 0)
    {
        s32 t = SCRIPT_SCREEN(owner)->tweens[index].x;

        offX = t / 0x100;
        offY = (SCRIPT_SCREEN(owner)->tweens[index].y) / 0x100 - SCRIPT_SCREEN(owner)->tweens[index].height;
    }
    if (data[5] == 0xFF)
        data[5] = gEmoteDurations[data[1]];
    slot = emote_show(owner->slotTable, *data, data[1], data[2], data[3], data[4], data[5]);
    if (slot != 0x3F)
    {
        struct Emote *entry = &owner->slotTable->entries[slot];

        entry->offsetX = offX;
        entry->offsetY = offY;
        emote_place(owner->slotTable, slot);
    }
    return 1;
}

// Script command: waits until the list's object is busy (pause_fade_busy nonzero). Then it copies cmd[5]
// into
// cmd[0] and returns 0 (done). Until then it returns 1 so the script keeps waiting.
u32 cmd_menu_wait_fade(struct MenuScript *owner, struct ScriptThread *thread)
{
    if (pause_fade_busy(SCRIPT_SCREEN(owner)) != 0)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Script command: bit 0 of args[0] picks the variant that starts the owner's list: set runs
   pause_fade_out, clear runs pause_fade_in. Always returns 1. */
u32 cmd_menu_fade(struct MenuScript *owner, void *unused, u32 *args)
{
    if (*args & 1)
        pause_fade_out(SCRIPT_SCREEN(owner));
    else
        pause_fade_in(SCRIPT_SCREEN(owner));
    return 1;
}

/* Command handler. If the owner's list check (pause_menu_return_0, a placeholder that returns 0)
 * isn't 1, copies cmd[5] into cmd[0] and returns 0. Otherwise sets the owner state's mode9A1
 * to 2 and returns 1. */
u32 cmd_menu_wait_and_resume(struct MenuScript *owner, struct ScriptThread *thread)
{
    if (pause_menu_return_0(SCRIPT_SCREEN(owner)) != 1)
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
u32 cmd_menu_own_move_in_direction(struct MenuScript *owner, struct ScriptThread *thread, u32 *data)
{
    u32 x;
    u32 y;
    u32 h;
    u8 index = owner->state->curThread - 1;

    script_direction_offset(owner->ctx, data, &x, &y, &h);
    data += 3;
    tween_move_to(SCRIPT_SCREEN(owner), index, data[0] & 3, 1, x, y, *(s16 *)&data[1]);
    thread->flags = thread->flags | SCRIPT_WAIT_MOVE;
    return 0;
}

/* Script command: args[0] picks the list mode. 0 releases the list's slots, 1 updates its sprite objects.
 * Returns 1 to go on with the next command. */
u32 cmd_menu_show_cursor(struct MenuScript *owner, void *unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        pause_cursor_hide(SCRIPT_SCREEN(owner));
        break;
    case 1:
        pause_cursor_show(SCRIPT_SCREEN(owner));
        break;
    }
    return 1;
}

/* Script command: sets the owner's mode9A1 to 1, then restores the saved word0 of the owner's
 * script object (at +0x1C) from rec. Returns cmd_return's result. */
u32 cmd_menu_return(struct MenuScript *owner, struct ScriptThread *thread, u32 *args)
{
    owner->state->mode = 1;
    return (u8)cmd_return(owner->ctx, thread);
}

/*
 * Script command: goes on (returns 1) only when the unpack queue is empty (gUnpackQueueCount, the
 * number of jobs waiting) and the owner has no handles pending (OwnerState.busy9A2 bit 0). Otherwise
 * the script jumps back to the position saved in rec[5] and the command returns 0 to wait.
 */
u32 cmd_menu_wait_unpacking(struct MenuScript *owner, struct ScriptThread *thread)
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
u32 cmd_menu_load_sprite(struct MenuScript *owner, void *unused, u32 *args)
{
    struct MenuScriptState *state;
    u32 handle;

    handle = (u32)sprite_new(0, args[0], 1, -1, -1, -1, -1);
    sprite_set_anim((void *)handle, 0, -1, NULL, 0);
    state = owner->state;
    state->handles[state->handleCount++] = handle;
    owner->state->handlesBusy = 1;
    return 0;
}

/* Script command: for the slot cmd[0] in the owner's object list, keeps its current animation (the sprite's
 * unk24) and sets the tween argument to cmd[1], sets the mirror bit from cmd[2], and sets the sprite's hold
 * flag. Returns 1. */
u32 cmd_menu_slot_show_frame(struct MenuScript *owner, void *unused, u32 *cmd)
{
    tween_set_anim(SCRIPT_SCREEN(owner), cmd[0], SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite->animCount,
                   cmd[1]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite, cmd[2]);
    SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite->flags.bits.hold = 1;
    return 1;
}

/* Script command: starts a tween on slot cmd[0] of the owner's object list (with cmd[1] and cmd[2]), sets that slot's
 * mirror bit from cmd[3], and sets its sprite's hold flag. Returns 1. */
u32 cmd_menu_slot_show_anim(struct MenuScript *owner, void *unused, u32 *cmd)
{
    tween_set_anim(SCRIPT_SCREEN(owner), cmd[0], cmd[1], cmd[2]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite, cmd[3]);
    SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite->flags.bits.hold = 1;
    return 1;
}

/* Script command: sets the object in slot cmd[0] to tween animation cmd[1], sets its mirror bit from
 * cmd[2], clears its hold flag, then sets its flags state from cmd[3] and returns
 * that result (the script waits on the object when it is nonzero). */
u32 cmd_menu_slot_play_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd)
{
    struct Sprite *spr;

    tween_set_anim(SCRIPT_SCREEN(owner), cmd[0], cmd[1], 0);
    spr = SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite;
    sprite_set_flip(spr, cmd[2]);
    spr->flags.bits.hold = 0;
    return thread_wait_for_anim(owner->ctx, thread, spr, cmd[3], 0);
}

/* Script command: loads slot cmd[0] into the owner's working object, makes sure it has a tween sprite,
   sets its tween animation (cmd[2], cmd[3]), stores the object back, then sets the sprite's b6 flag
   (cmd[4]) and bit 0x10 of byte 0x12. Returns 1. */
u32 cmd_menu_slot_show_sprite_anim(struct MenuScript *owner, void *unused, u32 *cmd)
{
    menu_slot_save_sprite(owner, cmd[0]);
    tween_set_sprite(SCRIPT_SCREEN(owner), cmd[0], cmd[1]);
    tween_set_anim(SCRIPT_SCREEN(owner), cmd[0], cmd[2], cmd[3]);
    menu_slot_restore_sprite(owner, cmd[0]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite, cmd[4]);
    SCRIPT_SCREEN(owner)->tweens[cmd[0]].sprite->flags.bits.hold = 1;
    return 1;
}

/* Script command: sets the current slot's object to tween animation cmd[0] with argument cmd[1],
 * sets its mirror bit from cmd[2] and sets its hold flag. Returns 1. */
u32 cmd_menu_own_show_anim(struct MenuScript *owner, void *unused, u32 *cmd)
{
    u8 slot = owner->state->curThread - 1;

    tween_set_anim(SCRIPT_SCREEN(owner), slot, cmd[0], cmd[1]);
    sprite_set_flip(SCRIPT_SCREEN(owner)->tweens[slot].sprite, cmd[2]);
    SCRIPT_SCREEN(owner)->tweens[slot].sprite->flags.bits.hold = 1;
    return 1;
}

/* Script command: sets the current slot's object to the animation cmd[0], clears its 0x10 flag bit, sets the
 * mirror bit from cmd[1] and then sets its flags state from cmd[2]. */
u32 cmd_menu_own_play_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd)
{
    u8 slot = owner->state->curThread - 1;
    struct Sprite *spr;

    tween_set_anim(SCRIPT_SCREEN(owner), slot, cmd[0], 0);
    spr = SCRIPT_SCREEN(owner)->tweens[slot].sprite;
    spr->flags.bits.hold = 0;
    sprite_set_flip(spr, cmd[1]);
    return thread_wait_for_anim(owner->ctx, thread, spr, cmd[2], 0);
}

/* Places the current slot's object at the position and animation given by cmd[0..3]: loads it, sets up
 * its tween sprite and animation, stores it back, and sets its sprite's hold flag. Returns 1. */
u32 cmd_menu_own_show_sprite_anim(struct MenuScript *owner, void *unused, u32 *cmd)
{
    u8 index = owner->state->curThread - 1;

    menu_slot_save_sprite(owner, index);
    tween_set_sprite(SCRIPT_SCREEN(owner), index, cmd[0]);
    tween_set_anim(SCRIPT_SCREEN(owner), index, cmd[1], cmd[2]);
    menu_slot_restore_sprite(owner, index);
    sprite_set_flip(SCRIPT_SCREEN(owner)->tweens[index].sprite, cmd[3]);
    SCRIPT_SCREEN(owner)->tweens[index].sprite->flags.bits.hold = 1;
    return 1;
}

/* Script command: loads the current object into its slot, sets its tween sprite and animation,
 * clears its 0x10 flag, sets the mirror bit from cmd[2] and then sets its flags state from cmd[3]. */
u32 cmd_menu_own_play_sprite_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd)
{
    u8 slot = owner->state->curThread - 1;
    struct Sprite *spr;

    menu_slot_save_sprite(owner, slot);
    tween_set_sprite(SCRIPT_SCREEN(owner), slot, cmd[0]);
    tween_set_anim(SCRIPT_SCREEN(owner), slot, cmd[1], 0);
    menu_slot_restore_sprite(owner, slot);
    spr = SCRIPT_SCREEN(owner)->tweens[slot].sprite;
    spr->flags.bits.hold = 0;
    sprite_set_flip(spr, cmd[2]);
    return thread_wait_for_anim(owner->ctx, thread, spr, cmd[3], 0);
}

/* Script command: resets the global effect slot at gFieldScript + 0x1F8 with the object word cmd[1] (flags
 * 1, mask 0xFF). */
u32 cmd_menu_start_side_script(struct MenuScript *owner, void *unused, u32 *cmd)
{
    thread_start_script(owner->ctx, &gFieldScript->threads[FIELD_THREAD_SIDE], cmd[1], 0, SCRIPT_RUNNING,
                        0xFF);
    return 1;
}

/* Script command: for slot cmd[0] it clears the u16 at +0x148 of that slot's 0xA8-byte record and copies the
 * next record's second word into its first word. It also sets the slot sprite's animation end mode
 * to 1 (hold the last frame). Returns 1. */
u32 cmd_menu_stop_slot_script(struct MenuScript *owner, void *unused, u32 *cmd)
{
    u32 idx = cmd[0];
    struct ScriptThread *thread = &(&owner->state->threads[idx])[1];
    struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[idx].sprite;

    thread->flags = 0;
    thread->pc = thread->end;
    obj->flags.bits.mode = ANIM_HOLD_LAST;
    return 1;
}

extern u8 gMenuScriptClass[]; /* handler table of the Owner task (Owner.type) */
extern u8 gHeapTagMenuScriptState[];

/* Script command "set slot flag": cmd[0] is the slot's index in the owner's object list, cmd[1] the
 * value for the slot's flag0 bit. */
u32 cmd_menu_slot_set_shown(struct MenuScript *owner, void *unused, u32 *cmd)
{
    SCRIPT_SCREEN(owner)->tweens[cmd[0]].shown = cmd[1];
    return 1;
}

/* Script command: looks for an active record (bit 0 of +0xA0) whose key byte (+0xA4) is `key`. args[0] == 0
 * searches only record args[1]; otherwise all 12 records of the owner's state are searched. On a hit, cmd[0]
 * gets cmd[5] and the function returns 0; otherwise it returns 1. */
u32 cmd_menu_wait_slot_script(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 key)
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
    while (remaining > 0)
    {
        if ((slot->flags & SCRIPT_RUNNING) != 0 && slot->caller == key)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        remaining--;
        slot++;
    }
    return 1;
}

/* Script command: cmd[0] == 0 sets bit 4 of record cmd[1]'s u16 flags at +0x148, 1 clears it; other values
 * do nothing. Returns 1. */
u32 cmd_menu_pause_slot_script(struct MenuScript *owner, void *unused, u32 *cmd)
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
u32 menu_script_run_thread(struct MenuScript *owner, struct ScriptThread *thread)
{
    u32 words[13];
    u32 advanced;

    if (SCRIPT_THREAD_IDLE(thread))
        return 0;
    while ((advanced = menu_script_next_command(owner, thread)) == 0)
    {
        script_fetch_command(thread, words, gGameVars, owner->state->vars, &owner->state->localFlags,
                             (u32 *)advanced);
        if (menu_script_run_command(owner, thread, words) == 0)
            break;
    }
    return 1;
}

/* Releases the handles pushed for this owner (cmd_menu_load_sprite), then clears the handle count
 * and the busy bit in OwnerState.busy9A2. */
void menu_script_free_sprites(struct MenuScript *owner)
{
    s16 remaining = owner->state->handleCount;
    u32 *handle = owner->state->handles;

    while (remaining > 0)
    {
        if (*handle != 0)
        {
            sprite_delete((struct Sprite *)(*handle));
            *handle = 0;
        }
        remaining--;
        handle++;
    }
    owner->state->handleCount = 0;
    owner->state->handlesBusy = 0;
}

/* Zeroes the owner's 13 command records (0xA8 bytes each, from owner->state) with the RAM fill routine. */
void menu_script_clear_threads(struct MenuScript *owner)
{
    s16 remaining = 13;
    struct ScriptThread *thread = owner->state->threads;

    do
    {
        MEM_FILL(0, thread, sizeof *thread);
        thread++;
        remaining--;
    } while (remaining > 0);
}

/* Ticks the wait of the thread for the object in owner's slot[index]: sets its sprite's animation end mode to 1
 * (hold the last frame); once the animation is done, counts the thread's waitTimer down and sets the mode back to 0
 * (loop). At zero the sprite gets its hold flag and the thread's SCRIPT_WAIT_ANIM flips. */
void menu_script_count_anim(struct MenuScript *owner, struct ScriptThread *thread, u8 index)
{
    struct Sprite *obj = SCRIPT_SCREEN(owner)->tweens[index].sprite;

    obj->flags.bits.mode = ANIM_HOLD_LAST;
    if (obj->flags.bits.animDone)
    {
        if (--thread->waitTimer == 0)
        {
            obj->flags.bits.hold = 1;
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }
        obj->flags.bits.mode = ANIM_LOOP;
    }
}

/* Flips bit 1 of the word at +0xA0 of the script thread once the tween of object slot `slot` has finished. */
void menu_script_step_move(struct MenuScript *owner, struct ScriptThread *thread, u8 slot)
{
    if (tween_step(SCRIPT_SCREEN(owner), slot) == 1)
        thread->flags ^= SCRIPT_WAIT_MOVE;
}

/* Returns the owner state's mode byte (mode9A1): menu_script_start sets it to 2, and the state scripts set
 * it to 1 or 2. */
u8 menu_script_mode(struct MenuScript *owner)
{
    return owner->state->mode;
}

/* Stops the owner: resets it, releases its handles, and clears bit 0 of the word at +0x100 in the save
 * block (gGameVars). */
void menu_script_stop(struct MenuScript *owner)
{
    u32 *word;

    menu_script_reset(owner);
    menu_script_free_sprites(owner);
    word = &gGameVars->flags[0x700 / 32];
    *word &= -2;
}

/* When the owner keeps its own 12 slot objects (ownSlots), clears the animSpeed of each
 * one's sprite; then clears the owner's command records. */
void menu_script_freeze(struct MenuScript *owner)
{
    if (owner->state->ownSlots)
    {
        s16 remaining = 12;
        struct TweenEntry *slot = SCRIPT_SCREEN(owner)->tweens;

        do
        {
            if (slot->sprite != NULL)
                slot->sprite->animSpeed = 0;
            slot++;
            remaining--;
        } while (remaining > 0);
    }
    menu_script_clear_threads(owner);
}

void menu_script_clear(struct MenuScript *owner)
{
    // Clears the owner's 13 command records, then resets its state.
    menu_script_clear_threads(owner);
    menu_script_reset(owner);
}

/* Starts the owner's first thread at pc and sets the state's mode to 2. */
void menu_script_start(struct MenuScript *owner, u32 pc)
{
    thread_start_script(owner->ctx, &owner->state->threads[0], pc, 0, SCRIPT_RUNNING, 0xFF);
    owner->state->mode = 2;
}

/* Clears the owner's entry rectangles: slot 4 of its entry block is cleared, then the map rects
   selected by mask 0x10 are copied. */
void menu_script_close_text(struct MenuScript *owner)
{
    text_box_close(owner->text, 4);
    text_layer_copy_maps(owner->text, 0x10);
}

/* Destructor of the Owner task (the counterpart of menu_script_init): stops it, releases its aux pair,
   its object parts and its state block, points the var block's text tables back at their default
   set (0) and takes the task out of the task list. */
void menu_script_destroy(struct MenuScript *owner, u32 arg)
{
    owner->task.vtable = gMenuScriptClass;
    menu_script_stop(owner);
    if (owner->slotTable != NULL)
    {
        emotes_destroy(owner->slotTable, 3);
        owner->slotTable = NULL;
    }
    if (owner->text != NULL)
    {
        text_layer_destroy(owner->text, 3);
        owner->text = NULL;
    }
    heap_free(owner->state);
    set_script_commands(gGameVars, SCRIPT_COMMANDS_FIELD);
    task_remove(&owner->task, arg);
}

/* Constructor of the Owner task (the counterpart of menu_script_destroy): inserts it in the task list,
   allocates and clears its 0x9A8-byte state block and points the var block's text tables at
   set 2. */
struct MenuScript *menu_script_init(struct MenuScript *owner, u32 prio, const u8 *tag)
{
    struct MenuScriptState *state;

    task_insert(&owner->task, prio, tag);
    owner->task.vtable = gMenuScriptClass;
    owner->text = NULL;
    owner->slotTable = NULL;
    state = heap_alloc_block(1, sizeof *state, gHeapTagMenuScriptState);
    owner->state = state;
    MEM_FILL(0, state, sizeof *state);
    set_script_commands(gGameVars, SCRIPT_COMMANDS_MENU);
    return owner;
}
