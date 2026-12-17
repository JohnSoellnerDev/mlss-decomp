#ifndef GUARD_ACTOR_LIGHT_CHASER_H
#define GUARD_ACTOR_LIGHT_CHASER_H

#include "global.h"

struct E0E0Char;
struct E100Obj;
struct LightChaser;
struct TileObj;

/* Light chaser that floats towards hero A, and the marker on the bros' path. */

struct LightChaser *obj_init_e380(struct LightChaser *obj, u32 initArg, u16 kind);
u32 obj_behavior_e360(struct LightChaser *obj, u32 ctx, u16 gravity, u32 arg3, u8 msg);
struct E100Obj *obj_init_e100(struct E100Obj *obj, u32 initArg, u16 kind);
u32 obj_behavior_e0e0(struct E0E0Char *obj, struct TileObj *ctx, u32 unused2, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_LIGHT_CHASER_H */
