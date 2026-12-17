#ifndef GUARD_ACTOR_POSE_STEPS_H
#define GUARD_ACTOR_POSE_STEPS_H

#include "global.h"

struct Actor;
struct ActorObj;
struct PartnerObj;

/* Pose-driven actor states for shots and drifts: contact checks, timers, and spawning of effects and child projectiles. */

void map_obj_place_owner_sprite(struct ActorObj *obj);
void map_obj_spawn_child(struct ActorObj *obj);
void pose_steps_obj_pose_active_spawn_child(struct ActorObj *obj);
void obj_slide_step_then_wrap(struct ActorObj *obj);
void obj_drift_fast(struct ActorObj *obj);
void obj_drift_slow(struct ActorObj *obj);
s32 obj_query_part_settle(struct ActorObj *obj, struct Actor *other, u32 kind);
s32 obj_query_part_start_motion(struct ActorObj *obj);
void obj_part_ba_zero_finish(struct ActorObj *obj);
void obj_advance_x_until_param(struct ActorObj *obj);
void obj_pose_active_action5_then_spawn(struct ActorObj *obj);
s32 unknown_part_steps_08060620(struct ActorObj *obj);
s32 obj_setup_owner_target_drift(struct ActorObj *obj);
void obj_move_and_cull(struct ActorObj *obj);
void obj_index_zero_reset_x(struct ActorObj *obj);
void obj_pose_active_callback_clear_link(struct ActorObj *obj);
void obj_wait_ready_action2_external(struct ActorObj *obj);
void obj_pose_active_choose_motion(struct ActorObj *obj);
void obj_pose_active_spawn_child_b(struct ActorObj *obj);
s32 obj_query_part_place_and_finish(struct ActorObj *obj);
s32 obj_place_sprite_1118_and_finish(struct ActorObj *obj, struct PartnerObj *partner);
void obj_pose_active_action1_timer8(struct ActorObj *obj);
void obj_index_zero_slot_action4(struct ActorObj *obj);
void obj_index_zero_slot_action4_b(struct ActorObj *obj);
void obj_pose_active_aim_part_action3(struct ActorObj *obj);
void obj_index_zero_setup_action4(struct ActorObj *obj);
s32 obj_query_link_slot_wait(struct ActorObj *obj);
s32 unknown_part_steps_08060bd8(struct ActorObj *obj);
s32 pose_steps_obj_wait_mode1(struct ActorObj *obj);
s32 pose_steps_obj_wait_mode0(struct ActorObj *obj);
void obj_pos_x_dec_then_cull(struct ActorObj *obj);
void obj_pose_active_action0c_timer8(struct ActorObj *obj);
void obj_pose_active_action8(struct ActorObj *obj);
void pose_steps_obj_index_zero_action4(struct ActorObj *obj);
void obj_pose_active_action5(struct ActorObj *obj);
void pose_steps_obj_wait_ready_action2_b(struct ActorObj *obj);
void obj_timer_down_then_idle(struct ActorObj *obj);
void pose_steps_obj_pose_active_timer_action_d(struct ActorObj *obj);
void obj_pose_active_timer4_action9(struct ActorObj *obj);
void obj_pose_active_action0_clear(struct ActorObj *obj);
void obj_pose_active_action2(struct ActorObj *obj);
void obj_pose_active_action6_timer1(struct ActorObj *obj);
void obj_pose_active_timer_action_a(struct ActorObj *obj);
void obj_pose_active_timer_action7_effect(struct ActorObj *obj);
void obj_wait_ready_setup_motion(struct ActorObj *obj);
void obj_arc_step_timer(struct ActorObj *obj);
void obj_timer_end_build_anim_record(struct ActorObj *obj);
void obj_timer_expired_set_motion(struct ActorObj *obj);
void obj_index_zero_set_motion(struct ActorObj *obj);
void obj_poll_anim_buffer(struct ActorObj *obj);
void obj_timer_down_action7_then_idle(struct ActorObj *obj);
s32 unknown_code_08061424(struct ActorObj *obj);
s32 sub_08061438(struct ActorObj *obj);
s32 obj_choose_random_param_a8(struct ActorObj *obj);
s32 unknown_part_steps_08061474(struct ActorObj *obj);
void obj_index_zero_set_motion_b(struct ActorObj *obj);
void obj_index_zero_action5_timer2(struct ActorObj *obj);
void obj_wait_ready_setup_offsets(struct ActorObj *obj);
s32 obj_lookup_slot_free_heap_then_wait(struct ActorObj *obj, struct Actor *partner);
void obj_index_zero_action9_then_idle(struct ActorObj *obj);
void obj_pose_active_action3_place(struct ActorObj *obj);
void obj_timer_down_action4_then_idle(struct ActorObj *obj);
void actor_pose_steps(struct ActorObj *obj);

#endif /* GUARD_ACTOR_POSE_STEPS_H */
