#ifndef GUARD_ACTOR_LEAPER_H
#define GUARD_ACTOR_LEAPER_H

#include "global.h"

struct TransSpawn;
struct TransObj;

/* The leaper of the second transition scene, which jumps out of the water at hero A, and the battery that hops
 * on its spot. */

struct TransObj *trans_leaper_init(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
u32 trans_leaper_update(struct TransObj *obj, u32 ctx, u16 gravity, u32 unused3, u8 msg);
u32 trans_battery_update(struct TransObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LEAPER_H */
