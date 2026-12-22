#ifndef GUARD_BATTLE_ACTION_PART_STATES_H
#define GUARD_BATTLE_ACTION_PART_STATES_H

#include "global.h"

struct Actor;

/* State machine of battle action parts: placing, arcs and throws, and their progress waits. */

void start_part_place(struct Actor *obj);
void start_part_place_b(struct Actor *obj);
void action_part_states_spawn_part_child(struct Actor *obj);
void wait_child_then_place(struct Actor *obj);
void start_part_place_list(struct Actor *obj);
void start_part_place_c(struct Actor *obj);
void start_part_offset_effect(struct Actor *obj);
void wait_move_then_place(struct Actor *obj);
s32 action_handler_return_minus1(struct Actor *obj, struct Actor *partner, s32 kind);
s32 link_to_slot(struct Actor *obj, struct Actor *partner, s32 kind);
void wait_move_then_action_8(struct Actor *obj);
void wait_move_then_start_progress(struct Actor *obj);
void wait_move_then_place_base(struct Actor *obj);
void wait_move_then_clear(struct Actor *obj);
void wait_child_then_progress(struct Actor *obj);
void wait_move_then_action_15(struct Actor *obj);
void wait_move_then_place_base_b(struct Actor *obj);
u32 sprite_state_pair_a(struct Actor *obj);
u32 sprite_state_pair_d(struct Actor *obj);
void end_action_clear(struct Actor *obj);
void wait_progress_then_action_11(struct Actor *obj);
void start_progress_30_then_wait(struct Actor *obj);
void start_action_2_then_wait(struct Actor *obj);
void set_step_counter_12(struct Actor *obj);
void start_progress_30_then_wait_b(struct Actor *obj);
void start_action_2_then_wait_b(struct Actor *obj);
void wait_progress_then_action_7(struct Actor *obj);
void start_place_on_part_44(struct Actor *obj);
void count_down_then_action_16(struct Actor *obj);
void wait_progress_then_action_7_b(struct Actor *obj);
void start_place_on_part_44_b(struct Actor *obj);
void wait_move_then_action_4(struct Actor *obj);
void wait_move_then_action_4_b(struct Actor *obj);
void start_move_to_fixed_target(struct Actor *obj);
void arc_step(struct Actor *obj);
void ease_step(struct Actor *obj);
void timed_effect_then_step(struct Actor *obj);
void start_move_to_part(struct Actor *obj);
void linear_step_then_arrive(struct Actor *obj);
void wait_progress_then_return_or_destroy(struct Actor *obj);
s32 link_and_start_action_from_flags(struct Actor *obj, struct Actor *partner, s32 kind);
s32 mark_chain_then_state(struct Actor *obj, struct Actor *partner, s32 kind);
void end_action_clear_b(struct Actor *obj);
u32 sprite_state_pair_b(struct Actor *obj);
u32 sprite_state_pair_e(struct Actor *obj);
void hero_marker_begin(struct Actor *obj);
void countdown_anim_18(struct Actor *obj);
void hero_marker_reset(struct Actor *obj);
void hero_marker_arrive(struct Actor *obj);
void obj_wait_motion_spawn_part(struct Actor *obj);
s32 obj_lookup_link_or_move(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_start_anim11_if_active(struct Actor *obj);
void obj_slide_in_from_left(struct Actor *obj);
void obj_fly_to_scene_target(struct Actor *obj);
void obj_finish_when_idle(struct Actor *obj);

#endif /* GUARD_BATTLE_ACTION_PART_STATES_H */
