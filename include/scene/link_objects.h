#ifndef GUARD_SCENE_LINK_OBJECTS_H
#define GUARD_SCENE_LINK_OBJECTS_H

#include "global.h"

struct Actor;

/* Attacks of Cackletta's soul: its hands come down on the bros (soul_hands_*, soul_hand_*), and it spits a
 * ball which the bros hit back with the hammer until it bursts (soul_ball_*). */

void soul_hands_appear(struct Actor *obj);
void soul_hand_strike(struct Actor *obj);
void soul_arm_update(struct Actor *obj);
void soul_hand_spawn_right(struct Actor *obj, u16 attacks);
void soul_hand_spawn_left(struct Actor *obj, u16 attacks);
void soul_ball_charge(struct Actor *obj);
void soul_ball_spit(struct Actor *obj);
void soul_ball_circle(struct Actor *obj);
s32 soul_ball_on_hammer(struct Actor *obj, struct Actor *bro, s32 kind);
void soul_ball_fly_back(struct Actor *obj);
void soul_ball_fly(struct Actor *obj);
void soul_ball_appear(struct Actor *obj);
void soul_ball_end(struct Actor *obj);
s32 soul_hand_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 soul_hand_on_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void soul_hand_partner_falls(struct Actor *bro);
void soul_hand_bro_falls(struct Actor *bro);
void soul_hand_go_home(struct Actor *obj);
void soul_hand_strike_over(struct Actor *obj);
void soul_hand_rest(struct Actor *obj);
void soul_hand_fly_to_bro(struct Actor *obj);
void soul_hand_wait(struct Actor *obj);
void soul_hands_sync(struct Actor *obj);
u32 soul_ball_start(struct Actor *obj);
u32 soul_hands_start_left(struct Actor *obj);
u32 soul_hands_start_right(struct Actor *obj);
u32 soul_hands_start_both(struct Actor *obj);
void soul_ball_launch(struct Actor *obj);
void soul_hand_partner_lands(struct Actor *obj);
void soul_hand_bro_lands(struct Actor *obj);
void soul_hand_come_home(struct Actor *obj);
void soul_hand_strike_again(struct Actor *obj);
void soul_hand_aim(struct Actor *obj);
void soul_hand_arrive(struct Actor *obj);
void soul_hands_vanish(struct Actor *obj);
void soul_hands_raise(struct Actor *obj);
s32 soul_ball_on_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void soul_ball_burst(struct Actor *obj);
void soul_hand_bro_recovers(struct Actor *obj);
void soul_hand_get_ready(struct Actor *obj);
void soul_hand_change_bro(struct Actor *obj);
void soul_hands_end(struct Actor *obj);
void soul_hand_arrive_at_other(struct Actor *obj);

#endif /* GUARD_SCENE_LINK_OBJECTS_H */
