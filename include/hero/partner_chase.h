#ifndef GUARD_HERO_PARTNER_CHASE_H
#define GUARD_HERO_PARTNER_CHASE_H

#include "global.h"

struct Actor;
struct HeroBody;
struct PartnerObj;

/* Hero partner chase and item throw: the thrown body flies to its partner, the pose switch, and the item's effect on the target. */

u32 actor_init_linked(struct HeroBody *body);
void pick_random_partner(struct HeroBody *body);
void partner_move_a(struct HeroBody *body);
void move_until_offscreen(struct HeroBody *body);
void partner_wait_after_connect(struct HeroBody *body);
s32 contact_check(struct HeroBody *body, struct HeroBody *other, u32 kind);
u32 partner_link_hook(struct HeroBody *body, struct PartnerObj *a, u32 b);
void visible_action_8(struct HeroBody *body);
void visible_action_9(struct HeroBody *body);
void noop_after_visible_action_9(struct HeroBody *body);
u32 pair_begin(struct HeroBody *body);
void pair_place_targets(struct HeroBody *body);
void hold_roll_handle(struct HeroBody *body);
void move_progress_check(struct HeroBody *body);
void pair_choose_partner(struct HeroBody *body);
void partner_chase_pair_step(struct HeroBody *body);
void partner_step_wait(struct HeroBody *body);
void state_partner_action8(struct HeroBody *body);
void hero_start_move(struct HeroBody *body);
void step_motion_arrive(struct HeroBody *body);
void child_visible_check(struct HeroBody *user);
void pose_switch(struct HeroBody *body);
void child_launch(struct HeroBody *item);
void menu_cursor_follow(struct HeroBody *body);
void pair_partner_swap(struct HeroBody *body);
void pair_children_end(struct Actor *obj);
void child_hold_settle(struct Actor *obj);
void spawn_marker_child(struct Actor *obj);
void land_at_target_height(struct Actor *obj);
void wait_motion_end(struct Actor *obj);
void pair_countdown_spawn(struct Actor *obj);
void release_partner_when_visible(struct Actor *obj);
void motion_done_start_wait(struct Actor *obj);
void wait_countdown_heroes_anim(struct Actor *obj);
void hero_a_anim_when_visible(struct Actor *obj);
void hero_b_anim_and_mode(struct Actor *obj);
void heroes_release_anim_when_visible(struct Actor *obj);

#endif /* GUARD_HERO_PARTNER_CHASE_H */
