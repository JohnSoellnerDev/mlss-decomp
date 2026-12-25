#ifndef GUARD_BATTLE_BROS_WORLD_MODE_H
#define GUARD_BATTLE_BROS_WORLD_MODE_H

#include "global.h"
#include "struct/world.h"

/* mode.pressOpen and mode.pressDone hold A_BUTTON and B_BUTTON, that is Mario's and Luigi's button. These
 * note the presses of this frame. */
static inline void press_mark_done(u32 key)
{
    gWorld->mode.pressDone |= key;
}

static inline void press_mark_a_done(void)
{
    gWorld->mode.pressDone |= A_BUTTON;
}

static inline void press_mark_b_done(void)
{
    gWorld->mode.pressDone |= B_BUTTON;
}

/* Is Mario's press still to come? */
static inline bool press_a_open(void)
{
    return (gWorld->mode.pressOpen & ~B_BUTTON) != 0;
}

/* Is Luigi's? */
static inline bool press_b_open(void)
{
    return (gWorld->mode.pressOpen & ~A_BUTTON) != 0;
}

/* Is another press than that of `key` still to come? */
static inline u32 press_others_open(u32 key)
{
    return (gWorld->mode.pressOpen & ~key) != 0;
}

#endif /* GUARD_BATTLE_BROS_WORLD_MODE_H */
