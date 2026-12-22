#ifndef GUARD_ACTOR_SPEED_MOVE_H
#define GUARD_ACTOR_SPEED_MOVE_H

#include "global.h"

struct Actor;

/* The two attacks Rookie and Popple do together: Rookie loads Popple onto his fire and shoots him at a hero, or
 * leaps high with him and comes down so hard that shock waves run both ways. The actor is Rookie, slot 0 is
 * Popple. */

void rookie_throw_pick_up(struct Actor *obj);
void rookie_throw_run(struct Actor *obj);
void rookie_throw_aim(struct Actor *obj);
void rookie_throw_release(struct Actor *obj);
void rookie_throw_watch(struct Actor *obj);
void popple_thrown_fly(struct Actor *obj);
void popple_thrown_bounce(struct Actor *obj);
void popple_thrown_walk_home(struct Actor *obj);
s32 popple_thrown_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void popple_thrown_drop(struct Actor *obj);
void rookie_slam_pick_up(struct Actor *obj);
void rookie_slam_leap(struct Actor *obj);
void rookie_slam_turn_over(struct Actor *obj);
void rookie_slam_fall(struct Actor *obj);
void rookie_slam_part(struct Actor *obj);
void rookie_slam_popple_home(struct Actor *obj);
void rookie_slam_jump_home(struct Actor *obj);
void quake_ripple_run(struct Actor *obj);
s32 quake_ripple_touch(struct Actor *obj, struct Actor *target, s32 kind);
s32 quake_wave_touch(struct Actor *obj, struct Actor *part, s32 kind);
void quake_wave_run(struct Actor *obj);
void quake_wave_wait(struct Actor *obj);
void rookie_slam_at_top(struct Actor *obj);
void rookie_slam_charge(struct Actor *obj);
s32 popple_thrown_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void rookie_throw_cheer(struct Actor *obj);
void rookie_throw_wind_up(struct Actor *obj);
s32 rookie_slam(struct Actor *obj);
s32 rookie_throw(struct Actor *obj);
void rookie_slam_call_popple(struct Actor *obj);
void rookie_throw_call_popple(struct Actor *obj);
void rookie_slam_approach(struct Actor *obj);
void rookie_throw_approach(struct Actor *obj);
void rookie_slam_meet(struct Actor *obj);
void rookie_throw_meet(struct Actor *obj);
void rookie_throw_load(struct Actor *obj);
void rookie_throw_loaded(struct Actor *obj);

#endif /* GUARD_ACTOR_SPEED_MOVE_H */
