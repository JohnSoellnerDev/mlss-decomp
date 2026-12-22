/* Random pause jumps and their jump-arc setup for the lead and second hero, including the hold-
 * decay and charge-release arcs. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"

/* Jump set-up for the party member in slot -1 (gParty entry 0; called by
 * dispatch_slot_random_jump_a): animation gMarioSoloAttacks, takes the member's
 * jumpScale and waits a random 4..9 frames in action 4 (hold_decay_jump_timer_arc_d)
 * before the jump (hold_decay_start_jump_arc_d). The jump is 40 px high. */
u32 random_jump_c(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(6, mt19937_next()) + 4;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = hold_decay_jump_timer_arc_d;
    }
    else
    {
        self->state = hold_decay_start_jump_arc_d;
    }
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

/* Jump set-up for the party member in slot -2 (gParty entry 1, 0x3C bytes each; called by
 * dispatch_slot_random_jump_a): animation gLuigiSoloAttacks, takes the member's
 * jumpScale and waits a random 5..15 frames in action 4 (hold_decay_jump_timer_arc_c)
 * before the jump (hold_decay_start_jump_arc_c). The jump is 40 px high. */
u32 random_jump_d(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = hold_decay_jump_timer_arc_c;
    }
    else
    {
        self->state = hold_decay_start_jump_arc_c;
    }
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

/* Launches the jump once the hold timer runs out: sets slot 0x2B to -1, starts the upward speed
 * (-0x48), plays the jump animation (action 5, arg SPRITE_LUIGI), holds its last frame and hands over to the rise. */
void hold_decay_start_jump_arc_c(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_decay_arc_rise_c;
}

/* Jump-arc timer step for the hold-decay actor: counts the timer down one frame. When it reaches zero,
   sets the pose result to 0x10 and starts the jump arc (hold_decay_start_jump_arc_c). */
void hold_decay_jump_timer_arc_c(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_c(self);
    }
}

/* Starts jump arc d: sets slot 0x2B to -1, gives obj a speed of -0x58, plays sprite action 5 with pose
   mode 1 and then moves on to hold_decay_arc_rise_d. */
void hold_decay_start_jump_arc_d(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_decay_arc_rise_d;
}

void hold_decay_jump_timer_arc_d(struct Actor *self)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_d(self);
    }
}

/* Picks the random-jump state from the actor's slot: slot -1 starts random_jump_c,
   slot -2 starts random_jump_d (other slots start nothing). The callback becomes on_arrive. Returns 1. */
u32 dispatch_slot_random_jump_a(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
    {
        random_jump_c(self);
    }
    else if (slot == -2)
    {
        random_jump_d(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/*
 * Rising half of a decay-hold jump arc: adds the speed to the vertical offset dh and sets the
 * height above the base. Once the arc peaks (dh <= 0) it switches to landing, and unless the
 * object parks in a slot it plays action 6 (sprite SPRITE_LUIGI), sets the pose mode to 1 and the phase to 1.
 */
void hold_decay_arc_rise_c(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_decay_arc_land_c;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Rising half of a jump arc: dh climbs by speed each step and h follows it. Once dh reaches
 * zero the arc has peaked, so the actor lands next (hold_decay_arc_land_d). It tries to park
 * in a slot first; if it doesn't park, it plays action 6 and holds its pose on the last frame. */
void hold_decay_arc_rise_d(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_decay_arc_land_d;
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
void hold_decay_arc_land_c(struct Actor *self)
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
        self->state = hold_decay_finish_if_pose_visible_c;
    }
}

/* Landing part of the decay arc: each frame adds speed to dh and sets h = baseZ + dh, until h reaches the
 * ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the landing
 * (hold_decay_finish_if_pose_visible_d). */
void hold_decay_arc_land_d(struct Actor *self)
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
        self->state = hold_decay_finish_if_pose_visible_d;
    }
}

/* Landing wait of a hold-decay jump (variant c, Luigi's animation base): once the pose's animation has
 * reached its end, plays standing action 0 with image SPRITE_LUIGI and clears the state. */
void hold_decay_finish_if_pose_visible_c(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Landing wait of a hold-decay jump (variant d): once the pose shows the landing, plays standing action 0
 * with image 0x2000 and clears the state so the actor stops here. */
void hold_decay_finish_if_pose_visible_d(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Jump set-up for the party member in slot -1 (gParty entry 0; called by
 * dispatch_slot_random_jump_b): animation gMarioSoloAttacks, takes the member's
 * jumpScale and waits a random 7..11 frames in action 4 (hold_decay_jump_timer_arc_f)
 * before the jump (hold_decay_start_jump_arc_f). The jump is 40 px high. */
u32 random_jump_e(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(5, mt19937_next()) + 7;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = hold_decay_jump_timer_arc_f;
    }
    else
    {
        self->state = hold_decay_start_jump_arc_f;
    }
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

/* Starts the jump of the hero in slot -2 (party entry 1; random_jump_e does entry 0): copies the
   party record's jumpScale, then waits a random 5-15 frames in action 4
   (hold_decay_jump_timer_arc_e) before hold_decay_start_jump_arc_e jumps off,
   40 px high. */
u32 random_jump_f(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.swing.wait = delay;
        self->state = hold_decay_jump_timer_arc_e;
    }
    else
    {
        self->state = hold_decay_start_jump_arc_e;
    }
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

/* Starts the rising half of a hold-decay jump: sets the upward speed (-0x48), plays the jump animation
 * (action 5, with Luigi's animation set SPRITE_LUIGI) and holds its last frame. The arc is then stepped by
 * hold_decay_arc_rise_e. */
void hold_decay_start_jump_arc_e(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_decay_arc_rise_e;
}

/* Counts the jump timer down one frame; when it runs out, sets the pose result to 0x10 and starts jump arc
 * e. */
void hold_decay_jump_timer_arc_e(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_e(self);
    }
}

/* Starts the jump: plays sound 0x2B, launches the object upward at speed -0x58, switches to sprite action 5
   with pose mode 1, and hands over to hold_decay_arc_rise_f. */
void hold_decay_start_jump_arc_f(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_decay_arc_rise_f;
}

/* Counts the wait before the jump down; when it runs out, sets the pose result to 0x10 and starts the
 * jump (hold_decay_start_jump_arc_f). */
void hold_decay_jump_timer_arc_f(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_f(self);
    }
}

u32 dispatch_slot_random_jump_b(struct Actor *self)
{
    s16 slot = self->part->id;

    /* Starts the random jump for the hero in the object's slot (-1 Mario, -2 Luigi), then sets the arrival
     * handler. */
    if (slot == -1)
    {
        random_jump_e(self);
    }
    else if (slot == -2)
    {
        random_jump_f(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Rise of a hold-decay jump arc: each frame adds speed to dh (the height offset above baseZ) and sets h =
 * baseZ + dh. Once dh is 0 or below, the hero lands in hold_decay_arc_land_e; if it doesn't park in a slot it
 * starts the fall (action 6, Luigi's animation set SPRITE_LUIGI), holds the last frame and sets phase 1. */
void hold_decay_arc_rise_e(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_decay_arc_land_e;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the rising hold-decay jump arc (variant f, lands with sprite image 0x2000): adds the
   speed to dh and moves the height to match. Once dh reaches zero the object switches to
   charge_release_arc_land_d, parks in a free slot if it can, otherwise it plays sprite action 6 and
   is marked in phase 1. */
void hold_decay_arc_rise_f(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = charge_release_arc_land_d;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Landing step of a charge-release jump: the fall speed is added to the height offset dh. When the actor
 * reaches the ground it snaps onto it, plays the landing action (SPRITE_LUIGI) and waits for the pose to be visible. */
void hold_decay_arc_land_e(struct Actor *self)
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
        self->state = charge_release_finish_if_pose_visible_c;
    }
}

/* Jump arc descent for a charge release: adds the vertical speed to the arc's
 * height offset, and once the actor is at or below the ground it lands: the
 * animation holds its last frame and the state waits for that frame to show. */
void charge_release_arc_land_d(struct Actor *self)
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
        self->state = charge_release_finish_if_pose_visible_d;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the
 * actor stops here. */
void charge_release_finish_if_pose_visible_c(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void charge_release_finish_if_pose_visible_d(struct Actor *self)
{
    /* Once the pose's animation has played out, switch the actor to animation 0x2000 and clear its state. */
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Jump set-up for the party member in slot -1 (gParty entry 0; called by
 * dispatch_slot_random_pause_jump): animation gMarioSoloAttacks, takes the member's
 * jumpScale and waits a random 2..5 frames in action 4 (timer_start_jump_d) before the
 * jump (charge_release_start_jump_arc_d). The jump is 40 px high. */
u32 random_pause_jump_c(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(4, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = timer_start_jump_d;
    }
    else
    {
        self->state = charge_release_start_jump_arc_d;
    }
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

/* Jump set-up for the party member in slot -2 (gParty entry 1, 0x3C bytes each; called by
 * dispatch_slot_random_pause_jump): animation gLuigiSoloAttacks, takes the member's
 * jumpScale and waits a random 5..15 frames in action 4 (timer_start_jump_c) before the
 * jump (charge_release_start_jump_arc_c). The jump is 40 px high. */
u32 random_pause_jump_d(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = timer_start_jump_c;
    }
    else
    {
        self->state = charge_release_start_jump_arc_c;
    }
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

/* Starts the rising half of a charge-release jump: frees slot 0x2B, gives the actor an upward speed
   of -0x48, plays sprite action 5 with image SPRITE_LUIGI, holds the animation on its last frame, and
   hands over to charge_release_arc_rise_c. */
void charge_release_start_jump_arc_c(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = charge_release_arc_rise_c;
}

/* Jump-arc timer step: counts the timer down one frame. When it reaches zero, sets the pose result to
   0x10 and starts the jump arc (charge_release_start_jump_arc_c). */
void timer_start_jump_c(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        charge_release_start_jump_arc_c(self);
    }
}

/* Starts the charge-release jump (variant d): plays sound 0x2B, gives the actor an upward speed of
   -0x58, switches it to sprite action 5 with pose mode 1, and moves it on to charge_release_arc_rise_d. */
void charge_release_start_jump_arc_d(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = charge_release_arc_rise_d;
}

/* Counts obj->timer down one frame at a time. When it runs out, sets the pose result to 0x10 and starts
 * the charge-release jump arc. */
void timer_start_jump_d(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        charge_release_start_jump_arc_d(self);
    }
}

/* Picks the random pause-then-jump state from the actor's slot: slot -1 starts
   random_pause_jump_c, slot -2 starts random_pause_jump_d (other slots start nothing).
   The callback becomes on_arrive. Returns 1. */
u32 dispatch_slot_random_pause_jump(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
    {
        random_pause_jump_c(self);
    }
    else if (slot == -2)
    {
        random_pause_jump_d(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Rises along the release arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to charge_release_arc_land_c, unless try_park_in_slot parks the actor;
   otherwise starts action 6 with the SPRITE_LUIGI argument, sets the pose mode to 1 and the phase to 1. */
void charge_release_arc_rise_c(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = charge_release_arc_land_c;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Rising phase of a charge-release jump: each frame adds speed to the height offset dh (h = baseZ + dh). When
 * dh reaches zero the actor lands: it parks in its slot if try_park_in_slot allows, otherwise it plays the
 * landing action and sets pose mode 1. */
void charge_release_arc_rise_d(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = jump_arc_land;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Landing part of the charge-release arc: each frame adds speed to dh and sets h = baseZ + dh, until h
 * reaches the ground. Then it plays landing action 8 (flag SPRITE_LUIGI) with pose mode 1 and waits for the
 * pose to show the landing (visible_action_204d). */
void charge_release_arc_land_c(struct Actor *self)
{
    s32 newH;

    self->dh += self->dhStep;
    newH = self->baseZ + self->dh;
    self->posZ = newH;
    if (newH <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = visible_action_204d;
    }
}

/* One step of a jump arc: adds the vertical speed to dh and draws the actor at baseZ + dh. Once the height
 * reaches the ground, the actor lands: it stops the arc, plays landing animation 0x2000 and holds its last
 * frame, then hands over to visible_action_2000. */
void jump_arc_land(struct Actor *self)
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
        self->state = visible_action_2000;
    }
}

/* Waits for the landing pose to finish, then starts action 0 of animation SPRITE_LUIGI and clears the state. */
void visible_action_204d(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Ends the hero's hold once its sprite's animation has finished: plays action 0x2000 and returns the body
 * to state 0. */
void visible_action_2000(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
