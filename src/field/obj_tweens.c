/* Scale and rotation tweens of a field object: starting each axis tween and advancing them per
 * frame. */

#include "global.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "field/obj_tweens.h"

/*
 * Sprite tweens: axis A moves sub->unk04, B scaleY, C postScaleX, D postScaleY, E rotation
 * (as rotationStart + rotationOffset). Each axis has a 2-bit enum TweenMode, at moveFlags2B5 bits 4-5 (A)
 * and 6-7 (B), flags2B6 bits 0-1 (C), 2-3 (D) and 4-5 (E).
 */
enum TweenMode
{
    TWEEN_STEP = 1,     /* add axisStep every frame until the target */
    TWEEN_TIMED = 2,    /* reach the target after axisSpeed frames */
};

/* Starts the axis A tween (sub->unk04) toward value (added to the current scale when relative is
 * 1): TWEEN_STEP moves by speed each frame, TWEEN_TIMED takes speed frames. Returns 0 (and starts
 * nothing) if the scale is already there, else 1. */
u32 obj_set_motion_a_08046AA4(obj, mode, relative, value, speed)
struct FieldObj *obj;
u32 mode;
u32 relative;
u16 value;
u16 speed;
{
    s32 now;
    s32 goal;
    s32 step;
    struct Sprite *sub;
    s32 offset;

    if (relative == 1)
    {
        sub = obj->sprite;
        offset = (s16)value;
        value = (offset + sub->scaleX);
    }
    obj->scaleXStart = obj->sprite->scaleX;
    obj->scaleXTarget = value;
    now = (s16)obj->scaleXStart;
    goal = (s16)value;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->scaleXStep = step;
    }
    else
    {
        obj->scaleXFrames = speed;
    }
    obj->scaleXCount = 0;
    obj->scaleXMode = mode; /* axis A's TweenMode */
    return 1;
}

/* Starts the axis B tween (sub->scale) toward value (added to the current scale when relative is
 * 1): TWEEN_STEP moves by speed each frame, TWEEN_TIMED takes speed frames. Returns 0 (and starts
 * nothing) if the scale is already there, else 1. */
u32 obj_set_motion_b(obj, mode, relative, value, speed)
struct FieldObj *obj;
u32 mode;
u32 relative;
u16 value;
u16 speed;
{
    s32 now;
    s32 goal;
    s32 step;
    struct Sprite *sub;
    s32 offset;

    if (relative == 1)
    {
        sub = obj->sprite;
        offset = (s16)value;
        value = (offset + sub->scaleY);
    }
    obj->scaleYStart = obj->sprite->scaleY;
    obj->scaleYTarget = value;
    now = (s16)obj->scaleYStart;
    goal = (s16)value;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->scaleYStep = step;
    }
    else
    {
        obj->scaleYFrames = speed;
    }
    obj->scaleYCount = 0;
    obj->scaleYMode = mode; /* axis B's TweenMode */
    return 1;
}

/* Starts the axis C tween (sub->unk08) toward value (added to the current scale when relative
 * is 1): TWEEN_STEP moves by speed each frame, TWEEN_TIMED takes speed frames. Returns 0 if there
 * is nothing to do. The game stores the start and goal in axis A's fields here (a bug), so the
 * check reads axis C's old start and goal. */
u32 obj_set_motion_a_08046BDC(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed)
{
    s32 now;
    s32 goal;
    s32 step;
    struct Sprite *sub;
    s32 offset;
    s16 *cur;
    s16 *target;

    if (relative == 1)
    {
        sub = obj->sprite;
        offset = (s16)value;
        value = (offset + sub->stretchX);
    }
    obj->scaleXStart = obj->sprite->stretchX;
    obj->scaleXTarget = value;
    cur = &obj->stretchXStart;
    target = &obj->stretchXTarget;
    now = *cur;
    goal = *target;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->stretchXStep = step;
    }
    else
    {
        obj->stretchXFrames = speed;
    }
    obj->stretchXCount = 0;
    obj->stretchXMode = mode;
    return 1;
}

/* Starts the axis D tween (sub->unk0A) toward value (added to the current scale when relative
 * is 1): TWEEN_STEP moves by speed each frame, TWEEN_TIMED takes speed frames. Returns 0 if the
 * scale is already there, else 1. */
u32 obj_set_motion_a_compare(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed)
{
    s32 now;
    s32 goal;
    s32 step;
    struct Sprite *sub;
    s32 offset;

    if (relative == 1)
    {
        sub = obj->sprite;
        offset = (s16)value;
        value = (offset + sub->stretchY);
    }
    obj->stretchYStart = obj->sprite->stretchY;
    obj->stretchYTarget = value;
    now = (s16)obj->stretchYStart;
    goal = (s16)value;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->stretchYStep = step;
    }
    else
    {
        obj->stretchYFrames = speed;
    }
    obj->stretchYCount = 0;
    obj->stretchYMode = mode;
    return 1;
}

/* Advances each running sprite tween (scale, screen scale, rotation) of obj by one frame. */
void obj_advance_axes(struct FieldObj *obj)
{
    s32 offset;
    s32 target;

    if (obj->flags.bits.visible)
    {
        if (obj->scaleXMode == TWEEN_STEP)
        {
            obj->scaleXCount++;
            obj->sprite->scaleX += obj->scaleXStep;
            if ((s16)obj->scaleXStep > 0)
            {
                if (obj->sprite->scaleX > (s16)obj->scaleXTarget)
                    obj->sprite->scaleX = obj->scaleXTarget;
            }
            else
            {
                if (obj->sprite->scaleX < (s16)obj->scaleXTarget)
                    obj->sprite->scaleX = obj->scaleXTarget;
            }
        }
        else if (obj->scaleXMode == TWEEN_TIMED)
        {
            obj->scaleXCount++;
            obj->sprite->scaleX =
                obj->scaleXStart +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->scaleXTarget - (s16)obj->scaleXStart) * obj->scaleXCount, obj->scaleXFrames);
        }
        if (obj->scaleYMode == TWEEN_STEP)
        {
            obj->scaleYCount++;
            obj->sprite->scaleY += obj->scaleYStep;
            if ((s16)obj->scaleYStep > 0)
            {
                if (obj->sprite->scaleY > (s16)obj->scaleYTarget)
                    obj->sprite->scaleY = obj->scaleYTarget;
            }
            else
            {
                if (obj->sprite->scaleY < (s16)obj->scaleYTarget)
                    obj->sprite->scaleY = obj->scaleYTarget;
            }
        }
        else if (obj->scaleYMode == TWEEN_TIMED)
        {
            obj->scaleYCount++;
            obj->sprite->scaleY =
                obj->scaleYStart +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->scaleYTarget - (s16)obj->scaleYStart) * obj->scaleYCount, obj->scaleYFrames);
        }
        if (obj->stretchXMode == TWEEN_STEP)
        {
            obj->stretchXCount++;
            obj->sprite->stretchX += obj->stretchXStep;
            if ((s16)obj->stretchXStep > 0)
            {
                if (obj->sprite->stretchX > (s16)obj->stretchXTarget)
                    obj->sprite->stretchX = obj->stretchXTarget;
            }
            else
            {
                if (obj->sprite->stretchX < (s16)obj->stretchXTarget)
                    obj->sprite->stretchX = obj->stretchXTarget;
            }
        }
        else if (obj->stretchXMode == TWEEN_TIMED)
        {
            obj->stretchXCount++;
            obj->sprite->stretchX =
                obj->stretchXStart +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->stretchXTarget - (s16)obj->stretchXStart) * obj->stretchXCount,
                    obj->stretchXFrames);
        }
        if (obj->stretchYMode == TWEEN_STEP)
        {
            obj->stretchYCount++;
            obj->sprite->stretchY += obj->stretchYStep;
            if ((s16)obj->stretchYStep > 0)
            {
                if (obj->sprite->stretchY > (s16)obj->stretchYTarget)
                    obj->sprite->stretchY = obj->stretchYTarget;
            }
            else
            {
                if (obj->sprite->stretchY < (s16)obj->stretchYTarget)
                    obj->sprite->stretchY = obj->stretchYTarget;
            }
        }
        else if (obj->stretchYMode == TWEEN_TIMED)
        {
            obj->stretchYCount++;
            obj->sprite->stretchY =
                obj->stretchYStart +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->stretchYTarget - (s16)obj->stretchYStart) * obj->stretchYCount,
                    obj->stretchYFrames);
        }
        if (obj->rotationMode == TWEEN_STEP)
        {
            obj->rotationCount++;
            obj->rotationOffset += obj->rotationStep;
            target = obj->rotationTarget;
            if (target > 0)
            {
                if (obj->rotationOffset > target)
                    obj->rotationOffset = target;
            }
            else if (target < 0)
            {
                if (obj->rotationOffset < target)
                    obj->rotationOffset = target;
            }
            obj->sprite->rotation = obj->rotationStart + obj->rotationOffset;
        }
        else if (obj->rotationMode == TWEEN_TIMED)
        {
            obj->rotationCount++;
            offset = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                (obj->rotationTarget - obj->rotationStart) * obj->rotationCount, obj->rotationFrames);
            obj->rotationOffset = offset;
            obj->sprite->rotation = obj->rotationStart + offset;
        }
    }
}
