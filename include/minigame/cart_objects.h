#ifndef GUARD_MINIGAME_CART_OBJECTS_H
#define GUARD_MINIGAME_CART_OBJECTS_H

#include "global.h"

struct CartObj;
struct CartSpawn;
struct TileRing;
struct Vec2;

enum SignState
{
    SIGN_IDLE = 0,
    SIGN_WATCH_BROS = 1,
    SIGN_WAIT_BROS = 2, /* both are past it, but still move */
    SIGN_LEVEL_END = 3,
};

#define SIGN_ANIM_ENDLESS      0x3B
#define SIGN_ANIM_DONE         0x2F
#define SIGN_ANIM_ENDLESS_DONE 0x3C

#define BOO_ANIM_CHASE 2
#define BOO_ANIM_LIT   7

enum BooState
{
    BOO_GONE = 0,
    BOO_CHASE = 2,
    BOO_FALL = 4,
    BOO_POOF = 5,
    BOO_IN_LIGHT = 6,
};

struct CartObj *cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_boo_update(struct CartObj *obj, struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
struct CartObj *cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_mario_sign_update(struct CartObj *obj, struct TileRing *ground, u32 unused2, u32 unused3, u8 msg);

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
u32 cart_cheep_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);
u32 cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);

enum GuideState
{
    GUIDE_STAND = 0,
    GUIDE_WALK = 1,
    GUIDE_JUMP_START = 2,
    GUIDE_JUMP_AIR = 3,
    GUIDE_JUMP_LAND = 4,
    GUIDE_WALK_PAST = 10 /* walking on after the jump, won't jump again */
};

void cart_guide_animate(struct CartObj *obj);
void cart_guide_follow_mario(struct CartObj *obj);

#endif /* GUARD_MINIGAME_CART_OBJECTS_H */
