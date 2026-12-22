#ifndef GUARD_SCENE_SCENE_OBJ_STATES_H
#define GUARD_SCENE_SCENE_OBJ_STATES_H

#include "global.h"

struct Actor;

/* Scene object state handlers: node chains, waves and orbits, placement on owners, and thrown-object
 * flights. */

void obj_spawn_part_chain(struct Actor *obj);
void obj_layout_node_chain(struct Actor *obj);
void obj_place_at_owner_target(struct Actor *obj);
void obj_anim_6_or_9_unless_held(struct Actor *obj);
u32 obj_choose_state_by_stored_x(struct Actor *obj);
s32 callback_return_1(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_motion_then_place_part(struct Actor *obj);
void obj_anim_11_or_12(struct Actor *obj);
void obj_stop_anim_if_active(struct Actor *obj);
void obj_anim_15_or_16(struct Actor *obj);
void obj_place_at_scene_offset(struct Actor *obj);
void obj_anim_10_or_11_if_active(struct Actor *obj);
void obj_anim_4_or_7_if_active(struct Actor *obj);
void node_chain_obj_release_when_idle(struct Actor *obj);
void obj_place_at_slot_offset(struct Actor *obj);
void obj_wait_motion_then_flags(struct Actor *obj);
void obj_wave_step_a(struct Actor *obj);
void obj_wave_step_b(struct Actor *obj);
void obj_update_orbit_pos(struct Actor *obj);
void obj_countdown_then_place(struct Actor *obj);
void obj_anim6_spawn_child(struct Actor *obj);
void obj_random_chance_or_wait(struct Actor *obj);
void obj_spawn_and_place_part(struct Actor *obj);
void obj_place_by_owner_kind(struct Actor *part);
s32 obj_lookup_slot_or_place(struct Actor *part, struct Actor *hitter, s32 kind);
void obj_anim_c_link_pair(struct Actor *obj);
void obj_wait_blend_then_detach(struct Actor *obj);
void obj_wait_scene_b4_then_anim4(struct Actor *obj);
void obj_spawn_two_linked(struct Actor *obj, void *owner, s32 dx, s32 dy, s32 dz, s32 level, void *state);
void obj_set_motion_from_keys(struct Actor *obj, u32 speed, u32 b);
u32 obj_blend_position(struct Actor *obj);
void obj_start_anim4_if_active(struct Actor *obj);
void obj_wait_scene_mode(struct Actor *obj);
void obj_place_owner_target_a(struct Actor *obj);
void obj_place_owner_target_b(struct Actor *obj);
void obj_anim_d_if_timer(struct Actor *obj);
void obj_phase_countdown(struct Actor *obj);
void obj_place_scene_target(struct Actor *obj);
void obj_link_owner_part(struct Actor *obj);
void obj_anim_d_if_active(struct Actor *obj);
void obj_anim1_for_slot(struct Actor *obj);
void world_set_link_callback(void (*callback)(struct Actor *obj));
s32 obj_link_or_cancel(struct Actor *obj, struct Actor *partner, s32 kind);
s32 callback_return_0(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_start_scene_move(struct Actor *obj);
u32 sprite_state_pair_c(struct Actor *obj);
u32 obj_start_stored_xy(struct Actor *obj);
u32 obj_start_anim9(struct Actor *obj);
void obj_timer_anim5(struct Actor *obj);
void obj_anim_stop_timer_up(struct Actor *obj);
void obj_place_fixed_a(struct Actor *obj);
void obj_release_when_idle_a(struct Actor *obj);
void obj_anim_e_if_active(struct Actor *obj);
void obj_place_stored_xy(struct Actor *obj);
void callback_noop(struct Actor *obj);
void obj_place_scene_anim_c(struct Actor *obj);
void obj_idle_anim_b_part(struct Actor *obj);
void obj_anim9_slot_value(struct Actor *obj);
void obj_anim6_owner_flag(struct Actor *obj);
void obj_place_scene_hold(struct Actor *obj);
void obj_idle_anim_b(struct Actor *obj);
void obj_idle_anim_3(struct Actor *obj);
void obj_detach_from_scene(struct Actor *obj);
void obj_release_when_idle_c(struct Actor *obj);
void obj_wait_world_then_flags(struct Actor *obj);
void obj_move_toward_owner(struct Actor *obj);
void obj_release_when_idle_b(struct Actor *obj);
void obj_place_part_timer(struct Actor *obj);
void obj_set_scene_state(struct Actor *obj);
void obj_track_scene_part(struct Actor *obj);
void obj_timer_anim_6(struct Actor *obj);
void obj_place_part_mode_anim7(struct Actor *obj);
void obj_scene_move_or_stop(struct Actor *obj);
void obj_spawn_child(struct Actor *obj);
void obj_setup_motion_from_scene(struct Actor *obj);
void obj_motion_step_a(struct Actor *obj);
void obj_motion_step_b(struct Actor *obj);
void obj_place_sprite_part(struct Actor *obj);
s32 obj_query_contact_step(struct Actor *obj, struct Actor *other, s32 kind);
void obj_stop_anim_clear_cb(struct Actor *obj);
s32 obj_link_flag_set(struct Actor *obj, struct Actor *other, s32 kind);
void obj_phase_wait_idle(struct Actor *obj);
void obj_anim_mode5_timer3(struct Actor *obj);
u32 sprite_state_chain_f(struct Actor *obj);
u32 sprite_state_scene_mode4(struct Actor *obj);
u32 sprite_state_scene_mode0(struct Actor *obj);
void obj_anim_slot_15_16(struct Actor *obj);
void obj_timer_countdown_anim17(struct Actor *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_STATES_H */
