#ifndef GUARD_HERO_HERO_INLINE_H
#define GUARD_HERO_HERO_INLINE_H

#include "global.h"
#include "struct/world.h"

extern struct World *gWorld;

static inline void *tracked_obj(void)
{
    return gWorld->focus24C;
}

static inline void *focus_obj(void)
{
    return gWorld->focus24C;
}

#endif // GUARD_HERO_HERO_INLINE_H
