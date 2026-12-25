/* How actors move: planned jumps, straight lines and glides, and which side of an actor another one
 * touches. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

/* Plans a jump to a point (dx, dy) away and `height` above the start. `rise` is how high it goes, `speed` how
 * far it gets per frame along its path (8.8). The horizontal speed fades to damping / 256 every frame.
 * Returns the acceleration to add to *outVh each frame. */
static inline s32 plan_jump(u16 *outVx, u16 *outVy, u16 *outVh, s32 dx, s32 dy, s32 height, s32 dist,
                            s32 rise, s32 speed, s32 damping, s32 *outLandFrame)
{
    s32 fallPart;
    s32 apex;
    s32 pathSq;
    s32 path;
    s32 frames;
    s32 way; /* what a start speed of 1.0 covers in all frames */
    s32 framesLeft;
    s32 i;
    s32 frameSpeed;
    s32 frameProduct;
    s32 accel;

    fallPart = (rise * (rise / 2)) / 2 - (rise * (height / 2)) / 2;
    apex = rise + SQRT(fallPart) * 2;
    pathSq = ((apex * (apex / 2)) / 2) + (dist * (dist / 4)) / 4;
    path = SQRT(pathSq) * 4;
    *outVh = DIV(((speed * apex) << 1) + (path >> 1), path);
    frames = DIV(path + speed / 2, speed);

    way = 0;
    framesLeft = frames;
    do
    {
        frameSpeed = 0x4000;
        for (i = 0; i < framesLeft; i++)
            frameSpeed = (frameSpeed * damping) / 256;

        way += frameSpeed;
        framesLeft--;
    } while (framesLeft != 0);

    *outVx = DIV((dx << 14) + way / 2, way);
    *outVy = DIV((dy << 14) + way / 2, way);

    frameProduct = frames * (frames + 1);
    accel = DIV(2 * (height - (s16)*outVh * frames) + frameProduct / 2, frameProduct);
    if (outLandFrame != NULL)
        *outLandFrame = fall_frames((s16)*outVh, accel, height);

    return accel;
}

s32 jump_velocity(u16 *outVx, u16 *outVy, u16 *outVh, s32 dx, s32 dy, s32 height, s32 rise, s32 speed,
                  s32 damping, s32 *outLandFrame)
{
    s32 dist = SQRT(dx * dx + dy * dy);

    return plan_jump(outVx, outVy, outVh, dx, dy, height, dist, rise, speed, damping, outLandFrame);
}

/* The same with a rise above the higher end, of which high jumps get less (rise^(3/4)). */
s32 plan_jump_deltas_damped(u16 *outVx, u16 *outVy, u16 *outVh, s32 dx, s32 dy, s32 height, s32 rise,
                            s32 speed, s32 damping, s32 *outLandFrame)
{
    s32 dist = SQRT(dx * dx + dy * dy);

    if (height > 0)
        rise += height;
    rise = SQRT(rise * ((rise * TO_PIXELS(rise)) / 256));
    rise = SQRT(rise << 14);
    return plan_jump(outVx, outVy, outVh, dx, dy, height, dist, rise, speed, damping, outLandFrame);
}

/* Plans a jump like jump_velocity, but only its height: returns the acceleration and puts the start speed
 * into *outVelH. */
s32 plan_jump_axis(s32 *outLandFrame, s32 *outVelH, s32 distance, s32 height, s32 peak, s32 speed)
{
    s32 rise = SQRT((peak * (peak / 2)) / 2 - (peak * (height / 2)) / 2);
    s32 apex = peak + rise * 2;
    s32 path = SQRT((apex * (apex / 2)) / 2 + (distance * (distance / 4)) / 4);
    s32 frames;
    s32 gravity;
    s32 frameProduct;

    *outVelH = DIV(speed * apex * 16 + path / 2, path) << 3;
    frames = DIV(path * 4 + speed / 2, speed);
    frameProduct = frames * (frames + 1);
    gravity = DIV(((height << 8) - *outVelH * frames) * 2 + frameProduct / 2, frameProduct);
    *outLandFrame = fall_frames(*outVelH, gravity, height);

    return gravity;
}

/* One frame of a straight line: the part progress / motionLeft of the way that is left. Returns 1 at its
 * end. */
bool motion_step(struct Actor *m)
{
    s32 left = m->motionLeft;
    s32 dx = m->targetX - m->posX;
    s32 dy = m->targetY - m->posY;
    s32 dh = m->targetZ - m->posZ;
    s32 step = m->progress;

    if (left < step)
        step = left;
    if (dx != 0)
        m->posX += DIV(dx * step, left);
    if (dy != 0)
        m->posY += DIV(dy * step, left);
    if (dh != 0)
        m->posZ += DIV(dh * step, left);

    m->motionLeft -= step;
    if (m->motionLeft != 0)
        return false;
    return true;
}

/* Starts a straight line to the target, which is an offset unless absTarget is set. It takes motionStart
 * frames, or as many as motionSpeed needs. */
void start_motion(struct Actor *m)
{
    s32 index = m->motionStart << 8;
    s32 tx = m->targetX;
    s32 ty = m->targetY;
    s32 th = m->targetZ;

    if (!m->flags.arrived)
    {
        tx += m->posX;
        ty += m->posY;
        th += m->posZ;
    }

    m->targetX = tx;
    m->targetY = ty;
    m->targetZ = th;

    if (index == 0)
    {
        s32 len;

        tx = (tx - m->posX) / 4;
        ty = (ty - m->posY) / 4;
        th = (th - m->posZ) / 4;
        len = SQRT(tx * tx + ty * ty + th * th);
        index = DIV(len << 6, m->motionSpeed / 16);
    }

    m->motionLeft = index;
    m->flags.absTarget = 0;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->progress = FIXED(1);
}

/* How high a jump is with `left` of its PATH_END still to go: with dhStep on a curve, measured from its peak,
 * else on a straight line. */
static inline s32 jump_height_at(struct Actor *obj, s32 left)
{
    s32 height;

    if (obj->dhStep != 0)
    {
        s32 passed = PATH_END - left;
        s32 ground = obj->ground;
        s32 base = obj->targetZ;

        if (ground < 0)
        {
            s32 now = (obj->dhStep * (PATH_END - passed)) / PATH_END - ground;
            s32 full = obj->dhStep - ground;

            height = base - (ground * ground) / 256 - (full * full) / 256 + (now * now) / 256;
        }
        else
        {
            s32 now = (obj->dhStep * passed) / PATH_END - ground;

            height = base - (now * now) / 256;
        }
    }
    else
    {
        height = obj->targetZ - (obj->dh * left) / 4096;
    }

    return height;
}

/* One frame of a jump that start_jump_to_point has set up; progress counts down from PATH_END. Returns true
 * at its end. */
bool glide_step_to_base(struct Actor *mover)
{
    mover->progress -= mover->motionSpeed;
    if (mover->progress > 0)
    {
        s32 remaining = mover->progress;

        mover->posX = mover->targetX - (mover->u.dx * remaining) / 4096;
        mover->posY = mover->targetY - (mover->dy * remaining) / 4096;
        mover->posZ = jump_height_at(mover, remaining);
        return false;
    }

    mover->posX = mover->targetX;
    mover->posY = mover->targetY;
    mover->posZ = jump_height_at(mover, 0);
    mover->progress = 0;

    return true;
}

static inline void split_arc(s32 *total, s32 *riseRoot, s32 startZ, s32 endZ, s32 top)
{
    s32 rise;
    s32 fall;
    s32 flip = 0;

    if (top < startZ)
    {
        if (top < endZ)
        {
            top = startZ + endZ - top;
            flip = 1;
        }
        else
        {
            top = startZ;
        }
    }
    else if (top < endZ)
    {
        top = endZ;
    }

    fall = SQRT((top - endZ) << 8);
    rise = SQRT((top - startZ) << 8);
    *total = rise + fall;
    *riseRoot = rise;

    if (flip)
    {
        *total = -*total;
        *riseRoot = -*riseRoot;
    }
}

/* Starts a jump of 32 frames to (x, y, z), in pixels, over the height peakH; with a lower peakH it is a
 * straight line. The shape of the arc: ground is the square root of the rise, dhStep that of the rise plus
 * that of the fall (0: a straight line). */
void start_jump_to_point(struct Actor *obj, s32 x, s32 y, s32 z, s32 peakH)
{
    x <<= 8;
    y *= ONE_PIXEL;
    z <<= 8;
    peakH <<= 8;
    obj->targetX = x;
    obj->targetY = y;
    obj->u.dx = (x - obj->posX) / 4;
    obj->dy = (y - obj->posY) / 4;

    if (peakH < z || peakH < obj->posZ)
    {
        obj->targetZ = z;
        obj->dh = (z - obj->posZ) / 4;
        obj->dhStep = 0;
    }
    else
    {
        obj->targetZ = peakH;
        obj->dh = 0;
        split_arc(&obj->dhStep, &obj->ground, obj->posZ, z, obj->targetZ);
    }

    obj->progress = PATH_END;
    actor_set_glide_frames(obj, 32);
}

/* Where the hit box of the other one touches one's own (enum ContactFace). Each axis gives the gap between
 * the boxes and how fast they close; the axis with the shortest time to contact wins. */
s32 contact_face(struct Actor *obj, struct Actor *other)
{
    s8 *selfBox = &obj->boxMinX;
    s8 *otherBox = &other->boxMinX;
    s32 face;
    s32 selfRight;
    s32 selfLeft;
    s32 otherRight;
    s32 otherLeft;
    s32 gap;
    s32 approach;
    s32 newGap;
    s32 newApproach;
    s32 newFace;

    if (obj->sprite->oam.flipX)
    {
        selfRight = -selfBox[0];
        selfLeft = -selfBox[1];
    }
    else
    {
        selfRight = selfBox[1];
        selfLeft = selfBox[0];
    }

    if (other->sprite->oam.flipX)
    {
        otherRight = -otherBox[0];
        otherLeft = -otherBox[1];
    }
    else
    {
        otherRight = otherBox[1];
        otherLeft = otherBox[0];
    }

    /* x */
    gap = (other->baseX + PIXELS(otherLeft)) - (obj->baseX + PIXELS(selfRight));
    approach = (other->baseX - obj->baseX) - (other->posX - obj->posX);

    if (gap >= 0)
    {
        face = FACE_RIGHT;
    }
    else
    {
        gap = (obj->baseX + PIXELS(selfLeft)) - (other->baseX + PIXELS(otherRight));
        approach = -approach;
        face = FACE_NONE;

        if (gap >= 0)
            face = FACE_LEFT;
    }

    if (face != FACE_NONE && gap > approach)
        return 0;

    /* y */
    newGap = (other->baseY + PIXELS(otherBox[4])) - (obj->baseY + PIXELS(selfBox[5]));
    newApproach = (other->baseY - obj->baseY) - (other->posY - obj->posY);

    if (newGap >= 0)
    {
        newFace = FACE_FRONT;
    }
    else
    {
        newGap = (obj->baseY + PIXELS(selfBox[4])) - (other->baseY + PIXELS(otherBox[5]));
        newApproach = -newApproach;
        newFace = FACE_NONE;

        if (newGap >= 0)
            newFace = FACE_BACK;
    }

    if (newFace != FACE_NONE && newGap > newApproach)
        return 0;

    if (face == FACE_NONE && newFace == FACE_NONE)
    {
        approach = 0;
    }
    else if (gap * newApproach <= newGap * approach)
    {
        gap = newGap;
        approach = newApproach;
        face = newFace;
    }

    /* height */
    newGap = (other->baseZ + PIXELS(otherBox[2])) - (obj->baseZ + PIXELS(selfBox[3]));
    newApproach = (other->baseZ - obj->baseZ) - (other->posZ - obj->posZ);

    if (newGap >= 0)
    {
        newFace = FACE_TOP;
    }
    else
    {
        newGap = (obj->baseZ + PIXELS(selfBox[2])) - (other->baseZ + PIXELS(otherBox[3]));
        newApproach = -newApproach;
        newFace = FACE_NONE;

        if (newGap >= 0)
            newFace = FACE_BOTTOM;
    }

    if (newFace != FACE_NONE && newGap > newApproach)
        return 0;

    if (gap * newApproach <= newGap * approach)
        face = newFace;
    return face;
}
