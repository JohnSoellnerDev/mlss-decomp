/* Actor jump solver, straight-line motion and glide steps, and the contact-face test between hit
 * boxes. */

#include "global.h"
#include "struct/move_obj.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"

/* Solves a jump from height startH over the offset (targetX, targetY): from the air time, the
 * gravity and the per-frame damping, it works out the number of frames and the damped step sum, and
 * writes the per-frame velocities (outVx, outVy, outVh) that land it on the target. Returns the
 * gravity (per frame) the arc needs; extra, when not NULL, gets distance_step of the vertical
 * velocity, the gravity and startH. */
s32 jump_velocity(u16 *outVx, u16 *outVy, u16 *outVh, s32 targetX, s32 targetY, s32 startH, s32 airTime, s32 gravity, s32 damping, s32 *extra)
{
    s32 dist;
    s32 discriminant;
    s32 flightTime;
    s32 halfFtSq;
    s32 radicand;
    s32 scaledRoot;
    s32 steps;
    s32 dampSum;
    s32 stepsLeft;
    s32 i;
    s32 term;
    s32 triSteps;
    s32 accel;

    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(targetX * targetX + targetY * targetY);
    discriminant = (airTime * (airTime / 2)) / 2 - (airTime * (startH / 2)) / 2;
    flightTime = airTime + MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(discriminant) * 2;
    halfFtSq = (flightTime * (flightTime / 2)) / 2;
    radicand = halfFtSq + (dist * (dist / 4)) / 4;
    scaledRoot = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(radicand) * 4;
    *outVh = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((gravity * flightTime) << 1) + (scaledRoot >> 1), scaledRoot);
    steps = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(scaledRoot + gravity / 2, gravity);

    dampSum = 0;
    stepsLeft = steps;
    do
    {
        term = 0x4000;
        for (i = 0; i < stepsLeft; i++)
            term = (term * damping) / 0x100;
        dampSum += term;
        stepsLeft--;
    } while (stepsLeft != 0);

    *outVx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((targetX << 14) + dampSum / 2, dampSum);
    *outVy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((targetY << 14) + dampSum / 2, dampSum);

    triSteps = steps * (steps + 1);
    accel = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(2 * (startH - (s16)*outVh * steps) + triSteps / 2, triSteps);
    if (extra != NULL)
    {
        *extra = distance_step((s16)*outVh, accel, startH);
    }
    return accel;
}

s32 plan_jump_deltas_damped(u16 *outDx, u16 *outDy, u16 *outDh, s32 dX, s32 dY, s32 dH, s32 peak, s32 speed, s32 damp, s32 *outLandFrame)
{
    s32 dist;
    s32 riseSq;
    s32 apex;
    s32 apexSq;
    s32 pathSq;
    s32 pathX4;
    s32 frames;
    s32 travel;
    s32 left;
    s32 i;
    s32 decay;
    s32 frameProduct;
    s32 gravity;

    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dX * dX + dY * dY);
    if (dH > 0)
        peak += dH;
    peak = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(peak * ((peak * (peak / 0x100)) / 0x100));
    peak = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(peak << 14);
    riseSq = (peak * (peak / 2)) / 2 - (peak * (dH / 2)) / 2;
    apex = peak + MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(riseSq) * 2;
    apexSq = (apex * (apex / 2)) / 2;
    pathSq = apexSq + (dist * (dist / 4)) / 4;
    pathX4 = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(pathSq) * 4;
    *outDh = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((speed * apex) << 1) + (pathX4 >> 1), pathX4);
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(pathX4 + speed / 2, speed);

    travel = 0;
    left = frames;
    do
    {
        decay = 0x4000;
        for (i = 0; i < left; i++)
            decay = (decay * damp) / 0x100;
        travel += decay;
        left--;
    } while (left != 0);

    *outDx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dX << 14) + travel / 2, travel);
    *outDy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dY << 14) + travel / 2, travel);

    frameProduct = frames * (frames + 1);
    gravity = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(2 * (dH - (s16)*outDh * frames) + frameProduct / 2, frameProduct);
    if (outLandFrame != NULL)
    {
        *outLandFrame = distance_step((s16)*outDh, gravity, dH);
    }
    return gravity;
}

/* Plans a jump (like jump_velocity, along one axis): it covers `distance` at `speed` per frame,
   rises over `peak` and lands `height` above the start. Returns the gravity per frame, with the
   starting vertical speed in *outVelH and the frame it reaches `height` again (distance_step)
   in *outLandFrame. */
s32 plan_jump_axis(s32 *outLandFrame, s32 *outVelH, s32 distance, s32 height, s32 peak, s32 speed)
{
    s32 rise;
    s32 path;
    s32 frames;
    s32 gravity;
    s32 frameProduct;
    s32 apex;

    rise = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)((peak * (peak / 2)) / 2 - (peak * (height / 2)) / 2);
    apex = peak + rise * 2;
    path = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)((apex * (apex / 2)) / 2 + (distance * (distance / 4)) / 4);
    *outVelH = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * apex * 0x10 + path / 2, path) << 3;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(path * 4 + speed / 2, speed);
    frameProduct = frames * (frames + 1);
    gravity = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((height << 8) - *outVelH * frames) * 2 + frameProduct / 2, frameProduct);
    *outLandFrame = distance_step(*outVelH, gravity, height);
    return gravity;
}

struct MotionObj
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x79 - 0x1C];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 motionProgress; /* how much of index one frame of motion_step covers */
    s32 index;          /* motion left to the target: 0 = arrived */
    s32 tgtX;           /* where the motion ends */
    s32 tgtY;
    s32 tgtH;
};

/* One frame of a straight-line motion: moves x, y and h the fraction step / index of the way to the
   target (step = motionProgress, at most what's left) and takes step off index. Returns 1 once the
   target is reached, else 0. */
u8 motion_step(struct MotionObj *m)
{
    s32 left = m->index;
    s32 dx = m->tgtX - m->x;
    s32 dy = m->tgtY - m->y;
    s32 dh = m->tgtH - m->h;
    s32 step = m->motionProgress;

    if (left < step)
    {
        step = left;
    }
    if (dx != 0)
    {
        m->x += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * step, left);
    }
    if (dy != 0)
    {
        m->y += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * step, left);
    }
    if (dh != 0)
    {
        m->h += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dh * step, left);
    }
    m->index -= step;
    if (m->index != 0)
    {
        return 0;
    }
    return 1;
}

/* Starts a straight-line move of the motion object to its target. An offset target (flag 0x20 clear) is
   made absolute by adding the current position. With no preset duration (motionStart 0), the frame count
   is worked out from the distance and motionSpeed. Resets the speed and start, and the progress to 0x100. */
void start_motion(struct MotionObj *m)
{
    s32 index = m->motionStart << 8;
    s32 tx = m->tgtX;
    s32 ty = m->tgtY;
    s32 th = m->tgtH;

    if (!(m->flags & 0x20))
    {
        tx += m->x;
        ty += m->y;
        th += m->h;
    }
    m->tgtX = tx;
    m->tgtY = ty;
    m->tgtH = th;
    if (index == 0)
    {
        s32 len;

        /* quarter of the per-axis distance, then its length */
        tx = (tx - m->x) / 4;
        ty = (ty - m->y) / 4;
        th = (th - m->h) / 4;
        len = ((s32 (*)(s32))gMathRoutines)(tx * tx + ty * ty + th * th);
        index = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(len << 6, m->motionSpeed / 16);
    }
    m->index = index;
    *(s8 *)&m->flags &= ~0x20;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->motionProgress = 0x100;
}

static inline s32 move_obj_height(struct MoveObj *o, s32 tm)
{
    s32 h;

    if (o->phase != 0)
    {
        s32 inv = 0x4000 - tm;
        s32 u = o->unk98;
        s32 bh = o->baseH;

        if (u < 0)
        {
            s32 a = (o->phase * (0x4000 - inv)) / 0x4000 - u;
            s32 b = o->phase - u;

            h = bh - (u * u) / 0x100 - (b * b) / 0x100 + (a * a) / 0x100;
        }
        else
        {
            s32 x = (o->phase * inv) / 0x4000 - u;

            h = bh - (x * x) / 0x100;
        }
    }
    else
    {
        h = o->baseH - ((s16)o->velH * tm) / 0x1000;
    }
    return h;
}

// Steps an object's glide onto its base point: timer counts down by rate (from 0x4000), and the
// position is base - vel * timer / 0x1000, the height on an arc if phase is set (move_obj_height).
// Returns 1 once the timer runs out and the object sits on the base point, 0 while still moving.
u32 glide_step_to_base(u8 *obj)
{
    struct MoveObj *mover = (struct MoveObj *)obj;
    s32 remaining;

    mover->timer = mover->timer - mover->rate;
    if ((s16)mover->timer > 0)
    {
        remaining = (s16)mover->timer;
        mover->posY = mover->baseX - ((s16)mover->velX * remaining) / 0x1000;
        mover->posZ = mover->baseY - ((s16)mover->velY * remaining) / 0x1000;
        mover->posZB = move_obj_height(mover, remaining);
        return 0;
    }
    mover->posY = mover->baseX;
    mover->posZ = mover->baseY;
    mover->posZB = move_obj_height(mover, 0);
    mover->timer = 0;
    return 1;
}

#define POSE_FLIPPED 0x40 // Pose.flags11: drawn mirrored horizontally


/*
 * Starts a jump to (x, y, z), in pixels, that peaks at height peakH. A peak
 * below the landing or the current height makes it a straight move. Otherwise
 * unk94 / unk98 get the square roots of the fall and rise (the arc's shape for
 * the height curve). The move takes 0x20 frames (set_speed_from_divisor sets the speed).
 */
void start_jump_to_point(struct Actor *obj, s32 x, s32 y, s32 z, s32 peakH)
{
    s32 *arcTotal;
    s32 *arcRise;
    s32 startZ;
    s32 top;
    s32 fallRoot;
    s32 riseRoot;
    s32 flip;

    x <<= 8;
    y = y * 0x100;
    z <<= 8;
    peakH <<= 8;
    obj->targetX = x;
    obj->targetY = y;
    obj->dx = (x - obj->posX) / 4;
    obj->dy = (y - obj->posY) / 4;
    if (peakH < z || peakH < obj->posZ)
    {
        /* no arc: straight to the landing height */
        obj->targetZ = z;
        obj->dh = (z - obj->posZ) / 4;
        obj->dhStep = 0;
    }
    else
    {
        obj->targetZ = peakH;
        obj->dh = 0;
        arcTotal = &obj->dhStep;
        arcRise = &obj->ground;
        startZ = obj->posZ;
        top = obj->targetZ;
        flip = 0;
        if (top < startZ)
        {
            if (top < z)
            {
                top = startZ + z - top;
                flip = 1;
            }
            else
                top = startZ;
        }
        else if (top < z)
            top = z;
        /* gMathRoutines starts with the integer square root */
        fallRoot = ((s32 (*)(s32))gMathRoutines)((top - z) << 8);
        riseRoot = ((s32 (*)(s32))gMathRoutines)((top - startZ) << 8);
        *arcTotal = riseRoot + fallRoot;
        *arcRise = riseRoot;
        if (flip)
        {
            *arcTotal = -*arcTotal;
            *arcRise = -*arcRise;
        }
    }
    obj->progress = 0x4000;
    set_speed_from_divisor(obj, 0x20);
}

/* Returns the face code of the first axis on which the hit boxes of self and other touch (0 if they don't
 * meet): 1 and 2 are x faces, 3 and 4 height, 5 and 6 y. Each axis gives the gap between the boxes and how fast
 * they close; the axis with the shortest time to contact wins. */
s32 contact_face(struct Actor *self, struct Actor *other)
{
    s8 *selfBox = (s8 *)&self->unk44;
    s8 *otherBox = (s8 *)&other->unk44;
    s32 face;
    s32 selfLo;
    s32 selfHi;
    s32 otherLo;
    s32 otherHi;
    s32 gap;
    s32 approach;
    s32 gap2;
    s32 approach2;
    s32 face2;

    if (self->sprite->mirror & POSE_FLIPPED)
    {
        selfLo = -selfBox[0];
        selfHi = -selfBox[1];
    }
    else
    {
        selfLo = selfBox[1];
        selfHi = selfBox[0];
    }
    if (other->sprite->mirror & POSE_FLIPPED)
    {
        otherLo = -otherBox[0];
        otherHi = -otherBox[1];
    }
    else
    {
        otherLo = otherBox[1];
        otherHi = otherBox[0];
    }

    /* x */
    gap = (other->baseX + (otherHi << 8)) - (self->baseX + (selfLo << 8));
    approach = (other->baseX - self->baseX) - (other->posX - self->posX);
    if (gap >= 0)
    {
        face = 1;
    }
    else
    {
        gap = (self->baseX + (selfHi << 8)) - (other->baseX + (otherLo << 8));
        approach = -approach;
        face = 0;
        if (gap >= 0)
            face = 2;
    }
    if (face != 0 && gap > approach)
        return 0;

    /* y */
    gap2 = (other->baseY + (otherBox[4] << 8)) - (self->baseY + (selfBox[5] << 8));
    approach2 = (other->baseY - self->baseY) - (other->posY - self->posY);
    if (gap2 >= 0)
    {
        face2 = 5;
    }
    else
    {
        gap2 = (self->baseY + (selfBox[4] << 8)) - (other->baseY + (otherBox[5] << 8));
        approach2 = -approach2;
        face2 = 0;
        if (gap2 >= 0)
            face2 = 6;
    }
    if (face2 != 0 && gap2 > approach2)
        return 0;
    if (face == 0 && face2 == 0)
    {
        approach = 0;
    }
    else if (gap * approach2 <= gap2 * approach)
    {
        gap = gap2;
        approach = approach2;
        face = face2;
    }

    /* height */
    gap2 = (other->baseZ + (otherBox[2] << 8)) - (self->baseZ + (selfBox[3] << 8));
    approach2 = (other->baseZ - self->baseZ) - (other->posZ - self->posZ);
    if (gap2 >= 0)
    {
        face2 = 3;
    }
    else
    {
        gap2 = (self->baseZ + (selfBox[2] << 8)) - (other->baseZ + (otherBox[3] << 8));
        approach2 = -approach2;
        face2 = 0;
        if (gap2 >= 0)
            face2 = 4;
    }
    if (face2 != 0 && gap2 > approach2)
        return 0;
    if (gap * approach2 <= gap2 * approach)
        face = face2;
    return face;
}
