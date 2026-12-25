#ifndef GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H
#define GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H

#include "global.h"

struct Actor;

void queen_bean_punch_approach(struct Actor *obj);
void queen_bean_punch_walk(struct Actor *obj);
void queen_bean_punch_strike(struct Actor *obj);
void queen_bean_punch_land(struct Actor *obj);
void queen_bean_punch_go_home(struct Actor *obj);
void queen_bean_throw_bean(struct Actor *obj);

void beanie_bean_start(struct Actor *bean);
void beanie_bean_bounce(struct Actor *bean);
void beanie_bean_fly_back(struct Actor *bean);
void beanie_bean_hatch(struct Actor *bean);
s32 beanie_bean_on_jump(struct Actor *bean, struct Actor *bro, s32 face);

void queen_bean_throw_end(struct Actor *obj);
s32 queen_bean_punch_on_hammer(struct Actor *obj, struct Actor *bro, s32 face);
void queen_bean_punch_end(struct Actor *obj);
void queen_bean_punch_wind_up(struct Actor *obj);

u32 queen_bean_throw_start(struct Actor *obj);
u32 queen_bean_punch_start_near(struct Actor *obj);
u32 queen_bean_punch_start_far(struct Actor *obj);
void queen_bean_throw_aim(struct Actor *obj);
void queen_bean_throw_wind_up(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H */
