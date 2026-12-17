#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/action_bits.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

struct PoseMode
{
    u8 filler0[0x12];
    u8 unk12_0 : 1;
    u8 mode : 2;        /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 unk12_3 : 1;     /* set when the animation has reached its end */
    u8 hold : 1;        /* freezes the animation on its current frame */
    u8 unk12_5 : 3;
};

#define POSE_ANIM_DONE 0x08 // Pose.flags: the current animation has finished

extern u8 *gParty;

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
extern const u8 gAnim278[];
extern const u8 gAnim374[];

/*
 * Charge wind-up: while the actor's buttons stay held, step counts up and shows charge frames 0-3
 * of animation 0x2054 every 3 steps. At step 12 the charge is complete (action 1) and
 * hold_decay_hold_idle_b takes over; letting go earlier hands step * 3 to
 * hold_decay_hold_release_a, which rewinds the animation. Any action bits end the action.
 */
void hold_decay_hold_step_a(struct Actor *obj)
{
    u32 action;

    obj->state = hold_decay_hold_step_a;
    action = obj->mode & 0x38;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->timer == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    }
    if ((s16)obj->timer == 3)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    }
    if ((s16)obj->timer == 6)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    }
    if ((s16)obj->timer == 9)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 3);
    }
    if ((s16)obj->timer != 12)
    {
        if ((gSys.keys[1].held & obj->paramA8) == 0)
        {
            /* let go early: rewind the charge */
            obj->timer = (s16)obj->timer * 3;
            obj->state = hold_decay_hold_release_a;
            return;
        }
    }
    else
    {
        /* fully charged */
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0;
        obj->timer = action;
        obj->state = hold_decay_hold_idle_b;
    }
    ((struct PoseMode *)obj->sprite)->hold = 1;
    obj->timer++;
}

/*
 * The button was let go before the charge finished (hold_decay_hold_step_a tripled step): counts
 * step down by 3 a frame, rewinding the charge animation (0x2054) through frames 2, 1, 0. Once
 * step drops below 0, plays action 4 once (held on its last frame) and ends the action when it
 * is done (hold_decay_end_action_if_busy).
 */
void hold_decay_hold_release_a(struct Actor *obj)
{
    u32 action;

    obj->state = hold_decay_hold_release_a;
    action = obj->mode & 0x38;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 1;
        obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
        ((struct PoseMode *)obj->sprite)->hold = 0;
        obj->state = hold_decay_end_action_if_busy;
        return;
    }
    if ((s16)obj->timer <= 8)
    {
        if (obj->sprite->frame != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
        }
    }
    else if ((s16)obj->timer <= 17)
    {
        if (obj->sprite->frame > 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
        }
    }
    else if ((s16)obj->timer <= 26)
    {
        if (obj->sprite->frame > 2)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
        }
    }
    ((struct PoseMode *)obj->sprite)->hold = 1;
    obj->timer -= 3;
}

/* Variant b, holding: while the actor's buttons stay held, counts obj->step up (the pose stops
 * holding after step 0x1D). Letting go waits 10-14 frames in hold_decay_timer_start_orbit_b.
 * Held past step 0x2C the move ends: data kind 0x1E waits until gWorld[9]'s high nibble is 1 and
 * then plays action 4 (result 0xC0 / 12), any other kind plays action 5. */
void hold_decay_hold_idle_b(struct Actor *obj)
{
    u32 held;
    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    held = gSys.keys[1].held & obj->paramA8;
    if (held == 0)
    {
        obj->param9C = rand_below(5, mt19937_next()) + 10;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0;
        obj->state = hold_decay_timer_start_orbit_b;
        obj->timer = held;
        return;
    }
    if ((s16)obj->timer > 0x2C)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseMode *)obj->sprite)->mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
            }
            else
            {
                obj->timer = 0x2D;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            ((struct PoseMode *)obj->sprite)->mode = 1;
        }
        ((struct PoseMode *)obj->sprite)->hold = 0;
        obj->state = hold_decay_end_action_if_busy;
    }
    else
    {
        if ((s16)obj->timer > 0x1D)
        {
            ((struct PoseMode *)obj->sprite)->hold = 0;
        }
        obj->timer++;
    }
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += angleSpeed, speed bent towards obj's facing), steps obj's animation 0x2054 through
 * frames 1-5, and at step 9 releases the child and goes on to step_end_action_23. */
void hold_decay_orbit_step_b(struct Actor *obj)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;
    const s16 *cosTable;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)child)->unk76 = 1;
    child->paramA0 += child->paramA4;
    tableIdx = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(child->paramA0, 360);
    cosTable = gCosineTable;
    child->posX = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 24;
    centerH = obj->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (obj->sprite->mirror & 0x40)
        child->paramA4 += 0x998;
    else
        child->paramA4 -= 0x998;
    if ((s16)obj->timer == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    if ((s16)obj->timer == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    if ((s16)obj->timer == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    if ((s16)obj->timer == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    if ((s16)obj->timer == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    if ((s16)obj->timer == 9)
    {
        ((struct ActionBits *)child)->unk76 = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0;
        ((struct PoseMode *)obj->sprite)->hold = 0;
        obj->timer = 0;
        obj->state = step_end_action_23;
        if (obj->part != NULL)
            ((struct DataLockBits *)&obj->part->unk111)->locked = 1;
    }
    else
    {
        ((struct PoseMode *)obj->sprite)->hold = 1;
        obj->timer++;
    }
}

/* Waiting state after the orbit's release: unlocks the actor's data, then counts obj->step up.
 * Any action bits end the action at once; otherwise it ends once step passes 0x17 (24 steps). */
void step_end_action_23(struct Actor *obj)
{
    struct ActorPart *data;
    u16 step;

    data = obj->part;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->unk111)->locked = 0;
    }
    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else
    {
        step = obj->timer;
        obj->timer = step + 1;
        if ((s16)step > 0x17)
        {
            end_action(obj);
        }
    }
}

/* After the release, counts down obj->timer (10-14 frames). Any action bits end the action. When the timer runs out,
   the child is set to orbit from 180 degrees at angle speed 0xA00, the pose is held, and the actor moves on to
   hold_decay_orbit_step_b. */
void hold_decay_timer_start_orbit_b(struct Actor *obj)
{
    struct Actor *child;

    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else if (obj->param9C > 0)
    {
        obj->param9C--;
    }
    else
    {
        child = obj->child;
        child->paramA0 = 0xB400;
        child->paramA4 = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseMode *)obj->sprite)->hold = 1;
        obj->state = hold_decay_orbit_step_b;
    }
}

/* Ending state of the step-based orbit (the 19-frame variant): unlocks the object's data, then ends the action at once
 * if an action kind was set (action bits 3-5, the action was interrupted), otherwise after 20 frames of step counting. */
void step_end_action_19(struct Actor *obj)
{
    struct ActorPart *data;
    u16 previousStep;

    data = obj->part;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->unk111)->locked = 0;
    }
    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else
    {
        previousStep = obj->timer;
        obj->timer = previousStep + 1;
        if ((s16)previousStep > 0x13)
        {
            end_action(obj);
        }
    }
}

/* Counts the timer down; an interrupt (action bits 0x38) ends the action. When it runs out, the
   orbiting child starts half a turn round (angle 0xB400) with a falling angle speed, the pose is
   held, and the actor goes to hold_decay_orbit_step_a. */
void hold_decay_timer_start_orbit_a(struct Actor *obj)
{
    struct Actor *child;

    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else if (obj->param9C > 0)
    {
        obj->param9C--;
    }
    else
    {
        child = obj->child;
        child->paramA0 = 0xB400;
        child->paramA4 = -0x1CC;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseMode *)obj->sprite)->hold = 1;
        obj->state = (void (*)(struct Actor *))hold_decay_orbit_step_a;
    }
}

/* Ends the hold-decay action when it has been interrupted (action bits 3-5 set) or when the pose's animation has reached its end (visible). */
void hold_decay_end_action_if_busy(struct Actor *obj)
{
    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        end_action(obj);
    }
}

/* Parks the actor in its party slot: clears its flag bits, copies the party member's value at +0x2C
   (the member is gParty entry ~slot, 0x3C bytes each) into data->slotValue, and sets the
   spawn-and-decay state. Always returns 1. */
u32 hold_decay_setup_slot_state(struct Actor *obj)
{
    struct ActorPart *data;
    u32 *slotValue;
    u8 *member;

    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    data = obj->part;
    slotValue = &data->damageScale;
    member = gParty;
    member += (~data->slot) * 0x3C;
    *slotValue = *(u16 *)(member + 0x2C);
    obj->state = hold_decay_dispatch_slot_spawn;
    obj->handler68 = end_action;
    return 1;
}

/* Starts the random pause-jump for the slot in obj->data: slot -1 uses hold_decay_random_pause_jump_b,
   slot -2 uses hold_decay_random_pause_jump_a. Either way the object's callback becomes on_arrive. */
u32 hold_decay_dispatch_slot_pause_jump(struct Actor *obj)
{
    s16 slot = obj->part->slot;

    if (slot == -1)
    {
        hold_decay_random_pause_jump_b(obj);
    }
    else if (slot == -2)
    {
        hold_decay_random_pause_jump_a(obj);
    }
    obj->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the actor's slot: slot -1 is the lead member (charge_release_spawn_orbit_child_c), any other slot the second one (hold_decay_spawn_orbit_child). */
void hold_decay_dispatch_slot_spawn(struct Actor *obj)
{
    if (obj->part->slot == -1)
    {
        charge_release_spawn_orbit_child_c((struct Obj *)obj);
    }
    else
    {
        hold_decay_spawn_orbit_child((struct Obj *)obj);
    }
}

u32 hold_decay_random_pause_jump_a(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct ActorPart *data;

    obj->anim = gAnim374;
    member = gParty;
    member += 0x3C; /* entry 1 */
    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    data = obj->part;
    data->damageScale = *(u16 *)(member + 0x2A);
    delay = rand_below(5, mt19937_next()) + 10;
    if (delay != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
        obj->state = hold_decay_jump_timer_arc_a;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_a;
    }
    return 1;
}

/* Starts a hold-decay jump for the second party slot (member 0, Mario's entry in gParty): copies its
   value into the data, then pauses for a random 2-7 frames (hold_decay_jump_timer_arc_b) before the
   jump arc. With a zero pause it goes straight to hold_decay_start_jump_arc_b. */
u32 hold_decay_random_pause_jump_b(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct ActorPart *data;

    obj->anim = gAnim278;
    member = gParty;
    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    data = obj->part;
    data->damageScale = *(u16 *)(member + 0x2A);
    delay = rand_below(6, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
        obj->state = hold_decay_jump_timer_arc_b;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_b;
    }
    return 1;
}

/* Starts the arc-a jump after a hold decays: clears switch 0x2B, sets the vertical speed to -0x48
   and the height to (sqrt(0x5A1440) - 0x48) / 2, sets the pose to action 5 at 0x204D with mode 1,
   and moves on to hold_decay_arc_rise_a. */
void hold_decay_start_jump_arc_a(struct Actor *obj)
{
    s32 len;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    len = isqrt(0x005A1440);
    obj->dh = (len - 0x48) / 2;
    obj->dhStep = -0x48;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->sprite)->mode = 1;
    obj->state = hold_decay_arc_rise_a;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the arc-a jump
   after the hold decays. */
void hold_decay_jump_timer_arc_a(struct Actor *obj)
{
    obj->param9C--;
    if (obj->param9C <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_a(obj);
    }
}

/* Starts the arc-b jump after a hold decays: clears switch 0x2B, sets the vertical speed to -0x58
   and the height to (sqrt(0x6E1E40) - 0x58) / 2, sets the pose to action 5 at 0x2000 with mode 1,
   and moves on to hold_decay_arc_rise_b. */
void hold_decay_start_jump_arc_b(struct Actor *obj)
{
    s32 len;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    len = isqrt(0x006E1E40);
    obj->dh = (len - 0x58) / 2;
    obj->dhStep = -0x58;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->sprite)->mode = 1;
    obj->state = hold_decay_arc_rise_b;
}

void hold_decay_jump_timer_arc_b(struct Actor *obj)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    obj->param9C--;
    if (obj->param9C <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_b(obj);
    }
}

/* One frame of the rising hold-decay jump arc (variant a, lands with sprite image 0x204D): adds the
   speed to dh and moves the height to match. Once dh reaches zero the object switches to
   hold_decay_arc_land_a, parks in a free slot if it can, otherwise it plays sprite action 6 and is
   marked in phase 1. */
void hold_decay_arc_rise_a(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posZ = obj->baseZ + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_a;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            ((struct PoseMode *)obj->sprite)->mode = 1;
            obj->flags77.bits.phase = 1;
        }
    }
}

/* Rises along the decay arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to hold_decay_arc_land_b, unless try_park_in_slot parks the actor;
   otherwise starts action 6 with the 0x2000 argument, sets the pose mode to 1 and the phase to 1. */
void hold_decay_arc_rise_b(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posZ = obj->baseZ + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_b;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            ((struct PoseMode *)obj->sprite)->mode = 1;
            obj->flags77.bits.phase = 1;
        }
    }
}

/* Landing step of a hold-decay jump: the fall speed is added to the height offset dh. When the actor
 * reaches the ground it snaps onto it, plays the landing action (0x204D) and waits for the pose to be visible. */
void hold_decay_arc_land_a(struct Actor *obj)
{
    s32 height;

    obj->dh += obj->dhStep;
    height = obj->baseZ + (s16)obj->dh;
    obj->posZ = height;
    if (height <= obj->part->targetH)
    {
        obj->flags77.bits.phase = 0;
        obj->posZ = obj->part->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        ((struct PoseMode *)obj->sprite)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_a;
    }
}

/* Landing part of the decay arc: each frame adds speed to dh and sets h = baseH + dh, until h reaches
   the ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the
   landing (hold_decay_finish_if_pose_visible_b). */
void hold_decay_arc_land_b(struct Actor *obj)
{
    s32 newH;

    obj->dh += obj->dhStep;
    newH = obj->baseZ + (s16)obj->dh;
    obj->posZ = newH;
    if (newH <= obj->part->targetH)
    {
        obj->flags77.bits.phase = 0;
        obj->posZ = obj->part->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->sprite)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_b;
    }
}

/* Once the pose's animation is done (POSE_ANIM_DONE), plays sprite action 0 with image 0x204D and
 * clears the state so the actor stops here. */
void hold_decay_finish_if_pose_visible_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the pose shows the landing (POSE_ANIM_DONE), plays sprite action 0 with image 0x2000 and
   clears the state so the actor stops here. Second half of hold_decay_arc_land_b. */
void hold_decay_finish_if_pose_visible_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}
