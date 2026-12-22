#ifndef GUARD_ACTOR_LIGHT_CHASER_H
#define GUARD_ACTOR_LIGHT_CHASER_H

#include "global.h"

struct CartSpawn;
struct CartObj;
struct TileRing;

/* The Boo of the mine cart game and the sign at the end of Mario's track. */

enum SignState
{
    SIGN_IDLE = 0,
    SIGN_WATCH_BROS = 1,
    SIGN_WAIT_BROS = 2, /* both are past it, but still move */
    SIGN_LEVEL_END = 3,
};

#define SIGN_ANIM_ENDLESS 0x3B
#define SIGN_ANIM_DONE 0x2F
#define SIGN_ANIM_ENDLESS_DONE 0x3C

struct CartObj *cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_boo_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
struct CartObj *cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_mario_sign_update(struct CartObj *obj, struct TileRing *ctx, u32 unused2, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LIGHT_CHASER_H */
