#ifndef GUARD_ACTOR_OWNER_MOVES_H
#define GUARD_ACTOR_OWNER_MOVES_H

#include "global.h"

struct Actor;
struct ActorObj;
struct PartnerObj;

/* Hero B's last hit and knock-back of an actor, and the owner-moved object's jump, move and spawn steps. */

void hero_b_copy_pos(struct ActorObj *actor);
void hero_b_end_a(struct ActorObj *obj);
void obj_move_clamp_a(struct ActorObj *obj);
void obj_start_move_a(struct ActorObj *obj);
void obj_timed_move_a(struct ActorObj *obj);
void obj_wait_index_a(struct ActorObj *obj);
u32 part_step_obj_start_move_b(struct ActorObj *obj);
void obj_start_move_b(struct ActorObj *obj);
void obj_spawn_part(struct ActorObj *obj);
u32 obj_lookup_slot(struct ActorObj *obj, u32 a, u32 b);
u32 obj_lookup_part(struct ActorObj *obj, struct PartnerObj *partner, u32 mode);
void obj_spawn_child_a(struct ActorObj *obj);
void obj_retarget_a(struct ActorObj *obj);
void obj_handoff_b(struct ActorObj *obj);
void obj_move_clamp_b(struct ActorObj *obj);
void obj_start_move_c(struct ActorObj *obj);
void obj_timed_move_b(struct ActorObj *obj);
void owner_moves_obj_spawn_child_b(struct ActorObj *obj);
void obj_retarget_b(struct ActorObj *obj);
void obj_retarget_c(struct ActorObj *obj);
void obj_place_finish(struct ActorObj *obj);
void obj_pose_update_b(struct ActorObj *obj);
void owner_moves_obj_prepare_b(struct ActorObj *obj);
void obj_pose_update_if_active(struct ActorObj *obj);
u32 obj_start_move_if_zero(struct ActorObj *obj, struct Actor *slot);
u32 obj_to_wait_ready_then_anim(struct ActorObj *obj);
u32 obj_to_wait_ready_then_anim_b(struct ActorObj *obj);
u32 obj_choose_state_by_query(struct ActorObj *obj);
void obj_wait_ready_then_anim(struct ActorObj *obj);
void obj_create_part_then_action3(struct ActorObj *obj);
void obj_wait_ready_then_anim_b(struct ActorObj *obj);
void anim_steps_obj_move_step(struct ActorObj *obj);
void obj_anim_2_6_step_a(struct ActorObj *obj);
void obj_anim_2_6_step_b(struct ActorObj *obj);
void obj_anim_3_7_wait_a(struct ActorObj *obj);
void obj_anim_3_7_wait_b(struct ActorObj *obj);
void obj_anim_4_8_wait_a(struct ActorObj *obj);
void obj_anim_4_8_wait_b(struct ActorObj *obj);

#endif /* GUARD_ACTOR_OWNER_MOVES_H */
