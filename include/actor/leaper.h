#ifndef GUARD_ACTOR_LEAPER_H
#define GUARD_ACTOR_LEAPER_H

#include "global.h"

struct CartSpawn;
struct CartObj;

/* The leaper of the second transition scene, which jumps out of the water at hero A, and the battery that hops
 * on its spot. */

struct CartObj *cart_cheep_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 cart_cheep_update(struct CartObj *obj, u32 ctx, u16 gravity, u32 unused3, u8 msg);
u32 cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LEAPER_H */
