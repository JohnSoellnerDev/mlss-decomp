/* Pose-driven actor states for shots and drifts: contact checks, timers, and spawning of
 * effects and child projectiles. */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_flags77_byte.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/flags79_bit5.h"
#include "struct/spline_path.h"
#include "structs.h"
#include "actor/pose_steps.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "system/ram_routines.h"
#include "system/link_window.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

/* Once obj's animation has played out (pose flag 8): plays action 3 and sound 0x3A, and marks the
 * target position of the owner's part with effect 0xDCE when obj's dy is 0 (the fast shot of
 * map_obj_spawn_child), else 0xE1F (the slow one). Goes on to map_obj_spawn_child. */
void map_obj_place_owner_sprite(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        set_slot_value(0x3A, -1);
        if (obj->dy == 0)
        {
            effect_spawn_at(0xDCE, (obj->owner)->part->targetX / 0x100, (obj->owner)->part->targetY / 0x100,
                            (obj->owner)->part->targetH / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0xE1F, (obj->owner)->part->targetX / 0x100, (obj->owner)->part->targetY / 0x100,
                            (obj->owner)->part->targetH / 0x100, obj);
        }
        obj->state = (void (*)(struct Actor *))map_obj_spawn_child;
    }
}

/* Once obj's animation has played out (pose flag 8): plays action 4 with effect 0xE64 at obj's base
 * point and launches a child (0x4132, kind 2, facing like obj) left of it. The child flies along
 * the line from 0x20 px left of obj's base point (paramA4/A8) towards the target position of the
 * owner's part, fast (obj_drift_fast) when obj's dy is 0, else slow (obj_drift_slow), and settles
 * on contact (obj_query_part_settle). Sound 0x85 plays and obj goes on in
 * obj_pose_active_action5_then_spawn. */
void map_obj_spawn_child(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        effect_spawn_at(0xE64, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        // PoseBits6.bit6: the pose is mirrored
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4132, obj->baseX / 0x100 - 0x20, obj->baseY / 0x100 + 2,
                         obj->baseZ / 0x100 + 0x10, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 0x40);
        shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        shot->anim = (const u8 *)(s32)obj->anim;
        shot->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->handler5C = (void (*)(struct Actor *))(s32 (*)(struct Actor *))obj_query_part_settle;
        shot->handler60 = (void (*)(struct Actor *))(s32 (*)(struct Actor *))obj_query_part_settle;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        // the flight line: from (paramA4, paramA8) to (targetX, targetY)
        shot->paramA4 = obj->baseX - 0x2000;
        shot->paramA8 = obj->baseY;
        shot->targetX = (obj->owner)->part->targetX;
        shot->targetY = (obj->owner)->part->targetY;
        if (obj->dy == 0)
        {
            shot->state = (void (*)(struct Actor *))obj_drift_fast;
            shot->dx = 0x40;
        }
        else
        {
            shot->state = (void (*)(struct Actor *))obj_drift_slow;
            shot->dx = 2;
        }
        set_slot_value(0x85, -1);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action5_then_spawn;
    }
}

/* Once obj's animation has played out (pose flag 8): obj starts a charge. It plays action 6, joins the
 * active list with obj_query_part_start_motion as its contact handlers (on a hit it flies back to
 * (param9C, paramA0)) and spawns sprite 0x4131 at its base point, facing like obj. That sprite gets
 * obj's flags bits 5-6, link, owner and byte74, and is released once the part's valueBA is 0
 * (obj_part_ba_zero_finish). Sound 0x86 plays and obj slides left in obj_slide_step_then_wrap. */
void pose_steps_obj_pose_active_spawn_child(struct Actor *obj)
{
    struct Actor *effect;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->dh = 1;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler5C = (void (*)(struct Actor *))(s32 (*)(struct Actor *))obj_query_part_start_motion;
        obj->handler60 = (void (*)(struct Actor *))(s32 (*)(struct Actor *))obj_query_part_start_motion;
        obj->flags77.bits.unk77_5 = 1;
        // PoseBits6.bit6: the pose is mirrored
        effect = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4131, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100,
                           ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        ((struct Flags79Bit0 *)&effect->flags)->bit0 = 1;
        copy_flags77_bits(obj, effect);
        effect->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        effect->anim = (const u8 *)(s32)obj->anim;
        effect->owner = obj->owner;
        effect->drawGroup = obj->drawGroup;
        effect->state = (void (*)(struct Actor *))obj_part_ba_zero_finish;
        obj->timer = 0; /* counts frames between the trail effects of the slide */
        set_slot_value(0x86, -1); /* plays sound 0x86 */
        obj->state = (void (*)(struct Actor *))obj_slide_step_then_wrap;
    }
}

/* The charge started by pose_steps_obj_pose_active_spawn_child: obj slides left, speeding up by
 * 0x10 (dy set) or 0x13 a frame, along the line from (param9C, paramA0) toward (targetX, targetY),
 * leaving trail effect 0xE72 every 8 frames. Once it is off the left edge it leaves the active list,
 * reappears at the right (x = 272 px, y = paramA0) and slides back in obj_advance_x_until_param. */
void obj_slide_step_then_wrap(struct Actor *obj)
{
    s32 lineDX = obj->param9C - obj->targetX;
    s32 lineDY = obj->paramA0 - obj->targetY;

    if (obj->dy != 0)
    {
        *(u16 *)&obj->dx += 0x10;
    }
    else
    {
        *(u16 *)&obj->dx += 0x13;
    }
    obj->posX -= obj->dx;
    obj->posY = (obj->posX - obj->param9C) * lineDY / lineDX + obj->paramA0;
    {
        s32 frames = obj->timer;

        frames++;
        obj->timer = frames;
        if ((s16)frames > 7)
        {
            obj->timer = 0;
            effect_spawn_at(0xE72, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
    }
    if (obj->posX < -0x20)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->posX = 0x11000;
        obj->posY = obj->paramA0;
        obj->state = (void (*)(struct Actor *))obj_advance_x_until_param;
    }
}

/* The fast shot launched by map_obj_spawn_child: it flies left, speeding up by 0xC a frame, along
 * the line from (paramA4, paramA8) toward (targetX, targetY), leaving trail effect 0xE7A every 12
 * frames. Once it is more than 0x20 px off the left edge of the screen it is released. */
void obj_drift_fast(struct Actor *obj)
{
    s32 screen[3];
    s32 lineDX = obj->paramA4 - obj->targetX;
    s32 lineDY = obj->paramA8 - obj->targetY;

    *(u16 *)&obj->dx += 0xC;
    obj->posX -= obj->dx;
    obj->posY = (obj->posX - obj->paramA4) * lineDY / lineDX + obj->paramA8;
    /* position in pixels, made relative to the camera */
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posZ / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    {
        s32 frames = obj->timer;

        frames++;
        obj->timer = frames;
        if ((s16)frames > 0xB)
        {
            obj->timer = 0;
            effect_spawn_at(0xE7A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
    }
    if (screen[0] < -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* The slow shot launched by map_obj_spawn_child: like obj_drift_fast, but it speeds up by only 4 a
 * frame. It flies left along the line from (paramA4, paramA8) toward (targetX, targetY), leaving
 * trail effect 0xE7A every 12 frames, and is released once it is more than 0x20 px off the left edge
 * of the screen. */
void obj_drift_slow(struct Actor *obj)
{
    s32 screen[3];
    s32 lineDX = obj->paramA4 - obj->targetX;
    s32 lineDY = obj->paramA8 - obj->targetY;

    *(u16 *)&obj->dx += 4;
    obj->posX -= obj->dx;
    obj->posY = (obj->posX - obj->paramA4) * lineDY / lineDX + obj->paramA8;
    /* position in pixels, made relative to the camera */
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posZ / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    {
        s32 frames = obj->timer;

        frames++;
        obj->timer = frames;
        if ((s16)frames > 0xB)
        {
            obj->timer = 0;
            effect_spawn_at(0xE7A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
    }
    if (screen[0] < -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Runs the contact check for a shot. With no contact (0) it halves the sideways speed, stops the
   vertical speeds, switches the sprite to action 1 and hands the object over to obj_move_and_cull.
   Otherwise it passes query_contact's code back unchanged. */
s32 obj_query_part_settle(struct Actor *obj, struct Actor *other, u32 kind)
{
    s32 contact = query_contact(obj, other, kind);
    s32 result;

    if (contact == 0)
    {
        obj->dx = obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_move_and_cull;
        result = 0;
    }
    else
    {
        result = contact;
    }
    return result;
}

#define POSE_ANIM_DONE 0x08 /* ActorPose.flags: the current animation has finished */


/* Waits while query_contact reports a contact (returns it). Otherwise the object leaves its
   list and starts an absolute motion to its stored target (param9C/paramA0) at speed 0x300,
   with sprite action 7, and then runs obj_index_zero_reset_x. Returns 0. */
s32 obj_query_part_start_motion(struct Actor *obj)
{
    s32 found;

    found = query_contact(obj);
    if (found != 0)
        return found;
    obj_list_remove((struct SpriteObj *)obj);
    ((struct PoseBits6 *)&obj->sprite->mirror)->bit6 = 0;
    obj->targetX = obj->param9C;
    obj->targetY = obj->paramA0;
    ((struct Flags79Bit5 *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x300;
    obj->motionStart = found;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_index_zero_reset_x;
    return 0;
}

/* State step for the effect object: releases it once its part's valueBA counter has run down to 0. */
void obj_part_ba_zero_finish(struct Actor *obj)
{
    if (obj->part->body.dh == 0)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Slides obj left: dx (its leftward speed) grows by 0x10, or 0x13 when dy is 0, and posX moves by
 * dx each frame. Once posX passes param9C the object stops there, loses its dh, plays action 8 and
 * its state becomes obj_pose_active_callback_clear_link. */
void obj_advance_x_until_param(struct Actor *obj)
{
    if (obj->dy != 0)
    {
        *(u16 *)&obj->dx += 0x10;
    }
    else
    {
        *(u16 *)&obj->dx += 0x13;
    }
    obj->posX -= obj->dx;
    if (obj->posX < obj->param9C)
    {
        obj->dh = 0;
        obj->posX = obj->param9C;
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_callback_clear_link;
    }
}

/* Once the pose's animation has played out, plays action 5 and moves on to
 * pose_steps_obj_pose_active_spawn_child, which launches the child. */
void obj_pose_active_action5_then_spawn(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))pose_steps_obj_pose_active_spawn_child;
    }
}

/* Sets up a slow drift that follows the owner's part target, then waits for the ready action. Same as
   obj_setup_owner_target_drift, but with dy 1, which makes the object drift slowly (obj_drift_slow). */
s32 unknown_part_steps_08060620(struct Actor *obj)
{
    obj->dx = 0x100;
    obj->targetX = (obj->owner)->part->targetX;
    obj->targetY = (obj->owner)->part->targetY;
    obj->param9C = obj->posX;
    obj->paramA0 = obj->posY;
    obj->dy = 1;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action2_external;
    return 1;
}

/* Starts a drift toward the owner part's target: the object keeps its current position as its
   stored home (param9C / paramA0), moves at x speed 0x100 and no y speed, and then waits for the
   ready action 2 handler. Always returns 1. */
s32 obj_setup_owner_target_drift(struct Actor *obj)
{
    obj->dx = 0x100;
    obj->targetX = (obj->owner)->part->targetX;
    obj->targetY = (obj->owner)->part->targetY;
    obj->param9C = obj->posX;
    obj->paramA0 = obj->posY;
    obj->dy = 0;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action2_external;
    return 1;
}

/* Moves a flying object one frame: its height drops by 0x20 (gravity) and it is released once it is past
   the bottom edge (screen y above 0x110) or the left edge (screen x below -0x10). */
void obj_move_and_cull(struct Actor *obj)
{
    s32 sx;
    s32 sy;
    s32 sz;

    obj->posX = obj->baseX - obj->dx;
    obj->posZ = obj->baseZ - obj->dh;
    obj->dh += 0x20;
    sx = obj->posX / 0x100;
    sy = obj->posY / 0x100;
    sz = obj->posZ / 0x100;
    offset_three_words_camera(&sx, &sy, &sz, 0);
    if (sy > 0x110)
    {
        obj_release((struct PoolObj *)obj);
    }
    else if (sx < -0x10)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Object state after obj_query_part_start_motion has started its move: once the object is back at
   index 0, parks it at its target column (param9C): sets pose flag 0x40, zeroes dh, plays sprite
   action 8 and hands over to obj_pose_active_callback_clear_link. */
void obj_index_zero_reset_x(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        s32 poseBits = obj->sprite->mirror;

        poseBits |= 0x40;
        obj->sprite->mirror = poseBits;
        obj->dh = 0;
        obj->posX = obj->param9C;
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_callback_clear_link;
    }
}

/* Once the pose's animation has finished (POSE_ANIM_DONE), runs the object's on-arrive handler (handler68,
   if one is set) and clears its link. */
void obj_pose_active_callback_clear_link(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        void (*onArrive)(struct Actor *) = (void (*)(struct Actor *))obj->handler68;

        if (onArrive != 0)
        {
            onArrive(obj);
        }
        obj->anim = 0;
    }
}

/* Waits until the world is free (is_state_busy() is 0), then sets the sprite to action 2 and moves on to map_obj_place_owner_sprite. */
void obj_wait_ready_action2_external(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))map_obj_place_owner_sprite;
    }
}

/* Actor state: once the pose's flag 8 is set, moves towards a spot next to the owner's part chosen by the
 * mode in param9C (0: 0x18 px ahead, 1: 0x40 px ahead, 2: at its x one row further), plays sound 0x5C and
 * continues with the state for that mode. */
void obj_pose_active_choose_motion(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        struct ActorPart *ownerPart;
        s32 mode;
        void (*nextState)(struct Actor *);

        switch (obj->param9C)
        {
        case 0:
            obj->targetX = (ownerPart = (obj->owner)->part)->targetX + 0x1800;
            obj->targetY = ownerPart->targetY - 2;
            obj->targetZ = ownerPart->targetH;
            break;
        case 1:
            obj->targetX = (ownerPart = (obj->owner)->part)->targetX + 0x4000;
            obj->targetY = ownerPart->targetY - 2;
            obj->targetZ = ownerPart->targetH;
            break;
        case 2:
            obj->targetX = (ownerPart = (obj->owner)->part)->targetX;
            obj->targetY = ownerPart->targetY + 2;
            obj->targetZ = ownerPart->targetH;
            break;
        }
        ((struct Flags79Bit5 *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        mode = obj->param9C;
        if (mode == 0)
        {
            set_slot_value(0x5C, -1);
            nextState = obj_index_zero_setup_action4;
        }
        else if (mode == 1)
        {
            set_slot_value(0x5C, -1);
            nextState = obj_index_zero_slot_action4_b;
        }
        else
        {
            set_slot_value(0x5C, -1);
            nextState = obj_index_zero_slot_action4;
        }
        obj->state = (void (*)(struct Actor *))nextState;
    }
}

/* Actor state: once the pose's flag 8 (animation done) is set, plays action 0xB and fires a projectile
 * (type 0x410E) 16 px left of and 8 px above its base. The projectile flies left from
 * obj_pose_active_action1_timer8, shares the actor's link, owner and byte74, and bursts with effect
 * 0x1118 on a hit or 0x110F when it finds no contact. Plays sound 0x114, then aims with
 * obj_pose_active_aim_part_action3. */
void obj_pose_active_spawn_child_b(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x410E, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100,
                         obj->baseZ / 0x100 + 8, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        obj->child = shot;
        ((struct Flags79Bit0 *)&shot->flags)->bit0 = 1;
        copy_flags77_bits(obj, shot);
        shot->state = (void (*)(struct Actor *))obj_pose_active_action1_timer8;
        shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        shot->anim = (const u8 *)(s32)obj->anim;
        shot->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->handler58 = (void (*))obj_place_sprite_1118_and_finish;
        shot->handler5C = (void (*))obj_query_part_place_and_finish;
        shot->drawGroup = obj->drawGroup;
        set_slot_value(0x114, -1);
        obj->state = (void (*)(struct Actor *))obj_pose_active_aim_part_action3;
    }
}

/* Handler of a shot in flight (handler5C): while query_contact finds something, returns the contact. Once it
 * finds none, plays the miss effect (0x110F) at the shot's base and releases it, returning 0. */
s32 obj_query_part_place_and_finish(struct Actor *obj)
{
    s32 contact = query_contact(obj);
    s32 ret;

    if (contact == 0)
    {
        effect_spawn_at(0x110F, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release((struct PoolObj *)obj);
        ret = 0;
    }
    else
    {
        ret = contact;
    }
    return ret;
}

/* Shot handler: links the partner with mode 0xFF, spawns effect 0x1118 at the object's
   position (base position in whole pixels), then releases the object. Returns 0. */
s32 obj_place_sprite_1118_and_finish(struct Actor *obj, struct PartnerObj *partner)
{
    partner_link_update((struct PartnerObj *)obj, partner, 0xFF);
    effect_spawn_at(0x1118, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
    return 0;
}

/* Moves the object 0x166 units left each frame. When its pose has flag 8 set, the object switches to
   action 1 with a timer of 8 and to obj_pos_x_dec_then_cull, which keeps moving it left until it
   is off the screen and releases it. */
void obj_pose_active_action1_timer8(struct Actor *obj)
{
    obj->posX -= 0x166;
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_pos_x_dec_then_cull;
    }
}

/* For the object in index slot 0: stop song 0x5C, switch to sprite action 4 and move on to obj_pose_active_action0c_timer8. */
void obj_index_zero_slot_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x5C);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action0c_timer8;
    }
}

/* Runs for the object in slot 0: stops song 0x5C, sets sprite action 4 and moves on to obj_pose_active_action8. */
void obj_index_zero_slot_action4_b(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x5C);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action8;
    }
}

/* Aim step of an active pose, run when the pose's flag 0x8 is set: the object takes the
   aim target from its part, switches to sprite action 3 and starts a motion at speed 0x180
   towards it. The state then moves on to pose_steps_obj_index_zero_action4. */
void obj_pose_active_aim_part_action3(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        ((struct Flags79Bit5 *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))pose_steps_obj_index_zero_action4;
    }
}

/* Setup step for an object at index 0: stops song 0x5C, puts the object on the default list, makes
 * obj_query_link_slot_wait its handler, switches to sprite action 4 and moves on to
 * obj_pose_active_action5. Other objects are left alone. */
void obj_index_zero_setup_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x5C);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler60 = (void (*))obj_query_link_slot_wait;
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action5;
    }
}

/* Returns the object's link slot. When none is free (slot 0), the object clears its index,
   switches to action 1 and waits 30 frames before going idle; it returns 0 then. */
s32 obj_query_link_slot_wait(struct Actor *obj)
{
    s32 slot = lookup_link_slot(obj);
    s32 result;

    if (slot == 0)
    {
        obj->motionLeft = slot;
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->timer = 0x1E;
        obj->state = (void (*)(struct Actor *))obj_timer_down_then_idle;
        result = 0;
    }
    else
    {
        result = slot;
    }
    return result;
}

/* Step handler: sets the object's param9C mode to 2 and switches it to the ready-wait state
 * (pose_steps_obj_wait_ready_action2_b). Returns 1 (step done). Its siblings use modes 1 and 0. */
s32 unknown_part_steps_08060bd8(struct Actor *obj)
{
    obj->param9C = 2;
    obj->state = (void (*)(struct Actor *))pose_steps_obj_wait_ready_action2_b;
    return 1;
}

/* Puts the object into wait mode 1 (param9C = 1) and hands it to pose_steps_obj_wait_ready_action2_b. Returns 1. */
s32 pose_steps_obj_wait_mode1(struct Actor *obj)
{
    obj->param9C = 1;
    obj->state = (void (*)(struct Actor *))pose_steps_obj_wait_ready_action2_b;
    return 1;
}

/* Step handler: sets the object's param9C wait mode to 0 and switches it to the ready-wait state
 * (pose_steps_obj_wait_ready_action2_b). Returns 1 (step done). */
s32 pose_steps_obj_wait_mode0(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = (void (*)(struct Actor *))pose_steps_obj_wait_ready_action2_b;
    return 1;
}

/* Moves the object left by 0x166 (posX is 8.8 fixed point, so x >> 8 is whole pixels) and
 * releases it once it is 32 pixels past the left edge. */
void obj_pos_x_dec_then_cull(struct Actor *obj)
{
    s32 oldX = obj->posX;
    s32 x = obj->posX = oldX + -0x166;

    if (x < 0)
        x = oldX - 0x67;
    if ((x >> 8) <= -0x20)
        obj_release((struct PoolObj *)obj);
}

/* The effect object most recently started by effect_from_table_obj (kept by the pose and jump states). */

/* Pose-active step: once the pose's flag bit 8 is set, switches the sprite to action 0xC, starts an
   8-frame timer and hands the object over to pose_steps_obj_pose_active_timer_action_d. */
void obj_pose_active_action0c_timer8(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))pose_steps_obj_pose_active_timer_action_d;
    }
}

/* Pose-active step: once the pose's flag bit 8 is set, switches the sprite to action 8 and
   hands the object over to obj_pose_active_timer4_action9. */
void obj_pose_active_action8(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_timer4_action9;
    }
}

/* Pose-steps state: for the object with index 0, plays sprite action 4 and hands the object over to
 * obj_pose_active_action0_clear. Other indices do nothing. */
void pose_steps_obj_index_zero_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action0_clear;
    }
}

/* While the object's pose has flag 8 set, plays sprite action 5 and moves it on to the action 6 timer state. */
void obj_pose_active_action5(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action6_timer1;
    }
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) on the
 * object and moves its state on to obj_pose_active_choose_motion. */
void pose_steps_obj_wait_ready_action2_b(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_choose_motion;
    }
}

/* Counts the object's timer down one frame. Once it reaches zero, the object goes back to
 * wait_for_index. */
void obj_timer_down_then_idle(struct Actor *obj)
{
    s32 frames = obj->timer;

    frames--;
    obj->timer = frames;
    if ((s16)frames <= 0)
    {
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Counts down the object's timer while its pose is active. When it runs out, the object plays
 * sound 0x83, does action 0xD and moves on to obj_pose_active_action2. */
void pose_steps_obj_pose_active_timer_action_d(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
            set_slot_value(0x83, -1);
            obj->state = (void (*)(struct Actor *))obj_pose_active_action2;
        }
    }
}

/* While the pose's flag bit 3 is set, sets the timer to 4, plays action 9 and effect 0x10F5 at the
 * object's base position, and switches to obj_pose_active_timer_action_a. */
void obj_pose_active_timer4_action9(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer = 4;
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        effect_spawn_at(0x10F5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_pose_active_timer_action_a;
    }
}

/* When the pose's flags have 0x08 set, puts the sprite into action 0 and clears the object's state. */
void obj_pose_active_action0_clear(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Pose-active step: once the pose's flag bit 8 is set, switches the sprite to action 2 and hands
 * the object over to obj_pose_active_aim_part_action3. */
void obj_pose_active_action2(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_aim_part_action3;
    }
}

/* While the pose's flag 8 is set, plays action 6 and arms a 1-frame timer; the next state is
 * obj_pose_active_timer_action7_effect. */
void obj_pose_active_action6_timer1(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->timer = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_active_timer_action7_effect;
    }
}

/* While the pose's active flag (bit 3) is set, counts the object's timer down; when it runs out,
 * plays the spawn action, spawns effect 0x1107 at the object and moves on to obj_pose_active_spawn_child_b. */
void obj_pose_active_timer_action_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
            effect_spawn_at(0x1107, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            obj->state = (void (*)(struct Actor *))obj_pose_active_spawn_child_b;
        }
    }
}

/* While the pose's active flag (bit 3) is set, counts the object's timer down; when it runs out,
 * plays action 7, starts effect 0x1428 (kept in gEffectFollower), waits on the link slot, clears
 * slot 0x83 and moves on to obj_pose_active_action2. */
void obj_pose_active_timer_action7_effect(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            gEffectFollower = effect_from_table_obj(obj, 0x1428);
            obj->handler60 = (void (*))obj_query_link_slot_wait;
            set_slot_value(0x83, -1);
            obj->state = (void (*)(struct Actor *))obj_pose_active_action2;
        }
    }
}

/* Once no state is busy: joins the object list, plays sound 0xD8 and jumps (action 5, dust effect
 * 0x120A) to the owner's target X/Y at its own target height. The jump takes one frame per 2 px of
 * distance and peaks 16 px up (0x1000) halfway; obj_arc_step_timer flies it. */
void obj_wait_ready_setup_motion(struct Actor *obj)
{
    s32 busy = is_state_busy();

    if (busy == 0)
    {
        s32 distX;
        s32 distY;
        s32 dist;
        s32 frames;
        s32 curve;
        struct Actor *owner;

        obj_list_push_default((struct SpriteObj *)obj);
        set_slot_value(0xD8, -1);
        owner = obj->owner;
        obj->targetX = owner->part->targetX;
        obj->targetY = owner->part->targetY;
        obj->targetZ = obj->part->targetH;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        obj->dh = obj->baseZ / 0x100;
        distX = obj->targetX - obj->baseX;
        distY = obj->targetY - obj->baseY;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distX * distX + distY * distY);
        if (dist < 0)
        {
            dist += 0x1FF;
        }
        frames = dist >> 9;
        curve = 0x1000 / ((frames / 2) * (frames / 2));
        if (curve == 1)
        {
            curve = 2;
        }
        obj->param9C = -curve;
        obj->paramA0 = frames;
        obj->paramA4 = distX;
        obj->paramA8 = distY;
        obj->timer = busy;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        effect_spawn_at(0x120A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_arc_step_timer;
    }
}

/* One frame of a jump along an arc: x and y go linearly from the start point by (paramA4,
 * paramA8) over paramA0 frames, the height follows a parabola around its middle frame. When the
 * arc is over it plays sound 0xD8, lands (action 6, effect 0x120A at the base point) and waits 18
 * frames in obj_timer_down_action7_then_idle. */
void obj_arc_step_timer(struct Actor *obj)
{
    s32 hOffset = 0x1000;
    s32 fromMiddle;
    s32 fromMiddleSq;

    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromMiddle = (s16)obj->timer - obj->paramA0 / 2;
    fromMiddleSq = fromMiddle * fromMiddle;
    obj->posZ = obj->param9C * fromMiddleSq + ((s16)obj->dh * 0x100 + hOffset);
    obj->timer++;
    if ((s16)obj->timer > obj->paramA0)
    {
        set_slot_value(0xD8, -1);
        obj->timer = 18;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        effect_spawn_at(0x120A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_timer_down_action7_then_idle;
    }
}

/* gUnk_03000E18: the anim record the build path is played from (gBuildAnimRecord). */
extern struct SplinePath *gUnk_03000E18;
/* gUnk_03000E28: the path's 5 points as (x, y) pixel pairs (gBuildAnimPoints). */
extern s16 gUnk_03000E28[][2];
extern const s16 gAnimOffsetTable[][4][2];
extern const u8 gHeapTagAnimRecord[];
/* Runs when the object's build timer runs out: sets up the 5-point path (its own base point, then four points
 * around its owner's target, offset by gAnimOffsetTable) in gUnk_03000E28, starts it on a new anim record in
 * gUnk_03000E18, and switches the object to polling that record. */
void obj_timer_end_build_anim_record(struct Actor *obj)
{
    s32 i;

    if ((s16)--obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->paramA4 = 0;
        set_slot_value(0xD8, -1);
        gUnk_03000E18 = clear_anim_record(heap_alloc2(0x10, 0, gHeapTagAnimRecord, 0));
        gUnk_03000E28[0][0] = obj->baseX / 0x100;
        gUnk_03000E28[0][1] = obj->baseY / 0x100;
        for (i = 1; i <= 4; i++)
        {
            gUnk_03000E28[i][0] = (obj->owner)->part->targetX / 0x100 + gAnimOffsetTable[obj->paramA8][i - 1][0];
            gUnk_03000E28[i][1] = (obj->owner)->part->targetY / 0x100 + gAnimOffsetTable[obj->paramA8][i - 1][1];
        }
        init_anim_record(gUnk_03000E18, gUnk_03000E28, 5, 0x100);
        obj->state = (void (*)(struct Actor *))obj_poll_anim_buffer;
    }
}

extern s32 gUnk_03000E1C;
extern s32 gUnk_03000E20;

/* State after obj_index_zero_action5_timer2: once the current animation has ended (pose flag 8) and
 * the timer runs out, plays action 6 and sound 0x11D and swoops at 3 px a frame toward the owner's
 * part's target, 16 pixels below the height saved in dh (dh then keeps the height it starts from).
 * Goes on to obj_index_zero_set_motion. */
void obj_timer_expired_set_motion(struct Actor *obj)
{
    s32 timer;
    s32 flags;

    if (obj->sprite->flags.byte & 8)
    {
        timer = obj->timer;
        timer--;
        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            obj->targetX = (obj->owner)->part->targetX;
            obj->targetY = (obj->owner)->part->targetY;
            obj->targetZ = (obj->dh - 0x10) << 8;
            obj->dh = obj->posZ / 0x100;
            flags = obj->flags;
            flags |= 0x20;
            obj->flags = flags;
            obj->motionSpeed = 0x300;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct Actor *))obj_index_zero_set_motion;
            set_slot_value(0x11D, -1); /* plays sound 0x11D */
        }
    }
}

/* For the first object in its chain (index 0): plays action 7, moves the target to the owner's part
   target (height from dh), sets flag 0x20, starts a motion at speed 0x100, and hands over to
   obj_index_zero_set_motion_b. */
void obj_index_zero_set_motion(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    s32 flags;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->dh << 8;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x100;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_set_motion_b;
    }
}

/* Moves the object one frame along its spline path (the anim record in gUnk_03000E18, see poll_spline_path) and
 * copies the path's current position (gUnk_03000E1C / gUnk_03000E20) to the object. When the path has ended, the
 * record is freed and the object switches to obj_index_zero_action5_timer2. */
void obj_poll_anim_buffer(struct Actor *obj)
{
    u8 running = poll_spline_path(gUnk_03000E18, &gUnk_03000E1C, &gUnk_03000E20);

    if (running == 1)
    {
        obj->posX = gUnk_03000E1C;
        obj->posY = gUnk_03000E20;
    }
    else
    {
        obj->posX = gUnk_03000E1C;
        obj->posY = gUnk_03000E20;
        heap_free_b(gUnk_03000E18);
        obj->state = (void (*)(struct Actor *))obj_index_zero_action5_timer2;
    }
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 7 and goes back to wait_for_index. */
void obj_timer_down_action7_then_idle(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Picks offset row 2 for the object (paramA8, an index into the offset tables) and moves on to
 * obj_wait_ready_setup_offsets. Returns 1 (done). Its sibling sub_08061438 picks row 1. */
s32 unknown_code_08061424(struct Actor *obj)
{
    obj->paramA8 = 2;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_offsets;
    return 1;
}

/* Sets the object's offset row to 1 (paramA8, an index into the offset tables) and moves on to
 * obj_wait_ready_setup_offsets. Returns 1 (done). */
s32 sub_08061438(struct Actor *obj)
{
    obj->paramA8 = 1;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_offsets;
    return 1;
}

/* Picks a random offset row for the object (paramA8, 0-2, as an index into the offset tables) and
 * moves on to obj_wait_ready_setup_offsets. Returns 1 (done). */
s32 obj_choose_random_param_a8(struct Actor *obj)
{
    obj->paramA8 = rand_below(3, mt19937_next());
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_offsets;
    return 1;
}

/* Part step: hands the object to obj_wait_ready_setup_motion and reports the step done (1). */
s32 unknown_part_steps_08061474(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_motion;
    return 1;
}

/* For the object with index 0: play action 8, set its target from dx/dy/dh (8.8 fixed point), set
 * flags bit 0x20, start a motion at speed 0x200 and move on to obj_index_zero_action9_then_idle. */
void obj_index_zero_set_motion_b(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    s32 flags;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->targetX = obj->dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetZ = obj->dh << 8;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x200;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_action9_then_idle;
    }
}

/* For the object with index 0 only: starts action 5, sets a 2-frame timer and moves on to
   obj_timer_expired_set_motion. */
void obj_index_zero_action5_timer2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->timer = 2;
        obj->state = (void (*)(struct Actor *))obj_timer_expired_set_motion;
    }
}

/* Once the world is free (is_state_busy() is 0), puts the actor on the default list, makes the
   slot lookup its handler, converts its 8.8 position to whole pixels (dh/dx/dy), starts sprite
   action 2 and waits in the pose-placement state. */
void obj_wait_ready_setup_offsets(struct Actor *obj)
{
    if (!is_state_busy())
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler60 = (void (*))obj_lookup_slot_free_heap_then_wait;
        obj->dh = obj->posZ / 0x100;
        obj->dx = obj->posX / 0x100;
        obj->dy = obj->posY / 0x100;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action3_place;
    }
}

/* Looks up the object's slot. If it has one, returns it. Otherwise frees the anim record
   (gUnk_03000E18), resolves the contact with the owner, and starts the timer that waits for the next try. */
s32 obj_lookup_slot_free_heap_then_wait(struct Actor *obj, struct Actor *partner)
{
    u32 found;
    struct Actor *owner;

    found = lookup_slot(obj, partner);
    if (found != 0)
    {
        return found;
    }
    heap_free_b(gUnk_03000E18);
    owner = obj->owner;
    resolve_contact_action((struct PartnerObj *)owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                           (owner->part->slot != -1) ? 0x13 : 0x12);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 0x20;
    obj->state = (void (*)(struct Actor *))obj_timer_down_action4_then_idle;
    return 0;
}

/* Pose-steps state: for the object with index 0, plays sprite action 9 and goes back to wait_for_index
 * (idle until the index reaches zero). Other indices do nothing. */
void obj_index_zero_action9_then_idle(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* When the actor's pose has flag 8 set, plays action 3, spawns effect 0x124C at the actor's
   position, sets its target height to its base height and hands over to actor_pose_steps. */
void obj_pose_active_action3_place(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        effect_spawn_at(0x124C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->targetZ = obj->baseZ;
        obj->state = (void (*)(struct Actor *))actor_pose_steps;
    }
}

/* Counts the object's timer down one frame. When it runs out, plays action 4 and waits for its index. */
void obj_timer_down_action4_then_idle(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Clears the actor's timer and hands it on to obj_timer_end_build_anim_record. obj_pose_active_action3_place
 * sets this state once the placement effect is spawned. */
void actor_pose_steps(struct Actor *obj)
{
    obj->timer = 0;
    obj->state = (void (*)(struct Actor *))obj_timer_end_build_anim_record;
}
