#ifndef GUARD_ACTOR_HERO_CHASERS_H
#define GUARD_ACTOR_HERO_CHASERS_H

#include "global.h"

struct BobObj;
struct HomingObj;

/* Bob and homing objects that chase hero A or are knocked away from it. */

u32 obj_behavior_e220(struct BobObj *obj, void *view, u16 gravity, u32 unused, u32 msg);
u32 obj_behavior_e1e0(struct HomingObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg);

#endif /* GUARD_ACTOR_HERO_CHASERS_H */
