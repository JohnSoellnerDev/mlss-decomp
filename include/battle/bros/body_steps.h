#ifndef GUARD_BATTLE_BROS_BODY_STEPS_H
#define GUARD_BATTLE_BROS_BODY_STEPS_H

#include "global.h"
#include "struct/actor.h"
#include "system/ram_routines.h"

/* The last step passed the mark x of the path (`timer`: where it began, `progress`: where it ended). The
 * jumps give the code of the original; plain returns do not. */
static inline u32 step_reached_at(struct Actor *a, s32 x)
{
    u32 reached;
    s32 progress;

    if (a->timer > x)
    {
        reached = 0;
        goto fail;
    }

    progress = actor_progress(a);
    reached = 1;
    if (progress >= x)
        goto done;

fail:
    reached = 0;
done:
    return reached;
}

/* A mark that may lie outside of the path is moved to its start or end. */
#define CLAMP_TO_PATH(x) \
    if (x < 0)           \
    {                    \
        x = 0;           \
    }                    \
                         \
    if (x > S16_MAX)     \
    {                    \
        x = S16_MAX;     \
    }

static inline u32 step_reached(struct Actor *a, s32 x)
{
    CLAMP_TO_PATH(x)
    return step_reached_at(a, x);
}

/* The same as bytes, which the compiler tests in another way */
static inline bool step_covers(struct Actor *a, s32 x)
{
    if (a->timer > x)
        return false;
    if (a->progress < x)
        return false;
    return true;
}

static inline bool step_reached_byte(struct Actor *a, s32 x)
{
    CLAMP_TO_PATH(x)
    return step_covers(a, x);
}

/* The step passed the top of the jump: the share of the rise (arcBend) in the whole curve (dhStep), as a 2.14
 * number. */
static inline u32 arc_top_reached(struct Actor *a)
{
    s32 whole = a->dhStep;
    s32 rise = a->arcBend;

    return step_reached_at(a, DIV(rise << 14, whole));
}

static inline bool arc_top_reached_byte(struct Actor *a)
{
    s32 whole = a->dhStep;
    s32 rise = a->arcBend;

    return step_covers(a, DIV(rise << 14, whole));
}

/* The last step touched the part lo to hi of the path: it ended at lo or later and began at hi or earlier. */
static inline u32 step_in_window(struct Actor *a, s32 lo, s32 hi)
{
    u32 r;
    s32 t;

    if (lo < 0)
        lo = 0;
    if (hi < 0)
        hi = 0;
    if (lo > PATH_END)
        lo = PATH_END;
    if (hi > S16_MAX)
        hi = S16_MAX;

    if (hi < lo)
        lo = hi;
    if (actor_progress(a) >= lo)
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

#endif /* GUARD_BATTLE_BROS_BODY_STEPS_H */
