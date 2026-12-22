#ifndef GUARD_ACTOR_ACTOR_TRAVEL_H
#define GUARD_ACTOR_ACTOR_TRAVEL_H

#include "global.h"

struct Actor;
struct Actor;

/* Attacks of the early bosses: Bowser's fire in the first battle, Fawful, Tolstar, Hoohooros and the pillars
 * that copy it, Dragohoho and the Hoho Stones. */

void bowser_fire_start(struct Actor *obj);
void bowser_fire_go_home(struct Actor *obj);
void fawful_shoot_mario_fire(struct Actor *obj);
void fawful_shoot_luigi_fire(struct Actor *obj);
void fawful_ram_back_off(struct Actor *obj);
void dragohoho_spit_mario_fire(struct Actor *obj);
void dragohoho_spit_luigi_fire(struct Actor *obj);
void dragohoho_stone_mario_fire(struct Actor *obj);
void dragohoho_stone_luigi_fire(struct Actor *obj);
s32 beam_stretch(struct Actor *obj);
void pillar_beam_shoot(struct Actor *obj);
void pillar_beam_reach(struct Actor *obj);
void pillar_beam_fade(struct Actor *obj);
void hoohooros_beam_shoot(struct Actor *obj);
void sweep_beam_reach(struct Actor *obj);
void sweep_beam_fade(struct Actor *obj);
void sweep_beam_wait(struct Actor *obj);
void tolstar_throw_swing(struct Actor *obj);
void tolstar_throw_release(struct Actor *obj);
void spike_ball_start(struct Actor *obj);
void spike_ball_first_hop(struct Actor *obj);
void spike_ball_second_hop(struct Actor *obj);
void tolstar_throw_end(struct Actor *obj);
void tolstar_throw_lean(struct Actor *obj);
s32 tolstar_throw_high_luigi(struct Actor *obj);
s32 tolstar_throw_high_mario(struct Actor *obj);
s32 tolstar_throw_low_luigi(struct Actor *obj);
s32 tolstar_throw_low_mario(struct Actor *obj);
void sweep_beam_sweep(struct Actor *obj);
void hoohooros_beam_close_eyes(struct Actor *obj);
s32 hoohooros_beam(struct Actor *obj);
void pillar_beam_burn(struct Actor *obj);
void pillar_beam_end(struct Actor *obj);
s32 pillar_beam(struct Actor *obj);
void dragohoho_stone_luigi_end(struct Actor *obj);
s32 dragohoho_stone_luigi(struct Actor *obj);
void dragohoho_stone_mario_end(struct Actor *obj);
s32 dragohoho_stone_mario(struct Actor *obj);
void dragohoho_spit_luigi_end(struct Actor *obj);
s32 dragohoho_spit_luigi(struct Actor *obj);
void dragohoho_spit_mario_end(struct Actor *obj);
s32 dragohoho_spit_mario(struct Actor *obj);
void dragohoho_shot_land(struct Actor *shot);
s32 fawful_ram(struct Actor *obj);
void fawful_shoot_luigi_end(struct Actor *obj);
s32 fawful_shoot_luigi(struct Actor *obj);
void fawful_shoot_mario_end(struct Actor *obj);
s32 fawful_shoot_mario(struct Actor *obj);
void fawful_shot_land(struct Actor *obj);
void bowser_fire_end(struct Actor *obj);
void bowser_fire_grow(struct Actor *obj);
s32 bowser_fire(struct Actor *obj);
void tolstar_throw_turn(struct Actor *obj);
void sweep_beam_past(struct Actor *obj);
void hoohooros_beam_end(struct Actor *obj);
void hoohooros_beam_charge(struct Actor *obj);
void pillar_beam_charge(struct Actor *obj);
void dragohoho_stone_luigi_turn(struct Actor *obj);
void dragohoho_stone_mario_turn(struct Actor *obj);
void dragohoho_spit_luigi_turn(struct Actor *obj);
void dragohoho_spit_mario_turn(struct Actor *obj);
void fawful_ram_stop(struct Actor *obj);
void fawful_ram_approach(struct Actor *obj);
void fawful_shoot_luigi_turn(struct Actor *obj);
void fawful_shoot_mario_turn(struct Actor *obj);
void fawful_shot_burst(struct Actor *obj);
void bowser_fire_burn(struct Actor *obj);
void bowser_fire_approach(struct Actor *obj);
void sweep_beam_move_on(struct Actor *obj);
void dragohoho_stone_luigi_inhale(struct Actor *obj);
void dragohoho_stone_mario_inhale(struct Actor *obj);
void dragohoho_spit_luigi_inhale(struct Actor *obj);
void dragohoho_spit_mario_inhale(struct Actor *obj);
void fawful_ram_charge(struct Actor *obj);
void fawful_shoot_luigi_charge(struct Actor *obj);
void fawful_shoot_mario_charge(struct Actor *obj);
void bowser_fire_arrive(struct Actor *obj);
void dragohoho_stone_luigi_lean(struct Actor *obj);
void dragohoho_stone_mario_lean(struct Actor *obj);
void dragohoho_spit_luigi_lean(struct Actor *obj);
void dragohoho_spit_mario_lean(struct Actor *obj);
void fawful_ram_run(struct Actor *obj);
void fawful_shoot_luigi_lean(struct Actor *obj);
void fawful_shoot_mario_lean(struct Actor *obj);
void bowser_fire_inhale(struct Actor *obj);
void bowser_fire_open_mouth(struct Actor *obj);

#endif /* GUARD_ACTOR_ACTOR_TRAVEL_H */
