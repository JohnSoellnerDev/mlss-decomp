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
    s32 flags;       /* bit 0: relative to the slot's position, bits 1-2 == 1: speed is a time */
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
#define SLOT_POS_WHOLE 2 /* in pixels, else in 1/16 pixels */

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
    SOURCE_TARGET_SLOT,    /* of the active actor's script, or -1 */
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

/* Starts a script in the thread of a slot. */
u32 cmd_start_slot_script(struct BattleScript *script, struct ScriptThread *thread, struct SlotStartCmd *cmd,
                          u8 caller)
{
    u16 flags;
    struct BattleThread *slot;

    slot = &script->state->main + cmd->slot + BATTLE_THREAD_SLOTS;
    flags = SCRIPT_RUNNING;
    script->state->slots[cmd->slot].slot = cmd->slot;
    if ((cmd->mode & 1) != 0)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }
    switch (cmd->mode)
    {
    case 0:
    case 1:
        thread_start_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        thread->pc = cmd->pc;
        break;
    case 2:
    case 3:
        thread_start_script(script->ctx, &slot->thread, cmd->pc, 0, flags, caller);
        break;
    case 4:
    case 5:
        if (SCRIPT_THREAD_IDLE(&slot->thread))
            thread_start_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        else
            thread_queue_script(script->ctx, &slot->thread, thread->pc, cmd->pc, flags, caller);
        thread->pc = cmd->pc;
        break;
    case 6:
    case 7:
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
             (part->body.touchFlags.bits.noDamage & part->body.showFlags.bits.noPopup)) &&
            actor->sprite->anim != 0)
            isHit = 1;
        hit = isHit;
    }
    if (hit == *args)
        thread->pc = args[1];
    return 1;
}

/* args[0] >> 1 picks a flag of the own slot and bit 0 is its value: 0: its sprite is shown, 1: it has a
 * shadow, 2: it has had its turn. */
u32 cmd_own_set_flag(struct BattleScript *script, void *unused, s32 *args)
{
    u8 slot = OWN_SLOT(script);

    switch (args[0] >> 1)
    {
    case 0:
        if (args[0] & 1)
        {
            struct Actor *actor = own_slot_actor(slot);
            u32 hold = actor->sprite->flags.bits.hold;

            sprite_set_action(actor, actor->sprite->anim, 0, 0);
            actor->sprite->flags.bits.hold = hold;
        }
        else
        {
            sprite_hide(own_slot_actor(slot)->sprite);
        }
        break;
    case 1:
        own_slot_actor(slot)->flags.bits.noShadow = (args[0] & 1) ^ 1;
        break;
    case 2:
        gWorld->slots[slot]->attackFlags.bits.hadTurn = args[0] & 1;
        break;
    }
    return 1;
}

/* Sets a value of the own slot to args[1]. args[0]: 0 its walking speed, 1 the speed of its animation, 2 the
 * priority of its sprite, 3 the height its emotes and texts are shown at, 4 whether it is drawn before or
 * behind the others. */
u32 cmd_own_set_value(struct BattleScript *script, void *unused, u32 *args)
{
    u8 slot = OWN_SLOT(script);
    s32 what = *args++;
    struct Actor *actor;
    struct Sprite *sprite;

    switch (what)
    {
    case 1:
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
    case 0:
        if (*args & ARG_FRACTION)
            own_slot_actor(slot)->baseSpeed = (*args & ARG_FRACTION_MASK) << 4;
        else
            own_slot_actor(slot)->baseSpeed = *args << 8;
        break;
    case 2:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
        {
            u32 priority = *args & 3;

            sprite->priority.bits.prio2 = priority;
            sprite->priority.bits.prio1 = priority;
            sprite->priority.bits.prio0 = priority;
        }
        break;
    case 3:
        slot_set_ofs_z(script, slot, (s8)*args);
        break;
    case 4:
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
    case 0:
        if (args[0] & 1)
        {
            struct Actor *actor = slot_actor(args[1]);
            u32 hold = actor->sprite->flags.bits.hold;

            sprite_set_action(actor, actor->sprite->anim, 0, 0);
            actor->sprite->flags.bits.hold = hold;
        }
        else
        {
            sprite_hide(slot_actor(args[1])->sprite);
        }
        break;
    case 1:
        slot_actor(args[1])->flags.bits.noShadow = (args[0] & 1) ^ 1;
        break;
    case 2:
        gWorld->slots[args[1]]->attackFlags.bits.hadTurn = args[0] & 1;
        break;
    }
    return 1;
}

/* cmd[0] is the slot, cmd[1] what to set to cmd[2]: 0 the speed it walks at, 1 the speed of its animation, 2
 * the priority of its sprite, 3 its height for texts and emotes. */
u32 cmd_slot_set_value(struct BattleScript *script, void *unused, u32 *cmd)
{
    u8 slot = *cmd++;
    s32 what = *cmd++;
    struct Actor *actor;
    struct Sprite *sprite;

    switch (what)
    {
    case 1:
        actor = own_slot_actor(slot);
        if (actor->sprite != NULL)
        {
            u32 speed = *cmd;

            if (speed & ARG_FRACTION)
                speed &= ARG_FRACTION_MASK;
            else
                speed <<= 4;
            actor->sprite->animSpeed = speed;
        }
        break;
    case 0:
        if (*cmd & ARG_FRACTION)
            own_slot_actor(slot)->baseSpeed = (*cmd & ARG_FRACTION_MASK) << 4;
        else
            own_slot_actor(slot)->baseSpeed = *cmd << 8;
        break;
    case 2:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
        {
            u32 priority = *cmd & 3;

            sprite->priority.bits.prio2 = priority;
            sprite->priority.bits.prio1 = priority;
            sprite->priority.bits.prio0 = priority;
        }
        break;
    case 3:
        slot_set_ofs_z(script, slot, (s8)*cmd);
        break;
    }
    return 1;
}

/* Moves the slot to a place (or by a distance); the thread waits for it. */
u32 cmd_own_move(struct BattleScript *script, struct ScriptThread *thread, struct SlotMoveCmd *cmd)
{
    u8 idx;
    u32 valueFlag;
    s32 value;

    idx = OWN_SLOT(script);
    if (cmd->wholePixels != 0)
    {
        cmd->x = cmd->x << 4;
        cmd->y = cmd->y << 4;
        cmd->z = cmd->z << 4;
    }
    value = cmd->speed;
    valueFlag = 0;
    if (((cmd->flags >> 1) & 3) == 1)
        valueFlag = 1;
    slot_set_speed_or_time(script, idx, value, valueFlag);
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
        if ((((u8)cmd->flags ^ 1) & 1) != 0)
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
    actor->dhStep = stop_accel(args[0], args[1] << 8);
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

/* Another sprite and its action; its speed stays. */
u32 cmd_own_play_sprite_anim(struct BattleScript *script, struct ScriptThread *thread,
                             struct OwnPlaySpriteCmd *cmd)
{
    u8 slot = OWN_SLOT(script);
    struct Sprite *sprite;
    u16 speed;

    slot_save_anim(script, slot);
    sprite = own_slot_actor(slot)->sprite;
    speed = sprite != NULL ? sprite->animSpeed : 0x10;
    sprite_set_action(own_slot_actor(slot), cmd->action, cmd->sprite, 0);
    slot_set_flip(script, slot, cmd->flip);
    sprite = own_slot_actor(slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.bits.hold = 0;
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
        speed = 0x10;
    sprite_set_action(own_slot_actor(slot), cmd->action, cmd->sprite, 0);
    slot_set_frame(script, slot, cmd->frame);
    slot_set_flip(script, slot, cmd->flip);
    sprite = own_slot_actor(slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.bits.hold = 1;
    return 1;
}

u32 cmd_own_play_anim(struct BattleScript *script, struct ScriptThread *thread, struct OwnPlayCmd *cmd)
{
    u8 slot = OWN_SLOT(script);
    struct Sprite *sprite;

    slot_save_anim(script, slot);
    sprite_set_action(own_slot_actor(slot), cmd->action, 0, 0);
    slot_set_flip(script, slot, cmd->flip);
    sprite = own_slot_actor(slot)->sprite;
    sprite->flags.bits.hold = 0;
    return thread_wait_for_anim(script->ctx, thread, sprite, cmd->times, 0);
}

u32 cmd_own_show_anim(struct BattleScript *script, void *unused, struct OwnShowCmd *cmd)
{
    u8 slot = OWN_SLOT(script);
    struct Sprite *sprite = own_slot_actor(slot)->sprite;

    slot_save_anim(script, slot);
    if (cmd->action == ACTION_KEEP)
        cmd->action = sprite != NULL ? sprite->anim : 0;
    sprite_set_action(own_slot_actor(slot), cmd->action, 0, 0);
    slot_set_frame(script, slot, cmd->frame);
    slot_set_flip(script, slot, cmd->flip);
    if (sprite != NULL)
        sprite->flags.bits.hold = 1;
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
    speed = sprite != NULL ? sprite->animSpeed : 0x10;
    sprite_set_action(slot_actor(cmd->slot), cmd->action, cmd->sprite, 0);
    slot_set_flip(script, cmd->slot, cmd->flip);
    sprite = slot_actor(cmd->slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.bits.hold = 0;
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
        speed = 0x10;
    sprite_set_action(slot_actor(cmd->slot), cmd->action, cmd->sprite, 0);
    slot_set_frame(script, cmd->slot, cmd->frame);
    slot_set_flip(script, cmd->slot, cmd->flip);
    sprite = slot_actor(cmd->slot)->sprite;
    sprite->animSpeed = speed;
    sprite->flags.bits.hold = 1;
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
    sprite_set_action(slot_actor(cmd->slot), cmd->action, 0, 0);
    slot_set_flip(script, cmd->slot, cmd->flip);
    sprite = slot_actor(cmd->slot)->sprite;
    sprite->flags.bits.hold = 0;
    return thread_wait_for_anim(script->ctx, &thread->thread, sprite, cmd->times, 0);
}

u32 cmd_slot_show_anim(struct BattleScript *script, void *unused, struct SlotShowCmd *cmd)
{
    slot_save_anim(script, cmd->slot);
    sprite_set_action(slot_actor(cmd->slot), cmd->action, 0, 0);
    slot_set_frame(script, cmd->slot, cmd->frame);
    slot_set_flip(script, cmd->slot, cmd->flip);
    slot_actor(cmd->slot)->sprite->flags.bits.hold = 1;
    return 1;
}

/* args[0]: 0 stops the animation of the slot's sprite, 1 lets it go on, 2 gives its pose to the other parts
 * of the actor. */
u32 cmd_own_hold_sprite(struct BattleScript *script, void *unused, s32 *args)
{
    u8 slot = script->state->curThread - BATTLE_THREAD_SLOTS;
    struct Sprite *sprite;

    switch (args[0])
    {
    case 0:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
            sprite->flags.bits.hold = 1;
        break;
    case 1:
        sprite = own_slot_sprite(slot);
        if (sprite != NULL)
            sprite->flags.bits.hold = 0;
        break;
    case 2:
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
    case 0:
        sprite = slot_sprite(*args);
        if (sprite != NULL)
            sprite->flags.bits.hold = 1;
        break;
    case 1:
        sprite = slot_sprite(*args);
        if (sprite != NULL)
            sprite->flags.bits.hold = 0;
        break;
    case 2:
        sprite_copy_pose_to_ring(slot_actor(*args));
        break;
    }
    return 1;
}

/* Loads a palette (args[1]) for the sprite of slot args[0] (0x3F: that of the thread). On the Game Boy
 * Player it is the next one, with other colours. */
u32 cmd_slot_load_palette(struct BattleScript *script, struct BattleThread *thread, s32 *args)
{
    struct Actor *entry;
    s32 idx;
    s32 paletteMask;
    s32 palette;

    if (args[0] == 0x3F)
        args[0] = thread->slot;
    idx = args[0];
    entry = slot_actor(idx);
    paletteMask = entry->sprite->palMask;
    palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;
    palette += idx;
    args++;
    MEM_COPY(picture_entry(gPictureOffsets[*args + (gSys.gbPlayer != 0)]), OBJ_PALETTE(palette), 0x20);
    gSys.objPalDirty |= 1 << palette;
    return 1;
}

/* The distance in pixels between two slots. The positions are brought down to 1/16 pixel first so that the
 * squares fit. */
u32 cmd_set_var_distance(struct BattleScript *script, struct BattleThread *thread, struct DistanceVarCmd *cmd,
                         u32 *vars)
{
    s32 distance;
    struct SpriteNode a;
    struct SpriteNode b;

    if (cmd->mode == 0)
    {
        a = *ACTOR_NODE(&gWorld->slots[cmd->slotA]->body);
        b = *ACTOR_NODE(&gWorld->slots[cmd->slotB]->body);
        a.x = a.x / 0x10;
        a.y = a.y / 0x10;
        a.z = a.z / 0x10;
        b.x = b.x / 0x10;
        b.y = b.y / 0x10;
        b.z = b.z / 0x10;
        distance =
            SQRT((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z)) / 0x10;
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
            value = gWorld->active->attackFlags.bits.attack;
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
        value = gWorld->hitFlags.bits.landedOn;
        break;
    }
    set_var(vars, thread->thread.vars, &script->state->localFlags, &thread->localFlags, cmd->var, value);
    return 1;
}

/* cmd[1] picks what of slot cmd[2] the variable gets: 0-2 where it is, 3 its id, 4-6 where the battle's
 * layout puts it, 7-9 the same with the offset of the enemy. */
u32 cmd_set_var_slot_place(struct BattleScript *script, struct BattleThread *thread, s32 *cmd, u32 *vars)
{
    s16 value;
    struct Actor *actor;

    switch (cmd[1])
    {
    case 0:
        actor = slot_actor(cmd[2]);
        value = actor->posX / 0x100;
        break;
    case 1:
        actor = slot_actor(cmd[2]);
        value = actor->posY / 0x100;
        break;
    case 2:
        actor = slot_actor(cmd[2]);
        value = actor->posZ / 0x100;
        break;
    case 3:
        value = gWorld->slots[cmd[2]]->id;
        break;
    case 4:
        value = gBattleLayouts[gWorld->pickedBattle->layout][cmd[2]].x;
        break;
    case 5:
        value = gBattleLayouts[gWorld->pickedBattle->layout][cmd[2]].y;
        break;
    case 6:
        value = gBattleLayouts[gWorld->pickedBattle->layout][cmd[2]].z;
        break;
    case 7:
        value = gBattleLayouts[gWorld->pickedBattle->layout][cmd[2]].x + gWorld->slots[cmd[2]]->setup->ofsX;
        break;
    case 8:
        value = gBattleLayouts[gWorld->pickedBattle->layout][cmd[2]].y + gWorld->slots[cmd[2]]->setup->ofsY;
        break;
    case 9:
        value = gBattleLayouts[gWorld->pickedBattle->layout][cmd[2]].z + gWorld->slots[cmd[2]]->setup->ofsZ;
        break;
    }
    set_var(vars, thread->thread.vars, &script->state->localFlags, &thread->localFlags, *cmd, value);
    return 1;
}

/* Sets value cmd[2] (enum SlotField) of slot cmd[0] to cmd[1]; does nothing when the slot is out. */
u32 cmd_slot_set_stat(void *unused0, void *unused1, u32 *cmd)
{
    struct ActorPart *slot;
    s32 field = cmd[2];

    if (field == SLOT_FIELD_BATTLE_COINS)
    {
        gWorld->coinGain = cmd[1];
        return 1;
    }
    slot = gWorld->slots[cmd[0]];
    if (slot->body.mode.bits.side == SIDE_OUT)
        return 1;
    switch (field)
    {
    case SLOT_FIELD_HP:
        slot->hp = cmd[1];
        break;
    case SLOT_FIELD_POW:
        if (slot->id < 0)
            slot->pow = cmd[1];
        break;
    case SLOT_FIELD_SPEED:
        slot->speed = cmd[1];
        break;
    case SLOT_FIELD_BP:
        if (slot->id < 0)
            slot->bp = cmd[1];
        break;
    case SLOT_FIELD_DEFENSE:
        slot->def = cmd[1];
        break;
    case SLOT_FIELD_WORK_0:
        slot->body.work.vars[0] = cmd[1];
        break;
    case SLOT_FIELD_WORK_1:
        slot->body.work.vars[1] = cmd[1];
        break;
    case SLOT_FIELD_WORK_2:
        slot->body.work.vars[2] = cmd[1];
        break;
    case SLOT_FIELD_TURNS:
        slot->turnCount = cmd[1];
        break;
    case SLOT_FIELD_SIDE:
        slot->body.mode.bits.side = cmd[1];
        break;
    case SLOT_FIELD_STATUS:
        status_inflict(slot, cmd[1], 0xC8, 0);
        break;
    }
    return 1;
}

/* cmd[1]: 0 shows effect cmd[2] at slot cmd[0], 1 links it with slot cmd[2] (part_rings_join), 2 gives its
 * next hit the damage factor cmd[2]. */
u32 cmd_slot_effect_or_join(void *unused0, void *unused1, u32 *cmd)
{
    u32 *cursor;
    struct Actor *obj;
    struct ActorPart *entry;
    s32 mode;
    s32 value;

    cursor = cmd;
    entry = gWorld->slots[*cursor++];
    obj = &entry->body;
    mode = *cursor++;
    switch (mode)
    {
    case 0:
        entry->body.showFlags.bits.noPoseNext = entry->body.showFlags.bits.noPose;
        entry->body.showFlags.bits.noPose = 1;
        effect_spawn_at(*cursor, BASE_PX(obj), obj);
        break;
    case 1:
        part_rings_join(entry, gWorld->slots[*cursor]);
        break;
    case 2:
        value = *cursor;
        entry->onceScale = value;
        break;
    }
    return 1;
}

/* Ends what changed a stat of slot args[0] (args[1]: 0 POW, 1 DEF, 2 speed) and multiplies it by args[2] /
 * 0x100 instead. */
u32 cmd_slot_scale_stat(void *unused0, void *unused1, u32 *args)
{
    u32 *arg;
    struct ActorPart *battler;
    s32 stat;

    arg = args;
    battler = gWorld->slots[*arg++];
    stat = *arg++;
    switch (stat)
    {
    case 0:
        battler->status &= ~STATUS_POW;
        status_change_pow(battler, *arg, 0x7FFFFFFF);
        break;
    case 1:
        battler->status &= ~STATUS_DEF;
        status_change_def(battler, *arg, 0x7FFFFFFF);
        break;
    case 2:
        battler->status &= ~STATUS_SPEED;
        status_change_speed(battler, *arg, 0x7FFFFFFF);
        break;
    }
    return 1;
}
