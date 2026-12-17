#ifndef GUARD_ACTOR_ANCHOR_SLIDE_H
#define GUARD_ACTOR_ANCHOR_SLIDE_H

#include "global.h"

struct ActorObj;

/* Anchor-slide actors: dives to the owner, orbiting chains, the rotating duo and the spawn of linked child chains. */

void spawn_child_at_base(struct ActorObj *obj);
void timer_then_target_from_owner(struct ActorObj *obj);
void prepare_slide_timing(struct ActorObj *obj);
void slide_step(struct ActorObj *obj);
void wait_timer_then_settle(struct ActorObj *obj);
void start_slide_to_owner(struct ActorObj *obj);
void slide_step_with_pose(struct ActorObj *obj);
void hover_bob_step(struct ActorObj *obj);
void settle_to_data_target(struct ActorObj *obj);
void step_child_chain(struct ActorObj *obj);
void step_child_chain_b(struct ActorObj *obj);
void spawn_orbit_chain(struct ActorObj *obj);
void rotate_duo_step(struct ActorObj *obj);
void spawn_child_chain(struct ActorObj *obj);
void wait_scene_objects_then_timer(struct ActorObj *obj);
void orbit_step_action1(struct ActorObj *obj);
void orbit_step_action2(struct ActorObj *obj);
void orbit_step_finish(struct ActorObj *obj);
u32 lookup_then_finish(struct ActorObj *obj);
void timer_down_then_step(struct ActorObj *obj);
void count_frames_then_timer(struct ActorObj *obj);
void chain_then_wait_counters(struct ActorObj *obj);
void link_owner_then_wait(struct ActorObj *obj);
u32 lookup_then_slide(struct ActorObj *obj);
void notify_when_index_zero(struct ActorObj *obj);
u32 lookup_then_notify(struct ActorObj *obj);
u32 notify_effect_unlink_finish(struct ActorObj *obj);
void wait_counter_then_finish(struct ActorObj *obj);
void finish_when_index_zero(struct ActorObj *obj);
void settle_to_owner_data(struct ActorObj *obj);
void pose_action0_then_idle(struct ActorObj *obj);
u32 unknown_part_steps_08074c8e(struct ActorObj *obj);
u32 random_scale_then_next(struct ActorObj *obj);
u32 init_counter_then_next(struct ActorObj *obj);
u32 unknown_part_steps_08074ce4(struct ActorObj *obj);
void action6_effect_event(struct ActorObj *obj);
void wait_child_then_next(struct ActorObj *obj);
void action4_effect_then_chain(struct ActorObj *obj);
void finish_child_chain(struct ActorObj *obj);
void obj_place_part_then_step(struct ActorObj *obj);
void wait_timer_then_stop(struct ActorObj *obj);
void action_by_owner_slot_then_wait(struct ActorObj *obj);
void wait_index_then_timer(struct ActorObj *obj);
void action2_then_spawn_child(struct ActorObj *obj);
void stop_when_pose_active(struct ActorObj *obj);
void timer_then_wait_child(struct ActorObj *obj);
void wait_child_then_count(struct ActorObj *obj);

#endif /* GUARD_ACTOR_ANCHOR_SLIDE_H */
