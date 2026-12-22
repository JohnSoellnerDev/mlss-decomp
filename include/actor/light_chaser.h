#ifndef GUARD_ACTOR_LIGHT_CHASER_H
#define GUARD_ACTOR_LIGHT_CHASER_H

#include "global.h"

struct TransSpawn;
struct TransObj;
struct TileRing;

/* Light chaser that floats towards hero A, and the marker on the bros' path. */

struct TransObj *obj_init_e380(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
u32 obj_behavior_e360(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                      u8 msg);
struct TransObj *obj_init_e100(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
u32 obj_behavior_e0e0(struct TransObj *obj, struct TileRing *ctx, u32 unused2, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LIGHT_CHASER_H */
