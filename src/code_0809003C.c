#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/key_state.h"
#include "struct/action_bits.h"
#include "struct/hold_actor.h"
#include "struct/pose_flag_bits.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_jump_arc.h"
#include "system/agb_main.h"
#include "hero/bros_orbit.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct WorldMode *gWorld;

#define POSE_ANIM_DONE 0x08 // HoldPose.flags: the current animation has finished

extern u8 *gParty;
extern const u8 gAnim278[];
extern const u8 gAnim374[];

/* The buttons were let go during the wind-up (orbit_start_a): plays the wind-up frames of
 * animation 0x2054 back to frame 0, two steps a frame (only frames the pose has already
 * shown, pose->count), then cancels with action 4 (pose result 0xC0 / 6) and hands over to
 * hold_release. Any of action bits 3-5 cancels it (end_action). */
void hold_countdown_a(struct HoldActor *obj)
{
    obj->state = hold_countdown_a;
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if ((s16)obj->step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 6);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->state = hold_release;
        return;
    }
    else if ((s16)obj->step <= 1)
    {
        if (obj->pose->count != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
        }
    }
    else if ((s16)obj->step <= 3)
    {
        if (obj->pose->count > 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
        }
    }
    else if ((s16)obj->step <= 5)
    {
        if (obj->pose->count > 2)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
        }
    }
    ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
    obj->step -= 2;
}

/* Waits while the action's buttons are held, counting frames in step. Letting go starts the
 * child's spin (hold_orbit_circle_b: angle 0xB400, speed 0xA00, action 2). From frame 60 on the
 * pose stops holding its frame; after frame 89 the hold times out with action 5 and hold_release,
    * except for kind 0x1E: in world mode 0x1X it plays action 4 (pose result 0xC0 / 6), otherwise it
 * keeps waiting at frame 90. Any of action bits 3-5 cancels it (end_action). */
void hold_wait_b(struct HoldActor *obj)
{
    struct HoldActor *child;
    u32 heldButtons;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    heldButtons = gSys.keys[1].held & obj->buttons;
    if (heldButtons == 0)
    {
        obj->timer = 1;
        child = obj->child;
        child->childAngle = 0xB400;
        child->childSpeed = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
        obj->state = hold_orbit_circle_b;
        obj->step = heldButtons;
        return;
    }
    if ((s16)obj->step > 89)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld->mode & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
                obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 6);
            }
            else
            {
                obj->step = 90;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->state = hold_release;
        return;
    }
    if ((s16)obj->step > 59)
    {
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
    }
    obj->step++;
}

/* One frame of the held child's spin: the child circles in the x/height plane around
   (baseX, baseH + 0x1A00), speeding up each frame in the direction the pose faces (pose->turn
   bit 6), while the holder's action-2 animation steps through frames 1-5 on steps 3 and 5-8.
   On step 9 the spin ends: the child switches to mode 3, the holder to action 3, and
   orbit_end_wait_b takes over. Any of action bits 3-5 cancels it (end_action). */
void hold_orbit_circle_b(struct HoldActor *obj)
{
    struct HoldActor *child;
    u32 angle;
    s32 centerH;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)&child->action)->mode = 1;
    child->childAngle += child->childSpeed;
    // childAngle / 360 is the angle in 256ths of a turn.
    child->childX = obj->baseX + 24 * (gCosineTable[angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->childAngle, 0x168) & 0xFF] / 64);
    centerH = obj->baseH + 0x1A00;
    child->height = centerH + 24 * (gSineTable[angle] / 64);
    if (obj->pose->turn & 0x40)
    {
        child->childSpeed += 0x998;
    }
    else
    {
        child->childSpeed += -0x998;
    }
    if ((s16)obj->step == 3)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    }
    if ((s16)obj->step == 5)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    }
    if ((s16)obj->step == 6)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    }
    if ((s16)obj->step == 7)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    }
    if ((s16)obj->step == 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    }
    if ((s16)obj->step == 9)
    {
        ((struct ActionBits *)&child->action)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->step = 0;
        obj->state = orbit_end_wait_b;
        if (obj->data != 0)
        {
            ((struct DataLockBits *)&obj->data->lock)->locked = 1;
        }
    }
    else
    {
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
        obj->step++;
    }
}

/* Last stage of an orbit hold, after the spin ended: clears the data's lock (set when the spin
 * ended), then counts 24 frames (0-23) before ending the action. Action bits 3-5 end it at once. */
void orbit_end_wait_b(struct HoldActor *obj)
{
    u16 frame;

    if (obj->data != 0)
    {
        ((struct DataLockBits *)&obj->data->lock)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else
    {
        frame = obj->step;
        obj->step = frame + 1;
        if ((s16)frame > 0x17)
        {
            end_action((struct Actor *)obj);
        }
    }
}

/* Clears the data's lock, then either ends the action (when it has a sub-action bit set) or counts the
 * step up and ends the action once it passes 0x13. */
void orbit_end_wait_a(struct HoldActor *obj)
{
    u16 step;

    if (obj->data != 0)
    {
        ((struct DataLockBits *)&obj->data->lock)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else
    {
        step = obj->step;
        obj->step = step + 1;
        if ((s16)step > 0x13)
        {
            end_action((struct Actor *)obj);
        }
    }
}

/* The hold has been let go: ends the action if one of the action's sub-action bits (action bits 3-5)
 * is set, or if the pose's flag bit 3 is set. */
void hold_release(struct HoldActor *obj)
{
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else if (obj->pose->flags & 8)
    {
        end_action((struct Actor *)obj);
    }
}

/* Starts the list slot action: clears the object's flags 5 and 6, copies the u16 at 0x2C of its party member's record
 * (gParty index ~slot, 0x3C bytes each) into its data's slotValue, then hands over to dispatch_slot_orbit and
 * end_action as the callback. Returns 1. */
s32 list_slot_start(struct HoldActor *obj)
{
    u32 *slotValue;
    u8 *member;

    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    slotValue = &obj->data->slotValue;
    member = gParty;
    member += (~obj->data->slot) * 0x3C;
    *slotValue = *(u16 *)(member + 0x2C);
    obj->state = dispatch_slot_orbit;
    obj->callback = (void (*)(struct HoldActor *))end_action;
    return 1;
}

/* Starts the hold for the slot in obj->data: slot -1 (party member 0) begins with slot_begin_b, slot -2
   (member 1) with slot_begin_a. Either way the object's callback becomes on_arrive. */
s32 dispatch_slot_hold(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        slot_begin_b(obj);
    }
    else if (obj->data->slot == -2)
    {
        slot_begin_a(obj);
    }
    obj->callback = (void (*)(struct HoldActor *))on_arrive;
    return 1;
}

/* Spawns the orbit child for the object's slot: slot -1 (party member 0) uses the jump variant, any
 * other slot the hold variant. */
void dispatch_slot_orbit(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        jump_orbit_spawn_orbit_child_c(obj);
    }
    else
    {
        hold_orbit_spawn_orbit_child_a(obj);
    }
}

/* Hold slot -2 (party member 1's record): set the hold animation, read the member's
   u16 at +0x2A into the data's slotValue, and start a 6-frame wait before the jump arc. */
s32 slot_begin_a(struct HoldActor *obj)
{
    u8 *member;

    obj->anim = gAnim374;
    member = gParty + 0x3C;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(member + 0x2A);
    sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
    obj->pose->result = 0x10;
    obj->timer = 6;
    obj->state = timer_wait_a;
    return 1;
}

/* Starts the slot jump: switches the actor to the pause animation (gAnim278), clears its
   bit5/bit6 switches, copies the u16 at +0x2A of gParty into data->slotValue, sets the
   pose result and waits 2 frames in timer_wait_b. */
s32 slot_begin_b(struct HoldActor *obj)
{
    u8 *party;

    obj->anim = gAnim278;
    party = gParty;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(party + 0x2A);
    sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
    obj->pose->result = 0x30;
    obj->timer = 2;
    obj->state = timer_wait_b;
    return 1;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the first hold-orbit jump. */
void timer_wait_a(struct HoldActor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if (timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_orbit_start_jump_arc_a(obj);
    }
}

/* Counts obj->timer down one frame at a time. When it runs out, sets the pose result to 0x10 and starts the hold-orbit jump arc. */
void timer_wait_b(struct HoldActor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if (timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_orbit_start_jump_arc_b(obj);
    }
}

/* Starts the first hold-orbit jump: clears slot 0x2B, sets the height offset dh to half of the square
   root of 0x2E4559 minus 0x25, and the upward speed to -0x25. It plays action 5 (sprite 0x204D), sets
   the pose mode to 1, and the state moves on to hold_orbit_arc_rise_a. */
void hold_orbit_start_jump_arc_a(struct HoldActor *obj)
{
    s32 length;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    length = isqrt(0x002E4559);
    obj->dh = (length - 0x25) / 2;
    obj->speed = -0x25;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_a;
}

/* Starts the rising half of the hold-orbit jump (variant B): slot 0x2B is set to -1, the starting
   height is the integer square root of a fixed value (gMathRoutines), the object's dh is half the
   distance above that height, its speed is -0x2C, sprite action 5 starts, the pose is set to mode 1
   and the state moves to hold_orbit_arc_rise_b. */
void hold_orbit_start_jump_arc_b(struct HoldActor *obj)
{
    s32 start;
    s32 (*fn)(u32);

    set_slot_value(0x2B, -1);
    fn = (s32 (*)(u32))gMathRoutines;
    start = fn(0x00318790);
    obj->dh = (start - 0x2C) / 2;
    obj->speed = -0x2C;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_b;
}

/*
 * Rising half of a jump arc: adds the speed to the vertical offset dh and sets the height above
 * the base. Once the arc peaks (dh <= 0) it switches to landing, and unless the actor parks in a
 * slot it plays action 6 (sprite 0x204D), sets the pose mode to 1 and the actor's phase to 1.
 */
void hold_orbit_arc_rise_a(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_a;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* Rising phase of a hold-orbit jump: each frame adds speed to the height offset dh
 * (height = baseH + dh). When dh reaches zero the actor lands: it parks in its slot if
 * try_park_in_slot allows, otherwise it plays the landing action and switches the pose to mode 1. */
void hold_orbit_arc_rise_b(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_b;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* Falling step of an orbit arc: adds speed to the vertical speed dh and moves the actor to baseH + dh. On reaching the ground it stops the arc phase, snaps to the ground height, plays action 8 (sprite 0x204D) and waits in hold_orbit_finish_if_pose_visible_a. */
void hold_orbit_arc_land_a(struct HoldActor *obj)
{
    s32 height;

    obj->dh = obj->dh + obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->height = height;
    if (height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        obj->state = hold_orbit_finish_if_pose_visible_a;
    }
}

/* One frame of the landing: the vertical speed is added to dh and the height follows it. When
   the height reaches the ground, the phase is cleared, the object snaps onto the ground,
   plays action 8 and waits in hold_orbit_finish_if_pose_visible_b. */
void hold_orbit_arc_land_b(struct HoldActor *obj)
{
    s32 height;

    obj->dh = obj->dh + obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->height = height;
    if (height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        obj->state = hold_orbit_finish_if_pose_visible_b;
    }
}

void hold_orbit_finish_if_pose_visible_a(struct HoldActor *obj)
{
    /* Once the pose's animation is done, plays sprite action 0 with image 0x204D (the standing pose) and clears the state. */
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Ends the hold once the pose's animation has finished: plays action 0x2000 and returns the actor to state 0. */
void hold_orbit_finish_if_pose_visible_b(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}
