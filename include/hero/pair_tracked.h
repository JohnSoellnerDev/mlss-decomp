#ifndef GUARD_HERO_PAIR_TRACKED_H
#define GUARD_HERO_PAIR_TRACKED_H

#include "global.h"

struct HeroBody;

/* Cutscene-style tracked pair: both heroes are placed at the focus object and hero B's child chain is linked. */

u32 hero_pair_start_with_pose(struct HeroBody *body);
void hero_pair_place_both_tracked(struct HeroBody *body);
void hero_b_step16_when_a_free(struct HeroBody *body);
void hero_b_spawn_child_chain(struct HeroBody *body);
void hero_b_step_window_d3c38(struct HeroBody *body);
void hero_pair_anim_place_b_at_partner(struct HeroBody *body);
void hero_b_link_partner_step16(struct HeroBody *body);
void hero_pair_place_both_finish_adv(struct HeroBody *body);
void hero_b_child_align_finish(struct HeroBody *body);
void hero_b_place_at_a_height(struct HeroBody *body);
void hero_b_step_keys_d4a18(struct HeroBody *body);
void hero_b_window_d5114(struct HeroBody *body);
void hero_b_link_partner_after_a(struct HeroBody *owner);
void hero_b_place_at_target_h(struct HeroBody *body);
void hero_pair_place_both_finish_step(struct HeroBody *body);
void hero_b_fx_place_tracked(struct HeroBody *owner);
void hero_pair_b_window_5f5c(struct HeroBody *owner);
void hero_b_link_ready_objs(struct HeroBody *owner);
void hero_pair_place_both_finish_adv_alt(struct HeroBody *body);
void hero_b_remove_child_fx(struct HeroBody *body);
void hero_b_start_step_14th(struct HeroBody *body);
void hero_b_link_list_objs(struct HeroBody *body);
void hero_b_active_anim_place(struct HeroBody *body);
void hero_pair_active_place_both(struct HeroBody *body);

#endif /* GUARD_HERO_PAIR_TRACKED_H */
