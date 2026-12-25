#ifndef GUARD_BATTLE_ENEMIES_ROOKIE_H
#define GUARD_BATTLE_ENEMIES_ROOKIE_H

#include "global.h"

struct Actor;
struct TaskNode;

enum RookieAction
{
    ROOKIE_STANDS = 0,
    ROOKIE_WALKS = 2,

    ROOKIE_FIRE_STARTS = 9,
    ROOKIE_BREATHES_IN = 10,
    ROOKIE_BENDS_FORWARD = 11, /* and opens his mouth */
    ROOKIE_BREATHES_FIRE = 12,

    ROOKIE_RAISES_HAMMER = 13, /* takes it out and holds it up behind him */
    ROOKIE_SWINGS_HAMMER = 14,
    ROOKIE_HAS_THROWN = 15,

    ROOKIE_LIGHTS_POPPLE = 19, /* breathes in, then fire */
    ROOKIE_FIRE_ENDS = 20,
    ROOKIE_THROW_REACHES_OUT = 21,
    ROOKIE_SLAM_REACHES_OUT = 22 /* for Popple, both */
};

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
s32 ghost_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void ghost_hammer_launch(struct Actor *obj);
void trail_hammer_launch(struct Actor *obj);
void rookie_hammer_end(struct Actor *obj);
void trail_hammer_deflected(struct Actor *obj);
s32 trail_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);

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

#endif /* GUARD_BATTLE_ENEMIES_ROOKIE_H */
