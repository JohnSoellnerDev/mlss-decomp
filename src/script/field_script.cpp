/* The scripts of the field: their task and threads, and their commands for objects, the bros, the camera, the
 * map, the display and other rooms. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_spin_jump.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_surf.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/bros/bros_water.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "script/field_anim_cmds.h"
#include "script/field_event_cmds.h"
#include "script/field_inline.h"
#include "script/field_object_cmds.h"
#include "script/field_room_cmds.h"
#include "script/field_script.h"
#include "script/field_threads.h"
#include "script/script_commands.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "script/text_cmds.h"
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

enum ObjectFlag
{
    OBJECT_FLAG_VISIBLE,
    OBJECT_FLAG_ACTIVE_AND_VISIBLE,
    OBJECT_FLAG_STOPPED_BY_TILES,

    OBJECT_FLAG_DEPTH,            /* 1, 2: below or above the leading bro, 0: the usual layer */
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

enum ObjectValue
{
    OBJECT_DEPTH,     /* the depth layer below or above (args[1]) that of object args[2] */
    OBJECT_SPEED,     /* its walking speed (args[1] = 0) or that of its animation */
    OBJECT_COLLISION, /* the collision flags with a bit in args[2] become args[1] */
    OBJECT_TRIGGER,
    OBJECT_BOX_Y /* how far its box is moved along y */
};

struct ObjPlaySpriteCmd
{
    u8 sprite; /* number in the object's table */
    u8 filler1[3];
    s32 anim;
    u8 flip;
    u8 filler9[3];
    s32 times; /* how often it plays while the script waits; 0: the script goes on at once */
};

struct PathPointCmd
{
    /* bit 0: x, y and z are in cells; above it 1: they are relative to the point before, or to the object */
    s32 flags;
    s32 number;
    s32 x;
    s32 y;
    s32 z; /* PATH_KEEP_Z: the object's height */
};

#define PATH_KEEP_Z 0x8000

struct ScrollToEntryCmd
{
    s32 flags; /* bit 0: x and y are in cells, 1-2: what `speed` is */
    s32 entry;
    s32 x; /* from the object */
    s32 y;
    s32 speed; /* a speed or the number of frames */
};

extern void *const gFieldBehaviours[];

#define FIELD_BEHAVIOUR_COUNT 0x34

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
    ENTRY_COLLISION /* the collision flags with a bit in args[2] become bit 15 */
};

#define CAMERA_TARGET_LEAD 0xFF

struct EntryPlaySpriteCmd
{
    s32 entry;
    u8 sprite;
    u8 filler5[3];
    s32 anim;
    u8 flip;
    u8 fillerD[3];
    s32 times;
};

enum EntryQuestion
{
    IS_ENTRY_VISIBLE,
    IS_ENTRY_BUSY,      /* it runs a script */
    IS_ENTRY_AT_OBJECT, /* it touches one */
    IS_ENTRY_AT_WALL,
    IS_ENTRY_AT_BRO,
    IS_ENTRY_ACTIVE
};

/* A move on a circle to a point or an object. It is flat: the object keeps its place on one axis. */
struct SwingToPointCmd
{
    /* bit 0: which way round, 1: the point is relative, 2-3: what `speed` is, 4: the point is in cells */
    s32 flags;
    s32 keptAxis; /* 0 x, 1 y, 2 z */
    s32 first;    /* the point on the first other axis */
    s32 second;   /* and on the second */
    u16 angle;
    u16 filler12;
    s32 speed; /* a speed (0: the object's own) or the number of frames */
};

enum SwingAxis
{
    SWING_KEEPS_X,
    SWING_KEEPS_Y,
    SWING_KEEPS_Z
};

struct SwingToEntryCmd
{
    s32 flags; /* bit 0: which way round, 1-2: what `speed` is */
    s32 keptAxis;
    s32 entry;
    u16 angle;
    u16 fillerE;
    s32 speed;
};

enum TurnObject
{
    TURN_TO_DIRECTION, /* args[1] */
    TURN_BY,           /* args[1] eighths of a turn */
    TURN_TO_OBJECT,    /* args[1], -1: the leading bro */
    TURN_ANYWHERE
};

enum BehaviourValue
{
    BEHAVIOUR_PATH_COUNT,
    BEHAVIOUR_ARC_POS,
    BEHAVIOUR_ARC_STEP,
    BEHAVIOUR_EDGE_MARGIN,
    BEHAVIOUR_WAIT_STATE,
    BEHAVIOUR_PATH_MODE,
    BEHAVIOUR_PATH_RANDOM,
    BEHAVIOUR_LINK
};

enum BehaviourValues
{
    BEHAVIOUR_ANIM_SPEEDS,
    BEHAVIOUR_SPEEDS,
    BEHAVIOUR_WAITS,
    BEHAVIOUR_HOPS_IN_CELLS,
    BEHAVIOUR_HOP_HEIGHTS,
    BEHAVIOUR_JUMP_SPEEDS,
    BEHAVIOUR_JUMP_GRAVITIES,
    BEHAVIOUR_ORBIT_RADII,
    BEHAVIOUR_ORBIT_TIMES,

    BEHAVIOUR_RAW_ANIM_SPEEDS, /* as they are, without fractions */
    BEHAVIOUR_RAW_SPEEDS
};

#define ALL_AREAS 0x3FF /* cmd_set_enemy_defeated */

/* Arguments of cmd_set_var_object_property */
struct ObjectPropCmd
{
    s16 var; /* variable to set */
    u8 filler2[2];
    s32 property; /* enum ObjectProperty */
    s32 object;   /* index into the room's entries */
};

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
    BROS_JOIN_AT_ONCE = 4,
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

extern struct SideScript *gSideScript;

/* ScriptTask::cmd_start_thread kind: event thread 1, else 2 */
#define START_THREAD_1_OR_2 2

/* A tile of the text layer that stays empty */
#define TEXT_BLANK_TILE 0x180

#define NO_TEXT_TILES (TEXT_BLANK_TILE << 16 | TEXT_BLANK_TILE)

/* Arguments of ScriptTask::cmd_change_room and cmd_change_room_cells */
struct ChangeRoomArgs
{
    u16 room;
    s32 flags; /* bit 0: the bros walk in from the edge, bit 1: a bro who is on his own stays where he is */
    u8 dir;
    s32 x;
    s32 y;
    s32 z;
    s8 music;   /* ENTER_MUSIC_* or a song */
    s32 script; /* -1: none */
};

/* Arguments of cmd_place_at_point */
struct PlaceArgs
{
    s32 inTiles; /* nonzero: x/y/z are in 16-pixel tiles; low 4 bits clear: on the tile's centre */
    s32 x;
    s32 y;
    s32 z;
    s32 unused;
    s32 warp;     /* FieldObj::place's copy flag: the position becomes the object's base too */
    s32 relative; /* add to the object's position instead of setting it */
};

/* Arguments of ScriptTask::cmd_set_var_direction; from and to are entries of the room */
struct VarDirCmd
{
    s16 var;
    s32 flag;
    s32 from;
    s32 to;
};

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
    PAIR_HAMMER_COLOUR,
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

static u16 bg2_speed_bits(s32 speed)
{
    return (speed << 6) | AREA_BG1_MODE | AREA_BG2_MOVABLE;
}

static u16 bg1_speed_bits(s32 speed)
{
    return speed * ONE_PIXEL;
}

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

struct EntryChangeSpriteCmd
{
    s32 entry;
    u8 sprite; /* number in the object's table */
    u8 filler5[3];
    s32 anim;
    u8 flip;
    u8 fillerD[3];
    s32 times; /* how often it plays while the script waits; 0: the script goes on at once */
};

enum PaletteAnimControl
{
    PALETTE_ANIM_END,
    PALETTE_ANIM_STOP, /* for a while */
    PALETTE_ANIM_GO_ON
};

#define NO_LEADER 0xFF /* ScriptTask::cmd_set_leader: the player loses control */
#define SAME_ANIM 0xFF

/* One frame of the room's objects: first the script of each, then what moves it: its script, its behaviour
 * or the camera the script waits for. */
void ScriptTask::update_objects()
{
    struct Room *room;
    s16 count;
    s16 i;
    struct FieldObj *obj;
    struct FieldObj *moved;
    struct FieldObj *scripted;
    struct ScriptThread *thread;
    s32 cmdArgs[13];
    struct FieldObj **entry;
    struct Enemy *actor;

    room = (struct Room *)parent;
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
        if (!(thread->flags & 1))
            continue;

        while (!next_command(scripted, thread))
        {
            script_fetch_command(thread, cmdArgs, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
            if (run_command(scripted, thread, cmdArgs) == 0)
                break;
        }
    }

    for (i = ((struct Room *)parent)->entryCount, entry = ((struct Room *)parent)->entries; i > 0;
         i--, entry++)
    {
        moved = *entry;
        thread = &moved->ai.thread;
        moved->step_tweens();

        if ((thread->flags & (SCRIPT_WAIT_MOVE | SCRIPT_WAIT_MOTION)) &&
            !(thread->flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)))
        {
            if (!(*entry)->disabled)
                (*entry)->step_move(((struct Room *)parent)->entries);
        }
        else if ((thread->flags & (FIELD_SCRIPT_BEHAVE | SCRIPT_SUSPENDED | SCRIPT_PAUSED)) ==
                 FIELD_SCRIPT_BEHAVE)
        {
            actor = (struct Enemy *)*entry;
            if (actor->active &&
                (!actor->disabled ||
                 (actor->type == FIELD_OBJ_ENEMY && actor->body != NULL && actor->body->active)) &&
                (actor->type != FIELD_OBJ_ENEMY || (actor->behaves && actor->afterBattle == 0)))
            {
                actor->ai.state((struct Room *)parent, actor);
            }
        }
        else if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            if (!(*entry)->disabled)
                ((struct Room *)parent)->step_scroll();
        }
    }
}

/* SCRIPT_WAIT_ANIM: once the animation has played waitTimer times the object stands again
 * (FIELD_SCRIPT_THEN_IDLE) or goes back to the one it had. */
void ScriptTask::count_anim(struct FieldObj *obj, struct ScriptThread *thread)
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
void ScriptTask::start_on_free(struct FieldObj *obj, u8 mode, u32 pc)
{
    struct ScriptThread *thread;

    switch (mode)
    {
    case PLACE_OBJECT:
        if (obj != NULL && !(obj->ai.thread.flags & 1))
            thread_start_script(&obj->ai.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_EVENT_1:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (!(thread->flags & 1))
        {
            struct Room *room;

            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

            room = (struct Room *)parent;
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
                ((struct Room *)parent)->block_keys(KEYS_ALL);

            break;
        }
        /* fall through */

    case PLACE_EVENT_2:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (!(thread->flags & 1) && gFieldScript->eventsOverlap)
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_ROOM:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        if (!(thread->flags & 1))
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_SIDE:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        if (!(thread->flags & 1))
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    default:
        if (obj != NULL && !(obj->ai.thread.flags & 1))
        {
            thread_start_script(&obj->ai.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (!(thread->flags & 1))
        {
            struct Room *room;

            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);

            room = (struct Room *)parent;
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
                ((struct Room *)parent)->block_keys(KEYS_ALL);

            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (!(thread->flags & 1) && gFieldScript->eventsOverlap)
        {
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        if (!(thread->flags & 1))
        {
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
            break;
        }

        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        if (!(thread->flags & 1))
            thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
        break;
    }
}

/* Returns 0 when the thread has a command to run. At the end of its script the caller and the object that
 * waited for it go on and the queued script starts; without one the bros and keys are free again. obj is
 * NULL for the threads of the room. */
bool ScriptTask::next_command(struct FieldObj *obj, struct ScriptThread *thread)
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
            caller = &(*(((struct Room *)parent)->entries + (id - FIELD_THREAD_OBJECT)))->ai.thread;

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
            held = *(((struct Room *)parent)->entries + state->heldObj[event]);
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
        struct Room *room = (struct Room *)parent;

        room->entries[0]->stoppedByObjs |= ~gFieldScript->brosMarked & 1;
        room->entries[1]->stoppedByObjs |= ~gFieldScript->brosMarked >> 1 & cur;
    }

    if (!gFieldScript->keysSet)
    {
        if (gFieldScript->curThread == FIELD_THREAD_EVENT_1)
            ((struct Room *)parent)->block_keys(0);
    }
    else if (!gFieldScript->keysForAll && gFieldScript->keysThread == gFieldScript->curThread)
    {
        ((struct Room *)parent)->block_keys(gFieldScript->keys[0]);
        gFieldScript->keysSet = gFieldScript->keysForAll = gFieldScript->keys[0] != 0;
        gFieldScript->keysThread = 0;
    }

    return true;
}

/* Runs the command the thread has read. Returns 0 when the thread waits. obj is the object whose script it
 * is. */
s8 ScriptTask::run_command(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    switch (thread->command)
    {
    case CMD_END:
        return cmd_end(thread);

    case CMD_RETURN:
        return cmd_return(thread);

    case CMD_BRANCH_OR_CALL:
        return cmd_branch_or_call(thread, args);

    case CMD_WAIT:
        return cmd_wait(thread, args);

    case CMD_START_SCRIPT:
        return cmd_start_object_script(obj, thread, args, gFieldScript->curThread);

    case CMD_PAUSE_SCRIPT:
        return cmd_pause_object_script(thread, args);

    case CMD_WAIT_SCRIPT:
        return cmd_wait_object_script(obj, thread, args, gFieldScript->curThread,
                                      ((struct Room *)parent)->entryCount);

    case CMD_STOP_SCRIPT:
        return cmd_stop_object_script(thread, args);

    case CMD_ALLOW_SECOND_EVENT:
        return cmd_allow_second_event(thread, args);

    case CMD_START_THREAD:
        return cmd_start_thread(thread, args);

    case CMD_STOP_THREAD:
        return cmd_stop_thread(thread, args);

    case CMD_BRANCH_IF_THREAD_RUNS:
        return cmd_branch_if_thread_runs(thread, args);

    case CMD_SET_VAR_THREAD_RUNS:
        return cmd_set_var_thread_runs(thread, args, gFieldScript->vars);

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

    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(gFieldText, thread, (struct TextBoxCmd *)args);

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
        gFieldText->scroll_start(args[0], args[1], args[2], args[3]);
        break;

    case CMD_MUSIC:
        return cmd_music(thread, args);

    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(thread, args);

    case CMD_SOUND:
        return cmd_sound(thread, args);

    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(thread, args);

    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(gFieldText, thread, args);

    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(thread, args);

    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(thread, (s16 *)args, gFieldScript->vars);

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

    case CMD_FADE:
        return cmd_fade_screen(thread, args);

    case CMD_FADE_PALETTES:
        return cmd_fade_palettes(thread, args);

    case CMD_FADE_PALETTES_TO_COLOUR:
        return cmd_fade_palettes_to_colour(thread, args);

    case CMD_WAIT_FADE:
        return cmd_wait_fade(thread);

    case CMD_CONTROL_FADE:
        return cmd_control_fade(thread, args);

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
        return cmd_set_var(thread, (struct SetVarCmd *)args, gFieldScript->vars, gGameVars->roomFlags, NULL);

    case CMD_PRESS_KEYS:
        return cmd_press_keys(thread, args);

    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(thread, (struct SetVarKeysCmd *)args, gFieldScript->vars);

    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(thread, (struct VarCmd *)args, gFieldScript->vars);

    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(thread, (struct BranchIfKeysCmd *)args);

    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(thread, (struct BranchIfKeysCmd *)args);

    case CMD_TURN_DPAD:
        return cmd_turn_dpad(thread, (u8 *)args);

    case CMD_SET_KEY_SOUNDS:
        return cmd_set_key_sounds(thread, (u16 *)args);

    case CMD_BRANCH_IF:
        return cmd_branch_if(thread, (struct BranchIfCmd *)args);

    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(thread, (struct VarCmd *)args, gFieldScript->vars);

    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(thread, args);

    case CMD_LOOP_START:
        return cmd_loop_start(thread, args);

    case CMD_SWITCH:
        return cmd_switch(thread, args);

    case CMD_LOOP_LEAVE:
        return cmd_loop_leave(thread);

    case CMD_LOOP_NEXT:
        return cmd_loop_next(thread, (struct LoopNextCmd *)args);

    case CMD_CASE:
        return cmd_case(thread, (struct CaseCmd *)args);

    case CMD_SYSTEM:
        return cmd_system(thread, args);

    case CMD_RUMBLE:
        return cmd_rumble(thread, args);

    case CMD_SET_VAR_LANGUAGE:
        return cmd_set_var_language(thread, (struct VarCmd *)args, gFieldScript->vars);

    case CMD_BRANCH_IF_LAST_SCRIPT:
        return cmd_branch_if_last_script(thread, args);

    case CMD_BRANCH:
        return cmd_branch(thread, args);

    case FIELD_CMD_SET_OBJECT_FLAG:
        return cmd_set_object_flag((struct Enemy *)obj, thread, args);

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
        obj->set_box_size(args[0], args[1], args[3], args[2]);
        break;

    case FIELD_CMD_USE_UP_BLOCK:
        return cmd_use_up_block(obj, thread, args);

    case FIELD_CMD_SHOW_POPUP:
    {
        struct Room *room = (struct Room *)parent;

        room->show_popup_above(room->entries[args[0]], args[1], args[2] != 0, args[3], false);
        break;
    }

    case FIELD_CMD_SET_PRIORITY:
        obj->set_priority(args[0], args[1]);
        break;

    case FIELD_CMD_SET_AUTO_PRIORITY:
        obj->set_auto_priority();
        break;

    case FIELD_CMD_REPLACE_PALETTE:
        room_replace_palette((s32)parent, 0, args[0], args[1]);
        break;

    case FIELD_CMD_RESTORE_SPRITE:
        obj->undo_override_0();
        break;

    case FIELD_CMD_SET_STATE:
        obj->set_state(args[0]);
        break;

    case FIELD_CMD_SET_LEADER:
        return cmd_set_leader(thread, args);

    case FIELD_CMD_SET_CAMERA_TARGET:
        return cmd_set_camera_target(thread, args);

    case FIELD_CMD_PLAY_SPRITE_ANIM:
        return cmd_play_sprite_anim(obj, thread, args);

    case FIELD_CMD_SHOW_SPRITE_ANIM:
        return cmd_show_sprite_anim(obj, thread, args);

    case FIELD_CMD_ENTRY_PLAY_SPRITE_ANIM:
        return cmd_entry_play_sprite_anim(thread, (struct EntryChangeSpriteCmd *)args);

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
        return cmd_entry_play_sprite_anim_then_idle(thread, (struct EntryPlaySpriteCmd *)args);

    case FIELD_CMD_SET_PARTY_SPRITE:
        return cmd_set_party_sprite(thread, args);

    case FIELD_CMD_LOAD_SPRITE:
        return cmd_set_palette_anim(obj, thread, (u16 *)args);

    case FIELD_CMD_CONTROL_SPRITE:
        return cmd_control_palette_anim(obj, thread, args);

    case FIELD_CMD_ENTRY_LOAD_SPRITE:
        return cmd_entry_set_palette_anim(thread, args);

    case FIELD_CMD_ENTRY_CONTROL_SPRITE:
        return cmd_entry_control_palette_anim(thread, args);

    case FIELD_CMD_BLOCK_KEYS:
        return cmd_block_keys(obj, thread, args);

    case FIELD_CMD_BRANCH_IF_ENTRY:
        return cmd_branch_if_entry(thread, args);

    case FIELD_CMD_MOVE_OBJECT:
        return cmd_move_object(obj, thread, args);

    case FIELD_CMD_SWING_TO_POINT:
        return cmd_swing_to_point(obj, thread, (struct SwingToPointCmd *)args);

    case FIELD_CMD_SWING_TO_ENTRY:
        return cmd_swing_to_entry(obj, thread, (struct SwingToEntryCmd *)args);

    case FIELD_CMD_PLACE_AT_POINT:
        return cmd_place_at_point(obj, thread, (struct PlaceArgs *)args);

    case FIELD_CMD_MOVE_BESIDE_ENTRY:
        return cmd_move_beside_entry(obj, thread, args);

    case FIELD_CMD_JUMP:
        return cmd_jump(obj, thread, args);

    case FIELD_CMD_BRANCH_IF_JUMPING:
        return cmd_branch_if_jumping(obj, thread, args);

    case FIELD_CMD_BRANCH_IF_ENTRY_JUMPING:
        return cmd_branch_if_entry_jumping(thread, args);

    case FIELD_CMD_TURN_OBJECT:
        return cmd_turn_object(obj, thread, args);

    case FIELD_CMD_TWEEN_SCALE:
        return cmd_tween_scale(obj, thread, args);

    case FIELD_CMD_TWEEN_ROTATION:
        return cmd_tween_rotation(obj, thread, args);

    case FIELD_CMD_CONTROL_TWEENS:
        return cmd_control_tweens(obj, thread, args);

    case FIELD_CMD_SET_WANDER_AREA:
        return cmd_set_wander_area(obj, thread, args);

    case FIELD_CMD_SET_PATH_POINT:
        return cmd_set_path_point(obj, thread, (struct PathPointCmd *)args);

    case FIELD_CMD_SET_WANDER_LENGTHS:
        return cmd_set_wander_lengths((struct Enemy *)obj, thread, args);

    case FIELD_CMD_SET_ORBIT_SECTORS:
        return cmd_set_orbit_sectors((struct Enemy *)obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR_VALUE:
        return cmd_set_behaviour_value((struct Enemy *)obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR_VALUES:
        return cmd_set_behaviour_values((struct Enemy *)obj, thread, args);

    case FIELD_CMD_SET_MOVE_POINTS:
        return cmd_set_move_points((struct Enemy *)obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR:
        return cmd_set_behaviour(obj, thread, args);

    case FIELD_CMD_SET_BEHAVIOUR_AND_SENSOR:
        return cmd_set_behaviour_and_sensor((struct Enemy *)obj, thread, args);

    case FIELD_CMD_CHANGE_ROOM_CELLS:
        return cmd_change_room_cells(thread, (struct ChangeRoomArgs *)args);

    case FIELD_CMD_CHANGE_ROOM:
        return cmd_change_room(thread, (struct ChangeRoomArgs *)args);

    case FIELD_CMD_SCROLL_CAMERA:
        return cmd_scroll_camera(thread, args);

    case FIELD_CMD_SCROLL_TO_ENTRY:
        return cmd_scroll_to_entry(thread, (struct ScrollToEntryCmd *)args);

    case FIELD_CMD_SET_LAYER_SPEEDS:
        return cmd_set_layer_speeds(thread, args);

    case FIELD_CMD_SCROLL_TO_LEADER:
        return cmd_scroll_to_leader(thread, args);

    case FIELD_CMD_START_MOTION:
        return cmd_start_motion(obj, thread, args);

    case FIELD_CMD_WAIT_MOTION:
        return cmd_wait_motion(obj, thread);

    case FIELD_CMD_CHANGE_MAP:
        return cmd_change_map(thread, (u16 *)args);

    case FIELD_CMD_START_MAP_ANIMATION:
        return cmd_start_map_animation(thread, (u16 *)args);

    case FIELD_CMD_START_MAP_PALETTE_ANIM:
        return cmd_start_map_palette_anim(thread, (u8 *)args);

    case FIELD_CMD_STOP_MAP_PALETTE_ANIM:
        return cmd_stop_map_palette_anim(thread, (u8 *)args);

    case FIELD_CMD_START_SHAKE:
        return cmd_start_shake(thread, args);

    case FIELD_CMD_STOP_SHAKE:
        return cmd_stop_shake(thread, args);

    case FIELD_CMD_WAIT_SHAKE:
        return cmd_wait_shake(thread, args);

    case FIELD_CMD_SET_MAP_CHANGE_FLAG:
        return cmd_set_map_change_flag(thread, args);

    case FIELD_CMD_SET_CAMERA_CENTERED:
        return cmd_set_camera_centered(thread, args);

    case FIELD_CMD_START_BATTLE:
    {
        struct Room *room = (struct Room *)parent;
        u32 id = args[0];
        u8 index;

        if (args[1] != SCRIPT_OWN_OBJECT)
            index = args[1];
        else
            index = gFieldScript->vars[FIELD_VAR_START_ARG - 16];

        room->set_battle(id, index, 0, args[2], args[3], args[4], args[5] & 1, (args[5] >> 1) & 1,
                         (args[5] >> 2) & 1, args[6]);
        return 0;
    }

    case FIELD_CMD_START_MINIGAME:
        ((struct Room *)parent)->request_minigame(args[0]);
        return 0;

    case FIELD_CMD_OPEN_MAP:
        ((struct Room *)parent)->request_map();
        return 0;

    case FIELD_CMD_OPEN_MENU:
        return cmd_open_menu(thread, args);

    case FIELD_CMD_END_GAME:
        return cmd_end_game(thread, args);

    case FIELD_CMD_BRANCH_IF_INVENTORY_EMPTY:
        return cmd_branch_if_inventory_empty(thread, args);

    case FIELD_CMD_OPEN_SHOP:
        ((struct Room *)parent)->request_shop(args[0], args[1]);
        return 0;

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

    case FIELD_CMD_ROOM_DISPLAY:
        return cmd_room_display(thread, args);

    case FIELD_CMD_WAIT_ROOM_TRANSITION:
        return cmd_wait_room_transition(thread);

    case FIELD_CMD_SET_ENEMY_DEFEATED:
        return cmd_set_enemy_defeated(thread, args);

    case FIELD_CMD_SELECT_BUTTON:
        ((struct Room *)parent)->bro_select_button(args[0], args[1]);
        break;

    case FIELD_CMD_FORCE_ICONS:
        ((struct Room *)parent)->iconsForce = args[0];
        break;

    case FIELD_CMD_END_PAIR_MOVE:
        ((struct Room *)parent)->bros_end_pair_move(args[0], 0);
        break;

    case FIELD_CMD_END_PAIR_MOVE_UNSTUCK:
        ((struct Room *)parent)->bros_end_pair_move_unstuck(args[0]);
        break;

    case FIELD_CMD_WAIT_BROS_ACTION:
        return cmd_wait_bros_action(thread);

    case FIELD_CMD_SET_ENTITY_OR_ROOM_FLAG:
        return cmd_set_object_or_room_flag(thread, args);

    case FIELD_CMD_REVIVE_ENEMIES:
        return cmd_revive_enemies(thread, args);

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
        return cmd_set_var_room_value(thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_ENTITY_PROPERTY:
        return cmd_set_var_object_property(thread, (struct ObjectPropCmd *)args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_DIRECTION:
        return cmd_set_var_direction(thread, (struct VarDirCmd *)args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_MAP_CELL:
        return cmd_set_var_map_cell(thread, args, gFieldScript->vars);

    case FIELD_CMD_SET_VAR_CONTACT_KEYS:
        return cmd_set_var_contact_keys(thread, args, gFieldScript->vars);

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
static void script_stop_waited_for(struct ScriptThread *other, struct FieldObj *obj)
{
    if (other->flags & SCRIPT_WAIT_MOVE)
        obj->end_move();
    if (other->flags & SCRIPT_WAIT_MOTION)
        obj->end_jump();
    if (other->flags & SCRIPT_WAIT_ANIM)
        obj->undo_override_0();
}

/* Starts a script on object args[1] (args[0]: enum ScriptStart, args[2]: its address, or the end of what is
 * here). */
s8 ScriptTask::cmd_start_object_script(struct FieldObj *own, struct ScriptThread *thread, s32 *args,
                                       u8 caller)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args[1]);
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

        script_stop_waited_for(other, obj);

        thread_start_script(other, thread->pc, args[2], flags, caller);
        thread->pc = args[2];
        break;

    case START_AT_ADDRESS:
    case START_AT_ADDRESS | START_AND_WAIT:

        script_stop_waited_for(other, obj);

        thread_start_script(other, args[2], 0, flags, caller);
        break;

    case START_QUEUED:
    case START_QUEUED | START_AND_WAIT:
        idle = (other->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            script_stop_waited_for(other, obj);

            thread_start_script(other, thread->pc, args[2], flags, caller);
        }
        else
        {
            thread_queue_script(other, thread->pc, args[2], flags, caller);
        }

        thread->pc = args[2];
        break;

    case START_QUEUED | START_AT_ADDRESS:
    case START_QUEUED | START_AT_ADDRESS | START_AND_WAIT:
        idle = (other->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
        if (idle)
        {
            script_stop_waited_for(other, obj);

            thread_start_script(other, args[2], 0, flags, caller);
        }
        else
        {
            thread_queue_script(other, args[2], 0, flags, caller);
        }
        break;
    }

    return !(thread->flags & SCRIPT_PAUSED);
}

/* Starts script args[1] in a thread (args[0]: enum ScriptPlace). If the first event thread is busy, it is the
 * second one. */
s8 ScriptTask::cmd_start_thread(struct ScriptThread *unused, s32 *args)
{
    s32 kind = *args++;
    struct ScriptThread *thread;
    struct ScriptThread *second;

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
        if (!(thread->flags & 1))
        {
            struct Room *room;

            thread_start_script(thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);

            room = (struct Room *)parent;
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
                ((struct Room *)parent)->block_keys(KEYS_ALL);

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
s8 ScriptTask::cmd_stop_thread(struct ScriptThread *thread, s32 *args)
{
    struct ScriptThread *other;
    struct Room *room;
    struct FieldObj **entries;
    u8 id;
    s16 i;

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

    thread->end = thread->pc;
    thread->flags = SCRIPT_RUNNING;

    other = gFieldScript->threads;
    for (i = 4; i > 0; i--)
    {
        if (other->caller == id && other->end != 0)
            other->end = other->pc;
        other++;
    }

    room = (struct Room *)parent;
    i = room->entryCount;
    entries = room->entries;
    for (; i > 0; i--, entries++)
    {
        s16 mask = ~SCRIPT_RESUME_CALLER;
        struct FieldObj *entry = *entries;

        if (entry->ai.thread.caller == id)
        {
            entry->ai.thread.caller = NO_CALLER;
            entry->ai.thread.flags &= mask;
        }
    }

    return 1;
}

/* Sets a flag (args[0]: enum ObjectFlag) of the object to args[1]. */
s8 ScriptTask::cmd_set_object_flag(struct Enemy *obj, void *unused, s32 *args)
{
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
        case 0:
            obj->depthLayer = DEPTH_LAYER_USUAL;
            break;
        case 1:
            obj->set_depth_layer(NULL, 0);
            break;
        case 2:
            obj->set_depth_layer(NULL, 1);
            break;
        }
        break;

    case OBJECT_FLAG_RECORD_COLLISION:
    {
        u8 *table = *(gRoomObjLists + ((struct Room *)parent)->objList);
        const struct ObjDef *def = (const struct ObjDef *)(table - ((table[7] << 8) | table[6])) + obj->index;

        /* The collision flags of an object as its record in the room's object list has them, or all off. For the bros a this's choice stays (brosMarked). */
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
            obj->spiked = obj->spiked & ~1;

        break;
    }

    return 1;
}

/* Sets a value (args[0]: enum ObjectValue) of the object. */
s8 ScriptTask::cmd_set_object_value(struct FieldObj *obj, void *unused, s32 *args)
{
    s32 operand = args[2];

    switch (*args++)
    {
    case OBJECT_DEPTH:
        obj->set_depth_layer(*(((struct Room *)parent)->entries + operand), args[0]);
        break;

    case OBJECT_SPEED:
        if (*args++ != 0)
        {
            if (args[0] & ARG_FRACTION)
                obj->set_anim_speed(args[0] & ARG_FRACTION_MASK);
            else
                obj->set_anim_speed(args[0] << 4);
        }
        else
        {
            if (args[0] & ARG_FRACTION)
                obj->set_move_speed((args[0] & ARG_FRACTION_MASK) << 4);
            else
                obj->set_move_speed(args[0] * ONE_PIXEL);
        }
        break;

    case OBJECT_COLLISION:
        if (obj->index <= 1)
            gFieldScript->brosMarked |= 1 << obj->index;

        if ((operand >> 4) & 1)
            obj->solidToBros = args[0];

        if ((operand >> 3) & 1)
            obj->stoppedByBros = args[0];

        if ((operand >> 2) & 1)
            obj->touchable = args[0];

        if ((operand >> 1) & 1)
            obj->stoppedByObjs = args[0];

        if (operand & 1)
            obj->solidToObjs = args[0];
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
s8 ScriptTask::cmd_entry_set_flag(void *unused, s32 *args)
{
    struct Enemy *obj = (struct Enemy *)*(((struct Room *)parent)->entries + *args++);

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
        u8 *table = *(gRoomObjLists + ((struct Room *)parent)->objList);
        const struct ObjDef *def = (const struct ObjDef *)(table - ((table[7] << 8) | table[6])) + obj->index;

        /* The collision flags of an object as its record in the room's object list has them, or all off. For the bros a this's choice stays (brosMarked). */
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
            obj->spiked = obj->spiked & ~1;

        break;
    }

    return 1;
}

/* Sets a value (args[0]: enum EntryValue) of object args[1]. */
s8 ScriptTask::cmd_entry_set_value(void *unused, s32 *args)
{
    struct FieldObj *obj;
    u32 on;

    switch (*args++)
    {
    case ENTRY_WALK_SPEED:
        if (args[0] & ENTRY_LEADER)
            obj = *(((struct Room *)parent)->entries + ((struct Room *)parent)->leader);
        else
            obj = *(((struct Room *)parent)->entries + args[0]);

        if (args[1] & ARG_FRACTION)
            obj->set_move_speed((args[1] & ARG_FRACTION_MASK) << 4);
        else
            obj->set_move_speed(args[1] * ONE_PIXEL);
        break;

    case ENTRY_SPRITE_MODE:
        obj = *(((struct Room *)parent)->entries + *args++);
        obj->sprite->objMode = args[0];
        break;

    case ENTRY_TRIGGER:
        obj = *(((struct Room *)parent)->entries + *args++);

        obj->trigger = args[0];

        break;

    case ENTRY_BOX_Y:
        obj = *(((struct Room *)parent)->entries + *args++);
        obj->boxOfsY = args[0];
        break;

    case ENTRY_COLLISION:
        obj = *(((struct Room *)parent)->entries + *args++);
        on = (args[0] >> 15) & 1;
        if (obj->index <= 1)
            gFieldScript->brosMarked |= 1 << obj->index;

        if ((args[0] >> 4) & 1)
            obj->solidToBros = on;
        if ((args[0] >> 3) & 1)
            obj->stoppedByBros = on;
        if ((args[0] >> 2) & 1)
            obj->touchable = on;
        if ((args[0] >> 1) & 1)
            obj->stoppedByObjs = on;
        if (args[0] & 1)
            obj->solidToObjs = on;
        break;
    }

    return 1;
}

/* The camera follows object args[0], or with CAMERA_TARGET_LEAD the leading bro if args[1] says so. */
s8 ScriptTask::cmd_set_camera_target(void *unused1, s32 *args)
{
    u32 target = args[0];
    struct Room *room;
    u32 follow;

    if (target != CAMERA_TARGET_LEAD)
    {
        ((struct Room *)parent)->cameraTarget = target;
        ((struct Room *)parent)->camera_start_following();
    }
    else
    {
        u32 leadIndex = ((struct Room *)parent)->leader;

        ((struct Room *)parent)->cameraTarget = leadIndex;
        room = (struct Room *)parent;
        follow = args[1];

        room->cameraFollows = follow;
    }

    if (((struct Room *)parent)->cameraFollows)
        ((struct Room *)parent)->camera_jump_to_entry(((struct Room *)parent)->cameraTarget, 0);
    gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = ((struct Room *)parent)->cameraTarget;
    return 1;
}

/* Object args[0] holds frame args[1] of its animation; args[2] mirrors it. */
s8 ScriptTask::cmd_entry_show_frame(void *unused, s32 *args)
{
    u32 index = args[0];
    struct Room *room = (struct Room *)parent;
    struct FieldObj *obj = *(room->entries + index);

    obj->set_state(OBJ_STATE_STILL);
    sprite_set_anim(obj->sprite, obj->sprite->anim, args[1], NULL, 0);
    obj->kindSaved0 = 0;
    obj->hasAnim0 = 0;
    obj->sprite->endMode = ANIM_LOOP;
    obj->sprite->flipX ^= args[2];

    return 1;
}

/* The object plays an animation of another sprite of its table and then stands again. */
u32 ScriptTask::cmd_play_sprite_anim_then_idle(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[3]);
    if (args[3] != 0)
    {
        obj->savedKind1 = obj->spriteKind;
        obj->kindSaved1 = 1;
    }

    obj->override_table_sprite(args[0]);
    obj->set_dir_anim(args[1], 0);
    thread->flags |= FIELD_SCRIPT_THEN_IDLE;

    return thread_wait_for_anim(thread, obj->sprite, args[3], args[2]);
}

/* The same for another object. */
u32 ScriptTask::cmd_entry_play_sprite_anim_then_idle(void *unused1, struct EntryPlaySpriteCmd *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args->entry);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(0);

    if (args->times != 0)
    {
        obj->savedKind1 = obj->spriteKind;
        obj->kindSaved1 = 1;
    }

    obj->override_table_sprite(args->sprite);
    obj->set_dir_anim(args->anim, 0);
    obj->ai.thread.flags |= FIELD_SCRIPT_THEN_IDLE;

    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args->times, args->flip);
}

/* Sets which sprite, animation and frame stand for party member args[0]: sprite args[1] of the room's list,
 * args[2..5] are the animation, frame, whether the menus show his other face, and mirrored. */
s8 ScriptTask::cmd_set_party_sprite(void *unused, s32 *args)
{
    u8 anim;
    u8 flipped;
    struct PartySpriteRec *rec = &gPartySpriteRecs[*args++];
    u16 objList = ((struct Room *)parent)->objList;
    u8 *block = *(gRoomObjLists + objList);
    u16 *spriteIds = (u16 *)(block - ((block[3] << 8) | block[2]));
    u32 entry = *args++;

    rec->spriteId = spriteIds[entry];
    anim = *args++;
    sprite_dir_anim((rec->spriteId >> 12) - 1, rec->spriteId & 0xFFF, anim, &anim, &flipped);
    rec->anim = anim;
    rec->frame = *args++;
    rec->otherFace = *args++;
    rec->flipped = (*args ^ flipped);
    rec->upsideDown = 0;

    return 1;
}

/* The keys in args[0] do nothing (0: all work again), for everything (args[1] = 0) or until this thread
 * ends (1). */
s8 ScriptTask::cmd_block_keys(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    u32 slot = args[1];

    gFieldScript->keys[slot] = args[0];

    if (args[0] != 0)
    {
        ((struct Room *)parent)->block_keys(args[0]);

        if (slot == 1)
        {
            if (obj != NULL)
                gFieldScript->keysThread = obj->index + FIELD_THREAD_OBJECT;
            else
                gFieldScript->keysThread = gFieldScript->curThread;
        }

        gFieldScript->keysForAll = slot == 0;
        gFieldScript->keysSet = 1;
    }
    else
    {
        ((struct Room *)parent)->block_keys(gFieldScript->keys[0]);
        gFieldScript->keysSet = -gFieldScript->keys[0] >> 31;
        gFieldScript->keysThread = (u32)-gFieldScript->keys[0] >> 31;
    }

    return 1;
}

/* Jumps to args[2] if the answer to question args[1] >> 1 (enum EntryQuestion) about object args[0] is bit 0
 * of it. */
s8 ScriptTask::cmd_branch_if_entry(struct ScriptThread *thread, s32 *args)
{
    struct FieldObj *obj;
    struct ScriptThread *objThread;
    u8 passed;
    u32 index = *args++;

    obj = *(((struct Room *)parent)->entries + index);
    objThread = &obj->ai.thread;

    switch (args[0] >> 1)
    {
    case IS_ENTRY_VISIBLE:
        passed = (args[0] & 1) == obj->visible;
        break;

    case IS_ENTRY_BUSY:
        passed = (objThread->flags & SCRIPT_RUNNING) ? args[0] & 1 : !(args[0] & 1);
        break;

    case IS_ENTRY_AT_OBJECT:
        passed = (obj->objSides | obj->objContact) ? args[0] & 1 : !(args[0] & 1);
        break;

    case IS_ENTRY_AT_WALL:
        passed =
            (obj->tileSides & OBJ_SIDES_X) || (obj->tileSides & OBJ_SIDES_Y) ? args[0] & 1 : !(args[0] & 1);
        break;

    case IS_ENTRY_AT_BRO:
        passed = (((struct Room *)parent)->front->contactIndex == obj->index ||
                  ((struct Room *)parent)->back->contactIndex == obj->index)
                     ? args[0] & 1
                     : !(args[0] & 1);
        break;

    case IS_ENTRY_ACTIVE:
        passed = (args[0] & 1) == obj->active;
        break;
    }

    if (passed)
        thread->pc = args[1];
    return 1;
}

/* The object moves on a circle to a point and the thread waits for it. One coordinate stays (enum
 * SwingAxis). */
s8 ScriptTask::cmd_swing_to_point(struct FieldObj *obj, struct ScriptThread *thread,
                                  struct SwingToPointCmd *args)
{
    s32 x;
    s32 y;
    s32 z;
    u32 keepX;
    u32 keepY;
    u32 keepZ;
    u8 started;

    if (((args->flags >> 4) & 1) != 0)
    {
        /* tiles to pixels */
        args->first = args->first << 4;
        args->second = args->second << 4;
    }

    switch (args->keptAxis)
    {
    case SWING_KEEPS_X:
        x = !((args->flags >> 1) & 1) ? obj->posX / ONE_PIXEL : 0;

        y = args->first;
        z = args->second;
        keepX = 1;
        keepY = 0;
        keepZ = 0;
        break;

    case SWING_KEEPS_Y:
        x = args->first;
        y = !((args->flags >> 1) & 1) ? obj->posY / ONE_PIXEL : 0;

        z = args->second;
        keepX = 0;
        keepY = 1;
        keepZ = 0;
        break;

    case SWING_KEEPS_Z:
        x = args->first;
        y = args->second;
        u32 flags2 = args->flags;
        z = !((flags2 >> 1) & 1) ? (obj->posZ + obj->zOffset) / ONE_PIXEL : 0;
        keepX = 0;
        keepY = 0;
        keepZ = 1;
        break;
    }

    if (((args->flags >> 2) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */

        if (args->speed & ARG_FRACTION)
            args->speed = (args->speed & ARG_FRACTION_MASK) << 4;
        else
            args->speed = args->speed << 8;

        if (args->speed != 0)
            obj->set_move_speed(args->speed);
    }

    started = obj->start_swing_move(((args->flags >> 2) & 3) + MOTION_BY_SPEED, (args->flags >> 1) & 1, x, y,
                                    z, keepX * ONE_PIXEL, keepY * ONE_PIXEL, keepZ * ONE_PIXEL, 0x100, 0x100,
                                    0x100, args->angle, args->speed, (args->flags & 1) ? 1 : -1, -1);
    if (started != 0)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* The object moves on a circle to another object. Its speed is set to the number of that object, not to
 * args->speed. */
s8 ScriptTask::cmd_swing_to_entry(struct FieldObj *obj, struct ScriptThread *thread,
                                  struct SwingToEntryCmd *args)
{
    struct FieldObj *target;
    s32 x;
    s32 y;
    s32 z;
    u32 keepX;
    u32 keepY;
    u32 keepZ;
    u8 started;

    target = *(((struct Room *)parent)->entries + args->entry);

    switch (args->keptAxis)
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

    if (((args->flags >> 1) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */

        if (args->speed & ARG_FRACTION)
            args->speed = (args->speed & ARG_FRACTION_MASK) << 4;
        else
            args->speed = args->speed << 8;

        if (args->speed != 0)
            obj->set_move_speed(args->entry);
    }

    started = obj->start_swing_move(((args->flags >> 1) & 3) + MOTION_BY_SPEED, 0, x, y, z, keepX * ONE_PIXEL,
                                    keepY * ONE_PIXEL, keepZ * ONE_PIXEL, 0x100, 0x100, 0x100, args->angle,
                                    args->speed, (args->flags & 1) ? 1 : -1, args->entry);
    if (started != 0)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* The object stops and turns (args[0]: enum TurnObject). */
s8 ScriptTask::cmd_turn_object(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    u8 dir;
    struct FieldObj *target;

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
        if (*args == -1)
            *args = ((struct Room *)parent)->leader;
        target = *(((struct Room *)parent)->entries + *args);
        dir = direction_octant(obj->posX, obj->posY, target->posX, target->posY);
        break;

    case TURN_ANYWHERE:
        dir = rand_below(8, mt19937_next());
        break;
    }

    obj->set_dir(dir);
    return 1;
}

/* Sets the area the object wanders in: left, top, right and bottom are args[1..4], in cells (bit 0 of
 * args[0]) and from where it is now (bit 1). */
s8 ScriptTask::cmd_set_wander_area(struct FieldObj *obj, void *unused2, s32 *args)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;
    s16 scale;
    s16 centre;
    s16 originX;

    scale = (*args & 1) ? 16 : 1;
    centre = (*args & 1) ? 8 : 0;
    s16 originY = ((*args & 2) ? obj->posY / ONE_PIXEL : 0) + centre;
    originX = centre + ((*args++ & 2) ? obj->posX / ONE_PIXEL : 0);

    wander->areaLeft = originX + scale * *args++;
    wander->areaTop = originY + scale * *args++;
    wander->areaRight = originX + scale * *args++;
    wander->areaBottom = originY + scale * *args;

    return 1;
}

/* Sets a point of the path the object walks. */
s8 ScriptTask::cmd_set_path_point(struct FieldObj *obj, void *unused2, struct PathPointCmd *args)
{
    struct FieldObjPath *path = &obj->ai.params.path;
    s32 from;
    u32 number;

    if ((args->flags & 1) != 0)
    {
        u32 z;

        args->x <<= 4;
        args->y <<= 4;
        z = args->z;
        if (z != PATH_KEEP_Z)
            z <<= 4;
        args->z = z;
    }

    from = args->flags >> 1;
    number = args->number;

    if (from == 1)
    {
        if (number != 0)
        {
            s16 i = (number - 1);
            u32 z;

            args->x += path->x[i];
            args->y += path->y[i];
            z = args->z;
            if (z != PATH_KEEP_Z)
                z += path->z[i];
            args->z = z;
        }
        else
        {
            u32 z;

            args->x += obj->posX / ONE_PIXEL;
            args->y += obj->posY / ONE_PIXEL;
            z = args->z;
            if (z != PATH_KEEP_Z)
                z += (obj->posZ + obj->zOffset) / ONE_PIXEL;
            args->z = z;
        }
    }

    s16 i = number;

    path->x[i] = args->x;
    path->y[i] = args->y;
    path->z[i] = (args->z != PATH_KEEP_Z) ? args->z : (obj->posZ + obj->zOffset) / ONE_PIXEL;

    return 1;
}

/* How often each eighth of the circle around its goal is picked by the object, or by the body of the enemy
 * (bit 1 of args[0]). */
s8 ScriptTask::cmd_set_orbit_sectors(struct Enemy *obj, struct ScriptThread *thread, s32 *args)
{
    struct FieldObj *target;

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

/* Sets one value (args[1]: enum BehaviourValue) of what the object, or the body of the enemy (args[0] != 0),
 * does on its own. */
s8 ScriptTask::cmd_set_behaviour_value(struct Enemy *obj, void *unused2, s32 *args)
{
    if (*args++ != 0)
        obj = (struct Enemy *)obj->body;

    switch (*args++)
    {
    case BEHAVIOUR_PATH_COUNT:
        obj->ai.params.path.count = *args;
        break;

    case BEHAVIOUR_ARC_POS:
        obj->arcPos = *args;
        break;
    case BEHAVIOUR_ARC_STEP:
        obj->arcStep = *args;
        break;
    case BEHAVIOUR_EDGE_MARGIN:
        obj->ai.params.wander.edgeMargin = *args;
        break;
    case BEHAVIOUR_WAIT_STATE:
        obj->ai.params.wander.waitState = *args;
        break;

    case BEHAVIOUR_PATH_MODE:
        obj->ai.params.path.mode = *args;
        break;
    case BEHAVIOUR_PATH_RANDOM:
        obj->ai.params.path.random = *args;
        break;
    case BEHAVIOUR_LINK:
        obj->ai.params.wander.linkIndex = *args;
        break;
    }

    return 1;
}

/* Sets four values (args[1]: enum BehaviourValues) the object, or the body of the enemy (args[0] != 0), picks
 * from at random. */
s8 ScriptTask::cmd_set_behaviour_values(struct Enemy *obj, void *unused2, s32 *args)
{
    struct FieldObj *target;
    struct FieldObjWander *wander;
    struct FieldObjOrbit *orbit;

    target = *args++ != 0 ? obj->body : obj;
    wander = &target->ai.params.wander;
    orbit = &target->ai.params.orbit;

    switch (*args++)
    {
    case BEHAVIOUR_ANIM_SPEEDS:

        if (*args & ARG_FRACTION)
            wander->animSpeed[0] = (*args & ARG_FRACTION_MASK);
        else
            wander->animSpeed[0] = *args << 4;

        (args)++;

        if (*args & ARG_FRACTION)
            wander->animSpeed[1] = (*args & ARG_FRACTION_MASK);
        else
            wander->animSpeed[1] = *args << 4;

        (args)++;

        if (*args & ARG_FRACTION)
            wander->animSpeed[2] = (*args & ARG_FRACTION_MASK);
        else
            wander->animSpeed[2] = *args << 4;

        if (args[1] & ARG_FRACTION)
            wander->animSpeed[3] = (args[1] & ARG_FRACTION_MASK);
        else
            wander->animSpeed[3] = args[1] << 4;

        break;

    case BEHAVIOUR_SPEEDS:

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

    case BEHAVIOUR_WAITS:

        wander->wait[0] = *args++;
        wander->wait[1] = *args++;
        wander->wait[2] = *args++;
        wander->wait[3] = *args;

        break;

    case BEHAVIOUR_HOPS_IN_CELLS:
        args[0] <<= 4;
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
        /* fall through */

    case BEHAVIOUR_HOP_HEIGHTS:

        wander->hopHeight[0] = *args++;
        wander->hopHeight[1] = *args++;
        wander->hopHeight[2] = *args++;
        wander->hopHeight[3] = *args;

        break;

    case BEHAVIOUR_JUMP_SPEEDS:

        wander->jumpSpeed[0] = *args++;
        wander->jumpSpeed[1] = *args++;
        wander->jumpSpeed[2] = *args++;
        wander->jumpSpeed[3] = *args;

        break;

    case BEHAVIOUR_JUMP_GRAVITIES:

        wander->jumpGravity[0] = *args++;
        wander->jumpGravity[1] = *args++;
        wander->jumpGravity[2] = *args++;
        wander->jumpGravity[3] = *args;

        break;

    case BEHAVIOUR_ORBIT_RADII:

        orbit->radii[0] = *args++;
        orbit->radii[1] = *args++;
        orbit->radii[2] = *args++;
        orbit->radii[3] = *args;

        break;

    case BEHAVIOUR_ORBIT_TIMES:

        orbit->holdTimes[0] = *args++;
        orbit->holdTimes[1] = *args++;
        orbit->holdTimes[2] = *args++;
        orbit->holdTimes[3] = *args;

        break;

    case BEHAVIOUR_RAW_ANIM_SPEEDS:

        wander->animSpeed[0] = *args++;
        wander->animSpeed[1] = *args++;
        wander->animSpeed[2] = *args++;
        wander->animSpeed[3] = *args;

        break;

    case BEHAVIOUR_RAW_SPEEDS:

        wander->speed[0] = *args++;
        wander->speed[1] = *args++;
        wander->speed[2] = *args++;
        wander->speed[3] = *args;

        break;
    }

    return 1;
}

/* Starts one of the behaviours or ends the present one */
static void set_behaviour(s32 *args, struct FieldObjAi *ai)
{
    if (args[0] < FIELD_BEHAVIOUR_COUNT)
    {
        ai->state = gFieldBehaviours[args[0]];
        ai->thread.flags |= FIELD_SCRIPT_BEHAVE;
        ai->busy = 0;
        ai->ready = 0;
    }
    else
    {
        ai->thread.flags &= ~FIELD_SCRIPT_BEHAVE;
    }
}

s8 ScriptTask::cmd_set_behaviour(struct FieldObj *obj, void *unused2, s32 *args)
{
    struct FieldObjAi *ai = &obj->ai;

    obj->moveStopsAtTiles = 1;

    switch (args[0])
    {
    case 0:
        obj->moveStopsAtObjs = 1;
        break;
    case 1:
        obj->moveStopsAtObjs = 0;
        break;
    }

    set_behaviour(args, ai);

    return 1;
}

/* ScriptTask::cmd_set_behaviour with its parameters in args[1] and the area the enemy watches in args[2], also for its
 * body. */
s8 ScriptTask::cmd_set_behaviour_and_sensor(struct Enemy *obj, void *unused2, s32 *args)
{
    struct FieldObjAi *ai = &obj->ai;
    struct FieldObj *body;

    obj->moveStopsAtTiles = 1;

    switch (args[0])
    {
    case 0:
        obj->moveStopsAtObjs = 1;
        break;
    case 1:
        obj->moveStopsAtObjs = 0;
        break;
    }

    set_behaviour(args, ai);

    args++;
    ai->tables[AI_PARAMS] = (void *)*args++;
    ai->tables[AI_SENSOR] = (void *)*args;

    body = obj->body;
    if (body != NULL)
    {
        body->ai.tables[AI_PARAMS] = ai->tables[AI_PARAMS];
        body->ai.tables[AI_SENSOR] = ai->tables[AI_SENSOR];
    }

    return 1;
}

/* The camera scrolls to an object and the thread waits for it. */
s8 ScriptTask::cmd_scroll_to_entry(struct ScriptThread *thread, struct ScrollToEntryCmd *args)
{
    s32 camX;
    s32 camY;

    if ((args->flags & 1) != 0)
    {
        args->x <<= 4;
        args->y <<= 4;
    }

    if (((args->flags >> 1) & 3) == 1)
    {
        args->speed =
            (args->speed & ARG_FRACTION) ? (args->speed & ARG_FRACTION_MASK) << 4 : args->speed * ONE_PIXEL;
    }

    ((struct Room *)parent)->entry_screen_pos(args->entry, &camX, &camY);
    ((struct Room *)parent)
        ->start_scroll((args->flags >> 1) & 3, 1, camX + args->x - 120, camY + args->y - 112, args->speed);
    thread->flags |= SCRIPT_WAIT_SCROLL;

    return 0;
}

/* Background motion args[0] starts by (args[2], args[3]), in cells with bit 0 of args[1]. args[4] is its time
 * in frames, or its speed when the bits above are 1. */
s8 ScriptTask::cmd_start_motion(struct FieldObj *obj, void *unused2, s32 *args)
{
    struct MotionSlot *slot = &gFieldScript->motions[*args];
    u32 index = *args++;

    gFieldScript->motionMask |= 1 << index;

    args[1] = -args[1];
    args[2] = -args[2];
    if ((args[0] & 1) != 0)
    {
        args[1] = args[1] << 4;
        args[2] = args[2] << 4;
    }

    if ((args[0] >> 1 & 3) == 1)
    {
        s32 magnitude = gSqrt((args[1] * args[1] + args[2] * args[2]) << 4);

        if ((args[3] & ARG_FRACTION) != 0)
            args[3] = (args[3] & ARG_FRACTION_MASK) << 2;
        else
            args[3] = args[3] << 6;

        slot->vx = ((args[3] * args[1]) << 4) / magnitude;
        slot->vy = ((args[3] * args[2]) << 4) / magnitude;
    }
    else
    {
        slot->vx = (args[1] << 8) / args[3];
        slot->vy = (args[2] << 8) / args[3];
    }

    slot->yBase = 0;
    slot->xBase = 0;
    slot->y = 0;
    slot->x = 0;

    if (obj != NULL)
        slot->owner = obj->index + FIELD_THREAD_OBJECT;
    else
        slot->owner = gFieldScript->curThread;

    slot->xLim = args[1];
    slot->yLim = args[2];
    return 1;
}

/* The screen shakes: up and down or sideways, how far, how fast and how often. */
s8 ScriptTask::cmd_start_shake(void *unused1, s32 *args)
{
    gFieldScript->shakeVertical = *args++;
    gFieldScript->shakeAmp = *args++;
    gFieldScript->shakeStep = *args++;
    gFieldScript->shakeCount = *args;
    gFieldScript->shakeMode = SHAKE_ON;

    return 1;
}

/* Script command: shows a speech box above (or beside) object args[1]. The tail points at the object, and
 * the box stays on the screen and clear of the leading bro. */
s8 ScriptTask::cmd_show_speech_box(void *unused, s32 *args)
{
    struct FieldObj *speaker;
    s32 boxX;
    s32 boxY;
    s32 leadX;
    s32 leadY;
    s16 tailX;
    u8 boxH;
    u16 flags;

    speaker = ((struct Room *)parent)->entries[args[1]];
    ((struct Room *)parent)->entry_screen_pos(args[1], &boxX, &boxY);
    tailX = boxX;
    boxH = gTextBoxHeights[args[2] & 0xFF];

    flags = (args[3] & 0x1F) | ((args[3] << 1) & 0x3C0) | ((args[3] << 2) & 0x800);

    if ((flags & 3) == 2)
    {
        if (boxH <= 3)
            boxH = 4;
        else
            boxH = (boxH + 1) & ~1;
    }

    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        struct Room *room = (struct Room *)parent;
        u32 leadIdx = room->leader;
        struct FieldObj *leader = *(room->entries + leadIdx);

        room->entry_screen_pos(leadIdx, &leadX, &leadY);

        /* Puts the box on the side of the speaker away from the leader at (leadX, leadY). When there is no room, it is on the leader's side, and its tail slanted when it would be over the leader. */
        s32 side;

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

    if ((flags & SPEECH_BOX_SIDE) == SPEECH_BOX_ABOVE)
        boxY = boxY - ((((boxH + 2) << 3) + speaker->spriteHeight) + 13);
    else
        boxY -= 2;

    if (boxY < 0)
    {
        boxY = 0;
        if (flags & SPEECH_BOX_BELOW)
        {
            boxY = 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }
    else if (boxY + (boxH << 3) + 20 >= SCREEN_HEIGHT)
    {
        boxY = 144 - (boxH << 3);
        if (flags & SPEECH_BOX_ABOVE)
        {
            boxY -= 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }

    cols = (args[2] >> 8) & 0xFF;
    if (cols == 0)
        cols = (lang_text_size(gFieldText, (u8 **)args[5]) >> 16) & 0xFF;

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

    boxX = boxX - ((cols << 2) + 16);
    if (boxX + 24 > tailX)
        boxX = tailX - 24;
    else if (boxX + (cols << 3) + 8 < tailX)
        boxX = tailX - ((cols << 3) + 8);

    if (tailX < 24)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && (flags & SPEECH_BOX_TAIL_LEFT))
            tailX = tailX + 48;
        else
            tailX = 24;

        boxX = 0;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;

        if (boxX < tailX - (cols << 1) - 24)
            boxX = tailX - (cols << 1) - 24;
    }
    else if (tailX >= 216)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && !(flags & SPEECH_BOX_TAIL_LEFT))
            tailX = tailX - 48;
        else
            tailX = 200;

        boxX = 208 - (cols << 3);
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
        s32 maxX;

        if (boxX + right + 32 > 240)
        {
            right = 208 - right;

            if ((flags & 3) == 2)
                maxX = right + ((tailX % 8) - 8);
            else
                maxX = right;

            boxX = maxX;
        }
    }

    boxLeft = boxX;
    tailOfs = tailX - boxLeft;
    flags -= SPEECH_BOX_BELOW;
    text_box_open(gFieldText, args[0], boxLeft, boxY, width, boxH, tailOfs, flags, args[4], (u8 **)args[5]);

    return 1;
}

/* Script command: shows emote args[1] at (args[3], args[4]) for args[5] frames (EMOTE_USUAL_TIME: its usual
 * time). With args[2] set it stays above the head of object args[0]. */
s8 ScriptTask::cmd_show_emote(void *unused, s32 *args)
{
    s32 offsetX;
    s32 offsetY;
    u32 index = args[0];
    struct Room *room = (struct Room *)parent;
    struct FieldObj *obj = *(room->entries + index);
    u32 slot;

    offsetY = 0;
    offsetX = 0;

    if (args[2] != 0)
    {
        room->entry_screen_pos(index, &offsetX, &offsetY);
        offsetY = offsetY - obj->spriteHeight;
    }

    if (args[5] == EMOTE_USUAL_TIME)
        args[5] = gEmoteDurations[args[1]];
    slot = gFieldEmotes->show(args[0], args[1], args[2], args[3], args[4], args[5]);

    /* always: without a free slot it is NO_EMOTE */
    if (slot != 0x3F)
    {
        struct Emote *entry = &gFieldEmotes->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        gFieldEmotes->place(slot);
    }

    return 1;
}

/* Script command: how the bros go on together. It waits while one of them is on his way to the other. Below
 * BROS_JOIN_AT_ONCE they part, bit 0 with a switch of the leader. */
s8 ScriptTask::cmd_bros_formation(struct ScriptThread *thread, s32 *args)
{
    struct Room *room = (struct Room *)parent;
    u32 cmd;

    if (room->phase >= ROOM_BROS_JOIN && room->phase <= ROOM_FILL_WATER)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    cmd = args[0];
    if (cmd > BROS_JOIN_WALKING)
        return 1;

    switch (cmd)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        ((struct Room *)parent)->bros_part(cmd & 1, ((s32)cmd >> 1) & 1, 0);
        break;
    case BROS_JOIN_AT_ONCE:
        ((struct Room *)parent)->bros_join(0);
        break;
    case BROS_PART_HERE:
        ((struct Room *)parent)->together = 0;
        /* fall through */
    case BROS_JOIN_ON_TOUCH:
        ((struct Room *)parent)->joinsOnTouch = args[0] - BROS_PART_HERE;
        break;
    case BROS_JOIN_WALKING:
        ((struct Room *)parent)->bros_join(1);
        break;
    }

    return 1;
}

/* Script command: jumps to args[1] if condition args[0] (enum BrosQuestion) about the bros holds. */
s8 ScriptTask::cmd_branch_if_bros(struct ScriptThread *thread, s32 *args)
{
    u32 cond = *args++;

    if (cond > 11)
        return 1;

    switch (cond)
    {
    case BROS_USE_SHOT:
        if (((struct Room *)parent)->bros_shot_state() != SHOT_NONE)
            thread->pc = *args;
        break;

    case BROS_SHOT_FLIES:
        if (((struct Room *)parent)->bros_shot_state() > SHOT_ONLY_ACTION)
            thread->pc = *args;
        break;

    case BROS_SPRAY_FLIES:
        if (((struct Room *)parent)->bros_shot_state() == TOOL_SPRAY)
            thread->pc = *args;
        break;

    case BROS_SPIT_ALL_FLIES:
        if (((struct Room *)parent)->bros_shot_state() == TOOL_SPIT_ALL)
            thread->pc = *args;
        break;

    case BROS_SPIT_FLIES:
        if (((struct Room *)parent)->bros_shot_state() == TOOL_SPIT)
            thread->pc = *args;
        break;

    case BROS_IN_BARREL:
        if (((struct Room *)parent)->front->button->actionSet == ACTIONS_BARREL ||
            ((struct Room *)parent)->back->button->actionSet == ACTIONS_BARREL)
        {
            thread->pc = *args;
        }
        break;

    case BROS_FROM_SAVE:
        if (((struct Room *)parent)->fromSave)
            thread->pc = *args;
        ((struct Room *)parent)->fromSave = 0;
        break;

    case BROS_CAME_SURFING:
        if (((struct Room *)parent)->cameSurfing)
            thread->pc = *args;
        break;

    case BROS_DASHING:
        if (((struct Room *)parent)->bros_dashing())
            thread->pc = *args;
        break;

    case BROS_PAIR_JUMPING:
        if (((struct Room *)parent)->bros_pair_jumping())
            thread->pc = *args;
        break;

    case BROS_AFTER_GAME_OVER:
        if (((struct Room *)parent)->afterGameOver)
            thread->pc = *args;
        break;

    case BROS_NOT_AFTER_GAME_OVER:
        if (!((struct Room *)parent)->afterGameOver)
            thread->pc = *args;
        break;
    }

    return 1;
}

/* Script command: marks the enemy in entry args[1] of area args[0] as defeated or not (args[2]). ALL_AREAS:
 * the enemies of all areas. */
s8 ScriptTask::cmd_set_enemy_defeated(void *unused1, s32 *args)
{
    if (args[0] != ALL_AREAS)
    {
        const struct AreaEntry *area = &gAreaEntryTable[*args++];
        u8 *header = *(gRoomObjLists + area->objList);
        const struct ObjDef *def = (const struct ObjDef *)(header - ((header[7] << 8) | header[6])) + *args++;

        if (((def->flags[2] >> 3) & 7) == FIELD_OBJ_ENEMY)
        {
            set_flag(NULL, NULL,
                     ((u32)((def->word1[3] << 24) | (def->word1[2] << 16) | (def->word1[1] << 8) |
                            def->word1[0]) >>
                      10) +
                         0x960,
                     *args);
        }
    }
    else
    {
        struct GameVars *vars = gGameVars;
        u32 *flagWord = &vars->flags[0x960 / 32];

        *flagWord = args[0] = args[2] != 0 ? -1 : 0;
        flagWord++;
        gMemFill(args[0], flagWord, 63 * sizeof(u32));
        flagWord = &vars->flags[0x960 / 32 + 63];
        *flagWord = args[0];
    }

    return 1;
}

/* Script command: sets one flag of object args[0] or, for kinds 1 to 3, one of the room. */
s8 ScriptTask::cmd_set_object_or_room_flag(void *unused, s32 *args)
{
    struct Room *room = (struct Room *)parent;
    u32 index;
    struct Bro *obj;
    s32 kind;

    index = *args++;
    obj = (struct Bro *)room->entries[index];
    kind = *args++;

    switch (kind)
    {
    case 0:

        obj->onlyMeetsBoards = *args;
        break;

    case 1:
        room->noCombos = *args;
        break;

    case 2:
        room->unusedSetting = *args;
        break;

    case 3:
        room->syncStays = *args;
        break;
    }

    return 1;
}

/* Script command: stores one value (args[1]: enum RoomValue) of the room in script variable args[0]. */
s8 ScriptTask::cmd_set_var_room_value(struct ScriptThread *thread, s32 *args, s32 *vars)
{
    switch (args[1])
    {
    case ROOM_VALUE_NUMBER:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                ((struct Room *)parent)->room);
        break;
    case ROOM_VALUE_CAMERA_X:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                ((struct Room *)parent)->camX);
        break;
    case ROOM_VALUE_CAMERA_Y:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                ((struct Room *)parent)->camY);
        break;
    case ROOM_VALUE_WATER_SHOTS:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                ((struct Room *)parent)->waterShots);
        break;
    case ROOM_VALUE_TIMER:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                ((struct Room *)parent)->timer);
        break;
    }

    return 1;
}

/* Script command: stores one property of an object in a script variable. */
s8 ScriptTask::cmd_set_var_object_property(struct ScriptThread *thread, struct ObjectPropCmd *cmd, s32 *vars)
{
    struct FieldObj *obj = ((struct Room *)parent)->entries[cmd->object];
    s32 value;
    s32 other;

    switch (cmd->property)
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

    case OBJECT_PROP_TOUCHED_BY:
    {
        struct Bro *front = ((struct Room *)parent)->front;
        struct Bro *back = ((struct Room *)parent)->back;

        if (front->contactIndex == cmd->object)
            value = front->index;
        else if (back->contactIndex == cmd->object)
            value = back->index;
        else
            value = NO_BRO_TOUCHES;
        break;
    }

    case OBJECT_PROP_TOUCHED_INDEX:
        value = (u8)obj->touchedIndex;
        break;

    case OBJECT_PROP_MOVE_SPEED:
    {
        s16 speed = obj->moveSpeed;

        value = speed >> 8;
        if (value == 0)
            value = ((speed >> 4) & 0xC) | 0x40;
        break;
    }

    case OBJECT_PROP_SCREEN_X:
        ((struct Room *)parent)->entry_screen_pos(cmd->object, &value, &other);
        break;

    case OBJECT_PROP_SCREEN_Y:
        ((struct Room *)parent)->entry_screen_pos(cmd->object, &other, &value);
        break;

    case OBJECT_PROP_ANIM_FRAME:
        value = obj->sprite->frame;
        break;

    case OBJECT_PROP_TABLE_VALUE:
        value = ((struct Room *)parent)->bro_button_value(cmd->object);
        break;

    case OBJECT_PROP_COLLISION_MASK:
        value = ((struct Room *)parent)->bros_touching(cmd->object);
        break;
    }

    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, cmd->var, value);
    return 1;
}

/* Script command: sets the four edges of one of a watch's boxes. args: the watch, flags (bit 0 picks the
 * box, bit 1 means tiles), left, back, right and front. */
s8 ScriptTask::cmd_set_watch_rect(void *unused1, s32 *args)
{
    s32 i;
    struct ScriptWatch *watch = &gFieldScript->watches[*args++];
    u32 flags = *args++;
    struct WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        for (i = 0; i < 4; i++)
            args[i] <<= 4;
    }

    box->box[0] = *args++;
    box->box[3] = *args++;
    box->box[1] = *args++;
    box->box[2] = *args;

    return 1;
}

/* Script command: like ScriptTask::cmd_set_watch_rect with the height too: left, back, above, right, front and below. */
s8 ScriptTask::cmd_set_watch_box(void *unused1, s32 *args)
{
    s32 i;
    struct ScriptWatch *watch = &gFieldScript->watches[*args++];
    u32 flags = *args++;
    struct WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        for (i = 0; i < 6; i++)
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
s8 ScriptTask::cmd_start_watch(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    struct ScriptWatch *watch;

    gFieldScript->watchMask |= 1 << *args;
    watch = &gFieldScript->watches[*args++];
    watch->kind = *args++;
    watch->mode = *args++;
    watch->expect = *args++;
    watch->delay = *args++;
    watch->script = *args;

    if (obj != NULL)
        watch->obj = obj;
    return 1;
}

/* Runs the side thread for one frame. While it waits for the camera, it keeps scrolling the camera
 * instead. */
void SideScript::run()
{
    u8 *curThread = &gFieldScript->curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    s32 cmd[13];
    u32 done;
    u8 idle;

    update_waits();
    *curThread = FIELD_THREAD_SIDE;

    thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
    if ((thread->flags & SCRIPT_WAIT_SCROLL) != 0)
    {
        ((struct Room *)parent)->step_scroll();
        return;
    }

    if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) != 0)
        return;

    owner = this;
    idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
    if (idle)
        return;

    done = owner->next_command(NULL, thread);
    while (done == 0)
    {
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
    gFieldScript = heap_alloc_block(1, sizeof(struct FieldScriptState), "MEVI");
    gMemFill(0, gFieldScript, sizeof(struct FieldScriptState));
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
bool ScriptTask::run_thread(struct FieldObj *obj, struct ScriptThread *thread)
{
    s32 args[13];

    if (!(thread->flags & 1))
        return false;

    while (!next_command(obj, thread))
    {
        script_fetch_command(thread, args, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
        if (run_command(obj, thread, args) == 0)
            return true;
    }

    return true;
}

void ScriptTask::check_scroll(void *unused, struct ScriptThread *thread)
{
    if (((struct Room *)parent)->is_scrolling() == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
}

void ScriptTask::check_move(struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj->move_running() == 0)
        thread->flags ^= SCRIPT_WAIT_MOVE;
}

void ScriptTask::check_jump(struct FieldObj *obj, struct ScriptThread *thread)
{
    if (!obj->jump_running())
        thread->flags ^= SCRIPT_WAIT_MOTION;
}

/* Starts the script queued behind the one the thread has finished. */
void ScriptTask::thread_start_queued(struct ScriptThread *thread)
{
    if (thread->nextPc != 0 && !(thread->flags & 1))
    {
        thread_start_script(thread, thread->nextPc, thread->nextEnd, thread->nextFlags, thread->nextCaller);
    }
}

/* Whether the object is on its way and nothing that would stop it is in the way. */
bool ScriptTask::obj_move_is_free(struct FieldObj *obj)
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

/* Pauses the script of object args[1] (args[0] = 0) or lets it go on (1). */
s8 ScriptTask::cmd_pause_object_script(struct ScriptThread *unused, s32 *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args[1]);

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

/* Waits while a script this thread started runs on object rec[1] (rec[0] = 0) or on any of the `count`
 * objects of the room. objRef is the object whose thread it is, otherwise `caller` is its number. */
s8 ScriptTask::cmd_wait_object_script(struct FieldObj *objRef, struct ScriptThread *thread, s32 *rec,
                                      u8 caller, u16 count)
{
    struct FieldObj **entry;
    s16 n;

    entry = ((struct Room *)parent)->entries;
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

/* Ends the script of object args[0] and its move. */
s8 ScriptTask::cmd_stop_object_script(struct ScriptThread *unused, s32 *args)
{
    struct FieldObj **entry = &((struct Room *)parent)->entries[args[0]];
    struct FieldObj *obj = *entry;
    struct ScriptThread *thread = &obj->ai.thread;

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
s8 ScriptTask::cmd_allow_second_event(void *unused1, s32 *args)
{
    gFieldScript->eventsOverlap = *args;
    return 1;
}

s8 ScriptTask::cmd_branch_if_thread_runs(struct ScriptThread *thread, s32 *args)
{
    /* The numbers the commands give the threads */
    struct ScriptThread *asked;
    switch (*args++)
    {
    case 0:
        asked = &gFieldScript->threads[FIELD_THREAD_ROOM];
        break;
    case 1:
        asked = &gFieldScript->threads[FIELD_THREAD_SIDE];
        break;
    case 2:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        break;
    case 3:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        break;
    }

    if (asked->flags & SCRIPT_RUNNING)
        thread->pc = *args;
    return 1;
}

s8 ScriptTask::cmd_set_var_thread_runs(struct ScriptThread *thread, s32 *args, s32 *vars)
{
    /* The numbers the commands give the threads */
    struct ScriptThread *asked;
    switch (args[1])
    {
    case 0:
        asked = &gFieldScript->threads[FIELD_THREAD_ROOM];
        break;
    case 1:
        asked = &gFieldScript->threads[FIELD_THREAD_SIDE];
        break;
    case 2:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        break;
    case 3:
        asked = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        break;
    }

    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[0], asked->flags & SCRIPT_RUNNING);
    return 1;
}

/* Jumps to args[1] if the last script an object started is args[0]. */
s8 ScriptTask::cmd_branch_if_last_script(struct ScriptThread *thread, s32 *args)
{
    if (gFieldScript->scriptId == *args++)
        thread->pc = *args;
    return 1;
}

s8 ScriptTask::cmd_branch(struct ScriptThread *thread, s32 *src)
{
    thread->pc = *src;
    return 1;
}

/* Whether walls (args[0] != 0) or objects stop the moves of the own object. */
s8 ScriptTask::cmd_set_move_stops(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    if (*args++ != 0)
        obj->moveStopsAtTiles = *args;

    else
        obj->moveStopsAtObjs = *args;

    return 1;
}

s8 ScriptTask::cmd_set_palette_slot(struct FieldObj *obj, void *unused, s32 *args)
{
    /* The object an argument names, which can be the one whose this runs */
    if (*args == ENTRY_OWN)
    {
        args++;
    }
    else
    {
        obj = *(((struct Room *)parent)->entries + *args);
        args++;
    }

    obj->set_palette_slot(*args);
    return 1;
}

s8 ScriptTask::cmd_flip_object(struct FieldObj *obj, void *unused, s32 *args)
{
    /* The object an argument names, which can be the one whose this runs */
    if (*args == ENTRY_OWN)
    {
        args++;
    }
    else
    {
        obj = *(((struct Room *)parent)->entries + *args);
        args++;
    }

    obj->sprite->flipX ^= *args;
    return 1;
}

/* The block has been hit (0) or can be hit again (1). */
s8 ScriptTask::cmd_use_up_block(struct FieldObj *obj, void *unused2, s32 *kind)
{
    switch (*kind)
    {
    case 0:
        ((struct Block *)obj)->use_up();
        break;
    case 1:
        ((struct Block *)obj)->refill();
        break;
    }

    return 1;
}

/* The own object plays animation args[1] of sprite args[0] of its table args[3] times, mirrored by
 * args[2]. */
u32 ScriptTask::cmd_play_sprite_anim(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[3]);
    if (args[3] != 0)
    {
        obj->set_table_sprite(*args);
    }
    else
    {
        obj->override_table_sprite(*args);
    }

    obj->set_dir_anim(args[1], 0);
    return thread_wait_for_anim(thread, obj->sprite, args[3], args[2]);
}

/* The own object holds frame args[2] of animation args[1] of sprite args[0] of its table; args[3] mirrors
 * it. */
s8 ScriptTask::cmd_show_sprite_anim(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    obj->set_state(OBJ_STATE_STILL);
    obj->save_anim(0);
    obj->override_table_sprite(*args);
    obj->set_dir_anim(args[1], args[2]);
    obj->sprite->flipX ^= args[3];

    return 1;
}

/* The own object plays animation args[0] args[2] times, mirrored by args[1]. */
u32 ScriptTask::cmd_play_anim(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[2]);
    obj->set_dir_anim(args[0], 0);
    if (args[2] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    return thread_wait_for_anim(thread, obj->sprite, args[2], args[1]);
}

/* The own object holds frame args[1] of animation args[0] (SAME_ANIM: the one it has); args[2] mirrors it. */
s8 ScriptTask::cmd_show_anim(struct FieldObj *obj, void *unused2, s32 *args)
{
    obj->set_state(OBJ_STATE_STILL);
    if (args[0] == SAME_ANIM)
        args[0] = obj->sprite->anim;

    obj->save_anim(0);
    obj->set_dir_anim(args[0], args[1]);
    obj->kindSaved0 = 0;
    obj->sprite->flipX ^= args[2];

    return 1;
}

/* Bro args[0] leads from now on and the player steers (NO_LEADER: nobody does). args[1] says how they change
 * places. */
s8 ScriptTask::cmd_set_leader(void *unused, s32 *args)
{
    u32 want = args[0];
    u32 stored;

    if (want != NO_LEADER)
    {
        if (((struct Room *)parent)->leader != want)
        {
            if (((struct Room *)parent)->together)
                ((struct Room *)parent)->bros_change_places(args[1]);
            else
                ((struct Room *)parent)->switch_bro(args[1]);
        }

        stored = args[0];
        ((struct Room *)parent)->give_control();
    }
    else
    {
        stored = NO_LEADER;
        ((struct Room *)parent)->take_control();
    }

    gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = stored;
    return 0;
}

/* The object goes back to its usual sprite. */
s8 ScriptTask::cmd_entry_restore_sprite(void *unused, s32 *args)
{
    (*(((struct Room *)parent)->entries + args[0]))->undo_override_0();
    return 1;
}

s8 ScriptTask::cmd_entry_set_state(void *unused, s32 *args)
{
    (*(((struct Room *)parent)->entries + *args++))->set_state(*args);
    return 1;
}

u32 ScriptTask::cmd_entry_play_sprite_anim(void *unused, struct EntryChangeSpriteCmd *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args->entry);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(0);

    if (args->times != 0)
    {
        obj->set_table_sprite(args->sprite);
    }
    else
    {
        obj->override_table_sprite(args->sprite);
    }

    obj->set_dir_anim(args->anim, 0);
    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args->times, args->flip);
}

/* Object args[0] holds frame args[3] of animation args[2] of sprite args[1] of its table; args[4] mirrors
 * it. */
s8 ScriptTask::cmd_entry_show_sprite_anim(void *unused, s32 *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args[0]);

    obj->set_state(OBJ_STATE_STILL);
    obj->save_anim(0);
    obj->override_table_sprite(args[1]);
    obj->set_dir_anim(args[2], args[3]);
    obj->sprite->endMode = ANIM_LOOP;
    obj->sprite->flipX ^= args[4];

    return 1;
}

/* Object args[0] plays animation args[1] args[3] times, mirrored by args[2]. */
u32 ScriptTask::cmd_entry_play_anim(void *unused, s32 *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args[0]);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[3]);
    obj->set_dir_anim(args[1], 0);
    if (args[3] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args[3], args[2]);
}

/* Object args[0] holds frame args[2] of animation args[1]; args[3] mirrors it. */
s8 ScriptTask::cmd_entry_show_anim(void *unused, s32 *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args[0]);

    obj->set_state(OBJ_STATE_STILL);
    obj->save_anim(0);
    obj->set_dir_anim(args[1], args[2]);
    obj->kindSaved0 = 0;
    obj->sprite->endMode = ANIM_LOOP;
    obj->sprite->flipX ^= args[3];

    return 1;
}

/* The own object plays animation args[0] args[2] times, mirrored by args[1], and then stands again. */
u32 ScriptTask::cmd_play_anim_then_idle(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[2]);
    obj->set_dir_anim(args[0], 0);
    if (args[2] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    thread->flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(thread, obj->sprite, args[2], args[1]);
}

/* Object args[0] plays animation args[1] args[3] times, mirrored by args[2], and then stands again. */
u32 ScriptTask::cmd_entry_play_anim_then_idle(void *unused, s32 *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + args[0]);

    obj->set_state(OBJ_STATE_PLAY);
    obj->save_anim(args[3]);
    obj->set_dir_anim(args[1], 0);
    if (args[3] != 0)
        obj->kindSaved1 = 0;
    else
        obj->kindSaved0 = 0;

    obj->ai.thread.flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(&obj->ai.thread, obj->sprite, args[3], args[2]);
}

s8 ScriptTask::cmd_set_palette_anim(struct FieldObj *obj, void *unused2, u16 *args)
{
    obj->set_palette_anim(*args);
    return 1;
}

/* The same two for the own object. */
s8 ScriptTask::cmd_control_palette_anim(struct FieldObj *obj, void *unused2, s32 *args)
{
    switch (args[0])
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
s8 ScriptTask::cmd_entry_set_palette_anim(void *unused, s32 *args)
{
    (*(((struct Room *)parent)->entries + *args++))->set_palette_anim((u16)*args);
    return 1;
}

/* The animation of the palette of object args[0] (args[1]: enum PaletteAnimControl). */
s8 ScriptTask::cmd_entry_control_palette_anim(void *unused, s32 *args)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + *args++);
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

/* Script command: moves the object to (args[2] to args[4]), in tiles when args[0] is set, and waits
 * for it. args[1] bit 0: relative, bits 1-2: how args[5] is meant (1: a speed). */
s8 ScriptTask::cmd_move_object(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    bool moves;
    u32 result;

    if (args[0] != 0)
    {
        args[2] <<= 4;
        args[3] <<= 4;
        args[4] <<= 4;
    }

    if (((args[1] >> 1) & 3) == 1)
    {
        s32 value = args[5];

        args[5] = (value & 0x40) ? (value & 0xF) << 4 : value << 8;
        if (args[5] != 0)
            obj->set_move_speed(args[5]);
    }

    moves = obj->start_straight_move((args[1] >> 1) & 3, args[1] & 1, args[2], args[3], args[4], args[5]);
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
s8 ScriptTask::cmd_move_in_direction(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    s32 x;
    s32 y;
    s32 z;
    s32 flags;

    direction_offset(args, &x, &y, &z);
    args += 3;

    flags = *args++;
    if ((flags & 3) == 1)
    {
        s32 speed = *args;

        *args = (speed & 0x40) ? (speed & 0xF) << 4 : speed << 8;
        if (*args != 0)
            obj->set_move_speed(*args);
    }

    obj->start_straight_move(flags & 3, 1, x, y, z, args[0]);
    wait_for_move(obj, thread, 0);
    return 0;
}

/* Script command: moves the object to where entry args[0] of the room is, and waits for it. */
s8 ScriptTask::cmd_move_to_entry(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    struct FieldObj *entry = *(((struct Room *)parent)->entries + args[0]);
    bool moves =
        obj->start_straight_move(MOVE_BY_SPEED, 0, entry->posX >> 8, entry->posY >> 8, entry->posZ >> 8, 0);

    if (moves)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* Script command: puts the object at a point (struct PlaceArgs). The camera goes along if it follows the
 * object. */
s8 ScriptTask::cmd_place_at_point(struct FieldObj *obj, void *unused2, struct PlaceArgs *args)
{
    s32 flags = args->inTiles;
    s32 listFocus;

    if (flags != 0)
    {
        args->x <<= 4;
        args->y <<= 4;
        args->z <<= 4;

        if ((flags & 0xF) == 0)
        {
            args->x += 8;
            args->y = (args->y >> 4 << 4) + 8;
        }
    }

    obj->place(args->x * ONE_PIXEL, args->y * ONE_PIXEL, args->z * ONE_PIXEL, args->warp, args->relative);
    listFocus = 0;

    if (((struct Room *)parent)->cameraFollows)
    {
        if (((struct Room *)parent)->cameraTarget == obj->index)
            listFocus = 1;
    }

    if (listFocus & args->warp)
        ((struct Room *)parent)->camera_jump_to_entry(obj->index, 0);
    return 0;
}

/* Script command: puts the object where entry args[0] of the room is. The camera goes along if it
 * follows the object. */
s8 ScriptTask::cmd_place_at_entry(struct FieldObj *obj, void *unused2, s32 *args)
{
    struct FieldObj *entry = *(((struct Room *)parent)->entries + args[0]);

    obj->place(entry->posX, entry->posY, entry->posZ + entry->zOffset, 1, 0);
    if (((struct Room *)parent)->cameraFollows && ((struct Room *)parent)->cameraTarget == obj->index)
        ((struct Room *)parent)->camera_jump_to_entry(((struct Room *)parent)->cameraTarget, 0);
    return 0;
}

/* Script command: moves the object beside entry args[0] of the room (args[1] to args[3] pixels away)
 * in one frame. */
s8 ScriptTask::cmd_move_beside_entry(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    struct FieldObj *entry = *(((struct Room *)parent)->entries + args[0]);
    bool moves = obj->start_straight_move(MOVE_BY_FRAMES, 0, (entry->posX >> 8) + args[1],
                                          (entry->posY >> 8) + args[2], (entry->posZ >> 8) + args[3], 1);

    if (moves)
    {
        wait_for_move(obj, thread, 0);
        return 0;
    }

    return 1;
}

/* Script command: starts a jump with launch speed args[0] (0) or that many pixels high (1) and waits for
 * it, sets the gravity of the object's jumps (2), or ends its jump (3). */
s8 ScriptTask::cmd_jump(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    u32 mode = *args++;

    if ((mode & 2) == 0)
    {
        obj->start_jump(mode, args[0]);
        thread->flags |= SCRIPT_WAIT_MOTION | SCRIPT_WAIT_MOVE;
    }
    else if (mode == 2)
    {
        obj->set_jump_gravity((s16)*args);
    }
    else
    {
        obj->end_jump();
    }

    return 1;
}

/* Script command: the same for the thread's own object. */
s8 ScriptTask::cmd_branch_if_jumping(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    bool jumping = ~obj->jumpFrame >> 31;
    u32 expect = *args++;

    if (jumping == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: jumps to args[2] if entry args[0] of the room is in a jump (args[1] = 1) or not (0). */
s8 ScriptTask::cmd_branch_if_entry_jumping(struct ScriptThread *thread, s32 *args)
{
    u32 index = *args++;
    struct FieldObj *obj = *(((struct Room *)parent)->entries + index);
    bool jumping = ~obj->jumpFrame >> 31;
    u32 expect = *args++;

    if (jumping == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: scales the object's width (flag bit 2) and height (bit 3) to args[1]; bit 0: relative,
 * bit 1: whether args[2] is a time or a step. */
s8 ScriptTask::cmd_tween_scale(struct FieldObj *obj, void *unused2, s32 *args)
{
    if (args[0] & 4)
        obj->tween_scale_x(((args[0] >> 1) & 1) + 1, args[0] & 1, args[1], args[2]);

    if (args[0] & 8)
        obj->tween_scale_y(((args[0] >> 1) & 1) + 1, args[0] & 1, args[1], args[2]);
    return 1;
}

/* Script command: turns the object's sprite by angle args[1]; flags bit 0: the other way round, bit 1:
 * whether args[2] is a time or a step. */
s8 ScriptTask::cmd_tween_rotation(struct FieldObj *obj, void *unused2, s32 *args)
{
    s32 flags = args[0];
    u32 mode = ((flags >> 1) & 1) + 1;

    obj->tween_rotation(mode, args[1], (flags & 1) ? -1 : 1, args[2]);
    return 1;
}

/* Script command: ends the tweens of the object's size or rotation, or waits for them (enum TweenControl). */
s8 ScriptTask::cmd_control_tweens(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    switch (args[0])
    {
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

/* Script command: sets the two distances an enemy picks from when it wanders. Flags: bit 0 means tiles,
 * bit 1 its body. */
s8 ScriptTask::cmd_set_wander_lengths(struct Enemy *obj, void *unused2, s32 *args)
{
    u32 flags = args[0];
    s16 scale;
    struct FieldObjWander *wander;

    if ((flags & 2) != 0)
        obj = (struct Enemy *)obj->body;

    scale = 1;
    flags &= 1;
    args++;

    if (flags != 0)
        scale = 16;

    wander = &obj->ai.params.wander;
    wander->length[0] = *args++ * scale;
    wander->length[1] = *args * scale;

    return 1;
}

/* Script command: sets the start or the destination (args[1]: bits of enum MovePoint) of the enemy's walk.
 * With args[0] set it is that of its body. */
s8 ScriptTask::cmd_set_move_points(struct Enemy *obj, void *unused2, s32 *args)
{
    if (*args++ != 0)
        obj = (struct Enemy *)obj->body;

    if ((*args & MOVE_POINT_IN_TILES) != 0)
    {
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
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

/* Script command: like ScriptTask::cmd_change_room, with the place in cells. */
s8 ScriptTask::cmd_change_room_cells(void *unused, struct ChangeRoomArgs *args)
{
    args->x = args->x << 12;
    args->y = args->y << 12;
    args->z = (args->z << 11) / 5;

    if (args->script == -1)
        args->script = 0;
    ((struct Room *)parent)
        ->change_room(args->room, args->flags & 1, args->dir, args->x, args->y, args->z, 0, args->script,
                      args->music, (args->flags >> 1) & 1);
    return 0;
}

/* Script command: takes the bros to a place in another room. */
s8 ScriptTask::cmd_change_room(void *unused, struct ChangeRoomArgs *args)
{
    args->x = args->x * ONE_PIXEL;
    args->y = args->y * ONE_PIXEL;
    args->z = args->z * ONE_PIXEL;

    if (args->script == -1)
        args->script = 0;
    ((struct Room *)parent)
        ->change_room(args->room, args->flags & 1, args->dir, args->x, args->y, args->z, 0, args->script,
                      args->music, (args->flags >> 1) & 1);
    return 0;
}

/* Script command: scrolls the camera to (args[2], args[3]), in tiles when args[0] is set. args[1] bit 0:
 * relative, bits 1-2: how args[4] is meant (1: a speed). */
s8 ScriptTask::cmd_scroll_camera(struct ScriptThread *thread, s32 *args)
{
    s32 flags;
    u32 mode;

    if (args[0] != 0)
    {
        args[2] <<= 4;
        args[3] <<= 4;
    }

    mode = (args[1] >> 1) & 3;
    flags = args[1];
    if (mode == 1)
        args[4] = (args[4] & 0x40) ? (args[4] & 0xF) << 4 : args[4] << 8;
    ((struct Room *)parent)->start_scroll((flags >> 1) & 3, flags & 1, args[2], args[3], args[4]);
    thread->flags |= SCRIPT_WAIT_SCROLL;

    return 0;
}

/* Script command: how fast BG1 (args[1]) and BG2 (args[2]) follow the camera. With args[0] = 1 only the
 * sideways speeds change. It writes into gAreaEntryTable, which is in the ROM, so nothing happens; the
 * map code uses the copy gAreaLayerCfg. */
s8 ScriptTask::cmd_set_layer_speeds(void *unused, s32 *args)
{
    s32 bg1Speed;
    s32 bg2Speed;
    struct AreaEntry *area;

    bg1Speed = args[1];
    if (bg1Speed & 0x40)
    {
        bg1Speed &= 0x3F;
        bg1Speed = (u32)bg1Speed >> 2;
    }
    else
    {
        bg1Speed = (bg1Speed > 1) ? 3 : 0;
    }

    bg2Speed = args[2];
    if (bg2Speed & 0x40)
    {
        bg2Speed &= 0x3F;
        bg2Speed = (u32)bg2Speed >> 2;
    }
    else
    {
        bg2Speed = (bg2Speed > 1) ? 3 : 0;
    }

    area = (struct AreaEntry *)((struct Room *)parent)->area;
    area->layerMode = (bg1_speed_bits(bg1Speed) | bg2_speed_bits(bg2Speed)) | (args[0] << 3) | args[0];
    return 0;
}

/* Script command: scrolls the camera to the leading bro, at speed args[1], or in args[1] frames when
 * args[0] is set. */
s8 ScriptTask::cmd_scroll_to_leader(struct ScriptThread *thread, s32 *args)
{
    s32 x;
    s32 y;

    if (args[0] == 0)
        args[1] = (args[1] & 0x40) ? (args[1] & 0xF) << 4 : args[1] << 8;

    ((struct Room *)parent)->entry_screen_pos(((struct Room *)parent)->leader, &x, &y);
    ((struct Room *)parent)->start_scroll(args[0] + 1, 1, x - 120, y - 100, args[1]);
    thread->flags |= SCRIPT_WAIT_SCROLL;

    return 0;
}

/* Script command: waits while a motion that this thread started runs. */
s8 ScriptTask::cmd_wait_motion(struct FieldObj *obj, struct ScriptThread *thread)
{
    struct MotionSlot *slot = gFieldScript->motions;
    s32 i;

    for (i = 0; i < 4; i++)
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

/* Script command: makes change args[0] of the map. */
s8 ScriptTask::cmd_change_map(void *unused, u16 *args)
{
    (((struct Room *)parent)->map)->make_change(args[0]);
    return 0;
}

/* Script command: starts animation args[0] of the map. */
s8 ScriptTask::cmd_start_map_animation(void *unused, u16 *args)
{
    (((struct Room *)parent)->map)->start_tile_anim(args[0]);
    return 0;
}

/* Script command: starts palette animation args[0] of the map, one that does not run by itself. */
s8 ScriptTask::cmd_start_map_palette_anim(void *unused, u8 *args)
{
    (((struct Room *)parent)->map)->start_palette_anim(args[0]);
    return 1;
}

/* Script command: stops palette animation args[0] of the map; with args[4] the palette gets its old colours
 * back. */
s8 ScriptTask::cmd_stop_map_palette_anim(void *unused, u8 *args)
{
    (((struct Room *)parent)->map)->stop_palette_anim(args[0], args[4]);
    return 1;
}

/* Script command: lets the shake end once the offset is back near 0. */
s8 ScriptTask::cmd_stop_shake(void *unused1, s32 *args)
{
    gFieldScript->shakeMode = SHAKE_SETTLE;
    return 1;
}

/* Script command: waits until the shake is over. */
s8 ScriptTask::cmd_wait_shake(struct ScriptThread *thread, s32 *args)
{
    if (gFieldScript->shakeCount != 0 || gFieldScript->shakeMode != SHAKE_OFF)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: marks change args[0] of the current map as made or not (args[1]), for the next time the
 * map is loaded. */
s8 ScriptTask::cmd_set_map_change_flag(void *unused1, s32 *args)
{
    set_flag(NULL, NULL, MAP_CHANGE_FLAG_BASE + gMapChanges[gAreaLayerCfg.changeSet].list[args[0]].flag,
             args[1]);
    return 1;
}

/* Script command: bit 0 of the argument says whether the camera is centred; with bit 1 nothing changes. */
s8 ScriptTask::cmd_set_camera_centered(void *unused, s32 *args)
{
    if (((*args >> 1) & 1) == 0)
    {
        ((struct Room *)parent)->cameraCentered = *args & 1;
    }

    return 1;
}

/* Script command: fades the whole screen or starts a circle wipe (enum ScreenFade). */
s8 ScriptTask::cmd_fade_screen(void *unused, s32 *args)
{
    u16 mode = 0;
    u16 colour;
    s32 x;
    s32 y;

    switch (*args++)
    {
    case SCREEN_FROM_BLACK:
        mode = FADE_IN;
        colour = RGB_BLACK;
        break;

    case SCREEN_TO_BLACK:
        mode = FADE_OUT;
        colour = RGB_BLACK;
        break;

    case SCREEN_FROM_WHITE:
        mode = FADE_IN;
        colour = FADE_WHITE;
        break;

    case SCREEN_TO_WHITE:
        mode = FADE_OUT;
        colour = FADE_WHITE;
        break;

    case SCREEN_CIRCLE_CLOSES:
        mode = 1;

    case SCREEN_CIRCLE_OPENS:
        ((struct Room *)parent)->entry_screen_pos(((struct Room *)parent)->front->index, &x, &y);
        ((struct Room *)parent)->start_circle_wipe(FADE_CIRCLE_OPEN + mode, *args, x, y - 16);
        return 1;

    default:
        mode = *args;
        break;
    }

    ((struct Room *)parent)->start_fade(mode, *args, colour, ALL_PALETTES, ALL_PALETTES);
    return 1;
}

/* Script command: like ScriptTask::cmd_fade_palettes_to_colour with black, or white with bit 1 of the flags. */
s8 ScriptTask::cmd_fade_palettes(void *unused, s32 *args)
{
    u32 flags = args[0];
    u16 colour = flags & 2 ? RGB_WHITE : RGB_BLACK;

    ((struct Room *)parent)->start_fade(flags & 1 ? FADE_OUT : FADE_IN, args[1], colour, args[2], args[3]);
    return 1;
}

/* Script command: fades the palettes of two masks (args[5], args[6]) to or from a colour of red, green
 * and blue parts in args[1] frames. */
s8 ScriptTask::cmd_fade_palettes_to_colour(void *unused, s32 *args)
{
    ((struct Room *)parent)
        ->start_fade(args[0] != 0 ? FADE_OUT : FADE_IN, args[1], RGB(args[2], args[3], args[4]), args[5],
                     args[6]);
    return 1;
}

/* Script command: waits until the running fade or wipe is over. */
s8 ScriptTask::cmd_wait_fade(struct ScriptThread *thread)
{
    if (((struct Room *)parent)->fade_running() == 1)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: puts the running fade on hold or goes on with it (enum FadeControl). */
s8 ScriptTask::cmd_control_fade(void *unused, s32 *args)
{
    s32 mode = *args;

    switch (mode)
    {
    case FADE_GO_ON:
    case FADE_GO_BACK:
        ((struct Room *)parent)->resume_fade(mode);
        break;
    case FADE_ON_HOLD:
        ((struct Room *)parent)->hold_fade();
        break;
    }

    return 1;
}

/* Script command: opens menu args[0], the save menu for SCRIPT_SAVE_MENU. */
s8 ScriptTask::cmd_open_menu(void *unused, s32 *args)
{
    if (*args != SCRIPT_SAVE_MENU)
        ((struct Room *)parent)->request_menu(*args);
    else
        ((struct Room *)parent)->request_save_menu();

    return 0;
}

/* Script command: 0 asks for the Game Over screen, 1 for the ending. */
s8 ScriptTask::cmd_end_game(void *unused, s32 *args)
{
    switch (*args)
    {
    case 0:
        ((struct Room *)parent)->request_game_over();
        break;
    case 1:
        ((struct Room *)parent)->request_ending();
        break;
    }

    return 1;
}

/* Script command: jumps to args[1] if the bros have no items and no gear (args[0] = 1), or some (0). */
s8 ScriptTask::cmd_branch_if_inventory_empty(struct ScriptThread *thread, s32 *args)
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
s8 ScriptTask::cmd_allow_switch(void *unused, s32 *args)
{
    struct Room *room = (struct Room *)parent;
    u32 allowed = args[0];
    room->maySwitch = allowed;

    return 1;
}

/* Script command: waits until the bros are together. */
s8 ScriptTask::cmd_wait_bros_together(struct ScriptThread *thread, s32 *args)
{
    if (!((struct Room *)parent)->together)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: lets the spinning bros turn on the peg they touch (0), or be carried up by the whirlwind
 * (2). 1 and 3 wait until that is over. */
s8 ScriptTask::cmd_control_spin(struct ScriptThread *thread, s32 *args)
{
    s32 mode = (*args >> 1) & 0xF;

    switch (mode)
    {
    case 0:
        switch (*args & 1)
        {
        case 0:
            ((struct Room *)parent)->bros_spin_onto_peg();
            break;

        case 1:
            if (((struct Room *)parent)->bros_on_peg())
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            break;
        }
        break;

    case 1:
        switch (mode & *args)
        {
        case 0:
            ((struct Room *)parent)->bros_spin_into_whirl();
            break;

        case 1:
            if (((struct Room *)parent)->bros_in_whirl())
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
s8 ScriptTask::cmd_control_pair(void *unused, s32 *args)
{
    u32 mode = *args;

    switch (mode)
    {
    case PAIR_READY_SURF:
        ((struct Room *)parent)->bros_ready_surf();
        break;
    case PAIR_START_SURF:
        ((struct Room *)parent)->bros_start_surf();
        break;
    case PAIR_END_SURF:
        ((struct Room *)parent)->bros_end_surf();
        break;
    case PAIR_SURF_INTO_WHIRLPOOL:
        ((struct Room *)parent)->bros_surf_into_whirlpool(1);
        break;

    case PAIR_HAMMER_COLOUR:
        ((struct Room *)parent)->set_hammer_color();
        break;
    case PAIR_END_TOOL:
        ((struct Room *)parent)->front_bro_end_tool();
        break;

    case PAIR_STOP_SURF:
        ((struct Room *)parent)->bros_stop_surf();
        break;
    default:
        ((struct Room *)parent)->bros_set_pair_move(mode, 0);
        break;
    }

    return 1;
}

/* Script command: sets what the bros are doing together (enum PairMove); 5 does nothing. */
s8 ScriptTask::cmd_set_pair_move(void *unused, s32 *args)
{
    u32 mode = *args;

    if (mode != 5)
        ((struct Room *)parent)->bros_set_pair_move_unstuck(mode);
    return 1;
}

/* Script command: an effect of the whole screen (enum RoomDisplay). */
s8 ScriptTask::cmd_room_display(void *unused, s32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case DISPLAY_BATTLE_TRANSITION:
        ((struct Room *)parent)->start_battle_transition(*args, 0);
        break;
    case DISPLAY_WAVES:
        ((struct Room *)parent)->start_waves(0);
        break;
    case DISPLAY_NO_WAVES:
        ((struct Room *)parent)->stop_waves();
        break;
    }

    return 1;
}

/* Script command: waits until the room's transition is over. */
s8 ScriptTask::cmd_wait_room_transition(struct ScriptThread *thread)
{
    if (((struct Room *)parent)->in_transition())
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: waits until neither bro is in the middle of an action. */
s8 ScriptTask::cmd_wait_bros_action(struct ScriptThread *thread)
{
    if (((struct Room *)parent)->bros_in_technique())
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Script command: brings the defeated enemies of the room back if args[0] is 0. */
s8 ScriptTask::cmd_revive_enemies(void *unused, s32 *args)
{
    if (*args == 0)
        ((struct Room *)parent)->revive_enemies();
    return 1;
}

/* Script command: stores the direction (one of 8) from one entry to another in a script variable. With
 * flag set the variable gets garbage. */
s8 ScriptTask::cmd_set_var_direction(struct ScriptThread *thread, struct VarDirCmd *cmd, s32 *vars)
{
    struct FieldObj *from = ((struct Room *)parent)->entries[cmd->from];
    struct FieldObj *to = ((struct Room *)parent)->entries[cmd->to];
    u32 direction;

    if (cmd->flag == 0)
        direction = direction_octant(from->posX, from->posY, to->posX, to->posY);
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, cmd->var, direction);
    return 1;
}

/* Script command: stores the address of the map cell at (args[2], args[3]) in script variable args[0].
 * The point is in pixels when args[1] is set, else in cells. */
s8 ScriptTask::cmd_set_var_map_cell(struct ScriptThread *thread, s32 *args, s32 *vars)
{
    void *tile;

    if (args[1] != 0)
    {
        args[2] >>= 4;
        args[3] >>= 4;
    }

    tile = (((struct Room *)parent)->map)->tile_at(args[2], args[3]);
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[0], tile);
    return 1;
}

/* Script command: stores the keys pressed at the touched object in script variable args[0]. */
s8 ScriptTask::cmd_set_var_contact_keys(struct ScriptThread *thread, s32 *args, s32 *vars)
{
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[0], ((struct Room *)parent)->contactKeys);
    return 1;
}

/* Script command: says what a watch is about. args: the watch, flags, an entry index. With flag bit 1 the
 * entry is what has to be in box (flag bit 0), and an index past the last entry stands for the active
 * bro, or the leading one when it is odd. Without it the entry is the object the watch is for. */
s8 ScriptTask::cmd_set_watch_object(void *unused, s32 *args)
{
    struct FieldScriptState **state = &gFieldScript;
    s32 index = *args++;
    struct ScriptWatch *watch = &(*state)->watches[index];
    u32 flags = *args++;

    struct WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        u8 *count = &((struct Room *)parent)->entryCount;
        s32 entryId = *args;

        if (entryId >= *count)
        {
            watch->useLeader = (entryId & 1) != 0;
            entryId = (u8)WATCH_BRO;
        }

        box->entry = entryId;
    }
    else
    {
        s32 entryId = *args;

        watch->obj = *(((struct Room *)parent)->entries + entryId);
    }

    return 1;
}

/* Script command: turns off watch args[1]. A nonzero args[0] does nothing. */
s8 ScriptTask::cmd_stop_watch(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    u32 flag = *args++;

    if (flag == 0)
        gFieldScript->watchMask &= ~(1 << *args);
    return 1;
}

/* Script command: jumps to args[2] if watch condition args[0] answers args[1]. */
s8 ScriptTask::cmd_branch_if_condition(struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    struct ScriptWatch *watch = &gFieldScript->query;

    if (obj != NULL)
        watch->obj = obj;
    if (gScriptConditions[args[0]]((struct Room *)parent, watch) == args[1])
        thread->pc = args[2];
    return 1;
}

/* The thread waits until its object's move ends. */
void ScriptTask::wait_for_move(struct FieldObj *obj, struct ScriptThread *thread, u32 unused)
{
    thread->flags |= SCRIPT_WAIT_MOVE;
}

/* The task that runs the side thread */
SideScript::SideScript(u8 prio, const char *tag) : ScriptTask(prio, tag)
{
    gSideScript = this;
}

SideScript::~SideScript() {}

/* Updates the waits of the side thread. */
void SideScript::update_waits()
{
    struct ScriptThread *thread = &gFieldScript->threads[FIELD_THREAD_SIDE];

    if ((thread->flags & SCRIPT_WAIT_SCROLL) && ((struct Room *)parent)->is_scrolling() == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
    if (thread->flags & SCRIPT_WAIT_TIMER)
        thread_count_wait(thread);
}

/* Runs the field's scripts for one frame: the waits and watches, the room's and the event threads, the
 * objects' own threads, then the shake, the motions and the text. */
void FieldScript::run()
{
    u8 *curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    s32 cmd[13];
    u32 done;
    u8 idle;

    curThread = &gFieldScript->curThread;
    update_waits();

    *curThread = 0;
    thread = gFieldScript->threads;
    do
    {
        if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            ((struct Room *)parent)->step_scroll();
        }
        else if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) == 0)
        {
            owner = this;
            idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
            if (!idle)
            {
                done = owner->next_command(NULL, thread);
                while (done == 0)
                {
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

    if (gFieldText->state->openBoxes != 0)
    {
        gFieldText->state->openBoxes = gFieldText->update();
        gFieldText->scroll_step();
    }
}

/* Shows text in a window that is centred on the screen at height y and as wide as the text, or as `width`
 * tiles. */
void field_script_show_window(u32 unused, u16 y, u8 *text, u16 width)
{
    s32 top = y;
    u16 lines = gTextBoxHeights[0];
    s32 x;
    const u8 *pal;

    if (width == 0)
        width = (((gFieldText->box_text_size(text, 0) >> 16) & 0xFF) + 7) >> 3;
    x = 112 - (width + 2) * 4;
    if (x < 0)
        x = 10;
    else if (x > 232 - width * 8)
        x = 232 - width * 8;

    if (top < 0)
        top = 10;
    else if (top > 148 - lines * 8)
        top = 148 - lines * 8;

    pal = gTextPalettes;
    if (gSys.gbPlayer != 0)
        pal += 32;
    CpuFastCopy(pal, BG_PALETTE(15), PALETTE_SIZE);
    gSys.bgPalDirty |= 1 << 15;
    gFieldText->box_open_text(4, x, top, width, lines, 0, TEXT_BOX_AUTO_CLOSE | 3, 0, text - 2);
}

/* Counts down the sprites shown over the text box and keeps those that follow an object above its head. */
void FieldScript::update_sprites()
{
    struct Emote *slot;
    s16 i;
    s32 x;
    s32 y;

    for (i = 0, slot = gFieldEmotes->entries; i < EMOTE_COUNT; i++, slot++)
    {
        if (gFieldEmotes->countdown(i))
        {
            if (slot->follow != 0)
            {
                struct Room *room = (struct Room *)parent;
                struct FieldObj *obj = room->entries[slot->object];

                room->entry_screen_pos(slot->object, &x, &y);
                y = y - obj->spriteHeight;
                slot->offsetX = x;
                slot->offsetY = y;
            }

            gFieldEmotes->place(i);
        }
    }
}

/* Starts the scripts of a new room: each object's own one, and script `pc` in the room's thread. The
 * watches are held back for 16 frames. */
void FieldScript::start_room(u32 pc)
{
    struct Room *room;
    struct FieldObj **entry;
    s16 left;

    gFieldScript->keysSet = 0;
    gFieldScript->keysThread = 0;
    gFieldScript->keys[2] = 0;
    gFieldScript->keys[1] = 0;
    gFieldScript->keys[0] = 0;
    gFieldScript->watchDelay = 16;
    ((struct Room *)parent)->block_keys(0);
    room = (struct Room *)parent;

    left = room->entryCount;
    entry = room->entries;
    for (; left > 0; left--, entry++)
    {
        thread_start_script(&(*entry)->ai.thread, (*entry)->defWord0, 0, SCRIPT_RUNNING, NO_CALLER);
    }

    run();

    thread_start_script(&gFieldScript->threads[FIELD_THREAD_ROOM], pc, 0, SCRIPT_RUNNING, NO_CALLER);
}

/* Starts script `pc` for entry `index` of the room on a free event thread. The object waits meanwhile,
 * and FIELD_VAR_TOUCH tells the script from where it was touched: from `dir`, or from above or below. */
void FieldScript::start_object_event(u8 index, u32 pc, u8 dir, u8 contact, u8 turns, u16 scriptId)
{
    struct FieldObj *obj;
    s32 startArgs[2];
    struct FieldScriptState *state;
    s32 held;

    obj = *(((struct Room *)parent)->entries + index);
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    state = gFieldScript;
    held = 0;

    if (state->threads[FIELD_THREAD_EVENT_1].flags & SCRIPT_RUNNING)
    {
        if (state->threads[FIELD_THREAD_EVENT_2].flags & SCRIPT_RUNNING)
            return;
        if (!state->eventsOverlap)
            return;
        held = 1;
    }

    state->heldMask |= 1 << held;
    state->heldObj[held] = index;
    gFieldScript->heldHeading[held] = obj->heading;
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
    struct FieldScriptState *state = gFieldScript;
    u32 zero;

    REG_BUF_BG0HOFS = zero = 0;
    REG_BUF_BG0VOFS = zero;
    REG_BUF_BG0CNT = (((screenOfs >> 11) & 0x1F) << 8) | ((charOfs >> 14) << 2);

    gFieldText = new (0, "AFMW", 0) TextLayer(VRAM + TILE_SIZE_4BPP + charOfs, 599 * TILE_SIZE_4BPP, 6);
    gMemFill(NO_TEXT_TILES, (void *)(VRAM + screenOfs), BG_MAP_SIZE);
    gMemFill(0, (void *)(VRAM + charOfs), TILE_SIZE_4BPP);

    gFieldScript->mapBuf = heap_alloc_block(1, BG_MAP_SIZE, "AMSW");
    gMemFill(NO_TEXT_TILES, gFieldScript->mapBuf, BG_MAP_SIZE);

    gFieldText->set_bg(0, 15, gFieldScript->mapBuf, 2, TEXT_BLANK_TILE, &state->vars[VAR_TEXT_NUMBER - 16],
                       (u16 *)&state->vars[FIELD_VAR_TEXT_ITEM - 16], &state->vars[FIELD_VAR_LEAD_HERO - 16]);
}

/* Clears the state of the scripts for a new room, except for the side thread. */
void FieldScript::reset()
{
    struct ScriptThread *thread = gFieldScript->threads;
    s16 i;

    for (i = 0; i <= 3; i++)
    {
        if (i != FIELD_THREAD_SIDE)
        {
            gMemFill(0, thread, sizeof(struct ScriptThread));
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

/* Lets the threads and objects go on whose waits are over, and starts the script of each watch whose
 * condition holds. */
void FieldScript::update_waits()
{
    s16 i = 3;
    struct ScriptThread *thread = gFieldScript->threads;
    u16 *flags = &thread->flags;
    struct ScriptThread *objThread;
    struct Room *room;
    struct FieldObj **entry;
    struct ScriptWatch *watch;
    struct ScriptWatch *next;
    u32 mask;
    struct Enemy *obj;

    for (; i > 0; i--, flags += sizeof(struct ScriptThread) / 2, thread++)
    {
        if ((*flags & SCRIPT_WAIT_SCROLL) && ((struct Room *)parent)->is_scrolling() == 0)
            *flags ^= SCRIPT_WAIT_SCROLL;
        if (*flags & SCRIPT_WAIT_TIMER)
            thread_count_wait(thread);
    }

    room = (struct Room *)parent;
    i = room->entryCount;
    entry = room->entries;
    for (; i > 0; i--, entry++)
    {
        objThread = &(*entry)->ai.thread;
        if ((objThread->flags & (SCRIPT_SUSPENDED | SCRIPT_PAUSED)) == 0)
        {
            if ((objThread->flags & SCRIPT_WAIT_MOVE) && (*entry)->move_running() == 0)
                objThread->flags ^= SCRIPT_WAIT_MOVE;
            if ((objThread->flags & SCRIPT_WAIT_MOTION) && !(*entry)->jump_running())
                objThread->flags ^= SCRIPT_WAIT_MOTION;
            if (objThread->flags & SCRIPT_WAIT_ANIM)
                count_anim(*entry, objThread);
            if ((objThread->flags & SCRIPT_WAIT_SCROLL) && ((struct Room *)parent)->is_scrolling() == 0)
                objThread->flags ^= SCRIPT_WAIT_SCROLL;
            if (objThread->flags & SCRIPT_WAIT_TIMER)
                thread_count_wait(objThread);
        }
    }

    if (gFieldScript->watchDelay != 0)
    {
        gFieldScript->watchDelay--;
        return;
    }

    next = gFieldScript->watches;
    mask = gFieldScript->watchMask;
    for (i = 0; mask != 0; i++)
    {
        if (mask & 1)
        {
            watch = next;
            obj = (struct Enemy *)watch->obj;
            if (obj == NULL || obj->type != FIELD_OBJ_ENEMY || (obj->behaves && obj->afterBattle == 0))
            {
                if (watch->delay != 0)
                {
                    watch->delay--;
                }
                else if (gScriptConditions[watch->kind]((struct Room *)parent, next) == watch->expect &&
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

    if (gFieldScript->shakeCount == 0 && gFieldScript->shakeMode == SHAKE_OFF)
        return;

    if (gFieldScript->shakeVertical)
        offset = &((struct Room *)parent)->shakeY;
    else
        offset = &((struct Room *)parent)->shakeX;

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
            edge = edge * -1;
        if (magnitude - edge <= 0)
        {
            ((struct Room *)parent)->shakeY = 0;
            ((struct Room *)parent)->shakeX = 0;
            gFieldScript->shakeMode = SHAKE_OFF;
        }
    }
}

/* Moves each running motion one step toward its target; it ends when both axes have arrived. Motions 1
 * and 2 are the offsets of the map's layers. */
void FieldScript::step_motions()
{
    struct MotionSlot *slot;
    s32 i;
    s16 arrived;

    slot = gFieldScript->motions;
    i = 0;
    for (; i <= 3; slot++, i++)
    {
        if (gFieldScript->motionMask & (1 << i))
        {
            /* bit 0: x has arrived, bit 1: y has */
            arrived = 0;

            if (slot->vx >= 0)
            {
                if (slot->x - slot->xBase >= ONE_PIXEL)
                    slot->xBase = slot->x & ~0xFF;
                slot->x = slot->x + slot->vx;
                if (slot->xLim * ONE_PIXEL <= slot->x)
                {
                    slot->x = slot->xLim * ONE_PIXEL;
                    arrived = 1;
                }
            }
            else
            {
                if (slot->xBase - slot->x >= ONE_PIXEL)
                    slot->xBase = slot->x & ~0xFF;
                slot->x = slot->x + slot->vx;
                if (slot->xLim * ONE_PIXEL >= slot->x)
                {
                    slot->x = slot->xLim * ONE_PIXEL;
                    arrived = 1;
                }
            }

            if (slot->vy >= 0)
            {
                if (slot->y - slot->yBase >= ONE_PIXEL)
                    slot->yBase = slot->y & ~0xFF;
                slot->y = slot->y + slot->vy;
                if (slot->yLim * ONE_PIXEL <= slot->y)
                {
                    slot->y = slot->yLim * ONE_PIXEL;
                    arrived = arrived | 2;
                }
            }
            else
            {
                if (slot->yBase - slot->y >= ONE_PIXEL)
                    slot->yBase = slot->y & ~0xFF;
                slot->y = slot->y + slot->vy;
                if (slot->yLim * ONE_PIXEL >= slot->y)
                {
                    slot->y = slot->yLim * ONE_PIXEL;
                    arrived = arrived | 2;
                }
            }

            switch (i)
            {
            case 1:
            case 2:

                (((struct Room *)parent)->map)
                    ->move_layer(i - 1, (slot->x - slot->xBase) / 256, (slot->y - slot->yBase) / 256);
            }

            if (arrived == 3)
                gFieldScript->motionMask &= ~(1 << i);
        }
    }
}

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
void FieldScript::start_event(u32 pc, u8 arg, u16 scriptId)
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
void FieldScript::restart_object(u8 idx, u32 pc)
{
    struct FieldObj *obj = *(((struct Room *)parent)->entries + idx);
    struct ScriptThread *thread = &obj->ai.thread;

    script_stop_waited_for(thread, obj);
    thread_start_script(thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
}

/* Makes the table of the sprites shown over the text box, and says which tiles the script timer is drawn
 * with. */
void FieldScript::init_sprites(u16 timerTile, u8 timerPalette)
{
    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    gFieldEmotes = new (0, "AFBW", 0) Emotes();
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
