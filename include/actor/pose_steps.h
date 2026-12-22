#ifndef GUARD_ACTOR_POSE_STEPS_H
#define GUARD_ACTOR_POSE_STEPS_H

#include "global.h"

struct Actor;

/* Pose-driven actor states for shots and drifts: contact checks, timers, and spawning of effects and child
 * projectiles. */

void map_obj_place_owner_sprite(struct Actor *obj);
void map_obj_spawn_child(struct Actor *obj);
void pose_steps_obj_pose_active_spawn_child(struct Actor *obj);
void obj_slide_step_then_wrap(struct Actor *obj);
void obj_drift_fast(struct Actor *obj);
void obj_drift_slow(struct Actor *obj);
s32 obj_query_part_settle(struct Actor *obj, struct Actor *other, s32 kind);
s32 obj_query_part_start_motion(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_part_ba_zero_finish(struct Actor *obj);
void obj_advance_x_until_param(struct Actor *obj);
void obj_pose_active_action5_then_spawn(struct Actor *obj);
s32 obj_setup_owner_drift_slow(struct Actor *obj);
s32 obj_setup_owner_target_drift(struct Actor *obj);
void obj_move_and_cull(struct Actor *obj);
void obj_index_zero_reset_x(struct Actor *obj);
void obj_pose_active_callback_clear_link(struct Actor *obj);
void obj_wait_ready_action2_external(struct Actor *obj);
void obj_pose_active_choose_motion(struct Actor *obj);
void obj_pose_active_spawn_child_b(struct Actor *obj);
s32 obj_query_part_place_and_finish(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_place_sprite_1118_and_finish(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_pose_active_action1_timer8(struct Actor *obj);
void obj_index_zero_slot_action4(struct Actor *obj);
void obj_index_zero_slot_action4_b(struct Actor *obj);
void obj_pose_active_aim_part_action3(struct Actor *obj);
void obj_index_zero_setup_action4(struct Actor *obj);
s32 obj_query_link_slot_wait(struct Actor *obj, struct Actor *partner, s32 kind);
s32 pose_steps_obj_wait_mode2(struct Actor *obj);
s32 pose_steps_obj_wait_mode1(struct Actor *obj);
s32 pose_steps_obj_wait_mode0(struct Actor *obj);
void obj_pos_x_dec_then_cull(struct Actor *obj);
void obj_pose_active_action0c_timer8(struct Actor *obj);
void obj_pose_active_action8(struct Actor *obj);
void pose_steps_obj_index_zero_action4(struct Actor *obj);
void obj_pose_active_action5(struct Actor *obj);
void pose_steps_obj_wait_ready_action2_b(struct Actor *obj);
void obj_timer_down_then_idle(struct Actor *obj);
void pose_steps_obj_pose_active_timer_action_d(struct Actor *obj);
void obj_pose_active_timer4_action9(struct Actor *obj);
void obj_pose_active_action0_clear(struct Actor *obj);
void obj_pose_active_action2(struct Actor *obj);
void obj_pose_active_action6_timer1(struct Actor *obj);
void obj_pose_active_timer_action_a(struct Actor *obj);
void obj_pose_active_timer_action7_effect(struct Actor *obj);
void obj_wait_ready_setup_motion(struct Actor *obj);
void obj_arc_step_timer(struct Actor *obj);
void obj_timer_end_build_anim_record(struct Actor *obj);
void obj_timer_expired_set_motion(struct Actor *obj);
void obj_index_zero_set_motion(struct Actor *obj);
void obj_poll_anim_buffer(struct Actor *obj);
void obj_timer_down_action7_then_idle(struct Actor *obj);
s32 obj_offset_row2_step(struct Actor *obj);
s32 obj_offset_row1_step(struct Actor *obj);
s32 obj_choose_random_param_a8(struct Actor *obj);
s32 obj_wait_step_setup_motion(struct Actor *obj);
void obj_index_zero_set_motion_b(struct Actor *obj);
void obj_index_zero_action5_timer2(struct Actor *obj);
void obj_wait_ready_setup_offsets(struct Actor *obj);
s32 obj_lookup_slot_free_heap_then_wait(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_index_zero_action9_then_idle(struct Actor *obj);
void obj_pose_active_action3_place(struct Actor *obj);
void obj_timer_down_action4_then_idle(struct Actor *obj);
void actor_pose_steps(struct Actor *obj);

#endif /* GUARD_ACTOR_POSE_STEPS_H */
