#ifndef GUARD_ACTOR_HERO_CHASERS_H
#define GUARD_ACTOR_HERO_CHASERS_H

#include "global.h"

struct CartObj;

/* The two bats of the mine cart game. */

/* Animations of both bats */
#define BAT_ANIM_STUNNED 1
#define BAT_ANIM_FLY 4

enum GroundBatState
{
    GROUND_BAT_GONE,
    GROUND_BAT_KNOCKED, /* flies away from Mario */
    GROUND_BAT_STUNNED,
    GROUND_BAT_HANG,
    GROUND_BAT_FALL,
    GROUND_BAT_GLIDE, /* over the floor at Mario */
    GROUND_BAT_DONE,
};

enum HomingBatState
{
    HOMING_BAT_GONE,
    HOMING_BAT_CHASE,
    HOMING_BAT_WAIT,
    HOMING_BAT_KNOCKED,
    HOMING_BAT_STUNNED,
    HOMING_BAT_DONE,
};

u32 cart_ground_bat_update(struct CartObj *obj, void *view, u16 gravity, u32 unused, u32 msg);
u32 cart_homing_bat_update(struct CartObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg);

#endif /* GUARD_ACTOR_HERO_CHASERS_H */
