#ifndef GUARD_HERO_BODY_STEPS_H
#define GUARD_HERO_BODY_STEPS_H

#include "global.h"
#include "struct/actor.h"
#include "system/ram_routines.h"

/* Step length within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->timer > x)
    {
        r = 0;
        goto fail;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
fail:
    r = 0;
done:
    return r;
}

/* The same as a byte, which the compiler tests in another way */
static inline u8 step_reached_byte(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->timer > x)
    {
        r = 0;
        goto done;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
    r = 0;
done:
    return r;
}

/* step_reached for a mark that is known to be in range */
static inline u32 step_reached_at(struct Actor *a, s32 x)
{
    u32 r;
    s32 progress;
    s16 timer = a->timer;

    if (timer > x)
    {
        r = 0;
        goto fail;
    }
    progress = a->progress;
    r = 1;
    if (progress >= x)
        goto done;
fail:
    r = 0;
done:
    return r;
}

/* The step reached the arc mark: the ground height over the height per step (2.14 fixed point). */
static inline u32 arc_mark_reached(struct Actor *a)
{
    s32 dist = a->dhStep;
    s32 total = a->ground;

    return step_reached_at(a, DIV(total << 14, dist));
}

/* The same in the falls of Swing and Cyclone Bros. */
static inline u32 arc_mark_passed(struct Actor *a)
{
    s32 dist = a->dhStep;
    s32 total = a->ground;
    s32 mark = DIV(total << 14, dist);
    u32 r;
    s32 progress;

    if (a->timer <= mark)
    {
        progress = actor_progress(a);
        r = 1;
        if (progress >= mark)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Progress at least lo and step length within hi (both clamped, lo at most hi). */
static inline u32 step_in_window(struct Actor *a, s32 lo, s32 hi)
{
    u32 r;
    s32 t;

    if (lo < 0)
        lo = 0;
    if (hi < 0)
        hi = 0;
    if (lo > 0x4000)
        lo = 0x4000;
    if (hi > 0x7FFF)
        hi = 0x7FFF;
    if (hi < lo)
        lo = hi;
    if (a->progress >= lo)
    {
        t = a->timer;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

#endif // GUARD_HERO_BODY_STEPS_H
