#ifndef GUARD_BATTLE_ACTOR_MOTION_H
#define GUARD_BATTLE_ACTOR_MOTION_H

#include "global.h"
#include "battle/actor_inline.h"
#include "struct/map_units.h"
#include "system/ram_routines.h"

struct Actor;

s32 jump_velocity(u16 *outVx, u16 *outVy, u16 *outVh, s32 dx, s32 dy, s32 height, s32 rise, s32 speed,
                  s32 damping, s32 *outLandFrame);
s32 plan_jump_deltas_damped(u16 *outVx, u16 *outVy, u16 *outVh, s32 dx, s32 dy, s32 height, s32 rise,
                            s32 speed, s32 damping, s32 *outLandFrame);
s32 plan_jump_axis(s32 *outLandFrame, s32 *outVelH, s32 distance, s32 height, s32 peak, s32 speed);
bool motion_step(struct Actor *m);
void start_motion(struct Actor *m);
bool glide_step_to_base(struct Actor *mover);
void start_jump_to_point(struct Actor *obj, s32 x, s32 y, s32 z, s32 peakH);

#endif /* GUARD_BATTLE_ACTOR_MOTION_H */
