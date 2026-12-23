#ifndef GUARD_BATTLE_ENEMIES_GRITTY_GOOMBA_H
#define GUARD_BATTLE_ENEMIES_GRITTY_GOOMBA_H

#include "global.h"

struct Actor;

void gritty_goomba_charge_run(struct Actor *obj);
void gritty_goomba_charge_dust(struct Actor *obj);
s32 gritty_goomba_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 gritty_goomba_touch(struct Actor *obj, struct Actor *partner, s32 face);
void gritty_goomba_charge_end(struct Actor *obj);
u32 gritty_goomba_charge(struct Actor *obj);
void gritty_goomba_charge_start(struct Actor *obj);
void gritty_goomba_charge_dig_out(struct Actor *obj);
void gritty_goomba_charge_approach(struct Actor *obj);
void gritty_goomba_charge_show_target(struct Actor *obj);
void gritty_goomba_charge_wind_up(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GRITTY_GOOMBA_H */
