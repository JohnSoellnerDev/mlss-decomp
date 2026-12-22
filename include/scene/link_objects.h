#ifndef GUARD_SCENE_LINK_OBJECTS_H
#define GUARD_SCENE_LINK_OBJECTS_H

#include "global.h"

struct Actor;

/* World link objects that join scene objects to their partners, with their effects and hand-over
 * callbacks. */

void obj_setup_world_links(struct Actor *obj);
void obj_timer_release_hold(struct Actor *obj);
void obj_spread_chain_to_hold(struct Actor *obj);
void world_link_a_setup(struct Actor *obj, u16 moveToTarget);
void world_link_b_setup(struct Actor *obj, u16 moveToTarget);
void obj_begin_effect(struct Actor *obj);
void obj_spawn_effect_part(struct Actor *obj);
void obj_circle_step(struct Actor *obj);
s32 obj_partner_step(struct Actor *obj, struct Actor *other, s32 kind);
void obj_finish_motion(struct Actor *obj);
void obj_release_when_motion_done(struct Actor *obj);
void obj_start_anim1_timer(struct Actor *obj);
void obj_stop_anim(struct Actor *obj);
s32 obj_link_to_partner(struct Actor *obj, struct Actor *partner, s32 kind);
s32 obj_claim_partner(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_place_target_a(struct Actor *obj);
void obj_place_target_b(struct Actor *obj);
void obj_remove_target(struct Actor *obj);
void obj_wait_target_anim6(struct Actor *obj);
void link_state_clear_idle(struct Actor *obj);
void obj_move_to_scene_target(struct Actor *obj);
void callback_noop_idle(struct Actor *obj);
void world_links_idle_step(struct Actor *obj);
u32 sprite_state_step_c(struct Actor *obj);
u32 obj_attach_to_scene(struct Actor *obj);
u32 scene_attach_mode1(struct Actor *obj);
u32 scene_attach_mode3(struct Actor *obj);
void obj_timer_show(struct Actor *obj);
void obj_close_if_free(struct Actor *obj);
void obj_begin_when_free(struct Actor *obj);
void obj_reset_when_free(struct Actor *obj);
void obj_wait_then_callback(struct Actor *obj);
void obj_begin_wait(struct Actor *obj);
void obj_select_callback(struct Actor *obj);
void world_links_release(struct Actor *obj);
void screen_helpers_obj_show_at(struct Actor *obj);
s32 obj_step_path(struct Actor *obj, struct Actor *partner, s32 kind);
void screen_helpers_obj_release_when_idle(struct Actor *obj);
void obj_clear_when_unflagged(struct Actor *obj);
void obj_end_wait(struct Actor *obj);
void obj_place_from_entry(struct Actor *obj);
void obj_unlink_if_flagged(struct Actor *obj);
void obj_start_if_free(struct Actor *obj);

#endif /* GUARD_SCENE_LINK_OBJECTS_H */
