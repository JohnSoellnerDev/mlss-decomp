#include "global.h"
#include "ram_routines.h"

/* The data's lock byte: locked is set while an actor holds it (see DataLockBits in code_0808C6F0.c). */
struct DataLockBits
{
    u8 unk0 : 2;
    u8 locked : 1;
    u8 unk3 : 5;
};

struct KeyState
{
    u8 filler0[0x3C];
    u16 held;
};

extern struct KeyState gSys;

struct ActionBits
{
    u8 low : 1;
    u8 mode : 2;
    u8 high : 5;
};

struct WorldMode
{
    u8 filler0[0x9];
    u8 mode;
};

extern struct WorldMode *gWorld;

struct PoseHoldBit
{
    u8 low : 4;
    u8 hold : 1;
    u8 high : 3;
};

struct PoseFlagBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct FlagsSwitch
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 high : 1;
};

struct FlagsPhase
{
    u8 phase : 3;
    u8 rest : 5;
};

struct HoldPose
{
    u8 filler0[0x11];
    u8 turn;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 result;
    u8 filler21[0x23 - 0x21];
    u8 count;
};

#define POSE_ANIM_DONE 0x08 // HoldPose.flags: the current animation has finished

struct HoldData
{
    u8 filler0[0xE0];
    s32 ground;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0x111 - 0xEE];
    u8 lock;
    u8 filler112[0x114 - 0x112];
    u32 slotValue;
    u8 filler118[0x12D - 0x118];
    u8 kind;
};

struct HoldActor
{
    u8 filler0[0x8];
    struct HoldPose *pose;
    u8 filler0C[0x10 - 0xC];
    s32 childX;
    u8 filler14[0x18 - 0x14];
    s32 height;
    u8 filler1C[0x28 - 0x1C];
    struct HoldData *data;
    u8 filler2C[0x30 - 0x2C];
    struct HoldActor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 unk44;
    u8 unk45;
    u8 unk46;
    u8 unk47;
    u8 unk48;
    u8 unk49;
    u8 filler4A[0x4C - 0x4A];
    void (*state)(struct HoldActor *obj);
    u8 filler50[0x68 - 0x50];
    void (*callback)(struct HoldActor *obj);
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 action;
    u8 flags;
    u8 filler78[0x79 - 0x78];
    u8 childFlags;
    u8 filler7A[0x84 - 0x7A];
    s32 targetX;
    u8 filler88[0x8C - 0x88];
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 speed;
    u8 filler98[0x9C - 0x98];
    s32 timer;
    s32 childAngle;
    s32 childSpeed;
    u32 buttons;
    u16 step;
    u8 filler0AE[0xB2 - 0xAE];
    u16 dh;
};

void sprite_set_action(struct HoldActor *obj, u32 action, u32 arg, u32 extra);
void hold_orbit_start_jump_arc_a(struct HoldActor *obj);
void hold_orbit_start_jump_arc_b(struct HoldActor *obj);
void jump_orbit_spawn_orbit_child_c(struct HoldActor *obj);
void hold_orbit_spawn_orbit_child_a(struct HoldActor *obj);
void end_action(struct HoldActor *obj);
void on_arrive(struct HoldActor *obj);
void random_jump_setup_list_slot_a(struct HoldActor *obj);
void random_jump_setup_list_slot_b(struct HoldActor *obj);
s32 slot_begin_a(struct HoldActor *obj);
s32 slot_begin_b(struct HoldActor *obj);
s32 slot_begin_c(struct HoldActor *obj);
s32 slot_begin_d(struct HoldActor *obj);
void timer_wait_a(struct HoldActor *obj);
void timer_wait_b(struct HoldActor *obj);
void hold_orbit_start_jump_arc_c(struct HoldActor *obj);
void hold_orbit_start_jump_arc_d(struct HoldActor *obj);
void dispatch_slot_orbit(struct HoldActor *obj);
void set_slot_value(u32 id, s32 value);
void hold_orbit_arc_rise_a(struct HoldActor *obj);
void hold_orbit_arc_rise_b(struct HoldActor *obj);
void hold_orbit_arc_rise_c(struct HoldActor *obj);
void hold_orbit_arc_rise_d(struct HoldActor *obj);
void jump_orbit_arc_land_c(struct HoldActor *obj);
void jump_orbit_arc_land_d(struct HoldActor *obj);
void hold_orbit_arc_land_a(struct HoldActor *obj);
void hold_orbit_arc_land_b(struct HoldActor *obj);
void hold_orbit_arc_land_c(struct HoldActor *obj);
void hold_orbit_arc_land_d(struct HoldActor *obj);
u8 try_park_in_slot(struct HoldActor *obj);
void fall_a(struct HoldActor *obj);
void fall_b(struct HoldActor *obj);
struct HoldActor *obj_spawn(struct HoldData *data, u32 kind, s32 x, s32 y, s32 h, s32 a, s32 b);
void orbit_step_e(struct HoldActor *obj);
void orbit_start_a(struct HoldActor *obj);
void orbit_wait_c(struct HoldActor *obj);
void hold_wait_a(struct HoldActor *obj);
void hold_countdown_a(struct HoldActor *obj);
void hold_wait_b(struct HoldActor *obj);
void hold_release(struct HoldActor *obj);
void hold_orbit_circle_a(struct HoldActor *obj);
void hold_orbit_circle_b(struct HoldActor *obj);
void orbit_end_wait_a(struct HoldActor *obj);
void orbit_end_wait_b(struct HoldActor *obj);
extern u8 *gParty;
extern const u8 gAnim278[];
extern const u8 gAnim374[];
void jump_orbit_finish_if_pose_visible_c(struct HoldActor *obj);
void jump_orbit_finish_if_pose_visible_d(struct HoldActor *obj);
void hold_orbit_finish_if_pose_visible_a(struct HoldActor *obj);
void hold_orbit_finish_if_pose_visible_b(struct HoldActor *obj);
void hold_orbit_finish_if_pose_visible_c(struct HoldActor *obj);
void hold_orbit_finish_if_pose_visible_d(struct HoldActor *obj);
void hold_orbit_finish_if_pose_visible_e(struct HoldActor *obj);
void finish_if_pose_visible_f(struct HoldActor *obj);

/* The buttons were let go during the wind-up (orbit_start_a): plays the wind-up frames of
 * animation 0x2054 back to frame 0, two steps a frame (only frames the pose has already
 * shown, pose->count), then cancels with action 4 (pose result 0xC0 / 6) and hands over to
 * hold_release. Any of action bits 3-5 cancels it (end_action). */
void hold_countdown_a(struct HoldActor *obj)
{
    obj->state = hold_countdown_a;
    if (obj->action & 0x38)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->step < 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 6);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->state = hold_release;
        return;
    }
    else if ((s16)obj->step <= 1)
    {
        if (obj->pose->count != 0)
        {
            sprite_set_action(obj, 0, 0x2054, 0);
        }
    }
    else if ((s16)obj->step <= 3)
    {
        if (obj->pose->count > 1)
        {
            sprite_set_action(obj, 0, 0x2054, 1);
        }
    }
    else if ((s16)obj->step <= 5)
    {
        if (obj->pose->count > 2)
        {
            sprite_set_action(obj, 0, 0x2054, 2);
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
        end_action(obj);
        return;
    }
    heldButtons = gSys.held & obj->buttons;
    if (heldButtons == 0)
    {
        obj->timer = 1;
        child = obj->child;
        child->childAngle = 0xB400;
        child->childSpeed = 0xA00;
        sprite_set_action(obj, 2, 0, 0);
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
                sprite_set_action(obj, 4, 0, 0);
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
            sprite_set_action(obj, 5, 0, 0);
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
        end_action(obj);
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
        sprite_set_action(obj, 2, 0x2054, 1);
    }
    if ((s16)obj->step == 5)
    {
        sprite_set_action(obj, 2, 0x2054, 2);
    }
    if ((s16)obj->step == 6)
    {
        sprite_set_action(obj, 2, 0x2054, 3);
    }
    if ((s16)obj->step == 7)
    {
        sprite_set_action(obj, 2, 0x2054, 4);
    }
    if ((s16)obj->step == 8)
    {
        sprite_set_action(obj, 2, 0x2054, 5);
    }
    if ((s16)obj->step == 9)
    {
        ((struct ActionBits *)&child->action)->mode = 3;
        sprite_set_action(obj, 3, 0, 0);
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
        end_action(obj);
    }
    else
    {
        frame = obj->step;
        obj->step = frame + 1;
        if ((s16)frame > 0x17)
        {
            end_action(obj);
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
        end_action(obj);
    }
    else
    {
        step = obj->step;
        obj->step = step + 1;
        if ((s16)step > 0x13)
        {
            end_action(obj);
        }
    }
}

/* The hold has been let go: ends the action if one of the action's sub-action bits (action bits 3-5)
 * is set, or if the pose's flag bit 3 is set. */
void hold_release(struct HoldActor *obj)
{
    if (obj->action & 0x38)
    {
        end_action(obj);
    }
    else if (obj->pose->flags & 8)
    {
        end_action(obj);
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
    obj->callback = end_action;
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
    obj->callback = on_arrive;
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
    sprite_set_action(obj, 4, 0x204D, 0);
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
    sprite_set_action(obj, 4, 0x2000, 0);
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
    sprite_set_action(obj, 5, 0x204D, 0);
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
    sprite_set_action(obj, 5, 0x2000, 0);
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
        if (!try_park_in_slot(obj))
        {
            sprite_set_action(obj, 6, 0x204D, 0);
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
        if (!try_park_in_slot(obj))
        {
            sprite_set_action(obj, 6, 0x2000, 0);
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
        sprite_set_action(obj, 8, 0x204D, 0);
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
        sprite_set_action(obj, 8, 0x2000, 0);
        obj->state = hold_orbit_finish_if_pose_visible_b;
    }
}

void hold_orbit_finish_if_pose_visible_a(struct HoldActor *obj)
{
    /* Once the pose's animation is done, plays sprite action 0 with image 0x204D (the standing pose) and clears the state. */
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Ends the hold once the pose's animation has finished: plays action 0x2000 and returns the actor to state 0. */
void hold_orbit_finish_if_pose_visible_b(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

// Rising half of hero A's jump while holding something (images 0x2000, button A): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding A eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame instead of setting it at once. Once the rise is back at
// or below 0 it shows the falling action 6 in play mode 1 and goes on in fall_a.
void enter_fall_a(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.held & A_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if ((s16)obj->dh <= 0)
    {
        sprite_set_action(obj, 6, 0x2000, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        ((struct FlagsPhase *)&obj->flags)->phase = 1;
        obj->state = fall_a;
    }
}

/* Falling with the fall offset (dh) and speed of a held actor. While button A (keys bit 0) is
   held the speed eases toward -0x7A; released, it is -0x7A at once. On reaching the ground height
   it lands: phase 0, the landing sprite action, and the next state. */
void fall_a(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.held & A_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if (obj->height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action(obj, 8, 0x2000, 0);
        obj->state = hold_orbit_finish_if_pose_visible_d;
    }
}

// Rising half of hero B's jump while holding something (images 0x204D, button B): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding B eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame instead of setting it at once. Once the rise is back at
// or below 0 it shows the falling action 6 in play mode 1 and goes on in fall_b.
void enter_fall_b(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.held & B_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if ((s16)obj->dh <= 0)
    {
        sprite_set_action(obj, 6, 0x204D, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        ((struct FlagsPhase *)&obj->flags)->phase = 1;
        obj->state = fall_b;
    }
}

/* One frame of a held object's fall under button B: it moves by its speed, and the speed
 * eases toward the terminal fall speed -0x7A while B is held (it snaps there when released).
 * On reaching the ground it plays the landing pose (0x204D) and switches to the
 * hold_orbit_finish_if_pose_visible_c state. */
void fall_b(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.held & B_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if (obj->height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action(obj, 8, 0x204D, 0);
        obj->state = hold_orbit_finish_if_pose_visible_c;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the actor stops here. */
void hold_orbit_finish_if_pose_visible_c(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the object's pose is visible (pose flag 8), sets sprite action 0 with image 0x2000
   and clears the state, which ends the orbit step. */
void hold_orbit_finish_if_pose_visible_d(struct HoldActor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Starts the jump state that matches the actor's slot: slot -1 begins jump "d", slot -2
   begins jump "c" (other slots start nothing). Then the actor's callback becomes on_arrive. Returns 1. */
s32 dispatch_slot_jump(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        slot_begin_d(obj);
    }
    else if (obj->data->slot == -2)
    {
        slot_begin_c(obj);
    }
    obj->callback = on_arrive;
    return 1;
}

/* Starts the jump-arc state for a hold actor: its animation is gAnim374, the two flag bits 5-6 are
 * cleared, and its data's slotValue is the stat at +0x2A of the second bro's gParty record (0x3C in). */
s32 slot_begin_c(struct HoldActor *obj)
{
    u8 *bro;

    obj->anim = gAnim374;
    bro = gParty + 0x3C;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(bro + 0x2A);
    obj->state = hold_orbit_start_jump_arc_c;
    return 1;
}

/* Starts the "d" jump-orbit: sets its animation to gAnim278, clears the object's two switch bits,
   copies the party's u16 at 0x2A into its data's slot value, and moves to hold_orbit_start_jump_arc_d. */
s32 slot_begin_d(struct HoldActor *obj)
{
    u8 *entry;

    obj->anim = gAnim278;
    entry = gParty;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(entry + 0x2A);
    obj->state = hold_orbit_start_jump_arc_d;
    return 1;
}

/* Starts the arc-c jump after a hold: clears switch 0x2B, sets the jump's vertical speed to
   -0x48 and its height to (sqrt(0x3F1440) - 0x48) / 2, sets the pose to action 5 at 0x204D with
   mode 1, and moves on to hold_orbit_arc_rise_c. */
void hold_orbit_start_jump_arc_c(struct HoldActor *obj)
{
    s32 len;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    len = isqrt(0x003F1440);
    obj->dh = (len - 0x48) / 2;
    obj->speed = -0x48;
    sprite_set_action(obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_c;
}

/* Starts the first hold-orbit jump (variant D): clears slot 0x2B, sets dh to half the distance between the
 * integer square root of 0x4D1E40 (gMathRoutines) and 0x58, sets the upward speed to -0x58, plays action 5
 * with sprite offset 0x2000, sets the pose mode to 1 and moves the state to hold_orbit_arc_rise_d. */
void hold_orbit_start_jump_arc_d(struct HoldActor *obj)
{
    s32 startHeight;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    startHeight = isqrt(0x004D1E40);
    obj->dh = (startHeight - 0x58) / 2;
    obj->speed = -0x58;
    sprite_set_action(obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_d;
}

/* Rises along the orbit arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to hold_orbit_arc_land_c, unless try_park_in_slot parks the actor;
   otherwise starts action 6, sets the pose mode to 1 and the phase to 1. */
void hold_orbit_arc_rise_c(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_c;
        if (!try_park_in_slot(obj))
        {
            sprite_set_action(obj, 6, 0x204D, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* One frame of the rising hold-orbit arc: adds the speed to dh and moves the height to match.
   Once dh reaches zero the object lands: it parks in a free slot if it can, otherwise it plays
   sprite action 6 in hold mode 1 and is marked in phase 1. */
void hold_orbit_arc_rise_d(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_d;
        if (!try_park_in_slot(obj))
        {
            sprite_set_action(obj, 6, 0x2000, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* One frame of the falling end of the hold-orbit arc: adds the speed to the vertical offset dh and
 * sets the height from it. When the height reaches the ground, the actor snaps onto it, leaves the
 * arc phase (phase 0), plays sprite action 8 and waits in hold_orbit_finish_if_pose_visible_e. */
void hold_orbit_arc_land_c(struct HoldActor *obj)
{
    s32 height;

    obj->dh = obj->dh + obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->height = height;
    if (height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action(obj, 8, 0x204D, 0);
        obj->state = hold_orbit_finish_if_pose_visible_e;
    }
}

/* One frame of the landing: the vertical speed is added to dh and the height follows it. When
   the height reaches the ground, the phase is cleared, the object snaps onto the ground,
   plays action 8 and waits in finish_if_pose_visible_f. */
void hold_orbit_arc_land_d(struct HoldActor *obj)
{
    s32 height;

    obj->dh = obj->dh + obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->height = height;
    if (height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action(obj, 8, 0x2000, 0);
        obj->state = finish_if_pose_visible_f;
    }
}

/* Once the pose's animation is done (POSE_ANIM_DONE), plays sprite action 0 with image 0x204D and
 * clears the state so the actor stops here. */
void hold_orbit_finish_if_pose_visible_e(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Waits for the pose's flag 8 (its animation has finished). Then plays action 0 with 0x2000 and
 * clears the state. */
void finish_if_pose_visible_f(struct HoldActor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Starts a random jump for the list slot the actor's data names: slot -1 uses
   random_jump_setup_list_slot_b, slot -2 uses random_jump_setup_list_slot_a. Any
   other slot does nothing here. Then the arrival callback is set to on_arrive. */
s32 dispatch_slot_list(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        random_jump_setup_list_slot_b(obj);
    }
    else if (obj->data->slot == -2)
    {
        random_jump_setup_list_slot_a(obj);
    }
    obj->callback = on_arrive;
    return 1;
}
