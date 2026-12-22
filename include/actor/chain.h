#ifndef GUARD_ACTOR_CHAIN_H
#define GUARD_ACTOR_CHAIN_H

#include "global.h"

struct Actor;
struct Actor;

/* Chained actors: chain link growth and aim, the chain's end state, and the child spawns and placement
 * effects. */

void obj_begin_chain(struct Actor *obj);
s32 chain_metric(struct Actor *obj);
void chain_link_step(struct Actor *obj);
void chain_link_end(struct Actor *obj);
void obj_chain_cull(struct Actor *obj);
void obj_chain_wait(struct Actor *obj);
u32 obj_check_target_slot(struct Actor *obj);
u32 step_random_wait_ready(struct Actor *obj);
void obj_action_e_idle(struct Actor *obj);
void obj_timer_place_a(struct Actor *obj);
void obj_pose_action_b(struct Actor *obj);
void obj_place_and_notify(struct Actor *obj);
void chain_obj_wait_ready_action2(struct Actor *obj);
void obj_motion_fast_start(struct Actor *obj);
void chain_obj_index_wait_action4(struct Actor *obj);
void obj_timer_action5(struct Actor *obj);
void obj_timer_action6(struct Actor *obj);
void obj_spawn_child_11c(struct Actor *obj);
void obj_alloc_anim(struct Actor *obj);
void obj_poll_anim(struct Actor *obj);
s32 obj_query_part3(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_unlink_end(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_idle_action8(struct Actor *obj);
u32 obj_random_action(struct Actor *obj);
void obj_free_place_remove(struct Actor *obj);
void obj_free_clear_remove(struct Actor *obj);
void obj_wait_ready_place(struct Actor *obj);
void obj_motion_slow_start(struct Actor *obj);
void obj_index_wait_action5(struct Actor *obj);
void obj_timer_action6_spawn(struct Actor *obj);
void obj_motion_from_owner(struct Actor *obj);
void chain_obj_spawn_child_launch(struct Actor *obj);
void obj_arc_motion_step(struct Actor *obj);
s32 obj_lookup_action1(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_action_a_timer(struct Actor *obj);
void obj_sync_target_place(struct Actor *obj);
void obj_index_action5(struct Actor *obj);
u32 step_wait_mode1_action3(struct Actor *obj);
u32 step_wait_mode0_action3(struct Actor *obj);
void obj_counter_release(struct Actor *obj);
void obj_timer_effect_b(struct Actor *obj);
void obj_action7_wait(struct Actor *obj);
void obj_wait_ready_action3(struct Actor *obj);
s32 obj_query_effect(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_effect_action_c(struct Actor *obj);
void obj_drift_left(struct Actor *obj);
void obj_countdown_then_action1(struct Actor *obj);
void obj_pose_active_action0_ext(struct Actor *obj);
void parts_obj_pose_active_timer_action_d(struct Actor *obj);

#endif /* GUARD_ACTOR_CHAIN_H */
