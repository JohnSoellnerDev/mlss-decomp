#ifndef GUARD_BATTLE_ENEMIES_FINAL_BATTLE_H
#define GUARD_BATTLE_ENEMIES_FINAL_BATTLE_H

#include "global.h"

struct Actor;

void soul_fists_create(struct Actor *obj);
void soul_fists_rise(struct Actor *obj);
void soul_fists_wind_up(struct Actor *obj);
void soul_fists_swing(struct Actor *obj);
void soul_fists_draw_in(struct Actor *obj);
void chain_links_place(struct Actor *obj);
void soul_flames_create(struct Actor *obj);
void soul_flames_start(struct Actor *obj);
void soul_flames_circle(struct Actor *obj);
void soul_flames_fly_off(struct Actor *obj);
void soul_flames_follow(struct Actor *obj);
s32 soul_flames_touch(struct Actor *obj, struct Actor *partner, s32 face);
void soul_flames_end(struct Actor *obj);
void soul_fists_end(struct Actor *obj);
void soul_fists_arrive(struct Actor *obj);
s32 soul_flames(struct Actor *obj);
s32 soul_fists(struct Actor *obj);
void soul_flames_charge(struct Actor *obj);
void soul_fists_charge(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_FINAL_BATTLE_H */
