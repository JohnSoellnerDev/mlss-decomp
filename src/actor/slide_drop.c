/* Slide-and-drop actors: slides, hops to the ground, scroll-outs and countdown starts for the
 * jump sequence. */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "actor/slide_drop.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_inline.h"
#include "actor/actor_motion.h"
#include "effect/particle_points.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "globals.h"

// Once the state isn't busy: spawns a 0x412B child at x = 0x100 px, 2 px below and above the
// object, that slides left (actor_slide_left_to_target) until it is 0x22 px right of the object,
// then sets slot 0x81 (both turn.side branches do the same) and waits for the child
// (obj_wait_child_then_place).
void obj_spawn_child_412b(struct Actor *obj)
{
    struct Actor *child;

    if (is_state_busy() == 0)
    {
        child = obj_spawn(obj->part, 0x412B, 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100 + 2,
                          obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags.bits.noShadow = 1;
        pass_hit_flags(child, obj);
        child->handler68 = on_arrive;
        child->attack = obj->attack;
        child->owner = obj->owner;
        child->drawGroup = obj->drawGroup;
        child->targetX = obj->baseX + 0x2200;
        child->timer = 0;
        child->state = actor_slide_left_to_target;
        if (obj->work.turn.side == 0)
        {
            set_slot_value(0x81, -1);
        }
        else
        {
            set_slot_value(0x81, -1);
        }
        obj->state = obj_wait_child_then_place;
    }
}

/* State: once the child's timer is set, stops song 0x81, plays action 2 and parks the child off
 * screen (x = 0x100 px). Remembers its base position (px) in dx/dy and moves, at speed 0x166 and
 * at its base height, to 0x30-0x5F px (random) right of the owner's part target. Plays sound
 * 0x11B and waits in actor_announce_then_act. Both variants (turn.side) do the same. */
void obj_wait_child_then_place(struct Actor *obj)
{
    if (obj->child->timer != 0)
    {
        if (obj->work.turn.side == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        sprite_set_action(obj, 2, 0, 0);
        obj->child->posX = 0x10000;
        obj->u.dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        {
            obj->targetX = obj->owner->part->homeX + (((mt19937_next() % 0x30) + 0x30) << 8);
            obj->targetY = obj->owner->part->homeY;
        }
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x166;
        obj->motionStart = 0;
        start_motion(obj);
        if (obj->work.turn.side == 0)
            set_slot_value(0x11B, -1);
        else
            set_slot_value(0x11B, -1);
        obj->state = actor_announce_then_act;
    }
}

/* State: counts frames in timer and plays sound 0x63 at frame 30 (variant 0) or 10 (variant 1,
 * turn.side). Once the pose has finished (flag 8): stops song 0x11B, starts action 3 (variant 0, one
 * pass) or action 6 (variant 1, 3 passes, counted down in timer), places the child 0x22 px right of
 * the base and goes on with actor_timed_restart. */
void obj_timer_wave_state(struct Actor *obj)
{
    obj->timer++;
    if (obj->work.turn.side == 0)
    {
        if (obj->timer == 30)
            set_slot_value(0x63, -1);
    }
    else
    {
        if (obj->timer == 10)
            set_slot_value(0x63, -1);
    }
    if (obj->sprite->flags.bits.animDone)
    {
        s32 variant;

        if (obj->work.turn.side == 0)
            sound_stop_song(0x11B);
        else
            sound_stop_song(0x11B);
        variant = obj->work.turn.side;
        if (variant == 0)
        {
            sprite_set_action(obj, 3, 0, 0);
            obj->timer = variant;
        }
        else
        {
            sprite_set_action(obj, 6, 0, 0);
            obj->timer = 3;
        }
        obj->child->posX = obj->baseX + (0x22 << 8);
        obj->child->posY = obj->baseY;
        obj->state = actor_timed_restart;
    }
}

/*
 * State: once the pose has finished (flag 8), play the attack for the
 * actor's variant (turn.side): spawn its effect at the base and a projectile
 * 0x17 px left, 1 px down and 0x10 up, linked after obj's child, that slides
 * left (variant 0: action 5, effect 0x1C73, object 0x412C, slot 0x85) or
 * drops left (variant 1: action 8, effect 0x1C7A, object 0x412D, slot 0x86).
 * Then wait for the child before moving.
 */
void actor_start_pair(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            effect_spawn_at(0x1C73, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
            shot = obj_spawn(obj->part, 0x412C, obj->baseX / 256 - 0x17, obj->baseY / 256 + 1,
                             obj->baseZ / 256 + 0x10, obj->sprite->oam.bits.flipX, 1);
            obj->child->child = shot;
            shot->flags78.bits.shadow = 1;
            pass_hit_flags(shot, obj);
            shot->handler68 = on_arrive;
            shot->attack = obj->attack;
            shot->owner = obj->owner;
            shot->drawGroup = obj->drawGroup;
            obj_list_push_default(shot);
            shot->state = sprite_slide_left;
            set_slot_value(0x85, -1);
        }
        else
        {
            sprite_set_action(obj, 8, 0, 0);
            effect_spawn_at(0x1C7A, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
            shot = obj_spawn(obj->part, 0x412D, obj->baseX / 256 - 0x17, obj->baseY / 256 + 1,
                             obj->baseZ / 256 + 0x10, obj->sprite->oam.bits.flipX, 1);
            obj->child->child = shot;
            shot->flags78.bits.shadow = 1;
            pass_hit_flags(shot, obj);
            shot->handler68 = on_arrive;
            shot->attack = obj->attack;
            shot->owner = obj->owner;
            shot->drawGroup = obj->drawGroup;
            obj_list_push_default(shot);
            shot->state = sprite_drop_left;
            set_slot_value(0x86, -1);
        }
        obj->state = actor_wait_child_then_move;
    }
}

/* Moves the sprite left (0x133 per frame) while its height falls by 0x100 per frame down to 0x800, where it
 * switches to action 1. The object is released once it is 32 pixels past the left edge. */
void sprite_drop_left(struct Actor *obj)
{
    s32 height;

    obj->posX += -0x133;
    height = obj->posZ;
    if (height > 0x800)
    {
        height += -0x100;
        obj->posZ = height;
        if (height <= 0x800)
        {
            obj->posZ = 0x800;
            sprite_set_action(obj, 1, 0, 0);
        }
    }
    if (obj->posX / 0x100 <= -0x20)
        obj_release(obj);
}

/* Moves the sprite 0x233 (8.8 fixed point) to the left each frame, and releases it once its
   whole-pixel X is 32 or more pixels past the left edge. */
void sprite_slide_left(struct Actor *obj)
{
    s32 x = obj->posX + -0x233;

    obj->posX = x;
    if (x / 0x100 <= -0x20)
        obj_release(obj);
}

/* While the timer is 0, slides the object left by 0x200 a frame (posX is 8.8 fixed point). Once its
 * x is at or left of targetX, the timer is set to 1 and the slide stops. */
void actor_slide_left_to_target(struct Actor *obj)
{
    if (obj->timer == 0)
    {
        s32 newX = obj->posX + -0x200;

        obj->posX = newX;
        if (obj->targetX >= newX)
            obj->timer = 1;
    }
}

/* Waits until the child has no child of its own, then resets the child's x, aims the actor at its
 * start point (dx, dy, baseH, in 8.8 fixed point) and starts the motion; then waits for the part to finish. */
void actor_wait_child_then_move(struct Actor *obj)
{
    u32 grandchild = (u32)obj->child->child;

    if (grandchild == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->child->posX = 0x10000;
        obj->targetX = obj->u.dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x166;
        obj->motionStart = grandchild;
        start_motion(obj);
        obj->state = actor_setup_part_wait;
    }
}

/* Once the pose's animation is done (pose flags bit 3), counts the timer down. When it runs out,
   plays sprite action 4 (or 7 when turn.side is set) and goes on to actor_start_pair. */
void actor_timed_restart(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if ((--obj->timer << 16) <= 0)
        {
            if (obj->work.turn.side == 0)
                sprite_set_action(obj, 4, 0, 0);
            else
                sprite_set_action(obj, 7, 0, 0);
            obj->state = actor_start_pair;
        }
    }
}

/* For the object at index 0: stops song 0x11B, starts action 0xB or 0xE depending on turn.side (0 picks
 * 0xB), and switches to actor_begin_action_c_or_f. */
void actor_announce_then_act(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.turn.side == 0)
            sound_stop_song(0x11B);
        else
            sound_stop_song(0x11B);
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 0xB, 0, 0);
        else
            sprite_set_action(obj, 0xE, 0, 0);
        obj->state = actor_begin_action_c_or_f;
    }
}

/* Mode 1 init: sets the turn.side flag (obj_spawn_child_412b checks it to pick the
 * set_slot_value branch) and hands the actor over to obj_spawn_child_412b. Returns 1 (done). */
u32 actor_init_mode1(struct Actor *obj)
{
    obj->work.turn.side = 1;
    obj->state = obj_spawn_child_412b;
    return 1;
}

/* Mode 0 init: clears the turn.side flag, and if no vars[0] mode is set yet, starts mode 2 with a 0x30
 * countdown in vars[1]. Then hands the actor over to obj_spawn_child_412b. Returns 1 (done). */
u32 actor_init_mode0(struct Actor *obj)
{
    obj->work.turn.side = 0;
    if (obj->work.vars[0] == 0)
    {
        obj->work.vars[0] = 2;
        obj->work.vars[1] = 0x30;
    }
    obj->state = obj_spawn_child_412b;
    return 1;
}

// First-part setup: plays action 0, puts the child 0x2200 right of the base position (same y)
// with part_drift_right as its state, then clears this object's state. Only runs for index 0.
void actor_setup_part_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->child->posX = obj->baseX + 0x2200;
        obj->child->posY = obj->baseY;
        obj->child->state = part_drift_right;
        obj->state = NULL;
    }
}

/* When the actor's pose has flag 0x8 set, starts its action: action 0xC when turn.side (the jump's
 * distance in Y) is 0, else action 0xF. The timer is set to 1 and the next state waits for it. */
void actor_begin_action_c_or_f(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 0xC, 0, 0);
            obj->timer = 1;
        }
        else
        {
            sprite_set_action(obj, 0xF, 0, 0);
            obj->timer = 1;
        }
        obj->state = actor_wait_then_action_d;
    }
}

/* Drifts the actor 2 pixels right (posX is 8.8 fixed point) and releases it once its pixel x goes past
 * 0xFF. */
void part_drift_right(struct Actor *obj)
{
    s32 newX = obj->posX + 0x200;

    obj->posX = newX;
    if (newX / 0x100 > 0xFF)
        obj_release(obj);
}

/* While the pose's flag 8 is set, counts the actor's timer down. When it runs out, plays action 0xD (or
 * 0x10 if turn.side is set) and moves to obj_timer_wave_state. */
void actor_wait_then_action_d(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if ((--obj->timer << 16) <= 0)
        {
            if (obj->work.turn.side == 0)
                sprite_set_action(obj, 0xD, 0, 0);
            else
                sprite_set_action(obj, 0x10, 0, 0);
            obj->state = obj_timer_wave_state;
            obj->timer = 0;
        }
    }
}

/* Variant 0 (turn.side == 0) hops: targetH is its vertical speed here (0x300 from
   actor_wait_ready_then_jump, less 0x80 a frame) until it lands at height 0; variant 1 just waits
   for its animation to end. Then it plays action 3, starts a move (speed 0x199) to 0x40 px right of
   its owner's part target, plays sound slot 0x81 and goes on in actor_start_countdown. */
void actor_drop_to_ground(struct Actor *obj)
{
    s32 variant = obj->work.turn.side;

    if (variant != 0)
    {
        if (!obj->sprite->flags.bits.animDone)
            return;
    }
    else
    {
        obj->posZ += obj->targetZ;
        obj->targetZ -= 0x80;
        if (obj->posZ > 0)
            return;
        obj->posZ = variant;
    }
    sprite_set_action(obj, 3, 0, 0);
    obj->targetX = obj->owner->part->homeX + 0x4000;
    obj->targetY = obj->owner->part->homeY;
    obj->targetZ = obj->posZ;
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = 0x199;
    obj->motionStart = 0;
    start_motion(obj);
    obj->timer = 0;
    obj->state = actor_start_countdown;
    if (obj->work.turn.side == 0)
        set_slot_value(0x81, -1);
    else
        set_slot_value(0x81, -1);
}

/* Scrolls obj left by turn.speed a frame. Every 16 frames it puts up a dust effect (0x1C81). Once obj is
   48 pixels past the left edge, it leaves the object list and is reset to x = 0x10000 (256 px),
   at its part's target height, moving to actor_move_to_part_x. */
void actor_scroll_out_left(struct Actor *obj)
{
    if ((++obj->timer) > 0x10)
    {
        effect_spawn_at(0x1C81, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0;
    }
    obj->posX -= obj->work.turn.speed;
    if (obj->posX / 0x100 <= -0x30)
    {
        obj_list_remove(obj);
        obj->posX = 0x10000;
        obj->posY = obj->part->homeY;
        obj->state = actor_move_to_part_x;
    }
}

/* Moves the actor left by turn.speed each frame while it is still right of its part's target X. Every 16
   frames it spawns a puff effect at its base and resets the timer. When it reaches the target X it stops
   the song, plays action 0xC and switches to actor_idle_reset. */
void actor_move_to_part_x(struct Actor *obj)
{
    if ((++obj->timer) > 0x10)
    {
        effect_spawn_at(0x1C81, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0;
    }
    obj->posX -= obj->work.turn.speed;
    if (obj->posX <= obj->part->homeX)
    {
        sound_stop_song(0x11A);
        sprite_set_action(obj, 0xC, 0, 0);
        obj->state = actor_idle_reset;
    }
}

/* Idle state: once the current pose's animation is over (pose flag 0x08, SPRITE_ANIM_DONE), resets the
 * sprite action and goes back to state 0. */
void actor_idle_reset(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

/* Starts the countdown on the first actor (index 0): stops song 0x81, plays
 * sprite action 4 (or 7 when turn.side is set), loads the countdown from turn.time,
 * plays sound 0x88 and moves to actor_countdown_then_act. */
void actor_start_countdown(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.turn.side == 0)
        {
            sound_stop_song(0x81);
            sprite_set_action(obj, 4, 0, 0);
            obj->timer = obj->work.turn.time;
            set_slot_value(0x88, -1);
        }
        else
        {
            sound_stop_song(0x81);
            sprite_set_action(obj, 7, 0, 0);
            obj->timer = obj->work.turn.time;
            set_slot_value(0x88, -1);
        }
        obj->state = actor_countdown_then_act;
    }
}

/* Init for jump mode 1: sets turn.side to 1, picks a random wait of 48-77 frames in turn.time if none is set yet,
   then waits for the actor to be ready before it jumps (actor_wait_ready_then_jump). Returns 1 (done). */
u32 actor_init_random_wait_mode1(struct Actor *obj)
{
    obj->work.turn.side = 1;
    if (obj->work.turn.time == 0)
        obj->work.turn.time = mt19937_next() % 30 + 0x30;
    obj->state = actor_wait_ready_then_jump;
    return 1;
}

/* Starts a random wait: clears turn.side and, if no wait is set yet (turn.time), picks one of 48-77
 * frames. The object then waits in actor_wait_ready_then_jump. Returns 1. */
u32 actor_init_random_wait_mode0(struct Actor *obj)
{
    obj->work.turn.side = 0;
    if (obj->work.turn.time == 0)
        obj->work.turn.time = mt19937_next() % 30 + 0x30;
    obj->state = actor_wait_ready_then_jump;
    return 1;
}

/* Counts the object's timer down one frame; when it runs out, plays action 5 (or 8 when turn.side
   is set) and moves the object to actor_start_entry. */
void actor_countdown_then_act(struct Actor *obj)
{
    if ((--obj->timer << 16) <= 0)
    {
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 5, 0, 0);
        else
            sprite_set_action(obj, 8, 0, 0);
        obj->state = actor_start_entry;
    }
}

/* Waits while the world is busy (is_state_busy). Once it is free, starts the ready action (2), sets the
   jump's target height to 0x300 and moves the actor on to actor_drop_to_ground. */
void actor_wait_ready_then_jump(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->targetZ = 0x300;
        obj->state = actor_drop_to_ground;
    }
}

/* Starts an actor's entry once its pose's animation has played out. turn.side 0 scrolls the actor out to the
 * left after linking it to its owner and looking up the part; any other value slides it left to the part's X. */
void actor_start_entry(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        s32 mode = obj->work.turn.side;

        if (mode == 0)
        {
            obj->timer = mode;
            sprite_set_action(obj, 6, 0, 0);
            obj->state = actor_scroll_out_left;
            obj_list_push_default(obj);
            obj->handlers[0] = actor_link_owner_scroll;
            obj->handlers[1] = actor_lookup_part_then_idle;
            set_slot_value(0x11A, -1);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
            obj->state = actor_slide_left_to_part_x;
        }
    }
}

// Unlinks the actor from its owner (partner link 0xFF), then sets its state to scroll out to the
// left. Returns 0.
s32 actor_link_owner_scroll(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = actor_scroll_out_left;
    return 0;
}

/* Looks up obj's part. If there is none, obj goes to actor_fire_event_idle and 0 is returned. */
s32 actor_lookup_part_then_idle(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 part = lookup_part(obj, partner, kind);

    if (part == 0)
    {
        obj->state = actor_fire_event_idle;
        return 0;
    }
    return part;
}

/* Slides the actor left by its speed (turn.speed) each frame until it reaches the stop point, 0x1600
   right of its owner part's target X. There it snaps to the stop point, plays action 0xA, starts
   effect 0x1608 (kept in gEffectFollower), clears slot 0xAF and goes to actor_action_b_idle. */
void actor_slide_left_to_part_x(struct Actor *obj)
{
    s32 stopX;

    obj->posX -= obj->work.turn.speed;
    stopX = obj->owner->part->homeX + 0x1600;
    if (stopX >= obj->posX)
    {
        obj->posX = stopX;
        sprite_set_action(obj, 0xA, 0, 0);
        gEffectFollower = effect_from_table_obj(obj, 0x1608);
        set_slot_value(0xAF, -1);
        obj->state = actor_action_b_idle;
    }
}

/* Stops song 0x11A, then waits for the object's index (wait_for_index). */
void actor_fire_event_idle(struct Actor *obj)
{
    sound_stop_song(0x11A);
    obj->state = wait_for_index;
}

/* Once the pose's animation has played out (pose flag 8), plays action 0xB and goes back to
 * wait_for_index. The idle step after actor_slide_left_to_part_x. */
void actor_action_b_idle(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = wait_for_index;
    }
}

/* The hop actor_wait_ready_then_fly starts (height speed drop.fallSpeed, gravity drop.gravity). On landing it
 * plays action 3 and walks at speed 0x100 to where it attacks from: drop.distance px beside the owner's
 * part when aimed (obj->dx == 0), else the fixed spot (drop.distance, drop.speed). Sound 0x81 starts and
 * actor_wait_index_action4 waits for it to arrive. */
void actor_land_and_move(struct Actor *obj)
{
    obj->posZ += obj->work.drop.fallSpeed;
    obj->work.drop.fallSpeed -= obj->work.drop.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, 3, 0, 0);
        if (obj->u.dx == 0)
        {
            obj->targetX = obj->owner->part->homeX + (obj->work.drop.distance << 8);
            obj->targetY = obj->owner->part->homeY;
            obj->motionSpeed = 0x100;
        }
        else
        {
            obj->targetX = obj->work.drop.distance;
            obj->targetY = obj->work.drop.speed;
            obj->motionSpeed = 0x100;
        }
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 20;
        obj->state = actor_wait_index_action4;
        /* both aim modes use the same sound */
        if (obj->u.dx == 0)
            set_slot_value(0x81, -1);
        else
            set_slot_value(0x81, -1);
    }
}

/* Wind-up before the actor's flight: counts timer down once per finished animation (action 4), then
 * takes the flight action 5 and starts moving: aimed (obj->dx == 0) at the owner's part at speed
 * drop.speed, else to the fixed spot x = 48 px on its own row at speed 0x200. Its trail effect fires every
 * 15 frames, an aimed flight stops at a slot it hits (actor_lookup_slot_wait), and the flight itself
 * runs in actor_wait_index_action6 with sound 0x81 playing. */
void actor_start_motion_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if ((--obj->timer << 16) <= 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            if (obj->u.dx == 0)
            {
                obj->targetX = obj->owner->part->homeX;
                obj->targetY = obj->owner->part->homeY;
                obj->motionSpeed = obj->work.drop.speed;
            }
            else
            {
                obj->targetX = 0x3000;
                obj->targetY = obj->baseY;
                obj->motionSpeed = 0x200;
            }
            obj->motionStart = 0;
            obj->targetZ = obj->baseZ;
            obj->flags.bits.absTarget = 1;
            start_motion(obj);
            obj_list_push_default(obj);
            obj->handlers[0] = NULL;
            obj->timer = 15;
            if (obj->u.dx == 0)
                obj->handlers[2] = actor_lookup_slot_wait;
            obj->state = actor_wait_index_action6;
            if (obj->u.dx == 0)
                set_slot_value(0x81, -1);
            else
                set_slot_value(0x81, -1);
        }
    }
}

/* Actor flight state (started by actor_start_motion_wait, its flight sound 0x81 looping). obj->dx is
 * the aim mode: 0 flies at the owner's part, 1 to a fixed spot. Aimed at the part, the actor drops out
 * of the flight (actor_fall_place_sprite, action 7) once the part's flags111 bit 2 is set. Every 15
 * frames it leaves effect 0x1C9F behind. When the motion has arrived (index 0) it plays action 6,
 * swaps the flight sound for 0x40 (aimed) or 0xCC (fixed spot) and hits in actor_link_partners_jump. */
void actor_wait_index_action6(struct Actor *obj)
{
    s16 aimMode = obj->u.dx;

    if (aimMode == 0 && obj->owner->part->flags111.bits.locked)
    {
        obj->state = actor_fall_place_sprite;
        obj->work.drop.fallSpeed = 0x280; /* upward speed */
        obj->work.drop.gravity = 0x66;  /* gravity */
        obj->motionLeft = aimMode;
        sprite_set_action(obj, 7, 0, 0);
        sound_stop_song(0x81);
        return;
    }
    {
        if ((--obj->timer << 16) <= 0)
        {
            effect_spawn_at(0x1C9F, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            obj->timer = 15;
        }
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = 2;
        obj->state = actor_link_partners_jump;
        if (obj->u.dx == 0)
        {
            sound_stop_song(0x81);
            set_slot_value(0x40, -1);
        }
        else
        {
            sound_stop_song(0x81);
            set_slot_value(0xCC, -1);
        }
    }
}

/* Hit state after actor_wait_index_action6: once the sprite's animation has ended (pose flag 8), the
 * actor hits its target with partner_link_update: the owner when aimed at it (obj->dx == 0), else
 * both heroes whose part has hp left. Then it spawns its impact
 * effect (0x1C8A aimed, 0x1CB1 fixed spot) 2 px below itself and waits 20 frames in
 * actor_timeout_release before it is removed. */
void actor_link_partners_jump(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->u.dx == 0)
        {
            partner_link_update(obj, obj->owner, 0xFF);
        }
        else
        {
            struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
            struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

            if (heroA->part->hp != 0)
                partner_link_update(obj, heroA, 0xFF);
            if (heroB->part->hp != 0)
                partner_link_update(obj, heroB, 0xFF);
        }
        if (obj->u.dx == 0)
            effect_spawn_at(0x1C8A, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        else
            effect_spawn_at(0x1CB1, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        obj->timer = 20;
        obj->state = actor_timeout_release;
    }
}

void actor_fall_place_sprite(struct Actor *obj)
{
    /* One step of a fall: moves the object left by 0x80 and its height by the fall speed drop.fallSpeed, which
       drops by drop.gravity each step. On reaching the ground it spawns effect 0x1CA8 at its base cell, plays
       sprite action 8 and goes to actor_action9_idle. */
    obj->posX -= 0x80;
    obj->posZ += obj->work.drop.fallSpeed;
    obj->work.drop.fallSpeed -= obj->work.drop.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        effect_spawn_at(0x1CA8, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        sprite_set_action(obj, 8, 0, 0);
        obj->state = actor_action9_idle;
    }
}

/* Looks the actor's slot up. If there is none, the actor has arrived: stops its flight sound (0x81) and
 * switches to actor_wait_index_action6 at index 0. Returns the slot found, or 0. */
s32 actor_lookup_slot_wait(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = lookup_slot(obj, partner, kind);

    if (found == 0)
    {
        if (obj->u.dx == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        obj->motionLeft = 0;
        obj->state = actor_wait_index_action6;
        return 0;
    }
    return found;
}

/* Counts the actor's timer down one frame; when it runs out, releases its part and removes it from the
 * task list. */
void actor_timeout_release(struct Actor *obj)
{
    if ((--obj->timer << 16) > 0)
        return;
    release_object(obj->part);
    task_list_remove(obj->part);
}

/* For the object at index 0: stops song 0x81, plays sprite action 4, sets a 4-frame timer, and
 * waits for the motion to start (actor_start_motion_wait). The dx tests have identical branches;
 * the original's code needs them. */
void actor_wait_index_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->u.dx == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        sprite_set_action(obj, 4, 0, 0);
        if (obj->u.dx == 0)
            obj->timer = 4;
        else
            obj->timer = 4;
        obj->state = actor_start_motion_wait;
    }
}

/* Sets dx to 1 (the flag actor_init_pose_wait clears) and moves the actor on to actor_wait_ready_then_fly.
 * Returns 1. */
u32 actor_set_dx1_wait_fly(struct Actor *obj)
{
    obj->u.dx = 1;
    obj->state = actor_wait_ready_then_fly;
    return 1;
}

/* Sets up the pose's default drop.distance (0x48) and drop.speed (0x200) if they are still zero, clears dx,
 * and makes the actor wait until it is ready, then fly (actor_wait_ready_then_fly). */
u32 actor_init_pose_wait(struct Actor *obj)
{
    if (obj->work.drop.distance == 0)
    {
        obj->work.drop.distance = 0x48;
        obj->work.drop.speed = 0x200;
    }
    obj->u.dx = 0;
    obj->state = actor_wait_ready_then_fly;
    return 1;
}

/* When the pose's flag bit 3 is set, switches the sprite to action 9 and waits for the index
 * (wait_for_index). */
void actor_action9_idle(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Waits until the actor is not busy, then starts its hop: action 2, height speed drop.fallSpeed = 0x300,
 * gravity drop.gravity = 0x66. The state moves to actor_land_and_move, which runs once the hop lands. */
void actor_wait_ready_then_fly(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->work.drop.fallSpeed = 0x300;
        obj->work.drop.gravity = 0x66;
        obj->state = actor_land_and_move;
    }
}
