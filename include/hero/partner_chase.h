#ifndef GUARD_HERO_PARTNER_CHASE_H
#define GUARD_HERO_PARTNER_CHASE_H

#include "global.h"

struct Actor;

/* Hero partner chase and item throw: the thrown body flies to its partner, the pose switch, and the item's
 * effect on the target. */

u32 actor_init_linked(struct Actor *self);
void pick_random_partner(struct Actor *self);
void partner_move_a(struct Actor *self);
void move_until_offscreen(struct Actor *self);
void partner_wait_after_connect(struct Actor *self);
s32 contact_check(struct Actor *body, struct Actor *other, s32 kind);
s32 partner_link_hook(struct Actor *body, struct Actor *partner, s32 kind);
void visible_action_8(struct Actor *self);
void visible_action_9(struct Actor *self);
void noop_after_visible_action_9(struct Actor *self);
u32 pair_begin(struct Actor *self);
void pair_place_targets(struct Actor *self);
void hold_roll_handle(struct Actor *self);
void move_progress_check(struct Actor *self);
void pair_choose_partner(struct Actor *self);
void partner_chase_pair_step(struct Actor *self);
void partner_step_wait(struct Actor *self);
void state_partner_action8(struct Actor *self);
void hero_start_move(struct Actor *self);
void step_motion_arrive(struct Actor *self);
void child_visible_check(struct Actor *user);
void pose_switch(struct Actor *self);
void child_launch(struct Actor *item);
void menu_cursor_follow(struct Actor *self);
void pair_partner_swap(struct Actor *self);
void pair_children_end(struct Actor *self);
void child_hold_settle(struct Actor *self);
void spawn_marker_child(struct Actor *self);
void land_at_target_height(struct Actor *self);
void wait_motion_end(struct Actor *self);
void pair_countdown_spawn(struct Actor *self);
void release_partner_when_visible(struct Actor *self);
void motion_done_start_wait(struct Actor *self);
void wait_countdown_heroes_anim(struct Actor *self);
void hero_a_anim_when_visible(struct Actor *self);
void hero_b_anim_and_mode(struct Actor *self);
void heroes_release_anim_when_visible(struct Actor *self);

#endif /* GUARD_HERO_PARTNER_CHASE_H */
