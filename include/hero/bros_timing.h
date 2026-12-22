#ifndef GUARD_HERO_BROS_TIMING_H
#define GUARD_HERO_BROS_TIMING_H

#include "global.h"

struct Actor;

/* Bros move timing and cutscene steps: pair pose start and clear, the A/B press windows, and the step ends
 * that set each pose. */

s32 pair_start_pose_then_place(struct Actor *body);
void hero_pair_place_then_a_clear(struct Actor *body);
void hero_a_step_16_b_idle_alt(struct Actor *body);
void hero_a_active_anims_pair(struct Actor *body);
void hero_a_sprite_place_at_b(struct Actor *body);
void hero_a_step_wait_press(struct Actor *body);
void hero_b_sprite_grow_a_place(struct Actor *body);
void hero_a_step_end_82ec(struct Actor *body);
void hero_pair_finish_b_place_a_action(struct Actor *obj);
void hero_b_ready_a_place_anim(struct Actor *body);
void hero_a_wait_reach_rate(struct Actor *body);
void hero_a_active_place_partner_z(struct Actor *body);
void hero_a_step_reach_input(struct Actor *body);
void hero_a_active_place_partner_aux(struct Actor *body);
void hero_a_timing_window_9804(struct Actor *body);
void hero_pair_finish_b_place_a_action_copy(struct Actor *body);
void hero_b_move_to_partner_pose(struct Actor *body);

#endif /* GUARD_HERO_BROS_TIMING_H */
