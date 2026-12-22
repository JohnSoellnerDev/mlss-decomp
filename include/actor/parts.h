#ifndef GUARD_ACTOR_PARTS_H
#define GUARD_ACTOR_PARTS_H

#include "global.h"

struct Actor;
struct Actor;

/* Attacks of the Malibut (bubbles to jump on or to burst, a ball in a high arc), the Boomerang Bro and the
 * Oucher Glass (one drops something from above, the other lets a spout rise under the hero). */

void malibut_bubble_blow(struct Actor *obj);
void malibut_bubble_fly(struct Actor *obj);
void malibut_toss_throw(struct Actor *obj);
void malibut_ball_fly(struct Actor *shot);
s32 malibut_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void malibut_toss_end(struct Actor *obj);
s32 malibut_bubble_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 malibut_bubble_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void malibut_bubble_recover(struct Actor *obj);
u32 malibut_gesture(struct Actor *obj);
u32 malibut_breathe_in(struct Actor *obj);
u32 malibut_toss(struct Actor *obj);
u32 malibut_bubble_big(struct Actor *obj);
u32 malibut_bubble_small(struct Actor *obj);
void malibut_ball_knocked_away(struct Actor *obj);
void malibut_toss_start(struct Actor *obj);
void malibut_gesture_start(struct Actor *obj);
void malibut_bubble_sink(struct Actor *obj);
void malibut_bubble_burst(struct Actor *obj);
void malibut_bubble_end(struct Actor *obj);
void malibut_bubble_ready(struct Actor *obj);
void malibut_bubble_start(struct Actor *obj);
void malibut_gesture_wait(struct Actor *obj);
void malibut_bubble_breathe_out(struct Actor *obj);
void malibut_breathe_in_end(struct Actor *obj);
void boomerang_bro_throw_show_hero(struct Actor *obj);
void boomerang_bro_throw_release(struct Actor *obj);
void boomerang_loop_start(struct Actor *obj);
void boomerang_loop_fly(struct Actor *obj);
void boomerang_loop_turn(struct Actor *obj);
void boomerang_fly_straight(struct Actor *obj);
void boomerang_fly_out(struct Actor *obj);
void boomerang_turn(struct Actor *obj);
void boomerang_fly_back(struct Actor *obj);
void boomerang_loop_return(struct Actor *obj);
void boomerang_bro_throw_wait(struct Actor *obj);
void boomerang_bro_throw_swing(struct Actor *obj);
u32 boomerang_bro_throw_straight(struct Actor *obj);
u32 boomerang_bro_throw_wide(struct Actor *obj);
void boomerang_bro_throw_catch(struct Actor *obj);
void boomerang_bro_throw_start(struct Actor *obj);
void oucher_glass_drop_raise(struct Actor *obj);
void oucher_glass_drop_release(struct Actor *obj);
void oucher_glass_spout_release(struct Actor *obj);
void glass_spout_rise(struct Actor *obj);
/* Forward declarations for states this file hands to each other before they are defined. */
s32 glass_spout_jumped_low(struct Actor *obj, struct Actor *partner, s32 kind);
void glass_spout_end(struct Actor *obj);
void glass_spout_grow(struct Actor *obj);
s32 glass_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void glass_drop_fall(struct Actor *obj);
void oucher_glass_spout_wait(struct Actor *obj);
void oucher_glass_drop_wait(struct Actor *obj);
s32 oucher_glass_spout(struct Actor *obj);
s32 oucher_glass_drop(struct Actor *obj);
s32 glass_spout_jumped_middle(struct Actor *obj, struct Actor *partner, s32 kind);
void glass_spout_full(struct Actor *obj);
void glass_drop_burst(struct Actor *obj);
void oucher_glass_spout_start(struct Actor *obj);
void oucher_glass_drop_start(struct Actor *obj);
s32 glass_spout_jumped_high(struct Actor *obj, struct Actor *other, s32 kind);
void oucher_glass_spout_raise(struct Actor *obj);

#endif /* GUARD_ACTOR_PARTS_H */
