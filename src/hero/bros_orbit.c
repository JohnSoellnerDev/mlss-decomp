/* Hero orbit moves: the child swung round the hero, the jump-orbit and hold-orbit states, with
 * their wind-up, release and landing. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/actor_touch_flags.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_jump_arc.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "globals.h"

typedef s32 (*MathFunc)(s32, s32);

/* Data.slot of the two heroes: the bitwise NOT of their gParty index */

// Shared epilogue of an action: unlock the data slot, drop the child, reset the pose and
// return to action 0. Inlined into its callers (the argument order of the call differs from
// a plain call).
static inline void actor_end_action(struct Actor *self)
{
    if (self->mode.bits.side == SIDE_HERO)
    {
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 0;
        if (self->child != NULL)
        {
            obj_release(self->child);
            self->child = NULL;
        }
        self->sprite->oam.bits.flipX = 0;
        self->sprite->flags.bits.hold = 0;
        self->sprite->animSpeed = 0x10;
        sprite_set_action(self, 0, -1, 0);
        self->state = NULL;
    }
}

/*
 * Starts a hero's move with the handler for the battle's current mode and the hero's status:
 * gWorld brosFlags bits 7 (0x80) and 4 (0x10) pick one of four handler sets, and within a set the
 * hero's STATUS_HEAVY / STATUS_LIGHT pick the variant.
 * The plain case sets up hero A's (slot -1) or hero B's (slot -2) move here and arrives through
 * on_arrive. Returns 1 (handled).
 */
s32 dispatch_slot_by_flags(struct Actor *self)
{
    if (gWorld->brosFlags.bits.carrying)
    {
        if (gWorld->brosFlags.bits.showButtons)
        {
            if ((self->part->status & STATUS_HEAVY) != 0)
                return dispatch_slot_random_jump_b(self);
            if ((self->part->status & STATUS_LIGHT) != 0)
                return dispatch_slot_random_pause_jump(self);
            return dispatch_slot_random_jump_a(self);
        }
        if ((self->part->status & STATUS_HEAVY) != 0)
            return charge_release_dispatch_slot_random_jump(self);
        if ((self->part->status & STATUS_LIGHT) != 0)
            return hold_decay_dispatch_slot_pause_jump(self);
        return random_jump_dispatch_slot_random_jump(self);
    }
    if (gWorld->brosFlags.bits.showButtons)
    {
        if ((self->part->status & STATUS_HEAVY) != 0)
            return dispatch_slot_list(self);
        if ((self->part->status & STATUS_LIGHT) != 0)
            return dispatch_slot_begin_hold(self);
        return dispatch_slot_jump(self);
    }
    if ((self->part->status & STATUS_HEAVY) != 0)
        return jump_orbit_dispatch_slot_pause_jump(self);
    if ((self->part->status & STATUS_LIGHT) != 0)
        return dispatch_slot_hold(self);
    if (self->part->id == PART_ID_MARIO)
        jump_orbit_setup_list_slot_b(self);
    else if (self->part->id == PART_ID_LUIGI)
        jump_orbit_setup_list_slot_a(self);
    self->handler68 = on_arrive;
    return 1;
}

/* At the top of a hero's jump: a hero with GEAR_EFFECT_FLOAT_JUMP whose button is held (A for
   Mario, B for Luigi) hangs there: action 0xF for up to 12 frames, its current state saved in
   gWorld's savedState until slot_wait_then_resume brings it back. Returns 1 if the hero was parked. */
u8 try_park_in_slot(struct Actor *self)
{
    if (self->part->gearEffect[2] != GEAR_EFFECT_FLOAT_JUMP)
        return 0;
    if (self->part->id == PART_ID_MARIO)
    {
        if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
            return 0;
        sprite_set_action(self, 0xF, -1, 0);
    }
    else
    {
        if ((gSys.keys[1].held & B_BUTTON) == 0)
            return 0;
        sprite_set_action(self, 0xF, -1, 0);
    }
    self->timer = 0xC;
    gWorld->savedState[~self->part->id] = self->state;
    self->state = slot_wait_then_resume;
    return 1;
}

/* State of a hero parked by try_park_in_slot: waits while its button (A for Mario, B for Luigi)
   stays held, at most `timer` frames, then plays action 6 and goes back to the state it had. */
void slot_wait_then_resume(struct Actor *self)
{
    s32 button;
    u16 held;

    if (self->timer > 0)
    {
        self->timer--;
        if (self->part->id == PART_ID_MARIO)
        {
            held = gSys.keys[1].held;
            button = A_BUTTON;
        }
        else
        {
            held = gSys.keys[1].held;
            button = B_BUTTON;
        }
        if ((button & held) != 0)
            return;
    }
    sprite_set_action(self, 6, -1, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = gWorld->savedState[~self->part->id];
    gWorld->savedState[~self->part->id] = NULL;
}

/*
 * Sets up a hero's orbit move with the handler for the battle's current mode and the hero's
 * status, like dispatch_slot_by_flags: gWorld brosFlags bit 7 (0x80) picks the handler set, and the
 * hero's STATUS_HEAVY / STATUS_LIGHT pick the variant. The plain case clears skipHurt and hitOnce,
 * takes over the hero's hammerScale and
 * spawns the orbit child next (dispatch_slot_spawn_ext), ending through end_action. Returns 1.
 */
s32 setup_slot_by_flags(struct Actor *self)
{
    u32 *dest;
    if (gWorld->brosFlags.bits.carrying)
    {
        if ((self->part->status & STATUS_HEAVY) != 0)
            return charge_release_setup_slot_state(self);
        if ((self->part->status & STATUS_LIGHT) != 0)
            return hold_decay_setup_slot_state(self);
        return random_jump_setup_slot_spawn(self);
    }
    if ((self->part->status & STATUS_HEAVY) != 0)
        return jump_orbit_setup_slot_spawn(self);
    if ((self->part->status & STATUS_LIGHT) != 0)
        return list_slot_start(self);
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    dest = &self->part->damageScale;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = dispatch_slot_spawn_ext;
    self->handler68 = end_action;
    return 1;
}

/* Ends the actor's current action if its action kind is set. Returns 1 when an
   action was ended this call, 0 when there was none to end. */
s32 poll_action_end(struct Actor *self)
{
    if (self->mode.bits.hold == 0)
        return 0;
    actor_end_action(self);
    return 1;
}

// Action state: waits for the pose's done flag (0x8, its animation has finished) and ends the
// action then, unless poll_action_end has already ended it because a cancel was requested.
void end_action_if_done(struct Actor *self)
{
    if (poll_action_end(self) == 0 && self->sprite->flags.bits.animDone)
        actor_end_action(self);
}

// Starts the first orbit move: spawns the orbiting child at obj's base point (in whole pixels), in action
// mode 3 with its box bytes (boxMinX-boxMaxY: -10, 8, -10, 10, -12, 4), aiming at obj's base X and its own
// base height, with animation gMarioSoloAttacksHammer and on_arrive as its callback. Then resets the timer, clears slot
// value 0x7C and runs the first wind-up frame (orbit_slots_orbit_step_a).
void orbit_slots_spawn_orbit_child(struct Actor *self)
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
    orbit_slots_orbit_step_a(self);
}

/* Charge wind-up, one frame (timer = frames so far): while the button (obj->mask) is held, steps
   animation 0x2025 through frames 0-3 (at timer 0, 2, 4 and 6) with the pose held, and at timer 7
   sets flag 0x40000000 in both of the current state's flag words. At timer 8 the wind-up is
   complete: action 1, timer reset and on to hold_then_orbit. Letting go earlier doubles the timer
   and hands over to orbit_slots_orbit_step_b, which winds back down. */
void orbit_slots_orbit_step_a(struct Actor *self)
{
    self->state = orbit_slots_orbit_step_a;
    if (poll_action_end(self) == 0)
    {
        if (self->timer == 0)
            sprite_set_action(self, 0, 0x2025, 0);
        if (self->timer == 2)
            sprite_set_action(self, 0, 0x2025, 1);
        if (self->timer == 4)
            sprite_set_action(self, 0, 0x2025, 2);
        if (self->timer == 6)
            sprite_set_action(self, 0, 0x2025, 3);
        if (self->timer == 7)
            set_cur_flags_both(0x40000000);
        if (self->timer != 8)
        {
            if ((gSys.keys[1].held & self->work.swing.button) == 0)
            {
                /* let go too early */
                self->timer *= 2;
                self->state = orbit_slots_orbit_step_b;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 1, 0, 0);
            self->sprite->flags.bits.mode = ANIM_LOOP;
            self->timer = 0;
            self->state = hold_then_orbit;
        }
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Charge let go too early (after orbit_slots_orbit_step_a doubled the timer): winds animation 0x2025
   back down, the timer falling by 2 a frame and showing frame 2, 1, then 0 (only frames the wind-up
   reached), the pose held between steps. Once the timer runs out it plays action 4 once at frame
   time 0xC0 / 8 and ends the action when it is done. */
void orbit_slots_orbit_step_b(struct Actor *self)
{
    s32 charge;

    self->state = orbit_slots_orbit_step_b;
    if (poll_action_end(self) != 0)
        return;
    charge = self->timer;
    if (charge < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = end_action_if_done;
        return;
    }
    /* pose->count: the frame the wind-up got to */
    if (charge <= 3)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (charge <= 7)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (charge <= 11)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

/* Charge state after orbit_slots_orbit_step_a: while the button (obj->mask) is held the timer counts
   up and the pose's hold flag goes off after 24 frames. Letting go starts the orbit (child angle
   0xB400, speed -0x1CC; orbit_position_a). Held past 49 frames, the charge fails (action 5,
   set_cur_flags_both); a hero with GEAR_EFFECT_HAMMER_GRIP instead waits there until gWorld->busyKinds is 1, then
   cancels with action 4. */
void hold_then_orbit(struct Actor *self)
{
    if (poll_action_end(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = orbit_position_a;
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
                self->sprite->flags.bits.hold = 0;
                self->state = end_action_if_done;
                return;
            }
            self->timer = 50;
            return;
        }
        sprite_set_action(self, 5, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->flags.bits.hold = 0;
        self->state = end_action_if_done;
        set_cur_flags_both(0x40000000);
        return;
    }
    if (self->timer > 24)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

/* One frame of orbit a: swings the child around a circle above obj's base point (child angle
 * swing.angle += its speed swing.spin, the speed bent by 0xC00 towards obj's facing), steps obj's
 * animation 0x2025 through frames 1-5, and at step 7 releases the child (action mode 3),
 * locks obj's data and goes on to finish_orbit. */
void orbit_position_a(struct Actor *self)
{
    struct Actor *child;
    s32 *angle;
    s32 *speed;
    const s16 *cosTable;
    s32 wrapped;
    s32 tableIdx;
    s32 centerH;

    if (poll_action_end(self) != 0)
        return;
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    angle = &child->work.swing.angle;
    speed = &child->work.swing.spin;
    *angle += *speed;
    wrapped = DIV(*angle, 360);
    cosTable = gCosineTable;
    tableIdx = wrapped & 0xFF;
    child->posX = self->baseX + (*(cosTable + tableIdx) / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (*(&gSineTable[tableIdx]) / 64) * 22;
    *speed = self->sprite->oam.bits.flipX ? *speed + 0xC00 : *speed - 0xC00;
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
        child->mode.bits.side = SIDE_OUT; // release the child
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = finish_orbit;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* After orbit_position_a has thrown the child: unlocks obj's data again, then ends the action
 * once 24 more frames have passed (unless poll_action_end ends it first). */
void finish_orbit(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (poll_action_end(self) == 0 && self->timer++ > 23)
        actor_end_action(self);
}

/* Start of the second orbit move: spawns the child the actor holds at its base position (action
 * mode 3, hit box x -10/8, y -10/10, h -12/4, animation gMarioSoloAttacksHammer, on_arrive when it lands), plays
 * sound 0x7C and runs the wind-up, orbit_slots_orbit_step_c, from frame 0. */
void orbit_slots_spawn_orbit_child_b(struct Actor *self)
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
    orbit_slots_orbit_step_c(self);
}

/* Wind-up of the second orbit move (animation 0x2054): while the button (obj->mask) is held, the
   timer counts up and shows wind-up frames 0-3 every 3 frames (frame 11 sets the 0x40000000 flag).
   At frame 12 the wind-up is complete and hold_then_orbit_b takes over; letting go earlier hands the
   timer (scaled by 3) to orbit_slots_orbit_step_d, which winds the animation back down. */
void orbit_slots_orbit_step_c(struct Actor *self)
{
    self->state = orbit_slots_orbit_step_c;
    if (poll_action_end(self) == 0)
    {
        if (self->timer == 0)
            sprite_set_action(self, 0, 0x2054, 0);
        if (self->timer == 3)
            sprite_set_action(self, 0, 0x2054, 1);
        if (self->timer == 6)
            sprite_set_action(self, 0, 0x2054, 2);
        if (self->timer == 9)
            sprite_set_action(self, 0, 0x2054, 3);
        if (self->timer == 11)
            set_cur_flags_both(0x40000000);
        if (self->timer != 12)
        {
            if ((gSys.keys[1].held & self->work.swing.button) == 0)
            {
                /* let go early: wind back down */
                self->timer *= 3;
                self->state = orbit_slots_orbit_step_d;
                return;
            }
        }
        else
        {
            /* fully wound up */
            sprite_set_action(self, 1, 0, 0);
            self->sprite->flags.bits.mode = ANIM_LOOP;
            self->timer = 0;
            self->state = hold_then_orbit_b;
        }
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Let-go state of orbit_slots_orbit_step_c's wind-up (timer = wind-up frames * 3): plays animation
   0x2054 back down, frame 2, 1 then 0 (each only if pose->count has it), as the timer counts down
   by 3 a frame. Past 0 the move is cancelled: action 4, pose mode 1 with result 0xC0 / 12, and
   end_action_if_done takes over. */
void orbit_slots_orbit_step_d(struct Actor *self)
{
    s32 windup;

    self->state = orbit_slots_orbit_step_d;
    if (poll_action_end(self) != 0)
        return;
    windup = self->timer;
    if (windup < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->sprite->animSpeed = DIV(0xC0, 0xC);
        self->sprite->flags.bits.hold = 0;
        self->state = end_action_if_done;
        return;
    }
    if (windup <= 8)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2054, 0);
    }
    else if (windup <= 17)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2054, 1);
    }
    else if (windup <= 26)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2054, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 3;
}

static inline void clear_switches(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
}

/* Waits while the button (keyMask) is held. On release it starts orbit b: the child starts half a
 * turn round at angle speed 0xA00 and obj goes on to orbit_position_b. Held for more than 0x2C
 * frames the move fails: a hero with GEAR_EFFECT_HAMMER_GRIP waits there unless gWorld->busyKinds is 1
 * (then action 4 with pose result 0xC0 / 12), any other takes action 5 and sets the both-heroes
 * flag 0x40000000. Past 0x1D frames the pose's hold bit is cleared. */
void hold_then_orbit_b(struct Actor *self)
{
    if (poll_action_end(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
        self->state = orbit_position_b;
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
                self->sprite->flags.bits.hold = 0;
                self->state = end_action_if_done;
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
            self->sprite->flags.bits.hold = 0;
            self->state = end_action_if_done;
            set_cur_flags_both(0x40000000);
        }
        return;
    }
    if (self->timer > 0x1D)
        self->sprite->flags.bits.hold = 0;
    self->timer++;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (child angle swing.angle += its speed swing.spin, the speed bent towards obj's facing), steps obj's
 * animation 0x2054 through frames 1-5, and at step 9 releases the child (action mode 3), locks
 * obj's data and goes on to finish_orbit_b. */
void orbit_position_b(struct Actor *self)
{
    struct Actor *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (poll_action_end(self) != 0)
        return;
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    angle = DIV(child->work.swing.angle, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->posX = self->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin += -0x998;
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
        self->state = finish_orbit_b;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
        return;
    }
    self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
    self->timer++;
}

static inline void finish_pose_and_action(struct Actor *self)
{
    self->sprite->oam.bits.flipX = 0;
    self->sprite->flags.bits.hold = 0;
    self->sprite->animSpeed = 0x10;
    sprite_set_action(self, 0, -1, 0);
}

/* After orbit_position_b has thrown the child: unlocks obj's data again, then, once 28 more
 * frames have passed (unless poll_action_end ends it first), ends the action like
 * actor_end_action: drops the child, resets the pose and returns to action 0. */
void finish_orbit_b(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (poll_action_end(self) == 0)
    {
        if (self->timer++ > 0x1B)
        {
            if (self->mode.bits.side == SIDE_HERO)
            {
                if (self->part != NULL)
                    self->part->battleFlags.bits.locked = 0;
                if (self->child != NULL)
                {
                    obj_release(self->child);
                    self->child = NULL;
                }
                finish_pose_and_action(self);
                self->state = NULL;
            }
        }
    }
}

// Rising half of hero A's jump (button A; enter_jump_arc_fall_b is hero B's with B): the rise above baseZ
// (dh) moves by the vertical speed each frame, and holding A eases the speed toward the fall speed -0x7A by
// 10/256 of the gap per frame (a higher jump); without it the speed is -0x7A at once. Once back down at baseZ
// it takes the falling action 6 (images 0x2000) in play mode 1, sets flag phase 1 and falls the rest of the
// way in jump_arc_fall_a.
void enter_jump_arc_fall_a(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->dh > 0)
        return;
    sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = jump_arc_fall_a;
}

// Falling half of hero A's jump (images 0x2000, button A; jump_arc_fall_b is hero B's with B): the rise above
// baseZ (dh) moves by the vertical speed each frame. Holding A eases the speed toward the fall speed -0x7A by
// 10/256 of the gap per frame, a floatier fall; without it the speed is -0x7A at once. On reaching the ground
// it lands there with action 8 in play mode 1 and waits in jump_orbit_finish_if_pose_visible_e.
void jump_arc_fall_a(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->posZ > self->part->homeZ)
        return;
    self->touchFlags.bits.contact = CONTACT_BODY;
    self->posZ = self->part->homeZ;
    sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = jump_orbit_finish_if_pose_visible_e;
}

// Rising half of hero B's jump (button B; enter_jump_arc_fall_a is hero A's with A): the rise above baseZ
// (dh) moves by the vertical speed each frame, and holding B eases the speed toward the fall speed -0x7A by
// 10/256 of the gap per frame (a higher jump); without it the speed is -0x7A at once. Once back down at baseZ
// it takes the falling action 6 (images SPRITE_LUIGI) in play mode 1, sets flag phase 1 and falls the rest of
// the way in jump_arc_fall_b.
void enter_jump_arc_fall_b(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->dh > 0)
        return;
    sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = jump_arc_fall_b;
}

// Falling half of hero B's jump (images SPRITE_LUIGI, button B; jump_arc_fall_a is hero A's with A): the rise
// above baseZ (dh) moves by the vertical speed each frame. Holding B eases the speed toward the fall speed
// -0x7A by 10/256 of the gap per frame, a floatier fall; without it the speed is -0x7A at once. On reaching
// the ground it lands there with action 8 in play mode 1 and waits in finish_fall.
void jump_arc_fall_b(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->posZ > self->part->homeZ)
        return;
    self->touchFlags.bits.contact = CONTACT_BODY;
    self->posZ = self->part->homeZ;
    sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = finish_fall;
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the
 * actor stops here. */
void finish_fall(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Waits for the current pose's animation to finish (SPRITE_ANIM_DONE), then starts idle action 0
   with sprite arg 0x2000 and clears the state. */
void jump_orbit_finish_if_pose_visible_e(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Spawns the orbit child for the actor's slot: slot -1 uses the first variant, any other slot the _b one. */
void dispatch_slot_spawn_ext(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        orbit_slots_spawn_orbit_child(self);
    else
        orbit_slots_spawn_orbit_child_b(self);
}

/* Ends an action in mode 1: unlocks the actor's data, releases its child, clears the pose's
   turn and hold bits, sets the pose result to 0x10 and returns the actor to sprite action 0
   with no state. */
void end_action(struct Actor *self)
{
    if (self->mode.bits.side == SIDE_HERO)
    {
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 0;
        if (self->child != NULL)
        {
            obj_release(self->child);
            self->child = NULL;
        }
        self->sprite->oam.bits.flipX = 0;
        self->sprite->flags.bits.hold = 0;
        self->sprite->animSpeed = 0x10;
        sprite_set_action(self, 0, -1, 0);
        self->state = NULL;
    }
}

/* Starts the jump-orbit setup for slot A: uses the animation table gLuigiSoloAttacks, clears the actor's
   switches, takes over Luigi's jumpScale, and
   moves the actor on to jump_orbit_start_jump_arc_a. Returns 1. */
s32 jump_orbit_setup_list_slot_a(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    self->state = jump_orbit_start_jump_arc_a;
    return 1;
}

/* Sets up the second jump-orbit actor: its animation is gMarioSoloAttacks, the damage scale is Mario's
   jumpScale, and its jump is 40 px high.
   The state moves on to jump_orbit_start_jump_arc_b. */
s32 jump_orbit_setup_list_slot_b(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    self->state = jump_orbit_start_jump_arc_b;
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

/* Jumps off, 40 px high: plays sound 0x2B and the jump action and goes on with jump_orbit_arc_rise_a. */
void jump_orbit_start_jump_arc_a(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x48);
    self->dhStep = -0x48;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = jump_orbit_arc_rise_a;
}

/* Starts the jump arc: plays sound 0x2B, sets the upward speed to -0x58, plays action 5, sets
 * the pose's mode to 1 and moves on to jump_orbit_arc_rise_b. */
void jump_orbit_start_jump_arc_b(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = jump_orbit_arc_rise_b;
}

/* Rising part of a jump arc: dh (vertical speed) grows by speed each frame and the height follows
 * it. While dh is positive the actor keeps climbing. Once it is not, the apex is past and the arc
 * switches to jump_orbit_arc_land_a, unless try_park_in_slot takes the actor, in which case it
 * plays action 6 and sets the pose and phase flags. */
void jump_orbit_arc_rise_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh > 0)
        return;
    self->state = jump_orbit_arc_land_a;
    if (try_park_in_slot(self) == 0)
    {
        sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->touchFlags.bits.contact = CONTACT_JUMP;
    }
}

/* Rise of a jump arc: each frame adds speed to dh (the height offset above baseZ) and sets
 * h = baseZ + dh. While dh is above 0 the arc keeps rising. Otherwise it goes on to jump_orbit_arc_land_b,
 * and if the hero can't park in a slot it starts action 6 with pose mode 1 and phase 1. */
void jump_orbit_arc_rise_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh > 0)
        return;
    self->state = jump_orbit_arc_land_b;
    if (try_park_in_slot(self) == 0)
    {
        sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->touchFlags.bits.contact = CONTACT_JUMP;
    }
}

/* Landing part of a jump arc: each frame adds speed to dh and sets h = baseZ + dh, until h reaches the
 * ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the landing
 * (jump_orbit_finish_if_pose_visible_a). */
void jump_orbit_arc_land_a(struct Actor *self)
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
        self->state = jump_orbit_finish_if_pose_visible_a;
    }
}

/* Landing step of an orbit jump: add the fall speed to the height offset dh, then when the actor
 * reaches the ground, snap it onto it, play the landing action and hand over to the pose-visible check. */
void jump_orbit_arc_land_b(struct Actor *self)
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
        self->state = jump_orbit_finish_if_pose_visible_b;
    }
}

/* Waits for the landing pose's animation to finish (SPRITE_ANIM_DONE), then sets the actor back
 * to its standing image SPRITE_LUIGI (action 0) and clears its state so it stops waiting. */
void jump_orbit_finish_if_pose_visible_a(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Once the pose's animation has ended, plays action 0 with 0x2000 and clears the state, which ends the
 * jump-orbit sequence. */
void jump_orbit_finish_if_pose_visible_b(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

// Starts the jump orbit move: spawns the orbiting child at obj's base point (in whole pixels), in action mode
// 3 with its box bytes (boxMinX-boxMaxY: -10, 8, -10, 10, -3, 3), phase 2, aiming at obj's base X and its own
// base height, with animation gMarioSoloAttacksHammer and on_arrive as its callback. Then resets the step, clears slot value
// 0x7C and runs the first wind-up frame (jump_orbit_step_a).
void jump_orbit_spawn_orbit_child_a(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xFD;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    jump_orbit_step_a(self);
}

/* Wind-up of jump orbit a while the button (keyMask) is held: steps animation 0x2025 through frames
 * 0-3 every 5 frames with the pose held. Fully wound up (20 frames) it takes action 1 and waits in
 * jump_orbit_hold_a; let go earlier, step becomes frames * 4 and jump_orbit_step_b winds it back
 * down. An interrupted action ends it at once. */
void jump_orbit_step_a(struct Actor *self)
{
    s32 kind;

    self->state = jump_orbit_step_a;
    kind = self->mode.byte & MODE_HOLD;
    if (kind != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2025, 0);
    if (self->timer == 5)
        sprite_set_action(self, 0, 0x2025, 1);
    if (self->timer == 10)
        sprite_set_action(self, 0, 0x2025, 2);
    if (self->timer == 15)
        sprite_set_action(self, 0, 0x2025, 3);
    if (self->timer != 20)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 4;
            self->state = jump_orbit_step_b;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = kind; /* 0: jump_orbit_hold_a counts hold frames from here */
        self->state = jump_orbit_hold_a;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/* The button was let go while jump_orbit_step_a was charging (step = charge * 4): winds the charge
 * back down by 5 a frame, stepping animation 0x2025 back to frame 2, 1 and 0 as step falls below
 * 0x3C, 0x28 and 0x14, with the pose held. Once step is below 0 it takes action 4 (pose result
 * 0xC0 / 8), lets the pose go and ends in jump_orbit_end_action_if_pose_visible. An interrupted
 * action ends it at once. */
void jump_orbit_step_b(struct Actor *self)
{
    self->state = jump_orbit_step_b;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if (self->timer <= 0x13)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (self->timer <= 0x27)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (self->timer <= 0x3B)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1; /* PoseFlagBits.hold */
    self->timer -= 5;
}

/* Waits while the button (keyMask) is held. On release it starts jump orbit a: the child starts
 * half a turn round at angle speed -0x1CC and obj goes on to jump_orbit_circle_a. Held for more
 * than 0x17 frames the move fails: a hero with GEAR_EFFECT_HAMMER_GRIP waits there unless gWorld->busyKinds is 1 (then action 4 with pose result 0xC0 / 8), any other takes action 5. Past 0x0B
 * frames the pose's hold bit is cleared. */
void jump_orbit_hold_a(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
        self->state = jump_orbit_circle_a;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x17)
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
                self->timer = 0x18;
                return;
            }
        }
        else
            sprite_set_action(self, 5, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if (self->timer > 0x0B)
        self->sprite->flags.bits.hold = 0;
    self->timer++;
}

/* One frame of jump orbit a: swings the child around a circle of radius 22 above obj's base
 * point (child angle swing.angle += its speed swing.spin, the speed bent by 0xC00 towards obj's facing),
 * steps obj's animation 0x2025 through frames 1-5, and at step 7 releases the child (action
 * mode 3), locks obj's data and goes on to jump_orbit_end_a. */
void jump_orbit_circle_a(struct Actor *self)
{
    struct Actor *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    angle = DIV(child->work.swing.angle, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->posX = self->baseX + (cosTable[tableIdx] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin += -0xC00;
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
        child->mode.bits.side = SIDE_OUT; // release the child
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = jump_orbit_end_a;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
        return;
    }
    self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
    self->timer++;
}

/* Start of jump orbit b: spawns the child the actor holds at its base position (action mode 3, hit
 * box x -10/8, y -10/10, h -3/3, target x/h = targetX/targetZ, animation gMarioSoloAttacksHammer, on_arrive when it
 * lands), plays sound 0x7C and runs the wind-up, jump_orbit_step_c, from step 0. */
void jump_orbit_spawn_orbit_child_b(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -3;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    jump_orbit_step_c(self);
}

/* Wind-up of jump orbit b while the button (keyMask) is held: steps animation 0x2054 through frames
 * 0-3 every 8 frames with the pose held. Fully wound up (32 frames) it takes action 1 and waits in
 * jump_orbit_hold_b; let go earlier, step becomes frames * 6 and jump_orbit_step_d winds it back
 * down. An interrupted action ends it at once. */
void jump_orbit_step_c(struct Actor *self)
{
    s32 kind;

    self->state = jump_orbit_step_c;
    kind = self->mode.byte & MODE_HOLD;
    if (kind != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2054, 0);
    if (self->timer == 8)
        sprite_set_action(self, 0, 0x2054, 1);
    if (self->timer == 16)
        sprite_set_action(self, 0, 0x2054, 2);
    if (self->timer == 24)
        sprite_set_action(self, 0, 0x2054, 3);
    if (self->timer != 32)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 6;
            self->state = jump_orbit_step_d;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = kind; /* 0: jump_orbit_hold_b counts hold frames from here */
        self->state = jump_orbit_hold_b;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/* Let-go state of jump_orbit_step_c's wind-up (step = wind-up frames * 6): plays animation 0x2054
   back down, frame 2, 1 then 0 (each only if pose->count has it), as step counts down by 8 a
   frame. Past 0 the move is cancelled with action 4 (pose result 0xC0 / 12) and
   jump_orbit_end_action_if_pose_visible takes over. An action kind (action bits 3-5) ends it. */
void jump_orbit_step_d(struct Actor *self)
{
    self->state = jump_orbit_step_d;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 0xC);
        self->sprite->flags.bits.hold = 0;
        self->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if (self->timer <= 0x2F)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2054, 0);
    }
    else if (self->timer <= 0x5F)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2054, 1);
    }
    else if (self->timer <= 0x8F)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2054, 2);
    }
    self->sprite->flags.bits.hold = 1; /* PoseFlagBits.hold */
    self->timer -= 8;
}

/* Waits while the button (keyMask) is held. On release it starts jump orbit b: the child starts
 * half a turn round at angle speed 0xA00 and obj goes on to jump_orbit_circle_b. Held for more
 * than 0x15 frames the move fails: a hero with GEAR_EFFECT_HAMMER_GRIP waits there unless gWorld->busyKinds is 1 (then action 4 with pose result 0xC0 / 12), any other takes action 5. Past 0x0E
 * frames the pose's hold bit is cleared. */
void jump_orbit_hold_b(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
        self->state = jump_orbit_circle_b;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x15)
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
                self->timer = 0x16;
                return;
            }
        }
        else
            sprite_set_action(self, 5, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if (self->timer > 0x0E)
        self->sprite->flags.bits.hold = 0;
    self->timer++;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += angle speed, the speed bent towards obj's facing), steps obj's animation 0x2054
 * through frames 1-5, and at step 9 releases the child and goes on to jump_orbit_end_b. */
void jump_orbit_circle_b(struct Actor *self)
{
    struct Actor *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 angleIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    angleIdx = DIV(child->work.swing.angle, 360);
    cosTable = gCosineTable;
    tableIdx = angleIdx & 0xFF;
    child->posX = self->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin += -0x998;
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
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = jump_orbit_end_b;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
        return;
    }
    self->sprite->flags.bits.hold = 1; /* PoseFlagBits.hold = 1 */
    self->timer++;
}

/* Ends the jump-orbit action's second half: unlocks the object's data, then ends the action at once
 * when its action bits (0x38) are set. Otherwise it counts the step up and ends the action after 24 steps. */
void jump_orbit_end_b(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (self->mode.bits.hold)
        end_action(self);
    else if (self->timer++ > 0x17)
        end_action(self);
}

/* Ending state of a jump-orbit: unlocks the actor's data, then ends the action at once if an action kind was
 * set (the action was interrupted, MODE_HOLD), otherwise after 20 frames of step counting. */
void jump_orbit_end_a(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (self->mode.bits.hold)
        end_action(self);
    else if (self->timer++ > 0x13)
        end_action(self);
}

/* Ends the action when its action bits (0x38) are set, or when the pose's animation has ended. */
void jump_orbit_end_action_if_pose_visible(struct Actor *self)
{
    if (self->mode.bits.hold)
        end_action(self);
    else if (self->sprite->flags.bits.animDone)
        end_action(self);
}

/* Starts the jump-orbit spawn: clears the switches, takes over the hero's hammerScale, and sets the spawn dispatcher with end_action
   as the callback. */
s32 jump_orbit_setup_slot_spawn(struct Actor *self)
{
    clear_switches(self);
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = jump_orbit_dispatch_slot_spawn;
    self->handler68 = end_action;
    return 1;
}

/* Starts the pause jump for the party member the actor's slot names: slot -1 is the lead member
   (pause_jump_a), slot -2 the second one (pause_jump_b). Then on_arrive runs when the jump ends. */
s32 jump_orbit_dispatch_slot_pause_jump(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
        pause_jump_a(self);
    else if (slot == -2)
        pause_jump_b(self);
    self->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the actor's slot: slot -1 is the lead member, any other slot the second one. */
void jump_orbit_dispatch_slot_spawn(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        jump_orbit_spawn_orbit_child_a(self);
    else
        jump_orbit_spawn_orbit_child_b(self);
}

/* Starts the pause jump: uses the animation table gLuigiSoloAttacks, takes over Luigi's jumpScale, plays action 4 and arms the jump
   arc for 2 frames. */
s32 pause_jump_b(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 0x30;
    self->work.swing.wait = 2;
    self->state = jump_orbit_jump_timer_arc_a;
    return 1;
}

/* Starts the pause jump: sets the pause animation (gMarioSoloAttacks), clears the switches, takes over
   Mario's jumpScale, plays action 4 at 0x2000, and moves on
   to jump_orbit_jump_timer_arc_b for 2 frames. */
s32 pause_jump_a(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 0x30;
    self->work.swing.wait = 2;
    self->state = jump_orbit_jump_timer_arc_b;
    return 1;
}

/* Jump-arc timer step: counts the actor's timer down one frame. When it reaches zero, sets the pose
   result to 0x10 and starts the jump arc (jump_orbit_start_jump_arc_c). */
void jump_orbit_jump_timer_arc_a(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        jump_orbit_start_jump_arc_c(self);
    }
}

/* Counts the pause jump's timer down; when it runs out, sets the pose result to 0x10 and starts the rising
 * half of the orbit jump. */
void jump_orbit_jump_timer_arc_b(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        jump_orbit_start_jump_arc_d(self);
    }
}

/* Jumps off, 40 px high: plays sound 0x2B and the jump action and goes on with jump_orbit_arc_rise_c. */
void jump_orbit_start_jump_arc_c(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x90);
    self->dhStep = -0x90;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = jump_orbit_arc_rise_c;
}

/* Jumps off, 40 px high: plays sound 0x2B and the jump action and goes on with jump_orbit_arc_rise_d. */
void jump_orbit_start_jump_arc_d(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0xB0);
    self->dhStep = -0xB0;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = jump_orbit_arc_rise_d;
}

/* One frame of the rising jump arc, the variant that lands with sprite image SPRITE_LUIGI (the _d variant
   uses SPRITE_MARIO): adds the speed to dh and moves the height to match. Once dh reaches zero the object
   lands: it switches to jump_orbit_arc_land_c, parks in a free slot if it can, otherwise it plays
   sprite action 6 in hold mode 1 and is marked in phase 1. */
void jump_orbit_arc_rise_c(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = jump_orbit_arc_land_c;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the rising jump arc: adds the speed to dh and moves the height to match. Once dh
   reaches zero the object lands: it parks in a free slot if it can, otherwise it plays sprite
   action 6 in hold mode 1 and is marked in phase 1. */
void jump_orbit_arc_rise_d(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = jump_orbit_arc_land_d;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* One frame of the landing part of the jump arc (the _c variant uses sprite image SPRITE_LUIGI, _d uses
   SPRITE_MARIO): adds the speed to dh and moves the height to match. Once the height reaches the ground
   it clears phase, snaps to the ground and plays sprite action 8, then waits for the pose to show
   its flag (jump_orbit_finish_if_pose_visible_c). */
void jump_orbit_arc_land_c(struct Actor *self)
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
        self->state = jump_orbit_finish_if_pose_visible_c;
    }
}

/* Falls one step of the jump arc: adds the speed to the vertical offset and sets the height. When the
   actor reaches the ground it lands (phase 0), snaps to the ground height, plays action 8 and waits
   in jump_orbit_finish_if_pose_visible_d. */
void jump_orbit_arc_land_d(struct Actor *self)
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
        self->state = jump_orbit_finish_if_pose_visible_d;
    }
}

/* Once the pose's animation is done, plays sprite action 0 with image SPRITE_LUIGI and clears the state. */
void jump_orbit_finish_if_pose_visible_c(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Once the object's pose has the visible bit (8) set, switches to action 0 with flag 0x2000 and
 * clears the state, which ends this step. */
void jump_orbit_finish_if_pose_visible_d(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* Starts the orbit move: spawns the orbiting child at obj's base point (in whole pixels) in action mode 3
 * with a collision box of x -10..8, y -10..10, h -3..3, aimed at obj's base X and its own base height, with
 * animation gMarioSoloAttacksHammer and on_arrive as its callback. Then resets the step, plays song 0x7C at the current
 * volume and runs the first wind-up frame (orbit_step_e). */
void jump_orbit_spawn_orbit_child_c(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -3;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    orbit_step_e(self);
}

/* Wind-up of the orbit move, one frame per call: ends the action if action bits 3-5 are set.
 * Otherwise shows wind-up frame `step` (0-3) of sprite 0x2025 while obj's buttons stay held (let
 * go: orbit_wait_c); at step 4 it plays action 1, restarts the step count and waits in hold_wait_a.
 * Holds the pose (pose flags bit 4) and advances the step. */
void orbit_step_e(struct Actor *self)
{
    s32 interrupted;

    self->state = orbit_step_e;
    interrupted = self->mode.byte & MODE_HOLD;
    if (interrupted != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2025, 0);
    if (self->timer == 1)
        sprite_set_action(self, 0, 0x2025, 1);
    if (self->timer == 2)
        sprite_set_action(self, 0, 0x2025, 2);
    if (self->timer == 3)
    {
        /* unused |step|, left over in the original */
        s32 magnitude = self->timer;
        if (magnitude < 0)
            magnitude = -magnitude;
        sprite_set_action(self, 0, 0x2025, 3);
    }
    if (self->timer != 4)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->state = orbit_wait_c;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = interrupted; /* 0; the increment below makes it 1 */
        self->state = hold_wait_a;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/* Buttons let go before the charge finished: winds animation 0x2025 back down, one step a frame,
 * showing frame 2, 1, then 0 (only frames the wind-up got to, pose->count), the pose held between
 * steps. When the steps run out it takes action 4 at frame time 0xC0 / 4 and goes on to
 * hold_release. */
void orbit_wait_c(struct Actor *self)
{
    self->state = orbit_wait_c;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 4);
        self->sprite->flags.bits.hold = 0;
        self->state = hold_release;
        return;
    }
    else if (self->timer <= 0)
    {
        if (self->sprite->frame != 0)
        {
            sprite_set_action(self, 0, 0x2025, 0);
        }
    }
    else if (self->timer <= 1)
    {
        if (self->sprite->frame > 1)
        {
            sprite_set_action(self, 0, 0x2025, 1);
        }
    }
    else if (self->timer <= 2)
    {
        if (self->sprite->frame > 2)
        {
            sprite_set_action(self, 0, 0x2025, 2);
        }
    }
    self->sprite->flags.bits.hold = 1;
    self->timer--;
}

/* Waits while the buttons are held. On release it starts orbit a: the child starts half a turn
 * round at angle speed -0x1CC and obj goes on to hold_orbit_circle_a. Held for more than 0x63
 * frames the move fails: a hero with GEAR_EFFECT_HAMMER_GRIP waits there unless gWorld->busyKinds is 1 (then
 * action 4 with pose result 0xC0 / 4), any other takes action 5; both go on to hold_release.
 * Past 0x31 frames the pose's hold bit is cleared. */
void hold_wait_a(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = hold_orbit_circle_a;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x63)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 4);
            }
            else
            {
                self->timer = 0x64;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = hold_release;
        return;
    }
    if (self->timer > 0x31)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

/* One frame of orbit a: swings the child around a circle of radius 22 above obj's base point (angle +=
 * swing.speed, the speed bent towards obj's facing), steps obj's animation 0x2025 through frames 1-5, and at
 * step 7 releases the child and goes on to orbit_end_wait_a. */
void hold_orbit_circle_a(struct Actor *self)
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
    child->posX = self->baseX + 22 * (gCosineTable[tableIdx = DIV(child->work.swing.angle, 360) & 0xFF] / 64);
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + 22 * (gSineTable[tableIdx] / 64);
    if (self->sprite->oam.bits.flipX)
    {
        child->work.swing.spin += 0xC00;
    }
    else
    {
        child->work.swing.spin += -0xC00;
    }
    if (self->timer == 2)
    {
        sprite_set_action(self, 2, 0x2025, 1);
    }
    if (self->timer == 3)
    {
        sprite_set_action(self, 2, 0x2025, 2);
    }
    if (self->timer == 4)
    {
        sprite_set_action(self, 2, 0x2025, 3);
    }
    if (self->timer == 5)
    {
        sprite_set_action(self, 2, 0x2025, 4);
    }
    if (self->timer == 6)
    {
        sprite_set_action(self, 2, 0x2025, 5);
    }
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = orbit_end_wait_a;
        if (self->part != NULL)
        {
            self->part->battleFlags.bits.locked = 1;
        }
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Start of hold orbit a: spawns the child the actor holds at its base position (action mode 3, hit
 * box x -10/8, y -10/10, h -3/3, animation gMarioSoloAttacksHammer, on_arrive when it lands), plays sound 0x7C and
 * runs the wind-up, orbit_start_a, from step 0. */
void hold_orbit_spawn_orbit_child_a(struct Actor *self)
{
    struct Actor *child;

    child = obj_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -3;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = on_arrive;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    orbit_start_a(self);
}

/* Charge while the actor's button is held: ends the action if any of action bits 3-5 is set;
   otherwise steps through frames 0-3 of animation 0x2054 (one every 2 frames). Let go before step 8
   and it goes to hold_countdown_a; held to step 8, it switches to action 1 and waits in
   hold_wait_b. Each frame it keeps the pose held and advances step. */
void orbit_start_a(struct Actor *self)
{
    u32 interrupt;

    self->state = orbit_start_a;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        end_action(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2054, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, 0x2054, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, 0x2054, 2);
    if (self->timer == 6)
    {
        s32 absStep = self->timer; /* computed but unused */

        if (absStep < 0)
            absStep = -absStep;
        sprite_set_action(self, 0, 0x2054, 3);
    }
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->state = hold_countdown_a;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = interrupt;
        self->state = hold_wait_b;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

/* The buttons were let go during the wind-up (orbit_start_a): plays the wind-up frames of
 * animation 0x2054 back to frame 0, two steps a frame (only frames the pose has already
 * shown, pose->count), then cancels with action 4 (pose result 0xC0 / 6) and hands over to
 * hold_release. Any of action bits 3-5 cancels it (end_action). */
void hold_countdown_a(struct Actor *self)
{
    self->state = hold_countdown_a;
    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 6);
        self->sprite->flags.bits.hold = 0;
        self->state = hold_release;
        return;
    }
    else if (self->timer <= 1)
    {
        if (self->sprite->frame != 0)
        {
            sprite_set_action(self, 0, 0x2054, 0);
        }
    }
    else if (self->timer <= 3)
    {
        if (self->sprite->frame > 1)
        {
            sprite_set_action(self, 0, 0x2054, 1);
        }
    }
    else if (self->timer <= 5)
    {
        if (self->sprite->frame > 2)
        {
            sprite_set_action(self, 0, 0x2054, 2);
        }
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

/* Waits while the action's buttons are held, counting frames in step. Letting go starts the
 * child's spin (hold_orbit_circle_b: angle 0xB400, speed 0xA00, action 2). From frame 60 on the
 * pose stops holding its frame; after frame 89 the hold times out with action 5 and hold_release,
    * except for a hero with GEAR_EFFECT_HAMMER_GRIP: in world mode 0x1X it plays action 4 (pose result 0xC0 / 6), otherwise it
 * keeps waiting at frame 90. Any of action bits 3-5 cancels it (end_action). */
void hold_wait_b(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = hold_orbit_circle_b;
        self->timer = 0;
        return;
    }
    if (self->timer > 89)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                sprite_set_action(self, 4, 0, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(0xC0, 6);
            }
            else
            {
                self->timer = 90;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = hold_release;
        return;
    }
    if (self->timer > 59)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

/* One frame of the held child's spin: the child circles in the x/height plane around (baseX, baseZ + 0x1A00),
 * speeding up each frame in the direction the pose faces, while the holder's action-2 animation steps through
 * frames 1-5 on steps 3 and 5-8. On step 9 the spin ends: the child switches to mode 3, the holder to action
 * 3, and orbit_end_wait_b takes over. Any of action bits 3-5 cancels it (end_action). */
void hold_orbit_circle_b(struct Actor *self)
{
    struct Actor *child;
    u32 angle;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        end_action(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    // swing.angle / 360 is the angle in 256ths of a turn.
    child->posX = self->baseX + 24 * (gCosineTable[angle = DIV(child->work.swing.angle, 0x168) & 0xFF] / 64);
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + 24 * (gSineTable[angle] / 64);
    if (self->sprite->oam.bits.flipX)
    {
        child->work.swing.spin += 0x998;
    }
    else
    {
        child->work.swing.spin += -0x998;
    }
    if (self->timer == 3)
    {
        sprite_set_action(self, 2, 0x2054, 1);
    }
    if (self->timer == 5)
    {
        sprite_set_action(self, 2, 0x2054, 2);
    }
    if (self->timer == 6)
    {
        sprite_set_action(self, 2, 0x2054, 3);
    }
    if (self->timer == 7)
    {
        sprite_set_action(self, 2, 0x2054, 4);
    }
    if (self->timer == 8)
    {
        sprite_set_action(self, 2, 0x2054, 5);
    }
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = orbit_end_wait_b;
        if (self->part != NULL)
        {
            self->part->battleFlags.bits.locked = 1;
        }
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* Last stage of an orbit hold, after the spin ended: clears the data's lock (set when the spin
 * ended), then counts 24 frames (0-23) before ending the action. Action bits 3-5 end it at once. */
void orbit_end_wait_b(struct Actor *self)
{
    if (self->part != NULL)
    {
        self->part->battleFlags.bits.locked = 0;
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

/* Clears the data's lock, then either ends the action (when it has a sub-action bit set) or counts the
 * step up and ends the action once it passes 0x13. */
void orbit_end_wait_a(struct Actor *self)
{
    if (self->part != NULL)
    {
        self->part->battleFlags.bits.locked = 0;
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

/* The hold has been let go: ends the action if one of the action's sub-action bits (action bits 3-5) is set,
 * or if the pose's animation has ended. */
void hold_release(struct Actor *self)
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

/* Starts the list slot action: clears the object's flags 5 and 6, takes over the hero's hammerScale, then hands over to dispatch_slot_orbit and
 * end_action as the callback. Returns 1. */
s32 list_slot_start(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = dispatch_slot_orbit;
    self->handler68 = end_action;
    return 1;
}

/* Starts the hold for the slot in obj->data: slot -1 (party member 0) begins with slot_begin_b, slot -2
   (member 1) with slot_begin_a. Either way the object's callback becomes on_arrive. */
s32 dispatch_slot_hold(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        slot_begin_b(self);
    }
    else if (self->part->id == PART_ID_LUIGI)
    {
        slot_begin_a(self);
    }
    self->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the object's slot: slot -1 (party member 0) uses the jump variant, any
 * other slot the hold variant. */
void dispatch_slot_orbit(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        jump_orbit_spawn_orbit_child_c(self);
    }
    else
    {
        hold_orbit_spawn_orbit_child_a(self);
    }
}

/* Hold slot -2 (party member 1's record): set the hold animation, take over his
   jumpScale, and start a 6-frame wait before the jump arc. */
s32 slot_begin_a(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 0x10;
    self->work.swing.wait = 6;
    self->state = timer_wait_a;
    return 1;
}

/* Starts the slot jump: switches the actor to the pause animation (gMarioSoloAttacks), clears its
   bit5/bit6 switches, takes over Mario's jumpScale, sets the
   pose result and waits 2 frames in timer_wait_b. */
s32 slot_begin_b(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 0x30;
    self->work.swing.wait = 2;
    self->state = timer_wait_b;
    return 1;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the first
 * hold-orbit jump. */
void timer_wait_a(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_orbit_start_jump_arc_a(self);
    }
}

/* Counts obj->timer down one frame at a time. When it runs out, sets the pose result to 0x10 and starts
 * the hold-orbit jump arc. */
void timer_wait_b(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        hold_orbit_start_jump_arc_b(self);
    }
}

/* Jumps off, 40 px high: plays sound 0x2B and the jump action and goes on with hold_orbit_arc_rise_a. */
void hold_orbit_start_jump_arc_a(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x25);
    self->dhStep = -0x25;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_orbit_arc_rise_a;
}

/* Jumps off, 36 px high: plays sound 0x2B and the jump action and goes on with hold_orbit_arc_rise_b. */
void hold_orbit_start_jump_arc_b(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(36 << 8, 0x2C);
    self->dhStep = -0x2C;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hold_orbit_arc_rise_b;
}

/*
 * Rising half of a jump arc: adds the speed to the vertical offset dh and sets the height above
 * the base. Once the arc peaks (dh <= 0) it switches to landing, and unless the actor parks in a
 * slot it plays action 6 (sprite SPRITE_LUIGI), sets the pose mode to 1 and the actor's phase to 1.
 */
void hold_orbit_arc_rise_a(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_orbit_arc_land_a;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Rising phase of a hold-orbit jump: each frame adds speed to the height offset dh (height = baseZ + dh).
 * When dh reaches zero the actor lands: it parks in its slot if try_park_in_slot allows, otherwise it plays
 * the landing action and switches the pose to mode 1. */
void hold_orbit_arc_rise_b(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = hold_orbit_arc_land_b;
        if (!try_park_in_slot(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

/* Falling step of an orbit arc: adds speed to the vertical speed dh and moves the actor to baseZ + dh. On
 * reaching the ground it stops the arc phase, snaps to the ground height, plays action 8 (sprite
 * SPRITE_LUIGI) and waits in hold_orbit_finish_if_pose_visible_a. */
void hold_orbit_arc_land_a(struct Actor *self)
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
        self->state = hold_orbit_finish_if_pose_visible_a;
    }
}

/* One frame of the landing: the vertical speed is added to dh and the height follows it. When
   the height reaches the ground, the phase is cleared, the object snaps onto the ground,
   plays action 8 and waits in hold_orbit_finish_if_pose_visible_b. */
void hold_orbit_arc_land_b(struct Actor *self)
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
        self->state = hold_orbit_finish_if_pose_visible_b;
    }
}

void hold_orbit_finish_if_pose_visible_a(struct Actor *self)
{
    /* Once the pose's animation is done, plays sprite action 0 with image SPRITE_LUIGI (the standing pose) and
     * clears the state. */
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* Ends the hold once the pose's animation has finished: plays action 0x2000 and returns the actor to state
 * 0. */
void hold_orbit_finish_if_pose_visible_b(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
