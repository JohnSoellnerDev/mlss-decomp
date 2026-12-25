/* The scripts of the menu screens: their task, their threads, and the commands that move the sprites of the
 * screen. */

#include "global.h"
#include "field/room_state.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "menu/pause_menu_view.h"
#include "script/menu_script.h"
#include "script/script_commands.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "script/text_cmds.h"
#include "struct/emote.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/text_obj.h"
#include "struct/unpack_job.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"
#include "text/speech_box.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_printer.h"
#include "text/text_system.h"

extern u8 gMenuScriptClass[];
extern u8 gHeapTagMenuScriptState[];
extern const u8 gHeapTagMenuText[];
extern const u8 gHeapTagMenuEmotes[];

/* ==========================================================================
 * The script and its threads
 * ========================================================================== */

/* Sets the sprite's mirror bit. */
static inline void sprite_set_flip(struct Sprite *spr, u32 flag)
{
    spr->oam.flipX = flag;
}

/* Sprite.depth: the usual one, and behind all others of the menu */
#define DEPTH_MIDDLE 0x8000
#define DEPTH_BACK   0xF000

/* the menu screen a script runs in */
#define SCRIPT_SCREEN(script) ((struct PauseMenu *)(script)->task.parent)

/* one of the 12 sprites of the screen (struct TweenEntry), and which of them the running thread moves */
#define SCRIPT_TWEEN(script, index) (SCRIPT_SCREEN(script)->tweens[index])
#define OWN_TWEEN(script)           ((script)->state->curThread - 1)

/* One frame of a menu script: the main thread, those of the sprites (their number is in variable
 * MENU_VAR_SLOT), the texts and the emotes over the sprites. */
void menu_script_update(struct MenuScript *script)
{
    struct MenuScriptState *state = script->state;
    u8 *cur = &state->curThread;
    struct ScriptThread *thread;
    struct ScriptThread *end;
    struct Emote *emote;
    s16 i;

    state->spriteAdded = 0;
    menu_script_update_waits(script);
    *cur = 0;
    thread = state->threads;
    if ((thread->flags & (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER)) == 0)
        menu_script_run_thread(script, thread);

    ++*cur;
    thread++;
    for (end = thread + 12; thread != end; thread++, ++*cur)
    {
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM)) == 0)
        {
            script->state->vars[SCRIPT_VAR(MENU_VAR_SLOT)] = *cur - 1;
            menu_script_run_thread(script, thread);
        }
    }

    if (script->text->state->openBoxes != 0)
        script->text->state->openBoxes = text_layer_update(script->text);

    if (script->state->usesTweens)
    {
        for (i = 0, emote = script->emotes->entries; i < 4; i++, emote++)
        {
            if (emote_countdown(script->emotes, i))
            {
                if (emote->follow != 0)
                {
                    struct TweenEntry *tween = &SCRIPT_TWEEN(script, emote->object);

                    emote->offsetX = TO_PIXELS(tween->x);
                    emote->offsetY = TO_PIXELS(tween->y) - tween->height;
                }

                emote_place(script->emotes, i);
            }
        }
    }
}

/* Shows a text in a box that points at (x, y) and keeps clear of the leader. Nothing calls it, and it takes
 * the screen for a room. */
void menu_script_speech_box_at(struct MenuScript *script, s32 x, s32 y, u32 text)
{
    s16 tailX = x;
    u32 flags = 9; /* frame style 1, tail style 1 */
    u32 number = (SCRIPT_ROOM(script))->leader;
    struct FieldObj *leader = *((SCRIPT_ROOM(script))->entries + number);
    s32 leadX;
    s32 leadY;
    s32 cols;
    s32 tailOfs;

    room_entry_screen_pos(SCRIPT_ROOM(script), number, &leadX, &leadY);
    SPEECH_BOX_AVOID_LEADER(x, y, 3, 8, leadX, leadY, leader->spriteHeight, tailX, flags);
    SPEECH_BOX_PLACE_Y(y, 3, 8, flags, (u16)(flags & SPEECH_BOX_SIDE));
    cols = TEXT_WIDTH(lang_text_size(script->text, (u8 **)text)) & 0xFF;

    SPEECH_BOX_PLACE_X(x, tailX, cols, flags, 200);
    if (x < 0)
        x = 0;
    else if (x + cols * 8 + 32 > SCREEN_WIDTH)
        x = 208 - cols * 8;

    tailOfs = tailX - x;
    flags = (u16)(flags - SPEECH_BOX_BELOW);
    TEXT_BOX_OPEN_WORD_FLAGS(script->text, 4, (s16)x, (s16)y, cols, 3, (u16)tailOfs, flags, 0, (u8 **)text);
}

/* Sets up the texts (their graphics at vramAddr) and emotes of the script. Unless keepTweens is set the
 * screen's sprites belong to the script and are cleared. Returns the heap of the texts. */
struct TileHeap *menu_script_init_text(struct MenuScript *script, u8 layer, u8 pal, u32 vramAddr,
                                       u32 textSize, void *gfx, u16 bgArg, u32 timerTile, u8 timerPalette,
                                       u8 keepTweens)
{
    struct MenuScriptState *state = script->state;
    struct TextLayer *text;

    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    text =
        text_layer_init(heap_new(sizeof(struct TextLayer), 0, gHeapTagMenuText, 0), vramAddr, textSize, 10);
    script->text = text;
    text_layer_set_bg(text, layer, pal, gfx, 2, bgArg, &state->vars[SCRIPT_VAR(VAR_TEXT_NUMBER)], NULL, NULL);
    script->text->state->flags.keepMap = 0;
    script->emotes = NEW(emotes_init(heap_new(sizeof(struct Emotes), 0, gHeapTagMenuEmotes, 0)));
    script->state->usesTweens = keepTweens == 0;

    if (keepTweens == 0)
    {
        struct TweenEntry *slot;
        s16 count;

        for (count = 12, slot = SCRIPT_SCREEN(script)->tweens; count > 0; count--, slot++)
        {
            slot->sprite = NULL;
            slot->speed = FIXED(1);
            slot->shown = 1;
        }
    }

    return text_layer_heap(script->text);
}

/* Counts down what the threads wait for: time, and for the sprites' threads also moves and animations. */
void menu_script_update_waits(struct MenuScript *script)
{
    s16 i;
    struct ScriptThread *thread;

    for (i = 1, thread = script->state->threads; i > 0; i--, thread++)
    {
        if (thread->flags & SCRIPT_WAIT_TIMER)
            thread_count_wait(script->ctx, thread);
    }

    for (i = 0; i < 12; i++, thread++)
    {
        if ((thread->flags & (SCRIPT_SUSPENDED | SCRIPT_PAUSED)) == 0)
        {
            if (thread->flags & SCRIPT_WAIT_MOVE)
                menu_script_step_move(script, thread, i);
            if (thread->flags & SCRIPT_WAIT_ANIM)
                menu_script_count_anim(script, thread, i);
            if (thread->flags & SCRIPT_WAIT_TIMER)
                thread_count_wait(script->ctx, thread);
        }
    }
}

/* Deletes the script's sprites and clears its variables. */
void menu_script_reset(struct MenuScript *script)
{
    if (script->state->usesTweens)
    {
        s16 count = 12;
        struct TweenEntry *tween = SCRIPT_SCREEN(script)->tweens;

        for (; count > 0; tween++, count--)
        {
            if (tween->sprite != NULL)
            {
                sprite_delete(tween->sprite);
                tween->sprite = NULL;
                tween->speed = FIXED(1);
                tween->shown = 1;
            }
        }
    }

    MEM_FILL(0, &script->state->localFlags, sizeof script->state->localFlags);
    MEM_FILL(0, script->state->vars, sizeof script->state->vars);
    script->state->mode = MENU_SCRIPT_OVER;
}

/* Keeps depth, animation speed and priorities of a sprite while another one takes its place; defaults when
 * there is none. */
void menu_slot_save_sprite(struct MenuScript *script, u8 index)
{
    struct TweenEntry *entry = &SCRIPT_TWEEN(script, index);
    struct Sprite *sprite = entry->sprite;

    if (sprite != NULL)
    {
        entry->savedDepth = sprite->depth;
        entry->savedAnimSpeed = sprite->animSpeed;
        entry->savedPrio0 = sprite->priority.prio0;
        entry->savedPrio1 = sprite->priority.prio1;
        entry->savedPrio2 = sprite->priority.prio2;
        entry->savedPrio3 = sprite->priority.prio3;
    }
    else
    {
        entry->savedDepth = DEPTH_MIDDLE;
        entry->savedAnimSpeed = ANIM_SPEED(1);
        entry->savedPrio3 = 1;
        entry->savedPrio2 = 1;
        entry->savedPrio1 = 1;
        entry->savedPrio0 = 1;
    }
}

void menu_slot_restore_sprite(struct MenuScript *script, u8 idx)
{
    struct TweenEntry *entry = &SCRIPT_TWEEN(script, idx);
    struct Sprite *node = entry->sprite;

    node->depth = entry->savedDepth;
    node->animSpeed = entry->savedAnimSpeed;
    node->priority.prio0 = entry->savedPrio0;
    node->priority.prio1 = entry->savedPrio1;
    node->priority.prio2 = entry->savedPrio2;
    node->priority.prio3 = entry->savedPrio3;
}

/* Returns 0 when the thread has a command to run. At the end of its script its caller goes on and the queued
 * script starts; without one the thread stops. */
bool menu_script_next_command(struct MenuScript *script, struct ScriptThread *thread)
{
    struct MenuScriptState *state;

    if (thread->pc != thread->end)
        return false;

    if (thread->flags & SCRIPT_RESUME_CALLER)
    {
        struct ScriptThread *caller = &script->state->threads[thread->caller];

        caller->flags &= ~SCRIPT_PAUSED;
        thread->flags &= ~SCRIPT_RESUME_CALLER;
    }

    if ((thread->flags & ~SCRIPT_RUNNING) == 0)
    {
        if (thread->nextPc != 0)
        {
            thread->pc = thread->nextPc;
            thread->end = thread->nextEnd;
            thread->flags = thread->nextFlags;
            thread->caller = thread->nextCaller;

            thread->nextEnd = 0;
            thread->nextPc = 0;
            thread->nextFlags = 0;
            thread->nextCaller = 0;
            return false;
        }

        thread->flags = 0;
    }

    state = script->state;
    if (state->curThread == 0 && state->mode != MENU_SCRIPT_RETURNED)
        state->mode = MENU_SCRIPT_OVER;
    return true;
}

/* Runs the command the thread has read. Returns 0 when the thread waits. */
s8 menu_script_run_command(struct MenuScript *script, struct ScriptThread *thread, u32 *args)
{
    switch (thread->command)
    {
    case CMD_END:
        return cmd_end(script->ctx, thread);
    case CMD_RETURN:
        return cmd_return(script->ctx, thread);
    case CMD_BRANCH_OR_CALL:
        return cmd_branch_or_call(script->ctx, thread, args);
    case CMD_WAIT:
        return cmd_wait(script->ctx, thread, args);
    case CMD_START_SCRIPT:
        return cmd_menu_start_slot_script(script, thread, args, script->state->curThread);
    case CMD_PAUSE_SCRIPT:
        return cmd_menu_pause_slot_script(script, thread, args);
    case CMD_WAIT_SCRIPT:
        return cmd_menu_wait_slot_script(script, thread, args, script->state->curThread);
    case CMD_STOP_SCRIPT:
        return cmd_menu_stop_slot_script(script, thread, args);
    case CMD_START_THREAD:
        return cmd_menu_start_side_script(script, thread, args);

    case CMD_MOVE_IN_DIRECTION:
        return cmd_menu_own_move_in_direction(script, thread, args);
    case CMD_PLAY_ANIM:
        return cmd_menu_own_play_anim(script, thread, args);
    case CMD_SHOW_ANIM:
        return cmd_menu_own_show_anim(script, thread, args);
    case CMD_OTHER_PLAY_ANIM:
        return cmd_menu_slot_play_anim(script, thread, args);
    case CMD_OTHER_SHOW_ANIM:
        return cmd_menu_slot_show_anim(script, thread, args);
    case CMD_OTHER_SHOW_FRAME:
        return cmd_menu_slot_show_frame(script, thread, args);

    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(script->ctx, script->text, thread, (struct TextBoxCmd *)args);
    case CMD_SPEECH_BOX:
        return cmd_menu_speech_box(script, script->text, thread, args);
    case CMD_TEXT_BOX:
        return cmd_text_box(script->ctx, script->text, thread, args);
    case CMD_WAIT_TEXT:
        return cmd_wait_text(script->ctx, script->text, thread, args);
    case CMD_CLOSE_TEXT:
        return cmd_close_text(script->ctx, script->text, thread, args);
    case CMD_TEXT_PAUSE:
        return cmd_text_pause(script->ctx, script->text, thread, args);
    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(script->ctx, script->text, args);

    case CMD_MUSIC:
        return cmd_music(script->ctx, thread, args);
    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(script->ctx, thread, args);
    case CMD_SOUND:
        return cmd_sound(script->ctx, thread, args);
    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(script->ctx, thread, args);
    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(script->ctx, script->text, thread, args);
    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(script->ctx, thread, args);
    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(script->ctx, thread, (s16 *)args, script->state->vars);
    case CMD_HIDE_EMOTE:
        return cmd_hide_emote(script->ctx, script->emotes, thread, args);
    case CMD_SHOW_EMOTE:
        return cmd_menu_own_show_emote(script, thread, args);
    case CMD_WAIT_EMOTE:
        return cmd_wait_emote(script->ctx, script->emotes, thread, args);

    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(script->ctx, thread, args);
    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(script->ctx, thread, args);
    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(script->ctx, thread, args);
    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(script->ctx, thread, args);
    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(script->ctx, thread, args, script->state->vars);
    case CMD_FADE:
        return cmd_menu_fade(script, thread, args);
    case CMD_WAIT_FADE:
        return cmd_menu_wait_fade(script, thread);

    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(script->ctx, thread, args);
    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(script->ctx, thread, args);
    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(script->ctx, thread, args, script->state->vars);
    case CMD_CHANGE_GOODS:
        return cmd_change_goods(script->ctx, thread, args, script->state->vars);
    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(script->ctx, thread, args, script->state->vars);

    case CMD_SET_VAR:
        return cmd_set_var(script->ctx, thread, (struct SetVarCmd *)args, script->state->vars,
                           &script->state->localFlags, NULL);
    case CMD_PRESS_KEYS:
        return cmd_press_keys(script->ctx, thread, args);
    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(script->ctx, thread, (struct SetVarKeysCmd *)args, script->state->vars);
    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(script->ctx, thread, (struct VarCmd *)args, script->state->vars);
    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(script->ctx, thread, (struct BranchIfKeysCmd *)args);
    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(script->ctx, thread, (struct BranchIfKeysCmd *)args);
    case CMD_TURN_DPAD:
        return cmd_turn_dpad(script->ctx, thread, (u8 *)args);
    case CMD_SET_KEY_SOUNDS:
        return cmd_set_key_sounds(script->ctx, thread, (u16 *)args);

    case CMD_BRANCH_IF:
        return cmd_branch_if(script->ctx, thread, (struct BranchIfCmd *)args);
    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(script->ctx, thread, (struct VarCmd *)args, script->state->vars);
    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(script->ctx, thread, args);
    case CMD_LOOP_START:
        return cmd_loop_start(script->ctx, thread, args);
    case CMD_SWITCH:
        return cmd_switch(script->ctx, thread, args);
    case CMD_LOOP_LEAVE:
        return cmd_loop_leave(script->ctx, thread);
    case CMD_LOOP_NEXT:
        return cmd_loop_next(script->ctx, thread, (struct LoopNextCmd *)args);
    case CMD_CASE:
        return cmd_case(script->ctx, thread, (struct CaseCmd *)args);

    case CMD_SYSTEM:
        return cmd_system(script->ctx, thread, args);
    case CMD_RUMBLE:
        return cmd_rumble(script->ctx, thread, args);
    case CMD_SET_VAR_LANGUAGE:
        return cmd_set_var_language(script->ctx, thread, (struct VarCmd *)args, script->state->vars);

    case MENU_CMD_OWN_SET_SHOWN:
        return cmd_menu_own_set_shown(script, thread, args);
    case MENU_CMD_OWN_SET_VALUE:
        return cmd_menu_own_set_value(script, thread, args);
    case MENU_CMD_SLOT_SET_SHOWN:
        return cmd_menu_slot_set_shown(script, thread, args);
    case MENU_CMD_SLOT_SET_VALUE:
        return cmd_menu_slot_set_value(script, thread, args);
    case MENU_CMD_OWN_MOVE:
        return cmd_menu_own_move(script, thread, (struct TweenMoveCmd *)args);
    case MENU_CMD_OWN_SET_POSITION:
        return cmd_menu_own_set_position(script, thread, (struct TweenPlaceCmd *)args);

    case MENU_CMD_OWN_PLAY_SPRITE_ANIM:
        return cmd_menu_own_play_sprite_anim(script, thread, args);
    case MENU_CMD_OWN_SHOW_SPRITE_ANIM:
        return cmd_menu_own_show_sprite_anim(script, thread, args);
    case MENU_CMD_SLOT_PLAY_SPRITE_ANIM:
        return cmd_menu_slot_play_sprite_anim(script, thread, args);
    case MENU_CMD_SLOT_SHOW_SPRITE_ANIM:
        return cmd_menu_slot_show_sprite_anim(script, thread, args);
    case MENU_CMD_BLOCK_KEYS:
        return cmd_menu_block_keys(script->ctx, thread, args);
    case MENU_CMD_LOAD_SPRITE:
        return cmd_menu_load_sprite(script, thread, args);
    case MENU_CMD_WAIT_UNPACKING:
        return cmd_menu_wait_unpacking(script, thread);
    case MENU_CMD_RETURN:
        return cmd_menu_return(script, thread, args);
    case MENU_CMD_SHOW_CURSOR:
        return cmd_menu_show_cursor(script, thread, args);
    default:
        return 1;
    }
}

/* ==========================================================================
 * The commands
 * ========================================================================== */

/* Starts a script in the thread of sprite args[1] (args[0]: enum ScriptStart, args[2]: its address, or the
 * end of what is here). */
u32 cmd_menu_start_slot_script(struct MenuScript *script, struct ScriptThread *thread, u32 *args, u8 caller)
{
    struct ScriptThread *slot = &(script->state->threads + args[1])[1];
    u32 flags = SCRIPT_RUNNING;

    if (args[0] & START_AND_WAIT)
    {
        thread->flags = thread->flags | SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }

    switch (args[0])
    {
    case START_HERE:
    case START_HERE | START_AND_WAIT:
        thread_start_script(script->ctx, slot, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;

    case START_AT_ADDRESS:
    case START_AT_ADDRESS | START_AND_WAIT:
        thread_start_script(script->ctx, slot, args[2], 0, flags, caller);
        break;

    case START_QUEUED:
    case START_QUEUED | START_AND_WAIT:
        if (SCRIPT_THREAD_IDLE(slot))
            thread_start_script(script->ctx, slot, thread->pc, args[2], flags, caller);
        else
            thread_queue_script(script->ctx, slot, thread->pc, args[2], flags, caller);

        thread->pc = args[2];
        break;

    case START_QUEUED | START_AT_ADDRESS:
    case START_QUEUED | START_AT_ADDRESS | START_AND_WAIT:
        if (SCRIPT_THREAD_IDLE(slot))
            thread_start_script(script->ctx, slot, args[2], 0, flags, caller);
        else
            thread_queue_script(script->ctx, slot, args[2], 0, flags, caller);
        break;

    default:
        break;
    }

    return !(thread->flags & SCRIPT_PAUSED);
}

enum MenuSpriteShow
{
    MENU_SPRITE_HIDDEN,
    MENU_SPRITE_SHOWN,
    MENU_SPRITE_FRONT, /* in front of all others */
    MENU_SPRITE_BACK,
    MENU_SPRITE_MIDDLE
};

/* Shows or hides the sprite, or puts it in front of others (args[0]: enum MenuSpriteShow). */
u32 cmd_menu_own_set_shown(struct MenuScript *script, void *unused, u32 *args)
{
    switch (args[0])
    {
    case MENU_SPRITE_HIDDEN:
    case MENU_SPRITE_SHOWN:
        SCRIPT_TWEEN(script, OWN_TWEEN(script)).shown = args[0] & 1;
        break;
    case MENU_SPRITE_FRONT:
        SCRIPT_TWEEN(script, OWN_TWEEN(script)).sprite->depth = 0;
        break;
    case MENU_SPRITE_BACK:
        SCRIPT_TWEEN(script, OWN_TWEEN(script)).sprite->depth = DEPTH_BACK;
        break;
    case MENU_SPRITE_MIDDLE:
        SCRIPT_TWEEN(script, OWN_TWEEN(script)).sprite->depth = DEPTH_MIDDLE;
        break;
    }

    return 1;
}

/* A speed argument (ARG_FRACTION) as the speed of a sprite of the screen */
static inline void tween_set_speed(struct MenuScript *script, u8 index, u32 speed)
{
    if (speed & ARG_FRACTION)
        SCRIPT_TWEEN(script, index).speed = (speed & ARG_FRACTION_MASK) << 4;
    else
        SCRIPT_TWEEN(script, index).speed = PIXELS(speed);
}

/* The same as the speed of its animation */
static inline void tween_set_anim_speed(struct MenuScript *script, u8 index, u32 speed)
{
    if (speed & ARG_FRACTION)
        SCRIPT_TWEEN(script, index).sprite->animSpeed = speed & ARG_FRACTION_MASK;
    else
        SCRIPT_TWEEN(script, index).sprite->animSpeed = speed << 4;
}

enum MenuSpriteValue
{
    MENU_SPRITE_SPEED, /* of its moves */
    MENU_SPRITE_ANIM_SPEED,
    MENU_SPRITE_BEFORE, /* in front of sprite args[1] */
    MENU_SPRITE_BEHIND, /* sprite args[1] */
    MENU_SPRITE_HEIGHT,
    MENU_SPRITE_PRIORITY
};

/* Sets a value (args[0]: enum MenuSpriteValue) of the sprite. */
u32 cmd_menu_own_set_value(struct MenuScript *script, void *unused, u32 *args)
{
    u8 index = OWN_TWEEN(script);
    u16 depth;

    switch (*args++)
    {
    case MENU_SPRITE_SPEED:
        tween_set_speed(script, index, *args);
        break;

    case MENU_SPRITE_ANIM_SPEED:
        tween_set_anim_speed(script, index, *args);
        break;

    case MENU_SPRITE_BEFORE:
    {
        struct Sprite *sprite = SCRIPT_TWEEN(script, index).sprite;

        depth = SCRIPT_TWEEN(script, *args).sprite->depth;
        if (depth != 0)
            sprite->depth = depth - 1;
        break;
    }

    case MENU_SPRITE_BEHIND:
    {
        struct Sprite *sprite = SCRIPT_TWEEN(script, index).sprite;

        depth = SCRIPT_TWEEN(script, *args).sprite->depth;
        if (depth > DEPTH_BACK) /* BUG: probably meant was < */
            sprite->depth = depth + 1;
        break;
    }

    case MENU_SPRITE_HEIGHT:
        SCRIPT_TWEEN(script, index).height = *args;
        break;

    case MENU_SPRITE_PRIORITY:
    {
        struct Sprite *sprite = SCRIPT_TWEEN(script, index).sprite;

        sprite->priority.prio0 = sprite->priority.prio1 = *args & 3;
        break;
    }
    }

    return 1;
}

/* args[1]: 0 speed of the moves of sprite args[0], 1 speed of its animation. */
u32 cmd_menu_slot_set_value(struct MenuScript *script, void *unused, u32 *args)
{
    u8 index = *args++;

    switch (*args++)
    {
    case 0:
        tween_set_speed(script, index, *args);
        break;
    case 1:
        tween_set_anim_speed(script, index, *args);
        break;
    }

    return 1;
}

/* Gives sprite args[0] graphics args[1] and animation args[2], mirrored with args[3]; it plays args[4] times
 * while the script waits (0: the script goes on). */
u32 cmd_menu_slot_play_sprite_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args)
{
    struct Sprite *sprite;

    menu_slot_save_sprite(script, args[0]);
    tween_set_sprite(SCRIPT_SCREEN(script), args[0], args[1]);
    tween_set_anim(SCRIPT_SCREEN(script), args[0], args[2], 0);
    menu_slot_restore_sprite(script, args[0]);
    sprite = SCRIPT_TWEEN(script, args[0]).sprite;
    sprite->flags.hold = 0;
    sprite_set_flip(sprite, args[3]);

    return thread_wait_for_anim(script->ctx, thread, sprite, args[4], 0);
}

struct TweenMoveCmd
{
    s32 inCells;
    s32 flags; /* bit 0: relative, above it: enum MenuTweenMode */
    s32 x;
    s32 y;
    s32 speed; /* a speed argument (TWEEN_AT_SPEED) or the number of frames */
};

/* Moves the sprite; the thread waits until it is there. */
u32 cmd_menu_own_move(struct MenuScript *script, struct ScriptThread *thread, struct TweenMoveCmd *args)
{
    s32 mode = (args->flags >> 1) & 3;
    s32 relative = args->flags & 1;
    u8 index = OWN_TWEEN(script);

    if (args->inCells)
    {
        args->x = args->x << 4;
        args->y = args->y << 4;
    }

    if (mode == TWEEN_AT_SPEED)
    {
        if (args->speed & ARG_FRACTION)
            args->speed = (args->speed & ARG_FRACTION_MASK) << 4;
        else
            args->speed = PIXELS(args->speed);

        if (args->speed != 0)
            SCRIPT_TWEEN(script, index).speed = args->speed;
    }

    tween_move_to(SCRIPT_SCREEN(script), index, mode, relative, args->x, args->y, (s16)args->speed);
    thread->flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

struct TweenPlaceCmd
{
    s32 flags; /* bit 0: relative, 1: x and y are in cells */
    s32 x;
    s32 y;
};

/* Puts the sprite at a place; in cells: in the middle of one. */
u32 cmd_menu_own_set_position(struct MenuScript *script, void *unused, struct TweenPlaceCmd *args)
{
    u8 index = OWN_TWEEN(script);
    s32 flags = args->flags;
    s32 baseX;
    s32 baseY;

    if (flags & 2)
    {
        args->x <<= 4;
        args->y <<= 4;

        if ((flags & 1) == 0)
        {
            args->x += 8;
            args->y += 8;
        }
    }

    if (args->flags & 1)
    {
        baseX = SCRIPT_TWEEN(script, index).x;
        baseY = SCRIPT_TWEEN(script, index).y;
    }
    else
    {
        baseX = baseY = 0;
    }

    SCRIPT_TWEEN(script, index).x = PIXELS(args->x) + baseX;
    SCRIPT_TWEEN(script, index).y = PIXELS(args->y) + baseY;
    SCRIPT_TWEEN(script, index).sprite->x = args->x + TO_PIXELS(baseX);
    SCRIPT_TWEEN(script, index).sprite->y = args->y + TO_PIXELS(baseY);

    return 0;
}

/* Text args[0] in a box that points at sprite args[1]. args[2]: height and width (0: as wide as the text),
 * args[3]: its frame, tail and side. */
u32 cmd_menu_speech_box(struct MenuScript *script, struct TextLayer *unused1, void *unused2, u32 *args)
{
    s32 x;
    s32 y;
    s32 height;
    s16 tailX;
    u8 rows;
    u32 flags;

    x = TO_PIXELS(SCRIPT_TWEEN(script, args[1]).x);
    y = TO_PIXELS(SCRIPT_TWEEN(script, args[1]).y);
    height = SCRIPT_TWEEN(script, args[1]).height;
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

    SPEECH_BOX_SHOW(script->text, args, x, y, tailX, rows, height, flags, 216);
    return 1;
}

/* Shows emote args[1] for args[5] frames (EMOTE_USUAL_TIME: as long as usual), at (args[3], args[4]) or, with
 * args[2] set, that far from sprite args[0]. */
u32 cmd_menu_own_show_emote(struct MenuScript *script, void *unused, u32 *args)
{
    u8 slot;
    u8 index = OWN_TWEEN(script);
    s32 y = 0;
    s32 x = 0;

    if (args[2] != 0)
    {
        x = TO_PIXELS(SCRIPT_TWEEN(script, index).x);
        y = TO_PIXELS(SCRIPT_TWEEN(script, index).y) - SCRIPT_TWEEN(script, index).height;
    }

    if (args[5] == EMOTE_USUAL_TIME)
        args[5] = gEmoteDurations[args[1]];
    slot = emote_show(script->emotes, args[0], args[1], args[2], args[3], args[4], args[5]);

    /* always: without a free slot it is NO_EMOTE */
    if (slot != 0x3F)
    {
        struct Emote *emote = &script->emotes->entries[slot];

        emote->offsetX = x;
        emote->offsetY = y;
        emote_place(script->emotes, slot);
    }

    return 1;
}

/* Waits until the screen has faded. */
u32 cmd_menu_wait_fade(struct MenuScript *script, struct ScriptThread *thread)
{
    if (pause_fade_busy(SCRIPT_SCREEN(script)))
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Fades the screen out (args[0] bit 0) or in. */
u32 cmd_menu_fade(struct MenuScript *script, void *unused, u32 *args)
{
    if (*args & 1)
        pause_fade_out(SCRIPT_SCREEN(script));
    else
        pause_fade_in(SCRIPT_SCREEN(script));

    return 1;
}

/* Would wait for the screen and then let the script run again, but pause_menu_return_0 never returns 1. */
u32 cmd_menu_wait_and_resume(struct MenuScript *script, struct ScriptThread *thread)
{
    if (pause_menu_return_0(SCRIPT_SCREEN(script)) != 1)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    script->state->mode = MENU_SCRIPT_RUNNING;
    return 1;
}

/* Moves the sprite in a direction (script_direction_offset); args[3] is the mode, args[4] the speed or
 * time. */
u32 cmd_menu_own_move_in_direction(struct MenuScript *script, struct ScriptThread *thread, u32 *args)
{
    u32 x;
    u32 y;
    u32 z;
    u8 index = OWN_TWEEN(script);

    script_direction_offset(script->ctx, args, &x, &y, &z);
    args += 3;
    tween_move_to(SCRIPT_SCREEN(script), index, args[0] & 3, 1, x, y, (s16)args[1]);
    thread->flags |= SCRIPT_WAIT_MOVE;

    return 0;
}

u32 cmd_menu_show_cursor(struct MenuScript *script, void *unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        pause_cursor_hide(SCRIPT_SCREEN(script));
        break;
    case 1:
        pause_cursor_show(SCRIPT_SCREEN(script));
        break;
    }

    return 1;
}

/* Gives the screen back to the menu and returns from the script. */
u32 cmd_menu_return(struct MenuScript *script, struct ScriptThread *thread, u32 *args)
{
    script->state->mode = MENU_SCRIPT_RETURNED;
    return (u8)cmd_return(script->ctx, thread);
}

/* Waits until all graphics are unpacked. */
u32 cmd_menu_wait_unpacking(struct MenuScript *script, struct ScriptThread *thread)
{
    if (script->state->spriteAdded | gUnpackQueueCount)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Makes sprite args[0] so that its graphics are unpacked before they are needed. */
u32 cmd_menu_load_sprite(struct MenuScript *script, void *unused, u32 *args)
{
    struct MenuScriptState *state;
    struct Sprite *sprite = sprite_new(0, args[0], 1, -1, -1, -1, -1);

    sprite_set_anim(sprite, 0, -1, NULL, 0);
    state = script->state;
    state->sprites[state->spriteCount++] = sprite;
    script->state->spriteAdded = 1;

    return 0;
}

/* Sprite args[0] stands still in frame args[1] of its animation. */
u32 cmd_menu_slot_show_frame(struct MenuScript *script, void *unused, u32 *args)
{
    tween_set_anim(SCRIPT_SCREEN(script), args[0], SCRIPT_TWEEN(script, args[0]).sprite->animCount, args[1]);
    sprite_set_flip(SCRIPT_TWEEN(script, args[0]).sprite, args[2]);
    SCRIPT_TWEEN(script, args[0]).sprite->flags.hold = 1;

    return 1;
}

/* Sprite args[0] stands still in frame args[2] of animation args[1]. */
u32 cmd_menu_slot_show_anim(struct MenuScript *script, void *unused, u32 *args)
{
    tween_set_anim(SCRIPT_SCREEN(script), args[0], args[1], args[2]);
    sprite_set_flip(SCRIPT_TWEEN(script, args[0]).sprite, args[3]);
    SCRIPT_TWEEN(script, args[0]).sprite->flags.hold = 1;

    return 1;
}

/* Sprite args[0] plays animation args[1], args[3] times while the script waits. */
u32 cmd_menu_slot_play_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args)
{
    struct Sprite *spr;

    tween_set_anim(SCRIPT_SCREEN(script), args[0], args[1], 0);
    spr = SCRIPT_TWEEN(script, args[0]).sprite;
    sprite_set_flip(spr, args[2]);
    spr->flags.hold = 0;

    return thread_wait_for_anim(script->ctx, thread, spr, args[3], 0);
}

/* Gives sprite args[0] graphics args[1]; it stands still in frame args[3] of animation args[2]. */
u32 cmd_menu_slot_show_sprite_anim(struct MenuScript *script, void *unused, u32 *args)
{
    menu_slot_save_sprite(script, args[0]);
    tween_set_sprite(SCRIPT_SCREEN(script), args[0], args[1]);
    tween_set_anim(SCRIPT_SCREEN(script), args[0], args[2], args[3]);
    menu_slot_restore_sprite(script, args[0]);
    sprite_set_flip(SCRIPT_TWEEN(script, args[0]).sprite, args[4]);
    SCRIPT_TWEEN(script, args[0]).sprite->flags.hold = 1;

    return 1;
}

/* The four commands above for the sprite whose thread runs. */
u32 cmd_menu_own_show_anim(struct MenuScript *script, void *unused, u32 *args)
{
    u8 slot = OWN_TWEEN(script);

    tween_set_anim(SCRIPT_SCREEN(script), slot, args[0], args[1]);
    sprite_set_flip(SCRIPT_TWEEN(script, slot).sprite, args[2]);
    SCRIPT_TWEEN(script, slot).sprite->flags.hold = 1;

    return 1;
}

u32 cmd_menu_own_play_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args)
{
    u8 slot = OWN_TWEEN(script);
    struct Sprite *spr;

    tween_set_anim(SCRIPT_SCREEN(script), slot, args[0], 0);
    spr = SCRIPT_TWEEN(script, slot).sprite;
    spr->flags.hold = 0;
    sprite_set_flip(spr, args[1]);

    return thread_wait_for_anim(script->ctx, thread, spr, args[2], 0);
}

u32 cmd_menu_own_show_sprite_anim(struct MenuScript *script, void *unused, u32 *args)
{
    u8 index = OWN_TWEEN(script);

    menu_slot_save_sprite(script, index);
    tween_set_sprite(SCRIPT_SCREEN(script), index, args[0]);
    tween_set_anim(SCRIPT_SCREEN(script), index, args[1], args[2]);
    menu_slot_restore_sprite(script, index);
    sprite_set_flip(SCRIPT_TWEEN(script, index).sprite, args[3]);
    SCRIPT_TWEEN(script, index).sprite->flags.hold = 1;

    return 1;
}

u32 cmd_menu_own_play_sprite_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args)
{
    u8 slot = OWN_TWEEN(script);
    struct Sprite *spr;

    menu_slot_save_sprite(script, slot);
    tween_set_sprite(SCRIPT_SCREEN(script), slot, args[0]);
    tween_set_anim(SCRIPT_SCREEN(script), slot, args[1], 0);
    menu_slot_restore_sprite(script, slot);
    spr = SCRIPT_TWEEN(script, slot).sprite;
    spr->flags.hold = 0;
    sprite_set_flip(spr, args[2]);

    return thread_wait_for_anim(script->ctx, thread, spr, args[3], 0);
}

/* Starts a script in the side thread of the field's scripts. */
u32 cmd_menu_start_side_script(struct MenuScript *script, void *unused, u32 *args)
{
    thread_start_script(script->ctx, &gFieldScript->threads[FIELD_THREAD_SIDE], args[1], 0, SCRIPT_RUNNING,
                        NO_CALLER);
    return 1;
}

/* Stops the script of sprite args[0]; its animation ends with the last frame. */
u32 cmd_menu_stop_slot_script(struct MenuScript *script, void *unused, u32 *args)
{
    u32 slot = args[0];
    struct ScriptThread *thread = &(&script->state->threads[slot])[1];
    struct Sprite *sprite = SCRIPT_TWEEN(script, slot).sprite;

    thread->flags = 0;
    thread->pc = thread->end;
    sprite->flags.mode = ANIM_HOLD_LAST;

    return 1;
}

u32 cmd_menu_slot_set_shown(struct MenuScript *script, void *unused, u32 *args)
{
    SCRIPT_TWEEN(script, args[0]).shown = args[1];
    return 1;
}

/* Waits until the script this thread started for sprite args[1] is over; args[0] != 0: for all sprites. */
u32 cmd_menu_wait_slot_script(struct MenuScript *script, struct ScriptThread *thread, u32 *args, u8 caller)
{
    struct ScriptThread *slot = &script->state->threads[1];
    u32 count = 12;
    s16 i;

    if (args[0] == 0)
    {
        slot += args[1];
        count = 1;
    }

    for (i = count; i > 0; i--, slot++)
    {
        if ((slot->flags & SCRIPT_RUNNING) && slot->caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

/* Pauses the script of sprite args[1] (args[0] = 0) or lets it go on (1). */
u32 cmd_menu_pause_slot_script(struct MenuScript *script, void *unused, u32 *args)
{
    struct ScriptThread *slot = &script->state->threads[args[1]];

    switch (args[0])
    {
    case 0:
        slot[1].flags |= SCRIPT_PAUSED;
        break;
    case 1:
        slot[1].flags &= ~SCRIPT_PAUSED;
        break;
    }

    return 1;
}

/* ==========================================================================
 * Short functions of the script and its threads
 * ========================================================================== */

/* Runs commands of a thread until one waits. Returns false when it has no script. */
bool menu_script_run_thread(struct MenuScript *script, struct ScriptThread *thread)
{
    u32 args[13];

    if (SCRIPT_THREAD_IDLE(thread))
        return false;

    while (!menu_script_next_command(script, thread))
    {
        script_fetch_command(thread, args, gGameVars, script->state->vars, &script->state->localFlags, NULL);
        if (menu_script_run_command(script, thread, args) == 0)
            break;
    }

    return true;
}

/* Deletes the sprites of cmd_menu_load_sprite. */
void menu_script_free_sprites(struct MenuScript *script)
{
    s16 count = script->state->spriteCount;
    struct Sprite **sprite = script->state->sprites;

    for (; count > 0; count--, sprite++)
    {
        if (*sprite != NULL)
        {
            sprite_delete(*sprite);
            *sprite = NULL;
        }
    }

    script->state->spriteCount = 0;
    script->state->spriteAdded = 0;
}

void menu_script_clear_threads(struct MenuScript *script)
{
    s16 count = 13;
    struct ScriptThread *thread = script->state->threads;

    for (; count > 0; thread++, count--)
        MEM_FILL(0, thread, sizeof *thread);
}

/* SCRIPT_WAIT_ANIM: once the animation has played waitTimer times the sprite stands still. */
void menu_script_count_anim(struct MenuScript *script, struct ScriptThread *thread, u8 index)
{
    struct Sprite *obj = SCRIPT_TWEEN(script, index).sprite;

    obj->flags.mode = ANIM_HOLD_LAST;

    if (obj->flags.animDone)
    {
        if (--thread->waitTimer == 0)
        {
            obj->flags.hold = 1;
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }

        obj->flags.mode = ANIM_LOOP;
    }
}

void menu_script_step_move(struct MenuScript *script, struct ScriptThread *thread, u8 slot)
{
    if (tween_step(SCRIPT_SCREEN(script), slot) == 1)
        thread->flags ^= SCRIPT_WAIT_MOVE;
}

/* enum MenuScriptMode */
u8 menu_script_mode(struct MenuScript *script)
{
    return script->state->mode;
}

/* Resets the script and clears its flag. */
void menu_script_stop(struct MenuScript *script)
{
    menu_script_reset(script);
    menu_script_free_sprites(script);
    gGameVars->flags[FLAG_MENU_SCRIPT / 32] &= ~(1 << FLAG_MENU_SCRIPT % 32);
}

/* Stops all threads and leaves the sprites as they are. */
void menu_script_freeze(struct MenuScript *script)
{
    if (script->state->usesTweens)
    {
        s16 count = 12;
        struct TweenEntry *tween = SCRIPT_SCREEN(script)->tweens;

        for (; count > 0; tween++, count--)
        {
            if (tween->sprite != NULL)
                tween->sprite->animSpeed = 0;
        }
    }

    menu_script_clear_threads(script);
}

void menu_script_clear(struct MenuScript *script)
{
    menu_script_clear_threads(script);
    menu_script_reset(script);
}

/* Starts the main thread at pc. */
void menu_script_start(struct MenuScript *script, u32 pc)
{
    thread_start_script(script->ctx, &script->state->threads[0], pc, 0, SCRIPT_RUNNING, NO_CALLER);
    script->state->mode = MENU_SCRIPT_RUNNING;
}

/* Closes the text box menu_script_speech_box_at and the menu's commands use. */
void menu_script_close_text(struct MenuScript *script)
{
    text_box_close(script->text, 4);
    text_layer_copy_maps(script->text, 16);
}

void menu_script_destroy(struct MenuScript *script, u32 arg)
{
    script->task.vtable = gMenuScriptClass;
    menu_script_stop(script);
    if (script->emotes != NULL)
    {
        emotes_destroy(script->emotes, 3);
        script->emotes = NULL;
    }

    if (script->text != NULL)
    {
        text_layer_destroy(script->text, 3);
        script->text = NULL;
    }

    heap_free(script->state);
    set_script_commands(gGameVars, SCRIPT_COMMANDS_FIELD);
    task_remove(&script->task, arg);
}

/* Makes the script's task; from now on scripts are read with the menu's command table. */
struct MenuScript *menu_script_init(struct MenuScript *script, u32 prio, const u8 *tag)
{
    struct MenuScriptState *state;

    task_insert(&script->task, prio, tag);
    script->task.vtable = gMenuScriptClass;
    script->text = NULL;
    script->emotes = NULL;
    state = heap_alloc_block(1, sizeof *state, gHeapTagMenuScriptState);
    script->state = state;
    MEM_FILL(0, state, sizeof *state);
    set_script_commands(gGameVars, SCRIPT_COMMANDS_MENU);

    return script;
}
