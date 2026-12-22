#ifndef GUARD_HERO_PAIR_TRACKED_H
#define GUARD_HERO_PAIR_TRACKED_H

#include "global.h"

struct Actor;

/* Cutscene-style tracked pair: both heroes are placed at the focus object and hero B's child chain is
 * linked. */

u32 hero_pair_start_with_pose(struct Actor *body);
void hero_pair_place_both_tracked(struct Actor *body);
void hero_b_step16_when_a_free(struct Actor *body);
void hero_b_spawn_child_chain(struct Actor *body);
void hero_b_step_window_d3c38(struct Actor *body);
void hero_pair_anim_place_b_at_partner(struct Actor *body);
void hero_b_link_partner_step16(struct Actor *body);
void hero_pair_place_both_finish_adv(struct Actor *body);
void hero_b_child_align_finish(struct Actor *body);
void hero_b_place_at_a_height(struct Actor *body);
void hero_b_step_keys_d4a18(struct Actor *body);
void hero_b_window_d5114(struct Actor *body);
void hero_b_link_partner_after_a(struct Actor *owner);
void hero_b_place_at_target_h(struct Actor *body);
void hero_pair_place_both_finish_step(struct Actor *body);
void hero_b_fx_place_tracked(struct Actor *owner);
void hero_pair_b_window_5f5c(struct Actor *owner);
void hero_b_link_ready_objs(struct Actor *owner);
void hero_pair_place_both_finish_adv_alt(struct Actor *body);
void hero_b_remove_child_fx(struct Actor *body);
void hero_b_start_step_14th(struct Actor *body);
void hero_b_link_list_objs(struct Actor *body);
void hero_b_active_anim_place(struct Actor *body);
void hero_pair_active_place_both(struct Actor *body);

#endif /* GUARD_HERO_PAIR_TRACKED_H */
