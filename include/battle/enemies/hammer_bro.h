#ifndef GUARD_BATTLE_ENEMIES_HAMMER_BRO_H
#define GUARD_BATTLE_ENEMIES_HAMMER_BRO_H

#include "global.h"

struct Actor;

void hammer_bro_throw_release(struct Actor *obj);
void hammer_fly(struct Actor *obj);
void hammer_bro_jump_throw_release(struct Actor *obj);
void hammer_bro_jump_throw_fall(struct Actor *obj);
void jump_hammer_fly(struct Actor *obj);
void hammer_bro_jump_throw_end(struct Actor *obj);
void hammer_bro_throw_end(struct Actor *obj);

s32 hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
u32 hammer_bro_jump_throw(struct Actor *obj);
u32 hammer_bro_throw(struct Actor *obj);
u32 hammer_bro_random(struct Actor *obj);

void hammer_bro_jump_throw_crouch(struct Actor *obj);
void hammer_bro_throw_wind_up(struct Actor *obj);
void hammer_deflected(struct Actor *obj);
void hammer_bro_jump_throw_jump(struct Actor *obj);
void hammer_bro_throw_swing(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_HAMMER_BRO_H */
