#ifndef GUARD_BATTLE_BROS_HERO_INLINE_H
#define GUARD_BATTLE_BROS_HERO_INLINE_H

#include "global.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"

/* For the battle_map_camera_ functions, which do not match with the plain global here */
static inline void *battle_map(void)
{
    return gWorld->battleMap;
}

/* A random number from the lower of the two on, below the higher */
#define RAND_BETWEEN(result, a, b)                                \
    {                                                             \
        if ((a) < (b))                                            \
            result = (a) + rand_below((b) - (a), mt19937_next()); \
        else                                                      \
            result = (b) + rand_below((a) - (b), mt19937_next()); \
    }

#endif /* GUARD_BATTLE_BROS_HERO_INLINE_H */
