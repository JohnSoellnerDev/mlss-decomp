#ifndef GUARD_SCENE_LINK_OBJECTS_H
#define GUARD_SCENE_LINK_OBJECTS_H

#include "global.h"

struct MenuSpriteObj;
struct Obj;

/* World link objects that join scene objects to their partners, with their effects and hand-over callbacks. */

void obj_setup_world_links(struct Obj *obj);
void obj_timer_release_hold(struct Obj *obj);
void obj_spread_chain_to_hold(struct Obj *obj);
void world_link_a_setup(struct Obj *obj, u16 moveToTarget);
void world_link_b_setup(struct Obj *obj, u16 moveToTarget);
void obj_begin_effect(struct Obj *obj);
void obj_spawn_effect_part(struct Obj *obj);
void obj_circle_step(struct Obj *obj);
u32 obj_partner_step(struct Obj *obj, struct Obj *other);
void obj_finish_motion(struct Obj *obj);
void obj_release_when_motion_done(struct Obj *obj);
void obj_start_anim1_timer(struct Obj *obj);
void obj_stop_anim(struct Obj *obj);
u32 obj_link_to_partner(struct Obj *obj, struct Obj *partner);
u32 obj_claim_partner(struct Obj *obj, struct Obj *partner);
void obj_place_target_a(struct Obj *obj);
void obj_place_target_b(struct Obj *obj);
void obj_remove_target(struct Obj *obj);
void obj_wait_target_anim6(struct Obj *obj);
void link_state_clear_idle(struct Obj *obj);
void obj_move_to_scene_target(struct Obj *obj);
void callback_noop_idle(struct Obj *obj);
void world_links_idle_step(struct Obj *obj);
u32 sprite_state_step_c(struct Obj *obj);
u32 obj_attach_to_scene(struct Obj *obj);
u32 scene_attach_mode1(struct Obj *obj);
u32 scene_attach_mode3(struct Obj *obj);
void obj_timer_show(struct Obj *obj);
void obj_close_if_free(struct Obj *obj);
void obj_begin_when_free(struct Obj *obj);
void obj_reset_when_free(struct Obj *obj);
void obj_wait_then_callback(struct Obj *obj);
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
