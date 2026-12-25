#ifndef GUARD_BATTLE_ENEMIES_HERMIE_H
#define GUARD_BATTLE_ENEMIES_HERMIE_H

#include "global.h"

struct Actor;

void hermie_slam_wait(struct Actor *obj);
void hermie_slam_strike(struct Actor *obj);
void hermie_spit_shoot(struct Actor *obj);
void hermie_shot_aim(struct Actor *obj);
void hermie_shot_fly(struct Actor *obj);
s32 hermie_shot_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 hermie_shot_touch(struct Actor *obj, struct Actor *other, s32 face);

void hermie_spit_next(struct Actor *obj);
s32 hermie_claw_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
s32 hermie_claw_touch(struct Actor *obj, struct Actor *other, s32 face);

void hermie_slam_follow_through(struct Actor *obj);
void hermie_slam_switch(struct Actor *obj);
void hermie_slam_raise(struct Actor *obj);
u32 hermie_spit(struct Actor *obj);
u32 hermie_slam_other_claw(struct Actor *obj);

u32 hermie_slam(struct Actor *obj);
void hermie_spit_wait(struct Actor *obj);
void hermie_spit_start(struct Actor *obj);
void hermie_slam_end(struct Actor *obj);
void hermie_slam_start(struct Actor *obj);
void hermie_spit_open(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_HERMIE_H */
