#ifndef GUARD_ACTOR_ANCHOR_SLIDE_H
#define GUARD_ACTOR_ANCHOR_SLIDE_H

#include "global.h"

struct Actor;

/* Four attacks of Fawful: an energy ball that drops on a hero's head, a dive that circles the hero, two beams
 * that sweep over the ground, and a ring of energy balls that grows around him. */

void fawful_ball_shoot(struct Actor *obj);
void fawful_ball_drop(struct Actor *obj);
void fawful_ball_thrown_back(struct Actor *obj);
void fawful_ball_fly_back(struct Actor *obj);
void fawful_dive_take_off(struct Actor *obj);
void fawful_dive_start(struct Actor *obj);
void fawful_dive_down(struct Actor *obj);
void fawful_dive_circle(struct Actor *obj);
void fawful_dive_knocked_up(struct Actor *obj);
void fawful_beam_flow(struct Actor *obj);
void fawful_beam_flow_2(struct Actor *obj);
void fawful_beams_shoot(struct Actor *obj);
void fawful_beams_sweep(struct Actor *obj);
void fawful_ring_create(struct Actor *obj);
void fawful_ring_wait(struct Actor *obj);
void ring_ball_appear(struct Actor *obj);
void ring_ball_circle(struct Actor *obj);
void ring_ball_vanish(struct Actor *obj);
s32 ring_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void fawful_ring_close(struct Actor *obj);
void fawful_ring_grow(struct Actor *obj);
void fawful_beams_run_out(struct Actor *obj);
void fawful_dive_crash(struct Actor *obj);
s32 fawful_dive_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void fawful_dive_in_air(struct Actor *obj);
s32 fawful_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 fawful_ball_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void fawful_ball_vanish(struct Actor *obj);
void fawful_ball_missed(struct Actor *obj);
void fawful_ball_rise(struct Actor *obj);
void fawful_ball_end(struct Actor *obj);
u32 fawful_ring(struct Actor *obj);
u32 fawful_beams(struct Actor *obj);
u32 fawful_dive(struct Actor *obj);
u32 fawful_ball(struct Actor *obj);
void fawful_ring_stop(struct Actor *obj);
void fawful_ring_turn(struct Actor *obj);
void fawful_ring_charge(struct Actor *obj);
void fawful_beams_end(struct Actor *obj);
void fawful_beams_charge(struct Actor *obj);
void fawful_dive_lie(struct Actor *obj);
void fawful_dive_crouch(struct Actor *obj);
void fawful_ball_above_hero(struct Actor *obj);
void fawful_ball_charge(struct Actor *obj);
void fawful_ring_end(struct Actor *obj);
void fawful_ring_faster(struct Actor *obj);
void fawful_ring_grow_more(struct Actor *obj);

#endif /* GUARD_ACTOR_ANCHOR_SLIDE_H */
