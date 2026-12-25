#ifndef GUARD_BATTLE_ENEMIES_BLOOPER_H
#define GUARD_BATTLE_ENEMIES_BLOOPER_H

#include "global.h"

struct Actor;

void blooper_dive_stroke_1(struct Actor *obj);
void blooper_dive_stroke_2(struct Actor *obj);
void blooper_dive_sink_2(struct Actor *obj);
void blooper_dive_stroke_3(struct Actor *obj);
void blooper_dive_drop(struct Actor *obj);
void blooper_dive_return(struct Actor *obj);

s32 blooper_dive_touch(struct Actor *obj, struct Actor *partner, s32 face);
void blooper_dive_land(struct Actor *obj);
void blooper_dive_wind_up_3(struct Actor *obj);
void blooper_dive_sink_1(struct Actor *obj);

s32 blooper_dive(struct Actor *obj);
void blooper_dive_end(struct Actor *obj);
void blooper_dive_wind_up_2(struct Actor *obj);
void blooper_dive_start(struct Actor *obj);
void blooper_dive_wind_up_1(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BLOOPER_H */
