#ifndef GUARD_BATTLE_ENEMIES_CHOMP_BRO_H
#define GUARD_BATTLE_ENEMIES_CHOMP_BRO_H

#include "global.h"

struct Actor;

void chomp_bro_throw_whirl(struct Actor *obj);

void chomp_bro_throw_release(struct Actor *obj);
void thrown_chomp_fly(struct Actor *obj);
s32 thrown_chomp_hit(struct Actor *obj, struct Actor *partner, s32 face);
void thrown_chomp_return(struct Actor *obj);
void chomp_bro_throw_mourn(struct Actor *obj);
void chomp_bro_throw_catch(struct Actor *owner);
void chomp_bro_throw_released(struct Actor *obj);

u32 chomp_bro_throw(struct Actor *obj);
void thrown_chomp_deflected(struct Actor *obj);
void chomp_bro_throw_wait(struct Actor *obj);
void chomp_bro_throw_start(struct Actor *obj);
void chomp_bro_throw_approach(struct Actor *obj);
void chomp_bro_throw_take_aim(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CHOMP_BRO_H */
