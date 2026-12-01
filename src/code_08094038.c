#include "global.h"
#include "ram_routines.h"

/* The actor's animated sprite, stepped by sprite_step_e6a0. */
struct Pose
{
    u8 filler0[0x11];
    u8 dir;
    u8 flags;           /* see struct PoseMode */
    u8 filler13[0x20 - 0x13];
    u8 result;          /* animation speed per step */
    u8 filler21[0x23 - 0x21];
    u8 count;           /* current frame of the animation */
};

struct PoseMode
{
    u8 filler0[0x12];
    u8 unk12_0 : 1;
    u8 mode : 2;        /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 unk12_3 : 1;     /* set when the animation has reached its end */
    u8 hold : 1;        /* freezes the animation on its current frame */
    u8 unk12_5 : 3;
};

struct DataLockBits
{
    u8 unk0 : 2;
    u8 locked : 1;
    u8 unk3 : 5;
};

struct Data
{
    u8 filler0[0xE0];
    s32 ground;
    u8 fillerE4[0xEC - 0xE4];
    s16 slot;
    u8 fillerEE[0x111 - 0xEE];
    u8 lock;
    u8 filler112[0x114 - 0x112];
    u32 slotValue;
    u8 filler118[0x12D - 0x118];
    u8 kind;
};

struct ActionBits
{
    u8 filler0[0x76];
    u8 unk76_0 : 1;
    u8 mode : 2;
    u8 unk76_3 : 5;
};

#define POSE_ANIM_DONE 0x08 // Pose.flags: the current animation has finished

struct Actor
{
    u8 filler0[0x8];
    struct Pose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    u8 filler14[0x18 - 0x14];
    s32 h;              /* drawn height: baseH + dh while an arc runs */
    u8 filler1C[0x28 - 0x1C];
    struct Data *data;
    u8 filler2C[0x30 - 0x2C];
    struct Actor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;          /* height the current jump arc started from */
    u8 filler44[0x4C - 0x44];
    void (*state)(struct Actor *);
    u8 filler50[0x68 - 0x50];
    void (*callback)(struct Actor *);
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 action;
    u8 phase : 3;
    u8 unk77_3 : 2;
    u8 unk77_5 : 1;
    u8 unk77_6 : 1;
    u8 unk77_7 : 1;
    u8 filler78[0x94 - 0x78];
    s32 speed;          /* vertical velocity, added to dh every step */
    u8 filler98[0x9C - 0x98];
    s32 timer;
    s32 angle;
    s32 angleSpeed;
    s32 buttons;
    s16 step;
    u8 fillerAE[0xB2 - 0xAE];
    u16 dh;             /* height offset above baseH; negative once the arc is falling */
};
extern u8 *gParty;
extern u8 *gWorld;
struct KeyState
{
    u8 filler0[0x3C];
    u16 held;
};

extern struct KeyState gSys;

void set_slot_value(u32 id, s32 value);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
extern const u8 gAnim278[];
extern const u8 gAnim374[];
void hold_decay_jump_timer_arc_a(struct Actor *obj);
void hold_decay_jump_timer_arc_b(struct Actor *obj);
void hold_decay_jump_timer_arc_c(struct Actor *obj);
void hold_decay_jump_timer_arc_d(struct Actor *obj);
void hold_decay_jump_timer_arc_e(struct Actor *obj);
void hold_decay_jump_timer_arc_f(struct Actor *obj);
s32 try_park_in_slot(struct Actor *obj);
void visible_action_204d(struct Actor *obj);
void visible_action_2000(struct Actor *obj);
void jump_arc_land(struct Actor *obj);
void hold_decay_arc_land_a(struct Actor *obj);
void hold_decay_arc_land_b(struct Actor *obj);
void hold_decay_arc_land_c(struct Actor *obj);
void hold_decay_arc_land_d(struct Actor *obj);
void hold_decay_arc_land_e(struct Actor *obj);
void charge_release_arc_land_c(struct Actor *obj);
void charge_release_arc_land_d(struct Actor *obj);
void hold_decay_finish_if_pose_visible_a(struct Actor *obj);
void hold_decay_finish_if_pose_visible_b(struct Actor *obj);
void hold_decay_finish_if_pose_visible_c(struct Actor *obj);
void hold_decay_finish_if_pose_visible_d(struct Actor *obj);
void charge_release_finish_if_pose_visible_c(struct Actor *obj);
void charge_release_finish_if_pose_visible_d(struct Actor *obj);
void hold_decay_orbit_step_a(struct Actor *obj);
void hold_decay_dispatch_slot_spawn(struct Actor *obj);
void hold_decay_orbit_step_b(struct Actor *obj);
void hold_decay_arc_rise_a(struct Actor *obj);
void hold_decay_hold_release_a(struct Actor *obj);
void hold_decay_timer_start_orbit_b(struct Actor *obj);
void step_end_action_23(struct Actor *obj);
void hold_decay_end_action_if_busy(struct Actor *obj);
void hold_decay_hold_idle_b(struct Actor *obj);
void hold_decay_arc_rise_b(struct Actor *obj);
void hold_decay_arc_rise_c(struct Actor *obj);
void hold_decay_arc_rise_d(struct Actor *obj);
void hold_decay_arc_rise_e(struct Actor *obj);
void hold_decay_arc_rise_f(struct Actor *obj);
void charge_release_arc_rise_c(struct Actor *obj);
void charge_release_arc_rise_d(struct Actor *obj);
void sprite_set_action(struct Actor *obj, u32 action, u32 part, u32 extra);
void end_action(struct Actor *obj);
void on_arrive(struct Actor *obj);
void charge_release_spawn_orbit_child_c(struct Actor *obj);
void hold_decay_spawn_orbit_child(struct Actor *obj);
u32 hold_decay_random_pause_jump_a(struct Actor *obj);
u32 hold_decay_random_pause_jump_b(struct Actor *obj);
u32 random_jump_c(struct Actor *obj);
u32 random_jump_d(struct Actor *obj);
u32 random_jump_e(struct Actor *obj);
u32 random_jump_f(struct Actor *obj);
u32 random_pause_jump_c(struct Actor *obj);
u32 random_pause_jump_d(struct Actor *obj);
void hold_decay_start_jump_arc_a(struct Actor *obj);
void hold_decay_start_jump_arc_b(struct Actor *obj);
void hold_decay_start_jump_arc_c(struct Actor *obj);
void hold_decay_start_jump_arc_d(struct Actor *obj);
void hold_decay_start_jump_arc_e(struct Actor *obj);
void hold_decay_start_jump_arc_f(struct Actor *obj);
void charge_release_start_jump_arc_c(struct Actor *obj);
void charge_release_start_jump_arc_d(struct Actor *obj);
void timer_start_jump_c(struct Actor *obj);
void timer_start_jump_d(struct Actor *obj);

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
    action = obj->action & 0x38;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
    if (obj->step == 0)
    {
        sprite_set_action(obj, 0, 0x2054, 0);
    }
    if (obj->step == 3)
    {
        sprite_set_action(obj, 0, 0x2054, 1);
    }
    if (obj->step == 6)
    {
        sprite_set_action(obj, 0, 0x2054, 2);
    }
    if (obj->step == 9)
    {
        sprite_set_action(obj, 0, 0x2054, 3);
    }
    if (obj->step != 12)
    {
        if ((gSys.held & obj->buttons) == 0)
        {
            /* let go early: rewind the charge */
            obj->step = obj->step * 3;
            obj->state = hold_decay_hold_release_a;
            return;
        }
    }
    else
    {
        /* fully charged */
        sprite_set_action(obj, 1, 0, 0);
        ((struct PoseMode *)obj->pose)->mode = 0;
        obj->step = action;
        obj->state = hold_decay_hold_idle_b;
    }
    ((struct PoseMode *)obj->pose)->hold = 1;
    obj->step++;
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
    action = obj->action & 0x38;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
    if (obj->step < 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->pose->result = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
        ((struct PoseMode *)obj->pose)->hold = 0;
        obj->state = hold_decay_end_action_if_busy;
        return;
    }
    if (obj->step <= 8)
    {
        if (obj->pose->count != 0)
        {
            sprite_set_action(obj, 0, 0x2054, 0);
        }
    }
    else if (obj->step <= 17)
    {
        if (obj->pose->count > 1)
        {
            sprite_set_action(obj, 0, 0x2054, 1);
        }
    }
    else if (obj->step <= 26)
    {
        if (obj->pose->count > 2)
        {
            sprite_set_action(obj, 0, 0x2054, 2);
        }
    }
    ((struct PoseMode *)obj->pose)->hold = 1;
    obj->step -= 3;
}

/* Variant b, holding: while the actor's buttons stay held, counts obj->step up (the pose stops
 * holding after step 0x1D). Letting go waits 10-14 frames in hold_decay_timer_start_orbit_b.
 * Held past step 0x2C the move ends: data kind 0x1E waits until gWorld[9]'s high nibble is 1 and
 * then plays action 4 (result 0xC0 / 12), any other kind plays action 5. */
void hold_decay_hold_idle_b(struct Actor *obj)
{
    u32 held;
    if (obj->action & 0x38)
    {
        end_action(obj);
        return;
    }
    held = gSys.held & obj->buttons;
    if (held == 0)
    {
        obj->timer = rand_below(5, mt19937_next()) + 10;
        sprite_set_action(obj, 6, 0, 0);
        ((struct PoseMode *)obj->pose)->mode = 0;
        obj->state = hold_decay_timer_start_orbit_b;
        obj->step = held;
        return;
    }
    if (obj->step > 0x2C)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld[9] & 0xF0) == 0x10)
            {
                sprite_set_action(obj, 4, 0, 0);
                ((struct PoseMode *)obj->pose)->mode = 1;
                obj->pose->result = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
            }
            else
            {
                obj->step = 0x2D;
                return;
            }
        }
        else
        {
            sprite_set_action(obj, 5, 0, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
        }
        ((struct PoseMode *)obj->pose)->hold = 0;
        obj->state = hold_decay_end_action_if_busy;
    }
    else
    {
        if (obj->step > 0x1D)
        {
            ((struct PoseMode *)obj->pose)->hold = 0;
        }
        obj->step++;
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

    if (obj->action & 0x38)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)child)->mode = 1;
    child->angle += child->angleSpeed;
    tableIdx = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(child->angle, 360);
    cosTable = gCosineTable;
    child->x = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 24;
    centerH = obj->baseH + 0x1A00;
    child->h = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (obj->pose->dir & 0x40)
        child->angleSpeed += 0x998;
    else
        child->angleSpeed -= 0x998;
    if (obj->step == 3)
        sprite_set_action(obj, 2, 0x2054, 1);
    if (obj->step == 5)
        sprite_set_action(obj, 2, 0x2054, 2);
    if (obj->step == 6)
        sprite_set_action(obj, 2, 0x2054, 3);
    if (obj->step == 7)
        sprite_set_action(obj, 2, 0x2054, 4);
    if (obj->step == 8)
        sprite_set_action(obj, 2, 0x2054, 5);
    if (obj->step == 9)
    {
        ((struct ActionBits *)child)->mode = 3;
        sprite_set_action(obj, 3, 0, 0);
        ((struct PoseMode *)obj->pose)->mode = 0;
        ((struct PoseMode *)obj->pose)->hold = 0;
        obj->step = 0;
        obj->state = step_end_action_23;
        if (obj->data != NULL)
            ((struct DataLockBits *)&obj->data->lock)->locked = 1;
    }
    else
    {
        ((struct PoseMode *)obj->pose)->hold = 1;
        obj->step++;
    }
}

/* Waiting state after the orbit's release: unlocks the actor's data, then counts obj->step up.
 * Any action bits end the action at once; otherwise it ends once step passes 0x17 (24 steps). */
void step_end_action_23(struct Actor *obj)
{
    struct Data *data;
    u16 step;

    data = obj->data;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->lock)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action(obj);
    }
    else
    {
        step = obj->step;
        obj->step = step + 1;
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

    if (obj->action & 0x38)
    {
        end_action(obj);
    }
    else if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        child = obj->child;
        child->angle = 0xB400;
        child->angleSpeed = 0xA00;
        sprite_set_action(obj, 2, 0, 0);
        ((struct PoseMode *)obj->pose)->hold = 1;
        obj->state = hold_decay_orbit_step_b;
    }
}

/* Ending state of the step-based orbit (the 19-frame variant): unlocks the object's data, then ends the action at once
 * if an action kind was set (action bits 3-5, the action was interrupted), otherwise after 20 frames of step counting. */
void step_end_action_19(struct Actor *obj)
{
    struct Data *data;
    u16 previousStep;

    data = obj->data;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->lock)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action(obj);
    }
    else
    {
        previousStep = obj->step;
        obj->step = previousStep + 1;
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

    if (obj->action & 0x38)
    {
        end_action(obj);
    }
    else if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        child = obj->child;
        child->angle = 0xB400;
        child->angleSpeed = -0x1CC;
        sprite_set_action(obj, 2, 0, 0);
        ((struct PoseMode *)obj->pose)->hold = 1;
        obj->state = hold_decay_orbit_step_a;
    }
}

/* Ends the hold-decay action when it has been interrupted (action bits 3-5 set) or when the pose's animation has reached its end (visible). */
void hold_decay_end_action_if_busy(struct Actor *obj)
{
    if (obj->action & 0x38)
    {
        end_action(obj);
    }
    else if (obj->pose->flags & POSE_ANIM_DONE)
    {
        end_action(obj);
    }
}

/* Parks the actor in its party slot: clears its flag bits, copies the party member's value at +0x2C
   (the member is gParty entry ~slot, 0x3C bytes each) into data->slotValue, and sets the
   spawn-and-decay state. Always returns 1. */
u32 hold_decay_setup_slot_state(struct Actor *obj)
{
    struct Data *data;
    u32 *slotValue;
    u8 *member;

    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    slotValue = &data->slotValue;
    member = gParty;
    member += (~data->slot) * 0x3C;
    *slotValue = *(u16 *)(member + 0x2C);
    obj->state = hold_decay_dispatch_slot_spawn;
    obj->callback = end_action;
    return 1;
}

/* Starts the random pause-jump for the slot in obj->data: slot -1 uses hold_decay_random_pause_jump_b,
   slot -2 uses hold_decay_random_pause_jump_a. Either way the object's callback becomes on_arrive. */
u32 hold_decay_dispatch_slot_pause_jump(struct Actor *obj)
{
    s16 slot = obj->data->slot;

    if (slot == -1)
    {
        hold_decay_random_pause_jump_b(obj);
    }
    else if (slot == -2)
    {
        hold_decay_random_pause_jump_a(obj);
    }
    obj->callback = on_arrive;
    return 1;
}

/* Spawns the orbit child for the actor's slot: slot -1 is the lead member (charge_release_spawn_orbit_child_c), any other slot the second one (hold_decay_spawn_orbit_child). */
void hold_decay_dispatch_slot_spawn(struct Actor *obj)
{
    if (obj->data->slot == -1)
    {
        charge_release_spawn_orbit_child_c(obj);
    }
    else
    {
        hold_decay_spawn_orbit_child(obj);
    }
}

u32 hold_decay_random_pause_jump_a(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct Data *data;

    obj->anim = gAnim374;
    member = gParty;
    member += 0x3C; /* entry 1 */
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(5, mt19937_next()) + 10;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->timer = delay;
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
    struct Data *data;

    obj->anim = gAnim278;
    member = gParty;
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(6, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->timer = delay;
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
    obj->speed = -0x48;
    sprite_set_action(obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_a;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the arc-a jump
   after the hold decays. */
void hold_decay_jump_timer_arc_a(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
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
    obj->speed = -0x58;
    sprite_set_action(obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_b;
}

void hold_decay_jump_timer_arc_b(struct Actor *obj)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_decay_start_jump_arc_b(obj);
    }
}

/* One frame of the rising hold-decay jump arc (variant a, lands with sprite image 0x204D): adds the
   speed to dh and moves the height to match. Once dh reaches zero the object switches to
   hold_decay_arc_land_a, parks in a free slot if it can, otherwise it plays sprite action 6 and is
   marked in phase 1. */
void hold_decay_arc_rise_a(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_a;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x204D, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Rises along the decay arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to hold_decay_arc_land_b, unless try_park_in_slot parks the actor;
   otherwise starts action 6 with the 0x2000 argument, sets the pose mode to 1 and the phase to 1. */
void hold_decay_arc_rise_b(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_b;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x2000, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Landing step of a hold-decay jump: the fall speed is added to the height offset dh. When the actor
 * reaches the ground it snaps onto it, plays the landing action (0x204D) and waits for the pose to be visible. */
void hold_decay_arc_land_a(struct Actor *obj)
{
    s32 height;

    obj->dh += obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->h = height;
    if (height <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_a;
    }
}

/* Landing part of the decay arc: each frame adds speed to dh and sets h = baseH + dh, until h reaches
   the ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the
   landing (hold_decay_finish_if_pose_visible_b). */
void hold_decay_arc_land_b(struct Actor *obj)
{
    s32 newH;

    obj->dh += obj->speed;
    newH = obj->baseH + (s16)obj->dh;
    obj->h = newH;
    if (newH <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_b;
    }
}

/* Once the pose's animation is done (POSE_ANIM_DONE), plays sprite action 0 with image 0x204D and
 * clears the state so the actor stops here. */
void hold_decay_finish_if_pose_visible_a(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the pose shows the landing (POSE_ANIM_DONE), plays sprite action 0 with image 0x2000 and
   clears the state so the actor stops here. Second half of hold_decay_arc_land_b. */
void hold_decay_finish_if_pose_visible_b(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Jump set-up for the party member in slot -1 (gParty entry 0; called by
 * dispatch_slot_random_jump_a): animation gAnim278, copies the member's u16 at +0x2A into
 * data->slotValue and waits a random 4..9 frames in action 4 (hold_decay_jump_timer_arc_d)
 * before the jump (hold_decay_start_jump_arc_d, speed -0x58). dh = (sqrt(0x6E1E40) - 0x58) / 2. */
u32 random_jump_c(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct Data *data;
    s32 (*sqrt_fn)(u32);

    obj->anim = gAnim278;
    member = gParty;
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(6, mt19937_next()) + 4;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->timer = delay;
        obj->state = hold_decay_jump_timer_arc_d;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_d;
    }
    sqrt_fn = (s32 (*)(u32))gMathRoutines; /* iwram_sqrt's copy */
    obj->dh = (sqrt_fn(0x006E1E40) - 0x58) / 2;
    return 1;
}

/* Jump set-up for the party member in slot -2 (gParty entry 1, 0x3C bytes each; called by
 * dispatch_slot_random_jump_a): animation gAnim374, copies the member's u16 at +0x2A into
 * data->slotValue and waits a random 5..15 frames in action 4 (hold_decay_jump_timer_arc_c)
 * before the jump (hold_decay_start_jump_arc_c, speed -0x48). dh = (sqrt(0x5A1440) - 0x48) / 2. */
u32 random_jump_d(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct Data *data;
    s32 (*sqrt_fn)(u32);

    obj->anim = gAnim374;
    member = gParty;
    member += 0x3C;
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->timer = delay;
        obj->state = hold_decay_jump_timer_arc_c;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_c;
    }
    sqrt_fn = (s32 (*)(u32))gMathRoutines; /* iwram_sqrt's copy */
    obj->dh = (sqrt_fn(0x005A1440) - 0x48) / 2;
    return 1;
}

/* Launches the jump once the hold timer runs out: sets slot 0x2B to -1, starts the upward speed
 * (-0x48), plays the jump animation (action 5, arg 0x204D), holds its last frame and hands over to the rise. */
void hold_decay_start_jump_arc_c(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->speed = -0x48;
    sprite_set_action(obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_c;
}

/* Jump-arc timer step for the hold-decay actor: counts the timer down one frame. When it reaches zero,
   sets the pose result to 0x10 and starts the jump arc (hold_decay_start_jump_arc_c). */
void hold_decay_jump_timer_arc_c(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_decay_start_jump_arc_c(obj);
    }
}

/* Starts jump arc d: sets slot 0x2B to -1, gives obj a speed of -0x58, plays sprite action 5 with pose
   mode 1 and then moves on to hold_decay_arc_rise_d. */
void hold_decay_start_jump_arc_d(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->speed = -0x58;
    sprite_set_action(obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_d;
}

void hold_decay_jump_timer_arc_d(struct Actor *obj)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_decay_start_jump_arc_d(obj);
    }
}

/* Picks the random-jump state from the actor's slot: slot -1 starts random_jump_c,
   slot -2 starts random_jump_d (other slots start nothing). The callback becomes on_arrive. Returns 1. */
u32 dispatch_slot_random_jump_a(struct Actor *obj)
{
    s16 slot = obj->data->slot;

    if (slot == -1)
    {
        random_jump_c(obj);
    }
    else if (slot == -2)
    {
        random_jump_d(obj);
    }
    obj->callback = on_arrive;
    return 1;
}

/*
 * Rising half of a decay-hold jump arc: adds the speed to the vertical offset dh and sets the
 * height above the base. Once the arc peaks (dh <= 0) it switches to landing, and unless the
 * object parks in a slot it plays action 6 (sprite 0x204D), sets the pose mode to 1 and the phase to 1.
 */
void hold_decay_arc_rise_c(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_c;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x204D, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Rising half of a jump arc: dh climbs by speed each step and h follows it. Once dh reaches
 * zero the arc has peaked, so the actor lands next (hold_decay_arc_land_d). It tries to park
 * in a slot first; if it doesn't park, it plays action 6 and holds its pose on the last frame. */
void hold_decay_arc_rise_d(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_d;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x2000, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Landing step of a hold-decay jump: the fall speed is added to the height offset dh. When the actor
 * reaches the ground it snaps onto it, plays the landing action (0x204D) and waits for the pose to be visible. */
void hold_decay_arc_land_c(struct Actor *obj)
{
    s32 height;

    obj->dh += obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->h = height;
    if (height <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_c;
    }
}

/* Landing part of the decay arc: each frame adds speed to dh and sets h = baseH + dh, until h reaches
   the ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the
   landing (hold_decay_finish_if_pose_visible_d). */
void hold_decay_arc_land_d(struct Actor *obj)
{
    s32 newH;

    obj->dh += obj->speed;
    newH = obj->baseH + (s16)obj->dh;
    obj->h = newH;
    if (newH <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_d;
    }
}

/* Landing wait of a hold-decay jump (variant c, Luigi's animation base): once the pose's animation
 * has reached its end (flags bit 3), plays standing action 0 with image 0x204D and clears the state. */
void hold_decay_finish_if_pose_visible_c(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Landing wait of a hold-decay jump (variant d): once the pose shows the landing (POSE_ANIM_DONE),
 * plays standing action 0 with image 0x2000 and clears the state so the actor stops here. */
void hold_decay_finish_if_pose_visible_d(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Jump set-up for the party member in slot -1 (gParty entry 0; called by
 * dispatch_slot_random_jump_b): animation gAnim278, copies the member's u16 at +0x2A into
 * data->slotValue and waits a random 7..11 frames in action 4 (hold_decay_jump_timer_arc_f)
 * before the jump (hold_decay_start_jump_arc_f, speed -0x58). dh = (sqrt(0x6E1E40) - 0x58) / 2. */
u32 random_jump_e(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct Data *data;
    s32 (*sqrt_fn)(u32);

    obj->anim = gAnim278;
    member = gParty;
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(5, mt19937_next()) + 7;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->timer = delay;
        obj->state = hold_decay_jump_timer_arc_f;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_f;
    }
    sqrt_fn = (s32 (*)(u32))gMathRoutines; /* iwram_sqrt's copy */
    obj->dh = (sqrt_fn(0x006E1E40) - 0x58) / 2;
    return 1;
}

/* Starts the jump of the hero in slot -2 (party entry 1; random_jump_e does entry 0): copies the
   party entry's u16 at 0x2A into data->slotValue, then waits a random 5-15 frames in action 4
   (hold_decay_jump_timer_arc_e) before hold_decay_start_jump_arc_e jumps off at speed -0x48.
   dh gets (sqrt(0x5A1440) - 0x48) / 2, using the RAM copy of the square root routine. */
u32 random_jump_f(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct Data *data;
    s32 (*sqrt)(u32);

    obj->anim = gAnim374;
    member = gParty;
    member += 0x3C; /* entry 1 */
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 0;
        obj->timer = delay;
        obj->state = hold_decay_jump_timer_arc_e;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_e;
    }
    sqrt = (s32 (*)(u32))gMathRoutines;
    obj->dh = (sqrt(0x005A1440) - 0x48) / 2;
    return 1;
}

/* Starts the rising half of a hold-decay jump: sets the upward speed (-0x48), plays the jump animation
 * (action 5, with Luigi's animation set 0x204D) and holds its last frame. The arc is then stepped by
 * hold_decay_arc_rise_e. */
void hold_decay_start_jump_arc_e(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->speed = -0x48;
    sprite_set_action(obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_e;
}

/* Counts the jump timer down one frame; when it runs out, sets the pose result to 0x10 and starts jump arc e. */
void hold_decay_jump_timer_arc_e(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_decay_start_jump_arc_e(obj);
    }
}

/* Starts the jump: plays sound 0x2B, launches the object upward at speed -0x58, switches to sprite action 5
   with pose mode 1, and hands over to hold_decay_arc_rise_f. */
void hold_decay_start_jump_arc_f(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->speed = -0x58;
    sprite_set_action(obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_f;
}

/* Counts the wait before the jump down; when it runs out, sets the pose result to 0x10 and starts the
 * jump (hold_decay_start_jump_arc_f). */
void hold_decay_jump_timer_arc_f(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_decay_start_jump_arc_f(obj);
    }
}

u32 dispatch_slot_random_jump_b(struct Actor *obj)
{
    s16 slot = obj->data->slot;

    /* Starts the random jump for the hero in the object's slot (-1 Mario, -2 Luigi), then sets the arrival handler. */
    if (slot == -1)
    {
        random_jump_e(obj);
    }
    else if (slot == -2)
    {
        random_jump_f(obj);
    }
    obj->callback = on_arrive;
    return 1;
}

/* Rise of a hold-decay jump arc: each frame adds speed to dh (the height offset above baseH) and
 * sets h = baseH + dh. Once dh is 0 or below, the hero lands in hold_decay_arc_land_e; if it doesn't
 * park in a slot it starts the fall (action 6, Luigi's animation set 0x204D), holds the last frame
 * and sets phase 1. */
void hold_decay_arc_rise_e(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_e;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x204D, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* One frame of the rising hold-decay jump arc (variant f, lands with sprite image 0x2000): adds the
   speed to dh and moves the height to match. Once dh reaches zero the object switches to
   charge_release_arc_land_d, parks in a free slot if it can, otherwise it plays sprite action 6 and
   is marked in phase 1. */
void hold_decay_arc_rise_f(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = charge_release_arc_land_d;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x2000, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Landing step of a charge-release jump: the fall speed is added to the height offset dh. When the actor
 * reaches the ground it snaps onto it, plays the landing action (0x204D) and waits for the pose to be visible. */
void hold_decay_arc_land_e(struct Actor *obj)
{
    s32 height;

    obj->dh += obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->h = height;
    if (height <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = charge_release_finish_if_pose_visible_c;
    }
}

/* Jump arc descent for a charge release: adds the vertical speed to the arc's
 * height offset, and once the actor is at or below the ground it lands: the
 * animation holds its last frame and the state waits for that frame to show. */
void charge_release_arc_land_d(struct Actor *obj)
{
    s32 height;

    obj->dh += obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->h = height;
    if (height <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = charge_release_finish_if_pose_visible_d;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the actor stops here. */
void charge_release_finish_if_pose_visible_c(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

void charge_release_finish_if_pose_visible_d(struct Actor *obj)
{
    /* Once the pose's animation has played out, switch the actor to animation 0x2000 and clear its state. */
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Jump set-up for the party member in slot -1 (gParty entry 0; called by
 * dispatch_slot_random_pause_jump): animation gAnim278, copies the member's u16 at +0x2A into
 * data->slotValue and waits a random 2..5 frames in action 4 (timer_start_jump_d) before the
 * jump (charge_release_start_jump_arc_d, speed -0x58). dh = (sqrt(0x6E1E40) - 0x58) / 2. */
u32 random_pause_jump_c(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct Data *data;
    s32 (*sqrt_fn)(u32);

    obj->anim = gAnim278;
    member = gParty;
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(4, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->timer = delay;
        obj->state = timer_start_jump_d;
    }
    else
    {
        obj->state = charge_release_start_jump_arc_d;
    }
    sqrt_fn = (s32 (*)(u32))gMathRoutines; /* iwram_sqrt's copy */
    obj->dh = (sqrt_fn(0x006E1E40) - 0x58) / 2;
    return 1;
}

/* Jump set-up for the party member in slot -2 (gParty entry 1, 0x3C bytes each; called by
 * dispatch_slot_random_pause_jump): animation gAnim374, copies the member's u16 at +0x2A into
 * data->slotValue and waits a random 5..15 frames in action 4 (timer_start_jump_c) before the
 * jump (charge_release_start_jump_arc_c, speed -0x48). dh = (sqrt(0x5A1440) - 0x48) / 2. */
u32 random_pause_jump_d(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct Data *data;
    s32 (*sqrt_fn)(u32);

    obj->anim = gAnim374;
    member = gParty;
    member += 0x3C;
    obj->unk77_6 = 0;
    obj->unk77_5 = 0;
    data = obj->data;
    data->slotValue = *(u16 *)(member + 0x2A);
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->timer = delay;
        obj->state = timer_start_jump_c;
    }
    else
    {
        obj->state = charge_release_start_jump_arc_c;
    }
    sqrt_fn = (s32 (*)(u32))gMathRoutines; /* iwram_sqrt's copy */
    obj->dh = (sqrt_fn(0x005A1440) - 0x48) / 2;
    return 1;
}

/* Starts the rising half of a charge-release jump: frees slot 0x2B, gives the actor an upward speed
   of -0x48, plays sprite action 5 with image 0x204D, holds the animation on its last frame, and
   hands over to charge_release_arc_rise_c. */
void charge_release_start_jump_arc_c(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->speed = -0x48;
    sprite_set_action(obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = charge_release_arc_rise_c;
}

/* Jump-arc timer step: counts the timer down one frame. When it reaches zero, sets the pose result to
   0x10 and starts the jump arc (charge_release_start_jump_arc_c). */
void timer_start_jump_c(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        charge_release_start_jump_arc_c(obj);
    }
}

/* Starts the charge-release jump (variant d): plays sound 0x2B, gives the actor an upward speed of
   -0x58, switches it to sprite action 5 with pose mode 1, and moves it on to charge_release_arc_rise_d. */
void charge_release_start_jump_arc_d(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->speed = -0x58;
    sprite_set_action(obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = charge_release_arc_rise_d;
}

/* Counts obj->timer down one frame at a time. When it runs out, sets the pose result to 0x10 and starts the charge-release jump arc. */
void timer_start_jump_d(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        charge_release_start_jump_arc_d(obj);
    }
}

/* Picks the random pause-then-jump state from the actor's slot: slot -1 starts
   random_pause_jump_c, slot -2 starts random_pause_jump_d (other slots start nothing).
   The callback becomes on_arrive. Returns 1. */
u32 dispatch_slot_random_pause_jump(struct Actor *obj)
{
    s16 slot = obj->data->slot;

    if (slot == -1)
    {
        random_pause_jump_c(obj);
    }
    else if (slot == -2)
    {
        random_pause_jump_d(obj);
    }
    obj->callback = on_arrive;
    return 1;
}

/* Rises along the release arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to charge_release_arc_land_c, unless try_park_in_slot parks the actor;
   otherwise starts action 6 with the 0x204D argument, sets the pose mode to 1 and the phase to 1. */
void charge_release_arc_rise_c(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = charge_release_arc_land_c;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x204D, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Rising phase of a charge-release jump: each frame adds speed to the height offset dh
 * (h = baseH + dh). When dh reaches zero the actor lands: it parks in its slot if
 * try_park_in_slot allows, otherwise it plays the landing action and sets pose mode 1. */
void charge_release_arc_rise_d(struct Actor *obj)
{
    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = jump_arc_land;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action(obj, 6, 0x2000, 0);
            ((struct PoseMode *)obj->pose)->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Landing part of the charge-release arc: each frame adds speed to dh and sets h = baseH + dh, until h
   reaches the ground. Then it plays landing action 8 (flag 0x204D) with pose mode 1 and waits for the
   pose to show the landing (visible_action_204d). */
void charge_release_arc_land_c(struct Actor *obj)
{
    s32 newH;

    obj->dh += obj->speed;
    newH = obj->baseH + (s16)obj->dh;
    obj->h = newH;
    if (newH <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = visible_action_204d;
    }
}

/* One step of a jump arc: adds the vertical speed to dh and draws the actor at baseH + dh.
 * Once the height reaches the ground, the actor lands: it stops the arc, plays landing
 * animation 0x2000 and holds its last frame, then hands over to visible_action_2000. */
void jump_arc_land(struct Actor *obj)
{
    s32 height;

    obj->dh += obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->h = height;
    if (height <= obj->data->ground)
    {
        obj->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action(obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = visible_action_2000;
    }
}

/* Waits for the landing pose to finish (POSE_ANIM_DONE), then starts action 0 of animation 0x204D
 * and clears the state. */
void visible_action_204d(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}
