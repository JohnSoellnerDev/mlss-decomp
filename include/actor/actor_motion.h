#ifndef GUARD_ACTOR_ACTOR_MOTION_H
#define GUARD_ACTOR_ACTOR_MOTION_H

#include "global.h"

struct Actor;

/* How actors move: planned jumps, straight lines and glides, and which side of an actor another one touches. */

s32 jump_velocity(u16 *outVx, u16 *outVy, u16 *outVh, s32 dx, s32 dy, s32 height, s32 rise, s32 speed,
                  s32 damping, s32 *outLandFrame);
s32 plan_jump_deltas_damped(u16 *outVx, u16 *outVy, u16 *outVh, s32 dx, s32 dy, s32 height, s32 rise,
                            s32 speed, s32 damping, s32 *outLandFrame);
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

/* MOVE_TO; the compiler makes another code of this order */
#define WALK_TO(obj, x, y, z, speed)     \
    {                                    \
        (obj)->targetX = (x);            \
        (obj)->targetY = (y);            \
        (obj)->targetZ = (z);            \
        (obj)->motionSpeed = (speed);    \
        (obj)->flags.bits.absTarget = 1; \
        (obj)->motionStart = 0;          \
        start_motion(obj);               \
    }

#define MOVE_HOME(obj, speed) MOVE_TO(obj, (obj)->part->homeX, (obj)->part->homeY, (obj)->part->homeZ, speed)

/* The point that START_ARC and FLY_ARC start from, in pixels */
#define ARC_FROM_BASE(obj)                  \
    {                                       \
        (obj)->u.dx = (obj)->baseX / 0x100; \
        (obj)->dy = (obj)->baseY / 0x100;   \
        (obj)->dh = (obj)->baseZ / 0x100;   \
    }
#define ARC_FROM_POS(obj)                  \
    {                                      \
        (obj)->u.dx = (obj)->posX / 0x100; \
        (obj)->dy = (obj)->posY / 0x100;   \
        (obj)->dh = (obj)->posZ / 0x100;   \
    }

/* What a jump over the ground needs: its curve (never 1, which would be too flat), frames and length */
#define SET_ARC(obj, curveVar, frameCount, distX, distY) \
    {                                                    \
        if (curveVar == 1)                               \
            curveVar = 2;                                \
        (obj)->work.arc.curve = -curveVar;               \
        (obj)->work.arc.frames = frameCount;             \
        (obj)->work.arc.dx = distX;                      \
        (obj)->work.arc.dy = distY;                      \
    }

/* Sets up a jump from (u.dx, dy) to the target; at half of the frames it is rise (8.8) above both ends. */
#define START_ARC(obj, rise, speed)                                 \
    {                                                               \
        s32 distX = (obj)->targetX - ((obj)->u.dx << 8);            \
        s32 distY = (obj)->targetY - ((obj)->dy << 8);              \
        s32 frames = SQRT(distX * distX + distY * distY) / (speed); \
        s32 curve = (rise) / ((frames / 2) * (frames / 2));         \
                                                                    \
        SET_ARC(obj, curve, frames, distX, distY);                  \
    }

/* Moves an object along a jump over the ground: x and y after obj->timer frames */
#define ARC_MOVE(obj, moved)                                                                               \
    {                                                                                                      \
        (moved)->posX = ((obj)->work.arc.dx * (obj)->timer) / (obj)->work.arc.frames + ((obj)->u.dx << 8); \
        (moved)->posY = ((obj)->work.arc.dy * (obj)->timer) / (obj)->work.arc.frames + ((obj)->dy << 8);   \
    }

/* One frame of that jump, with the same rise */
#define FLY_ARC(obj, rise)                                      \
    {                                                           \
        s32 fromMiddle;                                         \
        s32 drop;                                               \
        s32 top;                                                \
                                                                \
        ARC_MOVE(obj, obj);                                     \
        fromMiddle = (obj)->timer - (obj)->work.arc.frames / 2; \
        drop = fromMiddle * fromMiddle * (obj)->work.arc.curve; \
        top = (obj)->dh << 8;                                   \
        top += (rise);                                          \
        (obj)->posZ = drop + top;                               \
        (obj)->timer++;                                         \
    }

/* The same for a rise that is not a constant */
#define FLY_ARC_TO(obj, rise)                                                                      \
    {                                                                                              \
        s32 fromMiddle;                                                                            \
                                                                                                   \
        ARC_MOVE(obj, obj);                                                                        \
        fromMiddle = (obj)->timer - (obj)->work.arc.frames / 2;                                    \
        (obj)->posZ = fromMiddle * fromMiddle * (obj)->work.arc.curve + (rise) + ((obj)->dh << 8); \
        (obj)->timer++;                                                                            \
    }

/* Jumps to a point with a horizontal speed that fades. The caller has a local s32 groundH. */
#define HOP_TO(obj, toX, toY, toZ, rise, speed)                                            \
    (obj)->targetX = (toX);                                                                \
    (obj)->targetY = (toY);                                                                \
    (obj)->targetZ = groundH = (toZ);                                                      \
    (obj)->ground = groundH;                                                               \
    (obj)->dhStep =                                                                        \
        jump_velocity(&(obj)->u.dx, &(obj)->dy, &(obj)->dh, (obj)->targetX - (obj)->baseX, \
                      (obj)->targetY - (obj)->baseY, groundH - (obj)->baseZ, rise, speed, 0xFD, NULL)

/* Slows a speed down by factor / 256. The factor 0x100, which changes nothing, occurs too. */
#define DAMP(speed, factor) (speed) = (speed) * (factor) / 0x100

/* One frame of a jump that jump_velocity has set up; damp is the factor it was given */
#define HOP_FRAME(obj, damp)    \
    DAMP((obj)->u.dx, damp);    \
    DAMP((obj)->dy, damp);      \
    (obj)->dh += (obj)->dhStep; \
    apply_velocity(obj)

#endif /* GUARD_ACTOR_ACTOR_MOTION_H */
