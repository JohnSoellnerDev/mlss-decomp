#ifndef GUARD_HERO_WORLD_MODE_H
#define GUARD_HERO_WORLD_MODE_H

#include "global.h"
#include "struct/world.h"

extern struct World *gWorld;

/* World mode bits 4-5: set bit 4. */
static inline void world_mode_or1(void)
{
    gWorld->mode.bits.f45 |= 1;
}

/* World mode bits 4-5: set bit 5. */
static inline void world_mode_or2(void)
{
    gWorld->mode.bits.f45 |= 2;
}

#endif // GUARD_HERO_WORLD_MODE_H
