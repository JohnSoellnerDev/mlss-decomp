/* The commands of the battle scripts that move the actors, give them animations and stats, let the enemies
 * attack and set up the battle. "Own" commands work on the slot whose thread runs, "slot" commands on the
 * one they name. */

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/battle_work.h"
#include "struct/script.h"
#include "struct/task.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/slot_entry.h"
#include "struct/sprite.h"
#include "struct/part_template.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "menu/menu_objects.h"
#include "menu/result_screen.h"
#include "scene/obj_blocks.h"
#include "text/text_window.h"
#include "struct/world_shake.h"
#include "gfx/sprite_parts.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/text_obj.h"
#include "text/speech_box.h"
#include "script/slot_cmds.h"
#include "script/slot_values.h"
#include "script/battle_slots.h"
#include "text/text_box.h"
#include "script/object_cmds.h"
#include "script/var_cmds.h"

/* Arguments of the commands that give a sprite an animation. "Play" commands play it `times` times while the script waits
 * (0: it goes on at once and the animation repeats), "show" commands hold it at a frame. */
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

/* Arguments of cmd_slot_show_anim. */
struct SlotReloadCmd
{
    u32 slot;
    s32 action;
    s16 record;
    u8 filler0A[0x0C - 0x0A];
    s8 flag6;
};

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

/* The same as battle_script_set_events */
static inline void script_raise_event(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
}

/* A random slot of a side; `target` when the side is empty */
static inline void pick_side_slot(u32 *target, s32 side)
{
    s16 i = 0;
    s16 matches = 0;

    for (; i < 8; i++)
    {
        struct ActorPart *other = gWorld->slots[i];

        if (other != NULL && other->body.mode.bits.side == side)
        {
            matches++;
            if (rand_below(matches, mt19937_next()) == 0)
                *target = i;
        }
    }
}

/* The actor attacks slot args[0] with attack args[1]. args[2]: bit 0 lets the thread wait for its end, with bit 1 it is
 * enemy_start_attack_alone. args[3..5] are the first three words of the attack's own values unless they are below
 * -0x10000. */
static inline void attack_from_script(struct BattleScript *script, struct ScriptThread *thread,
                                      struct ActorPart *part, u32 *args)
{
    gWorld->ko.bits.acted = 1;
    if (args[2] & 2)
        enemy_start_attack_alone(&part->body, &gWorld->slots[args[0]]->body, args[1]);
    else
        enemy_start_attack(&part->body, &gWorld->slots[args[0]]->body, args[1]);
    if (args[2] & 1)
        thread->flags |= BATTLE_SCRIPT_WAIT_ATTACK;
    if ((s32)args[3] > -0x10000)
        part->body.work.vars[0] = args[3];
    if ((s32)args[4] > -0x10000)
        part->body.work.vars[1] = args[4];
    if ((s32)args[5] > -0x10000)
        part->body.work.vars[2] = args[5];
    if (gWorld->stateTask.fn != turn_run_action)
    {
        script_raise_event(script, 0x200);
        gWorld->stateTask.timer = 10;
        gWorld->stateTask.fn = turn_resume_action;
    }
}

/* cmd[1] picks what of slot cmd[2] the variable gets: 0-2 where it is, 3 its id, 4-6 where the battle's
 * layout puts it, 7-9 the same with the offset of the enemy. */
u32 cmd_set_var_slot_place(struct BattleScript *script, struct BattleThread *thread, s32 *cmd, u32 *vars)
{
    s16 value;
    struct Actor *entity;

    switch (cmd[1])
    {
    case 0:
        entity = slot_actor(cmd[2]);
        value = entity->posX / 0x100;
        break;
    case 1:
        entity = slot_actor(cmd[2]);
        value = entity->posY / 0x100;
        break;
    case 2:
        entity = slot_actor(cmd[2]);
        value = entity->posZ / 0x100;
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
    {
        return 1;
    }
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

/* cmd[1]: 0 shows effect cmd[2] at slot cmd[0], 1 links it with slot cmd[2] (part_rings_join), 2 gives its next hit
 * the damage factor cmd[2]. */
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

/* The slot of the thread attacks slot cmd[0]; above 8 it is a random one, 15 of the bros, else of the
 * enemies. Waits while the slot is busy (unless cmd[2] bit 2 is set) and, with cmd[6], until a bro who is
 * down has been picked up. */
u32 cmd_own_attack(struct BattleScript *script, struct BattleThread *thread, u32 *cmd)
{
    struct ActorPart *slot;
    s32 koState;
    s32 target;
    s32 side;

    gWorld->active = gWorld->slots[thread->slot];
    slot = gWorld->active;
    if ((cmd[2] & 4) == 0 && slot->body.state != NULL)
    {
        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }
    if (cmd[6] != 0 && !gWorld->ko.bits.acted && (koState = gWorld->ko.byte & 3) != 0 &&
        (gWorld->brosFlags.byte & 0x80) == 0 &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN) == 0)
    {
        if (koState != 3)
        {
            late_task_add(ko_pick_up_start, NULL);
            gWorld->ko.bits.state = KO_PICKING_UP;
        }
        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }
    target = cmd[0];
    if (target > 8)
    {
        side = SIDE_ENEMY;
        if (target == 15)
            side = SIDE_HERO;
        pick_side_slot(&cmd[0], side);
    }
    attack_from_script(script, &thread->thread, slot, cmd);
    return 0;
}

/* The same for slot cmd[0]; the other arguments follow. */
u32 cmd_slot_attack(struct BattleScript *script, struct ScriptThread *thread, u32 *cmd)
{
    u32 *args;
    struct ActorPart *slot;
    s32 koState;
    s32 target;
    s32 side;

    args = cmd;
    slot = gWorld->active = gWorld->slots[*args++];
    if ((args[2] & 4) == 0 && slot->body.state != NULL)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    if (args[6] != 0 && !gWorld->ko.bits.acted && (koState = gWorld->ko.byte & 3) != 0 &&
        (gWorld->brosFlags.byte & 0x80) == 0 &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN) == 0)
    {
        if (koState != 3)
        {
            late_task_add(ko_pick_up_start, NULL);
            gWorld->ko.bits.state = KO_PICKING_UP;
        }
        thread->pc = thread->cmdStart;
        return 0;
    }
    target = args[0];
    if (target > 8)
    {
        side = SIDE_ENEMY;
        if (target == 15)
            side = SIDE_HERO;
        pick_side_slot(&args[0], side);
    }
    attack_from_script(script, thread, slot, args);
    return 0;
}

/* cmd[0] picks what happens to slot cmd[1]: 0 it starts again at its place, 1 it is defeated, 2 taken away
 * and out of its group, 3 part_remove, 4 part_release, 5 it and its group are defeated. Waits while it must
 * not fall. */
u32 cmd_slot_remove(void *unused0, struct ScriptThread *thread, u32 *cmd)
{
    u32 *args;
    u32 action;
    struct ActorPart *slot;
    struct ActorPart *home;

    args = cmd;
    action = *args++;
    switch (action)
    {
    case 0:
        home = gWorld->slots[args[0]];
        place_part_in_slot(args[0], home->id, HOME_PX(home), home->attackFlags.bits.flip, 0);
        load_slot_effects(args[0]);
        sprite_show(home->body.sprite);
        break;
    case 1:
        slot = gWorld->slots[args[0]];
        if (slot->battleFlags.bits.staysUp)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        enemy_defeat(&slot->body);
        slot->status = 0;
        break;
    case 3:
        part_remove(gWorld->slots[args[0]]);
        break;
    case 2:
        slot = gWorld->slots[args[0]];
        part_release(slot);
        part_leave_ring(slot);
        break;
    case 4:
        part_release(gWorld->slots[args[0]]);
        break;
    case 5:
        slot = gWorld->slots[args[0]];
        if (slot->battleFlags.bits.staysUp)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        enemy_defeat_all_parts(&slot->body);
        slot->status = 0;
        break;
    }
    return 1;
}

/* Takes cmd[2] HP from slot cmd[0] (cmd[1] is 0) or gives them back (1) and shows the number. A slot without
 * HP is defeated; waits while it must not fall. */
u32 cmd_slot_change_hp(void *unused0, struct ScriptThread *thread, u32 *cmd)
{
    struct ActorPart *slot;
    s32 op;
    s32 amount;
    s32 kind;
    s32 hp;
    s32 maxHp;

    slot = gWorld->slots[*cmd++];
    op = *cmd++;
    switch (op)
    {
    case 0:
        amount = *cmd;
        kind = 0;
        if (slot->hp <= amount)
        {
            if (slot->battleFlags.bits.staysUp)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            enemy_defeat(&slot->body);
            slot->hp = 0;
            slot->status = 0;
        }
        else
        {
            slot->hp -= amount;
        }
        break;
    case 1:
        amount = *cmd;
        kind = 3;
        if (slot->hp + amount > slot->maxHp)
            amount = slot->maxHp - slot->hp;
        slot->hp += amount;
        break;
    }
    actor_show_number(&slot->body, amount, kind, 0, 0, 0);
    return 1;
}

/* cmd[0] even: stops the actor whose turn it is and the object it uses, odd: they go on. */
u32 cmd_pause_active(void *unused0, void *unused1, u32 *cmd)
{
    struct ActorPart *cur;
    struct Actor *child;
    s32 mode;

    cur = gWorld->active;
    child = cur->body.child;
    mode = *cmd;
    switch (mode)
    {
    case 0:
    case 2:
        cur->body.showFlags.bits.paused = 1;
        if (cur->body.sprite != NULL)
            cur->body.sprite->flags.bits.hold = 1;
        if (child != NULL)
        {
            child->showFlags.bits.paused = 1;
            if (child->sprite != NULL)
                child->sprite->flags.bits.hold = 1;
        }
        break;
    case 1:
    case 3:
        cur->body.showFlags.bits.paused = 0;
        if (cur->body.sprite != NULL)
            cur->body.sprite->flags.bits.hold = 0;
        if (child != NULL)
        {
            child->showFlags.bits.paused = 0;
            if (child->sprite != NULL)
                child->sprite->flags.bits.hold = 0;
        }
        break;
    }
    return 1;
}

/* cmd[1] bit 0 is what to set for slot cmd[0] (0x3F: that of the thread): with bit 1 whether hits change its
 * pose, else whether it takes damage and shows it. */
u32 cmd_slot_set_hit_flags(void *unused0, struct BattleThread *thread, u32 *cmd)
{
    struct ActorPart *slot;
    s32 arg;
    s32 mode;
    s32 on;

    if (cmd[0] == 0x3F)
    {
        cmd[0] = thread->slot;
    }
    slot = gWorld->slots[*cmd++];
    arg = *cmd;
    mode = arg >> 1;
    switch (mode)
    {
    case 0:
        on = arg & 1;
        slot->body.touchFlags.bits.noDamage = on;
        slot->body.showFlags.bits.noPopup = on;
        slot->body.showFlags.bits.noPopupNext = on;
        break;
    case 1:
        /* mode is 1 here, so this is the same bit */
        slot->body.showFlags.bits.noPose = arg & mode;
        slot->body.showFlags.bits.noPoseNext = arg & mode;
        break;
    }
    return 1;
}

/* 0 loads the graphics of part args[1] into one of three places (args[0]), 1 does nothing, 2 puts part
 * args[0] into slot args[1]. */
u32 cmd_place_part(void *unused0, void *unused1, u32 *cmd)
{
    s32 value;
    u32 *args;
    s32 action;
    u32 old;
    u32 block;
    struct ActorPart *home;

    args = cmd;
    action = *args++;
    switch (action)
    {
    case 0:
        if (args[0] == 0)
            value = gWorld->gfxSizes.size0;
        else if (args[0] == 1)
            value = gWorld->gfxSizes.size1;
        else
            value = gWorld->gfxSizes.size2;
        old = gWorld->partGfx[args[0]];
        if (old != 0)
        {
            sprite_block_free((void *)old);
        }
        block = (u32)sprite_load_tiles(gPartTemplates[args[1]].setup->spriteId, value, -1, 1);
        gWorld->partGfx[args[0]] = block;
        break;
    case 1:
        if ((s32)args[0] >= 0)
        {
            world_slot_cmd_nop();
        }
        break;
    case 2:
        home = gWorld->slots[args[1]];
        /* value: the place flag */
        place_part_in_slot(args[1], args[0], HOME_PX(home), 1, value = args[2] == 0);
        load_slot_effects(args[1]);
        break;
    }
    return 1;
}

/* 0 loads the graphics of sprite args[0], 1 those of effect args[0], 2 makes slots args[0] and args[1]
 * change places, 3 gives slot args[0] the setup of part args[1]. */
u32 cmd_load_or_swap_parts(void *unused0, void *unused1, u32 *cmd)
{
    u32 *args;
    s32 action;
    struct ActorPart *a;
    struct ActorPart *b;
    struct ActorPart *obj;
    struct Sprite *spriteA;
    struct Sprite *spriteB;
    u32 activeA;
    u32 activeB;
    s32 tmp;
    s32 pos;

    args = cmd;
    action = *args++;
    switch (action)
    {
    case 0:
        load_sprite_tiles(args[0]);
        load_sprite_tile_map(args[0]);
        break;
    case 1:
        load_effect_sprites(args[0]);
        load_effect_tile_maps(args[0]);
        break;
    case 2:
        a = gWorld->slots[args[0]];
        b = gWorld->slots[args[1]];
        tmp = (s32)a->setup;
        a->setup = b->setup;
        b->setup = (struct PartSetup *)tmp;
        tmp = a->id;
        a->id = b->id;
        b->id = tmp;
        tmp = a->body.ofsX;
        a->body.ofsX = b->body.ofsX;
        b->body.ofsX = tmp;
        tmp = a->body.ofsY;
        a->body.ofsY = b->body.ofsY;
        b->body.ofsY = tmp;
        tmp = a->body.ofsZ;
        a->body.ofsZ = b->body.ofsZ;
        b->body.ofsZ = tmp;
        tmp = (u32)a->template;
        a->template = b->template;
        b->template = (struct PartTemplate *)tmp;
        spriteA = a->body.sprite;
        spriteB = b->body.sprite;
        a->body.sprite = spriteB;
        b->body.sprite = spriteA;
        activeA = spriteA->flags.bits.hidden;
        activeB = spriteB->flags.bits.hidden;
        if (activeA)
        {
            if (!activeB)
                sprite_set_action(&b->body, -1, -1, 0);
        }
        else if (activeB)
        {
            sprite_hide(spriteA);
        }
        if (activeB)
        {
            if (!activeA)
                sprite_set_action(&a->body, -1, -1, 0);
        }
        else if (activeA)
        {
            sprite_hide(spriteB);
        }
        pos = a->body.posX;
        a->body.posX = b->body.posX;
        b->body.posX = pos;
        pos = a->body.posY;
        a->body.posY = b->body.posY;
        b->body.posY = pos;
        pos = a->body.posZ;
        a->body.posZ = b->body.posZ;
        b->body.posZ = pos;
        break;
    case 3:
        obj = gWorld->slots[args[0]];
        obj->setup = gPartTemplates[args[1]].setup;
        obj->body.ofsX = obj->setup->ofsX;
        obj->body.ofsY = obj->setup->ofsY;
        obj->body.ofsZ = obj->setup->ofsZ;
        break;
    }
    return 1;
}

/* Slot cmd[0] gets the damage the thread's slot has got, shown as far from it as here. */
u32 cmd_own_pass_damage(struct BattleScript *script, struct BattleThread *thread, u32 *cmd)
{
    u8 srcIdx;
    struct ActorPart *dst;
    struct ActorPart *src;
    struct Actor *dstSprite;
    struct Actor *srcSprite;
    u16 v;
    s16 *field;

    if (script->state->curThread <= 6)
    {
        srcIdx = thread->slot;
    }
    else
    {
        srcIdx = script->state->curThread - 7;
    }
    dst = gWorld->slots[*cmd];
    dstSprite = &dst->body;
    src = gWorld->slots[srcIdx];
    srcSprite = &src->body;
    dst->body.attacker = src->body.attacker;
    v = src->body.jumpInit;
    dst->body.jumpInit = v;
    dst->body.damage = src->body.damage;
    field = &src->body.popupX;
    v = (dstSprite->baseX - srcSprite->baseX) / 0x100 + *field;
    dst->body.popupX = v;
    field = &src->body.popupY.start;
    v = (dstSprite->baseY - srcSprite->baseY) / 0x100 + *field;
    field = &dst->body.popupY.start;
    *field = v;
    field = &src->body.popupZ;
    v = (dstSprite->baseZ - srcSprite->baseZ) / 0x100 + *field;
    dst->body.popupZ = v;
    dst->body.attacker = NULL;
    return 1;
}

/* Arguments: 1 for up and down, the frames of the shake (its sign is dropped), how far it goes, the number
 * of swings. */
u32 cmd_battle_start_shake(struct BattleScript *script, void *unused, s32 *args)
{
    script->state->shakeCtrl.bits.vertical = *args++;
    if (*args < 0)
    {
        *args = -*args;
    }
    script->state->shake.timer = script->state->shake.period = args[0] / args[1];
    args++;
    script->state->shake.amplitude = *args++;
    script->state->shakeCtrl.bits.swings = *args;
    script->state->shakeCtrl.bits.stop = 2;
    return 1;
}

/* Scrolls the camera cmd[1] pixels in one of 8 directions (cmd[0]) at speed cmd[2]. With cmd[3] nothing else
 * happens in the thread meanwhile. */
u32 cmd_battle_scroll_in_direction(void *unused0, struct ScriptThread *thread, u32 *cmd)
{
    s32 sqrt512;
    s32 scaled;
    s32 diagonal;

    sqrt512 = SQRT(0x200);
    scaled = sqrt512 * cmd[1];
    diagonal = scaled / 0x20;
    gWorld->scrollDY = 0;
    gWorld->scrollDX = 0;
    switch (cmd[0])
    {
    case 0:
        gWorld->scrollDY = -cmd[1];
        break;
    case 1:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = -diagonal;
        break;
    case 2:
        gWorld->scrollDX = cmd[1];
        break;
    case 3:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = diagonal;
        break;
    case 4:
        gWorld->scrollDY = cmd[1];
        break;
    case 5:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = diagonal;
        break;
    case 6:
        gWorld->scrollDX = -cmd[1];
        break;
    case 7:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = -diagonal;
        break;
    }
    gWorld->scrollStartX = battle_map_camera_x(gWorld->battleMap);
    gWorld->scrollStartY = battle_map_camera_y(gWorld->battleMap);
    gWorld->scrollSpeed = (cmd[2] & 0x40) ? (cmd[2] & 0xF) : (cmd[2] << 4);
    gWorld->scrollProgress = 0;
    {
        register u16 *flags asm("r0") = &thread->flags;

        *flags |= cmd[3] ? (SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD) : SCRIPT_WAIT_SCROLL;
    }
    return 0;
}

/* Scrolls the camera by (cmd[0], -cmd[1]) pixels at speed cmd[2]. With cmd[3] nothing else happens in the
 * thread meanwhile. */
u32 cmd_battle_scroll(void *unused0, struct ScriptThread *thread, u32 *cmd)
{
    u32 *arg;

    gWorld->scrollStartX = battle_map_camera_x(gWorld->battleMap);
    gWorld->scrollStartY = battle_map_camera_y(gWorld->battleMap);
    arg = cmd;
    gWorld->scrollDX = *arg++;
    gWorld->scrollDY = *arg++;
    gWorld->scrollSpeed = (*arg & 0x40) ? (*arg & 0xF) : (*arg << 4);
    gWorld->scrollProgress = 0;
    {
        register u16 *flags asm("r0") = &thread->flags;

        *flags |= arg[1] ? (SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD) : SCRIPT_WAIT_SCROLL;
    }
    return 0;
}

/* cmd[0] bit 0 clear: the menu opens. Set: the screen fades to black (bit 1: white) and its palettes are
 * kept, or, when no bro is left and bit 2 is clear, the game is over. */
u32 cmd_open_menu_or_fade(void *unused0, void *unused1, u32 *cmd)
{
    u32 flags;
    s32 colour;
    struct PaletteFader *fader;

    flags = *cmd;
    if ((flags & 1) != 0)
    {
        if ((flags & 4) != 0 || gWorld->heroesLeft != 0)
        {
            MEM_COPY(BG_PALETTE(0), gWorkBuf->savedPalettes, 0x400);
            gWorld->turnFlags.bits.fadedOut = 1;
            fader = gWorld->fader;
            if ((*cmd & 2) != 0)
            {
                colour = 0x7FFF;
            }
            else
            {
                colour = 0;
            }
            palette_fade_start(fader, PALETTE_FADE_OUT, colour, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
        }
        else
        {
            game_over_start();
        }
    }
    else
    {
        gWorld->turnFlags.bits.menuOpen = 1;
    }
    return 1;
}

/* 0 forgets whom the bros attacked last, 1 ends the choice of a command and starts the action, 2 gives all
 * keys back. */
u32 cmd_battle_turn(void *unused0, void *unused1, s32 *cmd)
{
    s32 i;
    struct ActorPart *fig;

    switch (*cmd)
    {
    case 0:
        gWorld->lastTarget[0] = gWorld->lastTarget[1] = 0x80;
        break;
    case 1:
        command_ring_close(gWorld->commandRing);
        cursor_release();
        info_line_start_slide_out();
        hint_window_start_slide_out();
        sprite_set_action(&gWorld->active->body, 0, 0, 0);
        gWorld->command = 0xFF;
        for (i = 0; i < 2; i++)
        {
            fig = gWorld->heroes[i];
            if (fig != NULL && fig->hp != 0)
            {
                actor_walk_home(&fig->body);
            }
        }
        gWorld->stateTask.fn = turn_run_action;
        break;
    case 2:
        gWorld->blockedKeys = 0;
        gWorld->hitFlags.bits.blocksKeys = 0;
        break;
    }
    return 1;
}

/* Shows a text in a speech box beside slot data[1]. */
u32 cmd_slot_speech_box(struct BattleScript *script, struct TextLayer *unused1, void *unused2, u32 *data)
{
    s32 left;
    s32 top;
    s16 height;
    s16 tailX;
    u8 rows;
    u32 flags;

    slot_screen_pos(script, *&data[1], &left, &top, NULL);
    height = slot_actor(data[1])->ofsZ;
    tailX = left;
    rows = gTextBoxHeights[(u8)data[2]];
    flags = SPEECH_BOX_FLAGS(data[3]);
    SPEECH_BOX_FIT_ROWS(rows, flags);
    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        SPEECH_BOX_PICK_SIDE(top, rows, height, flags);
    }
    else if (flags & SPEECH_BOX_TAIL_SLANTED)
    {
        SPEECH_BOX_SLANT_TAIL(tailX, flags);
    }
    SPEECH_BOX_SHOW(script->bgText, data, left, top, tailX, rows, height, flags, 0xD8);
    return 1;
}

/* Shows emote args[1] at (args[3], args[4]) for args[5] frames (0xFF: as long as usual), with args[2] above
 * slot args[0]. */
u32 cmd_battle_show_emote(struct BattleScript *script, void *unused, s32 *args)
{
    s32 offsetX;
    s32 offsetY;
    u8 slot;

    offsetY = 0;
    offsetX = 0;
    if (args[2] != 0)
    {
        slot_screen_pos(script, *args, &offsetX, &offsetY, NULL);
        offsetY -= slot_actor(args[0])->ofsZ;
    }
    if (args[5] == 0xFF)
    {
        args[5] = gEmoteDurations[args[1]];
    }
    slot = battle_emote_show(script->emotes, args[0], args[1], args[2], args[3], args[4], args[5]);
    if (slot != 0x3F)
    {
        struct Emote *entry = &script->emotes->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        emote_place_inline(script->emotes, slot);
    }
    return 1;
}

/* Keeps the sprite, the action and the flip of a slot for slot_restore_anim. */
void slot_save_anim(void *unused0, s16 idx)
{
    struct Actor *obj;
    struct Sprite *sprite;
    obj = slot_actor(idx);
    sprite = obj->sprite;
    if (sprite != NULL)
    {
        obj->returnSprite = SPRITE_ID(sprite);
        obj->returnAction = obj->sprite->anim;
        if (idx <= 7)
            obj->mode.bits.savedFlip = gWorld->slots[idx]->attackFlags.bits.flip;
    }
}

void slot_restore_anim(void *unused0, s16 idx)
{
    struct Actor *obj;
    obj = slot_actor(idx);
    if (idx <= 7)
        gWorld->slots[idx]->attackFlags.bits.flip = obj->mode.bits.savedFlip;
    if (obj->sprite != NULL)
    {
        obj->sprite->oam.bits.flipX = obj->mode.bits.savedFlip;
        sprite_set_action(obj, obj->returnAction, obj->returnSprite, 0);
        obj->returnAction = 0;
        obj->returnSprite = 0;
    }
}

/* Goes to a frame of the slot's animation without losing its flip, depth and callback. */
void slot_set_frame(void *unused0, s16 idx, s32 recordArg)
{
    u16 record = recordArg;
    struct Actor *obj;
    struct Sprite *sprite;
    obj = slot_actor(idx);
    sprite = obj->sprite;
    if (sprite != NULL)
    {
        u8 flip = sprite->oam.bits.flipX;
        u16 savedE = sprite->depth;
        SpriteCallback callback = sprite->callback;
        s32 callbackArg = sprite->callbackArg;
        u8 bit29 = sprite->gfx.bits.callAlways;
        sprite_set_anim(sprite, sprite->anim, (s16)record, NULL, 0);
        sprite->oam.bits.flipX = flip;
        sprite->depth = savedE;
        sprite->callback = callback;
        sprite->callbackArg = callbackArg;
        sprite->gfx.bits.callAlways = bit29;
    }
}
