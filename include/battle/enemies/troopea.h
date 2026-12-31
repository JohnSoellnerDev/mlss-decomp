#ifndef GUARD_BATTLE_ENEMIES_TROOPEA_H
#define GUARD_BATTLE_ENEMIES_TROOPEA_H

#include "global.h"

struct Actor;

/* The Dry Bones has the same ones. They only differ in the speed of the steps. */
enum TroopeaAction
{
    TROOPEA_STARTS = 2,
    TROOPEA_WALKS_UP = 3,
    TROOPEA_RUNS_ON_THE_SPOT = 4,
    TROOPEA_RUNS = 5,
    TROOPEA_WALKS_HOME = 6,
    TROOPEA_HIDES = 8, /* only the Troopea: in its shell */
    TROOPEA_SHELL_LIES = 9,
    TROOPEA_SHELL_SPINS = 10
};

u32 paratroopea_dive(struct Actor *obj);

u32 attack_skip(void);
u32 troopea_charge(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_TROOPEA_H */
