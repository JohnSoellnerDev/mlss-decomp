#ifndef GUARD_BATTLE_ENEMIES_YO_BRO_H
#define GUARD_BATTLE_ENEMIES_YO_BRO_H

#include "global.h"

struct Actor;

void yo_bro_yoyo_throw(struct Actor *obj);
void yoyo_string_update(struct Actor *obj);
void yoyo_start(struct Actor *obj);

void yo_bro_yoyo_catch(struct Actor *obj);
u32 yo_bro_yoyo_start(struct Actor *obj);
s32 yoyo_on_jump(struct Actor *obj, struct Actor *partner, s32 face);
void yoyo_fly(struct Actor *obj);

void yo_bro_yoyo_feint(struct Actor *obj);
void yo_bro_yoyo_end(struct Actor *obj);
void yo_bro_yoyo_wind_up(struct Actor *obj);
void yoyo_turn(struct Actor *obj);
void yo_bro_yoyo_feint_end(struct Actor *obj);
void yo_bro_yoyo_swing(struct Actor *obj);
void yoyo_return(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_YO_BRO_H */
