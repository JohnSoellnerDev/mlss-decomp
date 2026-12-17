#ifndef GUARD_ACTOR_COMPANION_HERO_SEEK_H
#define GUARD_ACTOR_COMPANION_HERO_SEEK_H

#include "global.h"

struct ActorBody;
struct HeroBody;

/* Companion that seeks a free hero: pairs with it, its strike and rise animations, and the barrage of shots aimed at the heroes. */

void spawn_two_children(struct HeroBody *body);
void update_pose_timers(struct HeroBody *body);
void init_random_timer(struct HeroBody *body);
void seek_hero(struct HeroBody *body);
void fall_and_release(struct HeroBody *body);
void place_at_focus_y(struct HeroBody *body);
void update_pair_link(struct HeroBody *body);
void draw_if_visible(struct HeroBody *body);
void follow_focus_then_pose(struct HeroBody *body);
void hide_and_reset_slot(struct HeroBody *body);
void random_timers_init(struct HeroBody *body);
u32 part_step_start_anim_mode2(struct HeroBody *body);
void clear_state(struct HeroBody *body);
void start_anim_mode2(struct HeroBody *body);
void start_anim_mode3(struct HeroBody *body);
void start_anim4_fx(struct HeroBody *body);
void start_anim_by_hero(struct HeroBody *body);
void start_anim_by_partner(struct HeroBody *body);
void fx_then_stop(struct HeroBody *body);
void choose_hero_target(struct HeroBody *body);
void rise_stop(struct HeroBody *body);
void wait_child_gone(struct HeroBody *body);
void spawn_child_anim(struct ActorBody *body);
void follow_hero_anim(struct ActorBody *body);
u32 part_step_start_anim_by_hero(struct ActorBody *body);
void start_anim1(struct ActorBody *body);
void rise_anim1(struct ActorBody *body);
void fx_at_partner_a(struct ActorBody *body);
void fx_at_partner_b(struct ActorBody *body);
void link_anim3_a(struct ActorBody *body);
void link_anim3_b(struct ActorBody *body);
void draw_if_visible_b(struct ActorBody *body);
void draw_if_visible_c(struct ActorBody *body);
void start_anim10(struct ActorBody *body);
void attach_to_heroes(struct ActorBody *body);
void fx_at_partner_link(struct ActorBody *body);
void start_anim3_c(struct ActorBody *body);
void rise_stop_b(struct ActorBody *body);
void wait_child_idle(struct ActorBody *body);
u32 part_step_fx_anim8(struct ActorBody *body);
void draw_if_visible_d(struct ActorBody *body);
void start_anim1_b(struct ActorBody *body);
void fx_anim8(struct ActorBody *body);
void start_anim9(struct ActorBody *body);
void start_wander_timers(struct ActorBody *body);
void wander_step(struct ActorBody *body);
void set_focus_pos_a(struct ActorBody *body);
void release_fx_a(struct ActorBody *body);
void set_focus_pos_b(struct ActorBody *body);
void release_fx_b(struct ActorBody *body);
void set_focus_pos_c(struct ActorBody *body);
void fx_only_a(struct ActorBody *body);
void check_offscreen(struct ActorBody *body);
void fx_only_b(struct ActorBody *body);
void check_offscreen_b(struct ActorBody *body);
void fx_only_c(struct ActorBody *body);
void free_data_done(struct ActorBody *body);
u32 part_step_set_anim_0b_mode1(struct ActorBody *body);
void follow_focus_while_effect(struct ActorBody *body);
void place_on_focus_a(struct ActorBody *body);
void place_on_focus_b(struct ActorBody *body);
void set_anim_0b_mode1(struct ActorBody *body);
void place_on_focus_c(struct ActorBody *body);
void anim_0c_fx_at_pos(struct ActorBody *body);
void remove_when_expired(struct ActorBody *body);

#endif /* GUARD_ACTOR_COMPANION_HERO_SEEK_H */
