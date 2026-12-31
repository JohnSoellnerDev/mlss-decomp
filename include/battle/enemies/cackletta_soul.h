#ifndef GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_H
#define GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_H

#include "global.h"

struct Actor;

/* Actions of the soul; all its parts play them together. */
enum SoulAction
{
    SOUL_STANDS = 0,

    /* A light flashes in each of its eyes: high for a bolt that will fly over its hero, low for one that will
     * strike the ground. */
    SOUL_SIGNALS_OVER_MARIO = 7,
    SOUL_SIGNALS_OVER_LUIGI = 8,
    SOUL_SIGNALS_OVER_BOTH = 9,
    SOUL_SIGNALS_STRIKES = 10,
    SOUL_RAISES_ARMS = 11,
    SOUL_HOLDS_ARMS_UP = 12,
    SOUL_SHOOTS_LIGHTNING = 13,

    SOUL_CALLS_HELPER = 15,
    SOUL_SENDS_HELPER = 16,
    SOUL_OPENS_MOUTH = 17, /* gathers lightning, or gives the helper an order */
    SOUL_CLOSES_MOUTH = 18,

    SOUL_CHARGES_BALL = 19,
    SOUL_THROWS_BALL = 20,
    SOUL_CALLS_PHANTOMS = 21,
    SOUL_SENDS_PHANTOMS = 22,
    SOUL_ENDS_PHANTOMS = 23,
    SOUL_DRAWS_ARMS_IN = 24,

    SOUL_WITHOUT_ARMS = 25,
    SOUL_POINTS_UP = 32, /* with the left arm */
    SOUL_LOWERS_ARM = 33,
    SOUL_LOOKS_UP = 39, /* without arms; its eyes flash */
    SOUL_LOOKS_DOWN = 40
};

u32 soul_phantoms(struct Actor *obj);
u32 soul_dark_ball(struct Actor *obj);
u32 soul_helper_strike(struct Actor *obj);
u32 soul_helper_dismiss(struct Actor *obj);
u32 soul_helper_shoot(struct Actor *obj);
u32 soul_helper_call(struct Actor *obj);
u32 soul_lightning(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_H */
