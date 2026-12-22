#ifndef GUARD_ACTOR_WAVE_H
#define GUARD_ACTOR_WAVE_H

#include "global.h"

struct Actor;

/* Attacks of Birdo (lays an egg, inhales a hero, shoots in an order it has shown before), its Egg (rolls, or
 * hatches) and Popple (dashes, hits several times, throws things out of his bag). */

void birdo_lay_egg_spit(struct Actor *obj);
void birdo_egg_fly(struct Actor *obj);
void birdo_inhale_pull(struct Actor *obj);
void birdo_volley_show_hero(struct Actor *obj);
void birdo_volley_turn(struct Actor *obj);
void birdo_shot_fly(struct Actor *obj);
void birdo_shot_burst(struct Actor *obj);
void egg_roll_start(struct Actor *obj);
void egg_roll_left(struct Actor *obj);
void egg_roll_return(struct Actor *obj);
void egg_roll_stop(struct Actor *obj);
void egg_roll_back(struct Actor *obj);
void egg_roll_back_stop(struct Actor *obj);
void egg_hatch_land(struct Actor *obj);
void popple_dash_turn(struct Actor *obj);
void popple_dash_set_off(struct Actor *obj);
void popple_blows_jump(struct Actor *obj);
void popple_blows_land(struct Actor *obj);
void popple_blows_hit(struct Actor *obj);
void popple_blows_next(struct Actor *obj);
void popple_throw_release(struct Actor *obj);
void popple_throw_next(struct Actor *obj);
void popple_item_fly(struct Actor *obj);
s32 popple_item_touch(struct Actor *item, struct Actor *unit, s32 kind);
void popple_throw_home(struct Actor *obj);
void popple_throw_recover(struct Actor *obj);
s32 popple_blows_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 popple_blows_touch(struct Actor *obj, struct Actor *other, s32 kind);
void popple_blows_end(struct Actor *obj);
void popple_blows_stepped_back(struct Actor *obj);
void popple_blows_run(struct Actor *obj);
void popple_blows_start(struct Actor *obj);
s32 popple_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 popple_dash_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void popple_dash_stop(struct Actor *obj);
void popple_dash_home(struct Actor *obj);
void popple_dash_run(struct Actor *obj);
u32 popple_throw(struct Actor *obj);
u32 popple_blows(struct Actor *obj);
u32 popple_dash(struct Actor *obj);
void egg_hatch_choose_hero(struct Actor *obj);
s32 egg_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 egg_roll_touch(struct Actor *obj, struct Actor *partner, s32 kind);
u32 egg_hatch(struct Actor *obj);
u32 egg_roll(struct Actor *obj);
void birdo_volley_wait(struct Actor *obj);
void birdo_volley_turn_wait(struct Actor *obj);
void birdo_volley_next(struct Actor *obj);
void birdo_volley_begin_turn(struct Actor *obj);
void birdo_volley_show_next(struct Actor *obj);
void birdo_inhale_swallow(struct Actor *obj);
void birdo_egg_landed(struct Actor *obj);
void birdo_lay_egg_end(struct Actor *obj);
u32 birdo_volley(struct Actor *obj);
u32 birdo_inhale(struct Actor *obj);
u32 birdo_lay_egg(struct Actor *obj);
void popple_throw_end(struct Actor *obj);
void popple_throw_walk(struct Actor *obj);
void popple_blows_arrive(struct Actor *obj);
void popple_dash_end(struct Actor *obj);
void popple_dash_gone(struct Actor *obj);
void popple_dash_walk(struct Actor *obj);
void egg_hatch_run(struct Actor *obj);
void egg_hatch_start(struct Actor *obj);
void egg_roll_hop(struct Actor *obj);
void birdo_inhale_spit_out(struct Actor *obj);
void birdo_inhale_approach(struct Actor *obj);
void birdo_lay_egg_start(struct Actor *obj);
void popple_throw_stand_up(struct Actor *obj);
void popple_throw_walk_on(struct Actor *obj);
void popple_blows_wind_up(struct Actor *obj);
void popple_dash_arrive(struct Actor *obj);
s32 egg_hatch_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 egg_hatch_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void egg_hatch_gone(struct Actor *obj);
void egg_hatch_jump_out(struct Actor *obj);
void birdo_inhale_end(struct Actor *obj);
void birdo_inhale_start(struct Actor *obj);
void popple_throw_start(struct Actor *obj);
void egg_hatch_explode(struct Actor *obj);
s32 birdo_inhale_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 birdo_inhale_catch(struct Actor *obj, struct Actor *partner, s32 kind);
void birdo_inhale_hit_wait(struct Actor *obj);
void hero_inhaled_wait(struct Actor *obj);
void egg_hatch_explode_end(struct Actor *obj);

#endif /* GUARD_ACTOR_WAVE_H */
