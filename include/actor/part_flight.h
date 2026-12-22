#ifndef GUARD_ACTOR_PART_FLIGHT_H
#define GUARD_ACTOR_PART_FLIGHT_H

#include "global.h"

struct Actor;
struct PartTileTask;

/* Flight, launch, landing and rest states of parts. */

u32 set_state_motion_begin(struct Actor *obj);
void motion_begin(struct Actor *obj);
void motion_step_1(struct Actor *obj);
void motion_step_2(struct Actor *obj);
void motion_step_3(struct Actor *part);
void motion_end(struct Actor *obj);
void part_launch_a(struct Actor *obj);
void part_launch_b(struct Actor *obj);
void part_flight_a(struct Actor *shot);
void part_flight_b(struct Actor *shot);
void part_fall(struct Actor *shot);
void part_sink(struct Actor *part);
void part_settle(struct Actor *obj);
void part_rest_idle(struct Actor *obj);
void part_stop(struct Actor *obj);
void part_rest_idle_b(struct Actor *obj);
u32 set_state_part_wait_ready_8(struct Actor *obj);
u32 set_state_part_wait_ready_4(struct Actor *obj);
void part_wait_ready_8(struct Actor *obj);
void part_wait_ready_4(struct Actor *obj);
void part_hold_start(struct Actor *obj);
void part_hold_from_9c(struct Actor *obj);
void part_countdown_a(struct Actor *obj);
void part_countdown_b(struct Actor *obj);
void part_anim_wait(struct Actor *obj);
void part_launch_c(struct Actor *obj);
void part_track(struct Actor *obj);
s32 part_check_contact(struct Actor *obj, struct Actor *partner, s32 kind);
void part_land_check(struct Actor *part);
void part_owner_watch(struct Actor *obj);
void part_owner_idle(struct Actor *owner);
void part_owner_idle_b(struct Actor *obj);
u32 part_check_link(struct Actor *obj);
void part_offscreen(struct Actor *obj);
void part_unlinked_idle(struct Actor *obj);
void part_wait_ready_2(struct Actor *obj);
void part_setup_sprite(struct Actor *obj);
void part_motion_wait(struct Actor *obj);
void part_fly_drop(struct Actor *obj);
void part_refresh_tiles(struct PartTileTask *task);
void part_spawn_timed(struct Actor *obj);
void part_update_nodes(struct Actor *obj);
void enter_wait_index_state(struct Actor *obj);
void part_setup_render(struct Actor *obj);
void part_fade_2(struct Actor *obj);
void part_fade_3(struct Actor *obj);
void part_drop_wait(struct Actor *obj);
void obj_appear_sprite(struct Actor *obj);
void obj_init_unindexed(struct Actor *obj);
void obj_start_motion_when_idle(struct Actor *obj);
u32 obj_randomize_timer(struct Actor *obj);

#endif /* GUARD_ACTOR_PART_FLIGHT_H */
