#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/pose.h"
#include "struct/data.h"
#include "struct/obj_flag_bits.h"
#include "struct/sys_state.h"
#include "struct/pose_flag_bits.h"
#include "struct/list_entry.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "script/slot_values.h"
#include "system/agb_main.h"

struct Actor
{
    u8 filler0[0x08];
    struct Pose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 unk10; /* x position */
    u8 filler14[0x18 - 0x14];
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    struct Data *data;
    struct Actor *owner;
    struct Actor *child;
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
    void (*state)(struct Actor *);
    u8 filler50[0x68 - 0x50];
    void (*callback)(struct Actor *);
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 action;
    u8 flags;
    u8 filler78;
    u8 flags79;
    u8 filler7A[0x84 - 0x7A];
    s32 targetX;
    u8 filler88[0x8C - 0x88];
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 speed;
    u8 filler98[0x9C - 0x98];
    s32 timer;
    s32 unkA0; /* orbiting child: angle, sine table index = unkA0 / 360 (0xB400 = half a turn) */
    s32 unkA4; /* orbiting child: angle speed added to unkA0 each frame */
    u32 keyMask;
    u16 step;
    u8 fillerAE[0xB2 - 0xAE];
    s16 dh;
};

#define ACT_MODE_MASK 0x06 // ActBits.mode
#define ACT_KIND_MASK 0x38 // ActBits.kind: set when the action is interrupted

#define POSE_HOLD_MASK 0x10 // PoseFlagBits.hold: keep the current animation frame
#define POSE_FLAG_ANIM_DONE 0x08 // Pose.flags: the current animation has finished

extern u8 *gParty;
extern u8 *gWorld;
extern struct SysState gSys;
extern const u8 gAnim284[];
extern const u8 gAnim278[];
extern const u8 gAnim374[];


void end_action(struct Actor *obj);
s32 pause_jump_a(struct Actor *obj);
s32 pause_jump_b(struct Actor *obj);
void jump_orbit_spawn_orbit_child_a(struct Actor *obj);
void jump_orbit_spawn_orbit_child_b(struct Actor *obj);
void jump_orbit_step_a(struct Actor *obj);
void jump_orbit_step_b(struct Actor *obj);
void jump_orbit_hold_a(struct Actor *obj);
void jump_orbit_end_a(struct Actor *obj);
void jump_orbit_end_b(struct Actor *obj);
void finish_orbit_b(struct Actor *obj);
void orbit_position_b(struct Actor *obj);
void end_action_if_done(struct Actor *obj);
void jump_orbit_step_d(struct Actor *obj);
void jump_orbit_end_action_if_pose_visible(struct Actor *obj);
void jump_orbit_circle_a(struct Actor *obj);
void jump_orbit_circle_b(struct Actor *obj);
void jump_orbit_hold_b(struct Actor *obj);
void jump_orbit_step_c(struct Actor *obj);
void jump_orbit_start_jump_arc_a(struct Actor *obj);
s32 poll_action_end(struct Actor *obj);
void jump_arc_fall_a(struct Actor *obj);
void jump_arc_fall_b(struct Actor *obj);
void finish_fall(struct Actor *obj);
void jump_orbit_finish_if_pose_visible_e(struct Actor *obj);
void jump_orbit_arc_rise_a(struct Actor *obj);
void jump_orbit_arc_rise_b(struct Actor *obj);
void jump_orbit_arc_land_a(struct Actor *obj);
void jump_orbit_arc_land_b(struct Actor *obj);
u8 try_park_in_slot(struct Actor *obj);
void jump_orbit_arc_rise_c(struct Actor *obj);
void jump_orbit_arc_rise_d(struct Actor *obj);
void jump_orbit_start_jump_arc_b(struct Actor *obj);
void jump_orbit_jump_timer_arc_b(struct Actor *obj);
void jump_orbit_dispatch_slot_spawn(struct Actor *obj);
void jump_orbit_jump_timer_arc_a(struct Actor *obj);
void jump_orbit_finish_if_pose_visible_a(struct Actor *obj);
void jump_orbit_finish_if_pose_visible_b(struct Actor *obj);
void jump_orbit_start_jump_arc_c(struct Actor *obj);
void jump_orbit_start_jump_arc_d(struct Actor *obj);
void orbit_slots_spawn_orbit_child(struct Actor *obj);
void orbit_slots_spawn_orbit_child_b(struct Actor *obj);

static inline void clear_switches(struct Actor *obj)
{
    ((struct ObjFlagBits *)&obj->flags)->switchB = 0;
    ((struct ObjFlagBits *)&obj->flags)->switchA = 0;
}

/* Waits while the button (keyMask) is held. On release it starts orbit b: the child starts half a
 * turn round at angle speed 0xA00 and obj goes on to orbit_position_b. Held for more than 0x2C
 * frames the move fails: kind 0x1E waits there unless world byte 9 has 1 in its upper nibble
 * (then action 4 with pose result 0xC0 / 12), any other kind takes action 5 and sets the both-heroes
 * flag 0x40000000. Past 0x1D frames the pose's hold bit is cleared. */
void hold_then_orbit_b(struct Actor *obj)
{
    u32 held;
    s16 *holdFrames;

    if (poll_action_end(obj) != 0)
        return;
    held = gSys.keysHeld & obj->keyMask;
    if (held == 0)
    {
        obj->timer = 1;
        obj->child->unkA0 = 0xB400;
        obj->child->unkA4 = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        *(u8 *)&obj->pose->flags |= 0x10; // PoseFlagBits.hold
        obj->state = orbit_position_b;
        obj->step = held;
        return;
    }
    holdFrames = (s16 *)&obj->step;
    if ((s16)*holdFrames > 0x2C)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld[9] & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
                obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 0xC);
                ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
                obj->state = end_action_if_done;
            }
            else
            {
                obj->step = 0x2D;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
            obj->state = end_action_if_done;
            set_cur_flags_both(0x40000000);
        }
        return;
    }
    if ((s16)*holdFrames > 0x1D)
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
    obj->step = obj->step + 1;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (child angle unkA0 += its speed unkA4, the speed bent towards obj's facing), steps obj's
 * animation 0x2054 through frames 1-5, and at step 9 releases the child (action mode 3), locks
 * obj's data and goes on to finish_orbit_b. */
void orbit_position_b(struct Actor *obj)
{
    struct Actor *child;
    const s16 *cosTable;
    s16 *stepp;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (poll_action_end(obj) != 0)
        return;
    child = obj->child;
    ((struct ActBits *)&child->action)->mode = 1;
    child->unkA0 += child->unkA4;
    angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->unkA0, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->unk10 = obj->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = obj->baseH + 0x1A00;
    child->h = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (obj->pose->flags11 & 0x40)
        child->unkA4 += 0x998;
    else
        child->unkA4 += -0x998;
    stepp = (s16 *)&obj->step;
    if (*stepp == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    if (*stepp == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    if (*stepp == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    if (*stepp == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    if (*stepp == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    if (*stepp == 9)
    {
        *(u8 *)&child->action |= 6; // ActBits.mode = 3
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->step = 0;
        obj->state = finish_orbit_b;
        if (obj->data != NULL)
            *(u8 *)&obj->data->lock |= 4; // DataLockBits.locked
        return;
    }
    *(u8 *)&obj->pose->flags |= 0x10; // PoseFlagBits.hold
    obj->step = obj->step + 1;
}

static inline void finish_pose_and_action(struct Actor *obj)
{
    ((struct PoseDirBits *)&obj->pose->flags11)->turn = 0;
    ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
    obj->pose->result = 0x10;
    sprite_set_action((struct SpriteObj *)obj, 0, -1, 0);
}

/* After orbit_position_b has thrown the child: unlocks obj's data again, then, once 28 more
 * frames have passed (unless poll_action_end ends it first), ends the action like
 * actor_end_action: drops the child, resets the pose and returns to action 0. */
void finish_orbit_b(struct Actor *obj)
{
    s32 ended;
    u16 step;

    if (obj->data != NULL)
        ((struct DataLockBits *)&obj->data->lock)->locked = 0;
    ended = poll_action_end(obj);
    if (ended == 0)
    {
        step = obj->step;
        obj->step = step + 1;
        if ((s16)step > 0x1B)
        {
            if (((struct ActBits *)&obj->action)->mode == 1)
            {
                if (obj->data != NULL)
                    ((struct DataLockBits *)&obj->data->lock)->locked = 0;
                if (obj->child != NULL)
                {
                    obj_release((struct PoolObj *)obj->child);
                    obj->child = NULL;
                }
                finish_pose_and_action(obj);
                obj->state = NULL;
            }
        }
    }
}

// Rising half of hero A's jump (button A; enter_jump_arc_fall_b is hero B's with B): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding A eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame (a higher jump); without it the speed is -0x7A at once.
// Once back down at baseH it takes the falling action 6 (images 0x2000) in play mode 1, sets flag
// phase 1 and falls the rest of the way in jump_arc_fall_a.
void enter_jump_arc_fall_a(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->speed;
    obj->dh = *rise + *vspeed;
    h = obj->baseH + obj->dh;
    obj->h = h;
    if (gSys.keysHeld & A_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->dh > 0)
        return;
    sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    ((struct ObjFlagBits *)&obj->flags)->phase = 1;
    obj->state = jump_arc_fall_a;
}

// Falling half of hero A's jump (images 0x2000, button A; jump_arc_fall_b is hero B's with B):
// the rise above baseH (dh) moves by the vertical speed each frame. Holding A eases the speed
// toward the fall speed -0x7A by 10/256 of the gap per frame, a floatier fall; without it the
// speed is -0x7A at once. On reaching the ground it lands there with action 8 in play mode 1 and
// waits in jump_orbit_finish_if_pose_visible_e.
void jump_arc_fall_a(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->speed;
    obj->dh = *rise + *vspeed;
    h = obj->baseH + obj->dh;
    obj->h = h;
    if (gSys.keysHeld & A_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->h > obj->data->ground)
        return;
    ((struct ObjFlagBits *)&obj->flags)->phase = 0;
    obj->h = obj->data->ground;
    sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = jump_orbit_finish_if_pose_visible_e;
}

// Rising half of hero B's jump (button B; enter_jump_arc_fall_a is hero A's with A): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding B eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame (a higher jump); without it the speed is -0x7A at once.
// Once back down at baseH it takes the falling action 6 (images 0x204D) in play mode 1, sets flag
// phase 1 and falls the rest of the way in jump_arc_fall_b.
void enter_jump_arc_fall_b(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->speed;
    obj->dh = *rise + *vspeed;
    h = obj->baseH + obj->dh;
    obj->h = h;
    if (gSys.keysHeld & B_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->dh > 0)
        return;
    sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    ((struct ObjFlagBits *)&obj->flags)->phase = 1;
    obj->state = jump_arc_fall_b;
}

// Falling half of hero B's jump (images 0x204D, button B; jump_arc_fall_a is hero A's with A):
// the rise above baseH (dh) moves by the vertical speed each frame. Holding B eases the speed
// toward the fall speed -0x7A by 10/256 of the gap per frame, a floatier fall; without it the
// speed is -0x7A at once. On reaching the ground it lands there with action 8 in play mode 1 and
// waits in finish_fall.
void jump_arc_fall_b(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->speed;
    obj->dh = *rise + *vspeed;
    h = obj->baseH + obj->dh;
    obj->h = h;
    if (gSys.keysHeld & B_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->h > obj->data->ground)
        return;
    ((struct ObjFlagBits *)&obj->flags)->phase = 0;
    obj->h = obj->data->ground;
    sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = finish_fall;
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the actor stops here. */
void finish_fall(struct Actor *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Waits for the current pose's animation to finish (POSE_FLAG_ANIM_DONE), then starts idle action 0
   with sprite arg 0x2000 and clears the state. */
void jump_orbit_finish_if_pose_visible_e(struct Actor *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Spawns the orbit child for the actor's slot: slot -1 uses the first variant, any other slot the _b one. */
void dispatch_slot_spawn_ext(struct Actor *obj)
{
    if (obj->data->slot == -1)
        orbit_slots_spawn_orbit_child(obj);
    else
        orbit_slots_spawn_orbit_child_b(obj);
}

/* Ends an action in mode 1: unlocks the actor's data, releases its child, clears the pose's
   turn and hold bits, sets the pose result to 0x10 and returns the actor to sprite action 0
   with no state. */
void end_action(struct Actor *obj)
{
    if (((struct ActBits *)&obj->action)->mode == 1)
    {
        if (obj->data != NULL)
            ((struct DataLockBits *)&obj->data->lock)->locked = 0;
        if (obj->child != NULL)
        {
            obj_release((struct PoolObj *)obj->child);
            obj->child = NULL;
        }
        ((struct PoseDirBits *)&obj->pose->flags11)->turn = 0;
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->pose->result = 0x10;
        sprite_set_action((struct SpriteObj *)obj, 0, -1, 0);
        obj->state = 0;
    }
}

/* Starts the jump-orbit setup for slot A: uses the animation table gAnim374, clears the actor's
   switches, copies the slot's stat (party entry at +0x3C, value at +0x2A) into data->slotValue, and
   moves the actor on to jump_orbit_start_jump_arc_a. Returns 1. */
s32 jump_orbit_setup_list_slot_a(struct Actor *obj)
{
    struct ListEntry *entry;

    obj->anim = gAnim374;
    entry = (struct ListEntry *)(gParty + 0x3C);
    clear_switches(obj);
    obj->data->slotValue = entry->value;
    obj->state = jump_orbit_start_jump_arc_a;
    return 1;
}

/* Sets up the second jump-orbit actor: its animation is gAnim278, its data's slotValue is taken from
   the first party entry, and its height offset dh is half of the square root of 0x6E1E40 minus 0x58.
   The state moves on to jump_orbit_start_jump_arc_b. */
s32 jump_orbit_setup_list_slot_b(struct Actor *obj)
{
    u8 *party;
    s32 length;
    s32 (*isqrt)(s32);

    obj->anim = gAnim278;
    party = gParty;
    clear_switches(obj);
    obj->data->slotValue = ((struct ListEntry *)party)->value;
    obj->state = jump_orbit_start_jump_arc_b;
    isqrt = (s32 (*)(s32))gMathRoutines;
    length = isqrt(0x006E1E40);
    obj->dh = (length - 0x58) / 2;
    return 1;
}

/* Starts the jump arc: silences slot 0x2B, computes the arc's rise speed from the math routine's
   result, sets the sprite action and pose mode, and hands the object over to the rise state. */
void jump_orbit_start_jump_arc_a(struct Actor *obj)
{
    s32 riseTime;
    s32 (*mathFn)(s32);

    set_slot_value(0x2B, -1);
    mathFn = (s32 (*)(s32))gMathRoutines;
    riseTime = mathFn(0x005A1440);
    obj->dh = (riseTime - 0x48) / 2;
    obj->speed = -0x48;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = jump_orbit_arc_rise_a;
}

/* Starts the jump arc: plays sound 0x2B, sets the upward speed to -0x58, plays action 5, sets
 * the pose's mode to 1 and moves on to jump_orbit_arc_rise_b. */
void jump_orbit_start_jump_arc_b(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->speed = -0x58;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = jump_orbit_arc_rise_b;
}

/* Rising part of a jump arc: dh (vertical speed) grows by speed each frame and the height follows
 * it. While dh is positive the actor keeps climbing. Once it is not, the apex is past and the arc
 * switches to jump_orbit_arc_land_a, unless try_park_in_slot takes the actor, in which case it
 * plays action 6 and sets the pose and phase flags. */
void jump_orbit_arc_rise_a(struct Actor *obj)
{
    u16 *dhp;
    s32 speed;
    s32 h;

    dhp = (u16 *)&obj->dh;
    speed = obj->speed;
    obj->dh = *dhp + speed;
    h = obj->baseH + obj->dh;
    obj->h = h;
    if (obj->dh > 0)
        return;
    obj->state = jump_orbit_arc_land_a;
    if (try_park_in_slot(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        ((struct ObjFlagBits *)&obj->flags)->phase = 1;
    }
}

/* Rise of a jump arc: each frame adds speed to dh (the height offset above baseH) and sets
 * h = baseH + dh. While dh is above 0 the arc keeps rising. Otherwise it goes on to
 * jump_orbit_arc_land_b, and if the hero can't park in a slot it starts action 6 with pose mode 1
 * and phase 1. */
void jump_orbit_arc_rise_b(struct Actor *obj)
{
    u16 *dhPtr;
    s32 speed;
    s32 newH;

    dhPtr = (u16 *)&obj->dh;
    speed = obj->speed;
    obj->dh = *dhPtr + speed;
    newH = obj->baseH + obj->dh;
    obj->h = newH;
    if (obj->dh > 0)
        return;
    obj->state = jump_orbit_arc_land_b;
    if (try_park_in_slot(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        ((struct ObjFlagBits *)&obj->flags)->phase = 1;
    }
}

/* Landing part of a jump arc: each frame adds speed to dh and sets h = baseH + dh, until h reaches the
   ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the landing
   (jump_orbit_finish_if_pose_visible_a). */
void jump_orbit_arc_land_a(struct Actor *obj)
{
    u16 *dhPtr;
    s32 speed;
    s32 newH;

    dhPtr = (u16 *)&obj->dh;
    speed = obj->speed;
    *dhPtr = *dhPtr + speed;
    newH = obj->baseH + obj->dh;
    obj->h = newH;
    if (newH <= obj->data->ground)
    {
        ((struct ObjFlagBits *)&obj->flags)->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        obj->state = jump_orbit_finish_if_pose_visible_a;
    }
}

/* Landing step of an orbit jump: add the fall speed to the height offset dh, then when the actor
 * reaches the ground, snap it onto it, play the landing action and hand over to the pose-visible check. */
void jump_orbit_arc_land_b(struct Actor *obj)
{
    u16 *dhPtr;
    s32 speed;
    s32 height;

    dhPtr = (u16 *)&obj->dh;
    speed = obj->speed;
    *dhPtr = *dhPtr + speed;
    height = obj->baseH + obj->dh;
    obj->h = height;
    if (height <= obj->data->ground)
    {
        ((struct ObjFlagBits *)&obj->flags)->phase = 0;
        obj->h = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        obj->state = jump_orbit_finish_if_pose_visible_b;
    }
}

/* Waits for the landing pose's animation to finish (POSE_FLAG_ANIM_DONE), then sets the actor back
 * to its standing image 0x204D (action 0) and clears its state so it stops waiting. */
void jump_orbit_finish_if_pose_visible_a(struct Actor *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the pose's flag 8 is set (its animation has finished), plays action 0 with 0x2000 and
 * clears the state, which ends the jump-orbit sequence. */
void jump_orbit_finish_if_pose_visible_b(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

// Starts the jump orbit move: spawns the orbiting child at obj's base point (in whole pixels),
// in action mode 3 with its box bytes (unk44-unk49: -10, 8, -10, 10, -3, 3), phase 2, aiming at
// obj's base X and its own base height, with animation gAnim284 and on_arrive as its callback.
// Then resets the step, clears slot value 0x7C and runs the first wind-up frame (jump_orbit_step_a).
void jump_orbit_spawn_orbit_child_a(struct Actor *obj)
{
    struct Actor *child;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->data, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, 0, 1);
    obj->child = child;
    *(u8 *)&child->action |= ACT_MODE_MASK; // ActBits.mode = 3
    child->unk44 = 0xF6;
    child->unk45 = 8;
    child->unk46 = 0xF6;
    child->unk47 = 0xA;
    child->unk48 = 0xFD;
    child->unk49 = 3;
    ((struct ObjFlagBits *)&child->flags)->phase = 2;
    child->targetX = obj->baseX;
    child->targetH = child->baseH;
    child->anim = gAnim284;
    *(u8 *)&child->action |= 0x40;
    child->callback = on_arrive;
    *(u8 *)&child->flags79 |= 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    jump_orbit_step_a(obj);
}

/* Wind-up of jump orbit a while the button (keyMask) is held: steps animation 0x2025 through frames
 * 0-3 every 5 frames with the pose held. Fully wound up (20 frames) it takes action 1 and waits in
 * jump_orbit_hold_a; let go earlier, step becomes frames * 4 and jump_orbit_step_b winds it back
 * down. An interrupted action ends it at once. */
void jump_orbit_step_a(struct Actor *obj)
{
    s16 *windup;
    s32 kind;

    obj->state = jump_orbit_step_a;
    kind = obj->action & ACT_KIND_MASK;
    if (kind != 0)
    {
        end_action(obj);
        return;
    }
    windup = (s16 *)&obj->step;
    if ((s16)*windup == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    if ((s16)*windup == 5)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    if ((s16)*windup == 10)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    if ((s16)*windup == 15)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 3);
    if ((s16)*windup != 20)
    {
        if ((gSys.keysHeld & obj->keyMask) == 0)
        {
            *windup = (s16)*windup * 4;
            obj->state = jump_orbit_step_b;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        *windup = kind; /* 0: jump_orbit_hold_a counts hold frames from here */
        obj->state = jump_orbit_hold_a;
    }
    *(u8 *)&obj->pose->flags |= POSE_HOLD_MASK;
    obj->step = obj->step + 1;
}

/* The button was let go while jump_orbit_step_a was charging (step = charge * 4): winds the charge
 * back down by 5 a frame, stepping animation 0x2025 back to frame 2, 1 and 0 as step falls below
 * 0x3C, 0x28 and 0x14, with the pose held. Once step is below 0 it takes action 4 (pose result
 * 0xC0 / 8), lets the pose go and ends in jump_orbit_end_action_if_pose_visible. An interrupted
 * action ends it at once. */
void jump_orbit_step_b(struct Actor *obj)
{
    s16 *step;

    obj->state = jump_orbit_step_b;
    if (obj->action & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    step = (s16 *)&obj->step;
    if ((s16)*step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 8);
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*step <= 0x13)
    {
        if (obj->pose->count != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    }
    else if ((s16)*step <= 0x27)
    {
        if (obj->pose->count > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    }
    else if ((s16)*step <= 0x3B)
    {
        if (obj->pose->count > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    }
    *(u8 *)&obj->pose->flags |= 0x10; /* PoseFlagBits.hold */
    obj->step = obj->step - 5;
}

/* Waits while the button (keyMask) is held. On release it starts jump orbit a: the child starts
 * half a turn round at angle speed -0x1CC and obj goes on to jump_orbit_circle_a. Held for more
 * than 0x17 frames the move fails: kind 0x1E waits there unless world byte 9 has 1 in its upper
 * nibble (then action 4 with pose result 0xC0 / 8), any other kind takes action 5. Past 0x0B
 * frames the pose's hold bit is cleared. */
void jump_orbit_hold_a(struct Actor *obj)
{
    u32 held;
    s16 *holdFrames;

    if (obj->action & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    held = gSys.keysHeld & obj->keyMask;
    if (held == 0)
    {
        obj->timer = 1;
        obj->child->unkA0 = 0xB400;
        obj->child->unkA4 = -0x1CC;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        *(u8 *)&obj->pose->flags |= 0x10; // PoseFlagBits.hold
        obj->state = jump_orbit_circle_a;
        obj->step = held;
        return;
    }
    holdFrames = (s16 *)&obj->step;
    if ((s16)*holdFrames > 0x17)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld[9] & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
                obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 8);
            }
            else
            {
                obj->step = 0x18;
                return;
            }
        }
        else
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*holdFrames > 0x0B)
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
    obj->step = obj->step + 1;
}

/* One frame of jump orbit a: swings the child around a circle of radius 22 above obj's base
 * point (child angle unkA0 += its speed unkA4, the speed bent by 0xC00 towards obj's facing),
 * steps obj's animation 0x2025 through frames 1-5, and at step 7 releases the child (action
 * mode 3), locks obj's data and goes on to jump_orbit_end_a. */
void jump_orbit_circle_a(struct Actor *obj)
{
    struct Actor *child;
    const s16 *cosTable;
    s16 *stepp;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (obj->action & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActBits *)&child->action)->mode = 1;
    child->unkA0 += child->unkA4;
    angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->unkA0, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->unk10 = obj->baseX + (cosTable[tableIdx] / 64) * 22;
    centerH = obj->baseH + 0x1600;
    child->h = centerH + (gSineTable[tableIdx] / 64) * 22;
    if (obj->pose->flags11 & 0x40)
        child->unkA4 += 0xC00;
    else
        child->unkA4 += -0xC00;
    stepp = (s16 *)&obj->step;
    if (*stepp == 2)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 1);
    if (*stepp == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 2);
    if (*stepp == 4)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 3);
    if (*stepp == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 4);
    if (*stepp == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 5);
    if (*stepp == 7)
    {
        *(u8 *)&child->action |= ACT_MODE_MASK; // ActBits.mode = 3: release the child
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->step = 0;
        obj->state = jump_orbit_end_a;
        if (obj->data != NULL)
            *(u8 *)&obj->data->lock |= 4; // DataLockBits.locked
        return;
    }
    *(u8 *)&obj->pose->flags |= 0x10; // PoseFlagBits.hold
    obj->step = obj->step + 1;
}

/* Start of jump orbit b: spawns the child the actor holds at its base position (action mode 3, hit
 * box x -10/8, y -10/10, h -3/3, target x/h = unk84/unk8C, animation gAnim284, on_arrive when it
 * lands), plays sound 0x7C and runs the wind-up, jump_orbit_step_c, from step 0. */
void jump_orbit_spawn_orbit_child_b(struct Actor *obj)
{
    struct Actor *child;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->data, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, 0, 1);
    obj->child = child;
    *(u8 *)&child->action |= ACT_MODE_MASK; // ActBits.mode = 3
    child->unk44 = -10;
    child->unk45 = 8;
    child->unk46 = -10;
    child->unk47 = 10;
    child->unk48 = -3;
    child->unk49 = 3;
    ((struct ObjFlagBits *)&child->flags)->phase = 2;
    child->targetX = obj->baseX;
    child->targetH = child->baseH;
    child->anim = gAnim284;
    *(u8 *)&child->action |= 0x40;
    child->callback = on_arrive;
    *(u8 *)&child->flags79 |= 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    jump_orbit_step_c(obj);
}

/* Wind-up of jump orbit b while the button (keyMask) is held: steps animation 0x2054 through frames
 * 0-3 every 8 frames with the pose held. Fully wound up (32 frames) it takes action 1 and waits in
 * jump_orbit_hold_b; let go earlier, step becomes frames * 6 and jump_orbit_step_d winds it back
 * down. An interrupted action ends it at once. */
void jump_orbit_step_c(struct Actor *obj)
{
    s16 *windup;
    s32 kind;

    obj->state = jump_orbit_step_c;
    kind = obj->action & ACT_KIND_MASK;
    if (kind != 0)
    {
        end_action(obj);
        return;
    }
    windup = (s16 *)&obj->step;
    if ((s16)*windup == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    if ((s16)*windup == 8)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    if ((s16)*windup == 16)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    if ((s16)*windup == 24)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 3);
    if ((s16)*windup != 32)
    {
        if ((gSys.keysHeld & obj->keyMask) == 0)
        {
            *windup = (s16)*windup * 6;
            obj->state = jump_orbit_step_d;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        *windup = kind; /* 0: jump_orbit_hold_b counts hold frames from here */
        obj->state = jump_orbit_hold_b;
    }
    *(u8 *)&obj->pose->flags |= POSE_HOLD_MASK;
    obj->step = obj->step + 1;
}

/* Let-go state of jump_orbit_step_c's wind-up (step = wind-up frames * 6): plays animation 0x2054
   back down, frame 2, 1 then 0 (each only if pose->count has it), as step counts down by 8 a
   frame. Past 0 the move is cancelled with action 4 (pose result 0xC0 / 12) and
   jump_orbit_end_action_if_pose_visible takes over. An action kind (action bits 3-5) ends it. */
void jump_orbit_step_d(struct Actor *obj)
{
    s16 *pStep;

    obj->state = jump_orbit_step_d;
    if (obj->action & 0x38)
    {
        end_action(obj);
        return;
    }
    pStep = (s16 *)&obj->step;
    if ((s16)*pStep < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 0xC);
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*pStep <= 0x2F)
    {
        if (obj->pose->count != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    }
    else if ((s16)*pStep <= 0x5F)
    {
        if (obj->pose->count > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    }
    else if ((s16)*pStep <= 0x8F)
    {
        if (obj->pose->count > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    }
    *(u8 *)&obj->pose->flags |= 0x10; /* PoseFlagBits.hold */
    obj->step = obj->step - 8;
}

/* Waits while the button (keyMask) is held. On release it starts jump orbit b: the child starts
 * half a turn round at angle speed 0xA00 and obj goes on to jump_orbit_circle_b. Held for more
 * than 0x15 frames the move fails: kind 0x1E waits there unless world byte 9 has 1 in its upper
 * nibble (then action 4 with pose result 0xC0 / 12), any other kind takes action 5. Past 0x0E
 * frames the pose's hold bit is cleared. */
void jump_orbit_hold_b(struct Actor *obj)
{
    u32 held;
    s16 *holdFrames;

    if (obj->action & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    held = gSys.keysHeld & obj->keyMask;
    if (held == 0)
    {
        obj->timer = 1;
        obj->child->unkA0 = 0xB400;
        obj->child->unkA4 = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        *(u8 *)&obj->pose->flags |= 0x10; // PoseFlagBits.hold
        obj->state = jump_orbit_circle_b;
        obj->step = held;
        return;
    }
    holdFrames = (s16 *)&obj->step;
    if ((s16)*holdFrames > 0x15)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld[9] & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
                obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 0xC);
            }
            else
            {
                obj->step = 0x16;
                return;
            }
        }
        else
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*holdFrames > 0x0E)
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
    obj->step = obj->step + 1;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += angle speed, the speed bent towards obj's facing), steps obj's animation 0x2054
 * through frames 1-5, and at step 9 releases the child and goes on to jump_orbit_end_b. */
void jump_orbit_circle_b(struct Actor *obj)
{
    struct Actor *child;
    const s16 *cosTable;
    s16 *stepp;
    u32 tableIdx;
    s32 angleIdx;
    s32 centerH;

    if (obj->action & 0x38)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActBits *)&child->action)->mode = 1;
    child->unkA0 += child->unkA4;
    angleIdx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->unkA0, 360);
    cosTable = gCosineTable;
    tableIdx = angleIdx & 0xFF;
    child->unk10 = obj->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = obj->baseH + 0x1A00;
    child->h = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (obj->pose->flags11 & 0x40)
        child->unkA4 += 0x998;
    else
        child->unkA4 += -0x998;
    stepp = (s16 *)&obj->step;
    if (*stepp == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    if (*stepp == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    if (*stepp == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    if (*stepp == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    if (*stepp == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    if (*stepp == 9)
    {
        *(u8 *)&child->action |= 6; /* ActBits.mode = 3: released */
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->hold = 0;
        obj->step = 0;
        obj->state = jump_orbit_end_b;
        if (obj->data != NULL)
            *(u8 *)&obj->data->lock |= 4; /* DataLockBits.locked = 1 */
        return;
    }
    *(u8 *)&obj->pose->flags |= 0x10; /* PoseFlagBits.hold = 1 */
    obj->step = obj->step + 1;
}

/* Ends the jump-orbit action's second half: unlocks the object's data, then ends the action at once
 * when its action bits (0x38) are set. Otherwise it counts the step up and ends the action after 24 steps. */
void jump_orbit_end_b(struct Actor *obj)
{
    u16 step;

    if (obj->data != NULL)
        ((struct DataLockBits *)&obj->data->lock)->locked = 0;
    if (obj->action & 0x38)
        end_action(obj);
    else
    {
        step = obj->step;
        obj->step = step + 1;
        if ((s16)step > 0x17)
            end_action(obj);
    }
}

/* Ending state of a jump-orbit: unlocks the actor's data, then ends the action at once if an action kind was
 * set (the action was interrupted, ACT_KIND_MASK), otherwise after 20 frames of step counting. */
void jump_orbit_end_a(struct Actor *obj)
{
    u16 step;

    if (obj->data != NULL)
        ((struct DataLockBits *)&obj->data->lock)->locked = 0;
    if (obj->action & ACT_KIND_MASK)
        end_action(obj);
    else
    {
        step = obj->step;
        obj->step = step + 1;
        if ((s16)step > 0x13)
            end_action(obj);
    }
}

/* Ends the action when its action bits (0x38) are set, or when the pose's flag bit 8 is set. */
void jump_orbit_end_action_if_pose_visible(struct Actor *obj)
{
    if (obj->action & 0x38)
        end_action(obj);
    else if (obj->pose->flags & 8)
        end_action(obj);
}

/* Starts the jump-orbit spawn: clears the switches, copies the u16 at +0x2C of this hero's
   gParty record (index ~slot) into data->slotValue, and sets the spawn dispatcher with end_action
   as the callback. */
s32 jump_orbit_setup_slot_spawn(struct Actor *obj)
{
    u32 *slotValue;
    u8 *party;
    struct ListEntry *member;

    clear_switches(obj);
    slotValue = &obj->data->slotValue;
    party = gParty;
    member = (struct ListEntry *)(party + (~obj->data->slot) * 0x3C);
    *slotValue = member->value2;
    obj->state = jump_orbit_dispatch_slot_spawn;
    obj->callback = end_action;
    return 1;
}

/* Starts the pause jump for the party member the actor's slot names: slot -1 is the lead member
   (pause_jump_a), slot -2 the second one (pause_jump_b). Then on_arrive runs when the jump ends. */
s32 jump_orbit_dispatch_slot_pause_jump(struct Actor *obj)
{
    s16 slot = obj->data->slot;

    if (slot == -1)
        pause_jump_a(obj);
    else if (slot == -2)
        pause_jump_b(obj);
    obj->callback = on_arrive;
    return 1;
}

/* Spawns the orbit child for the actor's slot: slot -1 is the lead member (spawn_orbit_child_a), any other slot the second one (spawn_orbit_child_b). */
void jump_orbit_dispatch_slot_spawn(struct Actor *obj)
{
    if (obj->data->slot == -1)
        jump_orbit_spawn_orbit_child_a(obj);
    else
        jump_orbit_spawn_orbit_child_b(obj);
}

/* Starts the pause jump: uses the animation table gAnim374, copies the slot value from the second
   party record (Luigi, 0x3C bytes each) into the actor's data, plays action 4 and arms the jump
   arc for 2 frames. */
s32 pause_jump_b(struct Actor *obj)
{
    struct ListEntry *entry;

    obj->anim = gAnim374;
    entry = (struct ListEntry *)(gParty + 0x3C);
    clear_switches(obj);
    obj->data->slotValue = entry->value;
    sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
    obj->pose->result = 0x30;
    obj->timer = 2;
    obj->state = jump_orbit_jump_timer_arc_a;
    return 1;
}

/* Starts the pause jump: sets the pause animation (gAnim278), clears the switches, copies the
   first party member's value into the actor's slot value, plays action 4 at 0x2000, and moves on
   to jump_orbit_jump_timer_arc_b for 2 frames. */
s32 pause_jump_a(struct Actor *obj)
{
    struct ListEntry *lead;

    obj->anim = gAnim278;
    lead = (struct ListEntry *)gParty;
    clear_switches(obj);
    obj->data->slotValue = lead->value;
    sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
    obj->pose->result = 0x30;
    obj->timer = 2;
    obj->state = jump_orbit_jump_timer_arc_b;
    return 1;
}

/* Jump-arc timer step: counts the actor's timer down one frame. When it reaches zero, sets the pose
   result to 0x10 and starts the jump arc (jump_orbit_start_jump_arc_c). */
void jump_orbit_jump_timer_arc_a(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if (timer <= 0)
    {
        obj->pose->result = 0x10;
        jump_orbit_start_jump_arc_c(obj);
    }
}

/* Counts the pause jump's timer down; when it runs out, sets the pose result to 0x10 and starts the rising half of the orbit jump. */
void jump_orbit_jump_timer_arc_b(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if (timer <= 0)
    {
        obj->pose->result = 0x10;
        jump_orbit_start_jump_arc_d(obj);
    }
}

/* Starts the rising half of the orbit jump: slot 0x2B is set to -1, the starting height is the
   integer square root of a fixed value (gMathRoutines), the object's dh is half the distance above
   that height, its speed is -0x90, sprite action 5 starts, the pose is set to mode 1 and the state
   moves to jump_orbit_arc_rise_c. */
void jump_orbit_start_jump_arc_c(struct Actor *obj)
{
    s32 start;
    s32 (*fn)(s32);

    set_slot_value(0x2B, -1);
    fn = (s32 (*)(s32))gMathRoutines;
    start = fn(0x00B45100);
    obj->dh = (start - 0x90) / 2;
    obj->speed = -0x90;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = jump_orbit_arc_rise_c;
}

/* Starts the rising half of the orbit jump, the variant with the higher start: slot 0x2B is set to -1,
 * the starting height is the integer square root of a fixed value (gMathRoutines), the object's dh is
 * half the distance above that height, its speed is -0xB0, sprite action 5 starts, the pose is set to
 * mode 1 and the state moves to jump_orbit_arc_rise_d. */
void jump_orbit_start_jump_arc_d(struct Actor *obj)
{
    s32 startRoot;
    s32 (*isqrt)(s32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(s32))gMathRoutines;
    startRoot = isqrt(0x00DC7900);
    obj->dh = (startRoot - 0xB0) / 2;
    obj->speed = -0xB0;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = jump_orbit_arc_rise_d;
}
