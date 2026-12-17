#ifndef GUARD_ACTOR_WAVE_H
#define GUARD_ACTOR_WAVE_H

#include "global.h"

struct Actor;
struct ActorObj;
struct WaveObj;

/* Wave actors: arc throws and spawn sequences, leftward and rightward waves, random launches and the wave's cleanup. */

void obj_spawn_child_arc(struct ActorObj *obj);
void obj_arc_step_clamped(struct ActorObj *obj);
void obj_countdown_place_and_setup(struct ActorObj *obj);
void obj_spawn_child_from_table(struct ActorObj *obj);
void obj_spawn_child_seq(struct ActorObj *obj);
void obj_arc_to_base_sprite(struct ActorObj *obj);
void obj_link_then_finish(struct ActorObj *obj);
void obj_start_wave_left(struct ActorObj *obj);
void obj_wave_left(struct ActorObj *obj);
void obj_wave_left_to_target(struct ActorObj *obj);
void obj_wave_rise_stop(struct ActorObj *obj);
void obj_wave_right(struct ActorObj *obj);
void obj_wave_fall_stop(struct ActorObj *obj);
void obj_land_random_target(struct ActorObj *obj);
void obj_timer_release(struct ActorObj *obj);
void obj_timer_to_move(struct ActorObj *obj);
void obj_launch_to_target(struct ActorObj *obj);
void obj_move_by_path(struct ActorObj *obj);
void wave_obj_timer_spawn_effect(struct ActorObj *obj);
void obj_count_down_exit(struct ActorObj *obj);
void random_launch_step(struct ActorObj *obj);
void obj_counter_next_target(struct WaveObj *obj);
void obj_move_by_velocity_b(struct WaveObj *obj);
s32 wave_obj_dispatch_by_mode(struct WaveObj *item, struct WaveObj *unit);
void obj_index_wait_end(struct WaveObj *obj);
void obj_pose_action_27(struct WaveObj *obj);
u32 obj_lookup_part_move(struct WaveObj *obj);
u32 obj_notify_and_show(struct WaveObj *obj, struct WaveObj *other);
void obj_idle_when_index_zero(struct WaveObj *obj);
void obj_index_zero_count(struct WaveObj *obj);
void obj_setup_motion_slot(struct WaveObj *obj);
void obj_random_pick_start(struct WaveObj *obj);
u32 obj_lookup_part_setup(struct WaveObj *obj);
u32 obj_setup_wait_target(struct WaveObj *obj, struct WaveObj *partner);
void obj_timer_end_idle(struct WaveObj *obj);
void obj_index_action_18(struct WaveObj *obj);
void obj_fall_to_ground(struct WaveObj *obj);
u32 unknown_part_steps_08070fbc(struct WaveObj *obj);
u32 obj_counter_init_5(struct WaveObj *obj);
u32 unknown_part_steps_08070fe8(struct WaveObj *obj);
void obj_setup_part_motion(struct WaveObj *obj);
u32 obj_lookup_slot_start(struct WaveObj *obj);
u32 obj_link_owner_go(struct WaveObj *obj);
u32 unknown_part_steps_080710e8(struct WaveObj *obj);
u32 obj_slot_check_start(struct WaveObj *obj);
void obj_timer_then_table_step(struct WaveObj *obj);
void obj_timer_to_f870(struct WaveObj *obj);
void obj_table_step(struct WaveObj *obj);
void obj_load_table_entry(struct WaveObj *obj);
void obj_timer_table_next(struct WaveObj *obj);
void obj_pose_action_5(struct WaveObj *obj);
void obj_timer_finish(struct WaveObj *obj);
void obj_pose_idle(struct WaveObj *obj);
u32 actor_wave_sequence_step(struct WaveObj *obj);
u32 obj_slot_check_b(struct WaveObj *obj);
u32 obj_random_offsets(struct WaveObj *obj);
void obj_pose_action_2b(struct WaveObj *obj);
void obj_motion_start_23(struct WaveObj *obj);
void obj_index_action_1c(struct WaveObj *obj);
void obj_pose_idle_b(struct WaveObj *obj);
void actor_wave_steps(struct WaveObj *obj);
void obj_motion_start_15(struct WaveObj *obj);
void obj_motion_start_prep(struct WaveObj *obj);
void obj_action5_notify46(struct WaveObj *obj);
void obj_gravity_bounce(struct WaveObj *obj);
void obj_pose_action_6_finish(struct WaveObj *obj);
void obj_motion_start_2(struct WaveObj *obj);
void obj_action5_next(struct WaveObj *obj);
void obj_pose_idle_c(struct WaveObj *obj);
void obj_motion_start_24(struct WaveObj *obj);
void begin_anim_1d_when_active(struct WaveObj *obj);
void start_anim_16_when_idle(struct WaveObj *obj);
u32 query_or_arm_wait(struct WaveObj *obj);
u32 arm_wait(struct WaveObj *obj);
void release_part_when_idle(struct WaveObj *obj);
void place_sprite_at_base(struct WaveObj *obj);
void anim7_then_idle(struct WaveObj *obj);
void arm_slot_then_anim3(struct WaveObj *obj);
void anim25_when_idle(struct WaveObj *obj);
void wait_slot_then_place(struct WaveObj *obj);
u32 obj_cb_link_or_wait(struct WaveObj *obj, struct Actor *b);
u32 finish_owner_pose(struct WaveObj *obj);
void timer_then_anim7(struct WaveObj *obj);
void actor_speed_move_idle(struct WaveObj *obj);
void timer_then_release_part(struct WaveObj *obj);

#endif /* GUARD_ACTOR_WAVE_H */
