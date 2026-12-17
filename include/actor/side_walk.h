#ifndef GUARD_ACTOR_SIDE_WALK_H
#define GUARD_ACTOR_SIDE_WALK_H

#include "global.h"

struct ActorObj;
struct PartnerObj;
struct Actor;

/* Side-walk actors: walks by side, the pair motion and partner pose, fall and launch steps, and drifts off the left edge. */

void actor_wait_then_side_action(struct ActorObj *obj);
void actor_spawn_effect_set_cmd(struct ActorObj *obj);
void actor_spawn_lift_child(struct ActorObj *obj);
void actor_random_partner_link(struct ActorObj *obj);
void actor_linear_wave_step(struct ActorObj *obj);
u32 actor_vanish_if_slot_missing(struct ActorObj *obj, u32 slot);
u32 actor_link_and_release(struct ActorObj *obj, struct PartnerObj *other);
void actor_countdown_then_timer(struct ActorObj *obj);
u32 actor_link_contact_partner(struct ActorObj *obj, struct ActorObj *other, u32 arg);
u32 actor_set_speed_link(struct ActorObj *obj, struct PartnerObj *other);
void obj_start_effect_by_side(struct ActorObj *obj);
void obj_flip_side_walk(struct ActorObj *obj);
void obj_side_action_timer(struct ActorObj *obj);
u32 obj_pick_random_count(struct ActorObj *obj);
u32 obj_start_count_side1(struct ActorObj *obj);
u32 obj_start_count_side0(struct ActorObj *obj);
void obj_timer_action15(struct ActorObj *obj);
void obj_place_sprite_at_base(struct ActorObj *obj);
void obj_stop_clear_state(struct ActorObj *obj);
void obj_walk_by_side(struct ActorObj *obj);
void obj_pose_action15(struct ActorObj *obj);
void obj_fall_and_launch(struct ActorObj *obj);
void obj_timer_exit_left(struct ActorObj *obj);
void obj_wave_drift(struct ActorObj *obj);
void obj_fall_and_launch_b(struct ActorObj *obj);
void obj_start_motion_timer(struct ActorObj *obj);
void obj_timer_sprite_move_1(struct ActorObj *obj);
void obj_timer_sprite_move_2(struct ActorObj *obj);
void obj_timer_sprite_move_3(struct ActorObj *obj);
void obj_timer_sprite_countdown(struct ActorObj *obj);
void side_walk_obj_index_zero_action4(struct ActorObj *obj);
u32 obj_lookup_part_to_drift(struct ActorObj *obj, struct PartnerObj *arg);
void obj_timer_clear_slot_action6(struct ActorObj *obj);
void obj_timer_clear_slot_action6_alt(struct ActorObj *obj);
void obj_index_zero_action4_exit(struct ActorObj *obj);
u32 obj_random_side_init_a(struct ActorObj *obj);
u32 obj_random_side_init_b(struct ActorObj *obj);
void obj_timer_action5_setup(struct ActorObj *obj);
void obj_action2_then_fall_d70c(struct ActorObj *obj);
void obj_action2_then_fall_d408(struct ActorObj *obj);
u32 obj_lookup_part_pick_state(struct ActorObj *obj, struct PartnerObj *part);
void obj_init_pair_motion(struct ActorObj *obj);
void obj_timer_follow_owner(struct ActorObj *obj);
void side_walk_obj_timer_spawn_effect(struct ActorObj *obj);
void obj_effect_sync_bytes(struct ActorObj *obj);
void obj_setup_partner_pose(struct ActorObj *obj);
void obj_owner_release_motion(struct ActorObj *obj);
void obj_copy_bytes_sprite_88(struct ActorObj *obj);
void obj_pose_release_partner(struct ActorObj *obj);
void obj_drift_up_until_height(struct ActorObj *obj);
void obj_timer_drift_left_exit(struct ActorObj *obj);
void obj_aim_at_owner(struct ActorObj *obj);
void obj_arc_land(struct ActorObj *obj);
void obj_arc_step(struct ActorObj *obj);
void obj_arc_start(struct ActorObj *obj);
void obj_start_move_right(struct ActorObj *obj);
void obj_wait_then_spawn_child(struct ActorObj *obj);
void obj_finish_if_active(struct ActorObj *obj);
void obj_idle_when_active(struct ActorObj *obj);
void obj_prepare_when_index_clear(struct ActorObj *obj);
u32 obj_lookup_slot_step(struct ActorObj *obj, struct Actor *slot);
u32 obj_owner_callback_step(struct ActorObj *obj);
void obj_move_to_base_right(struct ActorObj *obj);
u32 actor_side_walk_steps(struct ActorObj *obj);
void obj_sync_child_reset(struct ActorObj *obj);
void obj_reset_when_index_zero(struct ActorObj *obj);
void actor_side_walk_idle(struct ActorObj *obj);
void obj_anim5_when_index_zero(struct ActorObj *obj);
void obj_wait_30_when_index_zero(struct ActorObj *obj);
u32 obj_step_move_to_part_x(struct ActorObj *obj);
u32 obj_step_start_move_right(struct ActorObj *obj);
u32 obj_store_owner_slot_flag(struct ActorObj *obj);
u32 obj_store_owner_slot_flag_alt(struct ActorObj *obj);
void part_hook_next_pair(struct ActorObj *obj);
void part_hook_spawn_4113(struct ActorObj *obj);
void obj_move_to_part_x_offset(struct ActorObj *obj);
void obj_anim5_then_spawn(struct ActorObj *obj);
void obj_place_at_base_when_index_zero(struct ActorObj *obj);
void obj_anim6_wait4(struct ActorObj *obj);
void obj_spawn_child_4115(struct ActorObj *obj);
void obj_spawn_child_4113(struct ActorObj *obj);
void obj_place_sprite_anim9(struct ActorObj *obj);
void obj_anim_a_wait60(struct ActorObj *obj);
void obj_countdown_then_anim_b(struct ActorObj *obj);

#endif /* GUARD_ACTOR_SIDE_WALK_H */
