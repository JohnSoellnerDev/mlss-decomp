#ifndef GUARD_ACTOR_SPEED_MOVE_H
#define GUARD_ACTOR_SPEED_MOVE_H

#include "global.h"

struct ActorObj;
struct WaveObj;
struct PartnerObj;

/* Speed-move actors: spawn of slot sprites, timed hops and falls, scroll-outs, and the start of the anchor slide. */

void spawn_child_and_arm(struct WaveObj *obj);
void start_move_to_part_target(struct WaveObj *obj);
void wait_timer_then_move(struct WaveObj *obj);
void spawn_slot_sprite(struct WaveObj *obj);
void handle_group_mode(struct WaveObj *obj);
void move_by_velocity(struct WaveObj *obj);
void accelerate_height(struct WaveObj *obj);
void wait_timer_then_place(struct WaveObj *obj);
u32 obj_setup_and_place(struct WaveObj *obj);
void reset_height_motion(struct ActorObj *obj);
void spawn_child_and_place(struct ActorObj *obj);
void place_and_move_fixed(struct ActorObj *obj);
void timer_spawn_grandchild(struct ActorObj *obj);
void obj_fall_and_split(struct ActorObj *obj);
void anim_track_slot(struct ActorObj *obj);
void move_by_speed_xy(struct ActorObj *obj);
void move_by_speed_then_land(struct ActorObj *obj);
void scroll_obj_out(struct ActorObj *obj);
u32 roll_action_chance(struct ActorObj *obj, struct ActorObj *target);
u32 bind_part_then_step(struct ActorObj *obj, struct PartnerObj *part);
void scroll_obj_out_and_free(struct ActorObj *obj);
void timer_then_step_2b35(struct ActorObj *obj);
void timer_30_when_idle(struct ActorObj *obj);
void count_dx_and_notify(struct ActorObj *obj);
u32 lookup_part_b_then_step(struct ActorObj *obj);
void remove_child_and_move(struct ActorObj *obj);
void timer_then_anim5(struct ActorObj *obj);
s32 arm_slot_anim_2f_then_follow(struct ActorObj *obj);
s32 arm_slot_anim_2f_then_step_2e0d(struct ActorObj *obj);
void slot_anim_2f_then_follow(struct ActorObj *obj);
void slot_anim_2f_then_step_2e0d(struct ActorObj *obj);
void slot_follow_move(struct ActorObj *obj);
void slide_to_anchor_start(struct ActorObj *obj);
void action16_when_index_zero(struct ActorObj *obj);
void begin_fx_wait(struct ActorObj *obj);
void advance_offset_then_notify(struct ActorObj *obj);
void pose_action15_then_exit(struct ActorObj *obj);

#endif /* GUARD_ACTOR_SPEED_MOVE_H */
