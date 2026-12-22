#ifndef GUARD_ACTOR_LIGHT_CHASER_H
#define GUARD_ACTOR_LIGHT_CHASER_H

#include "global.h"

struct CartSpawn;
struct CartObj;
struct TileRing;

/* The light chaser of the second transition scene, which floats at hero A and vanishes in the light, and the
 * sign at the end of a level. */

struct CartObj *cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_boo_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
struct CartObj *cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_mario_sign_update(struct CartObj *obj, struct TileRing *ctx, u32 unused2, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LIGHT_CHASER_H */
