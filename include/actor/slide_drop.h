#ifndef GUARD_ACTOR_SLIDE_DROP_H
#define GUARD_ACTOR_SLIDE_DROP_H

#include "global.h"

struct Actor;
struct Actor;

/* Slide-and-drop actors: slides, hops to the ground, scroll-outs and countdown starts for the jump
 * sequence. */

void obj_spawn_child_412b(struct Actor *obj);
void obj_wait_child_then_place(struct Actor *obj);
void obj_timer_wave_state(struct Actor *obj);
void actor_start_pair(struct Actor *obj);
void sprite_drop_left(struct Actor *obj);
void sprite_slide_left(struct Actor *obj);
void actor_slide_left_to_target(struct Actor *obj);
void actor_wait_child_then_move(struct Actor *obj);
void actor_timed_restart(struct Actor *obj);
void actor_announce_then_act(struct Actor *obj);
u32 actor_init_mode1(struct Actor *obj);
u32 actor_init_mode0(struct Actor *obj);
void actor_setup_part_wait(struct Actor *obj);
void actor_begin_action_c_or_f(struct Actor *obj);
void part_drift_right(struct Actor *obj);
void actor_wait_then_action_d(struct Actor *obj);
void actor_drop_to_ground(struct Actor *obj);
void actor_scroll_out_left(struct Actor *obj);
void actor_move_to_part_x(struct Actor *obj);
void actor_idle_reset(struct Actor *obj);
void actor_start_countdown(struct Actor *obj);
u32 actor_init_random_wait_mode1(struct Actor *obj);
u32 actor_init_random_wait_mode0(struct Actor *obj);
void actor_countdown_then_act(struct Actor *obj);
void actor_wait_ready_then_jump(struct Actor *obj);
void actor_start_entry(struct Actor *obj);
s32 actor_link_owner_scroll(struct Actor *obj, struct Actor *partner, s32 kind);
s32 actor_lookup_part_then_idle(struct Actor *obj, struct Actor *partner, s32 kind);
void actor_slide_left_to_part_x(struct Actor *obj);
void actor_fire_event_idle(struct Actor *obj);
void actor_action_b_idle(struct Actor *obj);
void actor_land_and_move(struct Actor *obj);
void actor_start_motion_wait(struct Actor *obj);
void actor_wait_index_action6(struct Actor *obj);
void actor_link_partners_jump(struct Actor *obj);
void actor_fall_place_sprite(struct Actor *obj);
s32 actor_lookup_slot_wait(struct Actor *obj, struct Actor *partner, s32 kind);
void actor_timeout_release(struct Actor *obj);
void actor_wait_index_action4(struct Actor *obj);
u32 actor_set_dx1_wait_fly(struct Actor *obj);
u32 actor_init_pose_wait(struct Actor *obj);
void actor_action9_idle(struct Actor *obj);
void actor_wait_ready_then_fly(struct Actor *obj);

#endif /* GUARD_ACTOR_SLIDE_DROP_H */
