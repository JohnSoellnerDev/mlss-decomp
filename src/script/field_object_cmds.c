/* Field commands: threads, flags and values of objects, the camera, swings, and what the enemies do on their
 * own. */

#include "global.h"
#include "field/obj_defs.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_camera.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/field_inline.h"
#include "script/field_object_cmds.h"
#include "script/field_room_cmds.h"
#include "script/shared_cmds.h"
#include "struct/area_entry.h"
#include "struct/field_obj.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"

/* The collision flags of an object as its record in the room's object list has them, or all off. For the bros
 * a script's choice stays (brosMarked). */
#define OBJ_RESET_COLLISION(obj, def, on)                                             \
    if ((obj)->index <= 1)                                                            \
    {                                                                                 \
        gFieldScript->brosMarked |= 1 << (obj)->index;                                \
        (obj)->solidToBros = 0;                                                       \
        (obj)->stoppedByBros = 0;                                                     \
        (obj)->touchable = 0;                                                         \
    }                                                                                 \
    else                                                                              \
    {                                                                                 \
        FIELD_OBJ_SET(obj, solidToBros, (on) ? DEF_BITS((def)->flags[0], 5, 1) : 0)   \
        FIELD_OBJ_SET(obj, stoppedByBros, (on) ? DEF_BITS((def)->flags[0], 6, 1) : 0) \
        FIELD_OBJ_SET(obj, touchable, (on) ? DEF_BITS((def)->flags[0], 7, 1) : 0)     \
    }                                                                                 \
                                                                                      \
    FIELD_OBJ_SET(obj, stoppedByObjs, (on) ? DEF_BITS((def)->flags[1], 0, 1) : 0)     \
    FIELD_OBJ_SET(obj, solidToObjs, (on) ? DEF_BITS((def)->flags[1], 1, 1) : 0)

/* Whether jumping on the enemy hurts */
#define OBJ_SET_SPIKED(obj, on)     \
    if (on)                         \
        (obj)->u.enemy.spiked |= 1; \
    else                            \
        FIELD_OBJ_SET(obj, u.enemy.spiked, (obj)->u.enemy.spiked & ~1)

#define SPRITE_SET_OBJ_MODE(sprite, mode)  \
    {                                      \
        struct Sprite *sprite_ = (sprite); \
        s32 mode_ = (mode);                \
        sprite_->oam.objMode = mode_ & 3;  \
    }

#define ARG_BIT(arg, bit) (((s32)(arg) >> (bit)) & 1)

/* A speed argument becomes 8.8 fixed point */
#define SPEED_FROM_ARG(speed)                         \
    if ((speed) & ARG_FRACTION)                       \
        (speed) = ((speed) & ARG_FRACTION_MASK) << 4; \
    else                                              \
        (speed) = (speed) << 8;

/* ==========================================================================
 * Threads
 * ========================================================================== */

/* Starts script args[1] in a thread (args[0]: enum ScriptPlace). If the first event thread is busy, it is the
 * second one. */
s8 cmd_start_thread(struct ScriptTask *script, struct ScriptThread *unused, u32 *args)
{
    s32 kind = *args++;
    struct ScriptThread *thread;
    struct ScriptThread *second;

    switch (kind)
    {
    case PLACE_ROOM:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        thread_start_script(script->ctx, thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_SIDE:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        thread_start_script(script->ctx, thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case PLACE_EVENT_1:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (SCRIPT_THREAD_IDLE(thread))
        {
            struct Room *room;

            thread_start_script(script->ctx, thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
            FIELD_EVENT_STARTED(script, room)
            break;
        }
        /* fall through */

    case PLACE_EVENT_2:
        second = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (SCRIPT_THREAD_IDLE(second) && gFieldScript->eventsOverlap)
            thread_start_script(script->ctx, second, *args, 0, SCRIPT_RUNNING, NO_CALLER);
        break;
    }

    return 1;
}

/* Ends the script of thread args[0] (enum ScriptPlace) and those it has started. Objects it has started
 * a script on no longer tell it when they are done. */
s8 cmd_stop_thread(struct ScriptTask *script, struct ScriptThread *thread, s32 *args)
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

    room = SCRIPT_ROOM(script);
    i = room->entryCount;
    entries = room->entries;
    for (; i > 0; i--, entries++)
    {
        u32 mask = ALL_BUT(SCRIPT_RESUME_CALLER);
        struct FieldObj *entry = *entries;

        if (entry->ai.thread.caller == id)
        {
            entry->ai.thread.caller = NO_CALLER;
            entry->ai.thread.flags &= mask;
        }
    }

    return 1;
}

/* ==========================================================================
 * Flags, values and animations
 * ========================================================================== */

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

/* Sets a flag (args[0]: enum ObjectFlag) of the object to args[1]. */
s8 cmd_set_object_flag(struct ScriptTask *script, struct FieldObj *obj, void *unused, s32 *args)
{
    switch (*args++)
    {
    case OBJECT_FLAG_ACTIVE_AND_VISIBLE:
        obj_set_active(obj, *args);
        /* fall through */

    case OBJECT_FLAG_VISIBLE:
        obj_set_visible(obj, *args);
        break;

    case OBJECT_FLAG_STOPPED_BY_TILES:
        FIELD_OBJ_SET(obj, stoppedByTiles, *args)
        break;

    case OBJECT_FLAG_DEPTH:
        switch (*args)
        {
        case 0:
            obj->depthLayer = DEPTH_LAYER_USUAL;
            break;
        case 1:
            obj_set_depth_layer(obj, NULL, 0);
            break;
        case 2:
            obj_set_depth_layer(obj, NULL, 1);
            break;
        }
        break;

    case OBJECT_FLAG_RECORD_COLLISION:
    {
        u8 *table = *(gRoomObjLists + SCRIPT_ROOM(script)->objList);
        const struct ObjDef *def = ROOM_OBJS_DEFS(table) + obj->index;

        OBJ_RESET_COLLISION(obj, def, *args)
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
        FIELD_OBJ_SET(obj, interacts, *args)
        break;

    case OBJECT_FLAG_FOLLOWS_FLOOR:
        FIELD_OBJ_SET(obj, followsFloor, *args)
        break;

    case OBJECT_FLAG_AIRBORNE:
        FIELD_OBJ_SET(obj, airborne, *args)
        break;

    case OBJECT_FLAG_HAS_SHADOW:
        FIELD_OBJ_SET(obj, hasShadow, *args)
        break;

    case OBJECT_FLAG_ACTIVE_OFFSCREEN:
        FIELD_OBJ_SET(obj, activeOffscreen, *args)
        break;

    case OBJECT_FLAG_ACTIVE:
        obj_set_active(obj, *args);
        break;

    case OBJECT_FLAG_SPRITE_MODE:
        SPRITE_SET_OBJ_MODE(obj->sprite, *args)
        break;

    case OBJECT_FLAG_CLIMBS_IN_AIR:
        FIELD_OBJ_SET(obj, climbsInAir, *args)
        break;

    case OBJECT_FLAG_SOLID_TO_BROS_SAVED:
        FIELD_OBJ_SET(obj, savedSolidToBros, *args)
        break;

    case OBJECT_FLAG_TURNS_TO_BRO:
        FIELD_OBJ_SET(obj, turnsToBro, *args)
        break;

    case OBJECT_FLAG_BLOCKED_BY_OPEN_TOP:
        FIELD_OBJ_SET(obj, blockedByOpenTop, *args)
        break;

    case OBJECT_FLAG_ALWAYS_ON_SCREEN:
        FIELD_OBJ_SET(obj, alwaysOnScreen, *args)
        break;

    case OBJECT_FLAG_SPIKED:
        OBJ_SET_SPIKED(obj, *args)
        break;
    }

    return 1;
}

enum ObjectValue
{
    OBJECT_DEPTH,     /* the depth layer below or above (args[1]) that of object args[2] */
    OBJECT_SPEED,     /* its walking speed (args[1] = 0) or that of its animation */
    OBJECT_COLLISION, /* the collision flags with a bit in args[2] become args[1] */
    OBJECT_TRIGGER,
    OBJECT_BOX_Y /* how far its box is moved along y */
};

/* Sets a value (args[0]: enum ObjectValue) of the object. */
s8 cmd_set_object_value(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args)
{
    s32 operand = args[2];

    switch (*args++)
    {
    case OBJECT_DEPTH:
        obj_set_depth_layer(obj, script_object(script, operand), args[0]);
        break;

    case OBJECT_SPEED:
        if (*args++ != 0)
        {
            if (args[0] & ARG_FRACTION)
                obj_set_anim_speed(obj, args[0] & ARG_FRACTION_MASK);
            else
                obj_set_anim_speed(obj, args[0] << 4);
        }
        else
        {
            if (args[0] & ARG_FRACTION)
                obj_set_move_speed(obj, (args[0] & ARG_FRACTION_MASK) << 4);
            else
                obj_set_move_speed(obj, PIXELS(args[0]));
        }
        break;

    case OBJECT_COLLISION:
        if (obj->index <= 1)
            gFieldScript->brosMarked |= 1 << obj->index;

        if (ARG_BIT(operand, 4))
        {
            FIELD_OBJ_SET(obj, solidToBros, args[0])
        }

        if (ARG_BIT(operand, 3))
        {
            FIELD_OBJ_SET(obj, stoppedByBros, args[0])
        }

        if (ARG_BIT(operand, 2))
            obj->touchable = args[0];

        if (ARG_BIT(operand, 1))
        {
            FIELD_OBJ_SET(obj, stoppedByObjs, args[0])
        }

        if (operand & 1)
        {
            FIELD_OBJ_SET(obj, solidToObjs, args[0])
        }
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

struct ObjPlaySpriteCmd
{
    u8 sprite; /* number in the object's table (overrideTableSprite) */
    u8 filler1[3];
    u32 anim;
    u8 flip;
    u8 filler9[3];
    u32 times; /* how often it plays while the script waits; 0: the script goes on at once */
};

struct PathPointCmd
{
    /* bit 0: x, y and z are in cells; above it 1: they are relative to the point before, or to the object */
    s32 flags;
    u32 number;
    s32 x;
    s32 y;
    u32 z; /* PATH_KEEP_Z: the object's height */
};

#define PATH_KEEP_Z 0x8000

struct ScrollToEntryCmd
{
    s32 flags; /* bit 0: x and y are in cells, 1-2: what `speed` is */
    u32 entry;
    s32 x; /* from the object */
    s32 y;
    u32 speed; /* a speed or the number of frames */
};

extern void *const gFieldBehaviours[];

#define FIELD_BEHAVIOUR_COUNT 0x34

/* obj_start_swing_move: how the last argument but one is meant; the scripts count from here */
#define MOTION_BY_SPEED 3

enum EntryFlag
{
    ENTRY_VISIBLE,
    ENTRY_ACTIVE_OFFSCREEN,
    ENTRY_TURNS_TO_BRO,
    ENTRY_COLLIDES, /* it has the collision flags of its record */
    ENTRY_SPIKED    /* jumping on it hurts */
};

/* Sets a flag (args[1]: enum EntryFlag) of object args[0]. */
s8 cmd_entry_set_flag(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, *args++);

    switch (*args++)
    {
    case ENTRY_VISIBLE:
        obj_set_visible(obj, *args);
        break;

    case ENTRY_ACTIVE_OFFSCREEN:
        FIELD_OBJ_SET(obj, activeOffscreen, *args)
        break;

    case ENTRY_TURNS_TO_BRO:
        FIELD_OBJ_SET(obj, turnsToBro, *args)
        break;

    case ENTRY_COLLIDES:
    {
        u8 *table = *(gRoomObjLists + SCRIPT_ROOM(script)->objList);
        const struct ObjDef *def = ROOM_OBJS_DEFS(table) + obj->index;

        OBJ_RESET_COLLISION(obj, def, *args)
        break;
    }

    case ENTRY_SPIKED:
        OBJ_SET_SPIKED(obj, *args)
        break;
    }

    return 1;
}

enum EntryValue
{
    ENTRY_WALK_SPEED, /* ENTRY_LEADER: of the leading bro */
    ENTRY_SPRITE_MODE,
    ENTRY_TRIGGER,
    ENTRY_BOX_Y,    /* how far its box is moved along y */
    ENTRY_COLLISION /* the collision flags with a bit in args[2] become bit 15 */
};

/* Sets a value (args[0]: enum EntryValue) of object args[1]. */
s8 cmd_entry_set_value(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj;
    u32 on;

    switch (*args++)
    {
    case ENTRY_WALK_SPEED:
        if (args[0] & ENTRY_LEADER)
            obj = script_object(script, SCRIPT_ROOM(script)->leader);
        else
            obj = *(SCRIPT_ROOM(script)->entries + args[0]);

        if (args[1] & ARG_FRACTION)
            obj_set_move_speed(obj, (args[1] & ARG_FRACTION_MASK) << 4);
        else
            obj_set_move_speed(obj, PIXELS(args[1]));
        break;

    case ENTRY_SPRITE_MODE:
        obj = script_object(script, *args++);
        SPRITE_SET_OBJ_MODE(obj->sprite, args[0])
        break;

    case ENTRY_TRIGGER:
        obj = script_object(script, *args++);
        FIELD_OBJ_SET(obj, trigger, args[0])
        break;

    case ENTRY_BOX_Y:
        obj = script_object(script, *args++);
        obj->boxOfsY = args[0];
        break;

    case ENTRY_COLLISION:
        obj = script_object(script, *args++);
        on = ARG_BIT(args[0], 15);
        if (obj->index <= 1)
            gFieldScript->brosMarked |= 1 << obj->index;

        if (ARG_BIT(args[0], 4))
            obj->solidToBros = on;
        if (ARG_BIT(args[0], 3))
            obj->stoppedByBros = on;
        if (ARG_BIT(args[0], 2))
            obj->touchable = on;
        if (ARG_BIT(args[0], 1))
            obj->stoppedByObjs = on;
        if (ARG_BIT(args[0], 0))
            obj->solidToObjs = on;
        break;
    }

    return 1;
}

#define CAMERA_TARGET_LEAD 0xFF

/* The camera follows object args[0], or with CAMERA_TARGET_LEAD the leading bro if args[1] says so. */
s8 cmd_set_camera_target(struct ScriptTask *script, void *unused1, u32 *args)
{
    u32 target = args[0];
    struct Room *room;
    u32 follow;

    if (target != CAMERA_TARGET_LEAD)
    {
        SCRIPT_ROOM(script)->cameraTarget = target;
        camera_start_following(SCRIPT_ROOM(script));
    }
    else
    {
        u32 leadIndex = SCRIPT_ROOM(script)->leader;

        SCRIPT_ROOM(script)->cameraTarget = leadIndex;
        room = SCRIPT_ROOM(script);
        follow = args[1];

        room->cameraFollows = follow;
    }

    if (SCRIPT_ROOM(script)->cameraFollows)
        camera_jump_to_entry(SCRIPT_ROOM(script), SCRIPT_ROOM(script)->cameraTarget, 0);
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = SCRIPT_ROOM(script)->cameraTarget;
    return 1;
}

/* Object args[0] holds frame args[1] of its animation; args[2] mirrors it. */
s8 cmd_entry_show_frame(struct ScriptTask *script, void *unused, u32 *args)
{
    u32 index = args[0];
    struct Room *room = SCRIPT_ROOM(script);
    struct FieldObj *obj = room_entry(room, index);

    obj_set_state(obj, OBJ_STATE_STILL);
    sprite_set_anim(obj->sprite, obj->sprite->anim, args[1], NULL, 0);
    obj->kindSaved0 = 0;
    obj->hasAnim0 = 0;
    obj->sprite->flags.mode = ANIM_LOOP;
    obj->sprite->oam.flipX ^= args[2];

    return 1;
}

/* The object plays an animation of another sprite of its table and then stands again. */
u32 cmd_play_sprite_anim_then_idle(struct ScriptTask *script, struct FieldObj *obj,
                                   struct ScriptThread *thread, struct ObjPlaySpriteCmd *args)
{
    obj_set_state(obj, OBJ_STATE_PLAY);
    obj_save_anim(obj, args->times);
    if (args->times != 0)
    {
        obj->savedKind1 = obj->spriteKind;
        obj->kindSaved1 = 1;
    }

    OBJ_CALL(obj, overrideTableSprite, args->sprite);
    obj_set_dir_anim(obj, args->anim, 0);
    thread->flags |= FIELD_SCRIPT_THEN_IDLE;

    return thread_wait_for_anim(script->ctx, thread, obj->sprite, args->times, args->flip);
}

struct EntryPlaySpriteCmd
{
    u32 entry;
    u8 sprite;
    u8 filler5[3];
    u32 anim;
    u8 flip;
    u8 fillerD[3];
    u32 times;
};

/* The same for another object. */
u32 cmd_entry_play_sprite_anim_then_idle(struct ScriptTask *script, void *unused1,
                                         struct EntryPlaySpriteCmd *args)
{
    struct FieldObj *obj = *(SCRIPT_ROOM(script)->entries + args->entry);

    obj_set_state(obj, OBJ_STATE_PLAY);
    obj_save_anim(obj, 0);

    if (args->times != 0)
    {
        obj->savedKind1 = obj->spriteKind;
        obj->kindSaved1 = 1;
    }

    OBJ_CALL(obj, overrideTableSprite, args->sprite);
    obj_set_dir_anim(obj, args->anim, 0);
    obj->ai.thread.flags |= FIELD_SCRIPT_THEN_IDLE;

    return thread_wait_for_anim(script->ctx, &obj->ai.thread, obj->sprite, args->times, args->flip);
}

/* Sets which sprite, animation and frame stand for party member args[0]: sprite args[1] of the room's list,
 * args[2..5] are the animation, frame, whether the menus show his other face, and mirrored. */
s8 cmd_set_party_sprite(struct ScriptTask *script, void *unused, u32 *args)
{
    u8 anim;
    u8 flipped;
    struct PartySpriteRec *rec = &gPartySpriteRecs[*args++];
    u16 objList = SCRIPT_ROOM(script)->objList;
    u8 *block = *(gRoomObjLists + objList);
    u16 *spriteIds = (u16 *)ROOM_OBJS_SPRITES(block);
    u32 entry = *args++;

    rec->spriteId = spriteIds[entry];
    anim = *args++;
    sprite_dir_anim(SPRITE_ID_BANK(rec->spriteId), SPRITE_ID_NUMBER(rec->spriteId), anim, &anim, &flipped);
    rec->anim = anim;
    rec->frame = *args++;
    rec->otherFace = *args++;
    rec->flipped = (*args ^ flipped) & 1;
    rec->upsideDown = 0;

    return 1;
}

/* The keys in args[0] do nothing (0: all work again), for everything (args[1] = 0) or until this thread
 * ends (1). */
s8 cmd_block_keys(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u32 slot = args[1];

    gFieldScript->keys[slot] = args[0];

    if (args[0] != 0)
    {
        room_block_keys(SCRIPT_ROOM(script), args[0]);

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
        room_block_keys(SCRIPT_ROOM(script), gFieldScript->keys[0]);
        gFieldScript->keysSet = -gFieldScript->keys[0] >> 31;
        gFieldScript->keysThread = (u32)-gFieldScript->keys[0] >> 31;
    }

    return 1;
}

/* ==========================================================================
 * Branches, swings and turns
 * ========================================================================== */

enum EntryQuestion
{
    IS_ENTRY_VISIBLE,
    IS_ENTRY_BUSY,      /* it runs a script */
    IS_ENTRY_AT_OBJECT, /* it touches one */
    IS_ENTRY_AT_WALL,
    IS_ENTRY_AT_BRO,
    IS_ENTRY_ACTIVE
};

/* Jumps to args[2] if the answer to question args[1] >> 1 (enum EntryQuestion) about object args[0] is bit 0
 * of it. */
s8 cmd_branch_if_entry(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    struct FieldObj *obj;
    struct ScriptThread *objThread;
    u8 passed;
    u32 index = *args++;

    obj = script_object(script, index);
    objThread = &obj->ai.thread;

    switch ((s32)args[0] >> 1)
    {
    case IS_ENTRY_VISIBLE:
        passed = (args[0] & 1) == obj->visible;
        break;

    case IS_ENTRY_BUSY:
        passed = (objThread->flags & SCRIPT_RUNNING) ? args[0] & 1 : BIT_IS_CLEAR(args[0], 0);
        break;

    case IS_ENTRY_AT_OBJECT:
        passed = (obj->objSides | obj->objContact) ? args[0] & 1 : BIT_IS_CLEAR(args[0], 0);
        break;

    case IS_ENTRY_AT_WALL:
        passed = HIT_TILE(obj) ? args[0] & 1 : BIT_IS_CLEAR(args[0], 0);
        break;

    case IS_ENTRY_AT_BRO:
        passed = (SCRIPT_ROOM(script)->front->u.bro.contactIndex == obj->index ||
                  SCRIPT_ROOM(script)->back->u.bro.contactIndex == obj->index)
                     ? args[0] & 1
                     : BIT_IS_CLEAR(args[0], 0);
        break;

    case IS_ENTRY_ACTIVE:
        passed = (args[0] & 1) == obj->active;
        break;
    }

    if (passed)
        thread->pc = args[1];
    return 1;
}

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
    u32 speed; /* a speed (0: the object's own) or the number of frames */
};

/* SwingToPointCmd.flags bit 1: the point is not relative */
static inline bool swing_is_absolute(u32 flags)
{
    return BIT_IS_CLEAR(flags, 1);
}

enum SwingAxis
{
    SWING_KEEPS_X,
    SWING_KEEPS_Y,
    SWING_KEEPS_Z
};

/* The object moves on a circle to a point and the thread waits for it. One coordinate stays (enum
 * SwingAxis). */
s8 cmd_swing_to_point(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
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
        x = swing_is_absolute(args->flags) ? TO_PIXELS(obj->posX) : 0;
        y = args->first;
        z = args->second;
        keepX = 1;
        keepY = 0;
        keepZ = 0;
        break;

    case SWING_KEEPS_Y:
        x = args->first;
        y = swing_is_absolute(args->flags) ? TO_PIXELS(obj->posY) : 0;
        z = args->second;
        keepX = 0;
        keepY = 1;
        keepZ = 0;
        break;

    case SWING_KEEPS_Z:
        x = args->first;
        y = args->second;
        z = swing_is_absolute(args->flags) ? TO_PIXELS(obj->posZ + obj->zOffset) : 0;
        keepX = 0;
        keepY = 0;
        keepZ = 1;
        break;
    }

    if (((args->flags >> 2) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */
        SPEED_FROM_ARG(args->speed)
        if (args->speed != 0)
            obj_set_move_speed(obj, args->speed);
    }

    started = obj_start_swing_move(obj, ((args->flags >> 2) & 3) + MOTION_BY_SPEED, (args->flags >> 1) & 1, x,
                                   y, z, PIXELS(keepX), PIXELS(keepY), PIXELS(keepZ), FIXED(1), FIXED(1),
                                   FIXED(1), args->angle, args->speed, (args->flags & 1) ? 1 : -1, -1);
    if (started != 0)
    {
        script_wait_for_move(script, obj, thread, 0);
        return 0;
    }

    return 1;
}

struct SwingToEntryCmd
{
    s32 flags; /* bit 0: which way round, 1-2: what `speed` is */
    s32 keptAxis;
    u32 entry;
    u16 angle;
    u16 fillerE;
    u32 speed;
};

/* The object moves on a circle to another object. Its speed is set to the number of that object, not to
 * args->speed. */
s8 cmd_swing_to_entry(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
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

    target = script_object(script, args->entry);

    switch (args->keptAxis)
    {
    case SWING_KEEPS_X:
        x = TO_PIXELS(obj->posX);
        y = TO_PIXELS(target->posY);
        z = TO_PIXELS(target->posZ + target->zOffset);
        keepX = 1;
        keepY = 0;
        keepZ = 0;
        break;

    case SWING_KEEPS_Y:
        x = TO_PIXELS(target->posX);
        y = TO_PIXELS(obj->posY);
        z = TO_PIXELS(target->posZ + target->zOffset);
        keepX = 0;
        keepY = 1;
        keepZ = 0;
        break;

    case SWING_KEEPS_Z:
        x = TO_PIXELS(target->posX);
        y = TO_PIXELS(target->posY);
        z = TO_PIXELS(obj->posZ + obj->zOffset);
        keepX = 0;
        keepY = 0;
        keepZ = 1;
        break;
    }

    if (((args->flags >> 1) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */
        SPEED_FROM_ARG(args->speed)
        if (args->speed != 0)
            obj_set_move_speed(obj, args->entry);
    }

    started = obj_start_swing_move(obj, ((args->flags >> 1) & 3) + MOTION_BY_SPEED, 0, x, y, z, PIXELS(keepX),
                                   PIXELS(keepY), PIXELS(keepZ), FIXED(1), FIXED(1), FIXED(1), args->angle,
                                   args->speed, (args->flags & 1) ? 1 : -1, args->entry);
    if (started != 0)
    {
        script_wait_for_move(script, obj, thread, 0);
        return 0;
    }

    return 1;
}

enum TurnObject
{
    TURN_TO_DIRECTION, /* args[1] */
    TURN_BY,           /* args[1] eighths of a turn */
    TURN_TO_OBJECT,    /* args[1], -1: the leading bro */
    TURN_ANYWHERE
};

/* The object stops and turns (args[0]: enum TurnObject). */
s8 cmd_turn_object(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u8 dir;
    struct FieldObj *target;

    if ((thread->flags & SCRIPT_WAIT_MOVE) != 0)
    {
        obj_end_move(obj);
        thread->flags &= ~SCRIPT_WAIT_MOVE;
    }

    if ((thread->flags & SCRIPT_WAIT_MOTION) != 0)
    {
        obj_end_jump(obj);
        thread->flags &= ~SCRIPT_WAIT_MOTION;
    }

    switch ((s32)*args++)
    {
    case TURN_TO_DIRECTION:
        dir = *args;
        break;

    case TURN_BY:
        dir = (obj->dir + *args) & 7;
        break;

    case TURN_TO_OBJECT:
        if (*args == -1)
            *args = SCRIPT_ROOM(script)->leader;
        target = script_object(script, *args);
        dir = direction_octant(script->ctx, obj->posX, obj->posY, target->posX, target->posY);
        break;

    case TURN_ANYWHERE:
        dir = rand_below(8, mt19937_next());
        break;
    }

    obj_set_dir(obj, dir);
    return 1;
}

/* ==========================================================================
 * Behaviour of enemies
 * ========================================================================== */

#define SET_EDGE(edge, origin, distance)  \
    {                                     \
        s32 distance_ = (distance);       \
        s32 edge_ = (origin) + distance_; \
        edge = edge_;                     \
    }

/* Sets the area the object wanders in: left, top, right and bottom are args[1..4], in cells (bit 0 of
 * args[0]) and from where it is now (bit 1). */
s8 cmd_set_wander_area(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;
    s16 scale;
    s16 centre;
    s16 originY;
    s32 originX;

    scale = (*args & 1) ? 16 : 1;
    centre = (*args & 1) ? 8 : 0;
    originY = ((*args & 2) ? TO_PIXELS(obj->posY) : 0) + centre;
    originX = centre + ((*args++ & 2) ? TO_PIXELS(obj->posX) : 0);
    SET_EDGE(wander->areaLeft, (s16)originX, scale * *args++)
    SET_EDGE(wander->areaTop, originY, scale * *args++)
    SET_EDGE(wander->areaRight, (s16)originX, scale * *args++)
    SET_EDGE(wander->areaBottom, originY, scale * *args)

    return 1;
}

/* Sets a point of the path the object walks. */
s8 cmd_set_path_point(void *unused0, struct FieldObj *obj, void *unused2, struct PathPointCmd *args)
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
            s32 i = (s16)(number - 1);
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

            args->x += TO_PIXELS(obj->posX);
            args->y += TO_PIXELS(obj->posY);
            z = args->z;
            if (z != PATH_KEEP_Z)
                z += TO_PIXELS(obj->posZ + obj->zOffset);
            args->z = z;
        }
    }

    {
        s32 i = (s16)number;

        path->x[i] = args->x;
        path->y[i] = args->y;
        path->z[i] = (args->z != PATH_KEEP_Z) ? args->z : TO_PIXELS(obj->posZ + obj->zOffset);
    }

    return 1;
}

/* How often each eighth of the circle around its goal is picked by the object, or by the body of the enemy
 * (bit 1 of args[0]). */
s8 cmd_set_orbit_sectors(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         u32 *args)
{
    struct FieldObj *target;

    if ((*args++ & 2) != 0)
        target = obj->u.enemy.body;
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

/* Sets one value (args[1]: enum BehaviourValue) of what the object, or the body of the enemy (args[0] != 0),
 * does on its own. */
s8 cmd_set_behaviour_value(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    if (*args++ != 0)
        obj = obj->u.enemy.body;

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

/* The four values of a group are the next four arguments. Speeds are in 1/(16 << shift) of a pixel. */
#define TAKE_SPEED(field, arg, shift)                   \
    if ((arg) & ARG_FRACTION)                           \
        field = ((arg) & ARG_FRACTION_MASK) << (shift); \
    else                                                \
        field = (arg) << ((shift) + 4);

#define TAKE_FOUR(field, arg) \
    (field)[0] = *(arg)++;    \
    (field)[1] = *(arg)++;    \
    (field)[2] = *(arg)++;    \
    (field)[3] = *(arg);

#define TAKE_FOUR_SPEEDS(field, arg, shift)       \
    TAKE_SPEED((field)[0], *(arg), shift)(arg)++; \
    TAKE_SPEED((field)[1], *(arg), shift)(arg)++; \
    TAKE_SPEED((field)[2], *(arg), shift)         \
    TAKE_SPEED((field)[3], (arg)[1], shift)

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

/* Sets four values (args[1]: enum BehaviourValues) the object, or the body of the enemy (args[0] != 0), picks
 * from at random. */
s8 cmd_set_behaviour_values(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    struct FieldObj *target;
    struct FieldObjWander *wander;
    struct FieldObjOrbit *orbit;

    target = *args++ != 0 ? obj->u.enemy.body : obj;
    wander = &target->ai.params.wander;
    orbit = &target->ai.params.orbit;

    switch (*args++)
    {
    case BEHAVIOUR_ANIM_SPEEDS:
        TAKE_FOUR_SPEEDS(wander->animSpeed, args, 0)
        break;

    case BEHAVIOUR_SPEEDS:
        TAKE_FOUR_SPEEDS(wander->speed, args, 4)
        break;

    case BEHAVIOUR_WAITS:
        TAKE_FOUR(wander->wait, args)
        break;

    case BEHAVIOUR_HOPS_IN_CELLS:
        args[0] <<= 4;
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
        /* fall through */

    case BEHAVIOUR_HOP_HEIGHTS:
        TAKE_FOUR(wander->hopHeight, args)
        break;

    case BEHAVIOUR_JUMP_SPEEDS:
        TAKE_FOUR(wander->jumpSpeed, args)
        break;

    case BEHAVIOUR_JUMP_GRAVITIES:
        TAKE_FOUR(wander->jumpGravity, args)
        break;

    case BEHAVIOUR_ORBIT_RADII:
        TAKE_FOUR(orbit->radii, args)
        break;

    case BEHAVIOUR_ORBIT_TIMES:
        TAKE_FOUR(orbit->holdTimes, args)
        break;

    case BEHAVIOUR_RAW_ANIM_SPEEDS:
        TAKE_FOUR(wander->animSpeed, args)
        break;

    case BEHAVIOUR_RAW_SPEEDS:
        TAKE_FOUR(wander->speed, args)
        break;
    }

    return 1;
}

/* What the enemy does from now on: gFieldBehaviours[number], or nothing when there is no such behaviour. The
 * first two also say whether objects stop its moves. */
#define OBJ_SET_BEHAVIOUR(obj, number)            \
    (obj)->moveStopsAtTiles = 1;                  \
                                                  \
    switch (number)                               \
    {                                             \
    case 0:                                       \
        (obj)->moveStopsAtObjs = 1;               \
        break;                                    \
    case 1:                                       \
        (obj)->moveStopsAtObjs = 0;               \
        break;                                    \
    }                                             \
                                                  \
    if ((s32)(number) < FIELD_BEHAVIOUR_COUNT)    \
    {                                             \
        ai->state = gFieldBehaviours[number];     \
        ai->thread.flags |= FIELD_SCRIPT_BEHAVE;  \
        ai->busy = 0;                             \
        ai->ready = 0;                            \
    }                                             \
    else                                          \
    {                                             \
        ai->thread.flags &= ~FIELD_SCRIPT_BEHAVE; \
    }

s8 cmd_set_behaviour(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    struct FieldObjAi *ai = &obj->ai;

    OBJ_SET_BEHAVIOUR(obj, args[0])
    return 1;
}

/* cmd_set_behaviour with its parameters in args[1] and the area the enemy watches in args[2], also for its
 * body. */
s8 cmd_set_behaviour_and_sensor(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    struct FieldObjAi *ai = &obj->ai;
    struct FieldObj *body;

    OBJ_SET_BEHAVIOUR(obj, args[0])
    args++;
    ai->rec = (void *)*args++;
    ai->sensor = (void *)*args;

    body = obj->u.enemy.body;
    if (body != NULL)
    {
        body->ai.rec = ai->rec;
        body->ai.sensor = ai->sensor;
    }

    return 1;
}

/* ==========================================================================
 * Scrolling, motions and shakes
 * ========================================================================== */

/* The camera scrolls to an object and the thread waits for it. */
s8 cmd_scroll_to_entry(struct ScriptTask *script, struct ScriptThread *thread, struct ScrollToEntryCmd *args)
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
            (args->speed & ARG_FRACTION) ? (args->speed & ARG_FRACTION_MASK) << 4 : PIXELS(args->speed);
    }

    room_entry_screen_pos(SCRIPT_ROOM(script), args->entry, &camX, &camY);
    room_start_scroll(SCRIPT_ROOM(script), (args->flags >> 1) & 3, 1, camX + args->x - 120,
                      camY + args->y - 112, (s16)args->speed);
    thread->flags |= SCRIPT_WAIT_SCROLL;

    return 0;
}

/* Background motion args[0] starts by (args[2], args[3]), in cells with bit 0 of args[1]. args[4] is its time
 * in frames, or its speed when the bits above are 1. */
s8 cmd_start_motion(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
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

    if (((s32)args[0] >> 1 & 3) == 1)
    {
        s32 magnitude = SQRT((args[1] * args[1] + args[2] * args[2]) << 4);

        if ((args[3] & ARG_FRACTION) != 0)
            args[3] = (args[3] & ARG_FRACTION_MASK) << 2;
        else
            args[3] = args[3] << 6;

        slot->vx = (s32)((args[3] * args[1]) << 4) / magnitude;
        slot->vy = (s32)((args[3] * args[2]) << 4) / magnitude;
    }
    else
    {
        slot->vx = (s32)(args[1] << 8) / (s32)args[3];
        slot->vy = (s32)(args[2] << 8) / (s32)args[3];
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
s8 cmd_start_shake(void *unused0, void *unused1, s32 *args)
{
    gFieldScript->shakeVertical = *args++;
    gFieldScript->shakeAmp = *args++;
    gFieldScript->shakeStep = *args++;
    gFieldScript->shakeCount = *args;
    gFieldScript->shakeMode = SHAKE_ON;

    return 1;
}
