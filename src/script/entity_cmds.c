/* Commands of the field scripts, first part: threads, flags and values of objects, the camera, moves on a
 * circle and what the enemies do on their own. Those without "entry" in their name work on the object whose
 * script runs, the others on the one they name. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/party.h"
#include "struct/script.h"
#include "field/obj_state.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "effect/effect_state.h"
#include "field/obj_entry_update.h"
#include "gfx/sprite_parts.h"
#include "field/obj_move.h"
#include "scene/scene_modes.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "field/obj_flags.h"
#include "struct/area_entry.h"
#include "script/field_commands.h"
#include "scene/object_defs.h"
#include "script/entity_cmds.h"
#include "script/var_cmds.h"
#include "struct/room.h"
#include "struct/field_obj.h"

/* The collision flags of an object as its record in the room's object list has them, or all off. For the bros a script's
 * choice stays (brosMarked). */
#define OBJ_RESET_COLLISION(obj, def, on)                                    \
    if ((obj)->index <= 1)                                                   \
    {                                                                        \
        gFieldScript->brosMarked |= 1 << (obj)->index;                       \
        (obj)->solidToBros = 0;                                              \
        (obj)->stoppedByBros = 0;                                            \
        (obj)->touchable = 0;                                                \
    }                                                                        \
    else                                                                     \
    {                                                                        \
        FIELD_OBJ_SET(obj, solidToBros, (on) ? ((def)[0x10] >> 5) & 1 : 0)   \
        FIELD_OBJ_SET(obj, stoppedByBros, (on) ? ((def)[0x10] >> 6) & 1 : 0) \
        FIELD_OBJ_SET(obj, touchable, (on) ? ((def)[0x10] >> 7) & 1 : 0)     \
    }                                                                        \
    FIELD_OBJ_SET(obj, stoppedByObjs, (on) ? (def)[0x11] & 1 : 0)            \
    FIELD_OBJ_SET(obj, solidToObjs, (on) ? ((def)[0x11] >> 1) & 1 : 0)

/* Whether jumping on the enemy hurts */
#define OBJ_SET_SPIKED(obj, on)     \
    if (on)                         \
        (obj)->u.enemy.spiked |= 1; \
    else                            \
        FIELD_OBJ_SET(obj, u.enemy.spiked, (obj)->u.enemy.spiked & ~1)

#define SPRITE_SET_OBJ_MODE(sprite, mode)      \
    {                                          \
        struct Sprite *sprite_ = (sprite);     \
        s32 mode_ = (mode);                    \
        sprite_->oam.bits.objMode = mode_ & 3; \
    }

#define ARG_BIT(arg, bit) (((s32)(arg) >> (bit)) & 1)

/* A speed argument becomes 8.8 fixed point */
#define SPEED_FROM_ARG(speed)                         \
    if ((speed) & ARG_FRACTION)                       \
        (speed) = ((speed) & ARG_FRACTION_MASK) << 4; \
    else                                              \
        (speed) = (speed) << 8;

/* Starts script args[1] in the room's thread (args[0] = 0), the side thread (1) or the first event thread
 * (2). If that is busy or with 3 it is the second event thread, if scripts may overlap. */
s8 cmd_start_thread(struct ScriptTask *script, struct ScriptThread *unused, u32 *args)
{
    s32 kind = *args++;
    struct ScriptThread *thread;
    struct ScriptThread *event2;

    switch (kind)
    {
    case 0:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        thread_start_script(script->ctx, thread, *args, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 1:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        thread_start_script(script->ctx, thread, *args, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 2:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        if (SCRIPT_THREAD_IDLE(thread))
        {
            struct Room *room;

            thread_start_script(script->ctx, thread, *args, 0, SCRIPT_RUNNING, 0xFF);
            FIELD_EVENT_STARTED(script, room)
            break;
        }
        /* fall through */
    case 3:
        event2 = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        if (SCRIPT_THREAD_IDLE(event2) && gFieldScript->eventsOverlap)
        {
            thread_start_script(script->ctx, event2, *args, 0, SCRIPT_RUNNING, 0xFF);
        }
        break;
    }
    return 1;
}

/* Ends the script of thread args[0] (as in cmd_start_thread) and those it has started. Objects it has started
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
    case 0:
        id = FIELD_THREAD_ROOM;
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        break;
    case 1:
        id = FIELD_THREAD_SIDE;
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        break;
    case 2:
        id = FIELD_THREAD_EVENT_1;
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        break;
    case 3:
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
        u32 mask = 0xFFFF ^ SCRIPT_RESUME_CALLER;
        struct FieldObj *entry = *entries;

        if (entry->ai.thread.caller == id)
        {
            entry->ai.thread.caller = 0xFF;
            entry->ai.thread.flags &= mask;
        }
    }
    return 1;
}

/* Sets flag args[0] of the object to args[1]. 3 is its depth layer (0: the usual, 1, 2: below or above that
 * of the leading bro), 12 the mode of its sprite. */
s8 cmd_set_object_flag(struct ScriptTask *script, struct FieldObj *obj, void *unused, s32 *args)
{
    switch (*args++)
    {
    case 1: /* active and visible */
        obj_set_active(obj, *args);
    case 0:
        obj_set_visible(obj, *args);
        break;
    case 2:
        FIELD_OBJ_SET(obj, stoppedByTiles, *args)
        break;
    case 3:
        switch (*args)
        {
        case 0:
            obj->depthLayer = 0xE;
            break;
        case 1:
            obj_set_depth_layer(obj, NULL, 0);
            break;
        case 2:
            obj_set_depth_layer(obj, NULL, 1);
            break;
        }
        break;
    case 4: /* the collision flags of its record, or none */
    {
        u8 *table = *(gRoomObjLists + SCRIPT_ROOM(script)->objList);
        u8 *def = ROOM_OBJS_DEFS(table) + obj->index * 0x14;

        OBJ_RESET_COLLISION(obj, def, *args)
        break;
    }
    case 5: /* all of them */
        if (obj->index <= 1)
        {
            gFieldScript->brosMarked |= 1 << obj->index;
        }
        obj->stoppedByBros = *args;
        obj->touchable = *args;
        obj->stoppedByObjs = *args;
        obj->solidToObjs = *args;
        break;
    case 6:
        FIELD_OBJ_SET(obj, interacts, *args)
        break;
    case 7:
        FIELD_OBJ_SET(obj, followsFloor, *args)
        break;
    case 8:
        FIELD_OBJ_SET(obj, airborne, *args)
        break;
    case 9:
        FIELD_OBJ_SET(obj, hasShadow, *args)
        break;
    case 10:
        FIELD_OBJ_SET(obj, activeOffscreen, *args)
        break;
    case 11:
        obj_set_active(obj, *args);
        break;
    case 12:
        SPRITE_SET_OBJ_MODE(obj->sprite, *args)
        break;
    case 13:
        FIELD_OBJ_SET(obj, climbsInAir, *args)
        break;
    case 14:
        FIELD_OBJ_SET(obj, savedSolidToBros, *args)
        break;
    case 15:
        FIELD_OBJ_SET(obj, unk20C_4, *args)
        break;
    case 16:
        FIELD_OBJ_SET(obj, blockedByOpenTop, *args)
        break;
    case 17:
        FIELD_OBJ_SET(obj, alwaysOnScreen, *args)
        break;
    case 18:
        OBJ_SET_SPIKED(obj, *args)
        break;
    }
    return 1;
}

/* args[0]: 0: the depth layer below or above (args[1]) that of object args[2], 1: its walking speed (args[1]
 * = 0) or that of its animation (1), 2: the collision flags with a bit in args[2] become args[1], 3: its
 * trigger, 4: how far its box is moved along y. */
s8 cmd_set_object_value(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args)
{
    s32 operand = args[2];

    switch (*args++)
    {
    case 0:
        obj_set_depth_layer(obj, script_object(script, operand), args[0]);
        break;
    case 1:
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
                obj_set_move_speed(obj, args[0] << 8);
        }
        break;
    case 2:
        if (obj->index <= 1)
        {
            gFieldScript->brosMarked |= 1 << obj->index;
        }
        if (ARG_BIT(operand, 4))
        {
            FIELD_OBJ_SET(obj, solidToBros, args[0])
        }
        if (ARG_BIT(operand, 3))
        {
            FIELD_OBJ_SET(obj, stoppedByBros, args[0])
        }
        if (ARG_BIT(operand, 2))
        {
            obj->touchable = args[0];
        }
        if (ARG_BIT(operand, 1))
        {
            FIELD_OBJ_SET(obj, stoppedByObjs, args[0])
        }
        if (operand & 1)
        {
            FIELD_OBJ_SET(obj, solidToObjs, args[0])
        }
        break;
    case 3:
        obj->trigger = operand;
        break;
    case 4:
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
    s32 flags; /* bit 0: x, y and z are in cells; above it 1: they are relative to the point before, or to the object */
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

/* args[1]: 0 is object args[0] visible, 1 active off the screen, 3 does it have the collision flags of its
 * record, 4 does jumping on it hurt. */
s8 cmd_entry_set_flag(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, *args++);

    switch (*args++)
    {
    case 0:
        obj_set_visible(obj, *args);
        break;
    case 1:
        FIELD_OBJ_SET(obj, activeOffscreen, *args)
        break;
    case 2:
        FIELD_OBJ_SET(obj, unk20C_4, *args)
        break;
    case 3:
    {
        u8 *table = *(gRoomObjLists + SCRIPT_ROOM(script)->objList);
        u8 *def = ROOM_OBJS_DEFS(table) + obj->index * 0x14;

        OBJ_RESET_COLLISION(obj, def, *args)
        break;
    }
    case 4:
        OBJ_SET_SPIKED(obj, *args)
        break;
    }
    return 1;
}

/* args[0]: 0: walking speed of object args[1] (ENTRY_LEADER: the leading bro), 1: mode of its sprite, 2: its
 * trigger, 3: how far its box is moved along y, 4: the collision flags with a bit in args[2] become bit 15. */
s8 cmd_entry_set_value(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj;
    u32 on;

    switch (*args++)
    {
    case 0:
        if (args[0] & ENTRY_LEADER)
            obj = script_object(script, SCRIPT_ROOM(script)->leader);
        else
            obj = *(SCRIPT_ROOM(script)->entries + args[0]);
        if (args[1] & ARG_FRACTION)
            obj_set_move_speed(obj, (args[1] & ARG_FRACTION_MASK) << 4);
        else
            obj_set_move_speed(obj, args[1] << 8);
        break;
    case 1:
        obj = script_object(script, *args++);
        SPRITE_SET_OBJ_MODE(obj->sprite, args[0])
        break;
    case 2:
        obj = script_object(script, *args++);
        FIELD_OBJ_SET(obj, trigger, args[0])
        break;
    case 3:
        obj = script_object(script, *args++);
        obj->boxOfsY = args[0];
        break;
    case 4:
        obj = script_object(script, *args++);
        on = ARG_BIT(args[0], 15);
        if (obj->index <= 1)
        {
            gFieldScript->brosMarked |= 1 << obj->index;
        }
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
    struct Room *room;
    u32 follow;
    if (args[0] != CAMERA_TARGET_LEAD)
    {
        SCRIPT_ROOM(script)->cameraTarget = args[0];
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

    obj_set_state(obj, 0);
    sprite_set_anim(obj->sprite, obj->sprite->anim, args[1], NULL, 0);
    obj->idOverridden = 0;
    obj->hasAnim0 = 0;
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    obj->sprite->oam.flip.x ^= args[2];
    return 1;
}

/* The object plays an animation of another sprite of its table and then stands again. */
u32 cmd_play_sprite_anim_then_idle(struct ScriptTask *script, struct FieldObj *obj,
                                   struct ScriptThread *thread, struct ObjPlaySpriteCmd *args)
{
    obj_set_state(obj, 1);
    obj_save_anim(obj, args->times);
    if (args->times != 0)
    {
        obj->prevSpriteKind = obj->spriteKind;
        obj->prevIdOverridden = 1;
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
    obj_set_state(obj, 1);
    obj_save_anim(obj, 0);
    if (args->times != 0)
    {
        obj->prevSpriteKind = obj->spriteKind;
        obj->prevIdOverridden = 1;
    }
    OBJ_CALL(obj, overrideTableSprite, args->sprite);
    obj_set_dir_anim(obj, args->anim, 0);
    obj->ai.thread.flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(script->ctx, &obj->ai.thread, obj->sprite, args->times, args->flip);
}

/* Sets which sprite, animation and frame stand for party member args[0]: sprite args[1] of the room's list,
 * args[2..5] are the animation, frame, whether it is on the HUD, and mirrored. */
s8 cmd_set_party_sprite(struct ScriptTask *script, void *unused, u32 *args)
{
    u8 record;
    u8 flipped;
    struct PartySpriteRec **recordsPtr = &gPartySpriteRecs;
    u32 slot = *args++;
    struct PartySpriteRec *rec = &(*recordsPtr)[slot];
    u16 recordSet = SCRIPT_ROOM(script)->objList;
    u8 *block = (u8 *)*(u32 *)((u8 *)gRoomObjLists + (recordSet << 2));
    /* the block's bytes 2-3 hold how far back its sprite id table starts */
    u8 *spriteIds = block - ((block[3] << 8) | block[2]);
    u32 entry = *args++;
    rec->spriteId = ((u16 *)spriteIds)[entry];
    record = *args++;
    sprite_dir_anim((rec->spriteId >> 12) - 1, rec->spriteId & 0xFFF, record, &record, &flipped);
    rec->record = record;
    rec->frame = *args++;
    rec->hud = *args++;
    rec->flipped = (*args ^ flipped) & 1;
    rec->bit1 = 0;
    return 1;
}

/* Only the keys in args[0] work (0: all again), for everything (args[1] = 0) or until this thread ends
 * (1). */
s8 cmd_allow_keys(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u32 slot = args[1];

    gFieldScript->keys[slot] = args[0];
    if (args[0] != 0)
    {
        room_block_keys(SCRIPT_ROOM(script), args[0]);
        if (slot == 1)
        {
            if (obj != NULL)
            {
                gFieldScript->keysThread = obj->index + FIELD_THREAD_OBJECT;
            }
            else
            {
                gFieldScript->keysThread = gFieldScript->curThread;
            }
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

/* Jumps to args[2] if the answer to question args[1] >> 1 about object args[0] is bit 0 of it. 0: is it
 * visible, 1: does it run a script, 2: does it touch an object, 3: a wall, 4: a bro, 5: is it active. */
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
    case 0:
        passed = (args[0] & 1) == obj->visible;
        break;
    case 1:
        passed = (objThread->flags & SCRIPT_RUNNING) ? args[0] & 1 : (args[0] ^ 1) & 1;
        break;
    case 2:
        passed = (obj->objSides | obj->objContact) ? args[0] & 1 : (args[0] ^ 1) & 1;
        break;
    case 3:
        passed = HIT_TILE(obj) ? args[0] & 1 : (args[0] ^ 1) & 1;
        break;
    case 4:
        passed = (SCRIPT_ROOM(script)->front->u.bro.contactIndex == obj->index ||
                  SCRIPT_ROOM(script)->back->u.bro.contactIndex == obj->index)
                     ? args[0] & 1
                     : (args[0] ^ 1) & 1;
        break;
    case 5:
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
    s32 flags; /* bit 0: which way round, 1: the point is relative, 2-3: what `speed` is, 4: the point is in cells */
    s32 keptAxis; /* 0 x, 1 y, 2 z */
    s32 first; /* the point on the first other axis */
    s32 second; /* and on the second */
    u16 angle;
    u16 filler12;
    u32 speed; /* a speed (0: the object's own) or the number of frames */
};

/* Script command: start moving the entity to a point, keeping its position on args->keptAxis
   (or not moving on it, when the targets are relative). Speed mode sets the entity's speed first.
   Returns 0 (and marks the record's move as running) when a move started, 1 when it is already there. */
static inline u8 swing_is_absolute(u32 flags)
{
    return ((u8)(flags >> 1) ^ 1) & 1;
}

/* The object moves on a circle to a point and the thread waits for it. */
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
    case 0:
        x = swing_is_absolute(args->flags) ? obj->posX / 0x100 : 0;
        y = args->first;
        z = args->second;
        keepX = 1;
        keepY = 0;
        keepZ = 0;
        break;
    case 1:
        x = args->first;
        y = swing_is_absolute(args->flags) ? obj->posY / 0x100 : 0;
        z = args->second;
        keepX = 0;
        keepY = 1;
        keepZ = 0;
        break;
    case 2:
        x = args->first;
        y = args->second;
        z = swing_is_absolute(args->flags) ? (obj->posZ + obj->zOffset) / 0x100 : 0;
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
                                   y, z, keepX << 8, keepY << 8, keepZ << 8, 0x100, 0x100, 0x100, args->angle,
                                   args->speed, (args->flags & 1) ? 1 : -1, -1);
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
    case 0:
        x = obj->posX / 0x100;
        y = target->posY / 0x100;
        z = (target->posZ + target->zOffset) / 0x100;
        keepX = 1;
        keepY = 0;
        keepZ = 0;
        break;
    case 1:
        x = target->posX / 0x100;
        y = obj->posY / 0x100;
        z = (target->posZ + target->zOffset) / 0x100;
        keepX = 0;
        keepY = 1;
        keepZ = 0;
        break;
    case 2:
        x = target->posX / 0x100;
        y = target->posY / 0x100;
        z = (obj->posZ + obj->zOffset) / 0x100;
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
    started = obj_start_swing_move(obj, ((args->flags >> 1) & 3) + MOTION_BY_SPEED, 0, x, y, z, keepX << 8,
                                   keepY << 8, keepZ << 8, 0x100, 0x100, 0x100, args->angle, args->speed,
                                   (args->flags & 1) ? 1 : -1, args->entry);
    if (started != 0)
    {
        script_wait_for_move(script, obj, thread, 0);
        return 0;
    }
    return 1;
}

/* The object stops and turns to direction args[1] (args[0] = 0), by args[1] (1), to object args[1] or the
 * leading bro (-1) (2), or anywhere (3). */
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
    case 0:
        dir = *args;
        break;
    case 1:
        dir = (obj->dir + *args) & 7;
        break;
    case 2:
        if (*args == -1)
            *args = SCRIPT_ROOM(script)->leader;
        target = script_object(script, *args);
        dir = direction_octant(script->ctx, obj->posX, obj->posY, target->posX, target->posY);
        break;
    case 3:
        dir = rand_below(8, mt19937_next());
        break;
    }
    obj_set_dir(obj, dir);
    return 1;
}

/* Script command: sets the box the entity wanders in.
 * cmds[0] bit 0: cmds[1..4] (left, top, right, bottom) are 16-px tiles, measured to the tile's
 * centre; bit 1: they are relative to the entity's position (24.8 fixed point, rounded toward 0).
 * Returns 1. */
#define SET_EDGE(edge, origin, distance)  \
    {                                     \
        s32 distance_ = (distance);       \
        s32 edge_ = (origin) + distance_; \
        edge = edge_;                     \
    }

/* Sets the area the object wanders in: left, top, right and bottom are cmds[1..4], in cells (bit 0 of
 * cmds[0]) and from where it is now (bit 1). */
s8 cmd_set_wander_area(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmds)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;
    s16 scale;
    s16 centre;
    s16 originY;
    s32 originX;

    scale = (*cmds & 1) ? 16 : 1;
    centre = (*cmds & 1) ? 8 : 0;
    originY = ((*cmds & 2) ? obj->posY / 0x100 : 0) + centre;
    originX = centre + ((*cmds++ & 2) ? obj->posX / 0x100 : 0);
    SET_EDGE(wander->areaLeft, (s16)originX, scale * *cmds++)
    SET_EDGE(wander->areaTop, originY, scale * *cmds++)
    SET_EDGE(wander->areaRight, (s16)originX, scale * *cmds++)
    SET_EDGE(wander->areaBottom, originY, scale * *cmds)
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

            args->x += obj->posX / 0x100;
            args->y += obj->posY / 0x100;
            z = args->z;
            if (z != PATH_KEEP_Z)
                z += (obj->posZ + obj->zOffset) / 0x100;
            args->z = z;
        }
    }
    {
        s32 i = (s16)number;

        path->x[i] = args->x;
        path->y[i] = args->y;
        path->z[i] = (args->z != PATH_KEEP_Z) ? args->z : (obj->posZ + obj->zOffset) / 0x100;
    }
    return 1;
}

/* How often each eighth of the circle around its goal is picked by the object, or by the body of the enemy
 * (bit 1 of cmds[0]). */
s8 cmd_set_orbit_sectors(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         u32 *cmds)
{
    struct FieldObj *target;
    if ((*cmds++ & 2) != 0)
        target = obj->u.enemy.body;
    else
        target = obj;
    target->ai.params.orbit.sectorWeights[0] = *cmds++;
    target->ai.params.orbit.sectorWeights[1] = *cmds++;
    target->ai.params.orbit.sectorWeights[2] = *cmds++;
    target->ai.params.orbit.sectorWeights[3] = *cmds++;
    target->ai.params.orbit.sectorWeights[4] = *cmds++;
    target->ai.params.orbit.sectorWeights[5] = *cmds++;
    target->ai.params.orbit.sectorWeights[6] = *cmds++;
    target->ai.params.orbit.sectorWeights[7] = *cmds;
    return 1;
}

/* Sets one value of what the object, or the body of the enemy (cmds[0] != 0), does on its own. */
s8 cmd_set_behaviour_value(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmds)
{
    if (*cmds++ != 0)
        obj = obj->u.enemy.body;
    switch (*cmds++)
    {
    case 0:
        obj->ai.params.path.count = *cmds;
        break;
    case 1:
        obj->arcPos = *cmds;
        break;
    case 2:
        obj->arcStep = *cmds;
        break;
    case 3:
        obj->ai.params.wander.edgeMargin = *cmds;
        break;
    case 4:
        obj->ai.params.wander.waitState = *cmds;
        break;
    case 5:
        obj->ai.params.path.mode = *cmds;
        break;
    case 6:
        obj->ai.params.path.random = *cmds;
        break;
    case 7:
        obj->ai.params.wander.linkIndex = *cmds;
        break;
    }
    return 1;
}

/* The four values of a group are the next four arguments. Speeds are in 1/(16 << shift) of a pixel. */
#define TAKE_SPEED(field, arg, shift)               \
    if ((v = (arg)) & ARG_FRACTION)                 \
        field = (v & ARG_FRACTION_MASK) << (shift); \
    else                                            \
        field = v << ((shift) + 4);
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

/* Sets a group of four values it picks from at random, see cmd_set_behaviour_value. */
s8 cmd_set_behaviour_values(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmds)
{
    struct FieldObj *target;
    struct FieldObjWander *params;
    struct FieldObjOrbit *paramsAlt;
    u32 *arg = cmds;
    u32 v;
    u32 w;

    if (*arg++ != 0)
        target = obj->u.enemy.body;
    else
        target = obj;
    params = &target->ai.params.wander;
    paramsAlt = &target->ai.params.orbit;
    switch (*arg++)
    {
    case 0:
        TAKE_FOUR_SPEEDS(params->animSpeed, arg, 0)
        break;
    case 1:
        TAKE_FOUR_SPEEDS(params->speed, arg, 4)
        break;
    case 2:
        TAKE_FOUR(params->wait, arg)
        break;
    case 3:
        arg[0] <<= 4;
        arg[1] <<= 4;
        arg[2] <<= 4;
        arg[3] <<= 4;
        /* fall through */
    case 4:
        TAKE_FOUR(params->hopHeight, arg)
        break;
    case 5:
        TAKE_FOUR(params->jumpSpeed, arg)
        break;
    case 6:
        TAKE_FOUR(params->jumpGravity, arg)
        break;
    case 7:
        TAKE_FOUR(paramsAlt->radii, arg)
        break;
    case 8:
        TAKE_FOUR(paramsAlt->holdTimes, arg)
        break;
    case 9:
        TAKE_FOUR(params->animSpeed, arg)
        break;
    case 10:
        TAKE_FOUR(params->speed, arg)
        break;
    }
    return 1;
}

/* What the enemy does from now on: gFieldBehaviours[number], or nothing when there is no such behaviour. The first two also
 * say whether objects stop its moves. */
#define OBJ_SET_BEHAVIOUR(obj, number)            \
    (obj)->moveStopsAtTiles = 1;                  \
    switch (number)                               \
    {                                             \
    case 0:                                       \
        (obj)->moveStopsAtObjs = 1;               \
        break;                                    \
    case 1:                                       \
        (obj)->moveStopsAtObjs = 0;               \
        break;                                    \
    }                                             \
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
            (args->speed & ARG_FRACTION) ? (args->speed & ARG_FRACTION_MASK) << 4 : args->speed << 8;
    }
    room_entry_screen_pos(SCRIPT_ROOM(script), args->entry, &camX, &camY);
    room_start_scroll(SCRIPT_ROOM(script), (args->flags >> 1) & 3, 1, camX + args->x - 0x78,
                      camY + args->y - 0x70, (s16)args->speed);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

/* Background motion cmd[0] starts by (cmd[2], cmd[3]), in cells with bit 0 of cmd[1]. cmd[4] is its time in
 * frames, or its speed when the bits above are 1. */
s8 cmd_start_motion(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmd)
{
    u32 *p = cmd;
    struct MotionSlot *slot = &gFieldScript->motions[*p];
    u32 k = *p++;

    gFieldScript->motionMask |= 1 << k;

    p[1] = -p[1];
    p[2] = -p[2];
    if ((p[0] & 1) != 0)
    {
        p[1] = p[1] << 4;
        p[2] = p[2] << 4;
    }
    if (((s32)p[0] >> 1 & 3) == 1)
    {
        s32 magnitude = SQRT((p[1] * p[1] + p[2] * p[2]) << 4);
        if ((p[3] & ARG_FRACTION) != 0)
            p[3] = (p[3] & ARG_FRACTION_MASK) << 2;
        else
            p[3] = p[3] << 6;
        slot->vx = (s32)((p[3] * p[1]) << 4) / magnitude;
        slot->vy = (s32)((p[3] * p[2]) << 4) / magnitude;
    }
    else
    {
        slot->vx = (s32)(p[1] << 8) / (s32)p[3];
        slot->vy = (s32)(p[2] << 8) / (s32)p[3];
    }
    slot->yBase = 0;
    slot->xBase = 0;
    slot->y = 0;
    slot->x = 0;
    if (obj != NULL)
        slot->owner = obj->index + FIELD_THREAD_OBJECT;
    else
        slot->owner = gFieldScript->curThread;
    slot->xLim = p[1];
    slot->yLim = p[2];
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
