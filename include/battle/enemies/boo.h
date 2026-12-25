#ifndef GUARD_BATTLE_ENEMIES_BOO_H
#define GUARD_BATTLE_ENEMIES_BOO_H

#include "global.h"

struct Actor;

void boo_swoop_fly_up(struct Actor *obj);
void boo_swoop_rise(struct Actor *obj);
void boo_swoop_hover(struct Actor *obj);
void boo_swoop_fly(struct Actor *obj);
void boo_swoop_return(struct Actor *obj);
void boo_swoop_fly_home(struct Actor *obj);
void boo_afterimage_step(struct Actor *obj);
s32 boo_swoop_on_bro(struct Actor *obj, struct Actor *partner, s32 face);
s32 boo_swoop_on_jump(struct Actor *obj, struct Actor *partner, s32 face);
void boo_swoop_end(struct Actor *obj);

u32 boo_ambush_start(struct Actor *obj);
u32 boo_swoop_start(struct Actor *obj);
void boo_ambush_vanish(struct Actor *obj);

void boo_fall(struct Actor *obj);
void boo_swoop_prepare(struct Actor *obj);
void boo_ambush_hide(struct Actor *obj);
void boo_ambush_appear(struct Actor *obj);

s32 boo_ambush_on_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void boo_ambush_wind_up(struct Actor *obj);
void boo_ambush_dash(struct Actor *obj);
void boo_ambush_come_back(struct Actor *obj);
void boo_ambush_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BOO_H */
