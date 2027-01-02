/* The scripts of the menu screens: their task, their threads, and the commands that move the sprites of the
 * screen. */

#include "global.h"
#include "field/room_state.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "menu/pause_menu_view.h"
#include "script/script_commands.h"
#include "script/script_vars.h"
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

/* The task that owns the scripts of a menu, like ROOM for those of the field */
#define MENU ((PauseMenu *)parent)

/* Sprite.depth: the usual one, and behind all others of the menu */
#define DEPTH_MIDDLE 0x8000

#define DEPTH_BACK 0xF000

enum MenuSpriteShow
{
    MENU_SPRITE_HIDDEN,
    MENU_SPRITE_SHOWN,
    MENU_SPRITE_FRONT, /* in front of all others */
    MENU_SPRITE_BACK,
    MENU_SPRITE_MIDDLE
};

enum MenuSpriteValue
{
    MENU_SPRITE_SPEED, /* of its moves */
    MENU_SPRITE_ANIM_SPEED,
    MENU_SPRITE_BEFORE, /* in front of sprite args[1] */
    MENU_SPRITE_BEHIND, /* sprite args[1] */
    MENU_SPRITE_HEIGHT,
    MENU_SPRITE_PRIORITY
};

/* One frame of a menu script: the main thread, those of the sprites (their number is in variable
 * MENU_VAR_SLOT), the texts and the emotes over the sprites. */
void MenuScript::run()
{
    MenuScriptState *state = this->state;
    u8 *cur = &state->curThread;

    state->spriteAdded = 0;
    update_waits();
    *cur = 0;
    ScriptThread *thread = state->threads;
    if ((thread->flags & (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER)) == 0)
        run_thread(thread);

    ++*cur;

    thread++;
    for (ScriptThread *end = thread + 12; thread != end; thread++, ++*cur)
    {
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM)) == 0)
        {
            this->state->vars[MENU_VAR_SLOT - 16] = *cur - 1;
            run_thread(thread);
        }
    }

    if (text->state->openBoxes != 0)
        text->state->openBoxes = text->update();

    if (this->state->usesTweens)
    {
        s16 i;
        Emote *emote;

        for (i = 0, emote = emotes->entries; i < 4; i++, emote++)
        {
            if (emotes->countdown(i))
            {
                if (emote->follow != 0)
                {
                    TweenEntry *tween = &MENU->tweens[emote->object];

                    emote->offsetX = tween->x / ONE_PIXEL;
                    emote->offsetY = tween->y / ONE_PIXEL - tween->height;
                }

                emotes->place(i);
            }
        }
    }
}

/* ==========================================================================
 * Speech boxes that point at a place
 * ========================================================================== */

/* Shows a text in a box that points at (x, y) and keeps clear of the leader. Nothing calls it, and it takes
 * the screen for a room. */
void MenuScript::speech_box_at(s32 x, s32 y, u32 text)
{
    s16 tailX = x;
    u16 flags = 9; /* frame style 1, tail style 1 */
    u32 number = ((Room *)parent)->leader;
    FieldObj *leader = *(((Room *)parent)->entries + number);
    s32 leadX, leadY;
    s32 cols;
    s32 tailOfs;

    /* where the leader stands on the screen */
    ((Room *)parent)->entry_screen_pos(number, &leadX, &leadY);

    /* Puts the box on the side of the speaker away from the leader at (leadX, leadY). When there is no room,
     * it is on the leader's side, and its tail slanted when it would be over the leader. */
    s32 side;

    /* low on the screen the box goes above the point it points at */
    if (y > 84)
    {
        side = 2;

        /* the box would cover the leader */
        if (y - 8 + leader->spriteHeight > leadY)
        {
            side = 0x82;

            /* with room below, the box goes below the point instead */
            if (160 - y > 48)
                side = 1;
        }
    }
    else
    {
        /* in the upper half the box goes below the point */
        side = 1;

        if (y < leadY)
        {
            side = 0x81;
            if (y - 8 > 48)
                side = 2;
        }
    }

    /* if the leader is very close, the tail slants sideways */
    if (side & 0x80)
    {
        s32 dx = leadX - x;

        if (dx >= 0)
        {
            if (dx < 16)
            {
                flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
                tailX -= 24;
            }
        }
        else if (dx > -16)
        {
            flags |= SPEECH_BOX_TAIL_SLANTED;
            tailX += 24;
        }
    }

    flags |= (side << 8) & SPEECH_BOX_SIDE;

    /* above the point the box moves up out of the way */
    if ((flags & SPEECH_BOX_SIDE) == SPEECH_BOX_ABOVE)
        y -= 61;
    else
        y -= 2;

    /* the box must not leave the top of the screen */
    if (y < 0)
    {
        y = 0;

        if (flags & SPEECH_BOX_BELOW)
        {
            y = 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }
    else if (y + 44 >= SCREEN_HEIGHT)
    {
        y = 120;

        if (flags & SPEECH_BOX_ABOVE)
        {
            y -= 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }

    /* the box is as wide as its text */
    cols = (this->text->lang_text_size(text) >> 16) & 0xFF;

    /* the point is off the left side of the screen: the tail goes to the left */
    if (x < 0)
    {
        tailX = 32;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
    }
    else if (x >= SCREEN_WIDTH)
    {
        tailX = 208;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
    }

    /* the box is placed next to the point, with the tail at its edge */
    x -= cols * 4 + 16;
    if (x + 24 > tailX)
        x = tailX - 24;
    else if (x + cols * 8 + 8 < tailX)
        x = tailX - (cols * 8 + 8);

    /* the tail is at the left edge: the box is kept there */
    if (tailX < 24)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && (flags & SPEECH_BOX_TAIL_LEFT))
            tailX += 48;
        else
            tailX = 24;

        x = 0;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
        if (x < tailX - cols * 2 - 24)
            x = tailX - cols * 2 - 24;
    }
    else if (tailX >= 216)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && !(flags & SPEECH_BOX_TAIL_LEFT))
            tailX -= 48;
        else
            tailX = 200;

        x = 208 - cols * 8;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
        if (x > tailX - 24)
            x = tailX - 24;
    }

    /* the box must stay on the screen */
    if (x < 0)
        x = 0;
    else if (x + cols * 8 + 32 > SCREEN_WIDTH)
        x = 208 - cols * 8;

    /* the tail's place inside the box */
    tailOfs = tailX - x;
    flags -= SPEECH_BOX_BELOW;
    text_box_open(this->text, 4, x, y, cols, 3, tailOfs, flags, 0, text);
}

/* ==========================================================================
 * Setting up and resetting the menu script
 * ========================================================================== */

/* Makes the script's task; from now on scripts are read with the menu's command table. */
MenuScript::MenuScript(u32 prio, const char *tag) : Task(prio, tag)
{
    MenuScriptState *state;

    text = NULL;
    emotes = NULL;
    this->state = heap_alloc_block(HEAP_EWRAM, sizeof *state, "AMEW");
    gMemFill(0, this->state, sizeof *this->state);

    gGameVars->cmdHasExtraArg = gScriptHasExtraArg[SCRIPT_COMMANDS_MENU];
    gGameVars->cmdArgCount = gScriptArgCounts[SCRIPT_COMMANDS_MENU];
    gGameVars->cmdArgWidth = gScriptArgWidths[SCRIPT_COMMANDS_MENU];
    gGameVars->cmdArgSigned = gScriptArgSigned[SCRIPT_COMMANDS_MENU];
    gGameVars->cmdFirstArg = gScriptFirstArgs[SCRIPT_COMMANDS_MENU];
}

MenuScript::~MenuScript()
{
    stop();

    if (emotes != NULL)
    {
        delete emotes;
        emotes = NULL;
    }

    if (text != NULL)
    {
        delete text;
        text = NULL;
    }

    heap_free(state);
    gGameVars->cmdHasExtraArg = gScriptHasExtraArg[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgCount = gScriptArgCounts[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgWidth = gScriptArgWidths[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgSigned = gScriptArgSigned[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdFirstArg = gScriptFirstArgs[SCRIPT_COMMANDS_FIELD];
}

/* Sets up the texts (their graphics at vramAddr) and emotes of the script. Unless keepTweens is set the
 * screen's sprites belong to the script and are cleared. Returns the heap of the texts. */
TileHeap *MenuScript::init_text(u8 layer, u8 pal, u32 vramAddr, u32 textSize, u16 *gfx, u16 bgArg,
                                u32 timerTile, u8 timerPalette, u8 keepTweens)
{
    MenuScriptState *state = this->state;

    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    TextLayer *text = new (HEAP_IWRAM, "AMMW", false) TextLayer(vramAddr, textSize, 10);
    this->text = text;

    text->set_bg(layer, pal, gfx, 2, bgArg, &state->vars[VAR_TEXT_NUMBER - 16], NULL, NULL);
    this->text->state->keepMap = 0;
    emotes = new (HEAP_IWRAM, "AMBW", false) Emotes();
    this->state->usesTweens = keepTweens == 0;

    if (keepTweens == 0)
    {
        TweenEntry *slot;
        s16 count;

        for (count = 12, slot = MENU->tweens; count > 0; count--, slot++)
        {
            slot->sprite = NULL;
            slot->speed = Q8(1.0);
            slot->shown = 1;
        }
    }

    return this->text->get_heap();
}

/* Counts down what the threads wait for: time, and for the sprites' threads also moves and animations. */
void MenuScript::update_waits()
{
    s16 i;
    ScriptThread *thread;

    for (i = 1, thread = state->threads; i > 0; i--, thread++)
    {
        if (thread->flags & SCRIPT_WAIT_TIMER)
            thread_count_wait(thread);
    }

    for (i = 0; i < 12; i++, thread++)
    {
        if ((thread->flags & (SCRIPT_SUSPENDED | SCRIPT_PAUSED)) == 0)
        {
            if (thread->flags & SCRIPT_WAIT_MOVE)
                step_move(thread, i);
            if (thread->flags & SCRIPT_WAIT_ANIM)
                count_anim(thread, i);
            if (thread->flags & SCRIPT_WAIT_TIMER)
                thread_count_wait(thread);
        }
    }
}

/* Deletes the script's sprites and clears its variables. */
void MenuScript::reset()
{
    if (state->usesTweens)
    {
        s16 count = 12;
        TweenEntry *tween = MENU->tweens;

        for (; count > 0; tween++, count--)
        {
            if (tween->sprite != NULL)
            {
                sprite_delete(tween->sprite);
                tween->sprite = NULL;
                tween->speed = Q8(1.0);
                tween->shown = 1;
            }
        }
    }

    gMemFill(0, &state->localFlags, sizeof state->localFlags);
    gMemFill(0, state->vars, sizeof state->vars);
    state->mode = MENU_SCRIPT_OVER;
}

/* Closes the text box MenuScript::speech_box_at and the menu's commands use. */
void MenuScript::close_text()
{
    text->box_close(4);
    text->copy_maps(16);
}

/* Starts the main thread at pc. */
void MenuScript::start(ScriptAddr pc)
{
    thread_start_script(&state->threads[0], pc, 0, SCRIPT_RUNNING, NO_CALLER);
    state->mode = MENU_SCRIPT_RUNNING;
}

void MenuScript::clear()
{
    clear_threads();
    reset();
}

/* Stops all threads and leaves the sprites as they are. */
void MenuScript::freeze()
{
    if (state->usesTweens)
    {
        s16 count = 12;
        TweenEntry *tween = MENU->tweens;

        for (; count > 0; tween++, count--)
        {
            if (tween->sprite != NULL)
                tween->sprite->animSpeed = 0;
        }
    }

    clear_threads();
}

/* Resets the script and clears its flag. */
void MenuScript::stop()
{
    reset();
    free_sprites();
    gGameVars->flags[FLAG_MENU_SCRIPT / 32] &= ~(1 << FLAG_MENU_SCRIPT % 32);
}

/* enum MenuScriptMode */
u8 MenuScript::mode()
{
    return state->mode;
}

void MenuScript::step_move(ScriptThread *thread, u8 slot)
{
    if (MENU->tween_step(slot) == 1)
        thread->flags ^= SCRIPT_WAIT_MOVE;
}

/* SCRIPT_WAIT_ANIM: once the animation has played waitTimer times the sprite stands still. */
void MenuScript::count_anim(ScriptThread *thread, u8 index)
{
    Sprite *obj = MENU->tweens[index].sprite;

    obj->endMode = ANIM_HOLD_LAST;

    if (obj->animDone)
    {
        if (--thread->waitTimer == 0)
        {
            obj->hold = 1;
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }

        obj->endMode = ANIM_LOOP;
    }
}

void MenuScript::clear_threads()
{
    s16 count = 13;
    ScriptThread *thread = state->threads;

    for (; count > 0; thread++, count--)
        gMemFill(0, thread, sizeof *thread);
}

/* Deletes the sprites of MenuScript::cmd_load_sprite. */
void MenuScript::free_sprites()
{
    s16 count = state->spriteCount;
    Sprite **sprite = state->sprites;

    for (; count > 0; count--, sprite++)
    {
        if (*sprite != NULL)
        {
            sprite_delete(*sprite);
            *sprite = NULL;
        }
    }

    state->spriteCount = 0;
    state->spriteAdded = 0;
}

/* ==========================================================================
 * Running the threads of the script
 * ========================================================================== */

/* Runs commands of a thread until one waits. Returns false when it has no script. */
bool MenuScript::run_thread(ScriptThread *thread)
{
    if (!(thread->flags & SCRIPT_RUNNING))
        return false;

    while (!next_command(thread))
    {
        s32 args[13];

        script_fetch_command(thread, args, gGameVars, state->vars, &state->localFlags, NULL);
        if (run_command(thread, args) == 0)
            break;
    }

    return true;
}

/* Keeps depth, animation speed and priorities of a sprite while another one takes its place; defaults when
 * there is none. */
void MenuScript::menu_slot_save_sprite(u8 index)
{
    TweenEntry *entry = &MENU->tweens[index];
    Sprite *sprite = entry->sprite;

    if (sprite != NULL)
    {
        entry->savedDepth = sprite->depth;
        entry->savedAnimSpeed = sprite->animSpeed;
        entry->savedPrio0 = sprite->prio0;
        entry->savedPrio1 = sprite->prio1;
        entry->savedPrio2 = sprite->prio2;
        entry->savedPrio3 = sprite->prio3;
    }
    else
    {
        entry->savedDepth = DEPTH_MIDDLE;
        entry->savedAnimSpeed = 16;
        entry->savedPrio3 = 1;
        entry->savedPrio2 = 1;
        entry->savedPrio1 = 1;
        entry->savedPrio0 = 1;
    }
}

void MenuScript::menu_slot_restore_sprite(u8 idx)
{
    TweenEntry *entry = &MENU->tweens[idx];
    Sprite *node = entry->sprite;

    node->depth = entry->savedDepth;
    node->animSpeed = entry->savedAnimSpeed;
    node->prio0 = entry->savedPrio0;
    node->prio1 = entry->savedPrio1;
    node->prio2 = entry->savedPrio2;
    node->prio3 = entry->savedPrio3;
}

/* Returns 0 when the thread has a command to run. At the end of its script its caller goes on and the queued
 * script starts; without one the thread stops. */
bool MenuScript::next_command(ScriptThread *thread)
{
    if (thread->pc != thread->end)
        return false;

    /* a called thread gives control back to its caller */
    if (thread->flags & SCRIPT_RESUME_CALLER)
    {
        ScriptThread *caller = &this->state->threads[thread->caller];

        caller->flags &= ~SCRIPT_PAUSED;
        thread->flags &= ~SCRIPT_RESUME_CALLER;
    }

    /* only the running flag is left: a queued script can start */
    if ((thread->flags & ~SCRIPT_RUNNING) == 0)
    {
        /* a script is queued: it starts now in this thread */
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

    MenuScriptState *state = this->state;

    /* the last thread is done: the menu script is over, unless it has returned */
    if (state->curThread == 0 && state->mode != MENU_SCRIPT_RETURNED)
        state->mode = MENU_SCRIPT_OVER;

    return true;
}

/* Runs the command the thread has read. Returns 0 when the thread waits. */
s8 MenuScript::run_command(ScriptThread *thread, s32 *args)
{
    switch (thread->command)
    {
    /* the script's own commands: end, return, branch and wait */
    case CMD_END:
        return cmd_end(thread);
    case CMD_RETURN:
        return cmd_return(thread);
    case CMD_BRANCH_OR_CALL:
        return cmd_branch_or_call(thread, args);
    case CMD_WAIT:
        return cmd_wait(thread, args);

    /* the scripts of other sprites: start, pause, wait for and stop them */
    case CMD_START_SCRIPT:
        return cmd_menu_start_slot_script(thread, args, state->curThread);
    case CMD_PAUSE_SCRIPT:
        return cmd_menu_pause_slot_script(thread, args);
    case CMD_WAIT_SCRIPT:
        return cmd_menu_wait_slot_script(thread, args, state->curThread);
    case CMD_STOP_SCRIPT:
        return cmd_menu_stop_slot_script(thread, args);

    /* a script in the side thread, and the moves and animations of this sprite */
    case CMD_START_THREAD:
        return cmd_start_side_script(thread, args);
    case CMD_MOVE_IN_DIRECTION:
        return cmd_menu_own_move_in_direction(thread, args);
    case CMD_PLAY_ANIM:
        return cmd_menu_own_play_anim(thread, args);
    case CMD_SHOW_ANIM:
        return cmd_menu_own_show_anim(thread, args);
    case CMD_OTHER_PLAY_ANIM:
        return cmd_menu_slot_play_anim(thread, args);
    case CMD_OTHER_SHOW_ANIM:
        return cmd_menu_slot_show_anim(thread, args);
    case CMD_OTHER_SHOW_FRAME:
        return cmd_menu_slot_show_frame(thread, args);

    /* text boxes, speech boxes, and the text's own waits and pauses */
    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(text, thread, args);
    case CMD_SPEECH_BOX:
        return cmd_speech_box(text, thread, args);
    case CMD_TEXT_BOX:
        return cmd_text_box(text, thread, args);
    case CMD_WAIT_TEXT:
        return cmd_wait_text(text, thread, args);
    case CMD_CLOSE_TEXT:
        return cmd_close_text(text, thread, args);
    case CMD_TEXT_PAUSE:
        return cmd_text_pause(text, thread, args);
    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(text, args);

    /* music and sound */
    case CMD_MUSIC:
        return cmd_music(thread, args);
    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(thread, args);
    case CMD_SOUND:
        return cmd_sound(thread, args);
    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(thread, args);
    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(text, thread, args);
    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(thread, args);
    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(thread, args, state->vars);

    /* emotes and the on-screen timer */
    case CMD_HIDE_EMOTE:
        return cmd_hide_emote(emotes, thread, args);
    case CMD_SHOW_EMOTE:
        return cmd_own_show_emote(thread, args);
    case CMD_WAIT_EMOTE:
        return cmd_wait_emote(emotes, thread, args);
    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(thread, args);
    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(thread, args);
    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(thread, args);
    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(thread, args);
    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(thread, args, state->vars);

    /* fading, the bros' stats and the party's goods */
    case CMD_FADE:
        return cmd_fade(thread, args);
    case CMD_WAIT_FADE:
        return cmd_menu_wait_fade(thread);
    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(thread, args);
    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(thread, args);
    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(thread, args, state->vars);
    case CMD_CHANGE_GOODS:
        return cmd_change_goods(thread, args, state->vars);
    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(thread, args, state->vars);
    case CMD_SET_VAR:
        return cmd_set_var(thread, args, state->vars, &state->localFlags, NULL);

    /* the keys: pressing them, and branching on them */
    case CMD_PRESS_KEYS:
        return cmd_press_keys(thread, args);
    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(thread, args, state->vars);
    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(thread, args, state->vars);
    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(thread, args);
    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(thread, args);
    case CMD_TURN_DPAD:
        return cmd_turn_dpad(thread, args);
    case CMD_SET_KEY_SOUNDS:
        return cmd_set_key_sounds(thread, args);
    case CMD_BRANCH_IF:
        return cmd_branch_if(thread, args);

    /* random numbers and loops */
    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(thread, args, state->vars);
    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(thread, args);
    case CMD_LOOP_START:
        return cmd_loop_start(thread, args);
    case CMD_SWITCH:
        return cmd_switch(thread, args);

    /* ending loops, the cases of a switch, the system and the rumble */
    case CMD_LOOP_LEAVE:
        return cmd_loop_leave(thread);
    case CMD_LOOP_NEXT:
        return cmd_loop_next(thread, args);
    case CMD_CASE:
        return cmd_case(thread, args);
    case CMD_SYSTEM:
        return cmd_system(thread, args);
    case CMD_RUMBLE:
        return cmd_rumble(thread, args);
    case CMD_SET_VAR_LANGUAGE:
        return cmd_set_var_language(thread, args, state->vars);

    /* the menu's own commands, for the sprite of this thread */
    case MENU_CMD_OWN_SET_SHOWN:
        return cmd_own_set_shown(thread, args);
    case MENU_CMD_OWN_SET_VALUE:
        return cmd_menu_own_set_value(thread, args);

    /* the same commands for another sprite (named in the arguments) */
    case MENU_CMD_SLOT_SET_SHOWN:
        return cmd_slot_set_shown(thread, args);
    case MENU_CMD_SLOT_SET_VALUE:
        return cmd_menu_slot_set_value(thread, args);
    case MENU_CMD_OWN_MOVE:
        return cmd_menu_own_move(thread, args);
    case MENU_CMD_OWN_SET_POSITION:
        return cmd_menu_own_set_position(thread, args);
    case MENU_CMD_OWN_PLAY_SPRITE_ANIM:
        return cmd_menu_own_play_sprite_anim(thread, args);
    case MENU_CMD_OWN_SHOW_SPRITE_ANIM:
        return cmd_menu_own_show_sprite_anim(thread, args);
    case MENU_CMD_SLOT_PLAY_SPRITE_ANIM:
        return cmd_menu_slot_play_sprite_anim(thread, args);
    case MENU_CMD_SLOT_SHOW_SPRITE_ANIM:
        return cmd_menu_slot_show_sprite_anim(thread, args);
    case MENU_CMD_BLOCK_KEYS:
        return cmd_menu_block_keys(thread, args);
    case MENU_CMD_LOAD_SPRITE:
        return cmd_load_sprite(thread, args);

    /* waiting for the graphics, the return to the menu and the cursor */
    case MENU_CMD_WAIT_UNPACKING:
        return cmd_menu_wait_unpacking(thread);
    case MENU_CMD_RETURN:
        return cmd_menu_return(thread, args);
    case MENU_CMD_SHOW_CURSOR:
        return cmd_show_cursor(thread, args);
    default:
        return 1;
    }
}

/* ==========================================================================
 * Starting the scripts of other sprites
 * ========================================================================== */

/* Starts a script in the thread of sprite ARG_SLOT. */
u32 MenuScript::cmd_menu_start_slot_script(ScriptThread *thread, s32 *args, u8 caller)
{
    enum
    {
        ARG_START, /* enum ScriptStart */
        ARG_SLOT,
        ARG_PC_OR_END /* the script's address, or the end of the one that follows here */
    };

    /* the script runs in the thread of the sprite ARG_SLOT */
    ScriptThread *slot = &(state->threads + args[ARG_SLOT])[1];
    u32 flags = SCRIPT_RUNNING;

    /* START_AND_WAIT: the starting thread waits for the new script */
    if (args[ARG_START] & START_AND_WAIT)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }

    /* the script starts here, at an address, or queued behind a running one */
    switch (args[ARG_START])
    {
    case START_HERE:
    case START_HERE | START_AND_WAIT:
        thread_start_script(slot, thread->pc, args[ARG_PC_OR_END], flags, caller);
        thread->pc = args[ARG_PC_OR_END];
        break;

    case START_AT_ADDRESS:
    case START_AT_ADDRESS | START_AND_WAIT:
        thread_start_script(slot, args[ARG_PC_OR_END], 0, flags, caller);
        break;

    case START_QUEUED:
    case START_QUEUED | START_AND_WAIT:
        /* it starts at once if no script runs there, else it is queued behind that one */
        if (!(slot->flags & SCRIPT_RUNNING))
            thread_start_script(slot, thread->pc, args[ARG_PC_OR_END], flags, caller);
        else
            thread_queue_script(slot, thread->pc, args[ARG_PC_OR_END], flags, caller);

        thread->pc = args[ARG_PC_OR_END];
        break;

    case START_QUEUED | START_AT_ADDRESS:
    case START_QUEUED | START_AT_ADDRESS | START_AND_WAIT:
        if (!(slot->flags & SCRIPT_RUNNING))
            thread_start_script(slot, args[ARG_PC_OR_END], 0, flags, caller);
        else
            thread_queue_script(slot, args[ARG_PC_OR_END], 0, flags, caller);

        break;

    default:
        break;
    }

    /* the starting thread goes on, unless it waits for the new script */
    return !(thread->flags & SCRIPT_PAUSED);
}

/* Shows or hides the sprite, or puts it in front of others (enum MenuSpriteShow). */
u32 MenuScript::cmd_own_set_shown(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SHOW
    };

    switch (args[ARG_SHOW])
    {
    case MENU_SPRITE_HIDDEN:
    case MENU_SPRITE_SHOWN:
        MENU->tweens[state->curThread - 1].shown = args[ARG_SHOW] & 1;
        break;

    case MENU_SPRITE_FRONT:
        MENU->tweens[state->curThread - 1].sprite->depth = 0;
        break;

    case MENU_SPRITE_BACK:
        MENU->tweens[state->curThread - 1].sprite->depth = DEPTH_BACK;
        break;

    case MENU_SPRITE_MIDDLE:
        MENU->tweens[state->curThread - 1].sprite->depth = DEPTH_MIDDLE;
        break;
    }

    return 1;
}

/* ==========================================================================
 * Speed, depth and priority of sprites
 * ========================================================================== */

/* Sets a value (args[0]: enum MenuSpriteValue) of the sprite. */
u32 MenuScript::cmd_menu_own_set_value(ScriptThread *thread, s32 *args)
{
    u8 index = state->curThread - 1;
    u16 depth;

    /* the value to set: speed, animation speed, depth, height or priority */
    switch (*args++)
    {
    case MENU_SPRITE_SPEED:
        if (*args & ARG_FRACTION)
            (MENU->tweens[index]).speed = (*args & ARG_FRACTION_MASK) << 4;
        else
            MENU->tweens[index].speed = *args * ONE_PIXEL;

        break;

    case MENU_SPRITE_ANIM_SPEED:
        if (*args & ARG_FRACTION)
            (MENU->tweens[index]).sprite->animSpeed = *args & ARG_FRACTION_MASK;
        else
            MENU->tweens[index].sprite->animSpeed = *args << 4;

        break;

    case MENU_SPRITE_BEFORE:
    {
        Sprite *sprite = MENU->tweens[index].sprite;

        depth = MENU->tweens[*args].sprite->depth;
        if (depth != 0)
            sprite->depth = depth - 1;

        break;
    }

    case MENU_SPRITE_BEHIND:
    {
        Sprite *sprite = MENU->tweens[index].sprite;

        depth = MENU->tweens[*args].sprite->depth;
        if (depth > DEPTH_BACK) /* BUG: probably meant was < */
            sprite->depth = depth + 1;

        break;
    }

    /* the height of the sprite, used to place its speech box */
    case MENU_SPRITE_HEIGHT:
        MENU->tweens[index].height = *args;
        break;

    /* the priority decides what is drawn over what */
    case MENU_SPRITE_PRIORITY:
    {
        Sprite *sprite = MENU->tweens[index].sprite;

        sprite->prio0 = sprite->prio1 = *args;
        break;
    }
    }

    return 1;
}

/* args[1]: 0 speed of the moves of sprite args[0], 1 speed of its animation. */
u32 MenuScript::cmd_menu_slot_set_value(ScriptThread *thread, s32 *args)
{
    u8 index = *args++;

    switch (*args++)
    {
    case 0:
        if (*args & ARG_FRACTION)
            (MENU->tweens[index]).speed = (*args & ARG_FRACTION_MASK) << 4;
        else
            MENU->tweens[index].speed = *args * ONE_PIXEL;

        break;

    case 1:
        if (*args & ARG_FRACTION)
            (MENU->tweens[index]).sprite->animSpeed = *args & ARG_FRACTION_MASK;
        else
            MENU->tweens[index].sprite->animSpeed = *args << 4;

        break;
    }

    return 1;
}

/* Gives sprite ARG_SLOT graphics ARG_SPRITE and animation ARG_ANIM, mirrored with ARG_FLIP; it plays
 * ARG_TIMES times while the script waits (0: the script goes on). */
u32 MenuScript::cmd_menu_slot_play_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_SPRITE,
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    menu_slot_save_sprite(args[ARG_SLOT]);
    MENU->tween_set_sprite(args[ARG_SLOT], args[ARG_SPRITE]);
    MENU->tween_set_anim(args[ARG_SLOT], args[ARG_ANIM], 0);

    menu_slot_restore_sprite(args[ARG_SLOT]);
    Sprite *sprite = MENU->tweens[args[ARG_SLOT]].sprite;
    sprite->hold = 0;

    Sprite *spr = sprite;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    return thread_wait_for_anim(thread, sprite, args[ARG_TIMES], 0);
}

/* Moves the sprite; the thread waits until it is there. */
u32 MenuScript::cmd_menu_own_move(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_IN_CELLS,
        ARG_FLAGS, /* bit 0: relative, above it: enum MenuTweenMode */
        ARG_X,
        ARG_Y,
        ARG_SPEED_OR_TIME /* TWEEN_AT_SPEED: a speed */
    };

    s32 mode = (args[ARG_FLAGS] >> 1) & 3;
    s32 relative = args[ARG_FLAGS] & 1;
    u8 index = state->curThread - 1;

    if (args[ARG_IN_CELLS])
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
    }

    if (mode == TWEEN_AT_SPEED)
    {
        if (args[ARG_SPEED_OR_TIME] & ARG_FRACTION)
            args[ARG_SPEED_OR_TIME] = (args[ARG_SPEED_OR_TIME] & ARG_FRACTION_MASK) << 4;
        else
            args[ARG_SPEED_OR_TIME] *= ONE_PIXEL;

        if (args[ARG_SPEED_OR_TIME] != 0)
            (MENU->tweens[index]).speed = args[ARG_SPEED_OR_TIME];
    }

    MENU->tween_move_to(index, mode, relative, args[ARG_X], args[ARG_Y], args[ARG_SPEED_OR_TIME]);
    thread->flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

/* Puts the sprite at a place; in cells: in the middle of one. */
u32 MenuScript::cmd_menu_own_set_position(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS, /* bit 0: relative, 1: x and y are in cells */
        ARG_X,
        ARG_Y
    };

    u8 index = state->curThread - 1;
    s32 flags = args[ARG_FLAGS];
    s32 baseX, baseY;

    /* in cells: times 16; an absolute place goes to the middle of the cell */
    if (flags & 2)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;

        if ((flags & 1) == 0)
        {
            args[ARG_X] += 8;
            args[ARG_Y] += 8;
        }
    }

    /* relative: the numbers are added to the current place */
    if (args[ARG_FLAGS] & 1)
    {
        baseX = MENU->tweens[index].x;
        baseY = MENU->tweens[index].y;
    }
    else
    {
        baseX = baseY = 0;
    }

    /* the place is kept as a tween, and the sprite is moved there */
    MENU->tweens[index].x = args[ARG_X] * ONE_PIXEL + baseX;
    MENU->tweens[index].y = args[ARG_Y] * ONE_PIXEL + baseY;
    MENU->tweens[index].sprite->x = args[ARG_X] + baseX / ONE_PIXEL;
    MENU->tweens[index].sprite->y = args[ARG_Y] + baseY / ONE_PIXEL;
    return 0;
}

/* ==========================================================================
 * Speech boxes that point at a sprite
 * ========================================================================== */

/* Shows a text in a box that points at sprite ARG_SLOT. */
u32 MenuScript::cmd_speech_box(TextLayer *unused, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BOX,
        ARG_SLOT,
        /* low byte: the height's index in gTextBoxHeights, high byte: the width, 0: that of the text */
        ARG_SIZE,
        ARG_STYLE, /* the frame, the tail and the side */
        ARG_SOUND,
        ARG_TEXTS
    };

    PauseMenu *menu = (PauseMenu *)parent;
    s32 x = menu->tweens[args[ARG_SLOT]].x / ONE_PIXEL;
    s32 y = menu->tweens[args[ARG_SLOT]].y / ONE_PIXEL;
    s32 height = menu->tweens[args[ARG_SLOT]].height;
    s16 tailX = x;
    u8 rows = gTextBoxHeights[args[ARG_SIZE] & 0xFF];

    u16 flags =
        (args[ARG_STYLE] & 0x1F) | ((args[ARG_STYLE] << 1) & 0x3C0) | ((args[ARG_STYLE] << 2) & 0x800);

    /* this frame style has at least four rows, an even number above that */
    if ((flags & 3) == 2)
    {
        if (rows <= 3)
            rows = 4;
        else
            rows = (rows + 1) & ~1;
    }

    /* no side given: above the point, or below it when there is no room above */
    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        s32 side = 2;

        if (y - height - (s16)(rows + 3) * 8 < 0)
            side = 1;
        flags |= (side << 8) & SPEECH_BOX_SIDE;
    }
    else if (flags & SPEECH_BOX_TAIL_SLANTED)
    {
        /* Moves the tail's root for a slanted tail. */
        s16 dx = (flags & SPEECH_BOX_TAIL_LEFT) ? -24 : 24;

        tailX += dx;
    }

    u16 cols;
    u8 width;
    s32 tailOfs;

    /* above the point: the box moves up over the sprite */
    if ((flags & SPEECH_BOX_SIDE) == SPEECH_BOX_ABOVE)
        y -= (rows + 2) * 8 + height + 13;
    else
        y -= 2;

    /* the box must stay on the screen */
    if (y < 0)
    {
        y = 0;

        if (flags & SPEECH_BOX_BELOW)
        {
            y = 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }
    else if (y + rows * 8 + 20 >= SCREEN_HEIGHT)
    {
        y = 144 - rows * 8;

        if (flags & SPEECH_BOX_ABOVE)
        {
            y -= 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }

    /* the width comes from ARG_SIZE, or is as wide as the text */
    cols = (args[ARG_SIZE] >> 8) & 0xFF;
    if (cols == 0)
        cols = (text->lang_text_size(args[ARG_TEXTS]) >> 16) & 0xFF;

    /* this frame style has its width in steps of three columns */
    if ((flags & 3) == 2)
    {
        cols = ((cols + 2) / 3) * 3;
        if (cols & 1)
            x += 4;
    }

    width = cols;

    /* an empty box is two columns wide */
    if (width == 0)
    {
        cols = 2;
        width = 2;
    }

    /* the sprite is off the left or right edge: the tail goes to that edge */
    if (x < 0)
    {
        tailX = 32;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
    }
    else if (x >= SCREEN_WIDTH)
    {
        tailX = 208;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
    }

    /* the box is placed next to the point, with the tail at its edge */
    x -= cols * 4 + 16;
    if (x + 24 > tailX)
        x = tailX - 24;
    else if (x + cols * 8 + 8 < tailX)
        x = tailX - (cols * 8 + 8);

    /* the tail is at the left edge: the box is kept there */
    if (tailX < 24)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && (flags & SPEECH_BOX_TAIL_LEFT))
            tailX += 48;
        else
            tailX = 24;

        x = 0;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
        if (x < tailX - cols * 2 - 24)
            x = tailX - cols * 2 - 24;
    }
    else if (tailX >= 216)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && !(flags & SPEECH_BOX_TAIL_LEFT))
            tailX -= 48;
        else
            tailX = 216;

        x = 208 - cols * 8;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
        if (x > tailX - 24)
            x = tailX - 24;
    }

    /* the box must not leave the screen on the left */
    if (x < 0)
    {
        if ((flags & 3) == 2)
            x = tailX % 8;
        else
            x = 0;
    }
    else
    {
        s32 right = cols << 3;

        /* too far right: the box moves left to fit */
        if (x + right + 32 > 240)
        {
            s32 maxX;

            right = 208 - right;

            if ((flags & 3) == 2)
                maxX = right + ((tailX % 8) - 8);
            else
                maxX = right;

            x = maxX;
        }
    }

    /* the tail's place inside the box */
    tailOfs = tailX - x;
    flags -= SPEECH_BOX_BELOW;
    text_box_open(text, args[ARG_BOX], x, y, width, rows, tailOfs, flags, args[ARG_SOUND], args[ARG_TEXTS]);
    return 1;
}

/* ==========================================================================
 * Emotes and waiting for other scripts
 * ========================================================================== */

/* Shows emote ARG_EMOTE for ARG_TIME frames (EMOTE_USUAL_TIME: as long as usual), at (ARG_X, ARG_Y) or,
 * with ARG_FOLLOW set, that far from the sprite whose thread runs. */
u32 MenuScript::cmd_own_show_emote(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_EMOTE,
        ARG_FOLLOW,
        ARG_X,
        ARG_Y,
        ARG_TIME
    };

    u8 index = state->curThread - 1;
    s32 y = 0;
    s32 x = 0;

    if (args[ARG_FOLLOW] != 0)
    {
        PauseMenu *menu = (PauseMenu *)parent;

        x = menu->tweens[index].x / ONE_PIXEL;
        y = menu->tweens[index].y / ONE_PIXEL - menu->tweens[index].height;
    }

    if (args[ARG_TIME] == EMOTE_USUAL_TIME)
        args[ARG_TIME] = gEmoteDurations[args[ARG_EMOTE]];

    u8 slot = emotes->show(args[ARG_SLOT], args[ARG_EMOTE], args[ARG_FOLLOW], args[ARG_X], args[ARG_Y],
                           args[ARG_TIME]);

    /* always: without a free slot it is NO_EMOTE */
    if (slot != 0x3F)
    {
        Emote *emote = &emotes->entries[slot];

        emote->offsetX = x;
        emote->offsetY = y;
        emotes->place(slot);
    }

    return 1;
}

/* Pauses the script of sprite ARG_SLOT or lets it go on. */
u32 MenuScript::cmd_menu_pause_slot_script(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_PAUSE, /* enum PauseCmd */
        ARG_SLOT
    };

    ScriptThread *slot = &state->threads[args[ARG_SLOT]];

    switch (args[ARG_PAUSE])
    {
    case PAUSE_START:
        slot[1].flags |= SCRIPT_PAUSED;
        break;
    case PAUSE_END:
        slot[1].flags &= ~SCRIPT_PAUSED;
        break;
    }

    return 1;
}

/* Waits until the script this thread started for sprite ARG_SLOT is over; ARG_ANY != 0: for all sprites. */
u32 MenuScript::cmd_menu_wait_slot_script(ScriptThread *thread, s32 *args, u8 caller)
{
    enum
    {
        ARG_ANY,
        ARG_SLOT
    };

    ScriptThread *slot = &state->threads[1];
    u32 count = 12;

    if (args[ARG_ANY] == 0)
    {
        slot += args[ARG_SLOT];
        count = 1;
    }

    for (s16 i = count; i > 0; i--, slot++)
    {
        if ((slot->flags & SCRIPT_RUNNING) && slot->caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

/* ==========================================================================
 * Stopping and starting the scripts of sprites
 * ========================================================================== */

u32 MenuScript::cmd_slot_set_shown(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_SHOWN
    };

    MENU->tweens[args[ARG_SLOT]].shown = args[ARG_SHOWN];
    return 1;
}

/* Stops the script of sprite ARG_SLOT; its animation ends with the last frame. */
u32 MenuScript::cmd_menu_stop_slot_script(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT
    };

    u32 slot = args[ARG_SLOT];
    ScriptThread *slotThread = &(&state->threads[slot])[1];
    Sprite *sprite = MENU->tweens[slot].sprite;

    slotThread->flags = 0;
    slotThread->pc = slotThread->end;
    sprite->endMode = ANIM_HOLD_LAST;
    return 1;
}

/* Starts a script in the side thread of the field's scripts. */
u32 MenuScript::cmd_start_side_script(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_PLACE, /* ignored */
        ARG_PC
    };

    thread_start_script(&gFieldScript->threads[FIELD_THREAD_SIDE], args[ARG_PC], 0, SCRIPT_RUNNING,
                        NO_CALLER);
    return 1;
}

/* ==========================================================================
 * Animations of the sprites
 * ========================================================================== */

u32 MenuScript::cmd_menu_own_play_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE,
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    u8 slot = state->curThread - 1;

    menu_slot_save_sprite(slot);
    MENU->tween_set_sprite(slot, args[ARG_SPRITE]);
    MENU->tween_set_anim(slot, args[ARG_ANIM], 0);

    menu_slot_restore_sprite(slot);
    Sprite *spr = MENU->tweens[slot].sprite;
    spr->hold = 0;

    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    return thread_wait_for_anim(thread, spr, args[ARG_TIMES], 0);
}

u32 MenuScript::cmd_menu_own_show_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE,
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    u8 index = state->curThread - 1;

    menu_slot_save_sprite(index);
    MENU->tween_set_sprite(index, args[ARG_SPRITE]);
    MENU->tween_set_anim(index, args[ARG_ANIM], args[ARG_FRAME]);
    menu_slot_restore_sprite(index);

    Sprite *spr = MENU->tweens[index].sprite;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    MENU->tweens[index].sprite->hold = 1;
    return 1;
}

u32 MenuScript::cmd_menu_own_play_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    u8 slot = state->curThread - 1;

    MENU->tween_set_anim(slot, args[ARG_ANIM], 0);
    Sprite *spr = MENU->tweens[slot].sprite;
    spr->hold = 0;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    return thread_wait_for_anim(thread, spr, args[ARG_TIMES], 0);
}

/* The sprite whose thread runs stands still in frame ARG_FRAME of animation ARG_ANIM. */
u32 MenuScript::cmd_menu_own_show_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    u8 slot = state->curThread - 1;

    MENU->tween_set_anim(slot, args[ARG_ANIM], args[ARG_FRAME]);
    Sprite *spr = MENU->tweens[slot].sprite;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    MENU->tweens[slot].sprite->hold = 1;
    return 1;
}

/* Gives sprite ARG_SLOT graphics ARG_SPRITE; it stands still in frame ARG_FRAME of animation ARG_ANIM. */
u32 MenuScript::cmd_menu_slot_show_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_SPRITE,
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    menu_slot_save_sprite(args[ARG_SLOT]);
    MENU->tween_set_sprite(args[ARG_SLOT], args[ARG_SPRITE]);
    MENU->tween_set_anim(args[ARG_SLOT], args[ARG_ANIM], args[ARG_FRAME]);
    menu_slot_restore_sprite(args[ARG_SLOT]);

    Sprite *spr = MENU->tweens[args[ARG_SLOT]].sprite;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    MENU->tweens[args[ARG_SLOT]].sprite->hold = 1;
    return 1;
}

/* Sprite ARG_SLOT plays animation ARG_ANIM, ARG_TIMES times while the script waits. */
u32 MenuScript::cmd_menu_slot_play_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    MENU->tween_set_anim(args[ARG_SLOT], args[ARG_ANIM], 0);
    Sprite *spr = MENU->tweens[args[ARG_SLOT]].sprite;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    spr->hold = 0;
    return thread_wait_for_anim(thread, spr, args[ARG_TIMES], 0);
}

/* Sprite ARG_SLOT stands still in frame ARG_FRAME of animation ARG_ANIM. */
u32 MenuScript::cmd_menu_slot_show_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    MENU->tween_set_anim(args[ARG_SLOT], args[ARG_ANIM], args[ARG_FRAME]);
    Sprite *spr = MENU->tweens[args[ARG_SLOT]].sprite;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    MENU->tweens[args[ARG_SLOT]].sprite->hold = 1;
    return 1;
}

/* Sprite ARG_SLOT stands still in frame ARG_FRAME of its animation. */
u32 MenuScript::cmd_menu_slot_show_frame(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_FRAME,
        ARG_FLIP
    };

    MENU->tween_set_anim(args[ARG_SLOT], MENU->tweens[args[ARG_SLOT]].sprite->animCount, args[ARG_FRAME]);
    Sprite *spr = MENU->tweens[args[ARG_SLOT]].sprite;
    u32 flag = args[ARG_FLIP];
    spr->flipX = flag;
    MENU->tweens[args[ARG_SLOT]].sprite->hold = 1;
    return 1;
}

/* Makes sprite ARG_SPRITE so that its graphics are unpacked before they are needed. */
u32 MenuScript::cmd_load_sprite(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE
    };

    Sprite *sprite = sprite_new(0, args[ARG_SPRITE], 1, -1, -1, -1, -1);

    sprite_set_anim(sprite, 0, -1, NULL, 0);
    this->state->sprites[this->state->spriteCount++] = sprite;
    this->state->spriteAdded = 1;
    return 0;
}

/* Waits until all graphics are unpacked. */
u32 MenuScript::cmd_menu_wait_unpacking(ScriptThread *thread)
{
    if (state->spriteAdded | gUnpackQueueCount)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Gives the screen back to the menu and returns from the script. */
u32 MenuScript::cmd_menu_return(ScriptThread *thread, s32 *args)
{
    state->mode = MENU_SCRIPT_RETURNED;
    return cmd_return(thread);
}

/* ==========================================================================
 * The cursor and moves in a direction
 * ========================================================================== */

u32 MenuScript::cmd_show_cursor(ScriptThread *thread, s32 *args)
{
    switch (*args)
    {
    case 0:
        MENU->cursor_hide();
        break;
    case 1:
        MENU->cursor_show();
        break;
    }

    return 1;
}

/* Moves the sprite in a direction (ScriptCommands::direction_offset). */
u32 MenuScript::cmd_menu_own_move_in_direction(ScriptThread *thread, s32 *args)
{
    s32 x, y, z;
    u8 index = state->curThread - 1;

    direction_offset(args, &x, &y, &z);
    args += 3;

    /* the arguments after those of direction_offset */
    enum
    {
        ARG_MODE,
        ARG_SPEED_OR_TIME
    };

    MENU->tween_move_to(index, args[ARG_MODE] & 3, 1, x, y, args[ARG_SPEED_OR_TIME]);
    thread->flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

/* Would wait for the screen and then let the script run again, but PauseMenu::return_0 never returns 1. */
u32 MenuScript::cmd_wait_and_resume(ScriptThread *thread)
{
    if (MENU->return_0() != 1)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    state->mode = MENU_SCRIPT_RUNNING;
    return 1;
}

/* ==========================================================================
 * Fading the screen
 * ========================================================================== */

/* Fades the screen out (args[0] bit 0) or in. */
u32 MenuScript::cmd_fade(ScriptThread *thread, s32 *args)
{
    if (*args & 1)
        MENU->fade_out();
    else
        MENU->fade_in();

    return 1;
}

/* Waits until the screen has faded. */
u32 MenuScript::cmd_menu_wait_fade(ScriptThread *thread)
{
    if (MENU->fade_busy())
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}
