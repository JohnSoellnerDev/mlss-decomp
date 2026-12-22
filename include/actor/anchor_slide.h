#ifndef GUARD_ACTOR_ANCHOR_SLIDE_H
#define GUARD_ACTOR_ANCHOR_SLIDE_H

#include "global.h"

struct Actor;

/* Anchor-slide actors: dives to the owner, orbiting chains, the rotating duo and the spawn of linked child
 * chains. */

void spawn_child_at_base(struct Actor *obj);
void timer_then_target_from_owner(struct Actor *obj);
void prepare_slide_timing(struct Actor *obj);
void slide_step(struct Actor *obj);
void wait_timer_then_settle(struct Actor *obj);
void start_slide_to_owner(struct Actor *obj);
void slide_step_with_pose(struct Actor *obj);
void hover_bob_step(struct Actor *obj);
void settle_to_data_target(struct Actor *obj);
void step_child_chain(struct Actor *obj);
void step_child_chain_b(struct Actor *obj);
void spawn_orbit_chain(struct Actor *obj);
void rotate_duo_step(struct Actor *obj);
void spawn_child_chain(struct Actor *obj);
void wait_scene_objects_then_timer(struct Actor *obj);
void orbit_step_action1(struct Actor *obj);
void orbit_step_action2(struct Actor *obj);
void orbit_step_finish(struct Actor *obj);
s32 lookup_then_finish(struct Actor *obj, struct Actor *partner, s32 kind);
void timer_down_then_step(struct Actor *obj);
void count_frames_then_timer(struct Actor *obj);
void chain_then_wait_counters(struct Actor *obj);
void link_owner_then_wait(struct Actor *obj);
s32 lookup_then_slide(struct Actor *obj, struct Actor *partner, s32 kind);
void notify_when_index_zero(struct Actor *obj);
s32 lookup_then_notify(struct Actor *obj, struct Actor *partner, s32 kind);
s32 notify_effect_unlink_finish(struct Actor *obj, struct Actor *partner, s32 kind);
void wait_counter_then_finish(struct Actor *obj);
void finish_when_index_zero(struct Actor *obj);
void settle_to_owner_data(struct Actor *obj);
void pose_action0_then_idle(struct Actor *obj);
u32 step_goto_action4_chain(struct Actor *obj);
u32 random_scale_then_next(struct Actor *obj);
u32 init_counter_then_next(struct Actor *obj);
u32 step_goto_action2_spawn(struct Actor *obj);
void action6_effect_event(struct Actor *obj);
void wait_child_then_next(struct Actor *obj);
void action4_effect_then_chain(struct Actor *obj);
void finish_child_chain(struct Actor *obj);
void obj_place_part_then_step(struct Actor *obj);
void wait_timer_then_stop(struct Actor *obj);
void action_by_owner_slot_then_wait(struct Actor *obj);
void wait_index_then_timer(struct Actor *obj);
void action2_then_spawn_child(struct Actor *obj);
void stop_when_pose_active(struct Actor *obj);
void timer_then_wait_child(struct Actor *obj);
void wait_child_then_count(struct Actor *obj);

#endif /* GUARD_ACTOR_ANCHOR_SLIDE_H */
