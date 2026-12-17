#ifndef GUARD_ACTOR_SLIDE_DROP_H
#define GUARD_ACTOR_SLIDE_DROP_H

#include "global.h"

struct Actor;
struct ActorObj;

/* Slide-and-drop actors: slides, hops to the ground, scroll-outs and countdown starts for the jump sequence. */

void obj_spawn_child_412b(struct Actor *obj);
void obj_wait_child_then_place(struct ActorObj *obj);
void obj_timer_wave_state(struct ActorObj *obj);
void actor_start_pair(struct ActorObj *obj);
void sprite_drop_left(struct ActorObj *obj);
void sprite_slide_left(struct ActorObj *obj);
void actor_slide_left_to_target(struct ActorObj *obj);
void actor_wait_child_then_move(struct ActorObj *obj);
void actor_timed_restart(struct ActorObj *obj);
void actor_announce_then_act(struct ActorObj *obj);
u32 unknown_part_steps_080691a8(struct ActorObj *obj);
u32 actor_init_mode0(struct ActorObj *obj);
void actor_setup_part_wait(struct ActorObj *obj);
void actor_begin_action_c_or_f(struct ActorObj *obj);
void part_drift_right(struct ActorObj *obj);
void actor_wait_then_action_d(struct ActorObj *obj);
void actor_drop_to_ground(struct ActorObj *obj);
void actor_scroll_out_left(struct ActorObj *obj);
void actor_move_to_part_x(struct ActorObj *obj);
void actor_idle_reset(struct ActorObj *obj);
void actor_start_countdown(struct ActorObj *obj);
u32 actor_init_random_wait_mode1(struct ActorObj *obj);
u32 actor_init_random_wait_mode0(struct ActorObj *obj);
void actor_countdown_then_act(struct ActorObj *obj);
void actor_wait_ready_then_jump(struct ActorObj *obj);
void actor_start_entry(struct ActorObj *obj);
u32 actor_link_owner_scroll(struct ActorObj *obj);
u32 actor_lookup_part_then_idle(struct ActorObj *obj, struct Actor *partner, u32 kind);
void actor_slide_left_to_part_x(struct ActorObj *obj);
void actor_fire_event_idle(struct ActorObj *obj);
void actor_action_b_idle(struct ActorObj *obj);
void actor_land_and_move(struct ActorObj *obj);
void actor_start_motion_wait(struct ActorObj *obj);
void actor_wait_index_action6(struct ActorObj *obj);
void actor_link_partners_jump(struct ActorObj *obj);
void actor_fall_place_sprite(struct ActorObj *obj);
u32 actor_lookup_slot_wait(struct ActorObj *obj, struct Actor *partner);
void actor_timeout_release(struct ActorObj *obj);
void actor_wait_index_action4(struct ActorObj *obj);
u32 unknown_part_steps_08069c48(struct ActorObj *obj);
u32 actor_init_pose_wait(struct ActorObj *obj);
void actor_action9_idle(struct ActorObj *obj);
void actor_wait_ready_then_fly(struct ActorObj *obj);

#endif /* GUARD_ACTOR_SLIDE_DROP_H */
