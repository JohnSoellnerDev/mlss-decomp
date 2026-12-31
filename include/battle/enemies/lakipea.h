#ifndef GUARD_BATTLE_ENEMIES_LAKIPEA_H
#define GUARD_BATTLE_ENEMIES_LAKIPEA_H

#include "global.h"

struct Actor;

enum SharpeaAction
{
    SHARPEA_STANDS = 0,
    SHARPEA_RUNS = 2,
    SHARPEA_HOPS = 3, /* one picture */
    SHARPEA_CHARGES = 4,
    SHARPEA_BACKS_OFF = 5,
    SHARPEA_UNCURLS = 6 /* out of the egg */
};

u32 sharpea_dash(struct Actor *obj);

u32 lakipea_throw_plain_start(struct Actor *obj);
u32 lakipea_throw_hatching_start(struct Actor *obj);
u32 lakipea_throw_egg(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_LAKIPEA_H */
