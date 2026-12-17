#ifndef GUARD_ACTOR_FALL_STATES_H
#define GUARD_ACTOR_FALL_STATES_H

#include "global.h"

struct ActorObj;
struct FxTask;
struct Actor;

/* Drop, fall and spawn-child states of actors, including the aimed child trail and the recoil from a slot. */

void obj_drop_land_stop(struct ActorObj *obj);
void obj_drop_clamp_to_limit(struct ActorObj *obj);
void move_states_obj_pose_active_spawn_child(struct ActorObj *obj);
void obj_timed_spawn_child(struct ActorObj *obj);
void obj_timed_bounce_or_finish(struct ActorObj *obj);
void obj_drop_land_spawn_child(struct ActorObj *obj);
void obj_settle_step_land_slot69(struct ActorObj *obj);
void obj_fall_spawn_fx_then_finish(struct ActorObj *obj);
void obj_fall_spawn_fx_offscreen(struct ActorObj *obj);
void obj_spawn_aimed_child_pair(struct ActorObj *obj);
void obj_child_trail_update(struct ActorObj *obj);
void fx_task_tick_release(struct FxTask *task);
u32 obj_slot_found_recoil(struct ActorObj *obj, u32 slot);
void obj_begin_fall_to_owner(struct ActorObj *obj);
void obj_begin_fall_to_owner_alt(struct ActorObj *obj);
void obj_pose_active_idle_arrive(struct ActorObj *obj);
void obj_float_offscreen_finish(struct ActorObj *obj);
u32 obj_slot_found_recoil_kids(struct ActorObj *obj, struct Actor *slot);
u32 sprite_state_chain_d(struct ActorObj *obj);
u32 sub_080DDE9C(struct ActorObj *obj);
u32 sub_080DDEA8(struct ActorObj *obj);
u32 sub_080DDEB4(struct ActorObj *obj);
u32 obj_random_wait_free_pick(struct ActorObj *obj);
void obj_wait_free_then_df7c(struct ActorObj *obj);
void obj_wait_free_then_dfa8(struct ActorObj *obj);
void obj_wait_free_then_dfd4(struct ActorObj *obj);
void obj_wait_free_then_e000(struct ActorObj *obj);
void obj_action_d_pose_mode1_then_e02c(struct ActorObj *obj);
void obj_action_d_pose_mode1_then_e0b4(struct ActorObj *obj);
void obj_action_9_pose_mode1_then_e104(struct ActorObj *obj);
void obj_action_9_pose_mode1_then_e180(struct ActorObj *obj);
void obj_active_part_action_e_then_d43c(struct ActorObj *obj);
void obj_active_action_e_then_d090(struct ActorObj *obj);
void obj_active_spawn_then_e1fc(struct ActorObj *obj);
void obj_active_spawn_then_e278(struct ActorObj *obj);
void obj_active_drop_to_ground_then_cf58(struct ActorObj *obj);
void obj_active_action_b_then_e2b4(struct ActorObj *obj);
void obj_active_pair_action_c_then_e2f8(struct ActorObj *obj);
void obj_pose_active_idle_arrive_b(struct ActorObj *obj);

#endif /* GUARD_ACTOR_FALL_STATES_H */
