#ifndef GUARD_ACTOR_JUMP_H
#define GUARD_ACTOR_JUMP_H

#include "global.h"

struct ActorObj;

/* Jump actors: hops along an arc to a target and back, arc descent, fall to idle, and their index-0 timers. */

void actor_fly_then_land_ext(struct ActorObj *obj);
void actor_move_countdown_next(struct ActorObj *obj);
void actor_wait_ready_show_sprite(struct ActorObj *obj);
void actor_spawn_child_4072(struct ActorObj *obj);
void actor_aim_and_count(struct ActorObj *obj);
void actor_jump_to_target_a(struct ActorObj *obj);
void actor_jump_to_target_b(struct ActorObj *obj);
void obj_jump_arc(struct ActorObj *obj);
void obj_jump_arc_land(struct ActorObj *obj);
void obj_jump_setup(struct ActorObj *obj);
void obj_jump_arc_fly(struct ActorObj *obj);
void jump_obj_fall_step(struct ActorObj *obj);
void obj_land_pose_link(struct ActorObj *obj);
u32 obj_find_slot(struct ActorObj *obj, u32 slot);
void jump_obj_pose_active_idle(struct ActorObj *obj);
u32 obj_query_part_then_idle(struct ActorObj *obj, u32 other, u32 kind);
u32 obj_link_owner_then_wait(struct ActorObj *obj);
void obj_index_zero_idle(struct ActorObj *obj);
void obj_index_zero_timer(struct ActorObj *obj);
void obj_pick_random_target(struct ActorObj *obj);
u32 obj_check_owner_slot(struct ActorObj *obj);
u32 obj_init_random_steps(struct ActorObj *obj);
void obj_timer_effect_then_state(struct ActorObj *obj);
void obj_counter_motion_to_owner(struct ActorObj *obj);
void obj_wait_busy_then_state(struct ActorObj *obj);
void obj_pose_active_move_to_owner(struct ActorObj *obj);
void obj_timer_move_then_sprite(struct ActorObj *obj);
void obj_timer_arc_setup(struct ActorObj *obj);
void obj_arc_descend(struct ActorObj *obj);
u32 obj_lookup_part_then_wait(struct ActorObj *obj, u32 a, u32 b);
u32 obj_link_owner_then_descend(struct ActorObj *obj);
void obj_fall_to_idle(struct ActorObj *obj);
void obj_index_zero_clear_state(struct ActorObj *obj);
u32 unknown_part_steps_0806affc(struct ActorObj *obj);
u32 obj_notify_lookup_part(struct ActorObj *obj, u32 a, u32 b);
u32 obj_link_other_then_idle(struct ActorObj *obj, struct ActorObj *partner);
void obj_index_zero_slot_timer(struct ActorObj *obj);
void obj_index_zero_random_wait(struct ActorObj *obj);
u32 unknown_part_steps_0806b0c0(void);
u32 sub_0806B0C4(struct ActorObj *obj);
void obj_set_action2_then_state(struct ActorObj *obj);
void obj_timer_action6_idle(struct ActorObj *obj);
void jump_obj_wait_ready_action2(struct ActorObj *obj);
void obj_pose_active_move_to_base(struct ActorObj *obj);
void obj_index_zero_timer30(struct ActorObj *obj);

#endif /* GUARD_ACTOR_JUMP_H */
