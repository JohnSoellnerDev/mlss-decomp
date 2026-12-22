#ifndef GUARD_ACTOR_BASE_MOVES_H
#define GUARD_ACTOR_BASE_MOVES_H

#include "global.h"

struct Actor;

/* Attacks of the Blooper, the Cheep Cheep and Puffer-Cheep, the Piranha Plants and the Gritty Goomba. */

void blooper_dive_stroke_1(struct Actor *obj);
void blooper_dive_stroke_2(struct Actor *obj);
void blooper_dive_sink_2(struct Actor *obj);
void blooper_dive_stroke_3(struct Actor *obj);
void blooper_dive_drop(struct Actor *obj);
void blooper_dive_return(struct Actor *obj);
s32 blooper_dive_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void blooper_dive_land(struct Actor *obj);
void blooper_dive_wind_up_3(struct Actor *obj);
void blooper_dive_sink_1(struct Actor *obj);
s32 blooper_dive(struct Actor *obj);
void blooper_dive_end(struct Actor *obj);
void blooper_dive_wind_up_2(struct Actor *obj);
void blooper_dive_start(struct Actor *obj);
void blooper_dive_wind_up_1(struct Actor *obj);
void cheep_spawn_trail(struct Actor *obj);
void cheep_leap_dive(struct Actor *obj);
void cheep_leap_swim(struct Actor *obj);
void cheep_leap_jump(struct Actor *obj);
void cheep_leap_top(struct Actor *obj);
void cheep_leap_arrive(struct Actor *obj);
s32 puffer_cheep_leap(struct Actor *obj);
s32 cheep_cheep_leap(struct Actor *obj);
void cheep_leap_fall_back(struct Actor *obj);
void cheep_leap_wind_up(struct Actor *obj);
void piranha_plant_spit_inhale(struct Actor *obj);
void piranha_plant_spit_shoot(struct Actor *obj);
void piranha_plant_sow_spit(struct Actor *obj);
void piranha_plant_sow_grow(struct Actor *obj);
void piranha_seed_fly(struct Actor *obj);
void piranha_plant_sow_wait(struct Actor *obj);
void piranha_ball_fly(struct Actor *obj);
void piranha_plant_spit_end(struct Actor *obj);
void piranha_plant_spit_aim(struct Actor *obj);
s32 piranha_plant_spark_at_row(struct Actor *obj);
s32 piranha_plant_spark(struct Actor *obj);
s32 piranha_plant_clear_sprout(struct Actor *obj);
s32 piranha_plant_fire_at_row(struct Actor *obj);
s32 piranha_plant_sow(struct Actor *obj);
s32 piranha_plant_fire(struct Actor *obj);
void piranha_plant_clear_sprout_now(struct Actor *obj);
void piranha_plant_sow_start(struct Actor *obj);
void piranha_plant_spit_start(struct Actor *obj);
void gritty_goomba_charge_run(struct Actor *obj);
void gritty_goomba_charge_dust(struct Actor *obj);
s32 gritty_goomba_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 gritty_goomba_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void gritty_goomba_charge_end(struct Actor *obj);
u32 gritty_goomba_charge(struct Actor *obj);
void gritty_goomba_charge_start(struct Actor *obj);
void gritty_goomba_charge_dig_out(struct Actor *obj);
void gritty_goomba_charge_approach(struct Actor *obj);
void gritty_goomba_charge_show_target(struct Actor *obj);
void gritty_goomba_charge_wind_up(struct Actor *obj);

#endif /* GUARD_ACTOR_BASE_MOVES_H */
