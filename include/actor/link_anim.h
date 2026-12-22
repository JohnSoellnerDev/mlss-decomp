#ifndef GUARD_ACTOR_LINK_ANIM_H
#define GUARD_ACTOR_LINK_ANIM_H

#include "global.h"

struct Actor;
struct Actor;
struct Sprite;
struct Actor;

/* Link-animation actors: the pair-link shots and their hit handlers, plus the sprite callbacks that drive
 * them. */

void countdown_set_anim_0b_place_part(struct Actor *obj);
void link_actor_pair_start(struct Actor *obj);
void countdown_phase_then_wait(struct Actor *obj);
void countdown_spawn_pair_link(struct Actor *obj);
void unlink_actor_pair(struct Actor *shot);
void spawn_child_4025_adopt(struct Actor *obj);
void ramp_values_then_remove(struct Actor *obj);
void link_actor_if_free(struct Actor *obj);
s32 update_positions_to_target(struct Actor *obj);
void set_anim_14_spawn_child(struct Actor *obj);
void tick_mode_and_remove_when_low(struct Actor *shot);
s32 slot_step_or_remove(struct Actor *shot, struct Actor *hero, s32 kind);
void timer_spawn_child_402f(struct Actor *obj);
void pick_side_random_then_anim(struct Actor *obj);
void spawn_child_4030_with_nodes(struct Actor *obj);
s32 slot_place_and_move(struct Actor *obj, struct Actor *other, s32 kind);
void set_pose_halfword_and_link(struct Actor *obj);
void set_anim_10_spawn_child_random(struct Actor *obj);
void finish_when_no_target(struct Actor *obj);
void toggle_mode_until_timer_done(struct Actor *obj);
void spawn_child_4059_moving(struct Actor *obj);
void start_child_at_main(struct Actor *obj);
void timer_reset_pos_and_cb(struct Actor *obj);
void end_without_target(struct Actor *obj);
void start_timer_anim4(struct Actor *obj);
void mode_counter_tick(struct Actor *obj);
void start_anim1_if_no_target(struct Actor *obj);
void set_cb_if_no_target(struct Actor *obj);
void set_anim_by_alt_flag(struct Actor *obj);
void anim0_clear_cb_if_active(struct Actor *obj);
void remove_object(struct Actor *obj);
s32 destroy_sprite_entry(struct Actor *obj, struct Actor *partner, s32 kind);
void scroll_queue_and_cull(struct Actor *obj);
void scroll_and_cull(struct Actor *obj);
void snap_to_world_slot(struct Actor *obj);
void random_spawn_pos(struct Actor *obj);
void set_anim1_mode4(struct Actor *obj);
void anim0_clear_cb_if_active_b(struct Actor *obj);
s32 actor_link_anim_minus1(struct Actor *obj, struct Actor *partner, s32 kind);
void remove_object_b(struct Actor *obj);
void init_timer_slot(struct Actor *obj);
void anim0_clear_cb_if_active_c(struct Actor *obj);
void timer2_anim_d(struct Actor *obj);
void remove_if_no_child(struct Actor *obj);
void actor_link_anim_steps(struct Actor *obj);
u32 shot_set_cb_anim15(struct Actor *obj);
u32 shot_set_cb_anim13(struct Actor *obj);
u32 shot_set_cb_start_child(struct Actor *obj);
u32 shot_set_cb_clear_child(struct Actor *obj);
u32 shot_set_cb_wait_child(struct Actor *obj);
u32 shot_set_cb_anim_f(struct Actor *obj);
u32 set_cb_random_anim_mode(struct Actor *obj);
s32 check_and_place(struct Actor *obj, struct Actor *partner, s32 kind);
void place_child_and_clear(struct Actor *obj);
void remove_if_active(struct Actor *obj);
void set_anim_3_or_8(struct Actor *obj);
void wait_child_then_pass_mode(struct Actor *obj);
void set_anim_f_place(struct Actor *obj);
void anim_from_phase_plus5(struct Actor *obj);
void anim_15_place_2a58(struct Actor *obj);
void anim_13_place_29d2(struct Actor *obj);
void timer2_anim0(struct Actor *obj);
void random_anim_by_mode(struct Actor *obj);
void timer_anim_5_or_9(struct Actor *obj);
void wait_child_anim12(struct Actor *obj);
void anim16_timer6_mode0(struct Actor *obj);
void anim_d_flagged(struct Actor *obj);
void anim0_count(struct Actor *obj);
void start_phase_anim_d(struct Actor *obj);
void phase_step(struct Actor *obj);

#endif /* GUARD_ACTOR_LINK_ANIM_H */
