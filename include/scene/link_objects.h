#ifndef GUARD_SCENE_LINK_OBJECTS_H
#define GUARD_SCENE_LINK_OBJECTS_H

#include "global.h"

struct MenuSpriteObj;
struct LinkObj;

/* World link objects that join scene objects to their partners, with their effects and hand-over
 * callbacks. */

void obj_setup_world_links(struct LinkObj *obj);
void obj_timer_release_hold(struct LinkObj *obj);
void obj_spread_chain_to_hold(struct LinkObj *obj);
void world_link_a_setup(struct LinkObj *obj, u16 moveToTarget);
void world_link_b_setup(struct LinkObj *obj, u16 moveToTarget);
void obj_begin_effect(struct LinkObj *obj);
void obj_spawn_effect_part(struct LinkObj *obj);
void obj_circle_step(struct LinkObj *obj);
u32 obj_partner_step(struct LinkObj *obj, struct LinkObj *other);
void obj_finish_motion(struct LinkObj *obj);
void obj_release_when_motion_done(struct LinkObj *obj);
void obj_start_anim1_timer(struct LinkObj *obj);
void obj_stop_anim(struct LinkObj *obj);
u32 obj_link_to_partner(struct LinkObj *obj, struct LinkObj *partner);
u32 obj_claim_partner(struct LinkObj *obj, struct LinkObj *partner);
void obj_place_target_a(struct LinkObj *obj);
void obj_place_target_b(struct LinkObj *obj);
void obj_remove_target(struct LinkObj *obj);
void obj_wait_target_anim6(struct LinkObj *obj);
void link_state_clear_idle(struct LinkObj *obj);
void obj_move_to_scene_target(struct LinkObj *obj);
void callback_noop_idle(struct LinkObj *obj);
void world_links_idle_step(struct LinkObj *obj);
u32 sprite_state_step_c(struct LinkObj *obj);
u32 obj_attach_to_scene(struct LinkObj *obj);
u32 scene_attach_mode1(struct LinkObj *obj);
u32 scene_attach_mode3(struct LinkObj *obj);
void obj_timer_show(struct LinkObj *obj);
void obj_close_if_free(struct LinkObj *obj);
void obj_begin_when_free(struct LinkObj *obj);
void obj_reset_when_free(struct LinkObj *obj);
void obj_wait_then_callback(struct LinkObj *obj);
void obj_begin_wait(struct MenuSpriteObj *obj);
void obj_select_callback(struct MenuSpriteObj *obj);
void world_links_release(struct MenuSpriteObj *obj);
void screen_helpers_obj_show_at(struct MenuSpriteObj *obj);
u32 obj_step_path(struct MenuSpriteObj *obj, u32 partner);
void screen_helpers_obj_release_when_idle(struct MenuSpriteObj *obj);
void obj_clear_when_unflagged(struct MenuSpriteObj *obj);
void obj_end_wait(struct MenuSpriteObj *obj);
void obj_place_from_entry(struct MenuSpriteObj *obj);
void obj_unlink_if_flagged(struct MenuSpriteObj *obj);
void obj_start_if_free(struct MenuSpriteObj *obj);

#endif /* GUARD_SCENE_LINK_OBJECTS_H */
