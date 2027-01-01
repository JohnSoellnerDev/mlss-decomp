#ifndef GUARD_BATTLE_ENEMIES_GOOMBA_AND_OTHERS_H
#define GUARD_BATTLE_ENEMIES_GOOMBA_AND_OTHERS_H

#include "global.h"

struct Actor;

/* Of the Beanie and of the Gold Beanie, which differ only in their colours */
enum BeanieAction
{
    BEANIE_WALKS = 2,
    BEANIE_RUNS_ON_THE_SPOT = 3,
    BEANIE_RUNS = 4,
    BEANIE_SOMERSAULTS = 5 /* backwards */
};

s32 fighter_fly_hop(Actor *obj);
s32 rex_charge(Actor *obj);
s32 dry_bones_throw_head(Actor *obj);

s32 beanie_feint(Actor *obj);
s32 beanie_rush(Actor *obj);
s32 bullet_bill_hit_by_hammer(Actor *obj, Actor *other, s32 face);
s32 bullet_bill_hit_by_jump(Actor *obj, Actor *other, s32 face);
s32 bill_blaster_fire(Actor *obj);
s32 goomba_charge(Actor *obj);
s32 attack_ram(Actor *obj);
s32 attack_end(Actor *obj);
s32 attack_wait(Actor *obj);
s32 attack_touch(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GOOMBA_AND_OTHERS_H */
