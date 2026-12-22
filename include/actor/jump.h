#ifndef GUARD_ACTOR_JUMP_H
#define GUARD_ACTOR_JUMP_H

#include "global.h"

struct Actor;

/* Jump actors: hops along an arc to a target and back, arc descent, fall to idle, and their index-0
 * timers. */

void actor_fly_then_land_ext(struct Actor *obj);
void actor_move_countdown_next(struct Actor *obj);
void actor_wait_ready_show_sprite(struct Actor *obj);
void actor_spawn_child_4072(struct Actor *obj);
void actor_aim_and_count(struct Actor *obj);
void actor_jump_to_target_a(struct Actor *obj);
void actor_jump_to_target_b(struct Actor *obj);
void obj_jump_arc(struct Actor *obj);
void obj_jump_arc_land(struct Actor *obj);
void obj_jump_setup(struct Actor *obj);
void obj_jump_arc_fly(struct Actor *obj);
void jump_obj_fall_step(struct Actor *obj);
void obj_land_pose_link(struct Actor *obj);
s32 obj_find_slot(struct Actor *obj, struct Actor *partner, s32 kind);
void jump_obj_pose_active_idle(struct Actor *obj);
s32 obj_query_part_then_idle(struct Actor *obj, struct Actor *other, s32 kind);
s32 obj_link_owner_then_wait(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_index_zero_idle(struct Actor *obj);
void obj_index_zero_timer(struct Actor *obj);
void obj_pick_random_target(struct Actor *obj);
u32 obj_check_owner_slot(struct Actor *obj);
u32 obj_init_random_steps(struct Actor *obj);
void obj_timer_effect_then_state(struct Actor *obj);
void obj_counter_motion_to_owner(struct Actor *obj);
void obj_wait_busy_then_state(struct Actor *obj);
void obj_pose_active_move_to_owner(struct Actor *obj);
void obj_timer_move_then_sprite(struct Actor *obj);
void obj_timer_arc_setup(struct Actor *obj);
void obj_arc_descend(struct Actor *obj);
s32 obj_lookup_part_then_wait(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_link_owner_then_descend(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_fall_to_idle(struct Actor *obj);
void obj_index_zero_clear_state(struct Actor *obj);
u32 step_goto_set_action2(struct Actor *obj);
s32 obj_notify_lookup_part(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_link_other_then_idle(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_index_zero_slot_timer(struct Actor *obj);
void obj_index_zero_random_wait(struct Actor *obj);
u32 jump_part_step_done(void);
u32 step_goto_jump_action2_wait(struct Actor *obj);
void obj_set_action2_then_state(struct Actor *obj);
void obj_timer_action6_idle(struct Actor *obj);
void jump_obj_wait_ready_action2(struct Actor *obj);
void obj_pose_active_move_to_base(struct Actor *obj);
void obj_index_zero_timer30(struct Actor *obj);

#endif /* GUARD_ACTOR_JUMP_H */
