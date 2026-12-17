#ifndef GUARD_ACTOR_ACTOR_TRAVEL_H
#define GUARD_ACTOR_ACTOR_TRAVEL_H

#include "global.h"

struct Actor;
struct ActorObj;

/* Traveller and walker actors that walk home from their owner, the shot children they spawn, and their timed wait-and-act sequences. */

void spawn_child_405a(struct ActorObj *obj);
void finish_child_and_move(struct ActorObj *obj);
void spawn_child_4059(struct ActorObj *obj);
void spawn_child_4059_b(struct ActorObj *obj);
void release_then_move(struct ActorObj *obj);
void spawn_child_4068_sprite(struct Actor *obj);
void spawn_child_4068_sprite_b(struct Actor *obj);
void spawn_child_4068_sprite_c(struct Actor *obj);
void spawn_child_4068_sprite_d(struct Actor *obj);
s32 travel_aim_at_target(struct Actor *obj);
void wait_then_spawn_traveler(struct Actor *obj);
void travel_then_spawn_home(struct Actor *obj);
void settle_aim_then_finish(struct Actor *obj);
void wait_then_spawn_walker(struct Actor *obj);
void walk_then_spawn_home(struct Actor *obj);
void settle_aim_then_remove(struct Actor *obj);
void wait_then_start_motion(struct Actor *obj);
void set_action_by_mode(struct Actor *obj);
void spawn_part_by_mode(struct Actor *obj);
void part_jump_setup(struct Actor *obj);
void jump_arc_step(struct Actor *obj);
void part_landing_step(struct Actor *obj);
void pose_update_if_visible_a(struct Actor *obj);
void wait_then_set_action(struct Actor *obj);
s32 part_step_wait_mode_3(struct Actor *obj);
s32 part_step_wait_mode_2(struct Actor *obj);
s32 part_step_wait_mode_1(struct Actor *obj);
s32 part_step_wait_mode_0(struct Actor *obj);
void sub_0808C7C8(struct Actor *obj);
void start_action5_if_idle(struct Actor *obj);
s32 part_step_arm_timed_motion_art2_v12(struct Actor *obj);
void wait_then_remove_part(struct Actor *obj);
void arrive_when_timer_done(struct Actor *obj);
s32 part_step_arm_slot_motions(struct Actor *obj);
void pose_update_if_visible_b(struct Actor *obj);
s32 enter_arm_timed_motion_art6_v5(struct Actor *obj);
void pose_update_if_visible_c(struct Actor *obj);
s32 enter_arm_timed_motion_art2_v5(struct Actor *obj);
void pose_update_if_visible_d(struct Actor *obj);
s32 enter_arm_timed_motion_art6_v5_b(struct Actor *obj);
void pose_update_if_visible_e(struct Actor *obj);
s32 enter_arm_timed_motion_art2_v5_b(struct Actor *obj);
void place_effect_and_remove(struct Actor *shot);
s32 part_step_move_to_owner_base_3000(struct Actor *obj);
void pose_update_if_visible_f(struct Actor *obj);
s32 enter_arm_timed_motion_art7_v3(struct Actor *obj);
void pose_update_if_visible_g(struct Actor *obj);
s32 enter_arm_timed_motion_art2_v3(struct Actor *obj);
void remove_if_no_index(struct Actor *obj);
void turn_and_arrive(struct Actor *obj);
void await_child_pose(struct Actor *obj);
s32 part_step_start_move_to_owner(struct Actor *obj);
void arm_wait_by_mode(struct Actor *obj, u32 defaultTimer);
void clear_record_b4(struct Actor *obj);
void on_arrive_if_posed_b(struct Actor *obj);
void arm_timed_motion_art2_v12(struct Actor *obj);
void arm_slot_motions(struct Actor *obj);
void arm_timed_motion_art6_v5(struct Actor *obj);
void arm_timed_motion_art2_v5(struct Actor *obj);
void arm_timed_motion_art6_v5_b(struct Actor *obj);
void arm_timed_motion_art2_v5_b(struct Actor *obj);
void reset_index_and_act2(struct Actor *obj);
void move_to_owner_base_3000(struct Actor *obj);
void arm_timed_motion_art7_v3(struct Actor *obj);
void arm_timed_motion_art2_v3(struct Actor *obj);
void finish_if_posed(struct Actor *obj);
void wait_release_child(struct Actor *obj);
void start_move_to_owner(struct Actor *obj);
void state_advance_pos_by_vel(struct Actor *obj);
void begin_wait_act7(struct Actor *obj);
void begin_wait_act3(struct Actor *obj);
void begin_wait_act7_b(struct Actor *obj);
void begin_wait_act3_b(struct Actor *obj);
void begin_motion_wait_a(struct Actor *obj);
void begin_wait_act8(struct Actor *obj);
void begin_wait_act3_c(struct Actor *obj);
void begin_motion_wait_b(struct Actor *obj);
void wait_then_act8(struct Actor *obj);
void wait_then_act4(struct Actor *obj);
void wait_then_act8_b(struct Actor *obj);
void wait_then_act4_b(struct Actor *obj);
void start_move_to_owner_b(struct Actor *obj);
void wait_then_act9(struct Actor *obj);
void wait_then_act5(struct Actor *obj);
void begin_wait_act4(struct Actor *obj);
void wait_then_act5_b(struct Actor *obj);

#endif /* GUARD_ACTOR_ACTOR_TRAVEL_H */
