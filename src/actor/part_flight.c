/* Flight, launch, landing and rest states of parts. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/obj_list_head.h"
#include "actor/actor_motion.h"
#include "actor/part_flight.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "globals.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"

// The spawned child takes over two flag bits of its parent.
static inline void part_child_flags(struct Actor *obj, struct Actor *child)
{
    child->flags77.bits.hitOnce = obj->flags77.bits.hitOnce;
    child->flags77.bits.skipHurt = obj->flags77.bits.skipHurt;
}

/* Step: hands the part to motion_begin, which starts its first motion; returns 1 (step done). */
u32 set_state_motion_begin(struct Actor *obj)
{
    obj->state = motion_begin;
    return 1;
}

/* Starts the first motion step: places the part at its link's base position (8.8 fixed point, converted
 * to whole units) plus 0x28 on the first axis, starts a 0x280 motion and moves on to motion_step_1. */
void motion_begin(struct Actor *obj)
{
    place_targets(obj, obj->owner->baseX / 0x100 + 0x28, obj->owner->baseY / 0x100, 0, 0x100);
    set_motion_start(obj, 0x280);
    obj->state = motion_step_1;
}

/* Motion state 1: once step_motion reports the current move done, sets up the motion with value 0xA and
 * moves on to motion_step_2. */
void motion_step_1(struct Actor *obj)
{
    if (step_motion(obj) == 0)
    {
        set_motion_from_value(obj, 0xA);
        obj->state = motion_step_2;
    }
}

/* Second motion step: while the candidate search is still advancing, it does nothing. When the
   search is done, it sends the part to its link's base cell (in tiles), starts a 0x300 motion,
   returns it to the default object list and moves it on to motion_step_3. */
void motion_step_2(struct Actor *obj)
{
    if (candidates_advance_progress(obj) == 0)
    {
        place_targets(obj, obj->owner->baseX / 0x100, obj->owner->baseY / 0x100, 0, 0x100);
        set_motion_start(obj, 0x300);
        obj_list_push_default(obj);
        obj->state = motion_step_3;
    }
}

/* Once the step finishes, the part is placed on its owner's home position (homeX, homeY, homeZ), its motion starts at 0x380, it
   leaves the object list, and its state moves on to motion_end. */
void motion_step_3(struct Actor *part)
{
    if (step_motion(part) == 0)
    {
        place_targets(part, part->part->homeX / 0x100, part->part->homeY / 0x100, part->part->homeZ / 0x100,
                      0x100);
        set_motion_start(part, 0x380);
        obj_list_remove(part);
        part->state = motion_end;
    }
}

/* Motion finisher: while step_motion reports the part still moving, does nothing; once it has
   stopped, resets its sprite action (-1, -1) and clears its state handler. */
void motion_end(struct Actor *obj)
{
    if (step_motion(obj) == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

// When the current animation ends: takes action 7, plays sound 0x85 with effect 0x2177 and launches
// a shot (object 0x4103) that flies in a straight line from in front of obj to its target's spot,
// 6 px above the ground (part_flight_a); obj then rests (part_rest_idle_b).
void part_launch_a(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        set_slot_value(0x85, -1);
        effect_spawn_at(0x2177, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
        shot = obj_spawn(obj->part, 0x4103, obj->baseX / 256 - 0x11, obj->baseY / 256 + 5,
                         obj->baseZ / 256 + 0x17, obj->sprite->oam.flip.x, 1);
        obj->child = shot;
        shot->flags78.bits.shadow = 1;
        part_child_flags(obj, shot);
        shot->handler68 = on_arrive;
        shot->attack = obj->attack;
        target = obj->owner;
        shot->owner = target;
        target->mode.bits.hurt = 0;
        obj_list_push_default(shot);
        shot->handlers[1] = NULL;
        shot->handlers[2] = NULL;
        shot->handlers[3] = NULL;
        shot->drawGroup = 3;

        // During the flight dx/dy/dh hold the start point in pixels and
        // targetX/targetY/targetZ the distance (1/256 px) from there to the target.
        shot->u.dx = shot->baseX / 256;
        shot->dy = shot->baseY / 256;
        shot->dh = shot->baseZ / 256;
        shot->targetX = obj->owner->part->homeX - ((shot->u.dx - 4) << 8);
        shot->targetY = obj->owner->part->homeY - (shot->dy << 8);
        shot->targetZ = 0x600 - (shot->dh << 8);
        shot->state = part_flight_a;
        obj->state = part_rest_idle_b;
    }
}

// When the current animation ends: takes action 0xB, plays sound 0x62 with effect 0x217F and launches
// a shot (object 0x4104) that flies in a straight line from in front of obj towards its target's spot,
// 6 px above the ground (part_flight_b); obj then stops (part_stop).
void part_launch_b(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        set_slot_value(0x62, -1);
        effect_spawn_at(0x217F, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
        shot = obj_spawn(obj->part, 0x4104, obj->baseX / 256 - 0x18, obj->baseY / 256 + 5,
                         obj->baseZ / 256 + 0x1D, obj->sprite->oam.flip.x, 1);
        obj->child = shot;
        shot->flags78.bits.shadow = 1;
        part_child_flags(obj, shot);
        shot->handler68 = on_arrive;
        shot->attack = obj->attack;
        shot->owner = obj->owner;
        obj_list_push_default(shot);
        shot->handlers[1] = NULL;
        shot->handlers[2] = NULL;
        shot->handlers[3] = NULL;
        shot->drawGroup = 3;

        // Start point in pixels, and the distance (1/256 px) from there to the target.
        shot->u.dx = shot->baseX / 256;
        shot->dy = shot->baseY / 256;
        shot->dh = shot->baseZ / 256;
        shot->targetX = obj->owner->part->homeX - (shot->u.dx << 8);
        shot->targetY = obj->owner->part->homeY - (shot->dy << 8);
        shot->targetZ = 0x600 - (shot->dh << 8);
        shot->state = part_flight_b;
        obj->state = part_stop;
    }
}

// Flight of the shot part_launch_a fires: spins its sprite, moves 4 px a frame along A (towards
// lower A) and sets B and the height by linear interpolation from the start point (dx/dy/dh,
// in pixels) over the distance to the target (targetX/targetY/targetZ). Once it has passed the
// target it plays sound 0xAD, bounces back up with a jump arc (gravity 0x400) and part_settle
// takes over.
void part_flight_a(struct Actor *shot)
{
    shot->sprite->rotation += 0x1200;
    shot->posX -= 0x400;
    shot->posY = ((shot->posX - (shot->u.dx << 8)) * shot->targetY) / shot->targetX + (shot->dy << 8);
    shot->posZ = ((shot->posX - (shot->u.dx << 8)) * shot->targetZ) / shot->targetX + (shot->dh << 8);
    if (shot->posX < (shot->u.dx << 8) + shot->targetX)
    {
        set_slot_value(0xAD, -1);
        shot->dhStep =
            jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, -0xC800,
                          -(shot->targetY * 0xC800) / shot->targetX, 0, 0x3000, 0x400, 0x100, NULL);
        shot->state = part_settle;
    }
}

// Flight of the shot part_launch_b fires: spins its sprite, moves 2.5 px a frame along A (towards
// lower A) and sets B and the height by linear interpolation from the start point (dx/dy/dh,
// in pixels) over the distance to the target (targetX/targetY/targetZ). Once it is down to 6 px
// above the ground it bounces off with a jump arc (gravity 0x280) and part_fall takes over.
void part_flight_b(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->posX -= 0x280;
    shot->posY = ((shot->posX - (shot->u.dx << 8)) * shot->targetY) / shot->targetX + (shot->dy << 8);
    shot->posZ = ((shot->posX - (shot->u.dx << 8)) * shot->targetZ) / shot->targetX + (shot->dh << 8);
    if (shot->posZ <= 0x5FF)
    {
        shot->dhStep =
            jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, -0xA000,
                          -(shot->targetY * 0xA000) / shot->targetX, 0, 0x3800, 0x280, 0x100, NULL);
        shot->state = part_fall;
    }
}

// Flight of part_launch_b's shot after it bounces off (part_flight_b): spins its sprite and follows
// its jump arc. Once it is off screen (A below -16 px) it plays sound 0x62 and comes back in at
// A = 256 px, at its owner's B and height, on a jump arc (gravity 0x280) that ends 23 px in front of the owner.
// It then leaves the object list and part_sink takes over.
void part_fall(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->dh += shot->dhStep;
    shot->posX += shot->u.dx;
    shot->posY += shot->dy;
    shot->posZ += (s16)shot->dh;
    if (shot->posX < -0x1000)
    {
        set_slot_value(0x62, -1);
        shot->posX = 0x10000;
        shot->posY = shot->part->body.baseY;
        shot->posZ = shot->part->body.baseZ;
        shot->dhStep = jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, shot->part->body.baseX - 0xE900,
                                     0x500, 0x2300, 0x4000, 0x280, 0x100, NULL);
        obj_list_remove(shot);
        shot->state = part_sink;
    }
}

/* Sinks a part one frame: animates its sprite, steps its velocities and height, and once posX reaches the owner's
   base height + 0x1700 it plays sound 0xAE, sets the owner's sprite to action 0xD, clears bit 6 of the flags at 0x11
   of the record at part->body.sprite, makes the owner rest (part_rest_idle) and releases the part. */
void part_sink(struct Actor *part)
{
    part->sprite->rotation += 0x1000;
    part->dh += part->dhStep;
    part->posX += part->u.dx;
    part->posY += part->dy;
    part->posZ += part->dh;
    if (part->posX <= part->part->body.baseX + 0x1700)
    {
        set_slot_value(0xAE, -1);
        sprite_set_action(&part->part->body, 0xD, 0, 0);
        part->part->body.sprite->oam.flip.x = 0;
        part->part->body.state = part_rest_idle;
        obj_release(part);
    }
}

/* Settling part: steps its sprite animation, adds the gravity step (dhStep) to its vertical
   velocity and moves it by its velocities, and releases it once posX has gone below -0x1000. */
void part_settle(struct Actor *obj)
{
    obj->sprite->rotation += 0x1200;
    obj->dh += obj->dhStep;
    obj->posX += obj->u.dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
    if (obj->posX < -4096)
    {
        obj_release(obj);
    }
}

void part_rest_idle(struct Actor *obj)
{
    /* Once the part's sprite reports its idle bit, stop the sprite's motion and wait for
     * the next index. */
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Stop state: once the sprite's animation has ended, resets the sprite to action 0 and
 * clears the state so the part does nothing more. */
void part_stop(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

/* Once the part's sprite is active, plays action 0 with its default image and moves on
 * to wait_for_index, where the part rests until its index is set. */
void part_rest_idle_b(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Step: switches the part to part_wait_ready_8, which waits for the game state to be free and then plays sprite
 * action 8; returns 1 (step done). */
u32 set_state_part_wait_ready_8(struct Actor *obj)
{
    obj->state = part_wait_ready_8;
    return 1;
}

/* Step: switches the part to part_wait_ready_4, which waits for the game state to be free and then plays sprite
   action 4; returns 1 (step done). */
u32 set_state_part_wait_ready_4(struct Actor *obj)
{
    obj->state = part_wait_ready_4;
    return 1;
}

/* Wait state of a part set by set_state_part_wait_ready_8: holds until is_state_busy() clears, then
 * plays sprite action 8 and moves on to part_hold_start. */
void part_wait_ready_8(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = part_hold_start;
    }
}

/* Once the game state is no longer busy, plays action 4 on the part and moves it on to part_hold_from_9c. */
void part_wait_ready_4(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = part_hold_from_9c;
    }
}

/* If the part's sprite is active, play action 9 and arm a
 * 60-frame timer; part_countdown_a then plays action 10 and moves on to
 * part_launch_b when it runs out. */
void part_hold_start(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->timer = 0x3C;
        obj->state = part_countdown_a;
    }
}

/* Once the part's sprite animation has finished, starts action 5, loads the hold timer
 * from args.delay, clears slot 0xA0 and moves on to part_countdown_b. */
void part_hold_from_9c(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->timer = obj->work.args.delay;
        set_slot_value(0xA0, -1);
        obj->state = part_countdown_b;
    }
}

/* Counts the part's hold timer down; when it runs out, plays action 10, clears slot 0x9F and
 * moves on to part_launch_b. */
void part_countdown_a(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        set_slot_value(0x9F, -1);
        obj->state = part_launch_b;
    }
}

/* Counts the part's timer down; when it runs out, plays action 6 and moves on to part_launch_a,
 * which fires the shot. */
void part_countdown_b(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = part_launch_a;
    }
}

/*
 * Waiting part state after its sprite's animation has ended: the animation speed ticks up
 * to 0x20 while the timer runs. When the timer runs out it resets the frame to 0x10, stops song 0x117,
 * plays the closing action (8 when aim.hero is set, else 5), clears slot value 0x8C and moves on to
 * part_launch_c.
 */
void part_anim_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer > 0)
        {
            obj->sprite->animSpeed += 1;
            if (obj->sprite->animSpeed > 0x20)
            {
                obj->sprite->animSpeed = 0x20;
            }
        }
        else
        {
            obj->sprite->animSpeed = 0x10;
            sound_stop_song(0x117);
            if (obj->work.aim.hero == 0)
            {
                sprite_set_action(obj, 5, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            set_slot_value(0x8C, -1);
            obj->state = part_launch_c;
        }
    }
}

/* Once the wind-up animation is done: plays the throw animation, spawns shot object 0x4135
 * in front of the part (facing taken from its sprite), hooks it into the part's link and
 * aims it from just ahead of the part at the linked target's position, then waits. */
void part_launch_c(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.hero == 0)
            sprite_set_action(obj, 6, 0, 0);
        else
            sprite_set_action(obj, 9, 0, 0);
        shot = obj_spawn(obj->part, 0x4135, obj->baseX / 256 - 0x20, obj->baseY / 256 + 5,
                         obj->baseZ / 256 + 0x14, obj->sprite->oam.flip.x, 1);
        obj->child = shot;
        shot->flags78.bits.shadow = 1;
        part_child_flags(obj, shot);
        shot->handler68 = on_arrive;
        shot->attack = obj->attack;
        shot->owner = obj->owner;
        obj_list_push_default(shot);
        shot->handlers[1] = part_check_contact;
        shot->handlers[2] = part_check_contact;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        shot->work.vars[0] = obj->work.aim.hero;
        shot->work.vars[1] = obj->work.vars[1];
        shot->work.line.x = obj->baseX + 0xFFFFE000;
        shot->work.line.y = obj->baseY + 0x500;
        shot->targetX = obj->owner->part->homeX;
        shot->targetY = obj->owner->part->homeY;
        shot->state = part_track;
        shot->u.dx = 0x280;
        obj->state = part_owner_idle_b;
    }
}

/* The task part_setup_render starts (task_create_list_48) to run part_refresh_tiles. */
struct PartTileTask
{
    u8 filler0[4];
    u32 active;             /* 0 ends the task */
    struct Actor *part;
};

/* State of the shot part_launch_c fires: each frame it moves dx left and takes the y on the line
 * from its launch point (line.x, line.y) to its target (targetX, targetY). Once it is more than 32 px
 * past the left edge of the screen it is put back at x 0xF600 by its owner, taken off the object list
 * and goes on to part_land_check. */
void part_track(struct Actor *obj)
{
    s32 screen[3];
    s32 spanX = obj->work.line.x - obj->targetX;
    s32 spanY = obj->work.line.y - obj->targetY;
    register s16 *speed asm("r4") = &obj->u.dx;

    obj->posX -= *speed;
    obj->posY = (obj->posX - obj->work.line.x) * spanY / spanX + obj->work.line.y;
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posZ / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] < -0x20)
    {
        obj->posX = 0xF600;
        obj->posY = obj->part->body.baseY - 0x600;
        obj->posZ = obj->part->body.baseZ + 0x2A00;
        obj_list_remove(obj);
        obj->state = part_land_check;
    }
}

/* Checks the part for contact. With nothing touched it lands: halves dx, clears dy and dh, sets
   its action to 1 and plays slot 0x11F, puts its owner in action 0xC and the watch state, and the part
   goes to part_offscreen. Returns the contact result (0 when it landed). */
u32 part_check_contact(struct Actor *obj)
{
    u32 contact = query_contact(obj);
    u32 ret;

    if (contact == 0)
    {
        obj->u.dx /= 2;
        obj->dy = contact;
        obj->dh = contact;
        sprite_set_action(obj, 1, 0, 0);
        set_slot_value(0x11F, -1);
        sprite_set_action(&obj->part->body, 0xC, 0, 0);
        obj->part->body.state = part_owner_watch;
        obj->state = part_offscreen;
        ret = 0;
    }
    else
    {
        ret = contact;
    }
    return ret;
}

/* Falling part: each frame it drops posX by its velocity. Once posX is 10 pixels (0xA00 in 8.8) below
 * the owner's base height, the owner plays action 0xA, sets slot 0x2E to -1, goes idle, and the part is
 * released. */
void part_land_check(struct Actor *part)
{
    part->posX -= part->u.dx;
    if (part->posX <= part->part->body.baseX - 0xA00)
    {
        sprite_set_action(&part->part->body, 0xA, 0, 0);
        set_slot_value(0x2E, -1);
        part->part->body.state = part_owner_idle;
        obj_release(part);
    }
}

/* Watches the part's sprite. Until its animation ends, plays sound 0x7E 40 frames into it; then
 * marks the owner (enemyState 1), freezes the sprite and stops watching. */
void part_owner_watch(struct Actor *obj)
{
    if (!obj->sprite->flags.bits.animDone)
    {
        if (obj->sprite->animTime / 16 == 0x28)
        {
            set_slot_value(0x7E, -1);
        }
    }
    else
    {
        obj->part->enemyState = 1;
        obj->sprite->flags.bits.hold = 1;
        obj->state = NULL;
    }
}

/* Once the owner's sprite animation has finished, plays action 0xD and moves on to
 * wait_for_index. */
void part_owner_idle(struct Actor *owner)
{
    if (owner->sprite->flags.bits.animDone)
    {
        sprite_set_action(owner, 0xD, 0, 0);
        owner->state = wait_for_index;
    }
}

/* Once the part's sprite animation has finished, plays action 0xD and moves on to
 * part_unlinked_idle. */
void part_owner_idle_b(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->state = part_unlinked_idle;
    }
}

/* Clears the owner's enemyState, sets aim.hero from whether the linked part's owner has no
 * id (-1 means none), then moves on to part_wait_ready_2. */
u32 part_check_link(struct Actor *obj)
{
    obj->part->enemyState = 0;
    if (obj->owner->part->id == -1)
    {
        obj->work.aim.hero = 0;
    }
    else
    {
        obj->work.aim.hero = 1;
    }
    obj->state = part_wait_ready_2;
    return 1;
}

/*
 * Moves a flying part one frame: its position follows its base and velocity, and its vertical
 * velocity gains 0x20 each frame (gravity). Once its screen position is off the bottom edge (below
 * y 0x110) or the left edge (left of x -0x10), the part is released.
 */
void part_offscreen(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    obj->posX = obj->baseX - obj->u.dx;
    obj->posZ = obj->baseZ - obj->dh;
    obj->dh += 0x20;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenZ = obj->posZ / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenZ, 0);
    if (screenY > 0x110)
    {
        obj_release(obj);
    }
    else if (screenX < -0x10)
    {
        obj_release(obj);
    }
}

/* Waits while the part is still in its list (next is set). Once it has been unlinked, plays action 0xD
 * and moves on to wait_for_index. */
void part_unlinked_idle(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Waits until no state is busy, then starts the part's ready action (2) and moves on to part_setup_sprite. */
void part_wait_ready_2(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = part_setup_sprite;
    }
}

/* Once the part's sprite animation has ended, moves the part to the fixed targets
 * 0x8800 / 0x6800 at its base height, speed 0x180, starts action 3, sets slot
 * value 0x6C to -1 and goes on to part_motion_wait. */
void part_setup_sprite(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->targetX = 0x8800;
        obj->targetY = 0x6800;
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 3, 0, 0);
        set_slot_value(0x6c, -1);
        obj->state = part_motion_wait;
    }
}

/* Waits while the part's candidate (motionLeft) is still set. Once it is gone, stops the 0x6C song and
   starts the rest pose: action 4, or action 7 when aim.hero is set. Sets a 10-frame timer, frame 0x10,
   and slot value 0x117 to -1, then goes on to part_anim_wait. */
void part_motion_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        obj->timer = 0xA;
        obj->sprite->animSpeed = 0x10;
        set_slot_value(0x117, -1);
        obj->state = part_anim_wait;
    }
}

/*
 * Falls under gravity (targetZ is the vertical speed, dhStep the gravity, all
 * 8.8 fixed point). On reaching the ground: spawns effect 0x273D and sets
 * slot 0x8B, spawns a chain object 20 px left and 8 px up of the base
 * position with 19 sprite nodes (run by part_update_nodes), then plays
 * action 0xF and goes on to part_setup_render.
 */
void part_fly_drop(struct Actor *obj)
{
    struct Actor *chain;
    struct SpriteNode *node;
    s32 i;

    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->dhStep;
    if (obj->posZ <= 0)
    {
        effect_spawn_at(0x273D, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        set_slot_value(0x8B, -1);

        chain = obj_spawn(obj->part, 0, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 - 8, obj->baseZ / 0x100,
                          1, 1);
        chain->child = obj->child;
        obj->child = chain;
        chain->work.vars[2] = 0;
        chain->attack = obj->attack;
        chain->owner = obj->owner;
        chain->targetX = chain->posX;
        chain->targetY = chain->posY;
        chain->u.dx = 0;
        /* push 19 nodes, all at the chain's base position */
        for (i = 0; i < 19; i++)
        {
            node = sprite_node_alloc(chain->baseX, chain->baseY, chain->baseZ);
            node->next = chain->nodes;
            chain->nodes = node;
        }
        chain->state = part_update_nodes;

        sprite_set_action(obj, 0xF, 0, 0);
        obj->timer = 1;
        obj->state = part_setup_render;
    }
}

/* Task started by part_setup_render. While the part has chain objects (part->child list), redraws
   the background under each chain and under each of its trail nodes as sprites (place_layer_tile,
   two tiles each from tile 0x200). Once the chains are gone, it restores OBJ palette 15
   (gObjPalette15Shadow, saved in gWorkBuf->savedPalettes + 15 * 0x20) and the palette owners part_setup_render changed,
   frees the palettes place_layer_tile borrowed, and ends. */
void part_refresh_tiles(struct PartTileTask *task)
{
    struct Actor *part;
    struct Actor *chain;
    struct SpriteNode *node;
    u32 tile;
    s32 i;

    part = task->part;
    if (part->child != NULL)
    {
        tile = 0x200;
        refresh_slot_flags();
        for (chain = part->child; chain != NULL; chain = chain->child)
        {
            /* the chain itself starts like a node (nodes, then its position) */
            for (node = (struct SpriteNode *)&chain->nodes; node != NULL; node = node->next)
            {
                place_layer_tile(node->x / 0x100, node->y / 0x100, node->z / 0x100, 1, tile);
                tile += 2;
            }
        }
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gWorkBuf->savedPalettes + 15 * 0x20,
                                                           gObjPalette15Shadow, 0x20);
        gSys.objPalDirty |= 0x8000;
        gModelCtx->palSlots[15] = gModelCtx->palSlots[14];
        gModelCtx->palSlots[14] = gModelCtx->palSlots[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->palSlots[i] == 0x1FFF)
            {
                gModelCtx->palSlots[i] = 0xFFFF;
            }
        }
        task->active = 0;
    }
}

/* After the drop, every vars[1] frames (counted in vars[3]) spawns one more chain object 20 px left
   and 8 px up of the base position with 19 sprite nodes (run by part_update_nodes), counting the
   chains in timer; once timer passes vars[0], plays action 0x10 and goes on to wait_for_index. */
void part_spawn_timed(struct Actor *obj)
{
    struct Actor *chain;
    struct SpriteNode *node;
    s32 i;

    obj->work.vars[3] += 1;
    if (obj->work.vars[3] >= obj->work.vars[1])
    {
        obj->work.vars[3] = 0;
        obj->timer += 1;
        if (obj->timer <= obj->work.vars[0])
        {
            chain = obj_spawn(obj->part, 0, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 - 8,
                              obj->baseZ / 0x100, 1, 1);
            chain->child = obj->child;
            obj->child = chain;
            chain->work.vars[0] = 0;
            chain->work.vars[1] = 0;
            chain->work.vars[2] = 0;
            chain->attack = obj->attack;
            chain->owner = obj->owner;
            chain->targetX = chain->posX;
            chain->targetY = chain->posY;
            chain->u.dx = 0;
            /* push 19 nodes, all at the chain's base position */
            for (i = 0; i < 19; i++)
            {
                node = sprite_node_alloc(chain->baseX, chain->baseY, chain->baseZ);
                node->next = chain->nodes;
                chain->nodes = node;
            }
            chain->state = part_update_nodes;
        }
        else
        {
            sprite_set_action(obj, 0x10, 0, 0);
            obj->state = wait_for_index;
        }
    }
}

/* One frame of a chain's orbit: its radius (circle.radius, 8.8) grows by its speed (dx, +0x14 a frame),
   and the trail nodes are laid out on an ellipse around the orbit centre, trimmed where a node's y
   reaches 0x4000. The orbit links the object to its partner (or the partner's active candidate) when
   the radius reaches the partner's distance, and the object is released once the radius passes 0xC7. */
void part_update_nodes(struct Actor *obj)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;

    obj->u.dx += 0x14;
    obj->work.circle.radius += obj->u.dx;
    radius = obj->work.circle.radius / 0x100;
    node = (struct SpriteNode *)&obj->nodes;
    prev = node;
    if (radius == 10)
    {
        set_slot_value(0x8C, -1);
    }
    i = 0;
    while (node != NULL)
    {
        angle = DIV(i * 0x60, 0x14) + 0x50;
        node->x = obj->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = obj->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= 0x4000)
        {
            prev->next = NULL;
            if (node != NULL)
            {
                do
                {
                    node = sprite_node_release(node);
                } while (node != NULL);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = obj->owner;
    dxp = (partner->baseX - obj->targetX) / 0x100;
    dyp = (partner->baseY - obj->targetY) / 0x100;
    dist = SQRT(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
        obj->work.vars[1] == 0)
    {
        partner_link_update(obj, partner, 0xFF);
        obj->work.vars[1] = 1;
    }
    cand = active_candidate(partner->part);
    if (cand != NULL)
    {
        partner = &cand->body;
        dxp = (partner->baseX - obj->targetX) / 0x100;
        dyp = (partner->baseY - obj->targetY) / 0x100;
        dist = SQRT(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
            obj->work.vars[2] == 0)
        {
            partner_link_update(obj, partner, 0xFF);
            obj->work.vars[2] = 1;
        }
    }
    if (radius > 0xC7)
    {
        obj_release(obj);
    }
}

/* Once the object's pose shows, plays action 0x10 and moves on to wait_for_index. */
void enter_wait_index_state(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x10, 0, 0);
        obj->state = wait_for_index;
    }
}

// Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf->savedPalettes + 15 * 0x20, saves
// the model context's palette-owner mask (unk2A) in part and sets every owner bit, then starts
// part_refresh_tiles and hands the object over to part_spawn_timed.
void part_setup_render(struct Actor *obj)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gObjPalette15Shadow,
                                                       gWorkBuf->savedPalettes + 15 * 0x20, 0x20);
    gModelCtx->palSlots[14] = gModelCtx->palSlots[15];
    gModelCtx->palSlots[15] |= 0xFFFF;
    task_create_list_48(part_refresh_tiles, obj);
    obj->state = part_spawn_timed;
}

/* Fade step of an appearing part, once its animation has ended: while its counter
 * (timer) is below the target (vars[0]), the part moves one step up (posZ += 0x1000), plays action 0xC,
 * queues sound 0xD5 and goes on to part_fade_3. When the counter has reached the target it is
 * reset, plays action 0xE and goes on to part_fly_drop. */
void part_fade_2(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->timer < obj->work.vars[0])
        {
            obj->posZ += 0x1000;
            sprite_set_action(obj, 0xC, 0, 0);
            set_slot_value(0xD5, -1);
            obj->state = part_fade_3;
        }
        else
        {
            obj->timer = 0;
            sprite_set_action(obj, 0xE, 0, 0);
            obj->state = part_fly_drop;
        }
    }
}

/* Fade step that follows part_fade_2 while the part rises: each frame the record's fade counter (rotation)
 * grows by 0x1400. After vars[2] frames the part has moved one step (posZ -= 0x1000), one more step is
 * counted in timer, the fade counter and frame count are reset, action 0xD plays, and the part goes back
 * to part_fade_2. */
void part_fade_3(struct Actor *obj)
{
    obj->sprite->rotation = obj->sprite->rotation + 0x1400;
    if (++obj->work.vars[3] >= obj->work.vars[2])
    {
        obj->timer++;
        obj->sprite->rotation = 0;
        obj->work.vars[3] = 0;
        obj->posZ += 0xFFFFF000;
        obj->state = part_fade_2;
        sprite_set_action(obj, 0xD, 0, 0);
    }
}

/* Falling step of a dropping part. Its height (posZ) moves by the fall speed (targetZ), and the
 * speed drops by dhStep each frame. When the speed runs out, the part lands one 0x1000 step
 * lower, starts its 12-frame fade counter, plays action 0xC and sound 0xD5, and goes on to
 * part_fade_3. */
void part_drop_wait(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->dhStep;
    if (obj->targetZ <= 0)
    {
        obj->posZ += 0x1000;
        obj->work.vars[2] = 0xC;
        obj->work.vars[3] = 0;
        sprite_set_action(obj, 0xC, 0, 0);
        set_slot_value(0xD5, -1);
        obj->state = part_fade_3;
    }
}

/* When the pose's flag 0x08 is set: spawns effect 0x2734 at the object's position in pixels (y + 2), sets
 * its targetZ and dhStep values, plays action 0xB, clears slot value 0x69 and hands over to part_drop_wait. */
void obj_appear_sprite(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x2734, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        obj->targetZ = 0x800;
        obj->dhStep = 0x80;
        sprite_set_action(obj, 0xB, 0, 0);
        set_slot_value(0x69, -1);
        obj->state = part_drop_wait;
    }
}

/* Init for an appear object with no pending entry (motionLeft == 0): starts sprite action 0xA and sets its
 * callback to obj_appear_sprite. */
void obj_init_unindexed(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = obj_appear_sprite;
    }
}

/* When the game state is idle, starts the object's motion: target X (vars[2] in whole pixels, stored in 1/256
 * units), target Y 0x6A00, target height baseZ, speed 0x280, then plays sprite action 9 and hands the object
 * over to obj_init_unindexed. */
void obj_start_motion_when_idle(struct Actor *obj)
{
    s32 busy = is_state_busy();
    if (busy == 0)
    {
        obj->targetX = obj->work.vars[2] << 8;
        obj->targetY = 0x6A00;
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x280;
        obj->motionStart = busy;
        start_motion(obj);
        sprite_set_action(obj, 9, 0, 0);
        obj->state = obj_init_unindexed;
    }
}

/* Arms an appearing object: on first use it gets a random timer (1-4, in vars[0]) and the values 0x28 and 0x8C in
 * vars[1] and vars[2]. Then it clears timer and hands the object to obj_start_motion_when_idle. Returns 1. */
u32 obj_randomize_timer(struct Actor *obj)
{
    if (obj->work.vars[0] == 0)
    {
        obj->work.vars[0] = (mt19937_next() & 3) + 1;
        obj->work.vars[1] = 0x28;
        obj->work.vars[2] = 0x8C;
    }
    obj->timer = 0;
    obj->state = obj_start_motion_when_idle;
    return 1;
}
