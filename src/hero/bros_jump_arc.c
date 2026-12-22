/* Hero jump arcs for the held-object fall, hold jumps and random jumps: rise, landing and finish
 * checks. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_jump_arc.h"
#include "system/agb_main.h"
#include "hero/bros_orbit.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "globals.h"

// Rising half of hero A's jump while holding something (images 0x2000, button A): the rise above baseZ (dh)
// moves by the vertical speed each frame, and holding A eases the speed toward the fall speed -0x7A by 10/256
// of the gap per frame instead of setting it at once. Once the rise is back at or below 0 it shows the
// falling action 6 in play mode 1 and goes on in fall_a.
void enter_fall_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->dh <= 0)
    {
        sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->touchFlags.bits.contact = CONTACT_JUMP;
        self->state = fall_a;
    }
}

/* Falling with the fall offset (dh) and speed of a held actor. While button A (keys bit 0) is
   held the speed eases toward -0x7A; released, it is -0x7A at once. On reaching the ground height
   it lands: phase 0, the landing sprite action, and the next state. */
void fall_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = hold_orbit_finish_if_pose_visible_d;
    }
}

// Rising half of hero B's jump while holding something (images SPRITE_LUIGI, button B): the rise above baseZ
// (dh) moves by the vertical speed each frame, and holding B eases the speed toward the fall speed -0x7A by
// 10/256 of the gap per frame instead of setting it at once. Once the rise is back at or below 0 it shows the
// falling action 6 in play mode 1 and goes on in fall_b.
void enter_fall_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->dh <= 0)
    {
        sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->touchFlags.bits.contact = CONTACT_JUMP;
        self->state = fall_b;
    }
}

/* One frame of a held object's fall under button B: it moves by its speed, and the speed
 * eases toward the terminal fall speed -0x7A while B is held (it snaps there when released).
 * On reaching the ground it plays the landing pose (0x204D) and switches to the
 * hold_orbit_finish_if_pose_visible_c state. */
void fall_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = hold_orbit_finish_if_pose_visible_c;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the
 * actor stops here. */
void hold_orbit_finish_if_pose_visible_c(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Once the object's animation has ended, sets sprite action 0 with image 0x2000 and clears the state, which
 * ends the orbit step. */
void hold_orbit_finish_if_pose_visible_d(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Starts the jump state that matches the actor's slot: slot -1 begins jump "d", slot -2
   begins jump "c" (other slots start nothing). Then the actor's callback becomes on_arrive. Returns 1. */
s32 dispatch_slot_jump(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        slot_begin_d(self);
    }
    else if (self->part->id == PART_ID_LUIGI)
    {
        slot_begin_c(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Starts the jump-arc state for a hold actor: its animation is gLuigiSoloAttacks, the two flag bits 5-6 are
 * cleared, and the damage scale is Luigi's jumpScale. */
s32 slot_begin_c(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = hold_orbit_start_jump_arc_c;
    return 1;
}

/* Starts the "d" jump-orbit: sets its animation to gMarioSoloAttacks, clears the object's two switch bits,
   takes over Mario's jumpScale, and moves to hold_orbit_start_jump_arc_d. */
s32 slot_begin_d(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = hold_orbit_start_jump_arc_d;
    return 1;
}

/* Jumps off, 28 px high: plays sound 0x2B and the jump action and goes on with hold_orbit_arc_rise_c. */
void hold_orbit_start_jump_arc_c(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x48);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_orbit_arc_rise_c;
}

/* Jumps off, 28 px high: plays sound 0x2B and the jump action and goes on with hold_orbit_arc_rise_d. */
void hold_orbit_start_jump_arc_d(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x58);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_orbit_arc_rise_d;
}

/* Rises along the orbit arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to hold_orbit_arc_land_c, unless try_park_in_slot parks the actor;
   otherwise starts action 6, sets the pose mode to 1 and the phase to 1. */
void hold_orbit_arc_rise_c(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_orbit_arc_land_c;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the rising hold-orbit arc: adds the speed to dh and moves the height to match.
   Once dh reaches zero the object lands: it parks in a free slot if it can, otherwise it plays
   sprite action 6 in hold mode 1 and is marked in phase 1. */
void hold_orbit_arc_rise_d(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_orbit_arc_land_d;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the falling end of the hold-orbit arc: adds the speed to the vertical offset dh and
 * sets the height from it. When the height reaches the ground, the actor snaps onto it, leaves the
 * arc phase (phase 0), plays sprite action 8 and waits in hold_orbit_finish_if_pose_visible_e. */
void hold_orbit_arc_land_c(struct Actor *self)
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
        self->state = hold_orbit_finish_if_pose_visible_e;
    }
}

/* One frame of the landing: the vertical speed is added to dh and the height follows it. When
   the height reaches the ground, the phase is cleared, the object snaps onto the ground,
   plays action 8 and waits in finish_if_pose_visible_f. */
void hold_orbit_arc_land_d(struct Actor *self)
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
        self->state = finish_if_pose_visible_f;
    }
}

/* Once the pose's animation is done, plays sprite action 0 with image SPRITE_LUIGI and clears the state so
 * the actor stops here. */
void hold_orbit_finish_if_pose_visible_e(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Waits for the pose's flag 8 (its animation has finished). Then plays action 0 with 0x2000 and
 * clears the state. */
void finish_if_pose_visible_f(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Starts a random jump for the list slot the actor's data names: slot -1 uses
   random_jump_setup_list_slot_b, slot -2 uses random_jump_setup_list_slot_a. Any
   other slot does nothing here. Then the arrival callback is set to on_arrive. */
s32 dispatch_slot_list(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        random_jump_setup_list_slot_b(self);
    }
    else if (self->part->id == PART_ID_LUIGI)
    {
        random_jump_setup_list_slot_a(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Starts the random jump for the list slot of Luigi (gParty's second hero record): uses the
 * animation gLuigiSoloAttacks, takes over his jumpScale and sets the first jump state. */
u32 random_jump_setup_list_slot_a(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = random_jump_start_jump_arc_a;
    return 1;
}

/* Starts the random jump for the list slot of Mario (gParty's first hero record): uses the
 * animation gMarioSoloAttacks, takes over his jumpScale and sets the first jump state. */
u32 random_jump_setup_list_slot_b(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = random_jump_start_jump_arc_b;
    return 1;
}

/* Jumps off, 28 px high: plays sound 0x2B and the jump action and goes on with random_jump_arc_rise_a. */
void random_jump_start_jump_arc_a(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0xAC);
    self->dhStep = -0xAC;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = random_jump_arc_rise_a;
}

/* Jumps off, 28 px high: plays sound 0x2B and the jump action and goes on with random_jump_arc_rise_b. */
void random_jump_start_jump_arc_b(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0xBC);
    self->dhStep = -0xBC;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = random_jump_arc_rise_b;
}

/* Rising part of a random jump: the vertical speed (dh) grows by speed each frame and the height
 * follows it. When dh is no longer positive the apex is past: the arc switches to
 * random_jump_arc_land_a, unless try_park_in_slot takes the actor. Otherwise it plays action 6
 * and sets the pose and phase flags. */
void random_jump_arc_rise_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = random_jump_arc_land_a;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Rising part of a random jump: dh (height above baseZ) changes by speed each frame. When it reaches zero the
 * actor switches to random_jump_arc_land_b, unless try_park_in_slot takes it. Otherwise it plays the fall
 * action and holds the pose's last frame. */
void random_jump_arc_rise_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = random_jump_arc_land_b;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the landing part of the random jump arc (the _a variant uses sprite image SPRITE_LUIGI):
   adds the speed to dh and moves the height to match. When the height reaches the ground it clears
   phase, snaps to the ground, plays sprite action 8 and waits for the pose to show its flag
   (random_jump_finish_if_pose_visible_a). */
void random_jump_arc_land_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = random_jump_finish_if_pose_visible_a;
    }
}

/* One step of the falling part of a random jump: adds the speed to the fall offset dh and sets the
   height. At the ground it lands (phase 0), snaps to the floor and plays the landing action, then waits
   in random_jump_finish_if_pose_visible_b. */
void random_jump_arc_land_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = random_jump_finish_if_pose_visible_b;
    }
}

/* Landing wait of the _a jump: once the pose's animation has reached its end (visible), plays sprite
 * action 0 with image SPRITE_LUIGI and drops the state. */
void random_jump_finish_if_pose_visible_a(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Once the pose's animation has ended, starts idle action 0 with sprite arg 0x2000 and clears the state. */
void random_jump_finish_if_pose_visible_b(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Starts a hero actor's hold, chosen by which hero the actor is: Mario (PART_ID_MARIO) uses
 * begin_hold_b, Luigi (PART_ID_LUIGI) uses begin_hold_a. Then the actor's callback becomes on_arrive. */
u32 dispatch_slot_begin_hold(struct Actor *self)
{
    s16 slot;

    slot = self->part->id;
    if (slot == PART_ID_MARIO)
    {
        begin_hold_b(self);
    }
    else if (slot == PART_ID_LUIGI)
    {
        begin_hold_a(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Starts the hold for a hero: takes the hero's party value into the actor's slot value, clears the two
   switches, plays the wind-up in Luigi's animation set and hands over to random_jump_timer_arc_c. */
u32 begin_hold_a(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 0x60;
    self->work.swing.wait = 1;
    self->state = random_jump_timer_arc_c;
    return 1;
}

/* Starts the hold b step: sets the hold animation (gMarioSoloAttacks), clears the switches, takes over
 * Mario's jumpScale, plays action 4 at 0x2000, sets the pose
 * result to 0x60 and a one-frame timer, then moves on to random_jump_timer_arc_d. */
u32 begin_hold_b(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 0x60;
    self->work.swing.wait = 1;
    self->state = random_jump_timer_arc_d;
    return 1;
}

/* Wind-up state: counts the actor's timer down one frame at a time. When it runs out, sets the pose
 * animation speed to 0x10 and starts the jump arc (random_jump_start_jump_arc_c). */
void random_jump_timer_arc_c(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        random_jump_start_jump_arc_c(self);
    }
}

/* Counts the jump timer down one frame; when it runs out, sets the pose result to 0x10 and starts jump arc
 * d. */
void random_jump_timer_arc_d(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        random_jump_start_jump_arc_d(self);
    }
}

/* Jumps off, 28 px high: plays sound 0x2B and the jump action and goes on with random_jump_arc_rise_c. */
void random_jump_start_jump_arc_c(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x2B);
    self->dhStep = -0x2B;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = random_jump_arc_rise_c;
}

/* Jumps off, 28 px high: plays sound 0x2B and the jump action and goes on with random_jump_arc_rise_d. */
void random_jump_start_jump_arc_d(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x2F);
    self->dhStep = -0x2F;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = random_jump_arc_rise_d;
}

/* One frame of the rising random-jump arc, the variant that lands with sprite image SPRITE_LUIGI (the _d
   variant uses SPRITE_MARIO): adds the speed to dh and moves the height to match. Once dh reaches zero the
   object lands: it switches to random_jump_arc_land_c, parks in a free slot if it can, otherwise it
   plays sprite action 6 and is marked in phase 1. */
void random_jump_arc_rise_c(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = random_jump_arc_land_c;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the rising random-jump arc: adds the speed to dh and moves the height to match.
   Once dh reaches zero the object lands: it parks in a free slot if it can, otherwise it plays
   sprite action 6 and is marked in phase 1. */
void random_jump_arc_rise_d(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = random_jump_arc_land_d;
        if (try_park_in_slot(self) == 0)
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of a random jump's arc coming down: the vertical speed (dh) is added to the height above
 * the base. When the height reaches the floor stored at data+0xE0, the arc stops, the object plays
 * action 8 (with sound SPRITE_LUIGI) and moves on to random_jump_finish_if_pose_visible_c. */
void random_jump_arc_land_c(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = random_jump_finish_if_pose_visible_c;
    }
}

/* Landing step of a random jump (variant d, Mario's animation base): adds speed to dh and moves the
 * height to match. Once the height reaches the floor (ActorData.ground) the actor lands: its phase is
 * cleared, it snaps to the floor, plays the landing action and hands over to
 * random_jump_finish_if_pose_visible_d. */
void random_jump_arc_land_d(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = random_jump_finish_if_pose_visible_d;
    }
}

/* Luigi's landing finish: once the landing animation's pose has ended, plays the stand action
 * (sprite_set_action action 0) on Luigi's animation set and returns the state to idle. */
void random_jump_finish_if_pose_visible_c(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Mario's landing finish: once the landing animation's pose has ended, plays the stand action
 * (HERO_STAND) on Mario's animation set and returns the state to idle. */
void random_jump_finish_if_pose_visible_d(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
