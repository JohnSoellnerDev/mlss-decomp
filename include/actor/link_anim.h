#ifndef GUARD_ACTOR_LINK_ANIM_H
#define GUARD_ACTOR_LINK_ANIM_H

#include "global.h"

struct Actor;
struct Actor;
struct SpriteEntry;
struct LinkShot;

/* Link-animation actors: the pair-link shots and their hit handlers, plus the sprite callbacks that drive them. */

void countdown_set_anim_0b_place_part(struct Actor *obj);
void link_actor_pair_start(struct Actor *obj);
void countdown_phase_then_wait(struct Actor *obj);
void countdown_spawn_pair_link(struct Actor *obj);
void unlink_actor_pair(struct LinkShot *shot);
void spawn_child_4025_adopt(struct LinkShot *obj);
void ramp_values_then_remove(struct LinkShot *obj);
void link_actor_if_free(struct LinkShot *obj);
s32 update_positions_to_target(struct LinkShot *obj);
void set_anim_14_spawn_child(struct LinkShot *obj);
void tick_mode_and_remove_when_low(struct LinkShot *shot);
s32 slot_step_or_remove(struct LinkShot *shot, struct Actor *hero);
void timer_spawn_child_402f(struct LinkShot *obj);
void pick_side_random_then_anim(struct LinkShot *obj);
void spawn_child_4030_with_nodes(struct LinkShot *obj);
u32 slot_place_and_move(struct LinkShot *obj, u32 other);
void set_pose_halfword_and_link(struct LinkShot *obj);
void set_anim_10_spawn_child_random(struct LinkShot *obj);
void finish_when_no_target(struct LinkShot *obj);
void toggle_mode_until_timer_done(struct LinkShot *obj);
void spawn_child_4059_moving(struct LinkShot *obj);
void start_child_at_main(struct LinkShot *obj);
void timer_reset_pos_and_cb(struct LinkShot *obj);
void end_without_target(struct LinkShot *obj);
void start_timer_anim4(struct LinkShot *obj);
void mode_counter_tick(struct LinkShot *obj);
void start_anim1_if_no_target(struct LinkShot *obj);
void set_cb_if_no_target(struct LinkShot *obj);
void set_anim_by_alt_flag(struct LinkShot *obj);
void anim0_clear_cb_if_active(struct LinkShot *obj);
void remove_object(struct LinkShot *obj);
u32 destroy_sprite_entry(struct LinkShot *obj, void *partner);
void scroll_queue_and_cull(struct LinkShot *obj);
void scroll_and_cull(struct LinkShot *obj);
void snap_to_world_slot(struct LinkShot *obj);
void random_spawn_pos(struct LinkShot *obj);
void set_anim1_mode4(struct LinkShot *obj);
void anim0_clear_cb_if_active_b(struct LinkShot *obj);
s32 actor_link_anim_minus1(void);
void remove_object_b(struct LinkShot *obj);
void init_timer_slot(struct LinkShot *obj);
void anim0_clear_cb_if_active_c(struct LinkShot *obj);
void timer2_anim_d(struct LinkShot *obj);
void remove_if_no_child(struct LinkShot *obj);
void actor_link_anim_steps(struct LinkShot *obj);
u32 shot_set_cb_anim15(struct LinkShot *obj);
u32 shot_set_cb_anim13(struct LinkShot *obj);
u32 shot_set_cb_start_child(struct LinkShot *obj);
u32 shot_set_cb_clear_child(struct LinkShot *obj);
u32 shot_set_cb_wait_child(struct LinkShot *obj);
u32 shot_set_cb_anim_f(struct LinkShot *obj);
u32 set_cb_random_anim_mode(struct LinkShot *obj);
u32 check_and_place(struct LinkShot *obj, struct Actor *slot);
void place_child_and_clear(struct LinkShot *obj);
void remove_if_active(struct LinkShot *obj);
void set_anim_3_or_8(struct LinkShot *obj);
void wait_child_then_pass_mode(struct LinkShot *obj);
void set_anim_f_place(struct LinkShot *obj);
void anim_from_phase_plus5(struct LinkShot *obj);
void anim_15_place_2a58(struct LinkShot *obj);
void anim_13_place_29d2(struct LinkShot *obj);
void timer2_anim0(struct LinkShot *obj);
void random_anim_by_mode(struct LinkShot *obj);
void timer_anim_5_or_9(struct LinkShot *obj);
void wait_child_anim12(struct LinkShot *obj);
void anim16_timer6_mode0(struct LinkShot *obj);
void anim_d_flagged(struct LinkShot *obj);
void anim0_count(struct LinkShot *obj);
void start_phase_anim_d(struct LinkShot *obj);
void phase_step(struct LinkShot *obj);

#endif /* GUARD_ACTOR_LINK_ANIM_H */
