#ifndef GUARD_BATTLE_ACTION_PART_STATES_H
#define GUARD_BATTLE_ACTION_PART_STATES_H

#include "global.h"

struct Actor;

/* The attacks of Limbo Bro (limbo_bro_*) and of the Boos in the battles (boo_*). */

void limbo_bro_light_limbo(struct Actor *obj);
void limbo_bro_light_limbo_on(struct Actor *obj);
void limbo_bro_light_appear(struct Actor *obj);
void limbo_bro_light_burn(struct Actor *obj);
void limbo_bro_ram_limbo(struct Actor *obj);
void limbo_bro_ram_limbo_on(struct Actor *obj);
void limbo_bro_ram_dash(struct Actor *obj);
void limbo_bro_ram_come_back(struct Actor *obj);
s32 contact_no_reaction(struct Actor *obj, struct Actor *partner, s32 kind);
s32 limbo_bro_ram_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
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
void boo_swoop_fly_up(struct Actor *obj);
void boo_swoop_rise(struct Actor *obj);
void boo_swoop_hover(struct Actor *obj);
void boo_swoop_fly(struct Actor *obj);
void boo_swoop_return(struct Actor *obj);
void boo_swoop_fly_home(struct Actor *obj);
void boo_afterimage_step(struct Actor *obj);
s32 boo_swoop_on_bro(struct Actor *obj, struct Actor *partner, s32 kind);
s32 boo_swoop_on_jump(struct Actor *obj, struct Actor *partner, s32 kind);
void boo_swoop_end(struct Actor *obj);
u32 boo_ambush_start(struct Actor *obj);
u32 boo_swoop_start(struct Actor *obj);
void boo_ambush_vanish(struct Actor *obj);
void boo_fall(struct Actor *obj);
void boo_swoop_prepare(struct Actor *obj);
void boo_ambush_hide(struct Actor *obj);
void boo_ambush_appear(struct Actor *obj);
s32 boo_ambush_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void boo_ambush_wind_up(struct Actor *obj);
void boo_ambush_dash(struct Actor *obj);
void boo_ambush_come_back(struct Actor *obj);
void boo_ambush_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ACTION_PART_STATES_H */
