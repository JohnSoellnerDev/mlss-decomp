#ifndef GUARD_SCENE_SCENE_OBJ_STATES_H
#define GUARD_SCENE_SCENE_OBJ_STATES_H

#include "global.h"

struct ActionObj;
struct Actor;
struct Obj;
struct SceneObj;

/* Scene object state handlers: node chains, waves and orbits, placement on owners, and thrown-object flights. */

void obj_spawn_part_chain(struct ActionObj *obj);
void obj_layout_node_chain(struct ActionObj *obj);
void obj_place_at_owner_target(struct ActionObj *obj);
void obj_anim_6_or_9_unless_held(struct ActionObj *obj);
u32 obj_choose_state_by_stored_x(struct ActionObj *obj);
u32 callback_return_1(void);
void obj_motion_then_place_part(struct ActionObj *obj);
void obj_anim_11_or_12(struct ActionObj *obj);
void obj_stop_anim_if_active(struct ActionObj *obj);
void obj_anim_15_or_16(struct ActionObj *obj);
void obj_place_at_scene_offset(struct ActionObj *obj);
void obj_anim_10_or_11_if_active(struct ActionObj *obj);
void obj_anim_4_or_7_if_active(struct ActionObj *obj);
void node_chain_obj_release_when_idle(struct ActionObj *obj);
void obj_place_at_slot_offset(struct ActionObj *obj);
void obj_wait_motion_then_flags(struct ActionObj *obj);
void obj_wave_step_a(struct ActionObj *obj);
void obj_wave_step_b(struct SceneObj *obj);
void obj_update_orbit_pos(struct SceneObj *obj);
void obj_countdown_then_place(struct SceneObj *obj);
void obj_anim6_spawn_child(struct SceneObj *obj);
void obj_random_chance_or_wait(struct SceneObj *obj);
void obj_spawn_and_place_part(struct SceneObj *obj);
void obj_place_by_owner_kind(struct SceneObj *part);
u32 obj_lookup_slot_or_place(struct SceneObj *part, struct SceneObj *hitter);
void obj_anim_c_link_pair(struct SceneObj *obj);
void obj_wait_blend_then_detach(struct SceneObj *obj);
void obj_wait_scene_b4_then_anim4(struct SceneObj *obj);
void obj_spawn_two_linked(struct SceneObj *obj, void *owner, s32 dx, s32 dy, s32 dz, s32 level, void *state);
void obj_set_motion_from_keys(struct SceneObj *obj, u32 speed, u32 b);
u32 obj_blend_position(struct SceneObj *obj);
void obj_start_anim4_if_active(struct SceneObj *obj);
void obj_wait_scene_mode(struct SceneObj *obj);
void obj_place_owner_target_a(struct SceneObj *obj);
void obj_place_owner_target_b(struct SceneObj *obj);
void obj_anim_d_if_timer(struct SceneObj *obj);
void obj_phase_countdown(struct SceneObj *obj);
void obj_place_scene_target(struct SceneObj *obj);
void obj_link_owner_part(struct SceneObj *obj);
void obj_anim_d_if_active(struct SceneObj *obj);
void obj_anim1_for_slot(struct SceneObj *obj);
void world_set_link_callback(void (*callback)(struct SceneObj *obj));
u32 obj_link_or_cancel(struct SceneObj *obj);
u32 callback_return_0(struct SceneObj *obj);
void obj_start_scene_move(struct SceneObj *obj);
u32 sprite_state_pair_c(struct SceneObj *obj);
u32 obj_start_stored_xy(struct SceneObj *obj);
u32 obj_start_anim9(struct SceneObj *obj);
void obj_timer_anim5(struct SceneObj *obj);
void obj_anim_stop_timer_up(struct SceneObj *obj);
void obj_place_fixed_a(struct SceneObj *obj);
void obj_release_when_idle_a(struct SceneObj *obj);
void obj_anim_e_if_active(struct SceneObj *obj);
void obj_place_stored_xy(struct SceneObj *obj);
void callback_noop(struct SceneObj *obj);
void obj_place_scene_anim_c(struct SceneObj *obj);
void obj_idle_anim_b_part(struct SceneObj *obj);
void obj_anim9_slot_value(struct SceneObj *obj);
void obj_anim6_owner_flag(struct SceneObj *obj);
void obj_place_scene_hold(struct SceneObj *obj);
void obj_idle_anim_b(struct SceneObj *obj);
void obj_idle_anim_3(struct SceneObj *obj);
void obj_detach_from_scene(struct SceneObj *obj);
void obj_release_when_idle_c(struct SceneObj *obj);
void obj_wait_world_then_flags(struct SceneObj *obj);
void obj_move_toward_owner(struct SceneObj *obj);
void obj_release_when_idle_b(struct SceneObj *obj);
void obj_place_part_timer(struct SceneObj *obj);
void obj_set_scene_state(struct SceneObj *obj);
void obj_track_scene_part(struct SceneObj *obj);
void obj_timer_anim_6(struct SceneObj *obj);
void obj_place_part_mode_anim7(struct SceneObj *obj);
void obj_scene_move_or_stop(struct SceneObj *obj);
void obj_spawn_child(struct Obj *obj);
void obj_setup_motion_from_scene(struct Obj *obj);
void obj_motion_step_a(struct Obj *obj);
void obj_motion_step_b(struct Obj *obj);
void obj_place_sprite_part(struct Obj *obj);
u32 obj_query_contact_step(struct Obj *obj, struct Actor *other, u32 kind);
void obj_stop_anim_clear_cb(struct Obj *obj);
u32 obj_link_flag_set(struct Obj *obj, struct Obj *other);
void obj_phase_wait_idle(struct Obj *obj);
void obj_anim_mode5_timer3(struct Obj *obj);
u32 sprite_state_chain_f(struct Obj *obj);
u32 sprite_state_scene_mode4(struct Obj *obj);
u32 sprite_state_scene_mode0(struct Obj *obj);
void obj_anim_slot_15_16(struct Obj *obj);
void obj_timer_countdown_anim17(struct Obj *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_STATES_H */
