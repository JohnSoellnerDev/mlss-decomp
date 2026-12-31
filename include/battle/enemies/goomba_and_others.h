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

s32 fighter_fly_hop(struct Actor *obj);
s32 rex_charge(struct Actor *obj);
s32 dry_bones_throw_head(struct Actor *obj);

s32 beanie_feint(struct Actor *obj);
s32 beanie_rush(struct Actor *obj);
s32 bullet_bill_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
s32 bullet_bill_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
s32 bill_blaster_fire(struct Actor *obj);
s32 goomba_charge(struct Actor *obj);
s32 attack_ram(struct Actor *obj);
s32 attack_end(struct Actor *obj);
s32 attack_wait(struct Actor *obj);
s32 attack_touch(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GOOMBA_AND_OTHERS_H */
