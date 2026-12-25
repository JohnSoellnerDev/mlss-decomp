#ifndef GUARD_BATTLE_ENEMIES_MAGIKOOPA_H
#define GUARD_BATTLE_ENEMIES_MAGIKOOPA_H

#include "global.h"

struct Actor;

void magikoopa_cast_release(struct Actor *obj);
void ring_fall_rise(struct Actor *obj);
void ring_fall_aim(struct Actor *obj);
void ring_fall_wind_up(struct Actor *obj);
void ring_fall_drop(struct Actor *obj);

void ring_sweep_approach(struct Actor *obj);
void ring_sweep_hold(struct Actor *obj);
void ring_sweep_wind_up(struct Actor *obj);
void ring_sweep_pass(struct Actor *obj);
void ring_sweep_hold_behind(struct Actor *obj);
void ring_sweep_wind_up_behind(struct Actor *obj);
void ring_sweep_return(struct Actor *obj);

void ring_loop_approach(struct Actor *obj);
void ring_loop_hold(struct Actor *obj);
void ring_loop_wind_up(struct Actor *obj);
void ring_loop_pass(struct Actor *obj);
void ring_loop_turn(struct Actor *obj);
void ring_loop_return(struct Actor *obj);
void ring_place(struct Actor *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt);
void ring_half_follow(struct Actor *obj);
void ring_place_halves(struct Actor *obj, s32 x, s32 y, s32 h, s32 radius);

void magikoopa_cast_end(struct Actor *obj);
s32 magikoopa_cast_looping_ring(struct Actor *obj);
s32 magikoopa_cast_sweeping_ring(struct Actor *obj);
s32 magikoopa_cast_falling_ring(struct Actor *obj);
void magikoopa_cast_end_wait(struct Actor *obj);
void magikoopa_cast_start(struct Actor *obj);
void magikoopa_cast_raise_wand(struct Actor *obj);
void magikoopa_cast_charge(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MAGIKOOPA_H */
