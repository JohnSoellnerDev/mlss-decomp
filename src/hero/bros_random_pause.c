/* Random pause jumps and their jump-arc setup for the lead and second hero, including the hold-
 * decay and charge-release arcs. */

#include "global.h"
#include "struct/actor.h"
#include "struct/data.h"
#include "struct/pose.h"
#include "struct/hero_sprite.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "system/agb_main.h"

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
        sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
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
        sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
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
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_c;
}

/* Jump-arc timer step for the hold-decay actor: counts the timer down one frame. When it reaches zero,
   sets the pose result to 0x10 and starts the jump arc (hold_decay_start_jump_arc_c). */
void hold_decay_jump_timer_arc_c(struct Actor *obj)
{
    obj->param9C--;
    if (obj->param9C <= 0)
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
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_d;
}

void hold_decay_jump_timer_arc_d(struct Actor *obj)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    obj->param9C--;
    if (obj->param9C <= 0)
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
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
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
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Landing wait of a hold-decay jump (variant d): once the pose shows the landing (POSE_ANIM_DONE),
 * plays standing action 0 with image 0x2000 and clears the state so the actor stops here. */
void hold_decay_finish_if_pose_visible_d(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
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
        sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 0;
        obj->param9C = delay;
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
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_e;
}

/* Counts the jump timer down one frame; when it runs out, sets the pose result to 0x10 and starts jump arc e. */
void hold_decay_jump_timer_arc_e(struct Actor *obj)
{
    obj->param9C--;
    if (obj->param9C <= 0)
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
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = hold_decay_arc_rise_f;
}

/* Counts the wait before the jump down; when it runs out, sets the pose result to 0x10 and starts the
 * jump (hold_decay_start_jump_arc_f). */
void hold_decay_jump_timer_arc_f(struct Actor *obj)
{
    obj->param9C--;
    if (obj->param9C <= 0)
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
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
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
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = charge_release_finish_if_pose_visible_d;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the actor stops here. */
void charge_release_finish_if_pose_visible_c(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

void charge_release_finish_if_pose_visible_d(struct Actor *obj)
{
    /* Once the pose's animation has played out, switch the actor to animation 0x2000 and clear its state. */
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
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
        sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->pose)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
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
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = charge_release_arc_rise_c;
}

/* Jump-arc timer step: counts the timer down one frame. When it reaches zero, sets the pose result to
   0x10 and starts the jump arc (charge_release_start_jump_arc_c). */
void timer_start_jump_c(struct Actor *obj)
{
    obj->param9C--;
    if (obj->param9C <= 0)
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
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->pose)->mode = 1;
    obj->state = charge_release_arc_rise_d;
}

/* Counts obj->timer down one frame at a time. When it runs out, sets the pose result to 0x10 and starts the charge-release jump arc. */
void timer_start_jump_d(struct Actor *obj)
{
    obj->param9C--;
    if (obj->param9C <= 0)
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
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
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
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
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
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->pose)->mode = 1;
        obj->state = (void (*)(struct Actor *))visible_action_2000;
    }
}

/* Waits for the landing pose to finish (POSE_ANIM_DONE), then starts action 0 of animation 0x204D
 * and clears the state. */
void visible_action_204d(struct Actor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

#define HERO_SPRITE_ANIM_DONE 8 // HeroSprite.flags: the current animation has finished

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 rate;
    s16 side;
    u16 timer;
    u8 filler22[0x24 - 0x22];
    u16 pair;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    struct HeroBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    s8 edgeBottom;
    s8 edgeTop;
    u8 filler46;
    s8 candidateLimit;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    void *resume;
    u8 filler54[0x58 - 0x54];
    void *eventA;
    void *eventB;
    void *eventC;
    void *eventD;
    void (*callback)(struct HeroBody *);
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 handle;
    u16 scale;
    u16 phase;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 unk92;
    s32 speed;
    u8 filler98[0xA8 - 0x98];
    u32 link;
    s16 step;
    u8 filler0AE[0xB2 - 0xAE];
    u16 dh;
    u8 filler0B4[0xB8 - 0xB4];
    u16 jumpInit;
    u8 filler0BA[0xC3 - 0xBA];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xC8 - 0xC6];
    u16 unkC8;
};


/* Ends the hero's hold once its sprite's animation has finished: plays action 0x2000 and returns the body to state 0. */
void visible_action_2000(struct HeroBody *body)
{
    if (body->sprite->flags & HERO_SPRITE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x2000, 0);
        body->state = 0;
    }
}
