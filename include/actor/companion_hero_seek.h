#ifndef GUARD_ACTOR_COMPANION_HERO_SEEK_H
#define GUARD_ACTOR_COMPANION_HERO_SEEK_H

#include "global.h"

struct Actor;
struct Actor;

/* Companion that seeks a free hero: pairs with it, its strike and rise animations, and the barrage of
 * shots aimed at the heroes. */

void spawn_two_children(struct Actor *body);
void update_pose_timers(struct Actor *body);
void init_random_timer(struct Actor *body);
void seek_hero(struct Actor *body);
void fall_and_release(struct Actor *body);
void place_at_focus_y(struct Actor *body);
void update_pair_link(struct Actor *body);
void draw_if_visible(struct Actor *body);
void follow_focus_then_pose(struct Actor *body);
void hide_and_reset_slot(struct Actor *body);
void random_timers_init(struct Actor *body);
u32 part_step_start_anim_mode2(struct Actor *body);
void clear_state(struct Actor *body);
void start_anim_mode2(struct Actor *body);
void start_anim_mode3(struct Actor *body);
void start_anim4_fx(struct Actor *body);
void start_anim_by_hero(struct Actor *body);
void start_anim_by_partner(struct Actor *body);
void fx_then_stop(struct Actor *body);
void choose_hero_target(struct Actor *body);
void rise_stop(struct Actor *body);
void wait_child_gone(struct Actor *body);
void spawn_child_anim(struct Actor *body);
void follow_hero_anim(struct Actor *body);
u32 part_step_start_anim_by_hero(struct Actor *body);
void start_anim1(struct Actor *body);
void rise_anim1(struct Actor *body);
void fx_at_partner_a(struct Actor *body);
void fx_at_partner_b(struct Actor *body);
void link_anim3_a(struct Actor *body);
void link_anim3_b(struct Actor *body);
void draw_if_visible_b(struct Actor *body);
void draw_if_visible_c(struct Actor *body);
void start_anim10(struct Actor *body);
void attach_to_heroes(struct Actor *body);
void fx_at_partner_link(struct Actor *body);
void start_anim3_c(struct Actor *body);
void rise_stop_b(struct Actor *body);
void wait_child_idle(struct Actor *body);
u32 part_step_fx_anim8(struct Actor *body);
void draw_if_visible_d(struct Actor *body);
void start_anim1_b(struct Actor *body);
void fx_anim8(struct Actor *body);
void start_anim9(struct Actor *body);
void start_wander_timers(struct Actor *body);
void wander_step(struct Actor *body);
void set_focus_pos_a(struct Actor *body);
void release_fx_a(struct Actor *body);
void set_focus_pos_b(struct Actor *body);
void release_fx_b(struct Actor *body);
void set_focus_pos_c(struct Actor *body);
void fx_only_a(struct Actor *body);
void check_offscreen(struct Actor *body);
void fx_only_b(struct Actor *body);
void check_offscreen_b(struct Actor *body);
void fx_only_c(struct Actor *body);
void free_data_done(struct Actor *body);
u32 part_step_set_anim_0b_mode1(struct Actor *body);
void follow_focus_while_effect(struct Actor *body);
void place_on_focus_a(struct Actor *body);
void place_on_focus_b(struct Actor *body);
void set_anim_0b_mode1(struct Actor *body);
void place_on_focus_c(struct Actor *body);
void anim_0c_fx_at_pos(struct Actor *body);
void remove_when_expired(struct Actor *body);

#endif /* GUARD_ACTOR_COMPANION_HERO_SEEK_H */
