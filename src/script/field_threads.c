/* The threads of the field's scripts: starting them, what they do in a frame, and the switch over their
 * commands. */

#include "global.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_walk.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_state.h"
#include "script/field_anim_cmds.h"
#include "script/field_event_cmds.h"
#include "script/field_inline.h"
#include "script/field_object_cmds.h"
#include "script/field_room_cmds.h"
#include "script/field_threads.h"
#include "script/script_commands.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "script/text_cmds.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/text_obj.h"
#include "text/text_layer.h"

/* One frame of the room's objects: first the script of each, then what moves it: its script, its behaviour
 * or the camera the script waits for. */
void field_script_update_objects(struct ScriptTask *script)
{
    struct Room *room;
    s16 count;
    s16 i;
    struct FieldObj *obj;
    struct FieldObj *moved;
    struct FieldObj *scripted;
    struct ScriptThread *thread;
    u32 cmdArgs[13];
    struct FieldObj **entry;
    struct FieldObj *actor;

    room = SCRIPT_ROOM(script);
    count = room->entryCount;
    for (i = 0, entry = room->entries; i < count; i++, entry++)
    {
        obj = *entry;
        if (obj->disabled)
            continue;

        thread = &obj->ai.thread;
        if (thread->flags & (SCRIPT_WAIT_SCROLL | SCRIPT_SUSPENDED | SCRIPT_WAIT_ANIM | SCRIPT_WAIT_TIMER |
                             SCRIPT_PAUSED | SCRIPT_WAIT_MOVE))
        {
            continue;
        }

        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, FIELD_VAR_OBJECT, i);
        scripted = *entry;
        if (SCRIPT_THREAD_IDLE(thread))
            continue;

        while (!field_script_next_command(script, scripted, thread))
        {
            script_fetch_command(thread, cmdArgs, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
            if (field_script_run_command(script, scripted, thread, cmdArgs) == 0)
                break;
        }
    }

    for (i = SCRIPT_ROOM(script)->entryCount, entry = SCRIPT_ROOM(script)->entries; i > 0; i--, entry++)
    {
        moved = *entry;
        thread = &moved->ai.thread;
        obj_step_tweens(moved);

        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_WAIT_MOTION)) &&
            !(thread->flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)))
        {
            if (!(*entry)->disabled)
                obj_step_move(*entry, SCRIPT_ROOM(script)->entries);
        }
        else if ((thread->flags & (FIELD_SCRIPT_BEHAVE | SCRIPT_SUSPENDED | SCRIPT_PAUSED)) ==
                 FIELD_SCRIPT_BEHAVE)
        {
            actor = *entry;
            if (actor->active &&
                (!actor->disabled || (actor->type == FIELD_OBJ_ENEMY && actor->u.enemy.body != NULL &&
                                      actor->u.enemy.body->active)) &&
                (actor->type != FIELD_OBJ_ENEMY ||
                 (actor->u.enemy.behaves && actor->u.enemy.afterBattle == 0)))
            {
                actor->ai.state(SCRIPT_ROOM(script), actor);
            }
        }
        else if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            if (!(*entry)->disabled)
                room_step_scroll(SCRIPT_ROOM(script));
        }
    }
}

/* SCRIPT_WAIT_ANIM: once the animation has played waitTimer times the object stands again
 * (FIELD_SCRIPT_THEN_IDLE) or goes back to the one it had. */
void field_script_count_anim(void *ctx, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj->sprite->flags.mode != ANIM_HOLD_LAST)
        obj->sprite->flags.mode = ANIM_HOLD_LAST;

    if (obj->sprite->flags.animDone)
    {
        if (--thread->waitTimer == 0)
        {
            if (thread->flags & FIELD_SCRIPT_THEN_IDLE)
            {
                obj->state = OBJ_STATE_STILL;
                thread->flags &= ~(FIELD_SCRIPT_THEN_IDLE | SCRIPT_WAIT_ANIM);
                return;
            }

            obj_undo_override_1(obj);
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }

        obj->sprite->flags.mode = ANIM_LOOP;
    }
}

/* Starts a script on a thread that is free (mode: enum ScriptPlace). */
void field_script_start_on_free(struct ScriptTask *script, struct FieldObj *obj, u8 mode, u32 pc)
{
    struct ScriptThread *thread;

    switch (mode)
    {
    case PLACE_OBJECT:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
            thread_start_script(script->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_EVENT_1:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (SCRIPT_THREAD_IDLE(thread))
        {
            struct Room *room;

            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            FIELD_EVENT_STARTED(script, room)
            break;
        }
        /* fall through */

    case PLACE_EVENT_2:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (SCRIPT_THREAD_IDLE(thread) && gFieldScript->eventsOverlap)
            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_ROOM:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        if (SCRIPT_THREAD_IDLE(thread))
            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_SIDE:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        if (SCRIPT_THREAD_IDLE(thread))
            thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    default:
        if (obj != NULL && SCRIPT_THREAD_IDLE(&obj->ai.thread))
        {
            thread_start_script(script->ctx, &obj->ai.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            break;
        }

        {
            thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                struct Room *room;

                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
                FIELD_EVENT_STARTED(script, room)
                break;
            }

            thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
            if (SCRIPT_THREAD_IDLE(thread) && gFieldScript->eventsOverlap)
            {
                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
                break;
            }
        }

        {
            thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
            if (SCRIPT_THREAD_IDLE(thread))
            {
                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
                break;
            }

            thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
            if (SCRIPT_THREAD_IDLE(thread))
                thread_start_script(script->ctx, thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        }
        break;
    }
}

/* Returns 0 when the thread has a command to run. At the end of its script the caller and the object that
 * waited for it go on and the queued script starts; without one the bros and keys are free again. obj is
 * NULL for the threads of the room. */
bool field_script_next_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread)
{
    u8 cur;

    if (thread->pc != thread->end)
        return false;

    if (thread->flags & SCRIPT_RESUME_CALLER)
    {
        struct ScriptThread *caller;
        u8 id = thread->caller;

        if (id < FIELD_THREAD_OBJECT)
            caller = &gFieldScript->threads[id];
        else
            caller = &(*(SCRIPT_ROOM(script)->entries + (id - FIELD_THREAD_OBJECT)))->ai.thread;

        caller->flags &= ~SCRIPT_PAUSED;
        thread->flags &= ~SCRIPT_RESUME_CALLER;
    }

    if (obj == NULL)
    {
        struct FieldScriptState *state = gFieldScript;
        u16 event = state->curThread - 1;

        if (state->heldMask & (1 << event))
        {
            struct FieldObj *held;

            state->heldMask &= ~(1 << event);
            held = script_object(script, state->heldObj[event]);
            held->ai.thread.flags &= ~SCRIPT_SUSPENDED;
            held->prev.heading = state->heldHeading[event];
            held->heading = state->heldHeading[event];

            if (held->turnsToBro || held->state == OBJ_STATE_TURN_WALK || held->state == OBJ_STATE_TURN_PLAY)
                held->dir = gFieldScript->heldHeading[event] >> 5;
        }
    }

    if (thread->flags & ~(FIELD_SCRIPT_BEHAVE | SCRIPT_WAIT_MOVE | SCRIPT_RUNNING))
        return true;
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

    thread->flags &= ~SCRIPT_RUNNING;
    if (obj != NULL)
        return true;

    cur = gFieldScript->curThread;
    if (cur == FIELD_THREAD_EVENT_1)
    {
        struct Room *room = SCRIPT_ROOM(script);

        {
            struct FieldObj *bro = room_entry(room, 0);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (cur & ~gFieldScript->brosMarked);
        }

        {
            struct FieldObj *bro = room_entry(room, 1);
            u8 old = bro->stoppedByObjs;

            bro->stoppedByObjs = old | (~gFieldScript->brosMarked >> 1 & cur);
        }
    }

    if (!gFieldScript->keysSet)
    {
        if (gFieldScript->curThread == FIELD_THREAD_EVENT_1)
            room_block_keys(SCRIPT_ROOM(script), 0);
    }
    else if (!gFieldScript->keysForAll && gFieldScript->keysThread == gFieldScript->curThread)
    {
        room_block_keys(SCRIPT_ROOM(script), gFieldScript->keys[0]);
        gFieldScript->keysSet = gFieldScript->keysForAll = gFieldScript->keys[0] != 0;
        gFieldScript->keysThread = 0;
    }

    return true;
}

/* Runs the command the thread has read. Returns 0 when the thread waits. obj is the object whose script it
 * is. */
s8 field_script_run_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                            u32 *args)
{
    u8 noOffset = 0;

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
        return cmd_start_object_script(script, obj, thread, args, gFieldScript->curThread);

    case CMD_PAUSE_SCRIPT:
        return cmd_pause_object_script(script, thread, args);

    case CMD_WAIT_SCRIPT:
        return cmd_wait_object_script(script, obj, thread, args, gFieldScript->curThread,
                                      SCRIPT_ROOM(script)->entryCount);

    case CMD_STOP_SCRIPT:
        return cmd_stop_object_script(script, thread, args);

    case CMD_ALLOW_SECOND_EVENT:
        return cmd_allow_second_event(script, thread, args);

    case CMD_START_THREAD:
        return cmd_start_thread(script, thread, args);

    case CMD_STOP_THREAD:
        return cmd_stop_thread(script, thread, args);

    case CMD_BRANCH_IF_THREAD_RUNS:
        return cmd_branch_if_thread_runs(script, thread, args);

    case CMD_SET_VAR_THREAD_RUNS:
        return cmd_set_var_thread_runs(script, thread, args, gFieldScript->vars);

    case CMD_MOVE_IN_DIRECTION:
        return cmd_move_in_direction(script, obj, thread, args);

    case CMD_MOVE_TO:
        return cmd_move_to_entry(script, obj, thread, args);

    case CMD_PLACE_AT:
        return cmd_place_at_entry(script, obj, thread, args);

    case CMD_PLAY_ANIM:
        return cmd_play_anim(script, obj, thread, args);

    case CMD_SHOW_ANIM:
        return cmd_show_anim(script, obj, thread, args);

    case CMD_OTHER_PLAY_ANIM:
        return cmd_entry_play_anim(script, thread, args);

    case CMD_OTHER_SHOW_ANIM:
        return cmd_entry_show_anim(script, thread, args);

    case CMD_OTHER_SHOW_FRAME:
        return cmd_entry_show_frame(script, thread, args);

    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(script->ctx, gFieldText, thread, (struct TextBoxCmd *)args);

    case CMD_SPEECH_BOX:
        return cmd_show_speech_box(script, thread, args);

    case CMD_TEXT_BOX:
        return cmd_text_box(script->ctx, gFieldText, thread, args);

    case CMD_WAIT_TEXT:
        return cmd_wait_text(script->ctx, gFieldText, thread, args);

    case CMD_CLOSE_TEXT:
        return cmd_close_text(script->ctx, gFieldText, thread, args);

    case CMD_TEXT_PAUSE:
        return cmd_text_pause(script->ctx, gFieldText, thread, args);

    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(script->ctx, gFieldText, args);

    case CMD_SCROLL_TEXT:
        text_layer_scroll_start(gFieldText, args[0], args[1], args[2], args[3]);
        break;

    case CMD_MUSIC:
        return cmd_music(script->ctx, thread, args);

    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(script->ctx, thread, args);

    case CMD_SOUND:
        return cmd_sound(script->ctx, thread, args);

    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(script->ctx, thread, args);

    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(script->ctx, gFieldText, thread, args);

    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(script->ctx, thread, args);

    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(script->ctx, thread, (s16 *)args, gFieldScript->vars);

    case CMD_HIDE_EMOTE:
        return cmd_hide_emote(script->ctx, gFieldEmotes, thread, args);

    case CMD_SHOW_EMOTE:
        return cmd_show_emote(script, thread, args);

    case CMD_WAIT_EMOTE:
        return cmd_wait_emote(script->ctx, gFieldEmotes, thread, args);

    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(script->ctx, thread, args);

    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(script->ctx, thread, args);

    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(script->ctx, thread, args);

    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(script->ctx, thread, args);

    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(script->ctx, thread, args, gFieldScript->vars);

    case CMD_FADE:
        return cmd_fade_screen(script, thread, args);

    case CMD_FADE_PALETTES:
        return cmd_fade_palettes(script, thread, args);

    case CMD_FADE_PALETTES_TO_COLOUR:
        return cmd_fade_palettes_to_colour(script, thread, args);

    case CMD_WAIT_FADE:
        return cmd_wait_fade(script, thread);

    case CMD_CONTROL_FADE:
        return cmd_control_fade(script, thread, args);

    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(script->ctx, thread, args);

    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(script->ctx, thread, args);

    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(script->ctx, thread, args, gFieldScript->vars);

    case CMD_CHANGE_GOODS:
        return cmd_change_goods(script->ctx, thread, args, gFieldScript->vars);

    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(script->ctx, thread, args, gFieldScript->vars);

    case CMD_SET_VAR:
        return cmd_set_var(script->ctx, thread, (struct SetVarCmd *)args, gFieldScript->vars,
                           gGameVars->roomFlags, NULL);

    case CMD_PRESS_KEYS:
        return cmd_press_keys(script->ctx, thread, args);

    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(script->ctx, thread, (struct SetVarKeysCmd *)args, gFieldScript->vars);

    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(script->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);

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
        return cmd_set_var_random(script->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);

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
        return cmd_set_var_language(script->ctx, thread, (struct VarCmd *)args, gFieldScript->vars);

    case CMD_BRANCH_IF_LAST_SCRIPT:
        return cmd_branch_if_last_script(script, thread, args);

    case CMD_BRANCH:
        return cmd_branch(script, thread, args);

    case FIELD_CMD_SET_OBJECT_FLAG:
        return cmd_set_object_flag(script, obj, thread, args);

    case FIELD_CMD_SET_OBJECT_VALUE:
        return cmd_set_object_value(script, obj, thread, args);

    case FIELD_CMD_ENTRY_SET_FLAG:
        return cmd_entry_set_flag(script, thread, args);

    case FIELD_CMD_ENTRY_SET_VALUE:
        return cmd_entry_set_value(script, thread, args);

    case FIELD_CMD_SET_MOVE_STOPS:
        return cmd_set_move_stops(script, obj, thread, args);

    case FIELD_CMD_SET_PALETTE_SLOT:
        return cmd_set_palette_slot(script, obj, thread, args);

    case FIELD_CMD_FLIP_OBJECT:
        return cmd_flip_object(script, obj, thread, args);

    case FIELD_CMD_SET_BOX_SIZE:
        obj_set_box_size(obj, args[0], args[1], args[3], args[2]);
        break;

    case FIELD_CMD_USE_UP_BLOCK:
        return cmd_use_up_block(script, obj, thread, args);

    case FIELD_CMD_SHOW_POPUP:
    {
        struct Room *room = SCRIPT_ROOM(script);

        room_show_popup_above(room, room->entries[args[0]], args[1], (bool)(args[2] != 0), args[3], noOffset);
        break;
    }

    case FIELD_CMD_SET_PRIORITY:
        obj_set_priority(obj, args[0], args[1]);
        break;

    case FIELD_CMD_SET_AUTO_PRIORITY:
        obj_set_auto_priority(obj);
        break;

    case FIELD_CMD_REPLACE_PALETTE:
        room_replace_palette((s32)SCRIPT_ROOM(script), 0, args[0], args[1]);
        break;

    case FIELD_CMD_RESTORE_SPRITE:
        obj_undo_override_0(obj);
        break;

    case FIELD_CMD_SET_STATE:
        obj_set_state(obj, args[0]);
        break;

    case FIELD_CMD_SET_LEADER:
        return cmd_set_leader(script, thread, args);

    case FIELD_CMD_SET_CAMERA_TARGET:
        return cmd_set_camera_target(script, thread, args);

    case FIELD_CMD_PLAY_SPRITE_ANIM:
        return cmd_play_sprite_anim(script, obj, thread, args);

    case FIELD_CMD_SHOW_SPRITE_ANIM:
        return cmd_show_sprite_anim(script, obj, thread, args);

    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM:
        return cmd_entry_play_sprite_anim(script, thread, (struct EntryChangeSpriteCmd *)args);

    case FIELD_CMD_ENTRY_SHOW_SPRITE_ANIM:
        return cmd_entry_show_sprite_anim(script, thread, args);

    case FIELD_CMD_ENTRY_RESTORE_SPRITE:
        return cmd_entry_restore_sprite(script, thread, args);

    case FIELD_CMD_ENTRY_SET_STATE:
        return cmd_entry_set_state(script, thread, args);

    case FIELD_CMD_PLAY_ANIM_THEN_IDLE:
        return cmd_play_anim_then_idle(script, obj, thread, args);

    case FIELD_CMD_ENTRY_PLAY_ANIM_THEN_IDLE:
        return cmd_entry_play_anim_then_idle(script, thread, args);

    case FIELD_CMD_PLAY_SPRITE_ANIM_THEN_IDLE:
        return cmd_play_sprite_anim_then_idle(script, obj, thread, (struct ObjPlaySpriteCmd *)args);

    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM_THEN_IDLE:
        return cmd_entry_play_sprite_anim_then_idle(script, thread, (struct EntryPlaySpriteCmd *)args);

    case FIELD_CMD_SET_PARTY_SPRITE:
        return cmd_set_party_sprite(script, thread, args);

    case FIELD_CMD_LOAD_SPRITE:
        return cmd_set_palette_anim(script, obj, thread, (u16 *)args);

    case FIELD_CMD_CONTROL_SPRITE:
        return cmd_control_palette_anim(script, obj, thread, args);

    case FIELD_CMD_ENTRY_LOAD_SPRITE:
        return cmd_entry_set_palette_anim(script, thread, args);

    case FIELD_CMD_ENTRY_CONTROL_SPRITE:
        return cmd_entry_control_palette_anim(script, thread, args);

    case FIELD_CMD_BLOCK_KEYS:
        return cmd_block_keys(script, obj, thread, args);

    case FIELD_CMD_BRANCH_IF_ENTRY:
        return cmd_branch_if_entry(script, thread, args);

    case FIELD_CMD_MOVE_OBJECT:
        return cmd_move_object(script, obj, thread, args);

    case FIELD_CMD_SWING_TO_POINT:
        return cmd_swing_to_point(script, obj, thread, (struct SwingToPointCmd *)args);

    case FIELD_CMD_SWING_TO_ENTRY:
        return cmd_swing_to_entry(script, obj, thread, (struct SwingToEntryCmd *)args);

    case FIELD_CMD_PLACE_AT_POINT:
        return cmd_place_at_point(script, obj, thread, (struct PlaceArgs *)args);

    case FIELD_CMD_MOVE_BESIDE_ENTRY:
        return cmd_move_beside_entry(script, obj, thread, args);

    case FIELD_CMD_JUMP:
        return cmd_jump(script, obj, thread, args);

    case FIELD_CMD_BRANCH_IF_JUMPING:
        return cmd_branch_if_jumping(script, obj, thread, args);

    case FIELD_CMD_BRANCH_IF_ENTRY_JUMPING:
        return cmd_branch_if_entry_jumping(script, thread, args);

    case FIELD_CMD_TURN_OBJECT:
        return cmd_turn_object(script, obj, thread, args);

    case FIELD_CMD_TWEEN_SCALE:
        return cmd_tween_scale(script, obj, thread, args);

    case FIELD_CMD_TWEEN_ROTATION:
        return cmd_tween_rotation(script, obj, thread, args);

    case FIELD_CMD_CONTROL_TWEENS:
        return cmd_control_tweens(script, obj, thread, args);

    case FIELD_CMD_SET_WANDER_AREA:
        return cmd_set_wander_area(script, obj, thread, args);

    case FIELD_CMD_SET_PATH_POINT:
        return cmd_set_path_point(script, obj, thread, (struct PathPointCmd *)args);

    case FIELD_CMD_SET_WANDER_LENGTHS:
        return cmd_set_wander_lengths(script, obj, thread, args);

    case FIELD_CMD_SET_ORBIT_SECTORS:
        return cmd_set_orbit_sectors(script, obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR_VALUE:
        return cmd_set_behaviour_value(script, obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR_VALUES:
        return cmd_set_behaviour_values(script, obj, thread, args);

    case FIELD_CMD_SET_MOVE_POINTS:
        return cmd_set_move_points(script, obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR:
        return cmd_set_behaviour(script, obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR_AND_SENSOR:
        return cmd_set_behaviour_and_sensor(script, obj, thread, args);

    case FIELD_CMD_CHANGE_ROOM_CELLS:
        return cmd_change_room_cells(script, thread, (struct ChangeRoomArgs *)args);

    case FIELD_CMD_CHANGE_ROOM:
        return cmd_change_room(script, thread, (struct ChangeRoomArgs *)args);

    case FIELD_CMD_SCROLL_CAMERA:
        return cmd_scroll_camera(script, thread, args);

    case FIELD_CMD_SCROLL_TO_ENTRY:
        return cmd_scroll_to_entry(script, thread, (struct ScrollToEntryCmd *)args);

    case FIELD_CMD_SET_LAYER_SPEEDS:
        return cmd_set_layer_speeds(script, thread, args);

    case FIELD_CMD_SCROLL_TO_LEADER:
        return cmd_scroll_to_leader(script, thread, args);

    case FIELD_CMD_START_MOTION:
        return cmd_start_motion(script, obj, thread, args);

    case FIELD_CMD_WAIT_MOTION:
        return cmd_wait_motion(script, obj, thread);

    case FIELD_CMD_CHANGE_MAP:
        return cmd_change_map(script, thread, (u16 *)args);

    case FIELD_CMD_START_MAP_ANIMATION:
        return cmd_start_map_animation(script, thread, (u16 *)args);

    case FIELD_CMD_START_MAP_PALETTE_ANIM:
        return cmd_start_map_palette_anim(script, thread, (u8 *)args);

    case FIELD_CMD_STOP_MAP_PALETTE_ANIM:
        return cmd_stop_map_palette_anim(script, thread, (u8 *)args);

    case FIELD_CMD_START_SHAKE:
        return cmd_start_shake(script, thread, args);

    case FIELD_CMD_STOP_SHAKE:
        return cmd_stop_shake(script, thread, args);

    case FIELD_CMD_WAIT_SHAKE:
        return cmd_wait_shake(script, thread, args);

    case FIELD_CMD_SET_MAP_CHANGE_FLAG:
        return cmd_set_map_change_flag(script, thread, args);

    case FIELD_CMD_SET_CAMERA_CENTERED:
        return cmd_set_camera_centered(script, thread, args);

    case FIELD_CMD_START_BATTLE:
    {
        struct Room *room = SCRIPT_ROOM(script);
        u32 id = args[0];
        u8 index;

        if (args[1] != SCRIPT_OWN_OBJECT)
            index = args[1];
        else
            index = gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_START_ARG)];

        room_set_battle(room, id, index, 0, args[2], args[3], args[4], args[5] & 1, ((s32)args[5] >> 1) & 1,
                        ((s32)args[5] >> 2) & 1, args[6]);
        return 0;
    }

    case FIELD_CMD_START_MINIGAME:
        room_request_minigame(SCRIPT_ROOM(script), args[0]);
        return 0;

    case FIELD_CMD_OPEN_MAP:
        room_request_map(SCRIPT_ROOM(script));
        return 0;

    case FIELD_CMD_OPEN_MENU:
        return cmd_open_menu(script, thread, args);

    case FIELD_CMD_END_GAME:
        return cmd_end_game(script, thread, args);

    case FIELD_CMD_BRANCH_IF_INVENTORY_EMPTY:
        return cmd_branch_if_inventory_empty(script, thread, args);

    case FIELD_CMD_OPEN_SHOP:
        room_request_shop(SCRIPT_ROOM(script), args[0], args[1]);
        return 0;

    case FIELD_CMD_ALLOW_SWITCH:
        return cmd_allow_switch(script, thread, args);

    case FIELD_CMD_BROS_FORMATION:
        return cmd_bros_formation(script, thread, args);

    case FIELD_CMD_WAIT_BROS_TOGETHER:
        return cmd_wait_bros_together(script, thread, args);

    case FIELD_CMD_CONTROL_SPIN:
        return cmd_control_spin(script, thread, args);

    case FIELD_CMD_CONTROL_PAIR:
        return cmd_control_pair(script, thread, args);

    case FIELD_CMD_SET_PAIR_MOVE:
        return cmd_set_pair_move(script, thread, args);

    case FIELD_CMD_BRANCH_IF_BROS_ALIAS:
    case FIELD_CMD_BRANCH_IF_BROS:
        return cmd_branch_if_bros(script, thread, args);

    case FIELD_CMD_ROOM_DISPLAY:
        return cmd_room_display(script, thread, args);

    case FIELD_CMD_WAIT_ROOM_TRANSITION:
        return cmd_wait_room_transition(script, thread);

    case FIELD_CMD_SET_ENEMY_DEFEATED:
        return cmd_set_enemy_defeated(script, thread, args);

    case FIELD_CMD_SELECT_BUTTON:
        bro_select_button(SCRIPT_ROOM(script), args[0], args[1]);
        break;

    case FIELD_CMD_FORCE_ICONS:
        SCRIPT_ROOM(script)->iconsForce = args[0];
        break;

    case FIELD_CMD_END_PAIR_MOVE:
        bros_end_pair_move(SCRIPT_ROOM(script), args[0], 0);
        break;

    case FIELD_CMD_END_PAIR_MOVE_UNSTUCK:
        bros_end_pair_move_unstuck(SCRIPT_ROOM(script), args[0]);
        break;

    case FIELD_CMD_WAIT_BROS_ACTION:
        return cmd_wait_bros_action(script, thread);

    case FIELD_CMD_SET_ENTITY_OR_ROOM_FLAG:
        return cmd_set_object_or_room_flag(script, thread, args);

    case FIELD_CMD_REVIVE_ENEMIES:
        return cmd_revive_enemies(script, thread, args);

    case FIELD_CMD_SET_BLEND_WEIGHTS:
        REG_BUF_BLDALPHA = (args[1] << 8) | args[0];
        return 1;

    case FIELD_CMD_SET_BLEND_LAYERS:
    {
        u32 bld = (args[1] << 8) | args[0];

        if (args[1] != 16 && args[0] != 16)
            bld |= BLDCNT_EFFECT_BLEND;
        REG_BUF_BLDCNT = bld;
        break;
    }

    case FIELD_CMD_SET_VAR_ROOM_VALUE:
        return cmd_set_var_room_value(script, thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_ENTITY_PROPERTY:
        return cmd_set_var_object_property(script, thread, (struct ObjectPropCmd *)args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_DIRECTION:
        return cmd_set_var_direction(script, thread, (struct VarDirCmd *)args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_MAP_CELL:
        return cmd_set_var_map_cell(script, thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_CONTACT_KEYS:
        return cmd_set_var_contact_keys(script, thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_WATCH_OBJECT:
        return cmd_set_watch_object(script, thread, args);

    case FIELD_CMD_SET_WATCH_RECT:
        return cmd_set_watch_rect(script, thread, args);

    case FIELD_CMD_SET_WATCH_BOX:
        return cmd_set_watch_box(script, thread, args);

    case FIELD_CMD_START_WATCH:
        return cmd_start_watch(script, obj, thread, args);

    case FIELD_CMD_STOP_WATCH:
        return cmd_stop_watch(script, obj, thread, args);

    case FIELD_CMD_BRANCH_IF_CONDITION:
        return cmd_branch_if_condition(script, obj, thread, args);
    }

    return 1;
}

/* The object ends what a script made it do */
#define OBJECT_STOP_WAITING(obj, thread)      \
    if ((thread)->flags & SCRIPT_WAIT_MOVE)   \
        obj_end_move(obj);                    \
    if ((thread)->flags & SCRIPT_WAIT_MOTION) \
        obj_end_jump(obj);                    \
    if ((thread)->flags & SCRIPT_WAIT_ANIM)   \
        obj_undo_override_0(obj);

/* Starts a script on object args[1] (args[0]: enum ScriptStart, args[2]: its address, or the end of what is
 * here). */
s8 cmd_start_object_script(struct ScriptTask *script, struct FieldObj *own, struct ScriptThread *thread,
                           u32 *args, u8 caller)
{
    struct FieldObj *obj = script_object(script, args[1]);
    struct ScriptThread *other = &obj->ai.thread;
    u32 flags = SCRIPT_RUNNING;
    u8 idle;

    if (own != NULL)
        caller = own->index + FIELD_THREAD_OBJECT;

    if (args[0] & START_AND_WAIT)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }

    switch (args[0])
    {
    case START_HERE:
    case START_HERE | START_AND_WAIT:
        OBJECT_STOP_WAITING(obj, other)
        thread_start_script(script->ctx, other, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;

    case START_AT_ADDRESS:
    case START_AT_ADDRESS | START_AND_WAIT:
        OBJECT_STOP_WAITING(obj, other)
        thread_start_script(script->ctx, other, args[2], 0, flags, caller);
        break;

    case START_QUEUED:
    case START_QUEUED | START_AND_WAIT:
        idle = (other->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            OBJECT_STOP_WAITING(obj, other)
            thread_start_script(script->ctx, other, thread->pc, args[2], flags, caller);
        }
        else
        {
            thread_queue_script(script->ctx, other, thread->pc, args[2], flags, caller);
        }

        thread->pc = args[2];
        break;

    case START_QUEUED | START_AT_ADDRESS:
    case START_QUEUED | START_AT_ADDRESS | START_AND_WAIT:
        idle = (other->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            OBJECT_STOP_WAITING(obj, other)
            thread_start_script(script->ctx, other, args[2], 0, flags, caller);
        }
        else
        {
            thread_queue_script(script->ctx, other, args[2], 0, flags, caller);
        }
        break;
    }

    return !(thread->flags & SCRIPT_PAUSED);
}
