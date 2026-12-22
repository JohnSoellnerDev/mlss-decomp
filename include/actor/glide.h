#ifndef GUARD_ACTOR_GLIDE_H
#define GUARD_ACTOR_GLIDE_H

#include "global.h"

struct Actor;

/* Gliding actors: flights back to the owner, their child sequence, link timers, and the pair child and arc
 * motions. */

void obj_active_move_to_owner(struct Actor *obj);
void obj_active_spawn_child_5(struct Actor *obj);
void obj_respawn_child_6(struct Actor *obj);
void obj_respawn_child_7_move(struct Actor *obj);
void obj_spawn_linked_child(struct Actor *obj);
void obj_timer_next_action(struct Actor *obj);
void obj_lift_step_finish(struct Actor *obj);
void obj_active_move_to_owner_action_d(struct Actor *obj);
void obj_index_wait_slot_then_state(struct Actor *obj);
s32 obj_lookup_slot_or_finish(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_link_lookup_action1(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_index_wait_finish_child(struct Actor *obj);
void glide_obj_index_wait_action4(struct Actor *obj);
s32 obj_init_side_counter(struct Actor *obj);
s32 obj_init_motion_params(struct Actor *obj);
void obj_timer_action_a_slot(struct Actor *obj);
void glide_obj_wait_ready_action2_b(struct Actor *obj);
void glide_obj_timer_action8(struct Actor *obj);
void obj_action2_cmd10(struct Actor *obj);
void obj_active_timer_action_b(struct Actor *obj);
void obj_active_spawn_part_sprite(struct Actor *obj);
void obj_motion_to_owner_800(struct Actor *obj);
void obj_timer_dispatch_10_11(struct Actor *obj);
void obj_init_timer_14(struct Actor *obj);
void obj_active_wait_state(struct Actor *obj);
void obj_counter_action8(struct Actor *obj);
void obj_timer_remove_action_f(struct Actor *obj);
void obj_no_child_action_c(struct Actor *obj);
void obj_active_motion_14c(struct Actor *obj);
void obj_spawn_pair_child(struct Actor *obj);
void obj_motion_init_600(struct Actor *obj);
void obj_child_timer_finish(struct Actor *obj);
void obj_fan_out_children(struct Actor *obj);
s32 obj_query_contact_action1(struct Actor *obj, struct Actor *owner, s32 kind);
void obj_set_target_xyh(struct Actor *obj, s32 x, s32 y, s32 h);
void obj_track_child_then_finish(struct Actor *obj);
void obj_track_child_timer(struct Actor *obj);
void obj_owner_slot_action(struct Actor *obj);
void obj_wait_slots_action(struct Actor *obj);
s32 obj_check_owner_slot_a0_1(struct Actor *obj);
s32 obj_check_owner_slot_a0_0(struct Actor *obj);
void part_hook_next(struct Actor *obj);
void obj_active_motion_14c_b(struct Actor *obj);
void obj_active_action_6_or_a(struct Actor *obj);
void obj_idle_check_motion(struct Actor *obj);
void obj_spawn_effect_child(struct Actor *obj);
void obj_index_wait_idle_action0(struct Actor *obj);

#endif /* GUARD_ACTOR_GLIDE_H */
