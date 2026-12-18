#ifndef GUARD_ACTOR_ANIM_SETS_H
#define GUARD_ACTOR_ANIM_SETS_H

#include "global.h"

struct Actor;
struct Actor;
struct PartnerObj;

/* Animation-set actors: spawns of child actors and projectiles, phase animations, and countdown steps for their sets. */

void spawn_actor_children(struct Actor *obj);
void spawn_child_8031(struct Actor *obj);
void spawn_child_4046(struct Actor *obj);
void link_actors_when_ready(struct Actor *obj);
void spawn_child_4048_aim(struct Actor *obj);
void update_pose_index(struct Actor *obj);
u32 anim_sets_spawn_random_child(struct Actor *obj, u32 lastKindArg);
u32 move_to_target_if_found(struct Actor *obj, struct Actor *partner);
void step_move_and_finish(struct Actor *obj);
void step_link_or_countdown_a(struct Actor *obj);
void step_link_or_wait_b(struct Actor *obj);
void spawn_child_4049_move(struct Actor *obj);
void step_arc_move(struct Actor *obj);
void reset_anim_if_active_a(struct Actor *obj);
void step_countdown_then_select(struct Actor *obj);
void reset_anim_if_active_b(struct Actor *obj);
u32 link_place_and_remove(struct Actor *obj, struct PartnerObj *partner);
void place_and_remove_when_index_zero(struct Actor *obj);
void reset_anim_if_active_c(struct Actor *obj);
u32 step_countdown_notify_or_place(struct Actor *obj, struct Actor *other);
void step_timer_anim_then_remove(struct Actor *obj);
void step_remove_child_then_place(struct Actor *obj);
void step_start_child_anim(struct Actor *obj);
void step_countdown_place_then_wait(struct Actor *obj);
void set_anim_04_place_part(struct Actor *obj);
s32 step_goto_random_anim(struct Actor *obj);
s32 step_goto_anim_0d(struct Actor *obj);
s32 step_goto_remove_children(struct Actor *obj);
s32 step_goto_anim_0a(struct Actor *obj);
s32 step_init_timers(struct Actor *obj);
void step_random_anim_3_or_5(struct Actor *obj);
void set_anim_0d_place_part(struct Actor *obj);
void set_anim_0a_next(struct Actor *obj);
void step_remove_children_then_idle(struct Actor *obj);
void step_rise_until_height(struct Actor *obj);
void step_place_children_then_idle(struct Actor *obj);
void set_anim_06_place_part(struct Actor *obj);
void set_anim_02_place_part_24ba(struct Actor *obj);
void set_anim_0e_save_timer(struct Actor *obj);

#endif /* GUARD_ACTOR_ANIM_SETS_H */
