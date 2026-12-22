#ifndef GUARD_ACTOR_FALL_STATES_H
#define GUARD_ACTOR_FALL_STATES_H

#include "global.h"

struct Actor;
struct TaskNode;

/* Rookie's own attacks: fire and a hammer, each from the ground or out of a jump. The two hammers leave their
 * afterimages in two ways: copies that fly behind, or sprites that a task releases. */

void rookie_jump_fire_breathe(struct Actor *obj);
void rookie_jump_fire_fall(struct Actor *obj);
void rookie_hammer_throw(struct Actor *obj);
void trail_hammer_spawn_next(struct Actor *obj);
void trail_hammer_fly(struct Actor *obj);
void rookie_jump_hammer_throw(struct Actor *obj);
void rookie_jump_hammer_fall(struct Actor *obj);
void ghost_hammer_fly(struct Actor *obj);
void ghost_hammer_deflected(struct Actor *obj);
void rookie_breathe_fire(struct Actor *obj);
void rookie_fire_fly(struct Actor *obj);
void afterimage_task(struct TaskNode *task);
s32 ghost_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void ghost_hammer_launch(struct Actor *obj);
void trail_hammer_launch(struct Actor *obj);
void rookie_hammer_end(struct Actor *obj);
void trail_hammer_deflected(struct Actor *obj);
s32 trail_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
u32 rookie_jump_hammer(struct Actor *obj);
u32 rookie_hammer(struct Actor *obj);
u32 rookie_jump_fire(struct Actor *obj);
u32 rookie_fire(struct Actor *obj);
u32 rookie_random(struct Actor *obj);
void rookie_jump_hammer_start(struct Actor *obj);
void rookie_hammer_start(struct Actor *obj);
void rookie_jump_fire_start(struct Actor *obj);
void rookie_fire_start(struct Actor *obj);
void rookie_jump_hammer_crouch(struct Actor *obj);
void rookie_hammer_take_out(struct Actor *obj);
void rookie_jump_fire_open_mouth(struct Actor *obj);
void rookie_fire_open_mouth(struct Actor *obj);
void rookie_jump_hammer_jump(struct Actor *obj);
void rookie_hammer_swing(struct Actor *obj);
void rookie_jump_fire_inhale(struct Actor *obj);
void rookie_fire_inhale(struct Actor *obj);
void rookie_jump_fire_jump(struct Actor *obj);
void rookie_fire_aim(struct Actor *obj);
void rookie_fire_breathe(struct Actor *obj);
void rookie_fire_end(struct Actor *obj);

#endif /* GUARD_ACTOR_FALL_STATES_H */
