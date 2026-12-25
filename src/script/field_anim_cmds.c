/* Field commands: sprites and animations of objects, and other objects' scripts; at the end the short
 * functions of the field's scripts. */

#include "global.h"
#include "field/bros/bros_walk.h"
#include "field/hit_block.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_state.h"
#include "script/field_anim_cmds.h"
#include "script/field_inline.h"
#include "script/field_threads.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/vtable.h"
#include "system/task.h"

struct EntryChangeSpriteCmd
{
    u32 entry;
    u8 sprite; /* number in the object's table */
    u8 filler5[3];
    u32 anim;
    u8 flip;
    u8 fillerD[3];
    u32 times; /* how often it plays while the script waits; 0: the script goes on at once */
};

/* The object plays an animation of its own sprite `times` times (0: from now on) */
#define OBJ_PLAY_OWN_ANIM(obj, anim, times) \
    obj_set_state(obj, OBJ_STATE_PLAY);     \
    obj_save_anim(obj, times);              \
    obj_set_dir_anim(obj, anim, 0);         \
    if ((times) != 0)                       \
        (obj)->kindSaved1 = 0;              \
    else                                    \
        (obj)->kindSaved0 = 0;

/* The object an argument names, which can be the one whose script runs */
#define TAKE_OBJECT(obj, script, args)      \
    if (*args == ENTRY_OWN)                 \
    {                                       \
        args++;                             \
    }                                       \
    else                                    \
    {                                       \
        obj = script_object(script, *args); \
        args++;                             \
    }

enum PaletteAnimControl
{
    PALETTE_ANIM_END,
    PALETTE_ANIM_STOP, /* for a while */
    PALETTE_ANIM_GO_ON
};

/* The animation of the palette of object args[0] (args[1]: enum PaletteAnimControl). */
s8 cmd_entry_control_palette_anim(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, *args++);
    s32 action = *args;

    switch (action)
    {
    case PALETTE_ANIM_END:
        obj_palette_anim_stop(obj, 1);
        break;
    case PALETTE_ANIM_STOP:
        obj_palette_anim_pause(obj);
        break;
    case PALETTE_ANIM_GO_ON:
        obj_palette_anim_resume(obj);
        break;
    }

    return 1;
}

/* Gives the palette of object args[0] animation args[1]. */
s8 cmd_entry_set_palette_anim(struct ScriptTask *script, void *unused, u32 *args)
{
    obj_palette_anim_set(script_object(script, *args++), (u16)*args);
    return 1;
}

/* The same two for the own object. */
s8 cmd_control_palette_anim(void *unused0, struct FieldObj *obj, void *unused2, s32 *args)
{
    switch (args[0])
    {
    case PALETTE_ANIM_END:
        obj_palette_anim_stop(obj, 1);
        break;
    case PALETTE_ANIM_STOP:
        obj_palette_anim_pause(obj);
        break;
    case PALETTE_ANIM_GO_ON:
        obj_palette_anim_resume(obj);
        break;
    }

    return 1;
}

s8 cmd_set_palette_anim(void *unused0, struct FieldObj *obj, void *unused2, u16 *args)
{
    obj_palette_anim_set(obj, *args);
    return 1;
}

/* Object args[0] plays animation args[1] args[3] times, mirrored by args[2], and then stands again. */
u32 cmd_entry_play_anim_then_idle(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, args[0]);

    OBJ_PLAY_OWN_ANIM(obj, args[1], args[3])
    (&obj->ai.thread)->flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(script->ctx, &obj->ai.thread, obj->sprite, args[3], args[2]);
}

/* The own object plays animation args[0] args[2] times, mirrored by args[1], and then stands again. */
u32 cmd_play_anim_then_idle(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                            s32 *args)
{
    OBJ_PLAY_OWN_ANIM(obj, args[0], args[2])
    thread->flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(script->ctx, thread, obj->sprite, args[2], args[1]);
}

/* Object args[0] holds frame args[2] of animation args[1]; args[3] mirrors it. */
s8 cmd_entry_show_anim(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, args[0]);

    obj_set_state(obj, OBJ_STATE_STILL);
    obj_save_anim(obj, 0);
    obj_set_dir_anim(obj, args[1], args[2]);
    obj->kindSaved0 = 0;
    obj->sprite->flags.mode = ANIM_LOOP;
    obj->sprite->oam.flipX ^= args[3];

    return 1;
}

/* Object args[0] plays animation args[1] args[3] times, mirrored by args[2]. */
u32 cmd_entry_play_anim(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, args[0]);

    OBJ_PLAY_OWN_ANIM(obj, args[1], args[3])
    return thread_wait_for_anim(script->ctx, &obj->ai.thread, obj->sprite, args[3], args[2]);
}

/* Object args[0] holds frame args[3] of animation args[2] of sprite args[1] of its table; args[4] mirrors
 * it. */
s8 cmd_entry_show_sprite_anim(struct ScriptTask *script, void *unused, s32 *args)
{
    struct FieldObj *obj = script_object(script, args[0]);

    obj_set_state(obj, OBJ_STATE_STILL);
    obj_save_anim(obj, 0);
    OBJ_CALL(obj, overrideTableSprite, (u8)args[1]);
    obj_set_dir_anim(obj, args[2], args[3]);
    obj->sprite->flags.mode = ANIM_LOOP;
    obj->sprite->oam.flipX ^= args[4];

    return 1;
}

u32 cmd_entry_play_sprite_anim(struct ScriptTask *script, void *unused, struct EntryChangeSpriteCmd *args)
{
    struct FieldObj *obj = script_object(script, args->entry);

    obj_set_state(obj, OBJ_STATE_PLAY);
    obj_save_anim(obj, 0);

    if (args->times != 0)
    {
        OBJ_CALL(obj, setTableSprite, args->sprite);
    }
    else
    {
        OBJ_CALL(obj, overrideTableSprite, args->sprite);
    }

    obj_set_dir_anim(obj, args->anim, 0);
    return thread_wait_for_anim(script->ctx, &obj->ai.thread, obj->sprite, args->times, args->flip);
}

s8 cmd_entry_set_state(struct ScriptTask *script, void *unused, u32 *args)
{
    obj_set_state(script_object(script, *args++), *args);
    return 1;
}

/* The object goes back to its usual sprite. */
s8 cmd_entry_restore_sprite(struct ScriptTask *script, void *unused, u32 *args)
{
    obj_undo_override_0(script_object(script, args[0]));
    return 1;
}

#define NO_LEADER 0xFF /* cmd_set_leader: the player loses control */

/* Bro args[0] leads from now on and the player steers (NO_LEADER: nobody does). args[1] says how they change
 * places. */
s8 cmd_set_leader(struct ScriptTask *script, void *unused, u32 *args)
{
    u32 want = args[0];
    u32 stored;

    if (want != NO_LEADER)
    {
        if (SCRIPT_ROOM(script)->leader != want)
        {
            if (SCRIPT_ROOM(script)->together)
                bros_change_places(SCRIPT_ROOM(script), args[1]);
            else
                room_switch_bro(SCRIPT_ROOM(script), args[1]);
        }

        stored = args[0];
        room_give_control(SCRIPT_ROOM(script));
    }
    else
    {
        stored = NO_LEADER;
        room_take_control(SCRIPT_ROOM(script));
    }

    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = stored;
    return 0;
}

#define SAME_ANIM 0xFF

/* The own object holds frame args[1] of animation args[0] (SAME_ANIM: the one it has); args[2] mirrors it. */
s8 cmd_show_anim(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    obj_set_state(obj, OBJ_STATE_STILL);
    if (args[0] == SAME_ANIM)
        args[0] = obj->sprite->anim;

    obj_save_anim(obj, 0);
    obj_set_dir_anim(obj, args[0], args[1]);
    obj->kindSaved0 = 0;
    obj->sprite->oam.flipX ^= args[2];

    return 1;
}

/* The own object plays animation args[0] args[2] times, mirrored by args[1]. */
u32 cmd_play_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    OBJ_PLAY_OWN_ANIM(obj, args[0], args[2])
    return thread_wait_for_anim(script->ctx, thread, obj->sprite, args[2], args[1]);
}

/* The own object holds frame args[2] of animation args[1] of sprite args[0] of its table; args[3] mirrors
 * it. */
s8 cmd_show_sprite_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                        u32 *args)
{
    obj_set_state(obj, OBJ_STATE_STILL);
    obj_save_anim(obj, 0);
    OBJ_CALL(obj, overrideTableSprite, (u8)*args);
    obj_set_dir_anim(obj, args[1], args[2]);
    obj->sprite->oam.flipX ^= args[3];

    return 1;
}

/* The own object plays animation args[1] of sprite args[0] of its table args[3] times, mirrored by
 * args[2]. */
u32 cmd_play_sprite_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         u32 *args)
{
    obj_set_state(obj, OBJ_STATE_PLAY);
    obj_save_anim(obj, args[3]);
    if (args[3] != 0)
    {
        OBJ_CALL(obj, setTableSprite, (u8)*args);
    }
    else
    {
        OBJ_CALL(obj, overrideTableSprite, (u8)*args);
    }

    obj_set_dir_anim(obj, args[1], 0);
    return thread_wait_for_anim(script->ctx, thread, obj->sprite, args[3], args[2]);
}

/* The block has been hit (0) or can be hit again (1). */
s8 cmd_use_up_block(void *unused0, struct FieldObj *obj, void *unused2, u32 *kind)
{
    switch (*kind)
    {
    case 0:
        block_use_up(obj);
        break;
    case 1:
        block_refill(obj);
        break;
    }

    return 1;
}

s8 cmd_flip_object(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args)
{
    TAKE_OBJECT(obj, script, args)
    obj->sprite->oam.flipX ^= *args;
    return 1;
}

s8 cmd_set_palette_slot(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args)
{
    TAKE_OBJECT(obj, script, args)
    obj_set_palette_slot(obj, *args);
    return 1;
}

/* Whether walls (args[0] != 0) or objects stop the moves of the own object. */
s8 cmd_set_move_stops(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    if (*args++ != 0)
        FIELD_OBJ_SET(obj, moveStopsAtTiles, *args)
    else
        FIELD_OBJ_SET(obj, moveStopsAtObjs, *args)

    return 1;
}

s8 cmd_branch(void *unused, struct ScriptThread *thread, u32 *src)
{
    thread->pc = *src;
    return 1;
}

/* Jumps to args[1] if the last script an object started is args[0]. */
s8 cmd_branch_if_last_script(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    if (gFieldScript->scriptId == *args++)
        thread->pc = *args;
    return 1;
}

s8 cmd_set_var_thread_runs(void *unused0, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    struct ScriptThread *asked = thread_by_number(args[1]);

    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[0], asked->flags & SCRIPT_RUNNING);
    return 1;
}

s8 cmd_branch_if_thread_runs(struct ScriptTask *script, struct ScriptThread *thread, s32 *args)
{
    struct ScriptThread *asked = thread_by_number(*args++);

    if (asked->flags & SCRIPT_RUNNING)
        thread->pc = *args;
    return 1;
}

/* Whether a second event script can start while one runs. */
s8 cmd_allow_second_event(void *unused0, void *unused1, u32 *args)
{
    gFieldScript->eventsOverlap = *args;
    return 1;
}

/* Ends the script of object args[0] and its move. */
s8 cmd_stop_object_script(struct ScriptTask *script, struct ScriptThread *unused, u32 *args)
{
    struct FieldObj **entry = &SCRIPT_ROOM(script)->entries[args[0]];
    struct FieldObj *obj = *entry;
    struct ScriptThread *thread = &obj->ai.thread;

    if (thread->flags & SCRIPT_WAIT_MOVE)
        obj_end_move(obj);
    if (thread->flags & SCRIPT_WAIT_MOTION)
        obj_end_jump(*entry);

    thread->flags = 0;
    thread->pc = thread->end;
    thread->returnPc = 0;

    return 1;
}

/* Waits while a script this thread started runs on object rec[1] (rec[0] = 0) or on any of the `count`
 * objects of the room. objRef is the object whose thread it is, otherwise `caller` is its number. */
s8 cmd_wait_object_script(struct ScriptTask *script, struct FieldObj *objRef, struct ScriptThread *thread,
                          u32 *rec, u8 caller, u16 count)
{
    struct FieldObj **entry;
    s16 n;

    entry = SCRIPT_ROOM(script)->entries;
    if (objRef != NULL)
        caller = objRef->index + FIELD_THREAD_OBJECT;

    if (rec[0] == 0)
    {
        entry += rec[1];
        count = 1;
    }

    for (n = count; n > 0; n--, entry++)
    {
        struct FieldObj *obj = *entry;

        if ((obj->ai.thread.flags & SCRIPT_RUNNING) && obj->ai.thread.caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

/* Pauses the script of object args[1] (args[0] = 0) or lets it go on (1). */
s8 cmd_pause_object_script(struct ScriptTask *script, struct ScriptThread *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, args[1]);

    switch (args[0])
    {
    case 0:
        obj->ai.thread.flags |= SCRIPT_PAUSED;
        break;
    case 1:
        obj->ai.thread.flags &= ~SCRIPT_PAUSED;
        break;
    }

    return 1;
}

/* Whether the object is on its way and nothing that would stop it is in the way. */
bool obj_move_is_free(void *unused, struct FieldObj *obj)
{
    if (obj->moveMode == 0)
        return false;
    if (obj->moveStopsAtObjs && obj->objSides)
        return false;
    if (!obj->moveStopsAtTiles)
        return true;
    if (!HIT_TILE(obj))
        return true;
    return false;
}

/* Starts the script queued behind the one the thread has finished. */
void thread_start_queued(struct ScriptTask *script, struct ScriptThread *thread)
{
    if (thread->nextPc != 0 && SCRIPT_THREAD_IDLE(thread))
    {
        thread_start_script(script->ctx, thread, thread->nextPc, thread->nextEnd, thread->nextFlags,
                            thread->nextCaller);
    }
}

void field_script_check_jump(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (!obj_jump_running(obj))
        thread->flags ^= SCRIPT_WAIT_MOTION;
}

void field_script_check_move(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj_move_running(obj) == 0)
        thread->flags ^= SCRIPT_WAIT_MOVE;
}

void field_script_check_scroll(struct ScriptTask *script, void *unused, struct ScriptThread *thread)
{
    if (room_is_scrolling(SCRIPT_ROOM(script)) == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
}

/* Runs the commands of a thread until its script ends or waits. Returns false when it has no script. */
bool field_script_run_thread(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread)
{
    u32 args[13];

    if (SCRIPT_THREAD_IDLE(thread))
        return false;

    while (!field_script_next_command(script, obj, thread))
    {
        script_fetch_command(thread, args, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
        if (field_script_run_command(script, obj, thread, args) == 0)
            return true;
    }

    return true;
}

void script_task_destroy(struct Task *task, u32 flags)
{
    task->vtable = &gDefaultTaskDesc;
    task_remove(task, flags);
}

struct Task *script_task_init(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = &gDefaultTaskDesc;
    return obj;
}
