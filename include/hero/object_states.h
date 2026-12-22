#ifndef GUARD_HERO_OBJECT_STATES_H
#define GUARD_HERO_OBJECT_STATES_H

#include "global.h"

struct Actor;
struct Actor;

/* Hero B's object-link states: the timed partner place, the walk back home, and its hits and knock-backs
 * on linked objects. */

void hero_a_mode_place_finish(struct Actor *self);
void hero_b_start_step32_then_next(struct Actor *self);
void hero_b_step_window_d72e4(struct Actor *self);
void hero_b_active_place_at_partner(struct Actor *self);
void hero_b_link_partner_child_fx(struct Actor *self);
void hero_b_sprite_active_start_step16(struct Actor *self);
void hero_pair_active_place_a_finish(struct Actor *self);
void hero_pair_spawn_fx_anim_next(struct Actor *self);
void hero_b_sprite_idle_start_step10(struct Actor *self);
void hero_b_active_partner_anim_place(struct Actor *self);
void hero_b_step_d8164(struct Actor *self);
void hero_b_partner_place_height(struct Actor *self);
void hero_b_follow_child_pos_then_next(struct Actor *self);
void hero_pair_active_finish_both(struct Actor *self);
void hero_b_link_a(struct Actor *self);
void hero_b_unlink_a(struct Actor *self);
void hero_b_active_a(struct Actor *self);
void hero_b_flagged_a(struct Actor *self);
void heroes_step(struct Actor *self);
void hero_b_link_b(struct Actor *target);
void obj_stop_a(struct Actor *self);
void obj_stop_b(struct Actor *self);

#endif /* GUARD_HERO_OBJECT_STATES_H */
