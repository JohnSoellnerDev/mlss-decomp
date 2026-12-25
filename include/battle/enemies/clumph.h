#ifndef GUARD_BATTLE_ENEMIES_CLUMPH_H
#define GUARD_BATTLE_ENEMIES_CLUMPH_H

#include "global.h"

struct Actor;

void clumph_quake_hit(struct Actor *obj);
void quake_dust_spread(struct Actor *obj);
void clumph_slow_quake_hit(struct Actor *obj);
void slow_quake_dust_spread(struct Actor *obj);
void clumph_slow_quake_end(struct Actor *obj);
s32 clumph_slow_quake(struct Actor *obj);
void clumph_quake_end(struct Actor *obj);
s32 clumph_quake(struct Actor *obj);

void clumph_init(struct Actor *obj);
void clumph_slow_quake_start(struct Actor *obj);
void clumph_quake_start(struct Actor *obj);
void clumph_add_club(struct Actor *obj);
void clumph_slow_quake_raise(struct Actor *obj);
void clumph_quake_raise(struct Actor *obj);
void clumph_slow_quake_wait(struct Actor *obj);
void clumph_quake_wait(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CLUMPH_H */
