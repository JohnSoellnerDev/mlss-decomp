#ifndef GUARD_ACTOR_ACTOR_MOTION_H
#define GUARD_ACTOR_ACTOR_MOTION_H

#include "global.h"

struct Actor;

/* Actor jump solver, straight-line motion and glide steps, and the contact-face test between hit boxes. */

s32 jump_velocity(u16 *outVx, u16 *outVy, u16 *outVh, s32 targetX, s32 targetY, s32 startH, s32 airTime,
                  s32 gravity, s32 damping, s32 *extra);
s32 plan_jump_deltas_damped(u16 *outDx, u16 *outDy, u16 *outDh, s32 dX, s32 dY, s32 dH, s32 peak, s32 speed,
                            s32 damp, s32 *outLandFrame);
s32 plan_jump_axis(s32 *outLandFrame, s32 *outVelH, s32 distance, s32 height, s32 peak, s32 speed);
u8 motion_step(struct Actor *m);
void start_motion(struct Actor *m);
u32 glide_step_to_base(struct Actor *mover);
void start_jump_to_point(struct Actor *obj, s32 x, s32 y, s32 z, s32 peakH);
s32 contact_face(struct Actor *self, struct Actor *other);

/* Moves obj on a straight line to the target it already has (8.8), at `speed` (8.8 pixels per frame); motionLeft is 0
 * once it is there */
#define START_MOVE(obj, speed)           \
    {                                    \
        (obj)->flags.bits.absTarget = 1; \
        (obj)->motionSpeed = speed;      \
        (obj)->motionStart = 0;          \
        start_motion(obj);               \
    }

/* Moves obj on a straight line to (x, y, z) */
#define MOVE_TO(obj, x, y, z, speed) \
    {                                \
        (obj)->targetX = x;          \
        (obj)->targetY = y;          \
        (obj)->targetZ = z;          \
        START_MOVE(obj, speed);      \
    }

#endif /* GUARD_ACTOR_ACTOR_MOTION_H */
