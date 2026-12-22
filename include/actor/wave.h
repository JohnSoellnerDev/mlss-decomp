#ifndef GUARD_ACTOR_WAVE_H
#define GUARD_ACTOR_WAVE_H

#include "global.h"

struct Actor;

/* Wave actors: arc throws and spawn sequences, leftward and rightward waves, random launches and the
 * wave's cleanup. */

void obj_spawn_child_arc(struct Actor *obj);
void obj_arc_step_clamped(struct Actor *obj);
void obj_countdown_place_and_setup(struct Actor *obj);
void obj_spawn_child_from_table(struct Actor *obj);
void obj_spawn_child_seq(struct Actor *obj);
void obj_arc_to_base_sprite(struct Actor *obj);
void obj_link_then_finish(struct Actor *obj);
void obj_start_wave_left(struct Actor *obj);
void obj_wave_left(struct Actor *obj);
void obj_wave_left_to_target(struct Actor *obj);
void obj_wave_rise_stop(struct Actor *obj);
void obj_wave_right(struct Actor *obj);
void obj_wave_fall_stop(struct Actor *obj);
void obj_land_random_target(struct Actor *obj);
void obj_timer_release(struct Actor *obj);
void obj_timer_to_move(struct Actor *obj);
void obj_launch_to_target(struct Actor *obj);
void obj_move_by_path(struct Actor *obj);
void wave_obj_timer_spawn_effect(struct Actor *obj);
void obj_count_down_exit(struct Actor *obj);
void random_launch_step(struct Actor *obj);
void obj_counter_next_target(struct Actor *obj);
void obj_move_by_velocity_b(struct Actor *obj);
s32 wave_obj_dispatch_by_mode(struct Actor *item, struct Actor *unit, s32 kind);
void obj_index_wait_end(struct Actor *obj);
void obj_pose_action_27(struct Actor *obj);
s32 obj_lookup_part_move(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_notify_and_show(struct Actor *obj, struct Actor *other, s32 kind);
void obj_idle_when_index_zero(struct Actor *obj);
void obj_index_zero_count(struct Actor *obj);
void obj_setup_motion_slot(struct Actor *obj);
void obj_random_pick_start(struct Actor *obj);
s32 obj_lookup_part_setup(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_setup_wait_target(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_timer_end_idle(struct Actor *obj);
void obj_index_action_18(struct Actor *obj);
void obj_fall_to_ground(struct Actor *obj);
u32 obj_step_motion_start_23(struct Actor *obj);
u32 obj_counter_init_5(struct Actor *obj);
u32 obj_step_motion_start_15(struct Actor *obj);
void obj_setup_part_motion(struct Actor *obj);
s32 obj_lookup_slot_start(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_link_owner_go(struct Actor *obj, struct Actor *partner, s32 kind);
u32 obj_step_action5_notify46(struct Actor *obj);
u32 obj_slot_check_start(struct Actor *obj);
void obj_timer_then_table_step(struct Actor *obj);
void obj_timer_to_f870(struct Actor *obj);
void obj_table_step(struct Actor *obj);
void obj_load_table_entry(struct Actor *obj);
void obj_timer_table_next(struct Actor *obj);
void obj_pose_action_5(struct Actor *obj);
void obj_timer_finish(struct Actor *obj);
void obj_pose_idle(struct Actor *obj);
u32 actor_wave_sequence_step(struct Actor *obj);
u32 obj_slot_check_b(struct Actor *obj);
u32 obj_random_offsets(struct Actor *obj);
void obj_pose_action_2b(struct Actor *obj);
void obj_motion_start_23(struct Actor *obj);
void obj_index_action_1c(struct Actor *obj);
void obj_pose_idle_b(struct Actor *obj);
void actor_wave_steps(struct Actor *obj);
void obj_motion_start_15(struct Actor *obj);
void obj_motion_start_prep(struct Actor *obj);
void obj_action5_notify46(struct Actor *obj);
void obj_gravity_bounce(struct Actor *obj);
void obj_pose_action_6_finish(struct Actor *obj);
void obj_motion_start_2(struct Actor *obj);
void obj_action5_next(struct Actor *obj);
void obj_pose_idle_c(struct Actor *obj);
void obj_motion_start_24(struct Actor *obj);
void begin_anim_1d_when_active(struct Actor *obj);
void start_anim_16_when_idle(struct Actor *obj);
s32 query_or_arm_wait(struct Actor *obj, struct Actor *partner, s32 kind);
s32 arm_wait(struct Actor *obj, struct Actor *partner, s32 kind);
void release_part_when_idle(struct Actor *obj);
void place_sprite_at_base(struct Actor *obj);
void anim7_then_idle(struct Actor *obj);
void arm_slot_then_anim3(struct Actor *obj);
void anim25_when_idle(struct Actor *obj);
void wait_slot_then_place(struct Actor *obj);
s32 obj_cb_link_or_wait(struct Actor *obj, struct Actor *partner, s32 kind);
s32 finish_owner_pose(struct Actor *obj, struct Actor *partner, s32 kind);
void timer_then_anim7(struct Actor *obj);
void actor_speed_move_idle(struct Actor *obj);
void timer_then_release_part(struct Actor *obj);

#endif /* GUARD_ACTOR_WAVE_H */
