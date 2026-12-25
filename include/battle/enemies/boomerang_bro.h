#ifndef GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H
#define GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H

#include "global.h"

struct Actor;

void boomerang_bro_throw_show_hero(struct Actor *obj);
void boomerang_bro_throw_release(struct Actor *obj);
void boomerang_loop_start(struct Actor *obj);
void boomerang_loop_fly(struct Actor *obj);
void boomerang_loop_turn(struct Actor *obj);
void boomerang_fly_straight(struct Actor *obj);
void boomerang_fly_out(struct Actor *obj);
void boomerang_turn(struct Actor *obj);
void boomerang_fly_back(struct Actor *obj);
void boomerang_loop_return(struct Actor *obj);

void boomerang_bro_throw_wait(struct Actor *obj);
void boomerang_bro_throw_swing(struct Actor *obj);
u32 boomerang_bro_throw_straight(struct Actor *obj);
u32 boomerang_bro_throw_wide(struct Actor *obj);
void boomerang_bro_throw_catch(struct Actor *obj);
void boomerang_bro_throw_start(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H */
