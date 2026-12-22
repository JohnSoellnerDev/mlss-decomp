#ifndef GUARD_ACTOR_LEAPER_H
#define GUARD_ACTOR_LEAPER_H

#include "global.h"

struct TransSpawn;
struct TransObj;

/* Leaper that sways and then leaps at hero A, and the object that keeps hopping on its home spot. */

struct TransObj *obj_init_e080(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
u32 obj_behavior_e060(struct TransObj *obj, u32 ctx, u16 gravity, u32 unused3, u8 msg);
u32 obj_behavior_dfe0(struct TransObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LEAPER_H */
