#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/actor.h"
#include "struct/pose.h"
#include "struct/rec.h"
#include "struct/cand_mgr.h"

extern struct CandMgr *gWorld;

void set_motion_offsets(struct Actor *obj, u32 value);
void finish_if_flagged(struct Actor *obj);
void finish_rebuild_checked(struct Actor *obj);
u32 step_motion(struct Actor *obj);
void sprite_set_action(struct Actor *obj, u32 action, u32 arg, u32 extra);
void start_rebuild(struct Actor *obj);
void start_action_6_if_posed(struct Actor *obj);
void finish_rebuild(struct Actor *obj);

/* Sets up an accelerated move along the path in targetX/Y/H (each packed as to << 16 | from, in
   pixels): starting at startSpeed (1/256 px per frame) and speeding up by accel per frame, the end
   speed is sqrt(startSpeed^2 + 2 * accel * distance). The progress curve gets a linear part
   (offsetA, 2 * start / (start + end)) and a squared part (heightLimit, (end - start) / (start + end)),
   both 8.8 and adding up to 1, and the progress per frame (0x4000 = the whole path, at most 0x600)
   goes to motionStart. Clears the motion-done flag. */
void set_motion_speed_aux(struct Actor *obj, u32 startSpeed, s32 accel)
{
    s32 dx = (obj->targetX >> 16) - (s16)obj->targetX;
    s32 dy = (obj->targetY >> 16) - (s16)obj->targetY;
    s32 dz = (obj->targetH >> 16) - (s16)obj->targetH;
    s32 dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
    s32 endSpeed = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)((((dist << 1) * accel) << 8) + startSpeed * startSpeed);
    s32 gain;
    s32 step;

    obj->mode = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((gain = endSpeed - startSpeed) << 8, endSpeed + startSpeed);
    obj->speed = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(startSpeed << 9, endSpeed + startSpeed);
    if (accel != 0)
    {
        /* frames = gain / accel */
        if (gain != 0)
            step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((accel << 14) + gain / 2, gain);
        else
            step = 0x4000;
    }
    else
    {
        /* frames = distance / speed */
        if (dist != 0)
            step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((startSpeed << 6) + dist / 2, dist);
        else
            step = 0x4000;
    }
    if (step > 0x600)
        step = 0x600;
    obj->motionStart = step;
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
}

/* Starts a move that takes value frames: restarts the progress and sets the per-frame step to
 * 0x4000 / value (0x4000 is the whole path). Does nothing when value is 0. */
void set_motion_from_value(struct Actor *obj, s32 value)
{
    if (value != 0)
    {
        obj->progress = 0;
        obj->motionSpeed = 0x100;
        obj->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(value / 2 + 0x4000, value);
    }
}

/* Advances the actor's motion progress (8.8 fixed point, 0x4000 is the end) by motionStart * motionSpeed
 * / 256, rounded toward zero. Returns 1 while the progress is still below 0x4000, 0 once it has reached it. */
u32 candidates_advance_progress(struct Actor *actor)
{
    u16 *progress = (u16 *)&actor->progress;
    s32 step = actor->motionStart * actor->motionSpeed;
    s32 value;

    if (step < 0)
        step += 0xFF;
    step = step >> 8;
    value = step + *progress;
    *progress = value;
    if ((value << 16) <= 0x3FFF0000)
        return 1;
    return 0;
}

/* Sets the object's height step, then its motion offsets (the jump arc, see set_motion_offsets). */
void set_step_and_offsets(struct Actor *obj, u32 offsets, u16 heightStep)
{
    obj->heightStep = heightStep;
    set_motion_offsets(obj, offsets);
}

/* Sets the move's targets. Each of targetX/Y/H packs the destination (to, in pixels) in the high
 * half and the base position (from, baseX/Y/H in 1/256 px, here in pixels) in the low half:
 * (to << 16) | from. Clears heightLimit and progress, and sets motionSpeed when speed > 0. */
void place_targets(struct Actor *obj, u32 toX, u32 toY, u32 toH, s32 speed)
{
    obj->targetX = (toX << 16) | ((obj->baseX / 0x100) & 0xFFFF);
    obj->targetY = (toY << 16) | ((obj->baseY / 0x100) & 0xFFFF);
    obj->targetH = (toH << 16) | ((obj->baseH / 0x100) & 0xFFFF);
    obj->mode = 0;
    obj->progress = 0;
    if (speed > 0)
        obj->motionSpeed = speed;
}

/* Advances obj->progress by motionStart * motionSpeed in 1/256 steps (rounded toward zero) and
 * keeps the previous progress in timer. Returns 1 while progress stays at or below 0x3FFF;
 * past that, flags the object for rebuild and returns 0. */
u32 state_stack_advance_progress(struct Actor *obj)
{
    s16 *progress = &obj->progress;
    s32 current = *progress;
    s32 step = obj->motionStart * obj->motionSpeed;
    s32 next;

    if (step < 0)
        step += 0xFF;
    next = current + (step >> 8);
    obj->step = *(u16 *)progress;
    *progress = next;
    if (next <= 0x3FFF)
        return 1;
    ((struct FlagsBits *)&obj->flags)->rebuild = 1;
    return 0;
}

/* When the actor's rebuild flag (0x20) is set: if its mode is 2 or 4, resets its pose to action 0 with no
 * mirror and mode 0, then restores the state saved before the rebuild. */
void finish_rebuild(struct Actor *obj)
{
    if (obj->flags & 0x20)
    {
        u32 mode = obj->flags76 & 6;

        if (mode == 2 || mode == 4)
        {
            sprite_set_action(obj, 0, 0xFFFFFFFF, 0);
            ((struct PoseFlags11Bits *)&obj->pose->flags11)->mirror = 0;
            ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 0;
        }
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}

/* Starts action 5 when the actor's move mode is 2 or 4: the action's argument depends on the
 * record's slot (-1: 0x2000, otherwise 0x204D), and the pose's mode is set to 1. Then the actor
 * goes on to start_rebuild. */
void start_action_5(struct Actor *obj)
{
    u32 moveMode = obj->flags76 & 6;

    if (moveMode == 2 || moveMode == 4)
    {
        s32 t;

        if (((struct Rec *)obj->data)->slot == -1)
            sprite_set_action(obj, 5, 0x2000, 0);
        else
            sprite_set_action(obj, 5, 0x204D, 0);
        ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 1;
    }
    obj->state = start_rebuild;
}

/* For an actor in move mode 2 or 4, starts action 4 (0x2000 when its record has no slot, else
   0x204D) and marks its pose as playing. The current state is saved, and start_action_6_if_posed
   takes over the actor from here. */
void start_action_4(struct Actor *obj)
{
    u32 moveMode = obj->flags76 & 6;

    if (moveMode == 2 || moveMode == 4)
    {
        if (((struct Rec *)obj->data)->slot == -1)
            sprite_set_action(obj, 4, 0x2000, 0);
        else
            sprite_set_action(obj, 4, 0x204D, 0);
        ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 1;
    }
    obj->savedState = obj->state;
    obj->state = start_action_6_if_posed;
}

/* Parks the actor: remembers its current state in savedState and switches to finish_if_flagged,
   which waits for the flag (0x20) and then puts the saved state back. */
void enter_finish_flag(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = finish_if_flagged;
}

/* Parks the current state in savedState and switches the object to finish_rebuild_checked; the saved state is restored when that step ends. */
void enter_finish_rebuild(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = finish_rebuild_checked;
}

/* Once the pose's flag bit 3 is set, starts action 6 for an actor in move mode 2 or 4 (0x2000 when its record has no slot, else 0x204D),
   marks the pose's mode as 1, and hands the actor over to start_rebuild. */
void start_action_6_if_posed(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        u32 modeBits = obj->flags76 & 6;

        if (modeBits == 2 || modeBits == 4)
        {
            if (((struct Rec *)obj->data)->slot == -1)
                sprite_set_action(obj, 6, 0x2000, 0);
            else
                sprite_set_action(obj, 6, 0x204D, 0);
            ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 1;
        }
        obj->state = start_rebuild;
    }
}

/* Runs one motion step. Once the motion-done flag (0x20) is set, the actor goes back to the state it saved before the motion. */
void finish_if_flagged(struct Actor *obj)
{
    step_motion(obj);
    if (obj->flags & 0x20)
    {
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}

/* Runs one motion step. When the rebuild flag (0x20) is set, leaves the rebuild: in mode 2 or 4
 * the actor takes sprite action 0 again with its default image and its pose stops mirroring
 * and loses its mode bits. Then the saved state comes back as the actor's state. */
void finish_rebuild_checked(struct Actor *obj)
{
    step_motion(obj);
    if (obj->flags & 0x20)
    {
        u32 mode = obj->flags76 & 6;

        if (mode == 2 || mode == 4)
        {
            sprite_set_action(obj, 0, 0xFFFFFFFF, 0);
            ((struct PoseFlags11Bits *)&obj->pose->flags11)->mirror = 0;
            ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 0;
        }
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}
