#ifndef GUARD_ACTOR_SPEED_MOVE_H
#define GUARD_ACTOR_SPEED_MOVE_H

#include "global.h"

struct Actor;

/* Speed-move actors: spawn of slot sprites, timed hops and falls, scroll-outs, and the start of the anchor
 * slide. */

void spawn_child_and_arm(struct Actor *obj);
void start_move_to_part_target(struct Actor *obj);
void wait_timer_then_move(struct Actor *obj);
void spawn_slot_sprite(struct Actor *obj);
void handle_group_mode(struct Actor *obj);
void move_by_velocity(struct Actor *obj);
void accelerate_height(struct Actor *obj);
void wait_timer_then_place(struct Actor *obj);
s32 obj_setup_and_place(struct Actor *obj, struct Actor *partner, s32 kind);
void reset_height_motion(struct Actor *obj);
void spawn_child_and_place(struct Actor *obj);
void place_and_move_fixed(struct Actor *obj);
void timer_spawn_grandchild(struct Actor *obj);
void obj_fall_and_split(struct Actor *obj);
void anim_track_slot(struct Actor *obj);
void move_by_speed_xy(struct Actor *obj);
void move_by_speed_then_land(struct Actor *obj);
void scroll_obj_out(struct Actor *obj);
s32 roll_action_chance(struct Actor *obj, struct Actor *target, s32 kind);
s32 bind_part_then_step(struct Actor *obj, struct Actor *part, s32 kind);
void scroll_obj_out_and_free(struct Actor *obj);
void timer_then_step_2b35(struct Actor *obj);
void timer_30_when_idle(struct Actor *obj);
void count_dx_and_notify(struct Actor *obj);
s32 lookup_part_b_then_step(struct Actor *obj, struct Actor *partner, s32 kind);
void remove_child_and_move(struct Actor *obj);
void timer_then_anim5(struct Actor *obj);
s32 arm_slot_anim_2f_then_follow(struct Actor *obj);
s32 arm_slot_anim_2f_then_step_2e0d(struct Actor *obj);
void slot_anim_2f_then_follow(struct Actor *obj);
void slot_anim_2f_then_step_2e0d(struct Actor *obj);
void slot_follow_move(struct Actor *obj);
void slide_to_anchor_start(struct Actor *obj);
void action16_when_index_zero(struct Actor *obj);
void begin_fx_wait(struct Actor *obj);
void advance_offset_then_notify(struct Actor *obj);
void pose_action15_then_exit(struct Actor *obj);

#endif /* GUARD_ACTOR_SPEED_MOVE_H */
