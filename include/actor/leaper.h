#ifndef GUARD_ACTOR_LEAPER_H
#define GUARD_ACTOR_LEAPER_H

#include "global.h"

struct DfeObj;
struct E080Obj;
struct Leaper;

/* Leaper that sways and then leaps at hero A, and the object that keeps hopping on its home spot. */

struct E080Obj *obj_init_e080(struct E080Obj *obj, u32 initArg, u16 kind);
u32 obj_behavior_e060(struct Leaper *obj, u32 ctx, u16 gravity, u32 unused3, u8 msg);
u32 obj_behavior_dfe0(struct DfeObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LEAPER_H */
