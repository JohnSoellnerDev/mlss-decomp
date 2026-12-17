#ifndef GUARD_ACTOR_MAP_OBJ_ORBIT_H
#define GUARD_ACTOR_MAP_OBJ_ORBIT_H

#include "global.h"

struct ActorObj;
struct MapObj;

/* Orbit actors: the wait, move and slide states of map objects, and the chain head's orbit, slide and drop moves. */

void map_view_map_obj_setup_sprites(struct MapObj *obj);
void slide_in_step(struct MapObj *obj);
void slide_out_step(struct MapObj *obj);
void map_obj_hide_step(struct MapObj *obj);
u32 set_obj_callback_0805e648(struct MapObj *obj);
void map_obj_begin_move(struct MapObj *obj);
void map_obj_wait_index(struct MapObj *obj);
void map_obj_wait_ready(struct MapObj *obj);
void map_obj_place_and_count(struct MapObj *obj);
void map_obj_count_down(struct MapObj *obj);
void map_obj_action5_spawn(struct MapObj *obj);
void map_obj_orbit_out(struct MapObj *obj);
void map_obj_aim_down(struct MapObj *obj);
void map_obj_orbit_wait(struct MapObj *obj);
void map_obj_fall(struct MapObj *obj);
void map_obj_slide_left(struct MapObj *obj);
void map_obj_orbit_dy_down(struct MapObj *obj);
void map_obj_orbit_dy_reset(struct MapObj *obj);
void map_obj_slide_by_angle(struct MapObj *obj);
void map_obj_orbit_dh_down(struct MapObj *obj);
void map_obj_orbit_dh_reset(struct MapObj *obj);
void map_obj_slide_drop(struct MapObj *obj);
void map_obj_slide_fast_left(struct MapObj *obj);
void map_obj_orbit_dh_hold(struct MapObj *obj);
void map_obj_orbit_dh_turn(struct MapObj *obj);
void map_obj_slide_in_x(struct MapObj *obj);
void map_obj_drift_y(struct MapObj *obj);
void map_obj_drift_x(struct ActorObj *obj);
void obj_orbit_place(struct ActorObj *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt);
void map_obj_place_from_offsets(struct ActorObj *obj);
void obj_set_sprite_offsets(struct ActorObj *obj, s32 x, s32 y, s32 h, s32 depthOfs);
void map_obj_settle(struct ActorObj *obj);
s32 unknown_part_steps_0805fde4(struct ActorObj *obj);
s32 map_obj_wait_mode1(struct ActorObj *obj);
s32 map_obj_wait_mode0(struct ActorObj *obj);
void map_obj_settle_count(struct ActorObj *obj);
void map_obj_wait_action2(struct ActorObj *obj);
void map_obj_place_at_base(struct ActorObj *obj);
void map_obj_action4_wait(struct ActorObj *obj);

#endif /* GUARD_ACTOR_MAP_OBJ_ORBIT_H */
