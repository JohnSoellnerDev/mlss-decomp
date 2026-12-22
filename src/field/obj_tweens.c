/* Scale and rotation tweens of a field object: starting each axis tween and advancing them per
 * frame. */

#include "global.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "field/obj_tweens.h"

/*
 * Sprite tweens: axis A moves sub->unk04, B scaleY, C postScaleX, D postScaleY, E rotation
 * (as axisEBase + axisEOffset). Each axis has a 2-bit enum TweenMode, at moveFlags2B5 bits 4-5 (A)
 * and 6-7 (B), flags2B6 bits 0-1 (C), 2-3 (D) and 4-5 (E).
 */
enum TweenMode
{
    TWEEN_STEP = 1,     /* add axisStep every frame until the target */
    TWEEN_TIMED = 2,    /* reach the target after axisSpeed frames */
};

struct ModeBits45
{
    u8 lo4 : 4;
    u8 mode : 2; /* axis A's enum TweenMode */
    u8 hi2 : 2;  /* axis B's enum TweenMode */
};

struct ModeBits23
{
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi4 : 4;
};

struct ModeBits01
{
    u8 mode : 2;
    u8 hi6 : 6;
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
        value = (offset + sub->unk04);
    }
    obj->axisACur = obj->sprite->unk04;
    obj->axisATarget = value;
    now = (s16)obj->axisACur;
    goal = (s16)value;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->axisAStep = step;
    }
    else
    {
        obj->axisASpeed = speed;
    }
    obj->axisACount = 0;
    ((struct ModeBits45 *)&obj->move.bytes.b2B5)->mode = mode; /* axis A's TweenMode */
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
        value = (offset + sub->scale);
    }
    obj->axisBCur = obj->sprite->scale;
    obj->axisBTarget = value;
    now = (s16)obj->axisBCur;
    goal = (s16)value;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->axisBStep = step;
    }
    else
    {
        obj->axisBSpeed = speed;
    }
    obj->axisBCount = 0;
    ((struct ModeBits45 *)&obj->move.bytes.b2B5)->hi2 = mode; /* axis B's TweenMode */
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
        value = (offset + sub->unk08);
    }
    obj->axisACur = obj->sprite->unk08;
    obj->axisATarget = value;
    cur = &obj->axisCCur;
    target = &obj->axisCTarget;
    now = *cur;
    goal = *target;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->axisCStep = step;
    }
    else
    {
        obj->axisCSpeed = speed;
    }
    obj->axisCCount = 0;
    ((struct ModeBits01 *)&obj->move.bytes.b2B6)->mode = mode;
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
        value = (offset + sub->unk0A);
    }
    obj->axisDCur = obj->sprite->unk0A;
    obj->axisDTarget = value;
    now = (s16)obj->axisDCur;
    goal = (s16)value;
    if (now == goal)
        return 0;
    if (mode == TWEEN_STEP)
    {
        step = speed;
        if (now >= goal)
            step = -speed;
        obj->axisDStep = step;
    }
    else
    {
        obj->axisDSpeed = speed;
    }
    obj->axisDCount = 0;
    ((struct ModeBits23 *)&obj->move.bytes.b2B6)->mode = mode;
    return 1;
}

/* Advances each running sprite tween (scale, screen scale, rotation) of obj by one frame. */
void obj_advance_axes(struct FieldObj *obj)
{
    s32 offset;
    s32 target;

    if (obj->flags.bytes.b20F & 2)
    {
        if ((obj->move.bytes.b2B5 & 0x30) == TWEEN_STEP << 4)
        {
            obj->axisACount++;
            obj->sprite->unk04 += obj->axisAStep;
            if ((s16)obj->axisAStep > 0)
            {
                if (obj->sprite->unk04 > (s16)obj->axisATarget)
                    obj->sprite->unk04 = obj->axisATarget;
            }
            else
            {
                if (obj->sprite->unk04 < (s16)obj->axisATarget)
                    obj->sprite->unk04 = obj->axisATarget;
            }
        }
        else if ((obj->move.bytes.b2B5 & 0x30) == TWEEN_TIMED << 4)
        {
            obj->axisACount++;
            obj->sprite->unk04 =
                obj->axisACur +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->axisATarget - (s16)obj->axisACur) * obj->axisACount, obj->axisASpeed);
        }
        if ((obj->move.bytes.b2B5 & 0xC0) == TWEEN_STEP << 6)
        {
            obj->axisBCount++;
            obj->sprite->scale += obj->axisBStep;
            if ((s16)obj->axisBStep > 0)
            {
                if (obj->sprite->scale > (s16)obj->axisBTarget)
                    obj->sprite->scale = obj->axisBTarget;
            }
            else
            {
                if (obj->sprite->scale < (s16)obj->axisBTarget)
                    obj->sprite->scale = obj->axisBTarget;
            }
        }
        else if ((obj->move.bytes.b2B5 & 0xC0) == TWEEN_TIMED << 6)
        {
            obj->axisBCount++;
            obj->sprite->scale =
                obj->axisBCur +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->axisBTarget - (s16)obj->axisBCur) * obj->axisBCount, obj->axisBSpeed);
        }
        if ((obj->move.bytes.b2B6 & 3) == TWEEN_STEP)
        {
            obj->axisCCount++;
            obj->sprite->unk08 += obj->axisCStep;
            if ((s16)obj->axisCStep > 0)
            {
                if (obj->sprite->unk08 > (s16)obj->axisCTarget)
                    obj->sprite->unk08 = obj->axisCTarget;
            }
            else
            {
                if (obj->sprite->unk08 < (s16)obj->axisCTarget)
                    obj->sprite->unk08 = obj->axisCTarget;
            }
        }
        else if ((obj->move.bytes.b2B6 & 3) == TWEEN_TIMED)
        {
            obj->axisCCount++;
            obj->sprite->unk08 =
                obj->axisCCur +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->axisCTarget - (s16)obj->axisCCur) * obj->axisCCount, obj->axisCSpeed);
        }
        if ((obj->move.bytes.b2B6 & 0xC) == TWEEN_STEP << 2)
        {
            obj->axisDCount++;
            obj->sprite->unk0A += obj->axisDStep;
            if ((s16)obj->axisDStep > 0)
            {
                if (obj->sprite->unk0A > (s16)obj->axisDTarget)
                    obj->sprite->unk0A = obj->axisDTarget;
            }
            else
            {
                if (obj->sprite->unk0A < (s16)obj->axisDTarget)
                    obj->sprite->unk0A = obj->axisDTarget;
            }
        }
        else if ((obj->move.bytes.b2B6 & 0xC) == TWEEN_TIMED << 2)
        {
            obj->axisDCount++;
            obj->sprite->unk0A =
                obj->axisDCur +
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                    ((s16)obj->axisDTarget - (s16)obj->axisDCur) * obj->axisDCount, obj->axisDSpeed);
        }
        if ((obj->move.bytes.b2B6 & 0x30) == TWEEN_STEP << 4)
        {
            obj->axisECount++;
            obj->axisEOffset += obj->axisEStep;
            target = obj->axisETarget;
            if (target > 0)
            {
                if (obj->axisEOffset > target)
                    obj->axisEOffset = target;
            }
            else if (target < 0)
            {
                if (obj->axisEOffset < target)
                    obj->axisEOffset = target;
            }
            obj->sprite->rotation = obj->axisEBase + obj->axisEOffset;
        }
        else if ((obj->move.bytes.b2B6 & 0x30) == TWEEN_TIMED << 4)
        {
            obj->axisECount++;
            offset = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                (obj->axisETarget - obj->axisEBase) * obj->axisECount, obj->axisESpeed);
            obj->axisEOffset = offset;
            obj->sprite->rotation = obj->axisEBase + offset;
        }
    }
}
