#ifndef GUARD_ACTOR_LIGHT_CHASER_H
#define GUARD_ACTOR_LIGHT_CHASER_H

#include "global.h"

struct TransSpawn;
struct TransObj;
struct TileRing;

/* The light chaser of the second transition scene, which floats at hero A and vanishes in the light, and the
 * sign at the end of a level. */

struct TransObj *trans_light_chaser_init(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
u32 trans_light_chaser_update(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg);
struct TransObj *trans_sign_init(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
u32 trans_sign_update(struct TransObj *obj, struct TileRing *ctx, u32 unused2, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LIGHT_CHASER_H */
