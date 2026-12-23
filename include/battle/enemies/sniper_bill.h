#ifndef GUARD_BATTLE_ENEMIES_SNIPER_BILL_H
#define GUARD_BATTLE_ENEMIES_SNIPER_BILL_H

#include "global.h"

struct Actor;

void sniper_bill_fire_aim(struct Actor *obj);
void sniper_bill_fire_shoot(struct Actor *obj);
void sniper_bill_fire_launch(struct Actor *obj);
void sniper_bill_fire_fly(struct Actor *obj);
void sniper_shot_fly_fast(struct Actor *obj);
void sniper_shot_fly_slow(struct Actor *obj);
s32 sniper_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind);
s32 sniper_bill_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
void sniper_bill_flame_wait(struct Actor *obj);
void sniper_bill_fire_return(struct Actor *obj);
void sniper_bill_fire_lean(struct Actor *obj);
s32 sniper_bill_fire_slow(struct Actor *obj);
s32 sniper_bill_fire_fast(struct Actor *obj);
void sniper_shot_fall(struct Actor *obj);
void sniper_bill_fire_stomped(struct Actor *obj);
void sniper_bill_fire_end(struct Actor *obj);
void sniper_bill_fire_start(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SNIPER_BILL_H */
