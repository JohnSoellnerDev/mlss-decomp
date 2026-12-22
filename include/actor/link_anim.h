#ifndef GUARD_ACTOR_LINK_ANIM_H
#define GUARD_ACTOR_LINK_ANIM_H

#include "global.h"

struct Actor;
struct Actor;
struct Actor;

/* Attacks of Cackletta's soul: she stops the heroes and shoots a lightning bolt at each, sends a helper that
 * shoots in fans or strikes himself, drops a dark ball that shrinks under hammer blows, or attacks with
 * phantoms. */

void soul_lightning_raise_arms(struct Actor *obj);
void soul_lightning_freeze(struct Actor *obj);
void soul_lightning_gather(struct Actor *obj);
void soul_lightning_shoot(struct Actor *obj);
void soul_lightning_unfreeze(struct Actor *shot);
void lightning_strike(struct Actor *obj);
void lightning_fade(struct Actor *obj);
void lightning_impact(struct Actor *obj);
s32 lightning_stretch(struct Actor *obj);
void soul_dark_ball_throw(struct Actor *obj);
void dark_ball_sink(struct Actor *shot);
s32 dark_ball_hit_by_hammer(struct Actor *shot, struct Actor *hero, s32 kind);
void soul_phantoms_send(struct Actor *obj);
void phantom_vanish(struct Actor *obj);
void phantom_dash_start(struct Actor *obj);
s32 phantom_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind);
void phantom_fly_back(struct Actor *obj);
void soul_helper_call_send(struct Actor *obj);
void helper_take_shape(struct Actor *obj);
void helper_shoot_change_spot(struct Actor *obj);
void helper_shoot_add_shot(struct Actor *obj);
void soul_helper_strike_order(struct Actor *obj);
void helper_strike_go_back(struct Actor *obj);
void helper_strike_end(struct Actor *obj);
void helper_strike_wind_up(struct Actor *obj);
void soul_helper_strike_watch(struct Actor *obj);
void helper_shot_land(struct Actor *obj);
void helper_shoot_arrive(struct Actor *obj);
void helper_shoot_turn(struct Actor *obj);
void soul_helper_call_end(struct Actor *obj);
void phantom_remove(struct Actor *obj);
s32 phantom_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void phantom_trail_dash(struct Actor *obj);
void phantom_dash(struct Actor *obj);
void phantom_face_hero(struct Actor *obj);
void phantom_move_on(struct Actor *obj);
void phantom_appear(struct Actor *obj);
void soul_phantoms_end(struct Actor *obj);
s32 dark_ball_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void dark_ball_remove(struct Actor *obj);
void dark_ball_above_hero(struct Actor *obj);
void soul_dark_ball_end(struct Actor *obj);
void soul_lightning_shooting(struct Actor *obj);
void lightning_hand_glow(struct Actor *obj);
void hero_frozen(struct Actor *obj);
u32 soul_phantoms(struct Actor *obj);
u32 soul_dark_ball(struct Actor *obj);
u32 soul_helper_strike(struct Actor *obj);
u32 soul_helper_dismiss(struct Actor *obj);
u32 soul_helper_shoot(struct Actor *obj);
u32 soul_helper_call(struct Actor *obj);
u32 soul_lightning(struct Actor *obj);
s32 helper_strike_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void soul_helper_remove(struct Actor *obj);
void helper_shot_burst(struct Actor *obj);
void helper_shoot_charge(struct Actor *obj);
void soul_helper_shoot_order(struct Actor *obj);
void soul_helper_call_charge(struct Actor *obj);
void phantom_aim(struct Actor *obj);
void soul_phantoms_charge(struct Actor *obj);
void soul_dark_ball_charge(struct Actor *obj);
void soul_lightning_lower_arms(struct Actor *obj);
void soul_lightning_show(struct Actor *obj);
void helper_shoot_open(struct Actor *obj);
void soul_helper_shoot_watch(struct Actor *obj);
void soul_phantoms_start(struct Actor *obj);
void helper_shoot_start(struct Actor *obj);
void soul_helper_shoot_end(struct Actor *obj);
void helper_shoot_begin_fan(struct Actor *obj);
void helper_shoot_fan(struct Actor *obj);

#endif /* GUARD_ACTOR_LINK_ANIM_H */
