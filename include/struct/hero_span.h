#ifndef GUARD_STRUCT_HERO_SPAN_H
#define GUARD_STRUCT_HERO_SPAN_H

#include "global.h"

/* A walk's X range in pixels, as place_targets packs it into the body at 0x84. */
struct HeroSpan
{
    s16 a; /* start X (where the body was) */
    s16 b; /* target X */
};

#endif // GUARD_STRUCT_HERO_SPAN_H
