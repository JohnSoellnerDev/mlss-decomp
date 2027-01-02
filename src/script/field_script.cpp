/* The scripts of the field: their task and threads, and their commands for objects, the bros, the camera, the
 * map, the display and other rooms. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_water.h"
#include "field/enemies/anuboo_gritty_goomba.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/blooper_sand_cheep.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/flies.h"
#include "field/enemies/goomdiver_starkiss.h"
#include "field/enemies/gunner_guy_boo_magikoopa.h"
#include "field/enemies/ice_snifit_glurp.h"
#include "field/enemies/laser_snifit_virus.h"
#include "field/enemies/pestnut_chuck_guy.h"
#include "field/enemies/spiny.h"
#include "field/enemies/sworm.h"
#include "field/enemies/troopea_and_others.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/overlay_obj.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "script/field_inline.h"
#include "script/field_script.h"
#include "script/script_commands.h"
#include "script/script_vars.h"
#include "struct/area_entry.h"
#include "struct/bro_action.h"
#include "struct/emote.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/task.h"
#include "text/speech_box.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_system.h"

Emotes *gFieldEmotes;
TextLayer *gFieldText;
FieldScriptState *gFieldScript;

/* The task that owns the scripts of the field is always the room. A macro: with a local or a function for it most
 * of the commands do not match (docs/matching.md). */
#define ROOM ((Room *)parent)

enum ObjectFlag
{
    OBJECT_FLAG_VISIBLE,
    OBJECT_FLAG_ACTIVE_AND_VISIBLE,
    OBJECT_FLAG_STOPPED_BY_TILES,

    OBJECT_FLAG_DEPTH,            /* enum ObjectDepth */
    OBJECT_FLAG_RECORD_COLLISION, /* the collision flags of its record, or none */
    OBJECT_FLAG_ALL_COLLISION,
    OBJECT_FLAG_INTERACTS,
    OBJECT_FLAG_FOLLOWS_FLOOR,

    OBJECT_FLAG_AIRBORNE,
    OBJECT_FLAG_HAS_SHADOW,
    OBJECT_FLAG_ACTIVE_OFFSCREEN,
    OBJECT_FLAG_ACTIVE,

    OBJECT_FLAG_SPRITE_MODE, /* OBJ_MODE_* */
    OBJECT_FLAG_CLIMBS_IN_AIR,
    OBJECT_FLAG_SOLID_TO_BROS_SAVED,
    OBJECT_FLAG_TURNS_TO_BRO,
    OBJECT_FLAG_BLOCKED_BY_OPEN_TOP,
    OBJECT_FLAG_ALWAYS_ON_SCREEN,
    OBJECT_FLAG_SPIKED /* jumping on it hurts */
};

enum ObjectDepth
{
    OBJECT_DEPTH_USUAL,
    OBJECT_DEPTH_FRONT,
    OBJECT_DEPTH_BACK
};

enum ObjectValue
{
    OBJECT_DEPTH,     /* the depth layer in front of (args[1] = 0) or behind that of object args[2] */
    OBJECT_SPEED,     /* its walking speed (args[1] = 0) or that of its animation */
    OBJECT_COLLISION, /* the flags args[2] (enum ObjectCollision) become args[1] */
    OBJECT_TRIGGER,
    OBJECT_BOX_Y /* how far its box is moved along y */
};

enum ObjectCollision
{
    SOLID_TO_OBJS = 1,
    STOPPED_BY_OBJS = 2,
    TOUCHABLE = 4,
    STOPPED_BY_BROS = 8,
    SOLID_TO_BROS = 0x10
};

#define PATH_KEEP_Z 0x8000

EnemyState gFieldBehaviors[] = {
#include "data/script/field_script/gFieldBehaviors.inc"
};

#define FIELD_BEHAVIOR_COUNT 0x34

/* FieldObj::start_swing_move: how the last argument but one is meant; the scripts count from here */
#define MOTION_BY_SPEED 3

enum EntryFlag
{
    ENTRY_VISIBLE,
    ENTRY_ACTIVE_OFFSCREEN,
    ENTRY_TURNS_TO_BRO,
    ENTRY_COLLIDES, /* it has the collision flags of its record */
    ENTRY_SPIKED    /* jumping on it hurts */
};

enum EntryValue
{
    ENTRY_WALK_SPEED, /* ENTRY_LEADER: of the leading bro */
    ENTRY_SPRITE_MODE,
    ENTRY_TRIGGER,
    ENTRY_BOX_Y,    /* how far its box is moved along y */
    ENTRY_COLLISION /* the flags args[2] (enum ObjectCollision) become its bit 15 */
};

#define CAMERA_TARGET_LEAD 0xFF

enum EntryQuestion
{
    IS_ENTRY_VISIBLE,
    IS_ENTRY_BUSY,      /* it runs a script */
    IS_ENTRY_AT_OBJECT, /* it touches one */
    IS_ENTRY_AT_WALL,
    IS_ENTRY_AT_BRO,
    IS_ENTRY_ACTIVE
};

enum SwingAxis
{
    SWING_KEEPS_X,
    SWING_KEEPS_Y,
    SWING_KEEPS_Z
};

enum TurnObject
{
    TURN_TO_DIRECTION, /* args[1] */
    TURN_BY,           /* args[1] eighths of a turn */
    TURN_TO_OBJECT,    /* args[1], -1: the leading bro */
    TURN_ANYWHERE
};

enum BehaviorValue
{
    BEHAVIOR_PATH_COUNT,
    BEHAVIOR_ARC_POS,
    BEHAVIOR_ARC_STEP,
    BEHAVIOR_EDGE_MARGIN,
    BEHAVIOR_WAIT_STATE,
    BEHAVIOR_PATH_MODE,
    BEHAVIOR_PATH_RANDOM,
    BEHAVIOR_LINK
};

enum BehaviorValues
{
    BEHAVIOR_ANIM_SPEEDS,
    BEHAVIOR_SPEEDS,
    BEHAVIOR_WAITS,
    BEHAVIOR_HOPS_IN_CELLS,
    BEHAVIOR_HOP_HEIGHTS,
    BEHAVIOR_JUMP_SPEEDS,
    BEHAVIOR_JUMP_GRAVITIES,
    BEHAVIOR_ORBIT_RADII,
    BEHAVIOR_ORBIT_TIMES,

    BEHAVIOR_RAW_ANIM_SPEEDS, /* as they are, without fractions */
    BEHAVIOR_RAW_SPEEDS
};

#define ALL_AREAS 0x3FF /* cmd_set_enemy_defeated */

#define NO_BRO_TOUCHES 0xFF

enum ObjectProperty
{
    OBJECT_PROP_X,      /* world x, pixels */
    OBJECT_PROP_Y,      /* world y, pixels */
    OBJECT_PROP_HEIGHT, /* height plus its offset, pixels */
    OBJECT_PROP_FACING, /* one of 8 */

    OBJECT_PROP_TOUCHED_BY, /* the bro who touches it, else NO_BRO_TOUCHES */
    OBJECT_PROP_TOUCHED_INDEX,
    OBJECT_PROP_MOVE_SPEED, /* in pixels, below 1 in quarters: (n << 2) | 0x40 */

    OBJECT_PROP_SCREEN_X,
    OBJECT_PROP_SCREEN_Y,
    OBJECT_PROP_ANIM_FRAME,
    OBJECT_PROP_TABLE_VALUE,    /* bro_button_value */
    OBJECT_PROP_COLLISION_MASK, /* Room::bros_touching */
};

enum Formation
{
    BROS_PART,              /* each walks on his own */
    BROS_PART_SWITCHED,     /* and the other one leads */
    BROS_PART_SMALL_BUTTON, /* the button of the one behind shrinks */
    BROS_PART_SWITCHED_SMALL_BUTTON,
    BROS_JOIN_AT_ONCE,
    BROS_PART_HERE, /* they are apart where they stand */
    BROS_JOIN_ON_TOUCH,
    BROS_JOIN_WALKING
};

enum BrosQuestion
{
    BROS_USE_SHOT,   /* the action or a shot of it goes on */
    BROS_SHOT_FLIES, /* any */
    BROS_SPRAY_FLIES,
    BROS_SPIT_ALL_FLIES,
    BROS_SPIT_FLIES,

    BROS_IN_BARREL,
    BROS_FROM_SAVE, /* the game was just loaded; it is forgotten then */

    BROS_CAME_SURFING,
    BROS_DASHING,
    BROS_PAIR_JUMPING, /* in mid jump */
    BROS_AFTER_GAME_OVER,
    BROS_NOT_AFTER_GAME_OVER
};

enum RoomValue
{
    ROOM_VALUE_NUMBER,
    ROOM_VALUE_CAMERA_X,
    ROOM_VALUE_CAMERA_Y,
    ROOM_VALUE_WATER_SHOTS,
    ROOM_VALUE_TIMER
};

static SideScript *gSideScript;

/* ScriptTask::cmd_start_thread kind: event thread 1, else 2 */
#define START_THREAD_1_OR_2 2

/* A tile of the text layer that stays empty */
#define TEXT_BLANK_TILE 0x180

#define NO_TEXT_TILES (TEXT_BLANK_TILE << 16 | TEXT_BLANK_TILE)

enum RoomDisplay
{
    DISPLAY_BATTLE_TRANSITION, /* the one before a battle */
    DISPLAY_WAVES,             /* of the map */
    DISPLAY_NO_WAVES
};

enum PairControl
{
    PAIR_READY_SURF = 5,
    PAIR_START_SURF,
    PAIR_END_SURF,
    PAIR_SURF_INTO_WHIRLPOOL,
    PAIR_HAMMER_COLOR,
    PAIR_END_TOOL,
    PAIR_STOP_SURF
};

#define SCRIPT_SAVE_MENU -32

enum FadeControl
{
    FADE_GO_ON,
    FADE_GO_BACK, /* in the other direction */
    FADE_ON_HOLD
};

enum ScreenFade
{
    SCREEN_FROM_BLACK,
    SCREEN_TO_BLACK,
    SCREEN_FROM_WHITE,
    SCREEN_TO_WHITE,
    SCREEN_CIRCLE_OPENS, /* around the first bro */
    SCREEN_CIRCLE_CLOSES
};

enum MovePoint
{
    MOVE_POINT_START = 0,
    MOVE_POINT_IN_TILES = 1,
    MOVE_POINT_DEST = 2
};

enum TweenControl
{
    TWEEN_END_SCALE_X = 2,
    TWEEN_WAIT_SCALE_X,
    TWEEN_END_SCALE_Y,
    TWEEN_WAIT_SCALE_Y,
    TWEEN_END_SCALE,
    TWEEN_WAIT_SCALE,
    TWEEN_END_ROTATION = 16,
    TWEEN_WAIT_ROTATION
};

enum PaletteAnimControl
{
    PALETTE_ANIM_END,
    PALETTE_ANIM_STOP, /* for a while */
    PALETTE_ANIM_GO_ON
};

enum JumpCmd
{
    JUMP_AT_SPEED,
    JUMP_TO_HEIGHT,
    JUMP_SET_GRAVITY,
    JUMP_END
};

enum ObjectOrRoomFlag
{
    OBJECT_ONLY_MEETS_BOARDS,
    ROOM_NO_COMBOS,
    ROOM_UNUSED_SETTING,
    ROOM_SYNC_STAYS
};

enum KeyBlockScope
{
    BLOCK_FOR_ALL,
    BLOCK_UNTIL_THREAD_ENDS
};

enum BlockUse
{
    BLOCK_USE_UP,
    BLOCK_REFILL
};

enum SpinControl
{
    SPIN_ONTO_PEG,
    SPIN_WAIT_PEG, /* until it is over */
    SPIN_INTO_WHIRLWIND,
    SPIN_WAIT_WHIRLWIND
};

enum GameEnd
{
    END_WITH_GAME_OVER,
    END_WITH_ENDING
};

/* ScriptTask::cmd_change_room, cmd_change_room_cells */
#define ROOM_WALK_IN        1 /* the bros come in from the edge */
#define ROOM_LONE_BRO_STAYS 2 /* a bro who is on his own stays where he is */

/* ScriptTask::cmd_fade_palettes */
#define FADE_PALETTES_OUT   1
#define FADE_PALETTES_WHITE 2 /* else black */

/* FIELD_CMD_START_BATTLE: the enemy is still there after it, and the game goes on */
#define BATTLE_STAYS_AFTER_WIN    1
#define BATTLE_STAYS_AFTER_FLIGHT 2
#define BATTLE_MAY_LOSE           4

/* ScriptTask::cmd_set_wander_area, besides IN_TILES */
#define WANDER_FROM_HERE 2

#define NO_LEADER 0xFF /* ScriptTask::cmd_set_leader: the player loses control */
#define SAME_ANIM 0xFF

/* One frame of the room's objects: first the script of each, then what moves it: its script, its behavior
 * or the camera the script waits for. */
void ScriptTask::update_objects()
{
    s16 i;
    ScriptThread *thread;
    FieldObj **entry;
    Room *room = (Room *)parent;
    s16 count = room->entryCount;

    /* first the scripts */
    for (i = 0, entry = room->entries; i < count; i++, entry++)
    {
        FieldObj *obj = *entry;

        if (obj->disabled)
            continue;

        /* a script that waits for something has its turn when that is over */
        thread = &obj->ai.thread;
        if (thread->flags & (SCRIPT_WAIT_SCROLL | SCRIPT_SUSPENDED | SCRIPT_WAIT_ANIM | SCRIPT_WAIT_TIMER |
                             SCRIPT_PAUSED | SCRIPT_WAIT_MOVE))
        {
            continue;
        }

        /* the script can ask which object it runs for */
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, FIELD_VAR_OBJECT, i);
        FieldObj *scripted = *entry;
        if (!(thread->flags & SCRIPT_RUNNING))
            continue;

        /* its commands, until one of them ends the frame */
        while (!next_command(scripted, thread))
        {
            s32 cmdArgs[13];

            script_fetch_command(thread, cmdArgs, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
            if (run_command(scripted, thread, cmdArgs) == 0)
                break;
        }
    }

    /* then the motion */
    for (i = ROOM->entryCount, entry = ROOM->entries; i > 0; i--, entry++)
    {
        FieldObj *moved = *entry;

        thread = &moved->ai.thread;
        moved->step_tweens();

        /* a move that its script has started */
        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_WAIT_MOTION)) &&
            !(thread->flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)))
        {
            if (!(*entry)->disabled)
                (*entry)->step_move(ROOM->entries);
        }
        else if ((thread->flags & (FIELD_SCRIPT_BEHAVE | SCRIPT_SUSPENDED | SCRIPT_PAUSED)) ==
                 FIELD_SCRIPT_BEHAVE)
        {
            /* its own behavior; an enemy whose first part is gone goes on as long as its body is there */
            Enemy *actor = (Enemy *)*entry;

            if (actor->active &&
                (!actor->disabled ||
                 (actor->type == FIELD_OBJ_ENEMY && actor->body != NULL && actor->body->active)) &&
                (actor->type != FIELD_OBJ_ENEMY || (actor->behaves && actor->afterBattle == 0)))
            {
                actor->ai.state(ROOM, actor);
            }
        }
        else if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            /* the camera that its script waits for */
            if (!(*entry)->disabled)
                ROOM->step_scroll();
        }
    }
}

/* ==========================================================================
 * Threads: waits, starting and the next command
 * ========================================================================== */

/* SCRIPT_WAIT_ANIM: once the animation has played waitTimer times the object stands again
 * (FIELD_SCRIPT_THEN_IDLE) or goes back to the one it had. */
void ScriptTask::count_anim(FieldObj *obj, ScriptThread *thread)
{
    if (obj->sprite->endMode != ANIM_HOLD_LAST)
        obj->sprite->endMode = ANIM_HOLD_LAST;

    if (obj->sprite->animDone)
    {
        if (--thread->waitTimer == 0)
        {
            if (thread->flags & FIELD_SCRIPT_THEN_IDLE)
            {
                obj->state = OBJ_STATE_STILL;
                thread->flags &= ~(FIELD_SCRIPT_THEN_IDLE | SCRIPT_WAIT_ANIM);
                return;
            }

            obj->undo_override_1();
            thread->flags ^= SCRIPT_WAIT_ANIM;
        }

        obj->sprite->endMode = ANIM_LOOP;
    }
}

/* Starts a script on a thread that is free (mode: enum ScriptPlace). */
void ScriptTask::start_on_free(FieldObj *obj, u8 mode, ScriptAddr pc)
{
    ScriptThread *thread;

    /* where the script goes: an object's thread, an event thread, the room or the side */
    switch (mode)
    {
    case PLACE_OBJECT:
        if (obj != NULL && !(obj->ai.thread.flags & SCRIPT_RUNNING))
            thread_start_script(&obj->ai.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

        break;

    case PLACE_EVENT_1:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (!(thread->flags & SCRIPT_RUNNING))
        {
            Room *room;

            /* the first event starts: the bros stopped by objects are freed, and the keys are blocked */
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

            room = (Room *)parent;
            if (room->entries[0]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~1;
                room->entries[0]->stoppedByObjs = 0;
            }

            if (room->entries[1]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~2;
                room->entries[1]->stoppedByObjs = 0;
            }

            if (!gFieldScript->keysSet)
                ROOM->block_keys(KEYS_ALL);

            break;
        }

        /* fall through */

    case PLACE_EVENT_2:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];

        /* the second event only when events may overlap */
        if (!(thread->flags & SCRIPT_RUNNING) && gFieldScript->eventsOverlap)
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

        break;

    case PLACE_ROOM:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        if (!(thread->flags & SCRIPT_RUNNING))
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

        break;

    case PLACE_SIDE:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        if (!(thread->flags & SCRIPT_RUNNING))
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

        break;

    default:
        /* the object's thread first; if it is busy: event 1, event 2 if events overlap, the side, then the
         * room */
        if (obj != NULL && !(obj->ai.thread.flags & SCRIPT_RUNNING))
        {
            thread_start_script(&obj->ai.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (!(thread->flags & SCRIPT_RUNNING))
        {
            Room *room;

            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

            room = (Room *)parent;
            if (room->entries[0]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~1;
                room->entries[0]->stoppedByObjs = 0;
            }

            if (room->entries[1]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~2;
                room->entries[1]->stoppedByObjs = 0;
            }

            if (!gFieldScript->keysSet)
                ROOM->block_keys(KEYS_ALL);

            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (!(thread->flags & SCRIPT_RUNNING) && gFieldScript->eventsOverlap)
        {
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        if (!(thread->flags & SCRIPT_RUNNING))
        {
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        if (!(thread->flags & SCRIPT_RUNNING))
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

        break;
    }
}

/* Returns 0 when the thread has a command to run. At the end of its script the caller and the object that
 * waited for it go on and the queued script starts; without one the bros and keys are free again. obj is
 * NULL for the threads of the room. */
bool ScriptTask::next_command(FieldObj *obj, ScriptThread *thread)
{
    if (thread->pc != thread->end)
        return false;

    /* a script that its caller waits for lets the caller go on */
    if (thread->flags & SCRIPT_RESUME_CALLER)
    {
        ScriptThread *caller;
        u8 id = thread->caller;

        if (id < FIELD_THREAD_OBJECT)
            caller = &gFieldScript->threads[id];
        else
            caller = &(*(ROOM->entries + (id - FIELD_THREAD_OBJECT)))->ai.thread;

        caller->flags &= ~SCRIPT_PAUSED;
        thread->flags &= ~SCRIPT_RESUME_CALLER;
    }

    /* the room's script lets go of an object it held, and the object gets its heading back */
    if (obj == NULL)
    {
        FieldScriptState *state = gFieldScript;
        u16 event = state->curThread - 1;

        if (state->heldMask & (1 << event))
        {
            state->heldMask &= ~(1 << event);
            FieldObj *held = *(ROOM->entries + state->heldObj[event]);
            held->ai.thread.flags &= ~SCRIPT_SUSPENDED;
            held->prev.heading = state->heldHeading[event];
            held->heading = state->heldHeading[event];

            if (held->turnsToBro || held->state == OBJ_STATE_TURN_WALK || held->state == OBJ_STATE_TURN_PLAY)
                held->dir = gFieldScript->heldHeading[event] >> 5;
        }
    }

    /* still waiting for something: the thread returns with no command yet */
    if (thread->flags & ~(FIELD_SCRIPT_BEHAVE | SCRIPT_WAIT_MOVE | SCRIPT_RUNNING))
        return true;

    /* a queued script starts in this thread */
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

    /* the script is over: the thread is free */
    thread->flags &= ~SCRIPT_RUNNING;
    if (obj != NULL)
        return true;

    /* the first event ends: the bros' stops by objects are updated */
    u8 cur = gFieldScript->curThread;
    if (cur == FIELD_THREAD_EVENT_1)
    {
        Room *room = (Room *)parent;

        room->entries[0]->stoppedByObjs |= ~gFieldScript->brosMarked & 1;
        room->entries[1]->stoppedByObjs |= ~gFieldScript->brosMarked >> 1 & cur;
    }

    /* the keys are blocked or given back as the event ends */
    if (!gFieldScript->keysSet)
    {
        if (gFieldScript->curThread == FIELD_THREAD_EVENT_1)
            ROOM->block_keys(0);
    }
    else if (!gFieldScript->keysForAll && gFieldScript->keysThread == gFieldScript->curThread)
    {
        ROOM->block_keys(gFieldScript->keys[0]);
        gFieldScript->keysSet = gFieldScript->keysForAll = gFieldScript->keys[0] != 0;
        gFieldScript->keysThread = 0;
    }

    return true;
}

/* ==========================================================================
 * Running the commands: the table of commands
 * ========================================================================== */

/* Runs the command the thread has read. Returns 0 when the thread waits. obj is the object whose script it
 * is. */
s8 ScriptTask::run_command(FieldObj *obj, ScriptThread *thread, s32 *args)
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

    /* scripts of objects: start, pause, wait for or stop them, and allow a second event */
    case CMD_START_SCRIPT:
        return cmd_start_object_script(obj, thread, args, gFieldScript->curThread);

    case CMD_PAUSE_SCRIPT:
        return cmd_pause_object_script(thread, args);

    case CMD_WAIT_SCRIPT:
        return cmd_wait_object_script(obj, thread, args, gFieldScript->curThread, ROOM->entryCount);

    case CMD_STOP_SCRIPT:
        return cmd_stop_object_script(thread, args);

    case CMD_ALLOW_SECOND_EVENT:
        return cmd_allow_second_event(thread, args);

    /* threads: start or stop one, branch on whether it runs */
    case CMD_START_THREAD:
        return cmd_start_thread(thread, args);

    case CMD_STOP_THREAD:
        return cmd_stop_thread(thread, args);

    case CMD_BRANCH_IF_THREAD_RUNS:
        return cmd_branch_if_thread_runs(thread, args);

    case CMD_SET_VAR_THREAD_RUNS:
        return cmd_set_var_thread_runs(thread, args, gFieldScript->vars);

    /* the object walks, is placed and plays animations; the OTHER cases do this for another object */
    case CMD_MOVE_IN_DIRECTION:
        return cmd_move_in_direction(obj, thread, args);

    case CMD_MOVE_TO:
        return cmd_move_to_entry(obj, thread, args);

    case CMD_PLACE_AT:
        return cmd_place_at_entry(obj, thread, args);

    case CMD_PLAY_ANIM:
        return cmd_play_anim(obj, thread, args);

    case CMD_SHOW_ANIM:
        return cmd_show_anim(obj, thread, args);

    case CMD_OTHER_PLAY_ANIM:
        return cmd_entry_play_anim(thread, args);

    case CMD_OTHER_SHOW_ANIM:
        return cmd_entry_show_anim(thread, args);

    case CMD_OTHER_SHOW_FRAME:
        return cmd_entry_show_frame(thread, args);

    /* text boxes and speech boxes, and waiting for the text */
    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(gFieldText, thread, args);

    case CMD_SPEECH_BOX:
        return cmd_show_speech_box(thread, args);

    case CMD_TEXT_BOX:
        return cmd_text_box(gFieldText, thread, args);

    case CMD_WAIT_TEXT:
        return cmd_wait_text(gFieldText, thread, args);

    case CMD_CLOSE_TEXT:
        return cmd_close_text(gFieldText, thread, args);

    case CMD_TEXT_PAUSE:
        return cmd_text_pause(gFieldText, thread, args);

    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(gFieldText, args);

    case CMD_SCROLL_TEXT:
    {
        enum
        {
            ARG_MODE, /* see TextLayer::scroll_start */
            ARG_X,
            ARG_Y,
            ARG_SPEED_OR_TIME
        };

        gFieldText->scroll_start(args[ARG_MODE], args[ARG_X], args[ARG_Y], args[ARG_SPEED_OR_TIME]);
        break;
    }

    /* music and sound */
    case CMD_MUSIC:
        return cmd_music(thread, args);

    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(thread, args);

    case CMD_SOUND:
        return cmd_sound(thread, args);

    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(thread, args);

    /* branches on the text box and the choice; the choice can go to a variable */
    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(gFieldText, thread, args);

    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(thread, args);

    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(thread, args, gFieldScript->vars);

    /* emotes, and the timer of the screen */
    case CMD_HIDE_EMOTE:
        return cmd_hide_emote(gFieldEmotes, thread, args);

    case CMD_SHOW_EMOTE:
        return cmd_show_emote(thread, args);

    case CMD_WAIT_EMOTE:
        return cmd_wait_emote(gFieldEmotes, thread, args);

    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(thread, args);

    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(thread, args);

    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(thread, args);

    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(thread, args);

    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(thread, args, gFieldScript->vars);

    /* fades of the screen and of the palettes */
    case CMD_FADE:
        return cmd_fade_screen(thread, args);

    case CMD_FADE_PALETTES:
        return cmd_fade_palettes(thread, args);

    case CMD_FADE_PALETTES_TO_COLOR:
        return cmd_fade_palettes_to_color(thread, args);

    case CMD_WAIT_FADE:
        return cmd_wait_fade(thread);

    case CMD_CONTROL_FADE:
        return cmd_control_fade(thread, args);

    /* bros' stats, goods, variables and the keys */
    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(thread, args);

    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(thread, args);

    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(thread, args, gFieldScript->vars);

    case CMD_CHANGE_GOODS:
        return cmd_change_goods(thread, args, gFieldScript->vars);

    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(thread, args, gFieldScript->vars);

    case CMD_SET_VAR:
        return cmd_set_var(thread, args, gFieldScript->vars, gGameVars->roomFlags, NULL);

    case CMD_PRESS_KEYS:
        return cmd_press_keys(thread, args);

    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(thread, args, gFieldScript->vars);

    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(thread, args, gFieldScript->vars);

    /* branches on the keys, and the sounds of the keys */
    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(thread, args);

    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(thread, args);

    case CMD_TURN_DPAD:
        return cmd_turn_dpad(thread, args);

    case CMD_SET_KEY_SOUNDS:
        return cmd_set_key_sounds(thread, args);

    /* branches, random numbers, loops and switch */
    case CMD_BRANCH_IF:
        return cmd_branch_if(thread, args);

    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(thread, args, gFieldScript->vars);

    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(thread, args);

    case CMD_LOOP_START:
        return cmd_loop_start(thread, args);

    case CMD_SWITCH:
        return cmd_switch(thread, args);

    /* loops end, case, system and rumble */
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
        return cmd_set_var_language(thread, args, gFieldScript->vars);

    /* branches on the last script an object started, and plain branches */
    case CMD_BRANCH_IF_LAST_SCRIPT:
        return cmd_branch_if_last_script(thread, args);

    case CMD_BRANCH:
        return cmd_branch(thread, args);

    /* flags and values of objects and entries; move stops, palettes and flips */
    case FIELD_CMD_SET_OBJECT_FLAG:
        return cmd_set_object_flag((Enemy *)obj, thread, args);

    case FIELD_CMD_SET_OBJECT_VALUE:
        return cmd_set_object_value(obj, thread, args);

    case FIELD_CMD_ENTRY_SET_FLAG:
        return cmd_entry_set_flag(thread, args);

    case FIELD_CMD_ENTRY_SET_VALUE:
        return cmd_entry_set_value(thread, args);

    case FIELD_CMD_SET_MOVE_STOPS:
        return cmd_set_move_stops(obj, thread, args);

    case FIELD_CMD_SET_PALETTE_SLOT:
        return cmd_set_palette_slot(obj, thread, args);

    case FIELD_CMD_FLIP_OBJECT:
        return cmd_flip_object(obj, thread, args);

    case FIELD_CMD_SET_BOX_SIZE:
    {
        enum
        {
            ARG_BOX,
            ARG_WIDTH,
            ARG_HEIGHT,
            ARG_DEPTH
        };

        obj->set_box_size(args[ARG_BOX], args[ARG_WIDTH], args[ARG_DEPTH], args[ARG_HEIGHT]);
        break;
    }

    /* a block is used up, or can be hit again */
    case FIELD_CMD_USE_UP_BLOCK:
        return cmd_use_up_block(obj, thread, args);

    /* popups, sprite priority, palettes and states */
    case FIELD_CMD_SHOW_POPUP:
    {
        enum
        {
            ARG_ENTRY,
            ARG_COUNT,
            ARG_UNUSED,
            ARG_OFFSET /* how many pixels higher than usual */
        };

        Room *room = (Room *)parent;

        room->show_popup_above(room->entries[args[ARG_ENTRY]], args[ARG_COUNT], args[ARG_UNUSED] != 0,
                               args[ARG_OFFSET], false);
        break;
    }

    case FIELD_CMD_SET_PRIORITY:
    {
        enum
        {
            ARG_LOW,
            ARG_HIGH
        };

        obj->set_priority(args[ARG_LOW], args[ARG_HIGH]);
        break;
    }

    case FIELD_CMD_SET_AUTO_PRIORITY:
        obj->set_auto_priority();
        break;

    case FIELD_CMD_REPLACE_PALETTE:
    {
        enum
        {
            ARG_PALETTE,
            ARG_PALETTE_SLOT /* -1: any free one */
        };

        ROOM->replace_palette(0, args[ARG_PALETTE], args[ARG_PALETTE_SLOT]);
        break;
    }

    case FIELD_CMD_RESTORE_SPRITE:
        obj->undo_override_0();
        break;

    case FIELD_CMD_SET_STATE:
        obj->set_state(*args);
        break;

    /* the leading bro and the camera's target */
    case FIELD_CMD_SET_LEADER:
        return cmd_set_leader(thread, args);

    case FIELD_CMD_SET_CAMERA_TARGET:
        return cmd_set_camera_target(thread, args);

    /* sprite animations of the object and of entries, and the idle after them */
    case FIELD_CMD_PLAY_SPRITE_ANIM:
        return cmd_play_sprite_anim(obj, thread, args);

    case FIELD_CMD_SHOW_SPRITE_ANIM:
        return cmd_show_sprite_anim(obj, thread, args);

    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM:
        return cmd_entry_play_sprite_anim(thread, args);

    case FIELD_CMD_ENTRY_SHOW_SPRITE_ANIM:
        return cmd_entry_show_sprite_anim(thread, args);

    case FIELD_CMD_ENTRY_RESTORE_SPRITE:
        return cmd_entry_restore_sprite(thread, args);

    case FIELD_CMD_ENTRY_SET_STATE:
        return cmd_entry_set_state(thread, args);

    case FIELD_CMD_PLAY_ANIM_THEN_IDLE:
        return cmd_play_anim_then_idle(obj, thread, args);

    case FIELD_CMD_ENTRY_PLAY_ANIM_THEN_IDLE:
        return cmd_entry_play_anim_then_idle(thread, args);

    case FIELD_CMD_PLAY_SPRITE_ANIM_THEN_IDLE:
        return cmd_play_sprite_anim_then_idle(obj, thread, args);

    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM_THEN_IDLE:
        return cmd_entry_play_sprite_anim_then_idle(thread, args);

    /* the sprite that stands for a party member */
    case FIELD_CMD_SET_PARTY_SPRITE:
        return cmd_set_party_sprite(thread, args);

    /* the palette animations of the object and of entries */
    case FIELD_CMD_SET_PALETTE_ANIM:
        return cmd_set_palette_anim(obj, thread, args);

    case FIELD_CMD_CONTROL_PALETTE_ANIM:
        return cmd_control_palette_anim(obj, thread, args);

    case FIELD_CMD_ENTRY_SET_PALETTE_ANIM:
        return cmd_entry_set_palette_anim(thread, args);

    case FIELD_CMD_ENTRY_CONTROL_PALETTE_ANIM:
        return cmd_entry_control_palette_anim(thread, args);

    /* the keys can be blocked for the bros or for everything */
    case FIELD_CMD_BLOCK_KEYS:
        return cmd_block_keys(obj, thread, args);

    /* a branch on the answer to a question about an entry */
    case FIELD_CMD_BRANCH_IF_ENTRY:
        return cmd_branch_if_entry(thread, args);

    /* the object moves: to a place or an entry, on a circle, beside one, or jumping */
    case FIELD_CMD_MOVE_OBJECT:
        return cmd_move_object(obj, thread, args);

    case FIELD_CMD_SWING_TO_POINT:
        return cmd_swing_to_point(obj, thread, args);

    case FIELD_CMD_SWING_TO_ENTRY:
        return cmd_swing_to_entry(obj, thread, args);

    case FIELD_CMD_PLACE_AT_POINT:
        return cmd_place_at_point(obj, thread, args);

    case FIELD_CMD_MOVE_BESIDE_ENTRY:
        return cmd_move_beside_entry(obj, thread, args);

    case FIELD_CMD_JUMP:
        return cmd_jump(obj, thread, args);

    case FIELD_CMD_BRANCH_IF_JUMPING:
        return cmd_branch_if_jumping(obj, thread, args);

    case FIELD_CMD_BRANCH_IF_ENTRY_JUMPING:
        return cmd_branch_if_entry_jumping(thread, args);

    /* turning, scaling and rotating the object, and the end of its tweens */
    case FIELD_CMD_TURN_OBJECT:
        return cmd_turn_object(obj, thread, args);

    case FIELD_CMD_TWEEN_SCALE:
        return cmd_tween_scale(obj, thread, args);

    case FIELD_CMD_TWEEN_ROTATION:
        return cmd_tween_rotation(obj, thread, args);

    case FIELD_CMD_CONTROL_TWEENS:
        return cmd_control_tweens(obj, thread, args);

    /* the enemy's wandering, its path and its behavior */
    case FIELD_CMD_SET_WANDER_AREA:
        return cmd_set_wander_area(obj, thread, args);

    case FIELD_CMD_SET_PATH_POINT:
        return cmd_set_path_point(obj, thread, args);

    case FIELD_CMD_SET_WANDER_LENGTHS:
        return cmd_set_wander_lengths(obj, thread, args);

    case FIELD_CMD_SET_ORBIT_SECTORS:
        return cmd_set_orbit_sectors((Enemy *)obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOR_VALUE:
        return cmd_set_behavior_value(obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOR_VALUES:
        return cmd_set_behavior_values((Enemy *)obj, thread, args);

    case FIELD_CMD_SET_MOVE_POINTS:
        return cmd_set_move_points(obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOR:
        return cmd_set_behavior(obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOR_AND_SENSOR:
        return cmd_set_behavior_and_sensor((Enemy *)obj, thread, args);

    /* the bros are taken to another room, or to a place in cells */
    case FIELD_CMD_CHANGE_ROOM_CELLS:
        return cmd_change_room_cells(thread, args);

    case FIELD_CMD_CHANGE_ROOM:
        return cmd_change_room(thread, args);

    /* the camera: scrolls, follows, and the speeds of its layers */
    case FIELD_CMD_SCROLL_CAMERA:
        return cmd_scroll_camera(thread, args);

    case FIELD_CMD_SCROLL_TO_ENTRY:
        return cmd_scroll_to_entry(thread, args);

    case FIELD_CMD_SET_LAYER_SPEEDS:
        return cmd_set_layer_speeds(thread, args);

    case FIELD_CMD_SCROLL_TO_LEADER:
        return cmd_scroll_to_leader(thread, args);

    /* background motions, and waiting for them */
    case FIELD_CMD_START_MOTION:
        return cmd_start_motion(obj, thread, args);

    case FIELD_CMD_WAIT_MOTION:
        return cmd_wait_motion(obj, thread);

    /* the map: its changes and its animations */
    case FIELD_CMD_CHANGE_MAP:
        return cmd_change_map(thread, args);

    case FIELD_CMD_START_MAP_ANIMATION:
        return cmd_start_map_animation(thread, args);

    case FIELD_CMD_START_MAP_PALETTE_ANIM:
        return cmd_start_map_palette_anim(thread, args);

    case FIELD_CMD_STOP_MAP_PALETTE_ANIM:
        return cmd_stop_map_palette_anim(thread, args);

    /* the shake of the screen */
    case FIELD_CMD_START_SHAKE:
        return cmd_start_shake(thread, args);

    case FIELD_CMD_STOP_SHAKE:
        return cmd_stop_shake(thread, args);

    case FIELD_CMD_WAIT_SHAKE:
        return cmd_wait_shake(thread, args);

    /* a change of the map is marked as made or not */
    case FIELD_CMD_SET_MAP_CHANGE_FLAG:
        return cmd_set_map_change_flag(thread, args);

    case FIELD_CMD_SET_CAMERA_CENTERED:
        return cmd_set_camera_centered(thread, args);

    /* a battle, a minigame, the map, a menu, the shop or the end of the game */
    case FIELD_CMD_START_BATTLE:
    {
        enum
        {
            ARG_BATTLE,
            ARG_ENTRY, /* the enemy; SCRIPT_OWN_OBJECT: the one the event was started for */
            ARG_START, /* enum BattleStart */
            ARG_BACKGROUND,
            ARG_MUSIC,
            ARG_FLAGS, /* BATTLE_STAYS_*, BATTLE_MAY_LOSE */
            ARG_BRO
        };

        Room *room = (Room *)parent;
        u32 id = args[ARG_BATTLE];
        u8 index;

        if (args[ARG_ENTRY] != SCRIPT_OWN_OBJECT)
            index = args[ARG_ENTRY];
        else
            index = gFieldScript->vars[FIELD_VAR_START_ARG - 16];

        room->set_battle(id, index, 0, args[ARG_START], args[ARG_BACKGROUND], args[ARG_MUSIC],
                         args[ARG_FLAGS] & BATTLE_STAYS_AFTER_WIN, (args[ARG_FLAGS] >> 1) & 1,
                         (args[ARG_FLAGS] >> 2) & 1, args[ARG_BRO]);
        return 0;
    }

    case FIELD_CMD_START_MINIGAME:
        ROOM->request_minigame(*args);
        return 0;

    case FIELD_CMD_OPEN_MAP:
        ROOM->request_map();
        return 0;

    case FIELD_CMD_OPEN_MENU:
        return cmd_open_menu(thread, args);

    case FIELD_CMD_END_GAME:
        return cmd_end_game(thread, args);

    case FIELD_CMD_BRANCH_IF_INVENTORY_EMPTY:
        return cmd_branch_if_inventory_empty(thread, args);

    case FIELD_CMD_OPEN_SHOP:
    {
        enum
        {
            ARG_BUYING,
            ARG_SHOP
        };

        ROOM->request_shop(args[ARG_BUYING], args[ARG_SHOP]);
        return 0;
    }

    /* the leader may be switched; the bros form up, pair up and wait for each other */
    case FIELD_CMD_ALLOW_SWITCH:
        return cmd_allow_switch(thread, args);

    case FIELD_CMD_BROS_FORMATION:
        return cmd_bros_formation(thread, args);

    case FIELD_CMD_WAIT_BROS_TOGETHER:
        return cmd_wait_bros_together(thread, args);

    case FIELD_CMD_CONTROL_SPIN:
        return cmd_control_spin(thread, args);

    case FIELD_CMD_CONTROL_PAIR:
        return cmd_control_pair(thread, args);

    case FIELD_CMD_SET_PAIR_MOVE:
        return cmd_set_pair_move(thread, args);

    case FIELD_CMD_BRANCH_IF_BROS_ALIAS:
    case FIELD_CMD_BRANCH_IF_BROS:
        return cmd_branch_if_bros(thread, args);

    /* room display, and the room's transitions */
    case FIELD_CMD_ROOM_DISPLAY:
        return cmd_room_display(thread, args);

    case FIELD_CMD_WAIT_ROOM_TRANSITION:
        return cmd_wait_room_transition(thread);

    /* defeated enemies, the bros' buttons and pair moves */
    case FIELD_CMD_SET_ENEMY_DEFEATED:
        return cmd_set_enemy_defeated(thread, args);

    case FIELD_CMD_SELECT_BUTTON:
    {
        enum
        {
            ARG_BRO,
            ARG_ACTION
        };

        ROOM->bro_select_button(args[ARG_BRO], args[ARG_ACTION]);
        break;
    }

    case FIELD_CMD_FORCE_ICONS:
        ROOM->iconsForce = *args;
        break;

    case FIELD_CMD_END_PAIR_MOVE:
        ROOM->bros_end_pair_move(*args, 0);
        break;

    case FIELD_CMD_END_PAIR_MOVE_UNSTUCK:
        ROOM->bros_end_pair_move_unstuck(*args);
        break;

    case FIELD_CMD_WAIT_BROS_ACTION:
        return cmd_wait_bros_action(thread);

    case FIELD_CMD_SET_OBJECT_OR_ROOM_FLAG:
        return cmd_set_object_or_room_flag(thread, args);

    case FIELD_CMD_REVIVE_ENEMIES:
        return cmd_revive_enemies(thread, args);

    /* the blend of the layers: the weights, and which layers blend */
    case FIELD_CMD_SET_BLEND_WEIGHTS:
    {
        enum
        {
            ARG_TOP,
            ARG_BOTTOM
        };

        REG_BUF_BLDALPHA = (args[ARG_BOTTOM] << 8) | args[ARG_TOP];
        return 1;
    }

    case FIELD_CMD_SET_BLEND_LAYERS:
    {
        enum
        {
            ARG_TOP,
            ARG_BOTTOM
        };

        u32 bld = (args[ARG_BOTTOM] << 8) | args[ARG_TOP];

        if (args[ARG_BOTTOM] != 16 && args[ARG_TOP] != 16)
            bld |= BLDCNT_EFFECT_BLEND;
        REG_BUF_BLDCNT = bld;
        break;
    }

    /* variables: the room's values, object properties, directions, map cells and keys */
    case FIELD_CMD_SET_VAR_ROOM_VALUE:
        return cmd_set_var_room_value(thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_OBJECT_PROPERTY:
        return cmd_set_var_object_property(thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_DIRECTION:
        return cmd_set_var_direction(thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_MAP_CELL:
        return cmd_set_var_map_cell(thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_CONTACT_KEYS:
        return cmd_set_var_contact_keys(thread, args, gFieldScript->vars);

    /* watches: what they watch, their boxes, and when they start and stop */
    case FIELD_CMD_SET_WATCH_OBJECT:
        return cmd_set_watch_object(thread, args);

    case FIELD_CMD_SET_WATCH_RECT:
        return cmd_set_watch_rect(thread, args);

    case FIELD_CMD_SET_WATCH_BOX:
        return cmd_set_watch_box(thread, args);

    case FIELD_CMD_START_WATCH:
        return cmd_start_watch(obj, thread, args);

    case FIELD_CMD_STOP_WATCH:
        return cmd_stop_watch(obj, thread, args);

    case FIELD_CMD_BRANCH_IF_CONDITION:
        return cmd_branch_if_condition(obj, thread, args);
    }

    return 1;
}

/* Ends what a thread was waiting for. */
static void script_stop_waited_for(ScriptThread *other, FieldObj *obj)
{
    if (other->flags & SCRIPT_WAIT_MOVE)
        obj->end_move();
    if (other->flags & SCRIPT_WAIT_MOTION)
        obj->end_jump();
    if (other->flags & SCRIPT_WAIT_ANIM)
        obj->undo_override_0();
}

/* ==========================================================================
 * Starting and stopping scripts of objects and threads
 * ========================================================================== */

/* Starts a script on object ARG_ENTRY. */
s8 ScriptTask::cmd_start_object_script(FieldObj *own, ScriptThread *thread, s32 *args, u8 caller)
{
    enum
    {
        ARG_START, /* enum ScriptStart */
        ARG_ENTRY,
        ARG_PC_OR_END /* the script's address, or the end of the one that follows here */
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);
    ScriptThread *other = &obj->ai.thread;
    u32 flags = SCRIPT_RUNNING;
    u8 idle;

    /* when an object starts the script, the object is the caller */
    if (own != NULL)
        caller = own->index + FIELD_THREAD_OBJECT;

    /* with START_AND_WAIT this thread waits until the other script is over */
    if (args[ARG_START] & START_AND_WAIT)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }

    /* here or at an address; a queued script waits until the object is idle */
    switch (args[ARG_START])
    {
    case START_HERE:
    case START_HERE | START_AND_WAIT:
        /* what the object's thread was waiting for is ended first */
        script_stop_waited_for(other, obj);
        thread_start_script(other, thread->pc, args[ARG_PC_OR_END], flags, caller);
        thread->pc = args[ARG_PC_OR_END];
        break;

    case START_AT_ADDRESS:
    case START_AT_ADDRESS | START_AND_WAIT:
        script_stop_waited_for(other, obj);
        thread_start_script(other, args[ARG_PC_OR_END], 0, flags, caller);
        break;

    case START_QUEUED:
    case START_QUEUED | START_AND_WAIT:
        idle = !(other->flags & SCRIPT_RUNNING);
        if (idle)
        {
            script_stop_waited_for(other, obj);
            thread_start_script(other, thread->pc, args[ARG_PC_OR_END], flags, caller);
        }
        else
        {
            thread_queue_script(other, thread->pc, args[ARG_PC_OR_END], flags, caller);
        }

        thread->pc = args[ARG_PC_OR_END];
        break;

    case START_QUEUED | START_AT_ADDRESS:
    case START_QUEUED | START_AT_ADDRESS | START_AND_WAIT:
        idle = !(other->flags & SCRIPT_RUNNING);
        if (idle)
        {
            script_stop_waited_for(other, obj);
            thread_start_script(other, args[ARG_PC_OR_END], 0, flags, caller);
        }
        else
        {
            thread_queue_script(other, args[ARG_PC_OR_END], 0, flags, caller);
        }

        break;
    }

    return !(thread->flags & SCRIPT_PAUSED);
}

/* Starts script args[1] in a thread (args[0]: enum ScriptPlace). If the first event thread is busy, it is the
 * second one. */
s8 ScriptTask::cmd_start_thread(ScriptThread *unused, s32 *args)
{
    s32 kind = *args++;
    ScriptThread *thread;
    ScriptThread *second;

    /* the room and the side have a thread each; the events share two */
    switch (kind)
    {
    case PLACE_ROOM:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        thread_start_script(thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_SIDE:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        thread_start_script(thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_EVENT_1:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (!(thread->flags & SCRIPT_RUNNING))
        {
            thread_start_script(thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);

            Room *room = (Room *)parent;
            if (room->entries[0]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~1;
                room->entries[0]->stoppedByObjs = 0;
            }

            if (room->entries[1]->stoppedByObjs)
            {
                gFieldScript->brosMarked &= ~2;
                room->entries[1]->stoppedByObjs = 0;
            }

            if (!gFieldScript->keysSet)
                ROOM->block_keys(KEYS_ALL);

            break;
        }

        /* fall through */

    case PLACE_EVENT_2:
        second = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (!(second->flags & 1) && gFieldScript->eventsOverlap)
            thread_start_script(second, *args, 0, SCRIPT_RUNNING, NO_CALLER);

        break;
    }

    return 1;
}

/* Ends the script of thread args[0] (enum ScriptPlace) and those it has started. Objects it has started
 * a script on no longer tell it when they are done. */
s8 ScriptTask::cmd_stop_thread(ScriptThread *thread, s32 *args)
{
    u8 id;
    s16 i;

    /* the thread to stop: the room's, the side's, or one of the two events */
    switch (*args)
    {
    case PLACE_ROOM:
        id = FIELD_THREAD_ROOM;
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        break;

    case PLACE_SIDE:
        id = FIELD_THREAD_SIDE;
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        break;

    case PLACE_EVENT_1:
        id = FIELD_THREAD_EVENT_1;
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        break;

    case PLACE_EVENT_2:
        id = FIELD_THREAD_EVENT_2;
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        break;
    }

    /* the script ends at the place it has reached */
    thread->end = thread->pc;
    thread->flags = SCRIPT_RUNNING;
    ScriptThread *other = gFieldScript->threads;

    /* the scripts that it started end at their place too */
    for (i = 4; i > 0; i--)
    {
        if (other->caller == id && other->end != 0)
            other->end = other->pc;

        other++;
    }

    /* the objects it started a script on no longer wait for it */
    Room *room = (Room *)parent;

    i = room->entryCount;
    FieldObj **entries = room->entries;
    for (; i > 0; i--, entries++)
    {
        other = &(*entries)->ai.thread;
        if (other->caller == id)
        {
            other->caller = NO_CALLER;
            other->flags &= ~SCRIPT_RESUME_CALLER;
        }
    }

    return 1;
}

/* Sets a flag (args[0]: enum ObjectFlag) of the object to args[1]. */
s8 ScriptTask::cmd_set_object_flag(Enemy *obj, ScriptThread *thread, s32 *args)
{
    /* the flag: visibility, collisions, depth, the sprite mode and more */
    switch (*args++)
    {
    case OBJECT_FLAG_ACTIVE_AND_VISIBLE:
        obj->set_active(*args);

        /* fall through */

    case OBJECT_FLAG_VISIBLE:
        obj->set_visible(*args);
        break;

    case OBJECT_FLAG_STOPPED_BY_TILES:
        obj->stoppedByTiles = *args;
        break;

    case OBJECT_FLAG_DEPTH:
        switch (*args)
        {
        case OBJECT_DEPTH_USUAL:
            obj->depthLayer = DEPTH_LAYER_USUAL;
            break;
        case OBJECT_DEPTH_FRONT:
            obj->set_depth_layer(NULL, 0);
            break;
        case OBJECT_DEPTH_BACK:
            obj->set_depth_layer(NULL, 1);
            break;
        }

        break;

    case OBJECT_FLAG_RECORD_COLLISION:
    {
        u8 *table = *(gRoomObjLists + ROOM->objList);
        const ObjDef *def = (const ObjDef *)(table - ((table[7] << 8) | table[6])) + obj->index;

        /* As the object's record in the room's list says, or all off. What a script has set for the bros stays. */
        if (obj->index <= 1)
        {
            gFieldScript->brosMarked |= 1 << obj->index;
            obj->solidToBros = 0;
            obj->stoppedByBros = 0;
            obj->touchable = 0;
        }
        else
        {
            obj->solidToBros = *args ? (def->flags[0] >> 5) & 1 : 0;
            obj->stoppedByBros = *args ? (def->flags[0] >> 6) & 1 : 0;
            obj->touchable = *args ? (def->flags[0] >> 7) & 1 : 0;
        }

        /* the collisions with other objects come from the record, too */
        obj->stoppedByObjs = *args ? def->flags[1] & 1 : 0;
        obj->solidToObjs = *args ? (def->flags[1] >> 1) & 1 : 0;
        break;
    }

    /* all collisions at once: with the bros and with the other objects */
    case OBJECT_FLAG_ALL_COLLISION:
        if (obj->index <= 1)
            gFieldScript->brosMarked |= 1 << obj->index;

        obj->stoppedByBros = *args;
        obj->touchable = *args;
        obj->stoppedByObjs = *args;
        obj->solidToObjs = *args;
        break;

    case OBJECT_FLAG_INTERACTS:
        obj->interacts = *args;
        break;

    case OBJECT_FLAG_FOLLOWS_FLOOR:
        obj->followsFloor = *args;
        break;

    case OBJECT_FLAG_AIRBORNE:
        obj->airborne = *args;
        break;

    case OBJECT_FLAG_HAS_SHADOW:
        obj->hasShadow = *args;
        break;

    case OBJECT_FLAG_ACTIVE_OFFSCREEN:
        obj->activeOffscreen = *args;
        break;

    case OBJECT_FLAG_ACTIVE:
        obj->set_active(*args);
        break;

    case OBJECT_FLAG_SPRITE_MODE:
        obj->sprite->objMode = *args;
        break;

    case OBJECT_FLAG_CLIMBS_IN_AIR:
        obj->climbsInAir = *args;
        break;

    case OBJECT_FLAG_SOLID_TO_BROS_SAVED:
        obj->savedSolidToBros = *args;
        break;

    case OBJECT_FLAG_TURNS_TO_BRO:
        obj->turnsToBro = *args;
        break;

    case OBJECT_FLAG_BLOCKED_BY_OPEN_TOP:
        obj->blockedByOpenTop = *args;
        break;

    case OBJECT_FLAG_ALWAYS_ON_SCREEN:
        obj->alwaysOnScreen = *args;
        break;

    case OBJECT_FLAG_SPIKED:
        if (*args)
            obj->spiked |= 1;
        else
            obj->spiked &= ~1;

        break;
    }

    return 1;
}

/* ==========================================================================
 * Values and flags of objects and entries
 * ========================================================================== */

/* Sets a value of the object. */
s8 ScriptTask::cmd_set_object_value(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_KIND, /* enum ObjectValue */
        ARG_VALUE,
        ARG_OPERAND
    };

    s32 operand = args[ARG_OPERAND];

    /* args moves on past what is read: *args is the value, and the speed behind its kind */
    switch (*args++)
    {
    case OBJECT_DEPTH:
        obj->set_depth_layer(*(ROOM->entries + operand), *args);
        break;

    case OBJECT_SPEED:
        /* an animation speed when the flag is set, else a walk speed */
        if (*args++ != 0)
        {
            if (*args & ARG_FRACTION)
                obj->set_anim_speed(*args & ARG_FRACTION_MASK);
            else
                obj->set_anim_speed(*args << 4);
        }
        else
        {
            if (*args & ARG_FRACTION)
                obj->set_move_speed((*args & ARG_FRACTION_MASK) << 4);
            else
                obj->set_move_speed(*args * ONE_PIXEL);
        }

        break;

    case OBJECT_COLLISION:
        if (obj->index <= 1)
            gFieldScript->brosMarked |= 1 << obj->index;

        /* the bits of the operand say which collisions change */
        if ((operand >> 4) & 1)
            obj->solidToBros = *args;
        if ((operand >> 3) & 1)
            obj->stoppedByBros = *args;
        if ((operand >> 2) & 1)
            obj->touchable = *args;

        if ((operand >> 1) & 1)
            obj->stoppedByObjs = *args;
        if (operand & 1)
            obj->solidToObjs = *args;

        break;

    case OBJECT_TRIGGER:
        obj->trigger = operand;
        break;

    case OBJECT_BOX_Y:
        obj->boxOfsY = operand;
        break;
    }

    return 1;
}

/* Sets a flag (args[1]: enum EntryFlag) of object args[0]. */
s8 ScriptTask::cmd_entry_set_flag(ScriptThread *thread, s32 *args)
{
    Enemy *obj = (Enemy *)*(ROOM->entries + *args++);

    /* the flag: visibility, turning to the bro, collisions, spikes */
    switch (*args++)
    {
    case ENTRY_VISIBLE:
        obj->set_visible(*args);
        break;

    case ENTRY_ACTIVE_OFFSCREEN:
        obj->activeOffscreen = *args;
        break;

    case ENTRY_TURNS_TO_BRO:
        obj->turnsToBro = *args;
        break;

    case ENTRY_COLLIDES:
    {
        u8 *table = *(gRoomObjLists + ROOM->objList);
        const ObjDef *def = (const ObjDef *)(table - ((table[7] << 8) | table[6])) + obj->index;

        /* As the object's record in the room's list says, or all off. What a script has set for the bros stays. */
        if (obj->index <= 1)
        {
            gFieldScript->brosMarked |= 1 << obj->index;
            obj->solidToBros = 0;
            obj->stoppedByBros = 0;
            obj->touchable = 0;
        }
        else
        {
            obj->solidToBros = *args ? (def->flags[0] >> 5) & 1 : 0;
            obj->stoppedByBros = *args ? (def->flags[0] >> 6) & 1 : 0;
            obj->touchable = *args ? (def->flags[0] >> 7) & 1 : 0;
        }

        obj->stoppedByObjs = *args ? def->flags[1] & 1 : 0;
        obj->solidToObjs = *args ? (def->flags[1] >> 1) & 1 : 0;
        break;
    }

    case ENTRY_SPIKED:
        if (*args)
            obj->spiked |= 1;
        else
            obj->spiked &= ~1;

        break;
    }

    return 1;
}

/* Sets a value (args[0]: enum EntryValue) of object args[1]. */
s8 ScriptTask::cmd_entry_set_value(ScriptThread *thread, s32 *args)
{
    FieldObj *obj;

    /* the arguments after the kind */
    enum
    {
        ARG_ENTRY,
        ARG_VALUE
    };

    /* the value: walk speed, sprite mode, trigger, box height or collisions */
    switch (*args++)
    {
    case ENTRY_WALK_SPEED:
        /* ENTRY_LEADER in the entry picks the leading bro */
        if (args[ARG_ENTRY] & ENTRY_LEADER)
            obj = *(ROOM->entries + ROOM->leader);
        else
            obj = *(ROOM->entries + args[ARG_ENTRY]);

        if (args[ARG_VALUE] & ARG_FRACTION)
            obj->set_move_speed((args[ARG_VALUE] & ARG_FRACTION_MASK) << 4);
        else
            obj->set_move_speed(args[ARG_VALUE] * ONE_PIXEL);

        break;

    case ENTRY_SPRITE_MODE:
        obj = *(ROOM->entries + *args++);
        obj->sprite->objMode = *args;
        break;

    case ENTRY_TRIGGER:
        obj = *(ROOM->entries + *args++);
        obj->trigger = *args;
        break;

    case ENTRY_BOX_Y:
        obj = *(ROOM->entries + *args++);
        obj->boxOfsY = *args;
        break;

    case ENTRY_COLLISION:
        obj = *(ROOM->entries + *args++);
        u32 on = (*args >> 15) & 1;
        if (obj->index <= 1)
            gFieldScript->brosMarked |= 1 << obj->index;

        if ((*args >> 4) & 1)
            obj->solidToBros = on;
        if ((*args >> 3) & 1)
            obj->stoppedByBros = on;
        if ((*args >> 2) & 1)
            obj->touchable = on;

        if ((*args >> 1) & 1)
            obj->stoppedByObjs = on;
        if (*args & 1)
            obj->solidToObjs = on;

        break;
    }

    return 1;
}

/* ==========================================================================
 * Camera targets and sprite animations of objects
 * ========================================================================== */

/* The camera follows object ARG_ENTRY, or with CAMERA_TARGET_LEAD the leading bro if ARG_FOLLOW says so. */
s8 ScriptTask::cmd_set_camera_target(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_FOLLOW
    };

    u32 target = args[ARG_ENTRY];

    if (target != CAMERA_TARGET_LEAD)
    {
        ROOM->cameraTarget = target;
        ROOM->camera_start_following();
    }
    else
    {
        u32 leadIndex = ROOM->leader;

        ROOM->cameraTarget = leadIndex;
        Room *room = (Room *)parent;
        u32 follow = args[ARG_FOLLOW];
        room->cameraFollows = follow;
    }

    if (ROOM->cameraFollows)
        ROOM->camera_jump_to_entry(ROOM->cameraTarget, 0);

    gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = ROOM->cameraTarget;
    return 1;
}

/* Object ARG_ENTRY holds frame ARG_FRAME of its animation; ARG_FLIP mirrors it. */
s8 ScriptTask::cmd_entry_show_frame(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_FRAME,
        ARG_FLIP
    };

    u32 index = args[ARG_ENTRY];
    Room *room = (Room *)parent;
    FieldObj *obj = *(room->entries + index);

    obj->set_state(OBJ_STATE_STILL);
    sprite_set_anim(obj->sprite, obj->sprite->anim, args[ARG_FRAME], NULL, 0);
    obj->kindSaved0 = 0;
    obj->hasAnim0 = 0;
    obj->sprite->endMode = ANIM_LOOP;
    obj->sprite->flipX ^= args[ARG_FLIP];
    return 1;
}

/* The object plays an animation of another sprite of its table and then stands again. */
u32 ScriptTask::cmd_play_sprite_anim_then_idle(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE, /* number in the object's table */
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES /* how often it plays while the script waits; 0: the script goes on at once */
    };

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[ARG_TIMES]);

    if (args[ARG_TIMES] != 0)
    {
        obj->savedKind1 = obj->spriteKind;
        obj->kindSaved1 = 1;
    }

    obj->override_table_sprite(args[ARG_SPRITE]);
    obj->set_dir_anim(args[ARG_ANIM], 0);
    thread->flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* The same for another object. */
u32 ScriptTask::cmd_entry_play_sprite_anim_then_idle(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_SPRITE, /* number in the object's table */
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES /* how often it plays while the script waits; 0: the script goes on at once */
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(0);

    if (args[ARG_TIMES] != 0)
    {
        obj->savedKind1 = obj->spriteKind;
        obj->kindSaved1 = 1;
    }

    obj->override_table_sprite(args[ARG_SPRITE]);
    obj->set_dir_anim(args[ARG_ANIM], 0);
    obj->ai.thread.flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* Sets which sprite, animation and frame stand for party member args[0]: sprite args[1] of the room's list,
 * args[2..5] are the animation, frame, whether the menus show his other face, and mirrored. */
s8 ScriptTask::cmd_set_party_sprite(ScriptThread *thread, s32 *args)
{
    u8 flipped;
    PartySpriteRec *rec = &gPartySpriteRecs[*args++];
    u16 objList = ROOM->objList;
    u8 *block = *(gRoomObjLists + objList);
    u16 *spriteIds = (u16 *)(block - ((block[3] << 8) | block[2]));
    u32 entry = *args++;

    rec->spriteId = spriteIds[entry];
    u8 anim = *args++;
    sprite_dir_anim((rec->spriteId >> 12) - 1, rec->spriteId & 0xFFF, anim, &anim, &flipped);

    rec->anim = anim;
    rec->frame = *args++;
    rec->otherFace = *args++;
    rec->flipped = *args ^ flipped;
    rec->upsideDown = 0;
    return 1;
}

/* The keys in ARG_KEYS do nothing (0: all work again), for everything or until this thread ends. */
s8 ScriptTask::cmd_block_keys(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_KEYS,
        ARG_SCOPE /* enum KeyBlockScope */
    };

    u32 slot = args[ARG_SCOPE];

    gFieldScript->keys[slot] = args[ARG_KEYS];

    if (args[ARG_KEYS] != 0)
    {
        ROOM->block_keys(args[ARG_KEYS]);

        if (slot == BLOCK_UNTIL_THREAD_ENDS)
        {
            if (obj != NULL)
                gFieldScript->keysThread = obj->index + FIELD_THREAD_OBJECT;
            else
                gFieldScript->keysThread = gFieldScript->curThread;
        }

        gFieldScript->keysForAll = slot == BLOCK_FOR_ALL;
        gFieldScript->keysSet = 1;
    }
    else
    {
        ROOM->block_keys(gFieldScript->keys[0]);
        gFieldScript->keysSet = gFieldScript->keys[0] != 0;
        gFieldScript->keysThread = gFieldScript->keys[0] != 0;
    }

    return 1;
}

/* Jumps to args[2] if the answer to question args[1] >> 1 (enum EntryQuestion) about object args[0] is bit
 * 0 of it. */
s8 ScriptTask::cmd_branch_if_entry(ScriptThread *thread, s32 *args)
{
    u8 passed;
    u32 index = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_QUESTION,
        ARG_PC
    };

    FieldObj *obj = *(ROOM->entries + index);
    ScriptThread *objThread = &obj->ai.thread;

    switch (args[ARG_QUESTION] >> 1)
    {
    case IS_ENTRY_VISIBLE:
        passed = (args[ARG_QUESTION] & 1) == obj->visible;
        break;

    /* busy: its own script is running */
    case IS_ENTRY_BUSY:
        passed = (objThread->flags & SCRIPT_RUNNING) ? args[ARG_QUESTION] & 1 : !(args[ARG_QUESTION] & 1);
        break;

    case IS_ENTRY_AT_OBJECT:
        passed = (obj->objSides | obj->objContact) ? args[ARG_QUESTION] & 1 : !(args[ARG_QUESTION] & 1);
        break;

    case IS_ENTRY_AT_WALL:
        passed = (obj->tileSides & OBJ_SIDES_X) || (obj->tileSides & OBJ_SIDES_Y) ? args[ARG_QUESTION] & 1
                                                                                  : !(args[ARG_QUESTION] & 1);
        break;

    /* touching a bro: the front or the back one is in contact with the object */
    case IS_ENTRY_AT_BRO:
        passed = (ROOM->front->contactIndex == obj->index || ROOM->back->contactIndex == obj->index)
                     ? args[ARG_QUESTION] & 1
                     : !(args[ARG_QUESTION] & 1);
        break;

    case IS_ENTRY_ACTIVE:
        passed = (args[ARG_QUESTION] & 1) == obj->active;
        break;
    }

    /* the jump happens when the answer is the expected one */
    if (passed)
        thread->pc = args[ARG_PC];

    return 1;
}

/* ==========================================================================
 * Swinging, paths and behaviors of objects
 * ========================================================================== */

/* The object moves on a circle to a point and the thread waits for it. */
s8 ScriptTask::cmd_swing_to_point(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS, /* bit 0: which way round, 1: relative, 2-3: what the speed is, 4: the point is in cells */
        ARG_AXIS,  /* enum SwingAxis: the coordinate that stays */
        ARG_FIRST, /* the point on the first other axis */
        ARG_SECOND, /* and on the second */
        ARG_ANGLE,
        ARG_SPEED_OR_TIME /* 0: the object's own speed */
    };

    s32 x, y, z;
    u32 keepX, keepY, keepZ;

    if (((args[ARG_FLAGS] >> 4) & 1) != 0)
    {
        /* tiles to pixels */
        args[ARG_FIRST] <<= 4;
        args[ARG_SECOND] <<= 4;
    }

    /* the axis that stays: the two others are the point the object goes to */
    switch (args[ARG_AXIS])
    {
    case SWING_KEEPS_X:
        x = !((args[ARG_FLAGS] >> 1) & 1) ? obj->posX / ONE_PIXEL : 0;
        y = args[ARG_FIRST];
        z = args[ARG_SECOND];
        keepX = 1;
        keepY = 0;
        keepZ = 0;
        break;

    case SWING_KEEPS_Y:
        x = args[ARG_FIRST];
        y = !((args[ARG_FLAGS] >> 1) & 1) ? obj->posY / ONE_PIXEL : 0;
        z = args[ARG_SECOND];
        keepX = 0;
        keepY = 1;
        keepZ = 0;
        break;

    case SWING_KEEPS_Z:
        x = args[ARG_FIRST];
        y = args[ARG_SECOND];
        u32 flags2 = args[ARG_FLAGS];
        z = !((flags2 >> 1) & 1) ? (obj->posZ + obj->zOffset) / ONE_PIXEL : 0;
        keepX = 0;
        keepY = 0;
        keepZ = 1;
        break;
    }

    if (((args[ARG_FLAGS] >> 2) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */
        if (args[ARG_SPEED_OR_TIME] & ARG_FRACTION)
            args[ARG_SPEED_OR_TIME] = (args[ARG_SPEED_OR_TIME] & ARG_FRACTION_MASK) << 4;
        else
            args[ARG_SPEED_OR_TIME] <<= 8;

        if (args[ARG_SPEED_OR_TIME] != 0)
            obj->set_move_speed(args[ARG_SPEED_OR_TIME]);
    }

    /* the circle starts; if it did, the thread waits until the move is over */
    u8 started = obj->start_swing_move(
        ((args[ARG_FLAGS] >> 2) & 3) + MOTION_BY_SPEED, (args[ARG_FLAGS] >> 1) & 1, x, y, z,
        keepX * ONE_PIXEL, keepY * ONE_PIXEL, keepZ * ONE_PIXEL, Q8(1.0), Q8(1.0), Q8(1.0), args[ARG_ANGLE],
        args[ARG_SPEED_OR_TIME], (args[ARG_FLAGS] & 1) ? 1 : -1, -1);

    if (started != 0)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* The object moves on a circle to another object. Its speed is set to the number of that object, not to
 * ARG_SPEED_OR_TIME. */
s8 ScriptTask::cmd_swing_to_entry(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS, /* bit 0: which way round, 1-2: what the speed is */
        ARG_AXIS,  /* enum SwingAxis: the coordinate that stays */
        ARG_ENTRY,
        ARG_ANGLE,
        ARG_SPEED_OR_TIME
    };

    s32 x, y, z;
    u32 keepX, keepY, keepZ;
    FieldObj *target = *(ROOM->entries + args[ARG_ENTRY]);

    /* the axis that stays is the object's own; the two others come from the target */
    switch (args[ARG_AXIS])
    {
    case SWING_KEEPS_X:
        x = obj->posX / ONE_PIXEL;
        y = target->posY / ONE_PIXEL;
        z = (target->posZ + target->zOffset) / ONE_PIXEL;
        keepX = 1;
        keepY = 0;
        keepZ = 0;
        break;

    case SWING_KEEPS_Y:
        x = target->posX / ONE_PIXEL;
        y = obj->posY / ONE_PIXEL;
        z = (target->posZ + target->zOffset) / ONE_PIXEL;
        keepX = 0;
        keepY = 1;
        keepZ = 0;
        break;

    case SWING_KEEPS_Z:
        x = target->posX / ONE_PIXEL;
        y = target->posY / ONE_PIXEL;
        z = (obj->posZ + obj->zOffset) / ONE_PIXEL;
        keepX = 0;
        keepY = 0;
        keepZ = 1;
        break;
    }

    if (((args[ARG_FLAGS] >> 1) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */
        if (args[ARG_SPEED_OR_TIME] & ARG_FRACTION)
            args[ARG_SPEED_OR_TIME] = (args[ARG_SPEED_OR_TIME] & ARG_FRACTION_MASK) << 4;
        else
            args[ARG_SPEED_OR_TIME] <<= 8;

        /* the object's speed is the number of the target, not the speed argument */
        if (args[ARG_SPEED_OR_TIME] != 0)
            obj->set_move_speed(args[ARG_ENTRY]);
    }

    u8 started = obj->start_swing_move(((args[ARG_FLAGS] >> 1) & 3) + MOTION_BY_SPEED, 0, x, y, z,
                                       keepX * ONE_PIXEL, keepY * ONE_PIXEL, keepZ * ONE_PIXEL, Q8(1.0),
                                       Q8(1.0), Q8(1.0), args[ARG_ANGLE], args[ARG_SPEED_OR_TIME],
                                       (args[ARG_FLAGS] & 1) ? 1 : -1, args[ARG_ENTRY]);

    if (started != 0)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* The object stops and turns (args[0]: enum TurnObject). */
s8 ScriptTask::cmd_turn_object(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    u8 dir;
    FieldObj *target;

    /* a walk that the script waits for is ended first */
    if ((thread->flags & SCRIPT_WAIT_MOVE) != 0)
    {
        obj->end_move();
        thread->flags &= ~SCRIPT_WAIT_MOVE;
    }

    if ((thread->flags & SCRIPT_WAIT_MOTION) != 0)
    {
        obj->end_jump();
        thread->flags &= ~SCRIPT_WAIT_MOTION;
    }

    switch (*args++)
    {
    case TURN_TO_DIRECTION:
        dir = *args;
        break;

    case TURN_BY:
        dir = (obj->dir + *args) & 7;
        break;

    case TURN_TO_OBJECT:
        /* -1: the object turns to the leader */
        if (*args == -1)
            *args = ROOM->leader;

        target = *(ROOM->entries + *args);
        dir = direction_octant(obj->posX, obj->posY, target->posX, target->posY);
        break;

    /* anywhere: a random one of the eight directions */
    case TURN_ANYWHERE:
        dir = rand_below(8, mt19937_next());
        break;
    }

    obj->set_dir(dir);
    return 1;
}

/* Sets the area the object wanders in: left, top, right and bottom are args[1..4], args[0]: IN_TILES,
 * WANDER_FROM_HERE. */
s8 ScriptTask::cmd_set_wander_area(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    FieldObjWander *wander = &obj->ai.params.wander;
    s16 originX;
    s16 scale = (*args & 1) ? 16 : 1;
    s16 center = (*args & 1) ? 8 : 0;
    s16 originY = ((*args & 2) ? obj->posY / ONE_PIXEL : 0) + center;

    originX = center + ((*args++ & 2) ? obj->posX / ONE_PIXEL : 0);
    wander->areaLeft = originX + scale * *args++;
    wander->areaTop = originY + scale * *args++;
    wander->areaRight = originX + scale * *args++;
    wander->areaBottom = originY + scale * *args;
    return 1;
}

/* Sets a point of the path the object walks. */
s8 ScriptTask::cmd_set_path_point(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS, /* bit 0: in cells, above it 1: from the point before this one */
        ARG_POINT,
        ARG_X,
        ARG_Y,
        ARG_Z /* PATH_KEEP_Z: the object's height */
    };

    FieldObjPath *path = &obj->ai.params.path;

    /* bit 0: the numbers are in cells, which are turned into pixels */
    if ((args[ARG_FLAGS] & 1) != 0)
    {
        u32 z;

        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
        z = args[ARG_Z];
        if (z != PATH_KEEP_Z)
            z <<= 4;
        args[ARG_Z] = z;
    }

    s32 from = args[ARG_FLAGS] >> 1;
    u32 number = args[ARG_POINT];

    /* from 1: relative to the point before this one, or to the object when the number is 0 */
    if (from == 1)
    {
        if (number != 0)
        {
            s16 i = (number - 1);
            u32 z;

            args[ARG_X] += path->x[i];
            args[ARG_Y] += path->y[i];
            z = args[ARG_Z];
            if (z != PATH_KEEP_Z)
                z += path->z[i];
            args[ARG_Z] = z;
        }
        else
        {
            u32 z;

            args[ARG_X] += obj->posX / ONE_PIXEL;
            args[ARG_Y] += obj->posY / ONE_PIXEL;
            z = args[ARG_Z];
            if (z != PATH_KEEP_Z)
                z += (obj->posZ + obj->zOffset) / ONE_PIXEL;
            args[ARG_Z] = z;
        }
    }

    /* the point is stored under its number */
    s16 i = number;
    path->x[i] = args[ARG_X];
    path->y[i] = args[ARG_Y];
    path->z[i] = (args[ARG_Z] != PATH_KEEP_Z) ? args[ARG_Z] : (obj->posZ + obj->zOffset) / ONE_PIXEL;
    return 1;
}

/* How often each eighth of the circle around its goal is picked by the object, or by the body of the enemy
 * (bit 1 of args[0]). */
s8 ScriptTask::cmd_set_orbit_sectors(Enemy *obj, ScriptThread *thread, s32 *args)
{
    FieldObj *target;

    if ((*args++ & 2) != 0)
        target = obj->body;
    else
        target = obj;

    target->ai.params.orbit.sectorWeights[0] = *args++;
    target->ai.params.orbit.sectorWeights[1] = *args++;
    target->ai.params.orbit.sectorWeights[2] = *args++;
    target->ai.params.orbit.sectorWeights[3] = *args++;
    target->ai.params.orbit.sectorWeights[4] = *args++;
    target->ai.params.orbit.sectorWeights[5] = *args++;
    target->ai.params.orbit.sectorWeights[6] = *args++;
    target->ai.params.orbit.sectorWeights[7] = *args;

    return 1;
}

/* Sets one value (args[1]: enum BehaviorValue) of what the object, or the body of the enemy (args[0] != 0),
 * does on its own. */
s8 ScriptTask::cmd_set_behavior_value(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    /* the body of the enemy is used instead of the object */
    if (*args++ != 0)
        obj = ((Enemy *)obj)->body;

    switch (*args++)
    {
    case BEHAVIOR_PATH_COUNT:
        obj->ai.params.path.count = *args;
        break;
    case BEHAVIOR_ARC_POS:
        obj->arcPos = *args;
        break;
    case BEHAVIOR_ARC_STEP:
        obj->arcStep = *args;
        break;
    case BEHAVIOR_EDGE_MARGIN:
        obj->ai.params.wander.edgeMargin = *args;
        break;
    case BEHAVIOR_WAIT_STATE:
        obj->ai.params.wander.waitState = *args;
        break;
    case BEHAVIOR_PATH_MODE:
        obj->ai.params.path.mode = *args;
        break;
    case BEHAVIOR_PATH_RANDOM:
        obj->ai.params.path.random = *args;
        break;
    case BEHAVIOR_LINK:
        obj->ai.params.wander.linkIndex = *args;
        break;
    }

    return 1;
}

/* Sets four values (args[1]: enum BehaviorValues) the object, or the body of the enemy (args[0] != 0), picks
 * from at random. */
s8 ScriptTask::cmd_set_behavior_values(Enemy *obj, ScriptThread *thread, s32 *args)
{
    FieldObj *target = *args++ != 0 ? obj->body : obj;
    FieldObjWander *wander = &target->ai.params.wander;
    FieldObjOrbit *orbit = &target->ai.params.orbit;

    /* which values: speeds, waits, hops, jumps, orbit radii and times, or raw values */
    switch (*args++)
    {
    case BEHAVIOR_ANIM_SPEEDS:
        /* an animation speed: a fraction with its flag, else the number times 16 */
        if (*args & ARG_FRACTION)
            wander->animSpeed[0] = *args & ARG_FRACTION_MASK;
        else
            wander->animSpeed[0] = *args << 4;

        (args)++;

        if (*args & ARG_FRACTION)
            wander->animSpeed[1] = *args & ARG_FRACTION_MASK;
        else
            wander->animSpeed[1] = *args << 4;

        (args)++;

        if (*args & ARG_FRACTION)
            wander->animSpeed[2] = *args & ARG_FRACTION_MASK;
        else
            wander->animSpeed[2] = *args << 4;

        if (args[1] & ARG_FRACTION)
            wander->animSpeed[3] = args[1] & ARG_FRACTION_MASK;
        else
            wander->animSpeed[3] = args[1] << 4;

        break;

    case BEHAVIOR_SPEEDS:
        /* a walk speed: a fraction with its flag, else the number times 256 */
        if (*args & ARG_FRACTION)
            wander->speed[0] = (*args & ARG_FRACTION_MASK) << 4;
        else
            wander->speed[0] = *args << 8;

        (args)++;

        if (*args & ARG_FRACTION)
            wander->speed[1] = (*args & ARG_FRACTION_MASK) << 4;
        else
            wander->speed[1] = *args << 8;

        (args)++;

        if (*args & ARG_FRACTION)
            wander->speed[2] = (*args & ARG_FRACTION_MASK) << 4;
        else
            wander->speed[2] = *args << 8;

        if (args[1] & ARG_FRACTION)
            wander->speed[3] = (args[1] & ARG_FRACTION_MASK) << 4;
        else
            wander->speed[3] = args[1] << 8;

        break;

    case BEHAVIOR_WAITS:
        wander->wait[0] = *args++;
        wander->wait[1] = *args++;
        wander->wait[2] = *args++;
        wander->wait[3] = *args;
        break;

    case BEHAVIOR_HOPS_IN_CELLS:
        /* the four values, which are numbered as in the array they go to */
        args[0] <<= 4;
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;

        /* fall through */

    case BEHAVIOR_HOP_HEIGHTS:
        wander->hopHeight[0] = *args++;
        wander->hopHeight[1] = *args++;
        wander->hopHeight[2] = *args++;
        wander->hopHeight[3] = *args;
        break;

    case BEHAVIOR_JUMP_SPEEDS:
        wander->jumpSpeed[0] = *args++;
        wander->jumpSpeed[1] = *args++;
        wander->jumpSpeed[2] = *args++;
        wander->jumpSpeed[3] = *args;
        break;

    case BEHAVIOR_JUMP_GRAVITIES:
        wander->jumpGravity[0] = *args++;
        wander->jumpGravity[1] = *args++;
        wander->jumpGravity[2] = *args++;
        wander->jumpGravity[3] = *args;
        break;

    case BEHAVIOR_ORBIT_RADII:
        orbit->radii[0] = *args++;
        orbit->radii[1] = *args++;
        orbit->radii[2] = *args++;
        orbit->radii[3] = *args;
        break;

    case BEHAVIOR_ORBIT_TIMES:
        orbit->holdTimes[0] = *args++;
        orbit->holdTimes[1] = *args++;
        orbit->holdTimes[2] = *args++;
        orbit->holdTimes[3] = *args;
        break;

    /* the raw values are stored as they are, without the conversions above */
    case BEHAVIOR_RAW_ANIM_SPEEDS:
        wander->animSpeed[0] = *args++;
        wander->animSpeed[1] = *args++;
        wander->animSpeed[2] = *args++;
        wander->animSpeed[3] = *args;
        break;

    case BEHAVIOR_RAW_SPEEDS:
        wander->speed[0] = *args++;
        wander->speed[1] = *args++;
        wander->speed[2] = *args++;
        wander->speed[3] = *args;
        break;
    }

    return 1;
}

/* Starts one of the behaviors or ends the present one */
static void set_behavior(s32 *args, FieldObjAi *ai)
{
    enum
    {
        ARG_BEHAVIOR
    };

    if (args[ARG_BEHAVIOR] < FIELD_BEHAVIOR_COUNT)
    {
        ai->state = gFieldBehaviors[args[ARG_BEHAVIOR]];
        ai->thread.flags |= FIELD_SCRIPT_BEHAVE;
        ai->busy = 0;
        ai->ready = 0;
    }
    else
    {
        ai->thread.flags &= ~FIELD_SCRIPT_BEHAVE;
    }
}

s8 ScriptTask::cmd_set_behavior(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BEHAVIOR
    };

    FieldObjAi *ai = &obj->ai;

    obj->moveStopsAtTiles = 1;

    switch (args[ARG_BEHAVIOR])
    {
    case 0:
        obj->moveStopsAtObjs = 1;
        break;
    case 1:
        obj->moveStopsAtObjs = 0;
        break;
    }

    set_behavior(args, ai);
    return 1;
}

/* ScriptTask::cmd_set_behavior with its parameters in args[1] and the area the enemy watches in args[2],
 * also for its body. */
s8 ScriptTask::cmd_set_behavior_and_sensor(Enemy *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BEHAVIOR
    };

    FieldObjAi *ai = &obj->ai;

    obj->moveStopsAtTiles = 1;

    switch (args[ARG_BEHAVIOR])
    {
    case 0:
        obj->moveStopsAtObjs = 1;
        break;
    case 1:
        obj->moveStopsAtObjs = 0;
        break;
    }

    set_behavior(args, ai);
    args++;
    ai->tables[AI_PARAMS] = (void *)*args++;
    ai->tables[AI_SENSOR] = (void *)*args;

    FieldObj *body = obj->body;
    if (body != NULL)
    {
        body->ai.tables[AI_PARAMS] = ai->tables[AI_PARAMS];
        body->ai.tables[AI_SENSOR] = ai->tables[AI_SENSOR];
    }

    return 1;
}

/* The camera scrolls to an object and the thread waits for it. */
s8 ScriptTask::cmd_scroll_to_entry(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS, /* bit 0: x and y are in cells, 1-2: what the speed is */
        ARG_ENTRY,
        ARG_X, /* from the object */
        ARG_Y,
        ARG_SPEED_OR_TIME
    };

    s32 camX, camY;

    if ((args[ARG_FLAGS] & 1) != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
    }

    if (((args[ARG_FLAGS] >> 1) & 3) == MOVE_BY_SPEED)
    {
        args[ARG_SPEED_OR_TIME] = (args[ARG_SPEED_OR_TIME] & ARG_FRACTION)
                                      ? (args[ARG_SPEED_OR_TIME] & ARG_FRACTION_MASK) << 4
                                      : args[ARG_SPEED_OR_TIME] * ONE_PIXEL;
    }

    ROOM->entry_screen_pos(args[ARG_ENTRY], &camX, &camY);
    ROOM->start_scroll((args[ARG_FLAGS] >> 1) & 3, 1, camX + args[ARG_X] - 120, camY + args[ARG_Y] - 112,
                       args[ARG_SPEED_OR_TIME]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

/* ==========================================================================
 * Background motions and the screen shake
 * ========================================================================== */

/* Background motion args[0] starts by (args[2], args[3]), args[1]: IN_TILES, enum MoveKind << 1
 * for args[4], its speed or its time in frames. */
s8 ScriptTask::cmd_start_motion(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    MotionSlot *slot = &gFieldScript->motions[*args];
    u32 index = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_FLAGS,
        ARG_X,
        ARG_Y,
        ARG_SPEED_OR_TIME
    };

    /* the motion is marked as running in the mask */
    gFieldScript->motionMask |= 1 << index;
    args[ARG_X] = -args[ARG_X];
    args[ARG_Y] = -args[ARG_Y];

    /* bit 0: the numbers are in cells, which are turned into pixels */
    if ((args[ARG_FLAGS] & IN_TILES) != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
    }

    /* kind 1: ARG_SPEED_OR_TIME is the speed; otherwise ARG_SPEED_OR_TIME is the number of frames */
    if ((args[ARG_FLAGS] >> 1 & 3) == MOVE_BY_SPEED)
    {
        s32 magnitude = gSqrt((args[ARG_X] * args[ARG_X] + args[ARG_Y] * args[ARG_Y]) << 4);

        if ((args[ARG_SPEED_OR_TIME] & ARG_FRACTION) != 0)
            args[ARG_SPEED_OR_TIME] = (args[ARG_SPEED_OR_TIME] & ARG_FRACTION_MASK) << 2;
        else
            args[ARG_SPEED_OR_TIME] <<= 6;

        slot->vx = ((args[ARG_SPEED_OR_TIME] * args[ARG_X]) << 4) / magnitude;
        slot->vy = ((args[ARG_SPEED_OR_TIME] * args[ARG_Y]) << 4) / magnitude;
    }
    else
    {
        slot->vx = (args[ARG_X] << 8) / args[ARG_SPEED_OR_TIME];
        slot->vy = (args[ARG_Y] << 8) / args[ARG_SPEED_OR_TIME];
    }

    /* the motion starts from zero */
    slot->yBase = 0;
    slot->xBase = 0;
    slot->y = 0;
    slot->x = 0;

    /* the motion belongs to the object, or to the thread that started it */
    if (obj != NULL)
        slot->owner = obj->index + FIELD_THREAD_OBJECT;
    else
        slot->owner = gFieldScript->curThread;

    slot->xLim = args[ARG_X];
    slot->yLim = args[ARG_Y];
    return 1;
}

/* The screen shakes: up and down or sideways, how far, how fast and how often. */
s8 ScriptTask::cmd_start_shake(ScriptThread *thread, s32 *args)
{
    gFieldScript->shakeVertical = *args++;
    gFieldScript->shakeAmp = *args++;
    gFieldScript->shakeStep = *args++;
    gFieldScript->shakeCount = *args;
    gFieldScript->shakeMode = SHAKE_ON;
    return 1;
}

/* ==========================================================================
 * Speech boxes and emotes
 * ========================================================================== */

/* Script command: shows a speech box above (or beside) object ARG_ENTRY. The tail points at the object,
 * and the box stays on the screen and clear of the leading bro. */
s8 ScriptTask::cmd_show_speech_box(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BOX,
        ARG_ENTRY,
        /* low byte: the height's index in gTextBoxHeights, high byte: the width, 0: that of the text */
        ARG_SIZE,
        ARG_STYLE, /* the frame, the tail and the side */
        ARG_SOUND,
        ARG_TEXTS
    };

    s32 boxX, boxY;
    FieldObj *speaker = ROOM->entries[args[ARG_ENTRY]];

    /* the box starts at the speaker's place on the screen */
    ROOM->entry_screen_pos(args[ARG_ENTRY], &boxX, &boxY);
    s16 tailX = boxX;
    u8 boxH = gTextBoxHeights[args[ARG_SIZE] & 0xFF];

    u16 flags =
        (args[ARG_STYLE] & 0x1F) | ((args[ARG_STYLE] << 1) & 0x3C0) | ((args[ARG_STYLE] << 2) & 0x800);

    /* with low bits 2 the box has at least four rows, and an even number */
    if ((flags & 3) == 2)
    {
        if (boxH <= 3)
            boxH = 4;
        else
            boxH = (boxH + 1) & ~1;
    }

    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        s32 leadY;
        s32 leadX;
        Room *room = (Room *)parent;
        u32 leadIdx = room->leader;
        FieldObj *leader = *(room->entries + leadIdx);

        room->entry_screen_pos(leadIdx, &leadX, &leadY);

        /* Puts the box on the side of the speaker away from the leader at (leadX, leadY). When there is no
         * room, it is on the leader's side, and its tail slanted when it would be over the leader. */
        s32 side;

        /* the box goes above the speaker when it is low on the screen, else below it */
        if ((speaker->spriteHeight >> 1) + 80 < boxY)
        {
            side = 2;

            if (boxY - speaker->spriteHeight + leader->spriteHeight > leadY)
            {
                side = 0x82;
                if (160 - boxY > (boxH + 3) << 3)
                    side = 1;
            }
        }
        else
        {
            side = 1;

            if (boxY < leadY)
            {
                side = 0x81;
                if (boxY - speaker->spriteHeight > (boxH + 3) << 3)
                    side = 2;
            }
        }

        /* the leader is close: the tail slants away from him */
        if (side & 0x80)
        {
            s32 dx = leadX - boxX;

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
    }
    else if (flags & SPEECH_BOX_TAIL_SLANTED)
    {
        /* Moves the tail's root for a slanted tail. */
        s16 dx = (flags & SPEECH_BOX_TAIL_LEFT) ? -24 : 24;

        tailX += dx;
    }

    u16 cols;
    u8 width;
    s32 boxLeft;
    s32 tailOfs;

    /* above the speaker: the box moves up by its height, the speaker's sprite height and a gap */
    if ((flags & SPEECH_BOX_SIDE) == SPEECH_BOX_ABOVE)
        boxY -= (boxH + 2) * 8 + speaker->spriteHeight + 13;
    else
        boxY -= 2;

    /* off the top edge: the box sits at the top, or at 16 when it goes below */
    if (boxY < 0)
    {
        boxY = 0;

        if (flags & SPEECH_BOX_BELOW)
        {
            boxY = 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }
    else if (boxY + boxH * 8 + 20 >= SCREEN_HEIGHT)
    {
        boxY = 144 - boxH * 8;

        if (flags & SPEECH_BOX_ABOVE)
        {
            boxY -= 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }

    /* the width is in ARG_SIZE, else it comes from the length of the text */
    cols = (args[ARG_SIZE] >> 8) & 0xFF;
    if (cols == 0)
        cols = (gFieldText->lang_text_size(args[ARG_TEXTS]) >> 16) & 0xFF;

    if ((flags & 3) == 2)
    {
        cols = ((cols + 2) / 3) * 3;
        if (cols & 1)
            boxX += 4;
    }

    width = cols;
    if (width == 0)
    {
        cols = 2;
        width = 2;
    }

    /* off the left or right edge: the tail is moved to that edge */
    if (boxX < 0)
    {
        tailX = 32;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
    }
    else if (boxX >= SCREEN_WIDTH)
    {
        tailX = 208;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
    }

    /* the box is moved next to the tail, on its side */
    boxX -= cols * 4 + 16;
    if (boxX + 24 > tailX)
        boxX = tailX - 24;
    else if (boxX + cols * 8 + 8 < tailX)
        boxX = tailX - (cols * 8 + 8);

    /* the tail is at the left edge: the box is kept on the screen */
    if (tailX < 24)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && (flags & SPEECH_BOX_TAIL_LEFT))
            tailX += 48;
        else
            tailX = 24;

        boxX = 0;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
        if (boxX < tailX - cols * 2 - 24)
            boxX = tailX - cols * 2 - 24;
    }
    else if (tailX >= 216)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && !(flags & SPEECH_BOX_TAIL_LEFT))
            tailX -= 48;
        else
            tailX = 200;

        boxX = 208 - cols * 8;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
        if (boxX > tailX - 24)
            boxX = tailX - 24;
    }

    if (boxX < 0)
    {
        if ((flags & 3) == 2)
            boxX = tailX % 8;
        else
            boxX = 0;
    }
    else
    {
        s32 right = cols << 3;

        /* the box would run off the right edge: it is moved left */
        if (boxX + right + 32 > 240)
        {
            s32 maxX;

            right = 208 - right;

            if ((flags & 3) == 2)
                maxX = right + ((tailX % 8) - 8);
            else
                maxX = right;

            boxX = maxX;
        }
    }

    /* the box opens with its tail at this offset from its left edge */
    boxLeft = boxX;
    tailOfs = tailX - boxLeft;
    flags -= SPEECH_BOX_BELOW;
    text_box_open(gFieldText, args[ARG_BOX], boxLeft, boxY, width, boxH, tailOfs, flags, args[ARG_SOUND],
                  args[ARG_TEXTS]);
    return 1;
}

/* Script command: shows emote ARG_EMOTE at (ARG_X, ARG_Y) for ARG_TIME frames (EMOTE_USUAL_TIME: its usual
 * time). With ARG_FOLLOW set it stays above the head of object ARG_ENTRY. */
s8 ScriptTask::cmd_show_emote(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_EMOTE,
        ARG_FOLLOW,
        ARG_X,
        ARG_Y,
        ARG_TIME
    };

    u32 index = args[ARG_ENTRY];
    Room *room = (Room *)parent;
    FieldObj *obj = *(room->entries + index);
    s32 offsetY = 0;
    s32 offsetX = 0;

    if (args[ARG_FOLLOW] != 0)
    {
        room->entry_screen_pos(index, &offsetX, &offsetY);
        offsetY -= obj->spriteHeight;
    }

    if (args[ARG_TIME] == EMOTE_USUAL_TIME)
        args[ARG_TIME] = gEmoteDurations[args[ARG_EMOTE]];

    u32 slot = gFieldEmotes->show(args[ARG_ENTRY], args[ARG_EMOTE], args[ARG_FOLLOW], args[ARG_X],
                                  args[ARG_Y], args[ARG_TIME]);

    /* always: without a free slot it is NO_EMOTE */
    if (slot != 0x3F)
    {
        Emote *entry = &gFieldEmotes->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        gFieldEmotes->place(slot);
    }

    return 1;
}

/* ==========================================================================
 * The bros: formation, branches and spinning
 * ========================================================================== */

/* Script command: how the bros go on together. It waits while one of them is on his way to the other.
 * Below BROS_JOIN_AT_ONCE they part, bit 0 with a switch of the leader. */
s8 ScriptTask::cmd_bros_formation(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FORMATION
    };

    Room *room = (Room *)parent;

    if (room->phase >= ROOM_BROS_JOIN && room->phase <= ROOM_FILL_WATER)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    s32 cmd = args[ARG_FORMATION];
    switch (cmd)
    {
    case BROS_PART:
    case BROS_PART_SWITCHED:
    case BROS_PART_SMALL_BUTTON:
    case BROS_PART_SWITCHED_SMALL_BUTTON:
        ROOM->bros_part(cmd & 1, (cmd >> 1) & 1, 0);
        break;

    case BROS_JOIN_AT_ONCE:
        ROOM->bros_join(0);
        break;

    case BROS_PART_HERE:
        ROOM->together = 0;

        /* fall through */

    case BROS_JOIN_ON_TOUCH:
        ROOM->joinsOnTouch = args[ARG_FORMATION] - BROS_PART_HERE;
        break;

    case BROS_JOIN_WALKING:
        ROOM->bros_join(1);
        break;
    }

    return 1;
}

/* Script command: jumps to args[1] if condition args[0] (enum BrosQuestion) about the bros holds. */
s8 ScriptTask::cmd_branch_if_bros(ScriptThread *thread, s32 *args)
{
    u32 cond = *args++;

    if (cond > 11)
        return 1;

    /* the questions: a shot or tool of the bros, the barrel, the save, surfing, dashing, game over */
    switch (cond)
    {
    case BROS_USE_SHOT:
        if (ROOM->bros_shot_state() != SHOT_NONE)
            thread->pc = *args;

        break;

    case BROS_SHOT_FLIES:
        if (ROOM->bros_shot_state() > SHOT_ONLY_ACTION)
            thread->pc = *args;

        break;

    case BROS_SPRAY_FLIES:
        if (ROOM->bros_shot_state() == TOOL_SPRAY)
            thread->pc = *args;

        break;

    case BROS_SPIT_ALL_FLIES:
        if (ROOM->bros_shot_state() == TOOL_SPIT_ALL)
            thread->pc = *args;

        break;

    case BROS_SPIT_FLIES:
        if (ROOM->bros_shot_state() == TOOL_SPIT)
            thread->pc = *args;

        break;

    case BROS_IN_BARREL:
        if (ROOM->front->button->actionSet == ACTIONS_BARREL ||
            ROOM->back->button->actionSet == ACTIONS_BARREL)
        {
            thread->pc = *args;
        }

        break;

    /* the bros came from a save: the flag counts only once */
    case BROS_FROM_SAVE:
        if (ROOM->fromSave)
            thread->pc = *args;

        ROOM->fromSave = 0;
        break;

    case BROS_CAME_SURFING:
        if (ROOM->cameSurfing)
            thread->pc = *args;

        break;

    case BROS_DASHING:
        if (ROOM->bros_dashing())
            thread->pc = *args;

        break;

    case BROS_PAIR_JUMPING:
        if (ROOM->bros_pair_jumping())
            thread->pc = *args;

        break;

    case BROS_AFTER_GAME_OVER:
        if (ROOM->afterGameOver)
            thread->pc = *args;

        break;

    case BROS_NOT_AFTER_GAME_OVER:
        if (!ROOM->afterGameOver)
            thread->pc = *args;

        break;
    }

    return 1;
}

/* Script command: marks the enemy in entry ARG_ENTRY of area ARG_AREA as defeated or not (ARG_DEFEATED).
 * ALL_AREAS: the enemies of all areas. */
s8 ScriptTask::cmd_set_enemy_defeated(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_AREA,
        ARG_ENTRY,
        ARG_DEFEATED
    };

    /* one area and one enemy: the flag belongs to its object definition */
    if (args[ARG_AREA] != ALL_AREAS)
    {
        AreaEntry *area = &gAreaEntryTable[*args++];
        u8 *header = *(gRoomObjLists + area->objList);
        const ObjDef *def = (const ObjDef *)(header - ((header[7] << 8) | header[6])) + *args++;

        /* only enemy objects have this flag */
        if (((def->flags[2] >> 3) & 7) == FIELD_OBJ_ENEMY)
        {
            set_flag(NULL, NULL,
                     ((u32)((def->meetScript[3] << 24) | (def->meetScript[2] << 16) |
                            (def->meetScript[1] << 8) | def->meetScript[0]) >>
                      10) +
                         FLAG_ENEMY_DEFEATED_BASE,
                     *args);
        }
    }
    else
    {
        /* all areas: every enemy flag is set or cleared at once */
        GameVars *vars = gGameVars;
        u32 *flagWord = &vars->flags[FLAG_ENEMY_DEFEATED_BASE / 32];

        /* args[0] takes the word to fill them with */
        *flagWord = args[0] = args[ARG_DEFEATED] != 0 ? -1 : 0;
        flagWord++;
        gMemFill(args[0], flagWord, 63 * sizeof(u32));
        flagWord = &vars->flags[FLAG_ENEMY_DEFEATED_BASE / 32 + 63];
        *flagWord = args[0];
    }

    return 1;
}

/* Script command: sets one flag of object args[0] or one of the room (args[1]: enum ObjectOrRoomFlag). */
s8 ScriptTask::cmd_set_object_or_room_flag(ScriptThread *thread, s32 *args)
{
    Room *room = (Room *)parent;
    u32 index = *args++;
    Bro *obj = room->bros[index];
    s32 kind = *args++;

    switch (kind)
    {
    case OBJECT_ONLY_MEETS_BOARDS:
        obj->onlyMeetsBoards = *args;
        break;
    case ROOM_NO_COMBOS:
        room->noCombos = *args;
        break;
    case ROOM_UNUSED_SETTING:
        room->unusedSetting = *args;
        break;
    case ROOM_SYNC_STAYS:
        room->syncStays = *args;
        break;
    }

    return 1;
}

/* Script command: stores one value (enum RoomValue) of the room in script variable ARG_VAR. */
s8 ScriptTask::cmd_set_var_room_value(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_VALUE
    };

    switch (args[ARG_VALUE])
    {
    case ROOM_VALUE_NUMBER:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], ROOM->room);
        break;
    case ROOM_VALUE_CAMERA_X:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], ROOM->camX);
        break;
    case ROOM_VALUE_CAMERA_Y:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], ROOM->camY);
        break;
    case ROOM_VALUE_WATER_SHOTS:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR],
                ROOM->waterShots);
        break;
    case ROOM_VALUE_TIMER:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], ROOM->timer);
        break;
    }

    return 1;
}

/* ==========================================================================
 * Script variables: properties of objects and the room
 * ========================================================================== */

/* Script command: stores one property of an object in a script variable. */
s8 ScriptTask::cmd_set_var_object_property(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_PROPERTY, /* enum ObjectProperty */
        ARG_ENTRY
    };

    FieldObj *obj = ROOM->entries[args[ARG_ENTRY]];
    s32 value;
    s32 other;

    /* the property: position, height, facing, the bro who touches it, speed, screen place, frame or table
     * value */
    switch (args[ARG_PROPERTY])
    {
    case OBJECT_PROP_X:
        value = obj->posX / ONE_PIXEL;
        break;

    case OBJECT_PROP_Y:
        value = obj->posY / ONE_PIXEL;
        break;

    case OBJECT_PROP_HEIGHT:
        value = (obj->posZ + obj->zOffset) / ONE_PIXEL;
        break;

    case OBJECT_PROP_FACING:
        value = obj->dir;
        break;

    /* the bro who touches the object: the front one first, then the back one, else none */
    case OBJECT_PROP_TOUCHED_BY:
    {
        Bro *front = ROOM->front;
        Bro *back = ROOM->back;

        if (front->contactIndex == args[ARG_ENTRY])
            value = front->index;
        else if (back->contactIndex == args[ARG_ENTRY])
            value = back->index;
        else
            value = NO_BRO_TOUCHES;

        break;
    }

    case OBJECT_PROP_TOUCHED_INDEX:
        value = obj->touchedIndex & 0xFF;
        break;

    /* the speed in pixels, or an encoded fraction when it is under a pixel */
    case OBJECT_PROP_MOVE_SPEED:
    {
        s16 speed = obj->moveSpeed;

        value = speed >> 8;
        if (value == 0)
            value = ((speed >> 4) & 0xC) | 0x40;

        break;
    }

    /* the place on the screen, in pixels */
    case OBJECT_PROP_SCREEN_X:
        ROOM->entry_screen_pos(args[ARG_ENTRY], &value, &other);
        break;

    case OBJECT_PROP_SCREEN_Y:
        ROOM->entry_screen_pos(args[ARG_ENTRY], &other, &value);
        break;

    case OBJECT_PROP_ANIM_FRAME:
        value = obj->sprite->frame;
        break;

    /* the button value of the object and which bros touch it */
    case OBJECT_PROP_TABLE_VALUE:
        value = ROOM->bro_button_value(args[ARG_ENTRY]);
        break;

    case OBJECT_PROP_COLLISION_MASK:
        value = ROOM->bros_touching(args[ARG_ENTRY]);
        break;
    }

    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], value);
    return 1;
}

/* ==========================================================================
 * Watches: their boxes and when they start
 * ========================================================================== */

/* Script command: sets the four edges of one of a watch's boxes. args: the watch, flags (bit 0 picks the
 * box, bit 1 means tiles), left, back, right and front. */
s8 ScriptTask::cmd_set_watch_rect(ScriptThread *thread, s32 *args)
{
    ScriptWatch *watch = &gFieldScript->watches[*args++];
    u32 flags = *args++;
    WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        for (s32 i = 0; i < 4; i++)
            args[i] <<= 4;
    }

    box->box[0] = *args++;
    box->box[3] = *args++;
    box->box[1] = *args++;
    box->box[2] = *args;
    return 1;
}

/* Script command: like ScriptTask::cmd_set_watch_rect with the height too: left, back, above, right, front
 * and below. */
s8 ScriptTask::cmd_set_watch_box(ScriptThread *thread, s32 *args)
{
    ScriptWatch *watch = &gFieldScript->watches[*args++];
    u32 flags = *args++;
    WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        for (s32 i = 0; i < 6; i++)
            args[i] <<= 4;
    }

    box->box[0] = *args++;
    box->box[3] = *args++;
    box->box[4] = *args++;
    box->box[1] = *args++;
    box->box[2] = *args++;
    box->box[5] = *args;
    return 1;
}

/* Script command: sets up a watch (kind, mode, expected answer, delay, script) and turns it on. obj is
 * the object it is for, or NULL. */
s8 ScriptTask::cmd_start_watch(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    gFieldScript->watchMask |= 1 << *args;
    ScriptWatch *watch = &gFieldScript->watches[*args++];
    watch->kind = *args++;
    watch->mode = *args++;
    watch->expect = *args++;
    watch->delay = *args++;
    watch->script = *args;

    if (obj != NULL)
        watch->obj = obj;

    return 1;
}

/* ==========================================================================
 * The side thread and the threads' waits
 * ========================================================================== */

/* Runs the side thread for one frame. While it waits for the camera, it keeps scrolling the camera
 * instead. */
void SideScript::run()
{
    u8 *curThread = &gFieldScript->curThread;

    update_waits();
    *curThread = FIELD_THREAD_SIDE;

    ScriptThread *thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
    if ((thread->flags & SCRIPT_WAIT_SCROLL) != 0)
    {
        ROOM->step_scroll();
        return;
    }

    /* a timer or a pause holds the side thread for this frame */
    if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) != 0)
        return;

    /* the commands run until one of them waits */
    ScriptTask *owner = this;
    u8 idle = !(thread->flags & SCRIPT_RUNNING);
    if (idle)
        return;

    u32 done = owner->next_command(NULL, thread);
    while (done == 0)
    {
        s32 cmd[13];

        script_fetch_command(thread, cmd, gGameVars, gFieldScript->vars, gGameVars->roomFlags, (u32 *)done);

        if (owner->run_command(NULL, thread, cmd) == 0)
        {
            break;
        }

        done = owner->next_command(NULL, thread);
    }
}

ScriptTask::ScriptTask(u8 prio, const char *tag) : Task(prio, tag) {}

ScriptTask::~ScriptTask() {}

/* The field's script task */
FieldScript::FieldScript(u8 prio, const char *tag) : ScriptTask(prio, tag)
{
    gFieldScript = heap_alloc_block(HEAP_EWRAM, sizeof(FieldScriptState), "MEVI");
    gMemFill(0, gFieldScript, sizeof(FieldScriptState));
    gGameVars->cmdHasExtraArg = gScriptHasExtraArg[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgCount = gScriptArgCounts[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgWidth = gScriptArgWidths[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgSigned = gScriptArgSigned[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdFirstArg = gScriptFirstArgs[SCRIPT_COMMANDS_FIELD];

    gFieldText = NULL;
    gFieldEmotes = NULL;
    gScreenTimer->x = gScreenTimer->y = 0;
}

/* Runs the commands of a thread until its script ends or waits. Returns false when it has no script. */
bool ScriptTask::run_thread(FieldObj *obj, ScriptThread *thread)
{
    if (!(thread->flags & SCRIPT_RUNNING))
        return false;

    while (!next_command(obj, thread))
    {
        s32 args[13];

        script_fetch_command(thread, args, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
        if (run_command(obj, thread, args) == 0)
            return true;
    }

    return true;
}

void ScriptTask::check_scroll(FieldObj *obj, ScriptThread *thread)
{
    if (ROOM->is_scrolling() == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
}

void ScriptTask::check_move(FieldObj *obj, ScriptThread *thread)
{
    if (obj->move_running() == 0)
        thread->flags ^= SCRIPT_WAIT_MOVE;
}

void ScriptTask::check_jump(FieldObj *obj, ScriptThread *thread)
{
    if (!obj->jump_running())
        thread->flags ^= SCRIPT_WAIT_MOTION;
}

/* Starts the script queued behind the one the thread has finished. */
void ScriptTask::thread_start_queued(ScriptThread *thread)
{
    if (thread->nextPc != 0 && !(thread->flags & SCRIPT_RUNNING))
    {
        thread_start_script(thread, thread->nextPc, thread->nextEnd, thread->nextFlags, thread->nextCaller);
    }
}

/* Whether the object is on its way and nothing that would stop it is in the way. */
bool ScriptTask::obj_move_is_free(FieldObj *obj)
{
    if (obj->moveMode == 0)
        return false;
    if (obj->moveStopsAtObjs && obj->objSides)
        return false;

    if (!obj->moveStopsAtTiles)
        return true;
    if (!(obj->tileSides & OBJ_SIDES_X) && !(obj->tileSides & OBJ_SIDES_Y))
        return true;

    return false;
}

/* ==========================================================================
 * Pausing and waiting for the scripts of objects
 * ========================================================================== */

/* Pauses the script of object ARG_ENTRY or lets it go on. */
s8 ScriptTask::cmd_pause_object_script(ScriptThread *unused, s32 *args)
{
    enum
    {
        ARG_PAUSE, /* enum PauseCmd */
        ARG_ENTRY
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);

    switch (args[ARG_PAUSE])
    {
    case PAUSE_START:
        obj->ai.thread.flags |= SCRIPT_PAUSED;
        break;
    case PAUSE_END:
        obj->ai.thread.flags &= ~SCRIPT_PAUSED;
        break;
    }

    return 1;
}

/* Waits while a script this thread started runs on object ARG_ENTRY (ARG_ANY = 0) or on any of the `count`
 * objects of the room. objRef is the object whose thread it is, otherwise `caller` is its number. */
s8 ScriptTask::cmd_wait_object_script(FieldObj *objRef, ScriptThread *thread, s32 *args, u8 caller, u16 count)
{
    enum
    {
        ARG_ANY,
        ARG_ENTRY
    };

    FieldObj **entry = ROOM->entries;

    if (objRef != NULL)
        caller = objRef->index + FIELD_THREAD_OBJECT;

    if (args[ARG_ANY] == 0)
    {
        entry += args[ARG_ENTRY];
        count = 1;
    }

    for (s16 n = count; n > 0; n--, entry++)
    {
        FieldObj *obj = *entry;

        if ((obj->ai.thread.flags & SCRIPT_RUNNING) && obj->ai.thread.caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

/* Ends the script of object ARG_ENTRY and its move. */
s8 ScriptTask::cmd_stop_object_script(ScriptThread *unused, s32 *args)
{
    enum
    {
        ARG_ENTRY
    };

    FieldObj **entry = &ROOM->entries[args[ARG_ENTRY]];
    FieldObj *obj = *entry;
    ScriptThread *thread = &obj->ai.thread;

    if (thread->flags & SCRIPT_WAIT_MOVE)
        obj->end_move();
    if (thread->flags & SCRIPT_WAIT_MOTION)
        (*entry)->end_jump();

    thread->flags = 0;
    thread->pc = thread->end;
    thread->returnPc = 0;
    return 1;
}

/* Whether a second event script can start while one runs. */
s8 ScriptTask::cmd_allow_second_event(ScriptThread *thread, s32 *args)
{
    gFieldScript->eventsOverlap = *args;
    return 1;
}

/* Jumps to args[1] if a script runs in thread args[0] (enum ScriptPlace). */
s8 ScriptTask::cmd_branch_if_thread_runs(ScriptThread *thread, s32 *args)
{
    ScriptThread *asked;

    switch (*args++)
    {
    case PLACE_ROOM:
        asked = &gFieldScript->threads[FIELD_THREAD_ROOM];
        break;
    case PLACE_SIDE:
        asked = &gFieldScript->threads[FIELD_THREAD_SIDE];
        break;
    case PLACE_EVENT_1:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        break;
    case PLACE_EVENT_2:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        break;
    }

    if (asked->flags & SCRIPT_RUNNING)
        thread->pc = *args;

    return 1;
}

/* Sets variable ARG_VAR to whether a script runs in a thread. */
s8 ScriptTask::cmd_set_var_thread_runs(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_PLACE /* enum ScriptPlace */
    };

    ScriptThread *asked;

    switch (args[ARG_PLACE])
    {
    case PLACE_ROOM:
        asked = &gFieldScript->threads[FIELD_THREAD_ROOM];
        break;
    case PLACE_SIDE:
        asked = &gFieldScript->threads[FIELD_THREAD_SIDE];
        break;
    case PLACE_EVENT_1:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        break;
    case PLACE_EVENT_2:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        break;
    }

    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], asked->flags & SCRIPT_RUNNING);
    return 1;
}

/* Jumps to args[1] if the last script an object started is args[0]. */
s8 ScriptTask::cmd_branch_if_last_script(ScriptThread *thread, s32 *args)
{
    if (gFieldScript->scriptId == *args++)
        thread->pc = *args;

    return 1;
}

s8 ScriptTask::cmd_branch(ScriptThread *thread, s32 *src)
{
    thread->pc = *src;
    return 1;
}

/* Whether walls (args[0] != 0) or objects stop the moves of the own object. */
s8 ScriptTask::cmd_set_move_stops(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    if (*args++ != 0)
        obj->moveStopsAtTiles = *args;

    else
        obj->moveStopsAtObjs = *args;

    return 1;
}

s8 ScriptTask::cmd_set_palette_slot(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    /* The object an argument names, which can be the one whose script runs */
    if (*args == ENTRY_OWN)
    {
        args++;
    }
    else
    {
        obj = *(ROOM->entries + *args);
        args++;
    }

    obj->set_palette_slot(*args);
    return 1;
}

s8 ScriptTask::cmd_flip_object(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    /* The object an argument names, which can be the one whose script runs */
    if (*args == ENTRY_OWN)
    {
        args++;
    }
    else
    {
        obj = *(ROOM->entries + *args);
        args++;
    }

    obj->sprite->flipX ^= *args;
    return 1;
}

/* The block has been hit or can be hit again (enum BlockUse). */
s8 ScriptTask::cmd_use_up_block(FieldObj *obj, ScriptThread *thread, s32 *kind)
{
    switch (*kind)
    {
    case BLOCK_USE_UP:
        ((Block *)obj)->use_up();
        break;
    case BLOCK_REFILL:
        ((Block *)obj)->refill();
        break;
    }

    return 1;
}

/* ==========================================================================
 * Animations of the own object and of entries
 * ========================================================================== */

/* The own object plays an animation of a sprite of its table. */
u32 ScriptTask::cmd_play_sprite_anim(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE, /* number in the object's table */
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES /* how often it plays while the script waits; 0: the script goes on at once */
    };

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[ARG_TIMES]);

    if (args[ARG_TIMES] != 0)
    {
        obj->set_table_sprite(args[ARG_SPRITE]);
    }
    else
    {
        obj->override_table_sprite(args[ARG_SPRITE]);
    }

    obj->set_dir_anim(args[ARG_ANIM], 0);
    return thread_wait_for_anim(thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* The own object holds frame ARG_FRAME of animation ARG_ANIM of sprite ARG_SPRITE of its table; ARG_FLIP
 * mirrors it. */
s8 ScriptTask::cmd_show_sprite_anim(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE, /* number in the object's table */
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    obj->set_state(OBJ_STATE_STILL);
    obj->save_anim(0);
    obj->override_table_sprite(args[ARG_SPRITE]);
    obj->set_dir_anim(args[ARG_ANIM], args[ARG_FRAME]);
    obj->sprite->flipX ^= args[ARG_FLIP];
    return 1;
}

/* The own object plays animation ARG_ANIM ARG_TIMES times, mirrored by ARG_FLIP. */
u32 ScriptTask::cmd_play_anim(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[ARG_TIMES]);
    obj->set_dir_anim(args[ARG_ANIM], 0);

    if (args[ARG_TIMES] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    return thread_wait_for_anim(thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* The own object holds frame ARG_FRAME of animation ARG_ANIM (SAME_ANIM: the one it has); ARG_FLIP mirrors
 * it. */
s8 ScriptTask::cmd_show_anim(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    obj->set_state(OBJ_STATE_STILL);
    if (args[ARG_ANIM] == SAME_ANIM)
        args[ARG_ANIM] = obj->sprite->anim;

    obj->save_anim(0);
    obj->set_dir_anim(args[ARG_ANIM], args[ARG_FRAME]);
    obj->kindSaved0 = 0;
    obj->sprite->flipX ^= args[ARG_FLIP];
    return 1;
}

/* Bro ARG_BRO leads from now on and the player steers (NO_LEADER: nobody does). ARG_AT_ONCE says how they
 * change places. */
s8 ScriptTask::cmd_set_leader(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BRO,
        ARG_AT_ONCE
    };

    u32 want = args[ARG_BRO];
    u32 stored;

    if (want != NO_LEADER)
    {
        if (ROOM->leader != want)
        {
            if (ROOM->together)
                ROOM->bros_change_places(args[ARG_AT_ONCE]);
            else
                ROOM->switch_bro(args[ARG_AT_ONCE]);
        }

        stored = args[ARG_BRO];
        ROOM->give_control();
    }
    else
    {
        stored = NO_LEADER;
        ROOM->take_control();
    }

    gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = stored;
    return 0;
}

/* The object goes back to its usual sprite. */
s8 ScriptTask::cmd_entry_restore_sprite(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY
    };

    (*(ROOM->entries + args[ARG_ENTRY]))->undo_override_0();
    return 1;
}

s8 ScriptTask::cmd_entry_set_state(ScriptThread *thread, s32 *args)
{
    (*(ROOM->entries + *args++))->set_state(*args);
    return 1;
}

/* Object ARG_ENTRY plays an animation of a sprite of its table. */
u32 ScriptTask::cmd_entry_play_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_SPRITE, /* number in the object's table */
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES /* how often it plays while the script waits; 0: the script goes on at once */
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(0);

    if (args[ARG_TIMES] != 0)
    {
        obj->set_table_sprite(args[ARG_SPRITE]);
    }
    else
    {
        obj->override_table_sprite(args[ARG_SPRITE]);
    }

    obj->set_dir_anim(args[ARG_ANIM], 0);
    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* Object ARG_ENTRY holds frame ARG_FRAME of animation ARG_ANIM of sprite ARG_SPRITE of its table; ARG_FLIP
 * mirrors it. */
s8 ScriptTask::cmd_entry_show_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_SPRITE, /* number in the object's table */
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);

    obj->set_state(OBJ_STATE_STILL);
    obj->save_anim(0);
    obj->override_table_sprite(args[ARG_SPRITE]);
    obj->set_dir_anim(args[ARG_ANIM], args[ARG_FRAME]);
    obj->sprite->endMode = ANIM_LOOP;
    obj->sprite->flipX ^= args[ARG_FLIP];
    return 1;
}

/* Object ARG_ENTRY plays animation ARG_ANIM ARG_TIMES times, mirrored by ARG_FLIP. */
u32 ScriptTask::cmd_entry_play_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[ARG_TIMES]);
    obj->set_dir_anim(args[ARG_ANIM], 0);

    if (args[ARG_TIMES] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* Object ARG_ENTRY holds frame ARG_FRAME of animation ARG_ANIM; ARG_FLIP mirrors it. */
s8 ScriptTask::cmd_entry_show_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_ANIM,
        ARG_FRAME,
        ARG_FLIP
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);

    obj->set_state(OBJ_STATE_STILL);
    obj->save_anim(0);
    obj->set_dir_anim(args[ARG_ANIM], args[ARG_FRAME]);
    obj->kindSaved0 = 0;
    obj->sprite->endMode = ANIM_LOOP;
    obj->sprite->flipX ^= args[ARG_FLIP];
    return 1;
}

/* The own object plays animation ARG_ANIM ARG_TIMES times, mirrored by ARG_FLIP, and then stands again. */
u32 ScriptTask::cmd_play_anim_then_idle(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[ARG_TIMES]);
    obj->set_dir_anim(args[ARG_ANIM], 0);

    if (args[ARG_TIMES] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    thread->flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* Object ARG_ENTRY plays animation ARG_ANIM ARG_TIMES times, mirrored by ARG_FLIP, and then stands again. */
u32 ScriptTask::cmd_entry_play_anim_then_idle(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_ANIM,
        ARG_FLIP,
        ARG_TIMES
    };

    FieldObj *obj = *(ROOM->entries + args[ARG_ENTRY]);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[ARG_TIMES]);
    obj->set_dir_anim(args[ARG_ANIM], 0);

    if (args[ARG_TIMES] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    obj->ai.thread.flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args[ARG_TIMES], args[ARG_FLIP]);
}

/* Gives the palette of the own object an animation. */
s8 ScriptTask::cmd_set_palette_anim(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM
    };

    obj->set_palette_anim(args[ARG_ANIM]);
    return 1;
}

/* The animation of the palette of the own object (enum PaletteAnimControl). */
s8 ScriptTask::cmd_control_palette_anim(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ACTION
    };

    switch (args[ARG_ACTION])
    {
    case PALETTE_ANIM_END:
        obj->stop_palette_anim(1);
        break;
    case PALETTE_ANIM_STOP:
        obj->pause_palette_anim();
        break;
    case PALETTE_ANIM_GO_ON:
        obj->resume_palette_anim();
        break;
    }

    return 1;
}

/* Gives the palette of object args[0] animation args[1]. */
s8 ScriptTask::cmd_entry_set_palette_anim(ScriptThread *thread, s32 *args)
{
    (*(ROOM->entries + *args++))->set_palette_anim(*args);
    return 1;
}

/* The animation of the palette of object args[0] (args[1]: enum PaletteAnimControl). */
s8 ScriptTask::cmd_entry_control_palette_anim(ScriptThread *thread, s32 *args)
{
    FieldObj *obj = *(ROOM->entries + *args++);
    s32 action = *args;

    switch (action)
    {
    case PALETTE_ANIM_END:
        obj->stop_palette_anim(1);
        break;
    case PALETTE_ANIM_STOP:
        obj->pause_palette_anim();
        break;
    case PALETTE_ANIM_GO_ON:
        obj->resume_palette_anim();
        break;
    }

    return 1;
}

/* ==========================================================================
 * Moving objects: to a point, an entry, in a direction
 * ========================================================================== */

/* Script command: moves the object to (ARG_X to ARG_Z), in tiles when ARG_IN_TILES is set, and waits for
 * it. ARG_FLAGS: FROM_HERE, enum MoveKind << 1 for ARG_SPEED_OR_TIME. */
s8 ScriptTask::cmd_move_object(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_IN_TILES,
        ARG_FLAGS,
        ARG_X,
        ARG_Y,
        ARG_Z,
        ARG_SPEED_OR_TIME
    };

    u32 result;

    /* in tiles: the three numbers are multiplied by 16 */
    if (args[ARG_IN_TILES] != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
        args[ARG_Z] <<= 4;
    }

    /* mode 1: ARG_SPEED_OR_TIME is a speed; with bit 6 set it is a small number, otherwise it is scaled */
    if (((args[ARG_FLAGS] >> 1) & 3) == MOVE_BY_SPEED)
    {
        s32 value = args[ARG_SPEED_OR_TIME];

        args[ARG_SPEED_OR_TIME] = (value & ARG_FRACTION) ? (value & ARG_FRACTION_MASK) << 4 : value << 8;
        if (args[ARG_SPEED_OR_TIME] != 0)
            obj->set_move_speed(args[ARG_SPEED_OR_TIME]);
    }

    /* the move starts; when nothing moves, the command is done at once */
    bool moves = obj->start_straight_move((args[ARG_FLAGS] >> 1) & 3, args[ARG_FLAGS] & FROM_HERE,
                                          args[ARG_X], args[ARG_Y], args[ARG_Z], args[ARG_SPEED_OR_TIME]);
    if (!moves)
    {
        result = 1;
    }
    else
    {
        wait_for_move(obj, thread, 0);
        result = 0;
    }

    return result;
}

/* Script command: moves the object args[1] pixels in direction args[0] (0-7 clockwise from the back, 8
 * up, 9 down), or that many tiles when args[2] is set, and waits for it. */
s8 ScriptTask::cmd_move_in_direction(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    s32 x, y, z;

    direction_offset(args, &x, &y, &z);

    args += 3;
    s32 flags = *args++;
    if ((flags & 3) == MOVE_BY_SPEED)
    {
        s32 speed = *args;

        *args = (speed & ARG_FRACTION) ? (speed & ARG_FRACTION_MASK) << 4 : speed << 8;
        if (*args != 0)
            obj->set_move_speed(*args);
    }

    obj->start_straight_move(flags & 3, 1, x, y, z, *args);
    wait_for_move(obj, thread, 0);
    return 0;
}

/* Script command: moves the object to where entry ARG_ENTRY of the room is, and waits for it. */
s8 ScriptTask::cmd_move_to_entry(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY
    };

    FieldObj *entry = *(ROOM->entries + args[ARG_ENTRY]);
    bool moves =
        obj->start_straight_move(MOVE_BY_SPEED, 0, entry->posX >> 8, entry->posY >> 8, entry->posZ >> 8, 0);

    if (moves)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* Script command: puts the object at a point. The camera goes along if it follows the object. */
s8 ScriptTask::cmd_place_at_point(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_IN_TILES, /* with its low 4 bits clear: on the middle of the tile */
        ARG_X,
        ARG_Y,
        ARG_Z,
        ARG_UNUSED,
        ARG_WARP, /* the point becomes the object's base too */
        ARG_RELATIVE
    };

    s32 flags = args[ARG_IN_TILES];

    if (flags != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
        args[ARG_Z] <<= 4;

        if ((flags & 0xF) == 0)
        {
            args[ARG_X] += 8;
            args[ARG_Y] = (args[ARG_Y] >> 4 << 4) + 8;
        }
    }

    obj->place(args[ARG_X] * ONE_PIXEL, args[ARG_Y] * ONE_PIXEL, args[ARG_Z] * ONE_PIXEL, args[ARG_WARP],
               args[ARG_RELATIVE]);
    s32 listFocus = 0;

    if (ROOM->cameraFollows)
    {
        if (ROOM->cameraTarget == obj->index)
            listFocus = 1;
    }

    if (listFocus & args[ARG_WARP])
        ROOM->camera_jump_to_entry(obj->index, 0);

    return 0;
}

/* Script command: puts the object where entry ARG_ENTRY of the room is. The camera goes along if it
 * follows the object. */
s8 ScriptTask::cmd_place_at_entry(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY
    };

    FieldObj *entry = *(ROOM->entries + args[ARG_ENTRY]);

    obj->place(entry->posX, entry->posY, entry->posZ + entry->zOffset, 1, 0);
    if (ROOM->cameraFollows && ROOM->cameraTarget == obj->index)
        ROOM->camera_jump_to_entry(ROOM->cameraTarget, 0);

    return 0;
}

/* Script command: moves the object beside entry ARG_ENTRY of the room (ARG_OFS_X to ARG_OFS_Z pixels away)
 * in one frame. */
s8 ScriptTask::cmd_move_beside_entry(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ENTRY,
        ARG_OFS_X,
        ARG_OFS_Y,
        ARG_OFS_Z
    };

    FieldObj *entry = *(ROOM->entries + args[ARG_ENTRY]);
    bool moves = obj->start_straight_move(MOVE_BY_FRAMES, 0, (entry->posX >> 8) + args[ARG_OFS_X],
                                          (entry->posY >> 8) + args[ARG_OFS_Y],
                                          (entry->posZ >> 8) + args[ARG_OFS_Z], 1);

    if (moves)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* Script command: starts a jump with launch speed args[1] or that many pixels high and waits for it, sets the
 * gravity of the object's jumps, or ends its jump (args[0]: enum JumpCmd). */
s8 ScriptTask::cmd_jump(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    u32 mode = *args++;

    /* the speed, the height or the gravity */
    enum
    {
        ARG_VALUE
    };

    if ((mode & 2) == 0)
    {
        obj->start_jump(mode, args[ARG_VALUE]);
        thread->flags |= SCRIPT_WAIT_MOTION | SCRIPT_WAIT_MOVE;
    }
    else if (mode == JUMP_SET_GRAVITY)
    {
        obj->set_jump_gravity(args[ARG_VALUE]);
    }
    else
    {
        obj->end_jump();
    }

    return 1;
}

/* ==========================================================================
 * Jumps, and tweens of size and rotation
 * ========================================================================== */

/* Script command: the same for the thread's own object. */
s8 ScriptTask::cmd_branch_if_jumping(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    bool jumping = obj->jumpFrame >= 0;
    u32 expect = *args++;

    if (jumping == expect)
        thread->pc = *args;

    return 1;
}

/* Script command: jumps to args[2] if entry args[0] of the room is in a jump (args[1] = 1) or not (0). */
s8 ScriptTask::cmd_branch_if_entry_jumping(ScriptThread *thread, s32 *args)
{
    u32 index = *args++;
    FieldObj *obj = *(ROOM->entries + index);
    bool jumping = obj->jumpFrame >= 0;
    u32 expect = *args++;

    if (jumping == expect)
        thread->pc = *args;

    return 1;
}

/* Script command: scales the object's width (flag bit 2) and height (bit 3) to ARG_SCALE; bit 0: relative,
 * bit 1: whether ARG_TIME_OR_STEP is a time or a step. */
s8 ScriptTask::cmd_tween_scale(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS,
        ARG_SCALE,
        ARG_TIME_OR_STEP
    };

    if (args[ARG_FLAGS] & 4)
        obj->tween_scale_x(((args[ARG_FLAGS] >> 1) & 1) + 1, args[ARG_FLAGS] & 1, args[ARG_SCALE],
                           args[ARG_TIME_OR_STEP]);
    if (args[ARG_FLAGS] & 8)
        obj->tween_scale_y(((args[ARG_FLAGS] >> 1) & 1) + 1, args[ARG_FLAGS] & 1, args[ARG_SCALE],
                           args[ARG_TIME_OR_STEP]);

    return 1;
}

/* Script command: turns the object's sprite by angle ARG_ANGLE; flags bit 0: the other way round, bit 1:
 * whether ARG_TIME_OR_STEP is a time or a step. */
s8 ScriptTask::cmd_tween_rotation(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS,
        ARG_ANGLE,
        ARG_TIME_OR_STEP
    };

    s32 flags = args[ARG_FLAGS];
    u32 mode = ((flags >> 1) & 1) + 1;

    obj->tween_rotation(mode, args[ARG_ANGLE], (flags & 1) ? -1 : 1, args[ARG_TIME_OR_STEP]);
    return 1;
}

/* Script command: ends the tweens of the object's size or rotation, or waits for them (enum TweenControl). */
s8 ScriptTask::cmd_control_tweens(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ACTION
    };

    switch (args[ARG_ACTION])
    {
    /* TWEEN_END_SCALE stops both axes: it falls through to the x one */
    case TWEEN_END_SCALE:
        obj->stop_scale_y_tween();

    case TWEEN_END_SCALE_X:
        obj->stop_scale_x_tween();
        break;

    case TWEEN_END_SCALE_Y:
        obj->stop_scale_y_tween();
        break;

    case TWEEN_END_ROTATION:
        obj->stop_rotation_tween();
        break;

    /* both scale tweens: the y one first, then the x one */
    case TWEEN_WAIT_SCALE:
        if (!obj->scale_y_tween_running())
            break;

    case TWEEN_WAIT_SCALE_X:
        if (obj->scale_x_tween_running())
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        break;

    case TWEEN_WAIT_SCALE_Y:
        if (obj->scale_y_tween_running())
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        break;

    case TWEEN_WAIT_ROTATION:
        if (obj->rotation_tween_running())
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        break;
    }

    return 1;
}

/* ==========================================================================
 * Enemies' wandering, path and move points
 * ========================================================================== */

/* Script command: sets the two distances an enemy picks from when it wanders. Flags: bit 0 means tiles,
 * bit 1 its body. */
s8 ScriptTask::cmd_set_wander_lengths(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS
    };

    u32 flags = args[ARG_FLAGS];

    if ((flags & 2) != 0)
        obj = ((Enemy *)obj)->body;

    s16 scale = 1;
    flags &= 1;
    args++;
    if (flags != 0)
        scale = 16;

    FieldObjWander *wander = &obj->ai.params.wander;
    wander->length[0] = *args++ * scale;
    wander->length[1] = *args * scale;
    return 1;
}

/* Script command: sets the start or the destination (args[1]: bits of enum MovePoint) of the enemy's walk.
 * With args[0] set it is that of its body. */
s8 ScriptTask::cmd_set_move_points(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    if (*args++ != 0)
        obj = ((Enemy *)obj)->body;

    /* the arguments that are left */
    enum
    {
        ARG_FLAGS,
        ARG_X,
        ARG_Y,
        ARG_Z
    };

    if ((args[ARG_FLAGS] & MOVE_POINT_IN_TILES) != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
        args[ARG_Z] <<= 4;
    }

    switch (*args++)
    {
    case MOVE_POINT_START:
    case MOVE_POINT_START | MOVE_POINT_IN_TILES:
        obj->moveStartX = *args++;
        obj->moveStartY = *args++;
        obj->moveStartOffset = *args;
        break;

    case MOVE_POINT_DEST:
    case MOVE_POINT_DEST | MOVE_POINT_IN_TILES:
        obj->moveDestX = *args++;
        obj->moveDestY = *args;
        break;
    }

    return 1;
}

/* ==========================================================================
 * Changing rooms and the camera
 * ========================================================================== */

/* Script command: like ScriptTask::cmd_change_room, with the place in cells. */
s8 ScriptTask::cmd_change_room_cells(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ROOM,
        /* bit 0: the bros walk in from the edge, bit 1: a bro who is on his own stays where he is */
        ARG_FLAGS,
        ARG_DIR,
        ARG_X,
        ARG_Y,
        ARG_Z,
        ARG_MUSIC, /* ENTER_MUSIC_* or a song */
        ARG_SCRIPT /* -1: none */
    };

    args[ARG_X] <<= 12;
    args[ARG_Y] <<= 12;
    args[ARG_Z] = (args[ARG_Z] << 11) / 5;
    if (args[ARG_SCRIPT] == -1)
        args[ARG_SCRIPT] = 0;

    ROOM->change_room(args[ARG_ROOM], args[ARG_FLAGS] & 1, args[ARG_DIR], args[ARG_X], args[ARG_Y],
                      args[ARG_Z], 0, args[ARG_SCRIPT], args[ARG_MUSIC], (args[ARG_FLAGS] >> 1) & 1);
    return 0;
}

/* Script command: takes the bros to a place in another room. */
s8 ScriptTask::cmd_change_room(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ROOM,
        ARG_FLAGS, /* ROOM_* */
        ARG_DIR,
        ARG_X,
        ARG_Y,
        ARG_Z,
        ARG_MUSIC, /* ENTER_MUSIC_* or a song */
        ARG_SCRIPT /* -1: none */
    };

    args[ARG_X] *= ONE_PIXEL;
    args[ARG_Y] *= ONE_PIXEL;
    args[ARG_Z] *= ONE_PIXEL;
    if (args[ARG_SCRIPT] == -1)
        args[ARG_SCRIPT] = 0;

    ROOM->change_room(args[ARG_ROOM], args[ARG_FLAGS] & 1, args[ARG_DIR], args[ARG_X], args[ARG_Y],
                      args[ARG_Z], 0, args[ARG_SCRIPT], args[ARG_MUSIC], (args[ARG_FLAGS] >> 1) & 1);
    return 0;
}

/* Script command: scrolls the camera to (ARG_X, ARG_Y), in tiles when ARG_IN_TILES is set. ARG_FLAGS:
 * FROM_HERE, enum ScrollMode << 1 for ARG_SPEED_OR_TIME. */
s8 ScriptTask::cmd_scroll_camera(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_IN_TILES,
        ARG_FLAGS,
        ARG_X,
        ARG_Y,
        ARG_SPEED_OR_TIME
    };

    if (args[ARG_IN_TILES] != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
    }

    u32 mode = (args[ARG_FLAGS] >> 1) & 3;
    s32 flags = args[ARG_FLAGS];
    if (mode == SCROLL_BY_SPEED)
        args[ARG_SPEED_OR_TIME] = (args[ARG_SPEED_OR_TIME] & ARG_FRACTION)
                                      ? (args[ARG_SPEED_OR_TIME] & ARG_FRACTION_MASK) << 4
                                      : args[ARG_SPEED_OR_TIME] << 8;

    ROOM->start_scroll((flags >> 1) & 3, flags & FROM_HERE, args[ARG_X], args[ARG_Y],
                       args[ARG_SPEED_OR_TIME]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

/* Script command: how fast BG1 (ARG_BG1_SPEED) and BG2 (ARG_BG2_SPEED) follow the camera. With ARG_ONLY_X
 * = 1 only the sideways speeds change. It writes into gAreaEntryTable, which is in the ROM, so nothing
 * happens; the map code uses the copy gAreaLayerCfg. */
s8 ScriptTask::cmd_set_layer_speeds(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ONLY_X,
        ARG_BG1_SPEED,
        ARG_BG2_SPEED
    };

    s32 bg1Speed = args[ARG_BG1_SPEED];

    if (bg1Speed & 0x40)
    {
        bg1Speed &= 0x3F;
        bg1Speed = (bg1Speed >> 2) & 0xF;
    }
    else
    {
        bg1Speed = (bg1Speed > 1) ? 3 : 0;
    }

    s32 bg2Speed = args[ARG_BG2_SPEED];
    if (bg2Speed & 0x40)
    {
        bg2Speed &= 0x3F;
        bg2Speed = (bg2Speed >> 2) & 0xF;
    }
    else
    {
        bg2Speed = (bg2Speed > 1) ? 3 : 0;
    }

    AreaEntry *area = ROOM->area;
    area->layerMode = AREA_BG1_MODE | AREA_BG2_MOVABLE | (bg1Speed << 8) | (bg2Speed << 6) |
                      (args[ARG_ONLY_X] << 3) | args[ARG_ONLY_X];
    return 0;
}

/* Script command: scrolls the camera to the leading bro, at speed ARG_SPEED_OR_TIME, or in
 * ARG_SPEED_OR_TIME frames when ARG_IN_FRAMES is set. */
s8 ScriptTask::cmd_scroll_to_leader(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_IN_FRAMES,
        ARG_SPEED_OR_TIME
    };

    s32 x, y;

    if (args[ARG_IN_FRAMES] == 0)
        args[ARG_SPEED_OR_TIME] = (args[ARG_SPEED_OR_TIME] & ARG_FRACTION)
                                      ? (args[ARG_SPEED_OR_TIME] & ARG_FRACTION_MASK) << 4
                                      : args[ARG_SPEED_OR_TIME] << 8;

    ROOM->entry_screen_pos(ROOM->leader, &x, &y);
    ROOM->start_scroll(args[ARG_IN_FRAMES] + 1, 1, x - 120, y - 100, args[ARG_SPEED_OR_TIME]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

/* ==========================================================================
 * Waiting for motions, the map and the shake
 * ========================================================================== */

/* Script command: waits while a motion that this thread started runs. */
s8 ScriptTask::cmd_wait_motion(FieldObj *obj, ScriptThread *thread)
{
    MotionSlot *slot = gFieldScript->motions;

    for (s32 i = 0; i < 4; i++)
    {
        if (gFieldScript->motionMask & (1 << i))
        {
            if (obj != NULL)
            {
                if (obj->index + FIELD_THREAD_OBJECT == slot->owner)
                {
                    thread->pc = thread->cmdStart;
                    return 0;
                }
            }
            else if (gFieldScript->curThread == slot->owner)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
        }

        slot++;
    }

    return 1;
}

/* Script command: makes change ARG_CHANGE of the map. */
s8 ScriptTask::cmd_change_map(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_CHANGE
    };

    ROOM->map->make_change(args[ARG_CHANGE]);
    return 0;
}

/* Script command: starts animation ARG_ANIM of the map. */
s8 ScriptTask::cmd_start_map_animation(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM
    };

    ROOM->map->start_tile_anim(args[ARG_ANIM]);
    return 0;
}

/* Script command: starts palette animation ARG_ANIM of the map, one that does not run by itself. */
s8 ScriptTask::cmd_start_map_palette_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM
    };

    ROOM->map->start_palette_anim(args[ARG_ANIM]);
    return 1;
}

/* Script command: stops palette animation ARG_ANIM of the map; with ARG_RESTORE the palette gets its old
 * colors back. */
s8 ScriptTask::cmd_stop_map_palette_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ANIM,
        ARG_RESTORE
    };

    ROOM->map->stop_palette_anim(args[ARG_ANIM], args[ARG_RESTORE]);
    return 1;
}

/* Script command: lets the shake end once the offset is back near 0. */
s8 ScriptTask::cmd_stop_shake(ScriptThread *thread, s32 *args)
{
    gFieldScript->shakeMode = SHAKE_SETTLE;
    return 1;
}

/* Script command: waits until the shake is over. */
s8 ScriptTask::cmd_wait_shake(ScriptThread *thread, s32 *args)
{
    if (gFieldScript->shakeCount != 0 || gFieldScript->shakeMode != SHAKE_OFF)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: marks change ARG_CHANGE of the current map as made or not (ARG_MADE), for the next time
 * the map is loaded. */
s8 ScriptTask::cmd_set_map_change_flag(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_CHANGE,
        ARG_MADE
    };

    set_flag(NULL, NULL,
             MAP_CHANGE_FLAG_BASE + gMapChanges[gAreaLayerCfg.changeSet].list[args[ARG_CHANGE]].flag,
             args[ARG_MADE]);
    return 1;
}

/* Script command: bit 0 of the argument says whether the camera is centered; with bit 1 nothing changes. */
s8 ScriptTask::cmd_set_camera_centered(ScriptThread *thread, s32 *args)
{
    if (((*args >> 1) & 1) == 0)
    {
        ROOM->cameraCentered = *args & 1;
    }

    return 1;
}

/* ==========================================================================
 * Fades of the screen and the palettes
 * ========================================================================== */

/* Script command: fades the whole screen or starts a circle wipe (enum ScreenFade). */
s8 ScriptTask::cmd_fade_screen(ScriptThread *thread, s32 *args)
{
    u16 mode = 0;
    u16 color;
    s32 x, y;

    switch (*args++)
    {
    case SCREEN_FROM_BLACK:
        mode = FADE_IN;
        color = RGB_BLACK;
        break;

    case SCREEN_TO_BLACK:
        mode = FADE_OUT;
        color = RGB_BLACK;
        break;

    case SCREEN_FROM_WHITE:
        mode = FADE_IN;
        color = FADE_WHITE;
        break;

    case SCREEN_TO_WHITE:
        mode = FADE_OUT;
        color = FADE_WHITE;
        break;

    /* a circle that closes: mode 1, then the same start as an opening circle */
    case SCREEN_CIRCLE_CLOSES:
        mode = 1;

    case SCREEN_CIRCLE_OPENS:
        /* the circle is centered on the front bro */
        ROOM->entry_screen_pos(ROOM->front->index, &x, &y);
        ROOM->start_circle_wipe(FADE_CIRCLE_OPEN + mode, *args, x, y - 16);
        return 1;

    default:
        mode = *args;
        break;
    }

    /* the fade is started on all palettes */
    ROOM->start_fade(mode, *args, color, ALL_PALETTES, ALL_PALETTES);
    return 1;
}

/* Script command: like ScriptTask::cmd_fade_palettes_to_color with black or white. */
s8 ScriptTask::cmd_fade_palettes(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS, /* FADE_PALETTES_* */
        ARG_TIME,
        ARG_BG_MASK,
        ARG_OBJ_MASK
    };

    u32 flags = args[ARG_FLAGS];
    u16 color = flags & FADE_PALETTES_WHITE ? RGB_WHITE : RGB_BLACK;

    ROOM->start_fade(flags & FADE_PALETTES_OUT ? FADE_OUT : FADE_IN, args[ARG_TIME], color, args[ARG_BG_MASK],
                     args[ARG_OBJ_MASK]);
    return 1;
}

/* Script command: fades the palettes of the two masks to or from a color in ARG_TIME frames. */
s8 ScriptTask::cmd_fade_palettes_to_color(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FADE_OUT,
        ARG_TIME,
        ARG_RED,
        ARG_GREEN,
        ARG_BLUE,
        ARG_BG_MASK,
        ARG_OBJ_MASK
    };

    ROOM->start_fade(args[ARG_FADE_OUT] != 0 ? FADE_OUT : FADE_IN, args[ARG_TIME],
                     RGB(args[ARG_RED], args[ARG_GREEN], args[ARG_BLUE]), args[ARG_BG_MASK],
                     args[ARG_OBJ_MASK]);
    return 1;
}

/* Script command: waits until the running fade or wipe is over. */
s8 ScriptTask::cmd_wait_fade(ScriptThread *thread)
{
    if (ROOM->fade_running() == 1)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: puts the running fade on hold or goes on with it (enum FadeControl). */
s8 ScriptTask::cmd_control_fade(ScriptThread *thread, s32 *args)
{
    s32 mode = *args;

    switch (mode)
    {
    case FADE_GO_ON:
    case FADE_GO_BACK:
        ROOM->resume_fade(mode);
        break;

    case FADE_ON_HOLD:
        ROOM->hold_fade();
        break;
    }

    return 1;
}

/* ==========================================================================
 * Menus, the end of the game and the inventory
 * ========================================================================== */

/* Script command: opens menu args[0], the save menu for SCRIPT_SAVE_MENU. */
s8 ScriptTask::cmd_open_menu(ScriptThread *thread, s32 *args)
{
    if (*args != SCRIPT_SAVE_MENU)
        ROOM->request_menu(*args);
    else
        ROOM->request_save_menu();

    return 0;
}

/* Script command: asks for the Game Over screen or for the ending (enum GameEnd). */
s8 ScriptTask::cmd_end_game(ScriptThread *thread, s32 *args)
{
    switch (*args)
    {
    case END_WITH_GAME_OVER:
        ROOM->request_game_over();
        break;
    case END_WITH_ENDING:
        ROOM->request_ending();
        break;
    }

    return 1;
}

/* Script command: jumps to args[1] if the bros have no items and no gear (args[0] = 1), or some (0). */
s8 ScriptTask::cmd_branch_if_inventory_empty(ScriptThread *thread, s32 *args)
{
    u32 count = item_list_fill(NULL, ITEM_ANYWHERE, BAG_ITEMS);

    if (count == 0)
        count = gear_list_fill(GEAR_PANTS, NULL, 1);
    if (count == 0)
        count = gear_list_fill(GEAR_BADGES, NULL, 1);
    if ((count == 0) == *args++)
        thread->pc = *args;

    return 1;
}

/* Script command: whether the player may switch the leader. */
s8 ScriptTask::cmd_allow_switch(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ALLOWED
    };

    Room *room = (Room *)parent;
    u32 allowed = args[ARG_ALLOWED];

    room->maySwitch = allowed;
    return 1;
}

/* ==========================================================================
 * Bros together, spinning and pair moves
 * ========================================================================== */

/* Script command: waits until the bros are together. */
s8 ScriptTask::cmd_wait_bros_together(ScriptThread *thread, s32 *args)
{
    if (!ROOM->together)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: lets the spinning bros turn on the peg they touch, or be carried up by the whirlwind, or
 * waits until that is over (enum SpinControl). */
s8 ScriptTask::cmd_control_spin(ScriptThread *thread, s32 *args)
{
    s32 mode = (*args >> 1) & 0xF;

    /* the peg or the whirlwind; bit 0 set means wait until it is over */
    switch (mode)
    {
    case SPIN_ONTO_PEG >> 1:
        switch (*args & 1)
        {
        case SPIN_ONTO_PEG & 1:
            ROOM->bros_spin_onto_peg();
            break;

        case SPIN_WAIT_PEG & 1:
            if (ROOM->bros_on_peg())
            {
                thread->pc = thread->cmdStart;
                return 0;
            }

            break;
        }

        break;

    case SPIN_INTO_WHIRLWIND >> 1:
        switch (mode & *args)
        {
        case SPIN_INTO_WHIRLWIND & 1:
            ROOM->bros_spin_into_whirl();
            break;

        case SPIN_WAIT_WHIRLWIND & 1:
            if (ROOM->bros_in_whirl())
            {
                thread->pc = thread->cmdStart;
                return 0;
            }

            break;
        }

        break;
    }

    return 1;
}

/* Script command: starts one of the bros' special poses and moves; numbers below
 * PAIR_READY_SURF are pair moves as in ScriptTask::cmd_set_pair_move. */
s8 ScriptTask::cmd_control_pair(ScriptThread *thread, s32 *args)
{
    u32 mode = *args;

    switch (mode)
    {
    /* the surfing poses: get ready, start, end and stop */
    case PAIR_READY_SURF:
        ROOM->bros_ready_surf();
        break;
    case PAIR_START_SURF:
        ROOM->bros_start_surf();
        break;
    case PAIR_END_SURF:
        ROOM->bros_end_surf();
        break;

    /* surfing into a whirlpool */
    case PAIR_SURF_INTO_WHIRLPOOL:
        ROOM->bros_surf_into_whirlpool(1);
        break;
    case PAIR_HAMMER_COLOR:
        ROOM->set_hammer_color();
        break;
    case PAIR_END_TOOL:
        ROOM->front_bro_end_tool();
        break;
    case PAIR_STOP_SURF:
        ROOM->bros_stop_surf();
        break;

    /* the other numbers are pair moves */
    default:
        ROOM->bros_set_pair_move(mode, 0);
        break;
    }

    return 1;
}

/* Script command: sets what the bros are doing together (enum PairMove); 5 does nothing. */
s8 ScriptTask::cmd_set_pair_move(ScriptThread *thread, s32 *args)
{
    u32 mode = *args;

    if (mode != 5)
        ROOM->bros_set_pair_move_unstuck(mode);

    return 1;
}

/* ==========================================================================
 * Room effects, transitions and bros' actions
 * ========================================================================== */

/* Script command: an effect of the whole screen (enum RoomDisplay). */
s8 ScriptTask::cmd_room_display(ScriptThread *thread, s32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case DISPLAY_BATTLE_TRANSITION:
        ROOM->start_battle_transition(*args, 0);
        break;
    case DISPLAY_WAVES:
        ROOM->start_waves(0);
        break;
    case DISPLAY_NO_WAVES:
        ROOM->stop_waves();
        break;
    }

    return 1;
}

/* Script command: waits until the room's transition is over. */
s8 ScriptTask::cmd_wait_room_transition(ScriptThread *thread)
{
    if (ROOM->in_transition())
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: waits until neither bro is in the middle of an action. */
s8 ScriptTask::cmd_wait_bros_action(ScriptThread *thread)
{
    if (ROOM->bros_in_technique())
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: brings the defeated enemies of the room back if args[0] is 0. */
s8 ScriptTask::cmd_revive_enemies(ScriptThread *thread, s32 *args)
{
    if (*args == 0)
        ROOM->revive_enemies();

    return 1;
}

/* Script command: stores the direction (one of 8) from one entry to another in a script variable. */
s8 ScriptTask::cmd_set_var_direction(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_KIND, /* 0: with any other one the variable gets garbage */
        ARG_FROM,
        ARG_TO
    };

    Room *room = (Room *)parent;
    FieldObj *from = room->entries[args[ARG_FROM]];
    FieldObj *to = room->entries[args[ARG_TO]];
    u32 direction;

    if (args[ARG_KIND] == 0)
        direction = direction_octant(from->posX, from->posY, to->posX, to->posY);
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], direction);
    return 1;
}

/* Script command: stores the address of the map cell at (ARG_X, ARG_Y) in script variable ARG_VAR. The
 * point is in pixels when ARG_IN_PIXELS is set, else in cells. */
s8 ScriptTask::cmd_set_var_map_cell(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_IN_PIXELS,
        ARG_X,
        ARG_Y
    };

    if (args[ARG_IN_PIXELS] != 0)
    {
        args[ARG_X] >>= 4;
        args[ARG_Y] >>= 4;
    }

    MapTile *tile = ROOM->map->tile_at(args[ARG_X], args[ARG_Y]);
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], (s32)tile);
    return 1;
}

/* Script command: stores the keys pressed at the touched object in script variable ARG_VAR. */
s8 ScriptTask::cmd_set_var_contact_keys(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR
    };

    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[ARG_VAR], ROOM->contactKeys);
    return 1;
}

/* ==========================================================================
 * Watches and conditions
 * ========================================================================== */

/* Script command: says what a watch is about. args: the watch, flags, an entry index. With flag bit 1 the
 * entry is what has to be in box (flag bit 0), and an index past the last entry stands for the active
 * bro, or the leading one when it is odd. Without it the entry is the object the watch is for. */
s8 ScriptTask::cmd_set_watch_object(ScriptThread *thread, s32 *args)
{
    ScriptWatch *watch = &gFieldScript->watches[*args++];
    u32 flags = *args++;
    WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        if (*args >= ROOM->entryCount)
        {
            watch->useLeader = (*args & 1) != 0;
            box->entry = WATCH_BRO;
        }
        else
        {
            box->entry = *args;
        }
    }
    else
    {
        s32 entryId = *args;

        watch->obj = *(ROOM->entries + entryId);
    }

    return 1;
}

/* Script command: turns off watch args[1]. A nonzero args[0] does nothing. */
s8 ScriptTask::cmd_stop_watch(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    if (*args++ == 0)
        gFieldScript->watchMask &= ~(1 << *args);

    return 1;
}

/* Script command: jumps to ARG_PC if watch condition ARG_CONDITION answers ARG_EXPECT. */
s8 ScriptTask::cmd_branch_if_condition(FieldObj *obj, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_CONDITION,
        ARG_EXPECT,
        ARG_PC
    };

    ScriptWatch *watch = &gFieldScript->query;

    if (obj != NULL)
        watch->obj = obj;
    if (gScriptConditions[args[ARG_CONDITION]](ROOM, watch) == args[ARG_EXPECT])
        thread->pc = args[ARG_PC];

    return 1;
}

/* The thread waits until its object's move ends. */
void ScriptTask::wait_for_move(FieldObj *obj, ScriptThread *thread, u32 unused)
{
    thread->flags |= SCRIPT_WAIT_MOVE;
}

/* ==========================================================================
 * The side thread and the run of the field's scripts
 * ========================================================================== */

/* The task that runs the side thread */
SideScript::SideScript(u8 prio, const char *tag) : ScriptTask(prio, tag)
{
    gSideScript = this;
}

SideScript::~SideScript() {}

/* Updates the waits of the side thread. */
void SideScript::update_waits()
{
    ScriptThread *thread = &gFieldScript->threads[FIELD_THREAD_SIDE];

    if ((thread->flags & SCRIPT_WAIT_SCROLL) && ROOM->is_scrolling() == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
    if (thread->flags & SCRIPT_WAIT_TIMER)
        thread_count_wait(thread);
}

/* Runs the field's scripts for one frame: the waits and watches, the room's and the event threads, the
 * objects' own threads, then the shake, the motions and the text. */
void FieldScript::run()
{
    u8 *curThread = &gFieldScript->curThread;

    update_waits();
    *curThread = 0;

    ScriptThread *thread = gFieldScript->threads;
    do
    {
        /* a thread waiting for the camera's scroll: the room moves the scroll on */
        if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            ROOM->step_scroll();
        }
        else if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) == 0)
        {
            ScriptTask *owner = this;
            u8 idle = !(thread->flags & SCRIPT_RUNNING);

            if (!idle)
            {
                /* the thread runs its commands until it has to wait */
                u32 done = owner->next_command(NULL, thread);

                while (done == 0)
                {
                    s32 cmd[13];

                    script_fetch_command(thread, cmd, gGameVars, gFieldScript->vars, gGameVars->roomFlags,
                                         (u32 *)done);

                    if (owner->run_command(NULL, thread, cmd) == 0)
                    {
                        break;
                    }

                    done = owner->next_command(NULL, thread);
                }
            }
        }

        (*curThread)++;
        thread++;
    } while (*curThread <= FIELD_THREAD_EVENT_2);

    update_objects();
    step_shake();
    step_motions();

    /* the text box goes on with its text */
    if (gFieldText->state->openBoxes != 0)
    {
        gFieldText->state->openBoxes = gFieldText->update();
        gFieldText->scroll_step();
    }
}

/* ==========================================================================
 * Text windows and starting the scripts of a room
 * ========================================================================== */

/* Shows text in a window that is centered on the screen at height y and as wide as the text, or as `width`
 * tiles. */
void FieldScript::show_window(u16 y, u8 *text, u16 width)
{
    s32 top = y;
    u16 lines = gTextBoxHeights[0];

    if (width == 0)
        width = (((gFieldText->box_text_size(text, 0) >> 16) & 0xFF) + 7) >> 3;

    s32 x = 112 - (width + 2) * 4;
    if (x < 0)
        x = 10;
    else if (x > 232 - width * 8)
        x = 232 - width * 8;

    if (top < 0)
        top = 10;
    else if (top > 148 - lines * 8)
        top = 148 - lines * 8;

    const u8 *pal = gTextPalettes;
    if (gSys.gbPlayer != 0)
        pal += 32;

    CpuFastCopy(pal, BG_PALETTE(15), PALETTE_SIZE);
    gSys.bgPalDirty |= 1 << 15;
    gFieldText->box_open_text(4, x, top, width, lines, 0, TEXT_BOX_AUTO_CLOSE | 3, 0, text - 2);
}

/* Counts down the sprites shown over the text box and keeps those that follow an object above its head. */
void FieldScript::update_sprites()
{
    Emote *slot;
    s16 i;

    for (i = 0, slot = gFieldEmotes->entries; i < EMOTE_COUNT; i++, slot++)
    {
        if (gFieldEmotes->countdown(i))
        {
            if (slot->follow != 0)
            {
                s32 y;
                s32 x;
                Room *room = (Room *)parent;
                FieldObj *obj = room->entries[slot->object];

                room->entry_screen_pos(slot->object, &x, &y);
                y -= obj->spriteHeight;
                slot->offsetX = x;
                slot->offsetY = y;
            }

            gFieldEmotes->place(i);
        }
    }
}

/* Starts the scripts of a new room: each object's own one, and script `pc` in the room's thread. The
 * watches are held back for 16 frames. */
void FieldScript::start_room(ScriptAddr pc)
{
    gFieldScript->keysSet = 0;
    gFieldScript->keysThread = 0;
    gFieldScript->keys[2] = 0;
    gFieldScript->keys[1] = 0;
    gFieldScript->keys[0] = 0;
    gFieldScript->watchDelay = 16;

    ROOM->block_keys(0);
    Room *room = (Room *)parent;

    s16 left = room->entryCount;
    FieldObj **entry = room->entries;
    for (; left > 0; left--, entry++)
    {
        thread_start_script(&(*entry)->ai.thread, (*entry)->startScript, 0, SCRIPT_RUNNING, NO_CALLER);
    }

    run();
    thread_start_script(&gFieldScript->threads[FIELD_THREAD_ROOM], pc, 0, SCRIPT_RUNNING, NO_CALLER);
}

/* Starts script `pc` for entry `index` of the room on a free event thread. The object waits meanwhile,
 * and FIELD_VAR_TOUCH tells the script from where it was touched: from `dir`, or from above or below. */
void FieldScript::start_object_event(u8 index, ScriptAddr pc, u8 dir, u8 contact, u8 turns, u16 scriptId)
{
    s32 startArgs[2];
    FieldObj *obj = *(ROOM->entries + index);

    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    FieldScriptState *state = gFieldScript;
    s32 held = 0;

    /* the first event thread is busy: the second one takes the event, if events may overlap */
    if (state->threads[FIELD_THREAD_EVENT_1].flags & SCRIPT_RUNNING)
    {
        if (state->threads[FIELD_THREAD_EVENT_2].flags & SCRIPT_RUNNING)
            return;
        if (!state->eventsOverlap)
            return;

        held = 1;
    }

    /* the object is held for this event, and its heading is kept */
    state->heldMask |= 1 << held;
    state->heldObj[held] = index;
    gFieldScript->heldHeading[held] = obj->heading;

    /* the object's own script is suspended, and it stops moving */
    obj->ai.thread.flags = SCRIPT_SUSPENDED | obj->ai.thread.flags;
    obj->speedY = 0;
    obj->speedX = 0;

    if (contact != 0)
    {
        set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_TOUCH,
                contact + TOUCH_CONTACT);
    }
    else
    {
        /* the object turns toward the bro when its bit is set */
        if (obj->turnsToBro & turns)
            obj->set_dir(dir);

        set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_TOUCH, dir);
    }

    set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_START_ARG, index);
    cmd_start_thread(&gFieldScript->threads[FIELD_THREAD_EVENT_1], startArgs);
    gFieldScript->scriptId = scriptId;
}

/* Sets BG0 up as the text layer, with its tile map and tiles at the given offsets in VRAM. */
void FieldScript::init_text(u16 screenOfs, u16 charOfs)
{
    FieldScriptState *state = gFieldScript;
    u32 scroll;

    REG_BUF_BG0HOFS = scroll = 0;
    REG_BUF_BG0VOFS = scroll;
    REG_BUF_BG0CNT = BGCNT_SCREENBASE((screenOfs >> 11) & 0x1F) | BGCNT_CHARBASE(charOfs >> 14);
    gFieldText =
        new (HEAP_IWRAM, "AFMW", false) TextLayer(VRAM + TILE_SIZE_4BPP + charOfs, 599 * TILE_SIZE_4BPP, 6);
    gMemFill(NO_TEXT_TILES, BG_VRAM + screenOfs, BG_MAP_SIZE);
    gMemFill(0, BG_VRAM + charOfs, TILE_SIZE_4BPP);

    gFieldScript->mapBuf = heap_alloc_block(HEAP_EWRAM, BG_MAP_SIZE, "AMSW");
    gMemFill(NO_TEXT_TILES, gFieldScript->mapBuf, BG_MAP_SIZE);
    gFieldText->set_bg(0, 15, gFieldScript->mapBuf, 2, TEXT_BLANK_TILE, &state->vars[VAR_TEXT_NUMBER - 16],
                       (u16 *)&state->vars[FIELD_VAR_TEXT_ITEM - 16], &state->vars[FIELD_VAR_LEAD_HERO - 16]);
}

/* Clears the state of the scripts for a new room, except for the side thread. */
void FieldScript::reset()
{
    ScriptThread *thread = gFieldScript->threads;

    for (s16 i = 0; i <= 3; i++)
    {
        if (i != FIELD_THREAD_SIDE)
        {
            gMemFill(0, thread, sizeof(ScriptThread));
        }

        thread++;
    }

    CpuFill16(0, gFieldScript->heldObj, 2);
    gMemFill(0, gGameVars->roomFlags, 8);
    CpuFill16(0, gGameVars->roomVars8, 0x20);

    gFieldScript->eventsOverlap = 0;
    gFieldScript->brosMarked = 0;
    gFieldScript->heldMask = 0;
    gFieldScript->watchMask = 0;
    gFieldScript->watchDelay = 0;
    gFieldScript->unused55B_5 = 0;
    gFieldScript->shakeMode = SHAKE_OFF;
}

/* ==========================================================================
 * Waits, watches and the shake of the screen
 * ========================================================================== */

/* Lets the threads and objects go on whose waits are over, and starts the script of each watch whose
 * condition holds. */
void FieldScript::update_waits()
{
    s16 i = 3;
    ScriptThread *thread = gFieldScript->threads;
    u16 *flags = &thread->flags;

    /* the first three threads: a scroll that is over ends its wait, and timers count down */
    for (; i > 0; i--, flags += sizeof(ScriptThread) / 2, thread++)
    {
        if ((*flags & SCRIPT_WAIT_SCROLL) && ROOM->is_scrolling() == 0)
            *flags ^= SCRIPT_WAIT_SCROLL;
        if (*flags & SCRIPT_WAIT_TIMER)
            thread_count_wait(thread);
    }

    /* the objects: their waits end when their move, jump, animation or scroll is over */
    Room *room = (Room *)parent;

    i = room->entryCount;
    FieldObj **entry = room->entries;
    for (; i > 0; i--, entry++)
    {
        ScriptThread *objThread = &(*entry)->ai.thread;

        if ((objThread->flags & (SCRIPT_SUSPENDED | SCRIPT_PAUSED)) == 0)
        {
            if ((objThread->flags & SCRIPT_WAIT_MOVE) && (*entry)->move_running() == 0)
                objThread->flags ^= SCRIPT_WAIT_MOVE;
            if ((objThread->flags & SCRIPT_WAIT_MOTION) && !(*entry)->jump_running())
                objThread->flags ^= SCRIPT_WAIT_MOTION;
            if (objThread->flags & SCRIPT_WAIT_ANIM)
                count_anim(*entry, objThread);
            if ((objThread->flags & SCRIPT_WAIT_SCROLL) && ROOM->is_scrolling() == 0)
                objThread->flags ^= SCRIPT_WAIT_SCROLL;
            if (objThread->flags & SCRIPT_WAIT_TIMER)
                thread_count_wait(objThread);
        }
    }

    /* a watch delay runs down first; no watch is checked in this frame */
    if (gFieldScript->watchDelay != 0)
    {
        gFieldScript->watchDelay--;
        return;
    }

    ScriptWatch *next = gFieldScript->watches;

    u32 mask = gFieldScript->watchMask;

    /* each watch that is on waits out its delay, then starts its script when the condition holds */
    for (i = 0; mask != 0; i++)
    {
        if (mask & 1)
        {
            ScriptWatch *watch = next;
            Enemy *obj = (Enemy *)watch->obj;

            if (obj == NULL || obj->type != FIELD_OBJ_ENEMY || (obj->behaves && obj->afterBattle == 0))
            {
                if (watch->delay != 0)
                {
                    watch->delay--;
                }
                else if (gScriptConditions[watch->kind](ROOM, next) == watch->expect &&
                         (obj == NULL || (!obj->ai.busy && obj->active)))
                {
                    start_on_free(obj, watch->mode, watch->script);
                    gFieldScript->watchMask &= ~(1 << i);
                    obj->ai.thread.flags &= ~(FIELD_SCRIPT_BEHAVE | FIELD_SCRIPT_ENEMY_MOVES);
                }
            }
        }

        mask >>= 1;
        next++;
    }
}

/* Shakes the screen for one frame: the room's x or y offset swings between -shakeAmp and shakeAmp. */
void FieldScript::step_shake()
{
    s16 edge;
    s16 magnitude;
    s16 *offset;

    /* no shake is going on, so nothing moves */
    if (gFieldScript->shakeCount == 0 && gFieldScript->shakeMode == SHAKE_OFF)
        return;

    /* the shake is up and down or sideways, as it was started */
    if (gFieldScript->shakeVertical)
        offset = &ROOM->shakeY;
    else
        offset = &ROOM->shakeX;

    *offset += gFieldScript->shakeStep;
    if (*offset >= 0)
    {
        magnitude = *offset;
        edge = gFieldScript->shakeAmp;
    }
    else
    {
        magnitude = -*offset;
        edge = -gFieldScript->shakeAmp;
    }

    /* at the edge of the amplitude the shake turns back, and counts down */
    if (magnitude >= gFieldScript->shakeAmp)
    {
        if (gFieldScript->shakeCount != 0)
        {
            if (--gFieldScript->shakeCount == 0)
                gFieldScript->shakeMode = SHAKE_SETTLE;
        }

        *offset = edge;
        gFieldScript->shakeStep *= -1;
    }

    /* settling: once the offset is within one step of zero, the shake is off */
    if (gFieldScript->shakeMode == SHAKE_SETTLE)
    {
        edge = gFieldScript->shakeStep;
        magnitude = *offset;

        if (*offset < 0)
        {
            /* the same in both cases: only with the test do the registers come out right */
            if (edge != 0)
                magnitude *= -1;
            else
                magnitude *= -1;
        }

        if (edge < 0)
            edge *= -1;

        if (magnitude - edge <= 0)
        {
            ROOM->shakeY = 0;
            ROOM->shakeX = 0;
            gFieldScript->shakeMode = SHAKE_OFF;
        }
    }
}

/* ==========================================================================
 * Motions of the layers and the objects
 * ========================================================================== */

/* Moves each running motion one step toward its target; it ends when both axes have arrived. Motions 1
 * and 2 are the offsets of the map's layers. */
void FieldScript::step_motions()
{
    MotionSlot *slot = gFieldScript->motions;
    s32 i = 0;

    /* each of the four motion slots that is running moves */
    for (; i <= 3; slot++, i++)
    {
        if (gFieldScript->motionMask & (1 << i))
        {
            /* bit 0: x has arrived, bit 1: y has */
            s16 arrived = 0;

            /* x goes on by its speed, and stops at its limit */
            if (slot->vx >= 0)
            {
                if (slot->x - slot->xBase >= ONE_PIXEL)
                    slot->xBase = slot->x & ~PIXEL_FRAC_MASK;

                slot->x += slot->vx;

                if (slot->xLim * ONE_PIXEL <= slot->x)
                {
                    slot->x = slot->xLim * ONE_PIXEL;
                    arrived = 1;
                }
            }
            else
            {
                if (slot->xBase - slot->x >= ONE_PIXEL)
                    slot->xBase = slot->x & ~PIXEL_FRAC_MASK;

                slot->x += slot->vx;

                if (slot->xLim * ONE_PIXEL >= slot->x)
                {
                    slot->x = slot->xLim * ONE_PIXEL;
                    arrived = 1;
                }
            }

            if (slot->vy >= 0)
            {
                if (slot->y - slot->yBase >= ONE_PIXEL)
                    slot->yBase = slot->y & ~PIXEL_FRAC_MASK;

                slot->y += slot->vy;

                if (slot->yLim * ONE_PIXEL <= slot->y)
                {
                    slot->y = slot->yLim * ONE_PIXEL;
                    arrived |= 2;
                }
            }
            else
            {
                if (slot->yBase - slot->y >= ONE_PIXEL)
                    slot->yBase = slot->y & ~PIXEL_FRAC_MASK;

                slot->y += slot->vy;

                if (slot->yLim * ONE_PIXEL >= slot->y)
                {
                    slot->y = slot->yLim * ONE_PIXEL;
                    arrived |= 2;
                }
            }

            switch (i)
            {
            case 1:
            case 2:
                (ROOM->map)->move_layer(i - 1, (slot->x - slot->xBase) / 256, (slot->y - slot->yBase) / 256);
            }

            /* both axes arrived: the motion ends */
            if (arrived == 3)
                gFieldScript->motionMask &= ~(1 << i);
        }
    }
}

/* ==========================================================================
 * Clearing the text box and starting events
 * ========================================================================== */

FieldScript::~FieldScript()
{
    text_system_close();
    heap_free(gFieldScript);
}

/* Removes the field's message (text box 4) from the screen. */
void FieldScript::clear_text_box()
{
    gFieldText->box_close(4);
    gFieldText->copy_maps(16);
}

/* Starts script `pc` on a free event thread, with `arg` in FIELD_VAR_START_ARG. */
void FieldScript::start_event(ScriptAddr pc, u8 arg, u16 scriptId)
{
    s32 startArgs[2];

    if (gFieldScript->threads[FIELD_THREAD_EVENT_1].flags & SCRIPT_RUNNING)
    {
        if (gFieldScript->threads[FIELD_THREAD_EVENT_2].flags & SCRIPT_RUNNING)
            return;
        if (!gFieldScript->eventsOverlap)
            return;
    }

    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    set_var(gFieldScript->vars, NULL, gGameVars->roomFlags, NULL, FIELD_VAR_START_ARG, arg);
    cmd_start_thread(&gFieldScript->threads[FIELD_THREAD_EVENT_1], startArgs);
    gFieldScript->scriptId = scriptId;
}

/* Ends what entry idx of the room is doing for its script and starts script `pc` in its thread. */
void FieldScript::restart_object(u8 idx, ScriptAddr pc)
{
    FieldObj *obj = *(ROOM->entries + idx);
    ScriptThread *thread = &obj->ai.thread;

    script_stop_waited_for(thread, obj);
    thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
}

/* Makes the table of the sprites shown over the text box, and says which tiles the script timer is drawn
 * with. */
void FieldScript::init_sprites(u16 timerTile, u8 timerPalette)
{
    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    gFieldEmotes = new (HEAP_IWRAM, "AFBW", false) Emotes();
}

/* Frees the text layer and the sprites shown over the text box. */
void FieldScript::free_text()
{
    heap_free(gFieldScript->mapBuf);
    gFieldScript->mapBuf = NULL;

    if (gFieldText != NULL)
    {
        delete gFieldText;
        gFieldText = NULL;
    }

    if (gFieldEmotes != NULL)
    {
        delete gFieldEmotes;
        gFieldEmotes = NULL;
    }
}
