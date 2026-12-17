#ifndef GUARD_ACTOR_CHAIN_H
#define GUARD_ACTOR_CHAIN_H

#include "global.h"

struct Actor;
struct ActorObj;

/* Chained actors: chain link growth and aim, the chain's end state, and the child spawns and placement effects. */

void obj_begin_chain(struct ActorObj *obj);
s32 chain_metric(struct ActorObj *obj);
void chain_link_step(struct ActorObj *obj);
void chain_link_end(struct ActorObj *obj);
void obj_chain_cull(struct ActorObj *obj);
void obj_chain_wait(struct ActorObj *obj);
u32 obj_check_target_slot(struct ActorObj *obj);
u32 unknown_code_0806355c(struct ActorObj *obj);
void obj_action_e_idle(struct ActorObj *obj);
void obj_timer_place_a(struct ActorObj *obj);
void obj_pose_action_b(struct ActorObj *obj);
void obj_place_and_notify(struct ActorObj *obj);
void chain_obj_wait_ready_action2(struct ActorObj *obj);
void obj_motion_fast_start(struct ActorObj *obj);
void chain_obj_index_wait_action4(struct ActorObj *obj);
void obj_timer_action5(struct ActorObj *obj);
void obj_timer_action6(struct ActorObj *obj);
void obj_spawn_child_11c(struct ActorObj *obj);
void obj_alloc_anim(struct ActorObj *obj);
void obj_poll_anim(struct ActorObj *obj);
u32 obj_query_part3(struct ActorObj *obj);
u32 obj_unlink_end(struct ActorObj *obj);
void obj_idle_action8(struct ActorObj *obj);
u32 obj_random_action(struct ActorObj *obj);
void obj_free_place_remove(struct ActorObj *obj);
void obj_free_clear_remove(struct ActorObj *obj);
void obj_wait_ready_place(struct ActorObj *obj);
void obj_motion_slow_start(struct ActorObj *obj);
void obj_index_wait_action5(struct ActorObj *obj);
void obj_timer_action6_spawn(struct ActorObj *obj);
void obj_motion_from_owner(struct ActorObj *obj);
void chain_obj_spawn_child_launch(struct ActorObj *obj);
void obj_arc_motion_step(struct ActorObj *obj);
u32 obj_lookup_action1(struct ActorObj *obj, struct ActorObj *partner);
void obj_action_a_timer(struct ActorObj *obj);
void obj_sync_target_place(struct ActorObj *obj);
void obj_index_action5(struct ActorObj *obj);
u32 unknown_part_steps_08064288(struct ActorObj *obj);
u32 sub_0806429C(struct ActorObj *obj);
void obj_counter_release(struct ActorObj *obj);
void obj_timer_effect_b(struct ActorObj *obj);
void obj_action7_wait(struct ActorObj *obj);
void obj_wait_ready_action3(struct ActorObj *obj);
u32 obj_query_effect(struct ActorObj *obj, struct Actor *partner, u32 kind);
void obj_effect_action_c(struct ActorObj *obj);
void obj_drift_left(struct ActorObj *obj);
void obj_countdown_then_action1(struct ActorObj *obj);
void obj_pose_active_action0_ext(struct ActorObj *obj);
void parts_obj_pose_active_timer_action_d(struct ActorObj *obj);

#endif /* GUARD_ACTOR_CHAIN_H */
