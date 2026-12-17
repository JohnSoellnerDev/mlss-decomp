#ifndef GUARD_ACTOR_PART_FLIGHT_H
#define GUARD_ACTOR_PART_FLIGHT_H

#include "global.h"

struct AppearObj;
struct Part;
struct PartTileTask;

/* Flight, launch, landing and rest states of parts. */

u32 set_state_motion_begin(struct Part *obj);
void motion_begin(struct Part *obj);
void motion_step_1(struct Part *obj);
void motion_step_2(struct Part *obj);
void motion_step_3(struct Part *part);
void motion_end(struct Part *obj);
void part_launch_a(struct Part *obj);
void part_launch_b(struct Part *obj);
void part_flight_a(struct Part *shot);
void part_flight_b(struct Part *shot);
void part_fall(struct Part *shot);
void part_sink(struct Part *part);
void part_settle(struct Part *obj);
void part_rest_idle(struct Part *obj);
void part_stop(struct Part *obj);
void part_rest_idle_b(struct Part *obj);
u32 set_state_part_wait_ready_8(struct Part *obj);
u32 set_state_part_wait_ready_4(struct Part *obj);
void part_wait_ready_8(struct Part *obj);
void part_wait_ready_4(struct Part *obj);
void part_hold_start(struct Part *obj);
void part_hold_from_9c(struct Part *obj);
void part_countdown_a(struct Part *obj);
void part_countdown_b(struct Part *obj);
void part_anim_wait(struct Part *obj);
void part_launch_c(struct Part *obj);
void part_track(struct Part *obj);
u32 part_check_contact(struct Part *obj);
void part_land_check(struct Part *part);
void part_owner_watch(struct Part *obj);
void part_owner_idle(struct Part *owner);
void part_owner_idle_b(struct Part *obj);
u32 part_check_link(struct Part *obj);
void part_offscreen(struct Part *obj);
void part_unlinked_idle(struct Part *obj);
void part_wait_ready_2(struct Part *obj);
void part_setup_sprite(struct Part *obj);
void part_motion_wait(struct Part *obj);
void part_fly_drop(struct Part *obj);
void part_refresh_tiles(struct PartTileTask *task);
void part_spawn_timed(struct Part *obj);
void part_update_nodes(struct Part *obj);
void enter_wait_index_state(struct AppearObj *obj);
void part_setup_render(struct AppearObj *obj);
void part_fade_2(struct AppearObj *obj);
void part_fade_3(struct AppearObj *obj);
void part_drop_wait(struct AppearObj *obj);
void obj_appear_sprite(struct AppearObj *obj);
void obj_init_unindexed(struct AppearObj *obj);
void obj_start_motion_when_idle(struct AppearObj *obj);
u32 obj_randomize_timer(struct AppearObj *obj);

#endif /* GUARD_ACTOR_PART_FLIGHT_H */
