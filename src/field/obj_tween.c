/* Tweens of an object's scale, stretch and rotation. */

#include "global.h"
#include "field/obj_tween.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

/* Sets off the tween of a value of the sprite (see STEP_TWEEN) from `from` to `to`. */
#define START_TWEEN(value, from, to) \
    if (mode == TWEEN_STEP)          \
    {                                \
        s32 step = speed;            \
                                     \
        if ((from) >= (to))          \
            step = -speed;           \
        obj->value##Step = step;     \
    }                                \
    else                             \
    {                                \
        obj->value##Frames = speed;  \
    }                                \
                                     \
    obj->value##Count = 0;           \
    obj->value##Mode = mode;

/* Starts the scaleX tween toward value (added to the current scale when relative is 1): TWEEN_STEP moves by
 * speed each frame, TWEEN_TIMED takes speed frames. Returns false (and starts nothing) if the scale is
 * already there, else true. */
bool obj_tween_scale_x(struct FieldObj *obj, u32 mode, u32 relative, s16 value, u16 speed)
{
    s16 now;

    if (relative == 1)
        value += obj->sprite->scaleX;

    obj->scaleXStart = obj->sprite->scaleX;
    obj->scaleXTarget = value;
    now = obj->scaleXStart;
    if (now == value)
        return false;

    START_TWEEN(scaleX, now, value);
    return true;
}

/* The same for scaleY. */
bool obj_tween_scale_y(struct FieldObj *obj, u32 mode, u32 relative, s16 value, u16 speed)
{
    s16 now;

    if (relative == 1)
        value += obj->sprite->scaleY;

    obj->scaleYStart = obj->sprite->scaleY;
    obj->scaleYTarget = value;
    now = obj->scaleYStart;
    if (now == value)
        return false;

    START_TWEEN(scaleY, now, value);
    return true;
}

/* The same for stretchX. The game stores start and target in scaleX's fields here (a bug), so the check
 * reads the old ones of stretchX. */
bool obj_tween_stretch_x(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed)
{
    s32 now;
    s32 goal;
    s16 *start;
    s16 *target;

    if (relative == 1)
    {
        s16 offset = value;

        value = offset + obj->sprite->stretchX;
    }

    obj->scaleXStart = obj->sprite->stretchX;
    obj->scaleXTarget = value;
    start = &obj->stretchXStart;
    target = &obj->stretchXTarget;
    now = *start;
    goal = *target;
    if (now == goal)
        return false;

    START_TWEEN(stretchX, now, goal);
    return true;
}

/* The same for stretchY. */
bool obj_tween_stretch_y(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed)
{
    s16 now;
    s16 goal;

    if (relative == 1)
    {
        s16 offset = value;

        value = offset + obj->sprite->stretchY;
    }

    obj->stretchYStart = obj->sprite->stretchY;
    obj->stretchYTarget = value;
    now = obj->stretchYStart;
    goal = value;
    if (now == goal)
        return false;

    START_TWEEN(stretchY, now, goal);
    return true;
}

/* One frame of the tween of a value of the sprite; `value` is the start of the names of its fields, too. */
#define STEP_TWEEN(value)                                                                                    \
    if (obj->value##Mode == TWEEN_STEP)                                                                      \
    {                                                                                                        \
        obj->value##Count++;                                                                                 \
        obj->sprite->value += obj->value##Step;                                                              \
        if ((s16)obj->value##Step > 0)                                                                       \
        {                                                                                                    \
            if (obj->sprite->value > (s16)obj->value##Target)                                                \
                obj->sprite->value = obj->value##Target;                                                     \
        }                                                                                                    \
        else if (obj->sprite->value < (s16)obj->value##Target)                                               \
        {                                                                                                    \
            obj->sprite->value = obj->value##Target;                                                         \
        }                                                                                                    \
    }                                                                                                        \
    else if (obj->value##Mode == TWEEN_TIMED)                                                                \
    {                                                                                                        \
        obj->value##Count++;                                                                                 \
        obj->sprite->value =                                                                                 \
            obj->value##Start +                                                                              \
            DIV(((s16)obj->value##Target - (s16)obj->value##Start) * obj->value##Count, obj->value##Frames); \
    }

/* One frame of all the running tweens of the sprite. */
void obj_step_tweens(struct FieldObj *obj)
{
    s32 offset;
    s32 target;

    if (obj->visible)
    {
        STEP_TWEEN(scaleX);
        STEP_TWEEN(scaleY);
        STEP_TWEEN(stretchX);
        STEP_TWEEN(stretchY);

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
            offset =
                DIV((obj->rotationTarget - obj->rotationStart) * obj->rotationCount, obj->rotationFrames);
            obj->rotationOffset = offset;
            obj->sprite->rotation = obj->rotationStart + offset;
        }
    }
}
