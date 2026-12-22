/* Bros charge moves: random-jump orbit, charge-release and hold-decay wind-up, release,
 * orbiting child and jump arc. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor_touch_flags.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_orbit.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"

#define ANIM_ORBIT_CHARGE 0x2025 /* sprite_set_action arg: the orbit's charge animation (frames 0-3) */
#define ANIM_ORBIT_WINDUP \
    0x2054 /* sprite_set_action arg: the second orbit's wind-up animation (frames 0-3) */

/*
 * Mario's jump after a random wait (slot PART_ID_MARIO of random_jump_dispatch_slot_random_jump):
 * switches to Mario's animation table (gMarioSoloAttacks), takes over his jumpScale, then crouches in a loop for 4-9 frames (random_jump_timer_arc_e) before
 * random_jump_start_jump_arc_e takes off, 38 px high.
 * Returns 1 (handled).
 */
u32 random_jump_a(struct Actor *self)
{
    s32 waitFrames;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    waitFrames = rand_below(6, mt19937_next()) + 4;
    if (waitFrames != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.swing.wait = waitFrames;
        self->state = random_jump_timer_arc_e;
    }
    else
    {
        self->state = random_jump_start_jump_arc_e;
    }
    self->dh = jump_speed(38 << 8, 0x58);
    return 1;
}

/*
 * Luigi's jump after a random wait (slot PART_ID_LUIGI of random_jump_dispatch_slot_random_jump):
 * switches to Luigi's animation table (gLuigiSoloAttacks), takes over his jumpScale, then crouches in a loop for 10-31 frames (random_jump_timer_arc_f) before
 * random_jump_start_jump_arc_f takes off, 38 px high.
 * Returns 1 (handled).
 */
u32 random_jump_b(struct Actor *self)
{
    s32 waitFrames;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    waitFrames = rand_below(22, mt19937_next()) + 10;
    if (waitFrames != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.swing.wait = waitFrames;
        self->state = random_jump_timer_arc_f;
    }
    else
    {
        self->state = random_jump_start_jump_arc_f;
    }
    self->dh = jump_speed(38 << 8, 0x48);
    return 1;
}

/* Starts the random-jump orbit move: spawns the orbiting child at obj's base point (in whole pixels), in
 * action mode 3 with its box bytes (boxMinX-boxMaxY: -10, 8, -10, 10, -12, 4), phase 2, aiming at obj's base
 * X and its own base height, with animation gMarioSoloAttacksHammer, on_arrive as its callback and visible. Then resets the
 * step, clears slot value 0x7C and runs the first wind-up frame (random_jump_orbit_step_a). */
void random_jump_spawn_orbit_child_a(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    random_jump_orbit_step_a(self);
}

/* Orbit a, charging: while the actor's buttons stay held, step counts up and the charge animation
 * moves on a frame every 3 steps; at step 12 action 1 plays and random_jump_orbit_hold_a takes
 * over. Letting go earlier hands step * 2 to random_jump_orbit_step_b, which rewinds the charge.
 * Any action bits end the action. */
void random_jump_orbit_step_a(struct Actor *self)
{
    u32 action;

    self->state = random_jump_orbit_step_a;
    action = self->mode.byte & MODE_HOLD;
    if (action != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 0);
    if (self->timer == 3)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 1);
    if (self->timer == 6)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 2);
    if (self->timer == 9)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 3);
    if (self->timer != 12)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 2;
            self->state = random_jump_orbit_step_b;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = action; /* 0 */
        self->state = random_jump_orbit_hold_a;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/*
 * The button was let go before the charge finished (random_jump_orbit_step_a doubled step):
 * counts step down by 3 a frame, rewinding the charge animation through frames 2, 1, 0. Once
 * step drops below 0, plays action 4 once (held on its last frame) and ends the action when it
 * is done (random_jump_end_action_if_pose_visible).
 */
void random_jump_orbit_step_b(struct Actor *self)
{
    u8 *poseFlags;

    self->state = random_jump_orbit_step_b;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 0xA);
        self->sprite->flags.bits.hold = 0;
        self->state = random_jump_end_action_if_pose_visible;
    }
    else
    {
        if (self->timer <= 5)
        {
            if (self->sprite->frame != 0)
            {
                sprite_set_action(self, 0, 0x2025, 0);
            }
        }
        else if (self->timer <= 11)
        {
            if (self->sprite->frame > 1)
            {
                sprite_set_action(self, 0, 0x2025, 1);
            }
        }
        else if (self->timer <= 17)
        {
            if (self->sprite->frame > 2)
            {
                sprite_set_action(self, 0, 0x2025, 2);
            }
        }
        /* pose->hold = 1 */
        poseFlags = (u8 *)self->sprite + 0x12;
        *poseFlags = *poseFlags | 0x10;
        self->timer -= 3;
    }
}

/* Charge state after random_jump_orbit_step_a: while the attack's button (obj->work.swing.button, matched against
 * gSys.keys[1].held) stays down, step counts up and the pose's hold flag goes off after 24
 * frames. Letting go waits a random 10..31 frames (orbit_timer_a) before the orbit starts. Held past 49
 * frames the charge fails (action 5); a hero with GEAR_EFFECT_HAMMER_GRIP instead waits there until gWorld->busyKinds
 * is 1, then cancels with action 4. */
void random_jump_orbit_hold_a(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(0x16, mt19937_next()) + 10;
        sprite_set_action(self, 6, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = orbit_timer_a;
        self->timer = 0;
        return;
    }
    if (self->timer > 49)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 10);
            }
            else
            {
                self->timer = 50;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->sprite->flags.bits.hold = 0;
        self->state = random_jump_end_action_if_pose_visible;
        return;
    }
    if (self->timer > 24)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

/* One frame of orbit a: swings the child around a circle of radius 22 above obj's base point (angle +=
 * swing.speed, speed bent towards obj's facing), steps obj's animation 0x2025 through frames 1-5, and at step
 * 7 releases the child and goes on to random_jump_orbit_end_a. */
void random_jump_orbit_circle_a(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin -= 0xC00;
    if (self->timer == 2)
        sprite_set_action(self, 2, 0x2025, 1);
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2025, 2);
    if (self->timer == 4)
        sprite_set_action(self, 2, 0x2025, 3);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2025, 4);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2025, 5);
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = 0;
        self->state = random_jump_orbit_end_a;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Starts the second random-jump orbit move: spawns the orbiting child at obj's base point (in whole pixels),
 * in action mode 3 with its box bytes (boxMinX-boxMaxY: -10, 8, -10, 10, -12, 4), phase 2, aiming at obj's
 * base X and its own base height, with animation gMarioSoloAttacksHammer, on_arrive as its callback and visible. Then resets
 * the step, clears slot value 0x7C and runs the first wind-up frame (random_jump_orbit_step_c). */
void random_jump_spawn_orbit_child_b(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    random_jump_orbit_step_c(self);
}

/* Orbit b wind-up: while the actor's buttons (gSys.keys[1].held) stay down, step counts
 * up and shows wind-up frames 0-3 of animation 0x2054 every 2 steps. At step 8 the wind-up is
 * complete and random_jump_orbit_hold_b takes over; letting go earlier hands step * 3 to
 * random_jump_orbit_step_d, which winds the animation back down. Any action bits end the action. */
void random_jump_orbit_step_c(struct Actor *self)
{
    u32 action;

    self->state = random_jump_orbit_step_c;
    action = self->mode.byte & MODE_HOLD;
    if (action != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 2);
    if (self->timer == 6)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 3);
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            /* let go early: wind back down */
            self->timer *= 3;
            self->state = random_jump_orbit_step_d;
            return;
        }
    }
    else
    {
        /* fully wound up */
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = action;
        self->state = random_jump_orbit_hold_b;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/* Orbit b, button let go during the wind-up (random_jump_orbit_step_c multiplied step by 3): plays
 * the wind-up frames of animation 0x2054 back to frame 0, two steps a frame, then cancels with
 * action 4 (speed 0xC0 / 12) and ends once that pose has finished. */
void random_jump_orbit_step_d(struct Actor *self)
{
    u8 *poseFlags;

    self->state = random_jump_orbit_step_d;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 12);
        self->sprite->flags.bits.hold = 0;
        self->state = random_jump_end_action_if_pose_visible;
    }
    else
    {
        if (self->timer <= 5)
        {
            if (self->sprite->frame != 0)
                sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 0);
        }
        else if (self->timer <= 11)
        {
            if (self->sprite->frame > 1)
                sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 1);
        }
        else if (self->timer <= 17)
        {
            if (self->sprite->frame > 2)
                sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 2);
        }
        /* pose->hold = 1 */
        poseFlags = (u8 *)self->sprite + 0x12;
        *poseFlags = *poseFlags | 0x10;
        self->timer -= 2;
    }
}

/* Orbit b, holding: while the actor's buttons stay held, counts obj->timer up (the pose stops
 * holding after step 0x17). Letting go waits 8-13 frames in orbit_timer_b, then swings the child.
 * Held past step 0x26 the jump ends instead: a hero with GEAR_EFFECT_HAMMER_GRIP waits until gWorld->busyKinds is
 * 1 and then plays action 4 (result 0xC0 / 12), any other plays action 5. */
void random_jump_orbit_hold_b(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(6, mt19937_next()) + 8;
        sprite_set_action(self, 6, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = orbit_timer_b;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x26)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 0xC);
            }
            else
            {
                self->timer = 0x27;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->sprite->flags.bits.hold = 0;
        self->state = random_jump_end_action_if_pose_visible;
        return;
    }
    if (self->timer > 0x17)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point (angle +=
 * swing.speed, speed bent towards obj's facing), steps obj's animation 0x2054 through frames 1-5, and at step
 * 9 releases the child and goes on to random_jump_orbit_end_b. */
void random_jump_orbit_circle_b(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin -= 0x998;
    if (self->timer == 3)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 1);
    if (self->timer == 5)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 2);
    if (self->timer == 6)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 3);
    if (self->timer == 7)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 4);
    if (self->timer == 8)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 5);
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = random_jump_orbit_end_b;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Last part of random jump orbit b: unlocks the actor's data, ends the action at once when mode are set, and
 * otherwise counts the steps and ends the action after step 23. */
void random_jump_orbit_end_b(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer++ > 0x17)
    {
        end_action(self);
    }
}

/* Orbit step, timer phase: ends the action when its flags say so, otherwise counts the timer down. When
 * the timer runs out, the orbiting child starts a half turn (0xB400 at speed 0xA00), the actor takes
 * sprite action 2, its pose gets the hold bit, and the orbit moves on to random_jump_orbit_circle_b. */
void orbit_timer_b(struct Actor *self)
{
    struct Actor *child;
    u8 *poseByte;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }
    child = self->child;
    child->work.swing.angle = 0xB400;
    child->work.swing.spin = 0xA00;
    sprite_set_action(self, 2, 0, 0);
    poseByte = (u8 *)self->sprite + 0x12;
    *poseByte = *poseByte | 0x10;
    self->state = random_jump_orbit_circle_b;
}

/* Each frame of the orbit's end: frees the actor's data lock, ends the action when the
 * action-end bits are set, and otherwise counts the step and ends the action after 20. */
void random_jump_orbit_end_a(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer++ > 0x13)
    {
        end_action(self);
    }
}

/* Counts down the orbit timer, then sends the child into its orbit and switches the object to the
   circling state. Ends the action when the object's flags say so. */
void orbit_timer_a(struct Actor *self)
{
    struct Actor *child;
    u8 *poseFlags;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }
    child = self->child;
    child->work.swing.angle = 0xB400;
    child->work.swing.spin = -0x1CC;
    sprite_set_action(self, 2, 0, 0);
    poseFlags = (u8 *)self->sprite + 0x12;
    *poseFlags = *poseFlags | 0x10;
    self->state = random_jump_orbit_circle_a;
}

/* Ends the action when one of its sub-action bits (MODE_HOLD) is set, or once the pose's
 * animation has reached its end (pose->visible, set at the end of a hold-last-frame animation). */
void random_jump_end_action_if_pose_visible(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->sprite->flags.bits.animDone)
    {
        end_action(self);
    }
}

/* Set up a hero's random jump: clear its two switches, copy its hammerScale, then hand over to
   random_jump_dispatch_slot_spawn with end_action as the callback. Returns 1. */
u32 random_jump_setup_slot_spawn(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = random_jump_dispatch_slot_spawn;
    self->handler68 = end_action;
    return 1;
}

/* Starts Luigi's random jump: sets slot 0x2B to -1, plays the jump animation holding its last frame,
 * launches the actor upward at speed 0x48, then hands over to the orbit's rise state. */
void random_jump_start_jump_arc_f(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_orbit_arc_rise_f;
}

void random_jump_timer_arc_f(struct Actor *self)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        random_jump_start_jump_arc_f(self);
    }
}

/* Starts the jump arc: sets slot 0x2B to -1, gives the actor an upward speed of -0x58, plays action 5
 * (param 0x2000), sets its pose mode to 1, then goes on to hold_orbit_arc_rise_e. */
void random_jump_start_jump_arc_e(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_orbit_arc_rise_e;
}

/* Counts the crouch timer down one frame; when it runs out, sets the pose result to 0x10 and starts the
 * random jump. */
void random_jump_timer_arc_e(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        random_jump_start_jump_arc_e(self);
    }
}

/* Starts the random jump of the hero this actor stands for (its slot in ActorData + 0xEC): Mario
   (PART_ID_MARIO) or Luigi (PART_ID_LUIGI). Then on_arrive runs when the jump ends. */
u32 random_jump_dispatch_slot_random_jump(struct Actor *self)
{
    s16 slot;

    slot = self->part->id;
    if (slot == PART_ID_MARIO)
    {
        random_jump_a(self);
    }
    else if (slot == PART_ID_LUIGI)
    {
        random_jump_b(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the hero this actor stands for: Mario (PART_ID_MARIO) uses the _a
 * variant, anyone else the _b one. */
void random_jump_dispatch_slot_spawn(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        random_jump_spawn_orbit_child_a(self);
    }
    else
    {
        random_jump_spawn_orbit_child_b(self);
    }
}

/* Rise of a Luigi orbit jump arc: each frame adds speed to dh (the height offset above baseZ) and sets h =
 * baseZ + dh. Once dh is 0 or below, the hero lands in arc_land_f; if it doesn't park in a slot it starts the
 * fall animation, holds its last frame and sets phase 1. */
void hold_orbit_arc_rise_f(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = arc_land_f;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Rising part of a held orbit jump: the vertical speed (dh) grows by speed each frame and the
 * height follows it. When dh is no longer positive the apex is past: the arc switches to
 * hold_orbit_arc_land_e, unless try_park_in_slot takes the actor. Otherwise it plays action 6
 * and sets the pose and phase flags. */
void hold_orbit_arc_rise_e(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_orbit_arc_land_e;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* A jump's landing: gravity pulls the actor down each frame until its feet reach the floor,
   then it plays the landing action and hands over to finish_if_pose_visible_g. */
void arc_land_f(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = finish_if_pose_visible_g;
    }
}

/* obj->mode bits that interrupt a move in progress (it then calls end_action) */
/* sprite_set_action animation of the charge wind-up (frames 0-3) */
#define ANIM_CHARGE_WINDUP 0x2025

/* Landing part of a jump arc for the hold/release family: each frame adds speed to dh and sets
 * h = baseZ + dh, until h reaches the ground. Then it plays landing action 8 with pose mode 1 and waits for
 * the pose to show the landing (finish_if_pose_visible_h). */
void hold_orbit_arc_land_e(struct Actor *self)
{
    s32 newH;

    self->dh += self->dhStep;
    newH = self->baseZ + self->dh;
    self->posZ = newH;
    if (newH <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = finish_if_pose_visible_h;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the
 * actor stops here. */
void finish_if_pose_visible_g(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Waits for the landing pose's animation to finish, then plays sprite action 0 (arg 0x2000) and clears the
 * state so the object stops here. */
void finish_if_pose_visible_h(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Starts the jump of the hero in slot -1 (party entry 0; _b is entry 1): takes over his
   jumpScale, then waits a random 8-15 frames in action 4
   (timer_start_jump_b) before charge_release_start_jump_arc_b jumps off, 40 px high. */
s32 hold_orbit_random_pause_jump_a(struct Actor *self)
{
    struct BroStats *stats;
    u32 delay;
    void (*next)(struct Actor *);

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(8, mt19937_next()) + 8;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.swing.wait = delay;
        next = timer_start_jump_b;
    }
    else
    {
        next = charge_release_start_jump_arc_b;
    }
    self->state = next;
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

/* Starts the jump of the hero in slot -2 (party entry 1; _a is entry 0): takes over his
   jumpScale, then waits a random 10-31 frames in action 4
   (timer_start_jump_a) before charge_release_start_jump_arc_a jumps off, 40 px high. */
s32 hold_orbit_random_pause_jump_b(struct Actor *self)
{
    struct BroStats *stats;
    u32 delay;
    void (*next)(struct Actor *);

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(0x16, mt19937_next()) + 0xA;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.swing.wait = delay;
        next = timer_start_jump_a;
    }
    else
    {
        next = charge_release_start_jump_arc_a;
    }
    self->state = next;
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

/* Start of hold orbit b: spawns the child the actor holds at its base position in pixels (action
 * mode 3, hit box x -10/8, y -10/10, h -12/4, animation gMarioSoloAttacksHammer, on_arrive when it lands), plays
 * sound 0x7C and runs the charge wind-up, hold_charge_a, from step 0. */
void hold_orbit_spawn_orbit_child_b(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -12;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    hold_charge_a(self);
}

/*
 * Charge a, winding up: while the attack's buttons stay held, shows frames 0-3 of sprite 0x2025
 * (one every 2 frames, the pose frozen on it). At step 8 it is fully charged: action 1 loops and
 * charge_release_hold_idle_a takes over. Let go earlier: step is doubled and
 * charge_release_hold_release_a rewinds the charge. Interrupt bits end the action.
 */
void hold_charge_a(struct Actor *self)
{
    u32 interrupt;

    self->state = hold_charge_a;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2025, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, 0x2025, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, 0x2025, 2);
    if (self->timer == 6)
        sprite_set_action(self, 0, 0x2025, 3);
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 2;
            self->state = charge_release_hold_release_a;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop */
        self->timer = interrupt; /* 0: counts the frames held from now on */
        self->state = charge_release_hold_idle_a;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/*
 * The button was let go before the charge finished (hold_charge_a doubled step): counts step
 * down by 2 a frame, rewinding the charge animation through frames 2, 1, 0. Once step drops
 * below 0, plays action 4 once (held on its last frame) and ends the action when it is done
 * (charge_release_end_action_if_busy).
 */
void charge_release_hold_release_a(struct Actor *self)
{
    self->state = charge_release_hold_release_a;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = charge_release_end_action_if_busy;
        return;
    }
    if (self->timer <= 3)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (self->timer <= 7)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (self->timer <= 11)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

/* Fully charged (after hold_charge_a), button still held; step counts the frames held. Interrupted
   (action bits 0x38): ends the action. Button released: waits 10-14 frames with action 6, then
   charge_release_timer_start_orbit_a swings the child. Held past 49 frames: a hero with GEAR_EFFECT_HAMMER_GRIP plays
   action 4 (result 0xC0 / 8) only while gWorld->busyKinds is 1 and otherwise keeps waiting;
   others play action 5. Either way it ends with charge_release_end_action_if_busy. The pose's
   busy bit is cleared after 25 frames held. */
void charge_release_hold_idle_a(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 0xA;
        sprite_set_action(self, 6, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = charge_release_timer_start_orbit_a;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x31)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 8);
            }
            else
            {
                self->timer = 0x32;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->sprite->flags.bits.hold = 0;
        self->state = charge_release_end_action_if_busy;
    }
    else
    {
        if (self->timer > 0x18)
            self->sprite->flags.bits.hold = 0;
        self->timer++;
    }
}

/* One frame of orbit a: swings the child around a circle of radius 22 above obj's base point
 * (angle += velocity, velocity bent towards obj's facing), steps obj's animation 0x2025 through
 * frames 1-5, and at step 7 releases the child and goes on to step_end_action_b. */
void charge_release_orbit_circle_a(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin -= 0xC00;
    if (self->timer == 2)
        sprite_set_action(self, 2, 0x2025, 1);
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2025, 2);
    if (self->timer == 4)
        sprite_set_action(self, 2, 0x2025, 3);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2025, 4);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2025, 5);
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = 0;
        self->state = step_end_action_b;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

// Starts the charge-release move: spawns the orbiting child at obj's base point (in whole
// pixels), in action mode 3 with its box bytes (shape: -10, 8, -10, 10, -12, 4), phase 2, aiming
// (target, target2) at obj's base X and its own base height, with animation gMarioSoloAttacksHammer and
// on_arrive as its callback. Then resets the step, clears slot value 0x7C and runs the first
// wind-up frame (charge_release_hold_step_a).
void charge_release_spawn_orbit_child_a(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    charge_release_hold_step_a(self);
}

/* Charge b, winding up while the actor's buttons are held: steps animation 0x2054 through frames
 * 0-3 every 3 frames. Let go early: step becomes frames held * 3 and hold_release_b rewinds it.
 * Fully wound (step 12): plays action 1 looping and goes on to charge_release_hold_idle_b.
 * Action bits MODE_HOLD end the move. */
void charge_release_hold_step_a(struct Actor *self)
{
    u32 interrupt;

    self->state = charge_release_hold_step_a;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2054, 0);
    if (self->timer == 3)
        sprite_set_action(self, 0, 0x2054, 1);
    if (self->timer == 6)
        sprite_set_action(self, 0, 0x2054, 2);
    if (self->timer == 9)
        sprite_set_action(self, 0, 0x2054, 3);
    if (self->timer != 12)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 3;
            self->state = hold_release_b;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = interrupt; /* 0 */
        self->state = charge_release_hold_idle_b;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/* Charge b let go before it was fully wound up (charge_release_hold_step_a sets step = frames
 * held * 3): plays animation 0x2054's wind-up frames 2, 1, 0 back in reverse, 3 steps per frame,
 * while the pose has that many frames. Once step drops below 0, plays action 4 (result 0xC0 / 12)
 * and ends with charge_release_end_action_if_busy. Action bits 0x38 interrupt it. */
void hold_release_b(struct Actor *self)
{
    self->state = hold_release_b;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 12);
        self->sprite->flags.bits.hold = 0;
        self->state = charge_release_end_action_if_busy;
        return;
    }
    if (self->timer <= 8)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2054, 0);
    }
    else if (self->timer <= 17)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2054, 1);
    }
    else if (self->timer <= 26)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2054, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 3;
}

/* Charge b, holding: while the actor's buttons stay held, counts obj->timer up (the pose stops
 * being busy after step 0x1D). Letting go waits 10-14 frames in charge_release_timer_start_orbit_b.
 * Held past step 0x2C the move ends: a hero with GEAR_EFFECT_HAMMER_GRIP waits until gWorld->busyKinds is 1 and
 * then plays action 4 (result 0xC0 / 12), any other plays action 5. */
void charge_release_hold_idle_b(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 0xA;
        sprite_set_action(self, 6, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = charge_release_timer_start_orbit_b;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x2C)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 0xC);
            }
            else
            {
                self->timer = 0x2D;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->sprite->flags.bits.hold = 0;
        self->state = charge_release_end_action_if_busy;
    }
    else
    {
        if (self->timer > 0x1D)
            self->sprite->flags.bits.hold = 0;
        self->timer++;
    }
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += velocity, velocity bent towards obj's facing), steps obj's animation 0x2054 through
 * frames 1-5, and at step 9 releases the child and goes on to step_end_action_a. */
void charge_release_orbit_circle_b(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin -= 0x998;
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2054, 1);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2054, 2);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2054, 3);
    if (self->timer == 7)
        sprite_set_action(self, 2, 0x2054, 4);
    if (self->timer == 8)
        sprite_set_action(self, 2, 0x2054, 5);
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = step_end_action_a;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Ending state of the step-based orbit: unlocks the object's data, then ends the action at once if an action kind
 * was set (action bits 3-5, the action was interrupted), otherwise after 24 frames of step counting. */
void step_end_action_a(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->timer++ > 0x17)
    {
        end_action(self);
    }
}

/* After a release: ends the action if one is still running, counts the timer down, and once it
 * runs out starts the orbit: the child spins at angle 0xB400 with velocity 0xA00, action 2
 * plays, the pose gets the hold flag (0x10) and the state moves to charge_release_orbit_circle_b. */
void charge_release_timer_start_orbit_b(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        struct Actor *child;

        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = charge_release_orbit_circle_b;
    }
}

/* End of a step whose action runs up to step 0x13: unlocks the object's data, then ends the action at once
   if its action has flags 0x38 set; otherwise advances obj->timer and ends the action once the step passes 0x13. */
void step_end_action_b(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->timer++ > 0x13)
    {
        end_action(self);
    }
}

/* Waits out the release timer after the charge button was let go (set by charge_release_hold_idle_a). An
 * interrupted action ends the action. Otherwise the timer counts down, and once it reaches zero the child
 * is swung (angle 0xB400, velocity -0x1CC), action 2 starts, the pose gets flag 0x10 and the state moves on
 * to charge_release_orbit_circle_a. */
void charge_release_timer_start_orbit_a(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        struct Actor *child;

        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = charge_release_orbit_circle_a;
    }
}

/* Ends the object's current action when an interrupting action bit (MODE_HOLD) is set, or when its pose's
 * animation has ended. Last step of the charge/release state chain. */
void charge_release_end_action_if_busy(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->sprite->flags.bits.animDone)
    {
        end_action(self);
    }
}

/* Clears the object's two switch flags, takes over the hero's hammerScale, then moves the object on to
 * charge_release_dispatch_slot_spawn. Returns 1. */
s32 charge_release_setup_slot_state(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = charge_release_dispatch_slot_spawn;
    self->handler68 = end_action;
    return 1;
}

/* Charge release: sets slot 0x2B to -1, launches the object upward at speed -0x48, plays action 5 and
 * moves it into charge_release_arc_rise_a. */
void charge_release_start_jump_arc_a(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = charge_release_arc_rise_a;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the charged
 * jump off the ground. */
void timer_start_jump_a(struct Actor *self)
{
    s32 timer;

    timer = self->work.swing.wait - 1;
    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        charge_release_start_jump_arc_a(self);
    }
}

/* Starts the jump after a charge release: plays sound 0x2B, launches the object
   upward at speed -0x58, switches it to action 5, sets its pose mode, and moves
   it on to the rise phase of the arc. */
void charge_release_start_jump_arc_b(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = charge_release_arc_rise_b;
}

/* Counts obj->work.swing.wait down one frame at a time. When it runs out, sets the pose result to 0x10 and starts
 * the charge-release jump arc. */
void timer_start_jump_b(struct Actor *self)
{
    s32 remaining;

    remaining = self->work.swing.wait - 1;
    self->work.swing.wait = remaining;
    if (remaining <= 0)
    {
        self->sprite->animSpeed = 0x10;
        charge_release_start_jump_arc_b(self);
    }
}

/* Starts a random jump for an object by its slot: slot -1 and -2 each pick their own random pause-jump
   helper, other slots do nothing. The object's callback is set to on_arrive, and it returns 1. */
s32 charge_release_dispatch_slot_random_jump(struct Actor *self)
{
    s32 slot;

    slot = self->part->id;
    if (slot == -1)
    {
        hold_orbit_random_pause_jump_a(self);
    }
    else if (slot == -2)
    {
        hold_orbit_random_pause_jump_b(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Picks the spawn step by the party slot: slot -1 (the first hero) spawns its orbit child via
 * hold_orbit_spawn_orbit_child_b, any other slot via charge_release_spawn_orbit_child_a. */
void charge_release_dispatch_slot_spawn(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        hold_orbit_spawn_orbit_child_b(self);
    }
    else
    {
        charge_release_spawn_orbit_child_a(self);
    }
}

/*
 * Rising half of a charge-release jump arc: adds the speed to the vertical offset dh and sets the
 * height above the base. Once the arc peaks (dh <= 0) it switches to landing, and unless the object
 * parks in a slot it plays action 6 (sprite SPRITE_LUIGI), sets the pose mode to 1 and the phase to 1.
 */
void charge_release_arc_rise_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = charge_release_arc_land_a;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Rising part of a charge release jump: the vertical speed (dh) grows by speed each frame and
 * the height follows it. When dh is no longer positive the apex is past: the arc switches to
 * charge_release_arc_land_b, unless try_park_in_slot takes the actor. Otherwise it plays
 * action 6 and sets the pose and phase flags. */
void charge_release_arc_rise_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = charge_release_arc_land_b;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the arc's fall: dh gains speed and the height follows baseZ + dh. Once the height reaches
 * data->ground, the object lands: phase 0, height snapped to the ground, sprite action 8 (part SPRITE_LUIGI),
 * pose mode 1, and the state waits for the pose to show (charge_release_finish_if_pose_visible_a). */
void charge_release_arc_land_a(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = charge_release_finish_if_pose_visible_a;
    }
}

/* Falls along the arc each frame (dh gains speed). When the height reaches the ground, it snaps
   to the ground, clears the phase, plays the landing action 8 and waits for the pose to show it. */
void charge_release_arc_land_b(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = charge_release_finish_if_pose_visible_b;
    }
}

/* Waits for the landing pose's animation to finish (SPRITE_ANIM_DONE), then sets the object back
 * to its standing image SPRITE_LUIGI (action 0) and clears its state so it stops waiting. */
void charge_release_finish_if_pose_visible_a(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Waits for the landing pose's animation to finish (SPRITE_ANIM_DONE), then plays action 0
 * with 0x2000 and clears the state so it stops waiting. */
void charge_release_finish_if_pose_visible_b(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Start of charge-release orbit c: spawns the child the actor holds at its base position in pixels
 * (action mode 3, hit box x -10/8, y -10/10, h -12/4, animation gMarioSoloAttacksHammer, on_arrive when it lands),
 * clears slot value 0x7C and runs the charge wind-up, hold_charge_b, from step 0. */
void charge_release_spawn_orbit_child_c(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -12;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    hold_charge_b(self);
}

/*
 * Charge b, winding up (same as hold_charge_a): while the attack's buttons stay held, shows frames
 * 0-3 of the wind-up animation, one every 2 frames, the pose frozen on it. At step 8 it is fully
 * charged: action 1 loops and hold_decay_hold_idle_a takes over. Let go earlier: step is doubled
 * and hold_release_c rewinds the charge. Interrupt bits end the action.
 */
void hold_charge_b(struct Actor *self)
{
    u32 interrupt;

    self->state = hold_charge_b;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 2);
    if (self->timer == 6)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 3);
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 2;
            self->state = hold_release_c;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop */
        self->timer = interrupt; /* 0: counts the frames held from now on */
        self->state = hold_decay_hold_idle_a;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/* Button let go during hold_charge_b's wind-up (which doubled step): plays the wind-up frames of
 * animation 0x2025 back to frame 0, two steps a frame, then cancels with action 4 (speed 0xC0 / 8)
 * and ends the action once that pose is done (hold_decay_end_action_if_busy). */
void hold_release_c(struct Actor *self)
{
    self->state = hold_release_c;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = hold_decay_end_action_if_busy;
        return;
    }
    if (self->timer <= 3)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (self->timer <= 7)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (self->timer <= 11)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

// Charge state after hold_charge_b: while the attack's button stays held, step counts up and the pose's
// busy flag goes off after 24 frames. Letting go waits a random 10..14 frames
// (hold_decay_timer_start_orbit_a) before the orbit starts. Held past 49 frames the charge fails
// (action 5); a hero with GEAR_EFFECT_HAMMER_GRIP instead waits there until gWorld->busyKinds is 1, then cancels with
// action 4.
void hold_decay_hold_idle_a(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        sprite_set_action(self, 6, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = hold_decay_timer_start_orbit_a;
        self->timer = 0;
        return;
    }
    if (self->timer > 49)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 8);
            }
            else
            {
                self->timer = 50;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->sprite->flags.bits.hold = 0;
        self->state = hold_decay_end_action_if_busy;
    }
    else
    {
        if (self->timer > 24)
            self->sprite->flags.bits.hold = 0;
        self->timer++;
    }
}

/* One frame of the hold-decay orbit: swings the child around a circle of radius 22 above obj's base
 * point (angle += velocity, velocity bent towards obj's facing), steps obj's animation 0x2025 through
 * frames 1-5, and at step 7 releases the child and goes on to step_end_action_19. Same as
 * charge_release_orbit_circle_a apart from the next state. */
void hold_decay_orbit_step_a(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin -= 0xC00;
    if (self->timer == 2)
        sprite_set_action(self, 2, 0x2025, 1);
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2025, 2);
    if (self->timer == 4)
        sprite_set_action(self, 2, 0x2025, 3);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2025, 4);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2025, 5);
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = 0;
        self->state = step_end_action_19;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

// Starts the hold-decay move: spawns the orbiting child at obj's base point (in whole pixels),
// in action mode 3 with its box bytes (shape: -10, 8, -10, 10, -12, 4), phase 2, aiming
// (target, target2) at obj's base X and its own base height, with animation gMarioSoloAttacksHammer and
// on_arrive as its callback. Then resets the step, clears slot value 0x7C and runs the first
// wind-up frame (hold_decay_hold_step_a).
void hold_decay_spawn_orbit_child(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    hold_decay_hold_step_a(self);
}

/*
 * Charge wind-up: while the actor's buttons stay held, step counts up and shows charge frames 0-3
 * of animation 0x2054 every 3 steps. At step 12 the charge is complete (action 1) and
 * hold_decay_hold_idle_b takes over; letting go earlier hands step * 3 to
 * hold_decay_hold_release_a, which rewinds the animation. Any action bits end the action.
 */
void hold_decay_hold_step_a(struct Actor *self)
{
    u32 action;

    self->state = hold_decay_hold_step_a;
    action = self->mode.byte & MODE_HOLD;
    if (action != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
    {
        sprite_set_action(self, 0, 0x2054, 0);
    }
    if (self->timer == 3)
    {
        sprite_set_action(self, 0, 0x2054, 1);
    }
    if (self->timer == 6)
    {
        sprite_set_action(self, 0, 0x2054, 2);
    }
    if (self->timer == 9)
    {
        sprite_set_action(self, 0, 0x2054, 3);
    }
    if (self->timer != 12)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            /* let go early: rewind the charge */
            self->timer *= 3;
            self->state = hold_decay_hold_release_a;
            return;
        }
    }
    else
    {
        /* fully charged */
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = action;
        self->state = hold_decay_hold_idle_b;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/*
 * The button was let go before the charge finished (hold_decay_hold_step_a tripled step): counts
 * step down by 3 a frame, rewinding the charge animation (0x2054) through frames 2, 1, 0. Once
 * step drops below 0, plays action 4 once (held on its last frame) and ends the action when it
 * is done (hold_decay_end_action_if_busy).
 */
void hold_decay_hold_release_a(struct Actor *self)
{
    self->state = hold_decay_hold_release_a;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 0xC);
        self->sprite->flags.bits.hold = 0;
        self->state = hold_decay_end_action_if_busy;
        return;
    }
    if (self->timer <= 8)
    {
        if (self->sprite->frame != 0)
        {
            sprite_set_action(self, 0, 0x2054, 0);
        }
    }
    else if (self->timer <= 17)
    {
        if (self->sprite->frame > 1)
        {
            sprite_set_action(self, 0, 0x2054, 1);
        }
    }
    else if (self->timer <= 26)
    {
        if (self->sprite->frame > 2)
        {
            sprite_set_action(self, 0, 0x2054, 2);
        }
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 3;
}

/* Variant b, holding: while the actor's buttons stay held, counts obj->step up (the pose stops
 * holding after step 0x1D). Letting go waits 10-14 frames in hold_decay_timer_start_orbit_b.
 * Held past step 0x2C the move ends: a hero with GEAR_EFFECT_HAMMER_GRIP waits until gWorld->busyKinds is 1 and
 * then plays action 4 (result 0xC0 / 12), any other plays action 5. */
void hold_decay_hold_idle_b(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        sprite_set_action(self, 6, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = hold_decay_timer_start_orbit_b;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x2C)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 0xC);
            }
            else
            {
                self->timer = 0x2D;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->sprite->flags.bits.hold = 0;
        self->state = hold_decay_end_action_if_busy;
    }
    else
    {
        if (self->timer > 0x1D)
        {
            self->sprite->flags.bits.hold = 0;
        }
        self->timer++;
    }
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point (angle +=
 * swing.speed, speed bent towards obj's facing), steps obj's animation 0x2054 through frames 1-5, and at step
 * 9 releases the child and goes on to step_end_action_23. */
void hold_decay_orbit_step_b(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin -= 0x998;
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2054, 1);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2054, 2);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2054, 3);
    if (self->timer == 7)
        sprite_set_action(self, 2, 0x2054, 4);
    if (self->timer == 8)
        sprite_set_action(self, 2, 0x2054, 5);
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = step_end_action_23;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Waiting state after the orbit's release: unlocks the actor's data, then counts obj->step up.
 * Any action bits end the action at once; otherwise it ends once step passes 0x17 (24 steps). */
void step_end_action_23(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->timer++ > 0x17)
    {
        end_action(self);
    }
}

/* After the release, counts down obj->timer (10-14 frames). Any action bits end the action. When the timer runs out,
   the child is set to orbit from 180 degrees at angle speed 0xA00, the pose is held, and the actor moves on to
   hold_decay_orbit_step_b. */
void hold_decay_timer_start_orbit_b(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = hold_decay_orbit_step_b;
    }
}

/* Ending state of the step-based orbit (the 19-frame variant): unlocks the object's data, then ends the action at once
 * if an action kind was set (action bits 3-5, the action was interrupted), otherwise after 20 frames of step counting. */
void step_end_action_19(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->timer++ > 0x13)
    {
        end_action(self);
    }
}

/* Counts the timer down; an interrupt (action bits 0x38) ends the action. When it runs out, the
   orbiting child starts half a turn round (angle 0xB400) with a falling angle speed, the pose is
   held, and the actor goes to hold_decay_orbit_step_a. */
void hold_decay_timer_start_orbit_a(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = hold_decay_orbit_step_a;
    }
}

/* Ends the hold-decay action when it has been interrupted (action bits 3-5 set) or when the pose's
 * animation has reached its end (visible). */
void hold_decay_end_action_if_busy(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
    }
    else if (self->sprite->flags.bits.animDone)
    {
        end_action(self);
    }
}

/* Parks the actor in its party slot: clears its flag bits, takes over the hero's hammerScale, and sets the
   spawn-and-decay state. Always returns 1. */
u32 hold_decay_setup_slot_state(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = hold_decay_dispatch_slot_spawn;
    self->handler68 = end_action;
    return 1;
}

/* Starts the random pause-jump for the slot in obj->data: slot -1 uses hold_decay_random_pause_jump_b,
   slot -2 uses hold_decay_random_pause_jump_a. Either way the object's callback becomes on_arrive. */
u32 hold_decay_dispatch_slot_pause_jump(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
    {
        hold_decay_random_pause_jump_b(self);
    }
    else if (slot == -2)
    {
        hold_decay_random_pause_jump_a(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the actor's slot: slot -1 is the lead member
 * (charge_release_spawn_orbit_child_c), any other slot the second one (hold_decay_spawn_orbit_child). */
void hold_decay_dispatch_slot_spawn(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        charge_release_spawn_orbit_child_c(self);
    }
    else
    {
        hold_decay_spawn_orbit_child(self);
    }
}

u32 hold_decay_random_pause_jump_a(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(5, mt19937_next()) + 10;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = hold_decay_jump_timer_arc_a;
    }
    else
    {
        self->state = hold_decay_start_jump_arc_a;
    }
    return 1;
}

/* Starts a hold-decay jump for the second party slot (member 0, Mario's entry in gParty): takes over his
   jumpScale, then pauses for a random 2-7 frames (hold_decay_jump_timer_arc_b) before the
   jump arc. With a zero pause it goes straight to hold_decay_start_jump_arc_b. */
u32 hold_decay_random_pause_jump_b(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(6, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = hold_decay_jump_timer_arc_b;
    }
    else
    {
        self->state = hold_decay_start_jump_arc_b;
    }
    return 1;
}

/* Jumps off, 40 px high: plays sound 0x2B and the jump action and goes on with hold_decay_arc_rise_a. */
void hold_decay_start_jump_arc_a(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x48);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_decay_arc_rise_a;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the arc-a jump
   after the hold decays. */
void hold_decay_jump_timer_arc_a(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_a(self);
    }
}

/* Jumps off, 40 px high: plays sound 0x2B and the jump action and goes on with hold_decay_arc_rise_b. */
void hold_decay_start_jump_arc_b(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x58);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_decay_arc_rise_b;
}

void hold_decay_jump_timer_arc_b(struct Actor *self)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_b(self);
    }
}

/* One frame of the rising hold-decay jump arc (variant a, lands with sprite image SPRITE_LUIGI): adds the
   speed to dh and moves the height to match. Once dh reaches zero the object switches to
   hold_decay_arc_land_a, parks in a free slot if it can, otherwise it plays sprite action 6 and is
   marked in phase 1. */
void hold_decay_arc_rise_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_decay_arc_land_a;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Rises along the decay arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to hold_decay_arc_land_b, unless try_park_in_slot parks the actor;
   otherwise starts action 6 with the 0x2000 argument, sets the pose mode to 1 and the phase to 1. */
void hold_decay_arc_rise_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_decay_arc_land_b;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Landing step of a hold-decay jump: the fall speed is added to the height offset dh. When the actor
 * reaches the ground it snaps onto it, plays the landing action (SPRITE_LUIGI) and waits for the pose to be visible. */
void hold_decay_arc_land_a(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = hold_decay_finish_if_pose_visible_a;
    }
}

/* Landing part of the decay arc: each frame adds speed to dh and sets h = baseZ + dh, until h reaches the
 * ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the landing
 * (hold_decay_finish_if_pose_visible_b). */
void hold_decay_arc_land_b(struct Actor *self)
{
    s32 newH;

    self->dh += self->dhStep;
    newH = self->baseZ + self->dh;
    self->posZ = newH;
    if (newH <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = hold_decay_finish_if_pose_visible_b;
    }
}

/* Once the pose's animation is done, plays sprite action 0 with image SPRITE_LUIGI and clears the state so
 * the actor stops here. */
void hold_decay_finish_if_pose_visible_a(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Once the pose shows the landing, plays sprite action 0 with image 0x2000 and clears the state so the actor
 * stops here. Second half of hold_decay_arc_land_b. */
void hold_decay_finish_if_pose_visible_b(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
