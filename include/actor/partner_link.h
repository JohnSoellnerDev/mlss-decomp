#ifndef GUARD_ACTOR_PARTNER_LINK_H
#define GUARD_ACTOR_PARTNER_LINK_H

#include "global.h"

struct Actor;
struct Actor;

/* Partner-link actors: links to heroes, spawn of motion children, retarget to the owner's part and
 * side-action states. */

void actor_slide_to_owner_part(struct Actor *obj);
void obj_spawn_part_child(struct Actor *obj);
void jump_obj_pose_active_clear_state(struct Actor *obj);
void actor_timed_effect_spawn_slide_child(struct Actor *obj);
void obj_spawn_child_by_slot(struct Actor *obj);
void obj_pose_active_move_high(struct Actor *obj);
void obj_timer_place_sprite_then_wait(struct Actor *obj);
void obj_timer_move_sprite(struct Actor *obj);
void obj_timer_place_sprite_index(struct Actor *obj);
void obj_timer_move_part_target(struct Actor *obj);
s32 obj_lookup_part_b_then_state(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_link_owner_move_part(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_timer_place_sprite_index_zero(struct Actor *obj);
s32 obj_query_part_finish(struct Actor *obj, struct Actor *other, s32 kind);
s32 obj_link_owner(struct Actor *obj, struct Actor *partner, s32 kind);
void actor_begin_offset_motion(struct Actor *obj);
void actor_idle_reset_alt(struct Actor *obj);
s32 actor_lookup_or_remove(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_pair_link_state(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_slide_x_finish(struct Actor *obj);
void actor_drift_left_release(struct Actor *obj);
void actor_action8_if_no_child(struct Actor *obj);
void actor_timed_effect_then_child(struct Actor *obj);
u32 actor_start_action2_then_move_high(struct Actor *obj);
u32 actor_init_side_mode(struct Actor *obj);
u32 actor_default_speed(struct Actor *obj);
void actor_action2_then_move_high(struct Actor *obj);
void actor_release_when_free(struct Actor *obj);
void actor_action_from_a4_notify(struct Actor *obj);
void actor_stop_when_pose_active(struct Actor *obj);
void actor_action5_then_spawn_child(struct Actor *obj);
void actor_side_action_when_active(struct Actor *obj);
void actor_side_action_timer8_child(struct Actor *obj);
void actor_spawn_motion_child(struct Actor *obj);
void actor_retarget_to_owner_part(struct Actor *obj);
void actor_plan_arc_path(struct Actor *obj);
void actor_arc_move_step(struct Actor *obj);
void actor_effect_then_wait_index(struct Actor *obj);
void actor_spawn_counted_child(struct Actor *obj);
void actor_finish_with_child_effect(struct Actor *obj);
void actor_finish_child_effect_b(struct Actor *obj);
void actor_countdown_release_child(struct Actor *obj);
void actor_start_motion_to_part(struct Actor *obj);
s32 actor_link_partner_then_step(struct Actor *obj, struct Actor *partner, s32 kind);
void actor_effect_then_clear_index(struct Actor *obj);
void actor_action_a_or_12_child(struct Actor *obj);
void actor_action8_or_10_timer(struct Actor *obj);
s32 actor_wait_for_slot(struct Actor *obj, struct Actor *partner, s32 kind);
s32 actor_unlink_partners_and_release(struct Actor *obj, struct Actor *partner, s32 kind);
void actor_countdown_release_partners(struct Actor *obj);
void actor_release_when_free_b(struct Actor *obj);
void actor_wait_index_then_timer(struct Actor *obj);
void actor_idle_when_pose_active(struct Actor *obj);
u32 actor_set_home_side1(struct Actor *obj);
u32 actor_set_home_side0(struct Actor *obj);
u32 actor_start_action2_then_action3(struct Actor *obj);
void actor_set_home_and_motion(struct Actor *obj);
void actor_action2_then_action3(struct Actor *obj);
void actor_action3_spawn_effect(struct Actor *obj);

#endif /* GUARD_ACTOR_PARTNER_LINK_H */
