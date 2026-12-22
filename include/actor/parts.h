#ifndef GUARD_ACTOR_PARTS_H
#define GUARD_ACTOR_PARTS_H

#include "global.h"

struct Actor;
struct Actor;

/* Part actors: spawn and fall of part sprites, their timers, and the throw of spinning projectiles at the
 * owner's part. */

void obj_spawn_part_sprite(struct Actor *obj);
void obj_slide_step_then_cull(struct Actor *obj);
void parts_obj_spawn_child_launch(struct Actor *obj);
void obj_update_position_timer(struct Actor *shot);
s32 obj_slot_check_action1(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_pose_active_stop(struct Actor *obj);
s32 obj_query_part_then_state(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_lookup_slot_then_state(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_pose_active_action0_next(struct Actor *obj);
u32 parts_obj_start_wait_place_sprite(struct Actor *obj);
u32 obj_start_choose_zero(struct Actor *obj);
u32 obj_start_restart_action6(struct Actor *obj);
u32 obj_start_choose_one(struct Actor *obj);
u32 obj_start_action3_zero(struct Actor *obj);
void obj_move_xh_then_cull(struct Actor *obj);
void obj_restart_action6(struct Actor *obj);
void parts_obj_wait_ready_place_sprite(struct Actor *obj);
void parts_obj_fall_step(struct Actor *obj);
void obj_place_sprite_and_finish(struct Actor *obj);
void actor_parts_steps(struct Actor *obj);
void obj_action3_restart_spawn(struct Actor *obj);
void obj_wait_ready_choose_state(struct Actor *obj);
void obj_timer_up_then_idle(struct Actor *obj);
void obj_pose_active_action3(struct Actor *obj);
void parts_obj_pose_active_clear_state(struct Actor *obj);
void obj_active_place_then_wait(struct Actor *obj);
void parts_obj_spawn_child_b(struct Actor *obj);
void obj_setup_point_buffer(struct Actor *obj);
void obj_poll_buffer_or_free(struct Actor *obj);
void obj_timer_start_motion(struct Actor *obj);
void obj_wait_then_slide_and_finish(struct Actor *obj);
void obj_move_step_c(struct Actor *obj);
void obj_move_step_d(struct Actor *obj);
void obj_glide_step_finish(struct Actor *obj);
void obj_wait_flag_then_cull(struct Actor *obj);
void obj_wait_then_state_5619(struct Actor *obj);
void obj_pose_active_action5_or_9(struct Actor *obj);
u32 obj_check_flag_a0_zero(struct Actor *obj);
u32 obj_check_flag_a0_one(struct Actor *obj);
void parts_obj_pose_active_idle(struct Actor *obj);
void parts_obj_wait_ready_action2(struct Actor *obj);
void obj_pose_active_place_sprite_a(struct Actor *obj);
void obj_timer_spawn_child_a(struct Actor *obj);
void obj_timer_spawn_child_b(struct Actor *obj);
void obj_timer_spawn_effect_place(struct Actor *obj);
/* Forward declarations for states this file hands to each other before they are defined. */
s32 obj_lookup_place_cull(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_pose_active_finish(struct Actor *obj);
void obj_pose_active_effect_b(struct Actor *obj);
s32 obj_lookup_slot_then_state_bc0(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_move_place_cull(struct Actor *obj);
void obj_no_sprite_idle(struct Actor *obj);
void obj_no_sprite_idle_b(struct Actor *obj);
s32 obj_part_step_wait_ready_c(struct Actor *obj);
s32 glide_obj_part_step_wait_ready(struct Actor *obj);
s32 obj_query_part_action3(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_pose_active_effect_c(struct Actor *obj);
void obj_place_sprite_finish_b(struct Actor *obj);
void obj_wait_ready_action2_c(struct Actor *obj);
void glide_obj_wait_ready_action2(struct Actor *obj);
s32 obj_query_contact(struct Actor *obj, struct Actor *other, s32 kind);
void obj_active_place_wait(struct Actor *obj);

#endif /* GUARD_ACTOR_PARTS_H */
