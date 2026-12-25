/* Battle commands: scripts, flags, values, places, animations and stats of the actors. */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "gfx/archive.h"
#include "math/motion.h"
#include "script/battle_actor_cmds.h"
#include "script/battle_event_cmds.h"
#include "script/battle_script.h"
#include "script/battle_slots.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"

/* Arguments of the commands that give a sprite an animation. "Play" commands play it `times` times while the
 * script waits (0: it goes on at once and the animation repeats), "show" commands hold it at a frame. */
struct OwnPlayCmd
{
    u32 action;
    s8 flip;
    u8 filler5[3];
    u8 times;
};

struct OwnShowCmd
{
    u32 action; /* ACTION_KEEP: the one it has */
    s16 frame;
    u8 filler6[2];
    s8 flip;
};

#define ACTION_KEEP 0xFF

struct OwnPlaySpriteCmd
{
    u32 sprite;
    s32 action;
    s8 flip;
    u8 filler9[3];
    s32 times;
};

struct OwnShowSpriteCmd
{
    u32 sprite;
    s32 action;
    s16 frame;
    u8 fillerA[2];
    s8 flip;
};

struct SlotPlayCmd
{
    u32 slot;
    s32 action;
    s8 flip;
    u8 filler9[3];
    s32 times;
};

struct SlotShowCmd
{
    u32 slot;
    s32 action;
    s16 frame;
    u8 fillerA[2];
    s8 flip;
};

struct SlotPlaySpriteCmd
{
    u32 slot;
    s32 sprite;
    s32 action;
    s32 flip;
    s32 times;
};

struct SlotShowSpriteCmd
{
    s32 slot;
    s32 sprite;
    s32 action;
    s16 frame;
    u8 fillerE[2];
    s8 flip;
};

/* Arguments of cmd_own_move. */
struct SlotMoveCmd
{
    u32 wholePixels; /* the position is in pixels, else in 1/16 pixels */
    s32 flags; /* bit 0: relative to the slot's position, bits 1-2 == 1: speed is a speed, else frames */
    s32 x;
    s32 y;
    s32 z;
    s32 speed;
};

/* Arguments of cmd_own_set_position. */
struct SlotPosCmd
{
    u32 flags; /* SLOT_POS_* */
    s32 x;
    s32 y;
    s32 z;
};

#define SLOT_POS_RELATIVE 1
#define SLOT_POS_WHOLE    2 /* in pixels, else in 1/16 pixels */

/* Arguments of cmd_set_var_distance. */
struct DistanceVarCmd
{
    s16 var;
    u8 filler02[0x04 - 0x02];
    s32 mode;
    s32 slotA;
    s32 slotB;
};

/* What cmd_set_var_battle_value reads */
enum BattleSource
{
    SOURCE_ROUND,
    SOURCE_ACTIVE_ID,     /* an enemy's id, or a bro's index + 6 */
    SOURCE_ACTIVE_ATTACK, /* of a bro, -1 for an enemy */
    SOURCE_TARGET_SLOT,   /* of the active actor's script, or -1 */
    SOURCE_ACTIVE_SLOT,

    SOURCE_BATTLE,
    SOURCE_CHOSEN_ENTRY, /* battle_chosen_entry */
    SOURCE_CHOSEN_LEVEL, /* battle_chosen_bros_level */

    SOURCE_ENEMY_STATE,
    SOURCE_LANDED_ON
};

/* Arguments of cmd_set_var_battle_value. */
struct SourceVarCmd
{
    s16 var;
    u8 filler02[0x04 - 0x02];
    s32 source; /* enum BattleSource */
};

/* ==========================================================================
 * Scripts, flags and values
 * ========================================================================== */

/* Starts a script in the thread of a slot (cmd->mode: enum ScriptStart). */
u32 cmd_start_slot_script(struct BattleScript *script, struct ScriptThread *thread, struct SlotStartCmd *cmd,
                          u8 caller)
{
    u16 flags;
    struct BattleThread *slot;

    slot = &script->state->main + cmd->slot + BATTLE_THREAD_SLOTS;
    flags = SCRIPT_RUNNING;
    script->state->slots[cmd->slot].slot = cmd->slot;

    if ((cmd->mode & START_AND_WAIT) != 0)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }

    switch (cmd->mode)
    {
    case START_HERE:
    case START_HERE | START_AND_WAIT:
        thread_start_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        thread->pc = cmd->pc;
        break;

    case START_AT_ADDRESS:
    case START_AT_ADDRESS | START_AND_WAIT:
        thread_start_script(script->ctx, &slot->thread, cmd->pc, 0, flags, caller);
        break;

    case START_QUEUED:
    case START_QUEUED | START_AND_WAIT:
        if (SCRIPT_THREAD_IDLE(&slot->thread))
            thread_start_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        else
            thread_queue_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);

        thread->pc = cmd->pc;
        break;

    case START_QUEUED | START_AT_ADDRESS:
    case START_QUEUED | START_AT_ADDRESS | START_AND_WAIT:
        if (SCRIPT_THREAD_IDLE(&slot->thread))
            thread_start_script(script->ctx, &slot->thread, cmd->pc, 0, flags, caller);
        else
            thread_queue_script(script->ctx, &slot->thread, cmd->pc, 0, flags, caller);
        break;
    }

    return !(thread->flags & SCRIPT_PAUSED);
}

/* args[0] = 0: jumps to args[2] if whether the own actor was just hit is args[1]. */
u32 cmd_branch_if_hit(struct BattleScript *script, struct ScriptThread *thread, u32 *args)
{
    u8 slot = OWN_SLOT(script);
    u32 hit;

    if (*args++ == 0)
    {
        struct ActorPart *part = gWorld->slots[slot];
        struct Actor *actor = &part->body;
        u32 isHit = 0;

        if ((part->body.popupY.start != 0 ||
             (part->body.touchFlags.noDamage & part->body.showFlags.noPopup)) &&
            actor->sprite->anim != 0)
        {
            isHit = 1;
        }

        hit = isHit;
    }

    if (hit == *args)
        thread->pc = args[1];
    return 1;
}

enum SlotFlag
{
    SLOT_SHOWN,
    SLOT_HAS_SHADOW,
    SLOT_HAD_TURN
};

/* args[0] >> 1 picks a flag of the own slot (enum SlotFlag) and bit 0 is its value. */
u32 cmd_own_set_flag(struct BattleScript *script, void *unused, s32 *args)
{
    u8 slot = OWN_SLOT(script);

    switch (args[0] >> 1)
    {
    case SLOT_SHOWN:
        if (args[0] & 1)
        {
            struct Actor *actor = own_slot_actor(slot);
            u32 hold = actor->sprite->flags.hold;

            PLAY(actor, actor->sprite->anim);
            actor->sprite->flags.hold = hold;
        }
        else
        {
            sprite_hide(own_slot_actor(slot)->sprite);
        }
        break;

    case SLOT_HAS_SHADOW:
        own_slot_actor(slot)->flags.noShadow = (args[0] & 1) ^ 1;
        break;

    case SLOT_HAD_TURN:
        gWorld->slots[slot]->attackFlags.hadTurn = args[0] & 1;
        break;
    }

    return 1;
}

enum SlotValue
{
    SLOT_WALK_SPEED,
    SLOT_ANIM_SPEED,
    SLOT_PRIORITY,  /* of its sprite */
    SLOT_HEIGHT,    /* at which its emotes and texts are shown */
    SLOT_DRAW_GROUP /* whether it is drawn before or behind the others */
};

/* Sets a value (args[0]: enum SlotValue) of the own slot to args[1]. */
u32 cmd_own_set_value(struct BattleScript *script, void *unused, u32 *args)
{
    u8 slot = OWN_SLOT(script);
    s32 what = *args++;
    struct Actor *actor;
    struct Sprite *sprite;

    switch (what)
    {
    case SLOT_ANIM_SPEED:
        actor = own_slot_actor(slot);
        if (actor->sprite != NULL)
        {
            u32 speed = *args;

            if (speed & ARG_FRACTION)
                speed &= ARG_FRACTION_MASK;
            else
                speed <<= 4;

            actor->sprite->animSpeed = speed;
        }
        break;

    case SLOT_WALK_SPEED:
        if (*args & ARG_FRACTION)
            own_slot_actor(slot)->baseSpeed = (*args & ARG_FRACTION_MASK) << 4;
        else
            own_slot_actor(slot)->baseSpeed = PIXELS(*args);
        break;

    case SLOT_PRIORITY:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
        {
            u32 priority = *args & 3;

            sprite->priority.prio2 = priority;
            sprite->priority.prio1 = priority;
            sprite->priority.prio0 = priority;
        }
        break;

    case SLOT_HEIGHT:
        slot_set_ofs_z(script, slot, *args);
        break;

    case SLOT_DRAW_GROUP:
        own_slot_actor(slot)->drawGroup = (s32)*args > 1 ? 1 : (*args == 1 ? 0 : -1);
        break;
    }

    return 1;
}

/* cmd_own_set_flag for slot args[1]. */
u32 cmd_slot_set_flag(void *unused0, void *unused1, s32 *args)
{
    switch (args[0] >> 1)
    {
    case SLOT_SHOWN:
        if (args[0] & 1)
        {
            struct Actor *actor = slot_actor(args[1]);
            u32 hold = actor->sprite->flags.hold;

            PLAY(actor, actor->sprite->anim);
            actor->sprite->flags.hold = hold;
        }
        else
        {
            sprite_hide(slot_actor(args[1])->sprite);
        }
        break;

    case SLOT_HAS_SHADOW:
        slot_actor(args[1])->flags.noShadow = (args[0] & 1) ^ 1;
        break;

    case SLOT_HAD_TURN:
        gWorld->slots[args[1]]->attackFlags.hadTurn = args[0] & 1;
        break;
    }

    return 1;
}

/* args[0] is the slot, args[1] what to set to args[2] (enum SlotValue but SLOT_DRAW_GROUP). */
u32 cmd_slot_set_value(struct BattleScript *script, void *unused, u32 *args)
{
    u8 slot = *args++;
    s32 what = *args++;
    struct Actor *actor;
    struct Sprite *sprite;

    switch (what)
    {
    case SLOT_ANIM_SPEED:
        actor = own_slot_actor(slot);
        if (actor->sprite != NULL)
        {
            u32 speed = *args;

            if (speed & ARG_FRACTION)
                speed &= ARG_FRACTION_MASK;
            else
                speed <<= 4;

            actor->sprite->animSpeed = speed;
        }
        break;

    case SLOT_WALK_SPEED:
        if (*args & ARG_FRACTION)
            own_slot_actor(slot)->baseSpeed = (*args & ARG_FRACTION_MASK) << 4;
        else
            own_slot_actor(slot)->baseSpeed = PIXELS(*args);
        break;

    case SLOT_PRIORITY:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
        {
            u32 priority = *args & 3;

            sprite->priority.prio2 = priority;
            sprite->priority.prio1 = priority;
            sprite->priority.prio0 = priority;
        }
        break;

    case SLOT_HEIGHT:
        slot_set_ofs_z(script, slot, *args);
        break;
    }

    return 1;
}

/* ==========================================================================
 * Moving
 * ========================================================================== */

/* Moves the slot to a place (or by a distance); the thread waits for it. */
u32 cmd_own_move(struct BattleScript *script, struct ScriptThread *thread, struct SlotMoveCmd *cmd)
{
    u8 idx;
    u32 isSpeed;
    s32 value;

    idx = OWN_SLOT(script);

    if (cmd->wholePixels != 0)
    {
        cmd->x = cmd->x << 4;
        cmd->y = cmd->y << 4;
        cmd->z = cmd->z << 4;
    }

    value = cmd->speed;
    isSpeed = 0;
    if (((cmd->flags >> 1) & 3) == 1)
        isSpeed = 1;
    slot_set_speed_or_time(script, idx, value, isSpeed);
    slot_set_target(idx, cmd->x, cmd->y, cmd->z, ((u8)cmd->flags ^ 1) & 1);
    slot_start_motion(idx, 1);
    thread->flags |= SCRIPT_WAIT_MOVE;

    return 0;
}

/* Puts the slot at a place, or that far from where it is. A place in pixels means the middle of the pixel. */
u32 cmd_own_set_position(struct BattleScript *script, void *unused, struct SlotPosCmd *cmd)
{
    u8 slot;

    slot = OWN_SLOT(script);

    if ((cmd->flags & SLOT_POS_WHOLE) != 0)
    {
        cmd->x = cmd->x << 4;
        cmd->y = cmd->y << 4;
        cmd->z = cmd->z << 4;

        if (BIT_IS_CLEAR(cmd->flags, 0))
        {
            cmd->x += 8;
            cmd->y += 8;
        }
    }

    if ((cmd->flags & SLOT_POS_RELATIVE) != 0)
        slot_set_pos_rel(script, slot, cmd->x, cmd->y, cmd->z);
    else
        slot_set_pos_abs(script, slot, cmd->x, cmd->y, cmd->z);

    return 0;
}

/* The slot sets off at args[0] / 16 pixels per frame and slows down so that it stops after args[1] pixels. */
u32 cmd_own_slide_to_stop(struct BattleScript *script, void *unused, s32 *args)
{
    struct Actor *actor;

    if (OWN_SLOT(script) <= 7)
        actor = WORLD_SLOT_ACTOR(OWN_SLOT(script));
    else
        actor = WORK_SLOT_ACTOR(OWN_SLOT(script));

    args[0] <<= 4; /* to 1/0x100 pixels */
    actor->arcHeight = args[0];
    actor->dhStep = stop_accel(args[0], PIXELS(args[1]));
    actor_start_motion_task(actor);

    return 1;
}

/* Branches to args[1] unless whether the slot has stopped sliding is what args[0] says. */
u32 cmd_branch_if_own_still(struct BattleScript *script, struct ScriptThread *thread, u32 *args)
{
    u32 still = 0;
    struct Actor *actor;

    if (OWN_SLOT(script) <= 7)
        actor = WORLD_SLOT_ACTOR(OWN_SLOT(script));
    else
        actor = WORK_SLOT_ACTOR(OWN_SLOT(script));

    if (actor->dhStep == 0)
        still = 1;
    if (still != *args++)
        thread->pc = *args;
    return 1;
}

/* The slot walks to where slot args[0] is; the thread waits for it. */
u32 cmd_own_move_to_slot(struct BattleScript *script, struct ScriptThread *thread, s16 *args)
{
    u8 slot = OWN_SLOT(script);
    struct Actor *actor = own_slot_actor(slot);
    s16 x;
    s16 y;
    s16 z;

    actor->motionSpeed = actor->baseSpeed;
    actor->motionStart = 0;
    slot_read_pos(script, args[0], &x, &y, &z);
    slot_set_target(slot, x, y, z, 1);
    slot_start_motion(slot, 1);
    thread->flags |= SCRIPT_WAIT_MOVE;

    return 0;
}

/* ==========================================================================
 * Animations
 * ========================================================================== */

/* Another sprite and its action; its speed stays. */
u32 cmd_own_play_sprite_anim(struct BattleScript *script, struct ScriptThread *thread,
                             struct OwnPlaySpriteCmd *cmd)
{
    u8 slot = OWN_SLOT(script);
    struct Sprite *sprite;
    u16 speed;

    slot_save_anim(script, slot);
    sprite = own_slot_actor(slot)->sprite;
    speed = sprite != NULL ? sprite->animSpeed : ANIM_SPEED(1);
    PLAY_SPRITE(own_slot_actor(slot), cmd->action, cmd->sprite);
    slot_set_flip(script, slot, cmd->flip);
    sprite = own_slot_actor(slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.hold = 0;

    return thread_wait_for_anim(script->ctx, thread, sprite, cmd->times, 0);
}

/* Another sprite, held at a frame of an action; its speed stays. */
u32 cmd_own_show_sprite_anim(struct BattleScript *script, void *unused, struct OwnShowSpriteCmd *cmd)
{
    u8 slot = OWN_SLOT(script);
    struct Sprite *sprite;
    u16 speed;

    slot_save_anim(script, slot);
    sprite = own_slot_actor(slot)->sprite;
    if (sprite != NULL)
        speed = sprite->animSpeed;
    else
        speed = ANIM_SPEED(1);

    PLAY_SPRITE(own_slot_actor(slot), cmd->action, cmd->sprite);
    slot_set_frame(script, slot, cmd->frame);
    slot_set_flip(script, slot, cmd->flip);
    sprite = own_slot_actor(slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.hold = 1;

    return 1;
}

u32 cmd_own_play_anim(struct BattleScript *script, struct ScriptThread *thread, struct OwnPlayCmd *cmd)
{
    u8 slot = OWN_SLOT(script);
    struct Sprite *sprite;

    slot_save_anim(script, slot);
    PLAY(own_slot_actor(slot), cmd->action);
    slot_set_flip(script, slot, cmd->flip);
    sprite = own_slot_actor(slot)->sprite;
    sprite->flags.hold = 0;

    return thread_wait_for_anim(script->ctx, thread, sprite, cmd->times, 0);
}

u32 cmd_own_show_anim(struct BattleScript *script, void *unused, struct OwnShowCmd *cmd)
{
    u8 slot = OWN_SLOT(script);
    struct Sprite *sprite = own_slot_actor(slot)->sprite;

    slot_save_anim(script, slot);
    if (cmd->action == ACTION_KEEP)
        cmd->action = sprite != NULL ? sprite->anim : 0;
    PLAY(own_slot_actor(slot), cmd->action);
    slot_set_frame(script, slot, cmd->frame);
    slot_set_flip(script, slot, cmd->flip);

    if (sprite != NULL)
        sprite->flags.hold = 1;
    return 1;
}

/* With `times` set the thread waits for the slot (linkedSlot). */
u32 cmd_slot_play_sprite_anim(struct BattleScript *script, struct BattleThread *thread,
                              struct SlotPlaySpriteCmd *cmd)
{
    struct Sprite *sprite;
    u16 speed;

    if (cmd->times != 0)
    {
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_SLOT;
        thread->linkedSlot = cmd->slot;
    }

    thread = &script->state->slots[cmd->slot];
    slot_save_anim(script, cmd->slot);
    sprite = slot_actor(cmd->slot)->sprite;
    speed = sprite != NULL ? sprite->animSpeed : ANIM_SPEED(1);
    PLAY_SPRITE(slot_actor(cmd->slot), cmd->action, cmd->sprite);
    slot_set_flip(script, cmd->slot, cmd->flip);
    sprite = slot_actor(cmd->slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.hold = 0;

    return thread_wait_for_anim(script->ctx, &thread->thread, sprite, cmd->times, 0);
}

u32 cmd_slot_show_sprite_anim(struct BattleScript *script, void *unused, struct SlotShowSpriteCmd *cmd)
{
    struct Sprite *sprite;
    u16 speed;

    slot_save_anim(script, cmd->slot);
    sprite = slot_actor(cmd->slot)->sprite;
    if (sprite != NULL)
        speed = sprite->animSpeed;
    else
        speed = ANIM_SPEED(1);

    PLAY_SPRITE(slot_actor(cmd->slot), cmd->action, cmd->sprite);
    slot_set_frame(script, cmd->slot, cmd->frame);
    slot_set_flip(script, cmd->slot, cmd->flip);
    sprite = slot_actor(cmd->slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.hold = 1;

    return 1;
}

u32 cmd_slot_play_anim(struct BattleScript *script, struct BattleThread *thread, struct SlotPlayCmd *cmd)
{
    struct Sprite *sprite;

    if (cmd->times != 0)
    {
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_SLOT;
        thread->linkedSlot = cmd->slot;
    }

    thread = &script->state->slots[cmd->slot];
    slot_save_anim(script, cmd->slot);
    PLAY(slot_actor(cmd->slot), cmd->action);
    slot_set_flip(script, cmd->slot, cmd->flip);
    sprite = slot_actor(cmd->slot)->sprite;
    sprite->flags.hold = 0;

    return thread_wait_for_anim(script->ctx, &thread->thread, sprite, cmd->times, 0);
}

u32 cmd_slot_show_anim(struct BattleScript *script, void *unused, struct SlotShowCmd *cmd)
{
    slot_save_anim(script, cmd->slot);
    PLAY(slot_actor(cmd->slot), cmd->action);
    slot_set_frame(script, cmd->slot, cmd->frame);
    slot_set_flip(script, cmd->slot, cmd->flip);
    slot_actor(cmd->slot)->sprite->flags.hold = 1;

    return 1;
}

/* ==========================================================================
 * Sprites and palettes
 * ========================================================================== */

enum HoldSprite
{
    SPRITE_STOPS,
    SPRITE_GOES_ON,
    SPRITE_COPY_POSE /* to the other parts of the actor */
};

/* What the slot's sprite does (args[0]: enum HoldSprite) */
u32 cmd_own_hold_sprite(struct BattleScript *script, void *unused, s32 *args)
{
    u8 slot = script->state->curThread - BATTLE_THREAD_SLOTS;
    struct Sprite *sprite;

    switch (args[0])
    {
    case SPRITE_STOPS:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
            sprite->flags.hold = 1;
        break;

    case SPRITE_GOES_ON:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
            sprite->flags.hold = 0;
        break;

    case SPRITE_COPY_POSE:
        sprite_copy_pose_to_ring(own_slot_actor(slot));
        break;
    }

    return 1;
}

/* The same as cmd_own_hold_sprite for slot args[1]. */
u32 cmd_slot_hold_sprite(struct BattleScript *script, void *unused, s32 *args)
{
    struct Sprite *sprite;

    switch (*args++)
    {
    case SPRITE_STOPS:
        sprite = slot_sprite(*args);
        if (sprite != NULL)
            sprite->flags.hold = 1;
        break;

    case SPRITE_GOES_ON:
        sprite = slot_sprite(*args);
        if (sprite != NULL)
            sprite->flags.hold = 0;
        break;

    case SPRITE_COPY_POSE:
        sprite_copy_pose_to_ring(slot_actor(*args));
        break;
    }

    return 1;
}

/* Loads a palette (args[1]) for the sprite of slot args[0] (SCRIPT_OWN_OBJECT: that of the thread). On the
 * Game Boy Player it is the next one, with other colours. */
u32 cmd_slot_load_palette(struct BattleScript *script, struct BattleThread *thread, s32 *args)
{
    struct Actor *entry;
    s32 paletteMask;
    s32 palette;

    if (args[0] == SCRIPT_OWN_OBJECT)
        args[0] = thread->slot;
    entry = slot_actor(args[0]);

    paletteMask = entry->sprite->palMask;
    palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;

    palette += args[0];
    args++;
    MEM_COPY(picture_entry(gPictureOffsets[*args + (gSys.gbPlayer != 0)]), OBJ_PALETTE(palette),
             PALETTE_SIZE);
    gSys.objPalDirty |= 1 << palette;

    return 1;
}

/* ==========================================================================
 * Variables and stats
 * ========================================================================== */

/* The distance in pixels between two slots. The positions are brought down to 1/16 pixel first so that the
 * squares fit. */
u32 cmd_set_var_distance(struct BattleScript *script, struct BattleThread *thread, struct DistanceVarCmd *cmd,
                         u32 *vars)
{
    s32 distance;
    struct SpriteNode from;
    struct SpriteNode to;

    if (cmd->mode == 0)
    {
        from = *ACTOR_NODE(&gWorld->slots[cmd->slotA]->body);
        to = *ACTOR_NODE(&gWorld->slots[cmd->slotB]->body);

        from.x = from.x / 16;
        from.y = from.y / 16;
        from.z = from.z / 16;
        to.x = to.x / 16;
        to.y = to.y / 16;
        to.z = to.z / 16;

        distance = SQRT((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y) +
                        (to.z - from.z) * (to.z - from.z)) /
                   16;
    }

    set_var(vars, thread->thread.vars, &script->state->localFlags, &thread->localFlags, cmd->var, distance);
    return 1;
}

u32 cmd_set_var_battle_value(struct BattleScript *script, struct BattleThread *thread,
                             struct SourceVarCmd *cmd, u32 *vars)
{
    s32 value;

    switch (cmd->source)
    {
    case SOURCE_ROUND:
        value = gWorld->round;
        break;

    case SOURCE_ACTIVE_ID:
        if (gWorld->active->id >= 0)
            value = gWorld->active->id;
        else
            value = 5 - gWorld->active->id;
        break;

    case SOURCE_ACTIVE_ATTACK:
        if (gWorld->active->id < 0)
            value = gWorld->active->attackFlags.attack;
        else
            value = -1;
        break;

    case SOURCE_TARGET_SLOT:
        if (gWorld->active->body.target != NULL)
            value = gWorld->active->body.target->part->slot;
        else
            value = -1;
        break;

    case SOURCE_ACTIVE_SLOT:
        value = gWorld->active->slot;
        break;

    case SOURCE_BATTLE:
        value = gWorld->battle;
        break;

    case SOURCE_CHOSEN_ENTRY:
        value = battle_chosen_entry(script);
        break;

    case SOURCE_CHOSEN_LEVEL:
        value = battle_chosen_bros_level(script);
        break;

    case SOURCE_ENEMY_STATE:
        value = gWorld->active->enemyState;
        break;

    case SOURCE_LANDED_ON:
        value = gWorld->hitFlags.landedOn;
        break;
    }

    set_var(vars, thread->thread.vars, &script->state->localFlags, &thread->localFlags, cmd->var, value);
    return 1;
}

enum SlotPlaceVar
{
    SLOT_VAR_X, /* where it is */
    SLOT_VAR_Y,
    SLOT_VAR_Z,
    SLOT_VAR_ID,
    SLOT_VAR_LAYOUT_X, /* where the battle's layout puts it */
    SLOT_VAR_LAYOUT_Y,
    SLOT_VAR_LAYOUT_Z,
    SLOT_VAR_HOME_X, /* the same with the offset of the enemy */
    SLOT_VAR_HOME_Y,
    SLOT_VAR_HOME_Z
};

/* args[1] picks what of slot args[2] the variable gets (enum SlotPlaceVar). */
u32 cmd_set_var_slot_place(struct BattleScript *script, struct BattleThread *thread, s32 *args, u32 *vars)
{
    s16 value;
    struct Actor *actor;

    switch (args[1])
    {
    case SLOT_VAR_X:
        actor = slot_actor(args[2]);
        value = TO_PIXELS(actor->posX);
        break;

    case SLOT_VAR_Y:
        actor = slot_actor(args[2]);
        value = TO_PIXELS(actor->posY);
        break;

    case SLOT_VAR_Z:
        actor = slot_actor(args[2]);
        value = TO_PIXELS(actor->posZ);
        break;

    case SLOT_VAR_ID:
        value = gWorld->slots[args[2]]->id;
        break;

    case SLOT_VAR_LAYOUT_X:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[2]].x;
        break;

    case SLOT_VAR_LAYOUT_Y:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[2]].y;
        break;

    case SLOT_VAR_LAYOUT_Z:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[2]].z;
        break;

    case SLOT_VAR_HOME_X:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[2]].x + gWorld->slots[args[2]]->setup->ofsX;
        break;

    case SLOT_VAR_HOME_Y:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[2]].y + gWorld->slots[args[2]]->setup->ofsY;
        break;

    case SLOT_VAR_HOME_Z:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[2]].z + gWorld->slots[args[2]]->setup->ofsZ;
        break;
    }

    set_var(vars, thread->thread.vars, &script->state->localFlags, &thread->localFlags, *args, value);
    return 1;
}

/* Sets value args[2] (enum SlotField) of slot args[0] to args[1]; does nothing when the slot is out. */
u32 cmd_slot_set_stat(void *unused0, void *unused1, u32 *args)
{
    struct ActorPart *slot;
    s32 field = args[2];

    if (field == SLOT_FIELD_BATTLE_COINS)
    {
        gWorld->coinGain = args[1];
        return 1;
    }

    slot = gWorld->slots[args[0]];
    if (slot->body.mode.side == SIDE_OUT)
        return 1;

    switch (field)
    {
    case SLOT_FIELD_HP:
        slot->hp = args[1];
        break;
    case SLOT_FIELD_POW:
        if (slot->id < 0)
            slot->pow = args[1];
        break;
    case SLOT_FIELD_SPEED:
        slot->speed = args[1];
        break;
    case SLOT_FIELD_BP:
        if (slot->id < 0)
            slot->bp = args[1];
        break;
    case SLOT_FIELD_DEFENSE:
        slot->def = args[1];
        break;

    case SLOT_FIELD_WORK_0:
        slot->body.work.vars[0] = args[1];
        break;
    case SLOT_FIELD_WORK_1:
        slot->body.work.vars[1] = args[1];
        break;
    case SLOT_FIELD_WORK_2:
        slot->body.work.vars[2] = args[1];
        break;

    case SLOT_FIELD_TURNS:
        slot->turnCount = args[1];
        break;
    case SLOT_FIELD_SIDE:
        slot->body.mode.side = args[1];
        break;
    case SLOT_FIELD_STATUS:
        status_inflict(slot, args[1], 200, 0);
        break;
    }

    return 1;
}

enum SlotExtra
{
    SLOT_SHOW_EFFECT,   /* args[2] at its feet */
    SLOT_JOIN_RINGS,    /* with slot args[2], see part_rings_join */
    SLOT_SCALE_NEXT_HIT /* by the damage factor args[2] */
};

/* Does something (args[1]: enum SlotExtra) with slot args[0]. */
u32 cmd_slot_effect_or_join(void *unused0, void *unused1, u32 *args)
{
    struct Actor *obj;
    struct ActorPart *entry;
    s32 mode;

    entry = gWorld->slots[*args++];
    obj = &entry->body;

    mode = *args++;
    switch (mode)
    {
    case SLOT_SHOW_EFFECT:
        entry->body.showFlags.noPoseNext = entry->body.showFlags.noPose;
        entry->body.showFlags.noPose = 1;
        effect_spawn_at(*args, BASE_PX(obj), obj);
        break;

    case SLOT_JOIN_RINGS:
        part_rings_join(entry, gWorld->slots[*args]);
        break;

    case SLOT_SCALE_NEXT_HIT:
        entry->onceScale = *args;
        break;
    }

    return 1;
}

enum ScaleStat
{
    SCALE_POW,
    SCALE_DEF,
    SCALE_SPEED
};

/* Ends what changed a stat (args[1]: enum ScaleStat) of slot args[0] and multiplies it by args[2] / 0x100
 * instead. */
u32 cmd_slot_scale_stat(void *unused0, void *unused1, u32 *args)
{
    struct ActorPart *battler = gWorld->slots[*args++];

    switch ((s32)*args++)
    {
    case SCALE_POW:
        battler->status &= ~STATUS_POW;
        status_change_pow(battler, *args, S32_MAX);
        break;

    case SCALE_DEF:
        battler->status &= ~STATUS_DEF;
        status_change_def(battler, *args, S32_MAX);
        break;

    case SCALE_SPEED:
        battler->status &= ~STATUS_SPEED;
        status_change_speed(battler, *args, S32_MAX);
        break;
    }

    return 1;
}
