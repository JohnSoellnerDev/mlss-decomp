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

void troopea_charge_approach(struct Actor *obj);
void troopea_charge_run(struct Actor *obj);
void paratroopea_dive_down(struct Actor *obj);
void paratroopea_dive_fly(struct Actor *obj);
s32 paratroopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 paratroopea_touch(struct Actor *obj, struct Actor *partner, s32 face);
void paratroopea_dive_fall(struct Actor *obj);
void paratroopea_dive_end(struct Actor *obj);
u32 paratroopea_dive(struct Actor *obj);

s32 troopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 troopea_touch(struct Actor *obj, struct Actor *partner, s32 face);
void troopea_charge_missed(struct Actor *obj);
void troopea_charge_arrive(struct Actor *obj);
u32 attack_skip(void);
u32 troopea_charge(struct Actor *obj);

void paratroopea_dive_start(struct Actor *obj);
void troopea_charge_end(struct Actor *obj);
void troopea_charge_start(struct Actor *obj);
void paratroopea_dive_rise(struct Actor *obj);
void paratroopea_dive_hover(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_TROOPEA_H */
