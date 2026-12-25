#ifndef GUARD_BATTLE_ENEMIES_LIMBO_BRO_H
#define GUARD_BATTLE_ENEMIES_LIMBO_BRO_H

#include "global.h"

struct Actor;

void limbo_bro_light_limbo(struct Actor *obj);
void limbo_bro_light_limbo_on(struct Actor *obj);
void limbo_bro_light_appear(struct Actor *obj);
void limbo_bro_light_burn(struct Actor *obj);
void limbo_bro_ram_limbo(struct Actor *obj);
void limbo_bro_ram_limbo_on(struct Actor *obj);
void limbo_bro_ram_dash(struct Actor *obj);
void limbo_bro_ram_come_back(struct Actor *obj);

s32 contact_no_reaction(struct Actor *obj, struct Actor *partner, s32 face);
s32 limbo_bro_ram_on_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void limbo_bro_ram_straighten(struct Actor *obj);
void limbo_bro_ram_arrive(struct Actor *obj);
void limbo_bro_ram_fall(struct Actor *obj);
void limbo_bro_light_end(struct Actor *obj);
void limbo_bro_light_ignite(struct Actor *obj);
void limbo_bro_light_arrive(struct Actor *obj);
void limbo_bro_light_fall(struct Actor *obj);

u32 limbo_bro_ram_start(struct Actor *obj);
u32 limbo_bro_light_start(struct Actor *obj);
void limbo_bro_ram_end(struct Actor *obj);
void limbo_bro_ram_wind_up(struct Actor *obj);
void limbo_bro_ram_lie(struct Actor *obj);
void limbo_bro_ram_prepare(struct Actor *obj);

void limbo_bro_light_reach_up(struct Actor *obj);
void limbo_bro_light_lie(struct Actor *obj);
void limbo_bro_light_prepare(struct Actor *obj);
void limbo_bro_ram_get_up(struct Actor *obj);
void limbo_bro_ram_approach(struct Actor *obj);
void limbo_bro_light_pull(struct Actor *obj);
void limbo_bro_light_get_up(struct Actor *obj);
void limbo_bro_light_approach(struct Actor *obj);
void limbo_bro_ram_bend(struct Actor *obj);
void limbo_bro_light_bend(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_LIMBO_BRO_H */
