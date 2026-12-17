#ifndef GUARD_HERO_BROS_TIMING_H
#define GUARD_HERO_BROS_TIMING_H

#include "global.h"

struct HeroBody;

/* Bros move timing and cutscene steps: pair pose start and clear, the A/B press windows, and the step ends that set each pose. */

s32 pair_start_pose_then_place(struct HeroBody *body);
void hero_pair_place_then_a_clear(struct HeroBody *body);
void hero_a_step_16_b_idle_alt(struct HeroBody *body);
void hero_a_active_anims_pair(struct HeroBody *body);
void hero_a_sprite_place_at_b(struct HeroBody *body);
void hero_a_step_wait_press(struct HeroBody *body);
void hero_b_sprite_grow_a_place(struct HeroBody *body);
void hero_a_step_end_82ec(struct HeroBody *body);
void hero_pair_finish_b_place_a_action(void);
void hero_b_ready_a_place_anim(struct HeroBody *body);
void hero_a_wait_reach_rate(struct HeroBody *body);
void hero_a_active_place_partner_z(struct HeroBody *body);
void hero_a_step_reach_input(struct HeroBody *body);
void hero_a_active_place_partner_aux(struct HeroBody *body);
void hero_a_timing_window_9804(struct HeroBody *body);
void hero_pair_finish_b_place_a_action_copy(struct HeroBody *body);
void hero_b_move_to_partner_pose(struct HeroBody *body);

#endif /* GUARD_HERO_BROS_TIMING_H */
