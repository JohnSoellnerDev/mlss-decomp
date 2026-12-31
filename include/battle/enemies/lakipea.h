#ifndef GUARD_BATTLE_ENEMIES_LAKIPEA_H
#define GUARD_BATTLE_ENEMIES_LAKIPEA_H

#include "global.h"

struct Actor;

u32 sharpea_dash(struct Actor *obj);

u32 lakipea_throw_plain_start(struct Actor *obj);
u32 lakipea_throw_hatching_start(struct Actor *obj);
u32 lakipea_throw_egg(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_LAKIPEA_H */
