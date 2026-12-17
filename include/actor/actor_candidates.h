#ifndef GUARD_ACTOR_ACTOR_CANDIDATES_H
#define GUARD_ACTOR_ACTOR_CANDIDATES_H

#include "global.h"

struct Actor;
struct ActorObj;
struct ActorPart;
struct PartnerObj;
struct Rec;

extern struct Actor *gEffectFollower; /* the follower effect_from_table_obj last spawned (the attack hitbox) */

/* Actor link candidates and their pose tasks: attaching actors to record slots, arbitrating candidate pairs, and the motion and state-stack steps they run. */

void obj_step_velocity(struct Actor *obj);
void obj_attach(struct Actor *obj, struct Actor *owner, u32 entryIndex);
void obj_attach_entry(struct Actor *obj, struct Actor *owner, s32 index);
void obj_track_target(struct Actor *obj);
void obj_arrive_check(struct Actor *obj);
s32 obj_stop(struct Actor *obj);
void obj_slot_update(struct Actor *obj);
struct Actor *effect_from_table_obj(struct Actor *obj, u32 row);
void effect_follow(struct Actor *obj);
void obj_place_start(struct Actor *obj);
void obj_place_step(struct Actor *obj);
void obj_finish_placement(struct Actor *obj);
u32 lookup_part(); /* callers pass different numbers of arguments */
u32 lookup_slot(); /* callers pass different numbers of arguments */
void *find_lowest_order_pose(struct Actor *obj);
void arbitrate_candidates(struct Actor *owner);
void clear_candidate_pair(struct Actor *obj);
void schedule_pose_task(struct Actor *obj);
s32 state_clear_08087958(struct Actor *obj);
u32 lookup_link_slot(); /* callers pass different numbers of arguments */
u32 query_contact(); /* callers pass different numbers of arguments */
void start_placement(struct Actor *obj);
void timed_wait_step(struct Actor *obj);
void place_and_start_action5(struct Actor *obj, u32 heightStep, u32 offsets);
void candidate_dispatch(void);
void release_object_data(struct ActorPart *obj);
void motion_timed(struct Actor *obj, s32 action, s32 duration);
void obj_stop_step(struct Actor *obj);
void noop_state_08087c7c(struct Actor *obj);
s32 process_record_ring(struct Actor *obj);
void set_targets_from_record(struct Actor *obj);
void wait_for_index(struct Actor *obj);
void wait_pose_flag(struct Actor *obj);
void on_arrive(struct Actor *obj);
void poll_link_routine(struct Actor *obj);
void candidates_countdown_then_state(struct Actor *obj);
u32 search_frame_pairs(struct Actor *self, struct Actor *other);
struct Rec *candidate_for_slot(struct Rec *obj);
struct Rec *active_candidate(struct Rec *rec);
s32 height_from_frame_scale(struct Actor *obj);
void copy_pos_to_active_candidate(struct Actor *actor);
void set_progress(struct Actor *obj, s32 progress);
u32 tick_progress(struct Actor *obj);
u32 progress_is_zero(struct Actor *obj);
void set_speed_from_delta(struct Actor *obj, s32 speed);
void sub_08087FCC(struct Actor *obj, s32 divisor);
u8 advance_height(struct Actor *obj);
s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight);
u32 clamp_reflect_offsets(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v);
s32 distance_step(s32 x, s32 y, s32 z);
s32 distance_step_for_height(struct Actor *obj);
s32 move_step(u16 *outX, u16 *outY, u16 *outH, s32 dx, s32 dy, s32 dh, s32 speed);
s32 step_vector(u16 *outX, u16 *outY, s32 dx, s32 dy, s32 speed);
void mark_candidate_pair(struct Actor *obj);
void finish_step_and_place(struct Actor *obj);
void noop_state_080883dc(struct Actor *obj);
void timed_motion_done(struct Actor *obj);
void place_part_sprite(struct Actor *actor);
void stop_unless_flagged(struct Actor *obj);
void link_index_state(struct Actor *obj);
void start_rebuild(struct Actor *obj);
u8 step_motion(struct Actor *obj);
u32 step_motion_checked(struct Actor *obj);
u32 step_motion_scaled(struct Actor *obj);
u32 step_motion_d(struct Actor *obj);
void set_motion_start(struct Actor *obj, u32 speed);
void set_motion_offsets(struct Actor *obj, u32 value);
void set_motion_speed_aux(struct Actor *obj, u32 startSpeed, u32 accel);
void set_motion_from_value(struct Actor *obj, s32 value);
u8 candidates_advance_progress(struct Actor *actor);
void set_step_and_offsets(struct Actor *obj, s32 offsets, s32 heightStep);
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
u32 state_stack_advance_progress(struct Actor *obj);
void finish_rebuild(struct Actor *obj);
void start_action_5(struct Actor *obj);
void start_action_4(struct Actor *obj);
void enter_finish_flag(struct Actor *obj);
void enter_finish_rebuild(struct Actor *obj);
void start_action_6_if_posed(struct Actor *obj);
void finish_if_flagged(struct Actor *obj);
void finish_rebuild_checked(struct Actor *obj);
void approach_target(struct Actor *obj);
void snap_to_target(struct Actor *obj);
void setup_motion_from_owner(struct Actor *obj);
void timed_move_3000(struct Actor *obj);
void spawn_pose_child(struct Actor *obj);
void begin_countdown(struct Actor *obj);
void countdown_then_move_2800(struct Actor *obj);
void start_jump(struct Actor *obj);
void state_stack_fall_step(struct Actor *obj);
void timed_move_3800(struct ActorObj *obj);
void set_target_from_records(struct ActorObj *obj);
void spawn_child_with_offsets(struct ActorObj *obj);
void offset_and_move_child(struct ActorObj *obj);
s32 contact_step_79e4(struct ActorObj *body, struct ActorObj *other, s32 kind);
u32 contact_step_75bc(struct ActorObj *obj, struct ActorObj *other);
void tick_timer_then_move(struct ActorObj *obj);
void setup_motion_with_callbacks(struct ActorObj *obj);
void timed_move_3400(struct ActorObj *obj);
void drift_step(struct ActorObj *obj);
void wait_then_spawn_part(struct ActorObj *obj);
void drift_settle(struct ActorObj *obj);
void wait_then_spawn_part_short(struct ActorObj *obj);
void drift_settle_short(struct ActorObj *obj);
void count_down_then_idle(struct ActorObj *obj);
void bounce_step(struct ActorObj *obj);
s32 part_step_start_drift(struct ActorObj *obj);
u32 find_link_slot_6c(struct ActorObj *obj, u32 a, u32 b);
u32 find_part_6c(struct ActorObj *obj, u32 a, u32 b);
u32 link_pair_6c(struct ActorObj *obj, struct PartnerObj *a, u32 b);
s32 enter_start_move_3400(struct ActorObj *obj);
void height_step_finish(struct ActorObj *obj);
void hit_react(struct ActorObj *obj);
void wait_pose_then_index(struct ActorObj *obj);
void start_motion_by_owner_slot(struct ActorObj *obj);
s32 part_step_set_target(struct ActorObj *obj);
s32 part_step_start_move_3800(struct ActorObj *obj);
s32 part_step_start_move_2800(struct ActorObj *obj);
u32 approach_slot(struct ActorObj *obj, u32 other);
u32 approach_contact(struct ActorObj *obj, u32 other, u32 kind);
void slide_x_timed(struct ActorObj *obj);
void on_arrive_if_posed(struct ActorObj *obj);
s32 arm_spawn_after_motion(struct ActorObj *obj);
s32 part_step_start_move_3000(struct ActorObj *obj);
s32 part_step_move_toward_owner(struct ActorObj *obj);
s32 part_step_clear_state(struct ActorObj *obj);
s32 part_step_noop(struct ActorObj *obj);
s32 part_step_prep_idle(struct ActorObj *obj);
void start_drift(struct ActorObj *obj);
void start_move_3400(struct ActorObj *obj);
void owner_slot_actions(struct ActorObj *obj);
void start_move_3800(struct ActorObj *obj);
void start_move_2800(struct ActorObj *obj);
void fly_step_cull(struct ActorObj *obj);
void slide_left_cull(struct ActorObj *obj);
void start_move_3000(struct ActorObj *obj);
void move_toward_owner(struct ActorObj *obj);
void state_clear_0808a8c8(struct ActorObj *obj);
void noop_state_b(struct ActorObj *obj);
void prep_idle(struct ActorObj *obj);
void arm_timed_motion_art3(struct ActorObj *obj);
void arm_callbacks_then_jump(struct ActorObj *obj);
void arm_callbacks_then_countdown(struct ActorObj *obj);
u32 find_link_slot_81(struct ActorObj *obj, u32 a, u32 b);
u32 find_part_81(struct ActorObj *obj, u32 a, u32 b);
u32 link_pair_81(struct ActorObj *obj, struct PartnerObj *a, u32 b);
void arm_timed_motion_art6(struct ActorObj *obj);
void noop_state(struct ActorObj *obj);
void prepare_jump(struct ActorObj *obj);

#endif /* GUARD_ACTOR_ACTOR_CANDIDATES_H */
