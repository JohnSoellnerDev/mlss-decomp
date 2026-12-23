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
u32 glide_step_to_base(struct Actor *mover);
void start_jump_to_point(struct Actor *obj, s32 x, s32 y, s32 z, s32 peakH);
s32 contact_face(struct Actor *obj, struct Actor *other);

/* Moves obj on a straight line to the target it already has (8.8), at `speed` (8.8 pixels per frame);
 * motionLeft is 0 once it is there */
#define START_MOVE(obj, speed)      \
    {                               \
        (obj)->flags.absTarget = 1; \
        (obj)->motionSpeed = speed; \
        (obj)->motionStart = 0;     \
        start_motion(obj);          \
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
#define WALK_TO(obj, x, y, z, speed)  \
    {                                 \
        (obj)->targetX = (x);         \
        (obj)->targetY = (y);         \
        (obj)->targetZ = (z);         \
        (obj)->motionSpeed = (speed); \
        (obj)->flags.absTarget = 1;   \
        (obj)->motionStart = 0;       \
        start_motion(obj);            \
    }

#define MOVE_HOME(obj, speed) MOVE_TO(obj, (obj)->part->homeX, (obj)->part->homeY, (obj)->part->homeZ, speed)

/* The point that START_ARC and FLY_ARC start from, in pixels */
#define ARC_FROM_BASE(obj)                     \
    {                                          \
        (obj)->u.dx = TO_PIXELS((obj)->baseX); \
        (obj)->dy = TO_PIXELS((obj)->baseY);   \
        (obj)->dh = TO_PIXELS((obj)->baseZ);   \
    }
#define ARC_FROM_POS(obj)                     \
    {                                         \
        (obj)->u.dx = TO_PIXELS((obj)->posX); \
        (obj)->dy = TO_PIXELS((obj)->posY);   \
        (obj)->dh = TO_PIXELS((obj)->posZ);   \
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
        s32 distX = (obj)->targetX - PIXELS((obj)->u.dx);           \
        s32 distY = (obj)->targetY - PIXELS((obj)->dy);             \
        s32 frames = SQRT(distX * distX + distY * distY) / (speed); \
        s32 curve = (rise) / ((frames / 2) * (frames / 2));         \
                                                                    \
        SET_ARC(obj, curve, frames, distX, distY);                  \
    }

/* Moves an object along a jump over the ground: x and y after obj->timer frames */
#define ARC_MOVE(obj, moved)                                                                                \
    {                                                                                                       \
        (moved)->posX = ((obj)->work.arc.dx * (obj)->timer) / (obj)->work.arc.frames + PIXELS((obj)->u.dx); \
        (moved)->posY = ((obj)->work.arc.dy * (obj)->timer) / (obj)->work.arc.frames + PIXELS((obj)->dy);   \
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
        top = PIXELS((obj)->dh);                                \
        top += (rise);                                          \
        (obj)->posZ = drop + top;                               \
        (obj)->timer++;                                         \
    }

/* The same for a rise that is not a constant */
#define FLY_ARC_TO(obj, rise)                                                                       \
    {                                                                                               \
        s32 fromMiddle;                                                                             \
                                                                                                    \
        ARC_MOVE(obj, obj);                                                                         \
        fromMiddle = (obj)->timer - (obj)->work.arc.frames / 2;                                     \
        (obj)->posZ = fromMiddle * fromMiddle * (obj)->work.arc.curve + (rise) + PIXELS((obj)->dh); \
        (obj)->timer++;                                                                             \
    }

/* Jumps to a point with a horizontal speed that fades. The caller has a local s32 groundH. */
#define HOP_TO(obj, toX, toY, toZ, rise, speed)                                            \
    (obj)->targetX = (toX);                                                                \
    (obj)->targetY = (toY);                                                                \
    (obj)->targetZ = groundH = (toZ);                                                      \
    (obj)->ground = groundH;                                                               \
    (obj)->dhStep =                                                                        \
        jump_velocity(&(obj)->u.dx, &(obj)->dy, &(obj)->dh, (obj)->targetX - (obj)->baseX, \
                      (obj)->targetY - (obj)->baseY, groundH - (obj)->baseZ, rise, speed, FIXED(0.99), NULL)

/* Slows a speed down by factor / 256. The factor 0x100, which changes nothing, occurs too. */
#define DAMP(speed, factor) (speed) = (speed) * (factor) / 0x100

/* x brought nearer to goal by a tenth or a fifth of the distance */
#define A_TENTH_NEARER(x, goal) (((x) * 230 + (goal) * 26) / 256)
#define A_FIFTH_NEARER(x, goal) (((x) * 204 + (goal) * 52) / 256)

/* One frame of a jump that jump_velocity has set up; damp is the factor it was given */
#define HOP_FRAME(obj, damp)    \
    DAMP((obj)->u.dx, damp);    \
    DAMP((obj)->dy, damp);      \
    (obj)->dh += (obj)->dhStep; \
    apply_velocity(obj)

#endif /* GUARD_BATTLE_ACTOR_MOTION_H */
