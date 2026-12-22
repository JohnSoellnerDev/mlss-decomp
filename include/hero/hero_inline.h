#ifndef GUARD_HERO_HERO_INLINE_H
#define GUARD_HERO_HERO_INLINE_H

#include "global.h"
#include "struct/world.h"
#include "globals.h"

static inline void *tracked_obj(void)
{
    return gWorld->battleMap;
}

static inline void *focus_obj(void)
{
    return gWorld->battleMap;
}

#endif // GUARD_HERO_HERO_INLINE_H
