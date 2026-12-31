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

u32 rookie_jump_hammer(struct Actor *obj);
u32 rookie_hammer(struct Actor *obj);
u32 rookie_jump_fire(struct Actor *obj);
u32 rookie_fire(struct Actor *obj);
u32 rookie_random(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_ROOKIE_H */
