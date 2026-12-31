#ifndef GUARD_BATTLE_ENEMIES_FAWFUL_H
#define GUARD_BATTLE_ENEMIES_FAWFUL_H

#include "global.h"

struct Actor;

enum FawfulAction
{
    FAWFUL_STANDS = 0,
    FAWFUL_IS_HIT = 1,
    FAWFUL_CHARGES_BALL = 2, /* on the antenna of his headgear */
    FAWFUL_SHOOTS_BALL = 3,
    FAWFUL_FLIES = 4,
    FAWFUL_DIVES = 5,

    FAWFUL_CALLS_BLOCKS = 7,
    FAWFUL_WAITS = 8,

    FAWFUL_CHARGES_LASER = 9,
    FAWFUL_SHOOTS_LASER = 10,
    FAWFUL_ENDS_LASER = 11,

    FAWFUL_TAKES_OFF_AT_MARIO = 12, /* spreads the wings of his headgear */
    FAWFUL_TAKES_OFF_AT_LUIGI = 13
};

u32 fawful_ring(struct Actor *obj);
u32 fawful_beams(struct Actor *obj);
u32 fawful_dive(struct Actor *obj);
u32 fawful_ball(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_FAWFUL_H */
