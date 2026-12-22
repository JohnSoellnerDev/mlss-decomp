#ifndef GUARD_ACTOR_ARC_FLIGHT_H
#define GUARD_ACTOR_ARC_FLIGHT_H

#include "global.h"

struct Actor;
struct Actor;

/* Arc-flying actors: parabolic flights, landing and spawn of arc children, follow chains, and falls with
 * bounces. */

void obj_spawn_part_start(struct Actor *obj);
void part_arc_move(struct Actor *obj);
s32 obj_link_place_remove(struct Actor *obj, struct Actor *other, s32 kind);
void obj_start_countdown_action9(struct Actor *obj);
u32 obj_drop_init_flag1(struct Actor *obj);
u32 obj_drop_init_flag0(struct Actor *obj);
void obj_countdown_step(struct Actor *obj);
void obj_wait_free_action2_drop(struct Actor *obj);
void obj_action11_then_idle(struct Actor *obj);
void obj_begin_drop_motion(struct Actor *obj);
void obj_wait_index_then_action(struct Actor *obj);
void obj_timer_random_jump(struct Actor *obj);
void obj_reset_to_spawn(struct Actor *obj);
void obj_aim_at_owner_then_wait(struct Actor *obj);
void obj_wait_slot_then_follow(struct Actor *obj);
void obj_follow_owner_step(struct Actor *obj);
void part_arc_land_spawn(struct Actor *obj);
void obj_drift_step(struct Actor *obj);
s32 actor_arc_flight_callback(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_find_link_or_wait(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_timer_remove(struct Actor *obj);
void obj_child_lost_recover(struct Actor *obj);
void actor_landing_idle(struct Actor *obj);
void obj_restart_follow(struct Actor *obj);
u32 obj_owner_slot_mode2(struct Actor *obj);
u32 obj_owner_slot_mode1(struct Actor *obj);
u32 obj_owner_slot_mode0(struct Actor *obj);
void obj_count_then_wait(struct Actor *obj);
void obj_wait_free_action2_follow(struct Actor *obj);
void obj_fall_bounce_step(struct Actor *obj);
void obj_spawn_arc_child(struct Actor *obj);
void obj_child_arc_land(struct Actor *obj);
void obj_wait_free_action5(struct Actor *obj);
void obj_spawn_child_append(struct Actor *obj);
void obj_timer_dx_steps(struct Actor *obj);
s32 obj_contact_callback(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_link_owner_callback(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_drift_left_child(struct Actor *obj);
void obj_wait_index_then_dx(struct Actor *obj);
s32 obj_owner_check_place(struct Actor *obj, struct Actor *other, s32 kind);
void obj_drift_by_target_x(struct Actor *obj);
void obj_idle_when_pose_active(struct Actor *obj);
u32 obj_init_curve_then_action5(struct Actor *obj);
u32 obj_arc_init_wait(struct Actor *obj);
void obj_fall_and_remove(struct Actor *obj);
void obj_place_sprite_and_remove(struct Actor *obj);
void obj_dx_timer_then_action7(struct Actor *obj);
void obj_remove_callback(struct Actor *obj);
void obj_wait_free_action2_arc(struct Actor *obj);
void obj_pose_then_spawn_arc(struct Actor *obj);

#endif /* GUARD_ACTOR_ARC_FLIGHT_H */
