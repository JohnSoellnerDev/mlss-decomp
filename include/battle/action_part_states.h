#ifndef GUARD_BATTLE_ACTION_PART_STATES_H
#define GUARD_BATTLE_ACTION_PART_STATES_H

#include "global.h"

struct ActionObj;
struct Actor;

/* State machine of battle action parts: placing, arcs and throws, and their progress waits. */

void start_part_place(struct ActionObj *obj);
void start_part_place_b(struct ActionObj *obj);
void action_part_states_spawn_part_child(struct ActionObj *obj);
void wait_child_then_place(struct ActionObj *obj);
void start_part_place_list(struct ActionObj *obj);
void start_part_place_c(struct ActionObj *obj);
void start_part_offset_effect(struct ActionObj *obj);
void wait_move_then_place(struct ActionObj *obj);
u32 action_handler_return_minus1(void);
s32 link_to_slot(struct ActionObj *obj);
void wait_move_then_action_8(struct ActionObj *obj);
void wait_move_then_start_progress(struct ActionObj *obj);
void wait_move_then_place_base(struct ActionObj *obj);
void wait_move_then_clear(struct ActionObj *obj);
void wait_child_then_progress(struct ActionObj *obj);
void wait_move_then_action_15(struct ActionObj *obj);
void wait_move_then_place_base_b(struct ActionObj *obj);
u32 sprite_state_pair_a(struct ActionObj *obj);
u32 sprite_state_pair_d(struct ActionObj *obj);
void end_action_clear(struct ActionObj *obj);
void wait_progress_then_action_11(struct ActionObj *obj);
void start_progress_30_then_wait(struct ActionObj *obj);
void start_action_2_then_wait(struct ActionObj *obj);
void set_step_counter_12(struct ActionObj *obj);
void start_progress_30_then_wait_b(struct ActionObj *obj);
void start_action_2_then_wait_b(struct ActionObj *obj);
void wait_progress_then_action_7(struct ActionObj *obj);
void start_place_on_part_44(struct ActionObj *obj);
void count_down_then_action_16(struct ActionObj *obj);
void wait_progress_then_action_7_b(struct ActionObj *obj);
void start_place_on_part_44_b(struct ActionObj *obj);
void wait_move_then_action_4(struct ActionObj *obj);
void wait_move_then_action_4_b(struct ActionObj *obj);
void start_move_to_fixed_target(struct ActionObj *obj);
void arc_step(struct ActionObj *obj);
void ease_step(struct ActionObj *obj);
void timed_effect_then_step(struct ActionObj *obj);
void start_move_to_part(struct ActionObj *obj);
void linear_step_then_arrive(struct ActionObj *obj);
void wait_progress_then_return_or_destroy(struct ActionObj *obj);
u32 link_and_start_action_from_flags(struct ActionObj *link);
u32 mark_chain_then_state(struct ActionObj *obj);
void end_action_clear_b(struct ActionObj *obj);
u32 sprite_state_pair_b(struct ActionObj *obj);
u32 sprite_state_pair_e(struct ActionObj *obj);
void hero_marker_begin(struct ActionObj *obj);
void countdown_anim_18(struct ActionObj *obj);
void hero_marker_reset(struct ActionObj *obj);
void hero_marker_arrive(struct ActionObj *obj);
void obj_wait_motion_spawn_part(struct ActionObj *obj);
u32 obj_lookup_link_or_move(struct ActionObj *obj, struct Actor *b);
void obj_start_anim11_if_active(struct ActionObj *obj);
void obj_slide_in_from_left(struct ActionObj *obj);
void obj_fly_to_scene_target(struct ActionObj *obj);
void obj_finish_when_idle(struct ActionObj *obj);

#endif /* GUARD_BATTLE_ACTION_PART_STATES_H */
