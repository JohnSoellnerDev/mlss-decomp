#ifndef GUARD_ACTOR_LEAPER_H
#define GUARD_ACTOR_LEAPER_H

#include "global.h"

struct CartSpawn;
struct CartObj;

/* The Cheep Cheep and the battery of the mine cart game. */

enum CheepState
{
    CHEEP_IDLE = 0,
    CHEEP_SWAY = 1,
    CHEEP_LEAP = 2,
};

#define CHEEP_ANIM_LEAP 0x35

enum BatteryState
{
    BATTERY_IDLE = 0,
    BATTERY_HOP = 1,
    BATTERY_LEFT = 2,
};

#define BATTERY_JUMP_SPEED -500

struct CartObj *cart_cheep_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_cheep_update(struct CartObj *obj, u32 ctx, u16 gravity, u32 unused3, u8 msg);
u32 cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LEAPER_H */
