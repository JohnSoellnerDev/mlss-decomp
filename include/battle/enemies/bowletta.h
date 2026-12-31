#ifndef GUARD_BATTLE_ENEMIES_BOWLETTA_H
#define GUARD_BATTLE_ENEMIES_BOWLETTA_H

#include "global.h"

struct Actor;

s32 flaret_fireball(struct Actor *obj);
s32 bowletta_meteors(struct Actor *obj);
s32 bowletta_clear(struct Actor *obj);
s32 bowletta_spit(struct Actor *obj);
s32 bowletta_countdown(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BOWLETTA_H */
