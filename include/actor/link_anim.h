#ifndef GUARD_ACTOR_LINK_ANIM_H
#define GUARD_ACTOR_LINK_ANIM_H

#include "global.h"

struct ActorObj;
struct SpriteEntry;
struct SpriteObj;
struct Actor;

/* Link-animation actors: the pair-link shots and their hit handlers, plus the sprite callbacks that drive them. */

void countdown_set_anim_0b_place_part(struct ActorObj *obj);
void link_actor_pair_start(struct ActorObj *obj);
void countdown_phase_then_wait(struct ActorObj *obj);
void countdown_spawn_pair_link(struct ActorObj *obj);
void unlink_actor_pair(struct SpriteObj *shot);
void spawn_child_4025_adopt(struct SpriteObj *obj);
void ramp_values_then_remove(struct SpriteObj *obj);
void link_actor_if_free(struct SpriteObj *obj);
s32 update_positions_to_target(struct SpriteObj *obj);
void set_anim_14_spawn_child(struct SpriteObj *obj);
void tick_mode_and_remove_when_low(struct SpriteObj *shot);
s32 slot_step_or_remove(struct SpriteObj *shot, struct Actor *hero);
void timer_spawn_child_402f(struct SpriteObj *obj);
void pick_side_random_then_anim(struct SpriteObj *obj);
void spawn_child_4030_with_nodes(struct SpriteObj *obj);
u32 slot_place_and_move(struct SpriteObj *obj, u32 other);
void set_pose_halfword_and_link(struct SpriteObj *obj);
void set_anim_10_spawn_child_random(struct SpriteObj *obj);
void finish_when_no_target(struct SpriteObj *obj);
void toggle_mode_until_timer_done(struct SpriteObj *obj);
void spawn_child_4059_moving(struct SpriteObj *obj);
void start_child_at_main(struct SpriteObj *obj);
void timer_reset_pos_and_cb(struct SpriteObj *obj);
void end_without_target(struct SpriteObj *obj);
void start_timer_anim4(struct SpriteObj *obj);
void mode_counter_tick(struct SpriteObj *obj);
void start_anim1_if_no_target(struct SpriteObj *obj);
void set_cb_if_no_target(struct SpriteObj *obj);
void set_anim_by_alt_flag(struct SpriteObj *obj);
void anim0_clear_cb_if_active(struct SpriteObj *obj);
void remove_object(struct SpriteObj *obj);
u32 destroy_sprite_entry(struct SpriteEntry *entry, void *partner);
void scroll_queue_and_cull(struct SpriteObj *obj);
void scroll_and_cull(struct SpriteObj *obj);
void snap_to_world_slot(struct SpriteObj *obj);
void random_spawn_pos(struct SpriteObj *obj);
void set_anim1_mode4(struct SpriteObj *obj);
void anim0_clear_cb_if_active_b(struct SpriteObj *obj);
s32 actor_link_anim_minus1(void);
void remove_object_b(struct SpriteObj *obj);
void init_timer_slot(struct SpriteObj *obj);
void anim0_clear_cb_if_active_c(struct SpriteObj *obj);
void timer2_anim_d(struct SpriteObj *obj);
void remove_if_no_child(struct SpriteObj *obj);
void actor_link_anim_steps(struct SpriteObj *obj);
u32 sub_08079FC8(struct SpriteObj *obj);
u32 sub_08079FD4(struct SpriteObj *obj);
u32 sub_08079FE0(struct SpriteObj *obj);
u32 sub_08079FEC(struct SpriteObj *obj);
u32 sub_08079FF8(struct SpriteObj *obj);
u32 sub_0807A004(struct SpriteObj *obj);
u32 sub_0807A010(struct SpriteObj *obj);
u32 check_and_place(struct SpriteObj *obj, struct Actor *slot);
void place_child_and_clear(struct SpriteObj *obj);
void remove_if_active(struct SpriteObj *obj);
void set_anim_3_or_8(struct SpriteObj *obj);
void wait_child_then_pass_mode(struct SpriteObj *obj);
void set_anim_f_place(struct SpriteObj *obj);
void anim_from_phase_plus5(struct SpriteObj *obj);
void anim_15_place_2a58(struct SpriteObj *obj);
void anim_13_place_29d2(struct SpriteObj *obj);
void timer2_anim0(struct SpriteObj *obj);
void random_anim_by_mode(struct SpriteObj *obj);
void timer_anim_5_or_9(struct SpriteObj *obj);
void wait_child_anim12(struct SpriteObj *obj);
void anim16_timer6_mode0(struct SpriteObj *obj);
void anim_d_flagged(struct SpriteObj *obj);
void anim0_count(struct SpriteObj *obj);
void start_phase_anim_d(struct SpriteObj *obj);
void phase_step(struct SpriteObj *obj);

#endif /* GUARD_ACTOR_LINK_ANIM_H */
