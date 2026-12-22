/* Starts and advances a field object's straight-line and timed moves. */

#include "global.h"
#include "struct/move_obj.h"
#include "struct/field_obj.h"
#include "struct/motion_bits.h"
#include "struct/sprite.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "field/obj_move.h"
#include "system/link_window.h"
#include "field/obj_motion.h"
#include "agb/libagbsyscall.h"
#include "struct/move_bits.h"

/* flags20D: the object moves on the ground plane only, its height is left alone */
#define MOVEOBJ_FLAT 0x40

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* v / d rounded to nearest (d a power of two) */
#define DIV_ROUND(v, d) ((v) / (d) + (((v) / ((d) / 2)) & 1))

/*
 * Starts moving obj in a straight line to pixel (x, y, z), or by (x, y, z) when relative == 1.
 * MOVE_BY_SPEED steps speedOrFrames (obj->moveSpeed when 0) every frame; MOVE_BY_FRAMES arrives
 * after speedOrFrames frames. Returns 0 when obj is already there, 1 when the move has started.
 */
u8 contacts_obj_start_move(struct MoveObj *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z,
                           u16 speedOrFrames)
{
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dxPixels;
    s32 dyPixels;
    s32 dzPixels;
    s32 angle;
    u16 speed;
    s32 flatX;
    s32 flatY;
    s32 tmp;
    s32 stepLen;

    x <<= 8;
    y <<= 8;
    z <<= 8;
    if (relative == 1)
    {
        x += obj->posX;
        y += obj->posY;
        z += obj->posZ + obj->posZB;
    }
    obj->startX = obj->posX;
    obj->startY = obj->posY;
    obj->startZ = obj->posZ + obj->posZB;
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = z;
    /* already there in whole pixels: nothing to do */
    if (obj->startX >> 8 == obj->targetX >> 8 && obj->startY >> 8 == obj->targetY >> 8)
    {
        if ((obj->flags20D & MOVEOBJ_FLAT) != 0 || (obj->startZ >> 8) == (z >> 8))
            return 0;
    }

    dx = obj->targetX - obj->startX;
    dy = obj->startY - obj->targetY;
    if ((obj->flags20D & MOVEOBJ_FLAT) == 0)
        dz = obj->targetZ - obj->startZ;
    else
        dz = 0;

    dxPixels = dx / 0x100;
    dyPixels = dy / 0x100;
    dzPixels = dz / 0x100;

    /* beyond 16 pixels the squares would overflow: work in whole pixels */
    if ((u32)(dx + 0x1000) > 0x2000 || dy < -0x1000 || dy > 0x1000 || dz < -0x1000 || dz > 0x1000)
    {
        dx = dxPixels;
        dy = dyPixels;
        dz = dzPixels;
    }

    angle = (u16)arc_tan2((s16)dy, (s16)dx);
    obj->heading = DIV_ROUND(angle, 0x100);

    if ((obj->flags20D & MOVEOBJ_FLAT) == 0)
    {
        tmp = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        angle = (u16)arc_tan2((s16)tmp, (s16)dz);
        obj->pitch = DIV_ROUND(angle, 0x100);
    }

    if (kind == MOVE_BY_SPEED)
    {
        if (speedOrFrames == 0)
            speed = obj->moveSpeed;
        else
            speed = speedOrFrames;

        if ((obj->flags20D & MOVEOBJ_FLAT) != 0)
        {
            s32 sv = (s16)speed;
            obj->unk2D8 = DIV_ROUND(gSineTable[obj->heading] * sv, 0x4000);
            obj->unk2DA = -DIV_ROUND(gCosineTable[obj->heading] * sv, 0x4000);
            obj->velZ = 0;
            ((struct Lo3 *)&obj->stepFlags)->lo3 = 4;
        }
        else
        {
            /* split the speed into ground and height parts by the pitch */
            s32 sv = (s16)speed;
            tmp = gSineTable[obj->heading] * sv;
            flatX = DIV_ROUND(tmp, 0x4000);
            obj->unk2D8 = DIV_ROUND(gCosineTable[obj->pitch] * flatX, 0x4000);
            tmp = gCosineTable[obj->heading] * sv;
            flatY = DIV_ROUND(tmp, 0x4000);
            obj->unk2DA = -DIV_ROUND(gCosineTable[obj->pitch] * flatY, 0x4000);
            obj->velZ = DIV_ROUND(gSineTable[obj->pitch] * sv, 0x4000);
            ((struct Lo3 *)&obj->stepFlags)->lo3 = 0;
        }
        obj->stepX = obj->unk2D8;
        obj->stepY = obj->unk2DA;
    }
    else
    {
        /* step = distance / frames */
        obj->moveFrames = speedOrFrames;
        tmp = MATH_ROUTINE(s32 (*)(s32),
                           iwram_sqrt)(dxPixels * dxPixels + dyPixels * dyPixels + dzPixels * dzPixels);
        tmp = (tmp << 8) / obj->moveFrames;
        stepLen = (s16)tmp;
        obj->stepX = (stepLen * gSineTable[obj->heading]) / 0x4000;
        obj->stepY = -((stepLen * gCosineTable[obj->heading]) / 0x4000);
    }

    obj->moveTimer = 0;
    ((struct Lo3 *)&obj->moveFlags)->lo3 = kind;
    return 1;
}

static inline u32 round_to_pixel(u32 v)
{
    return (v + ((v & 0x80) << 1)) & 0xFFFFFF00;
}

/* axis lock bits and an 8-bit shape index spanning bytes +0x2B7/+0x2B8 */
struct ObjShape2B7
{
    u8 filler0[0x2B7];
    u8 lock : 3;
    s32 shape : 8;
    u8 hi5 : 5;
} __attribute__((packed));

/* Starts a move of the object toward a target point (coordinates in whole units, <<8 internally).
   move_mode 4 moves over a fixed duration (speed), 3 derives the duration from the distance and speed.
   relative: the target is an offset from the object's current position. angle bends the path in an
   arc, its sign (direction) picks the side. Returns 1 if a move was started, 0 if there is nothing to move. */
u8 cell_motion_obj_move_toward_target(struct FieldObj *obj, u32 move_mode, u32 relative, s32 target_x,
                                      s32 target_y, s32 target_z, s32 skip_x, s32 skip_y, s32 skip_z,
                                      u16 scale_x, u16 scale_y, u16 scale_z, u16 angle, u16 speed,
                                      s32 direction, u32 target_slot)
{
    s32 dist_x;
    s32 dist_y;
    s32 dist_z;
    s32 arc_len;
    s32 frames;

    if (move_mode == 4 && angle == 0)
        return 0;
    target_x <<= 8;
    target_y <<= 8;
    target_z <<= 8;
    if (relative == 1)
    {
        target_x += obj->posX;
        target_y += obj->posY;
        target_z += obj->posZ + obj->zOffset;
    }
    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    obj->moveStartZ = obj->posZ + obj->zOffset;
    if (target_x == obj->moveStartX && target_y == obj->moveStartY && target_z == obj->moveStartZ)
        return 0;
    obj->pivotX = target_x;
    obj->pivotY = target_y;
    obj->pivotZ = target_z;
    if (direction >= 0)
        direction = 1;
    else
        direction = -1;
    obj->arcAngle = (angle * direction) << 8;
    obj->arcPos = 0;
    if (move_mode == 4)
    {
        obj->moveDuration = speed;
    }
    else
    {
        if (move_mode == 3)
        {
            if (speed == 0)
                speed = obj->moveSpeed;
            dist_x = (obj->pivotX - obj->moveStartX) * (0x100 - skip_x) / 0x100;
            dist_y = (obj->pivotY - obj->moveStartY) * (0x100 - skip_y) / 0x100;
            dist_z = (obj->pivotZ - obj->moveStartZ) * (0x100 - skip_z) / 0x100;
            arc_len =
                (MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dist_x * dist_x + dist_y * dist_y + dist_z * dist_z)
                 << 1) *
                0x3243;
            frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(arc_len, speed);
            speed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000000, frames);
        }
        obj->arcStep = speed * direction;
    }
    obj->moveTime = 0;
    ((struct MoveBits *)&obj->move.bytes.b2B5)->lo3 = move_mode;
    ((struct ObjShape2B7 *)obj)->shape = target_slot;
    store_record(obj->pivotVec, obj->moveStartX - target_x, obj->moveStartY - target_y,
                 (!(obj->flags.bytes.b20D & 0x40) && obj->jumpFrame == -1) ? obj->moveStartZ - target_z : 0,
                 skip_x, skip_y, skip_z, scale_x, scale_y, scale_z);
    return 1;
}

struct ShapeRef
{
    u8 filler0[0x0C];
    s32 a0C;
    s32 a10;
    s32 a14;
    s32 a18;
};

struct MoveBitsP
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
} __attribute__((packed));

struct ModeBits23P
{
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi4 : 4;
} __attribute__((packed));

void advance_obj_motion(struct FieldObj *obj, struct ShapeRef **shapes)
{
    s32 vx;
    s32 vy;
    s32 vz;
    s32 ang;
    s32 delta;

    if (obj->flags.bytes.b20C & 1)
    {
        if (obj->move.bytes.b2B5 & 7)
        {
            obj->moveTime++;
            switch ((u32)((struct MotionBits *)obj)->mode)
            {
            case 1:
                if (((((struct ObjShape2B7 *)obj)->lock ^ 1) & 1) != 0 && obj->moveDestX != obj->moveStartX)
                    obj->posX += obj->moveStepX;
                if (!(((struct MotionBits *)obj)->lock & 2) && obj->moveDestY != obj->moveStartY)
                    obj->posY += obj->moveStepY;
                if (!(((struct MotionBits *)obj)->lock & 4) && obj->moveDestZ != obj->moveStartZ &&
                    obj->jumpFrame == -1)
                    obj->zOffset += obj->moveStepZ;
                break;
            case 2:
                obj->posX = obj->moveStartX +
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                                (obj->moveDestX - obj->moveStartX) * obj->moveTime, obj->moveDuration);
                obj->posY = obj->moveStartY +
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                                (obj->moveDestY - obj->moveStartY) * obj->moveTime, obj->moveDuration);
                if (!(obj->flags.bytes.b20D & 0x40) && obj->jumpFrame == -1)
                {
                    obj->zOffset =
                        obj->moveStartZ +
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                            (obj->moveDestZ - obj->moveStartZ) * obj->moveTime, obj->moveDuration) -
                        obj->prev.posZ;
                }
                break;
            case 3:
            case 4:
            case 5:
                if (((struct MoveBitsP *)&obj->move.bytes.b2B5)->lo3 == 4)
                {
                    obj->arcPos = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->arcAngle * obj->moveTime,
                                                                             obj->moveDuration);
                }
                else
                {
                    obj->arcPos += obj->arcStep;
                }
                if (obj->arcAngle > 0)
                {
                    if (obj->arcPos > obj->arcAngle)
                        obj->arcPos = obj->arcAngle;
                }
                else if (obj->arcAngle < 0)
                {
                    if (obj->arcPos < obj->arcAngle)
                        obj->arcPos = obj->arcAngle;
                }
                rotate_vec(obj->pivotVec, (u8)(obj->arcPos / 0x100), &vx, &vy, &vz);
                if (((struct ObjShape2B7 *)obj)->shape >= 0)
                {
                    obj->pivotX = shapes[((struct ObjShape2B7 *)obj)->shape]->a0C;
                    obj->pivotY = shapes[((struct ObjShape2B7 *)obj)->shape]->a10;
                    obj->pivotZ = shapes[((struct ObjShape2B7 *)obj)->shape]->a14 +
                                  shapes[((struct ObjShape2B7 *)obj)->shape]->a18;
                }
                obj->posX = obj->pivotX + vx;
                obj->posY = obj->pivotY + vy;
                if (!(obj->flags.bytes.b20D & 0x40) && obj->jumpFrame == -1)
                {
                    obj->posZ = 0;
                    obj->zOffset = obj->pivotZ + vz;
                }
                if (obj->prev.posX != obj->posX || obj->prev.posY != obj->posY)
                {
                    obj->speedX = obj->prev.posX - obj->posX;
                    obj->speedY = obj->prev.posY - obj->posY;
                }
                if (obj->posY == obj->prev.posY && obj->posX == obj->prev.posX)
                    ang = -1;
                else
                    ang = (u16)arc_tan2((s16)(obj->prev.posY - obj->posY), (s16)(obj->posX - obj->prev.posX));
                if (ang != -1)
                {
                    obj->heading = ang / 0x100;
                }
                break;
            }
            delta = 0;
            switch ((u32)((struct ModeBits23P *)&obj->prev.touch.bytes.b26)->mode)
            {
            case 1:
                delta = obj->posX - obj->prev.posX;
                break;
            case 2:
                delta = obj->prev.posX - obj->posX;
                break;
            case 3:
                delta = obj->prev.posY - obj->posY;
                break;
            }
            if (delta != 0)
            {
                obj->posZ += delta;
                obj->zOffset -= delta;
                if (obj->zOffset < 0)
                    obj->zOffset = 0;
            }
        }
        if (obj->move.bytes.b2B5 & 8)
            motion_obj_step_motion(obj);
    }
}

/*
 * Checks whether the object's current move is over: a stepped move (mode 1) locks each axis once
 * it has reached or passed moveDest and ends when its main (fastest) axis has arrived, a swing
 * (3/5) when arcPos reaches arcAngle, a timed move (2/4) after moveDuration frames. Then ends the
 * height motion (bit 3) once its counter has run out, and clears each running scale animation
 * that has reached its target.
 */
void obj_advance_motion(struct FieldObj *obj)
{
    s32 speedX;
    s32 speedY;
    s32 speedZ;
    u32 mainAxis;

    if (obj->flags.bytes.b20C & 1)
    {
        switch (((struct MotionBits *)obj)->mode)
        {
        case 1:
            if ((((u8)((struct MotionBits *)obj)->lock ^ 1) & 1) != 0)
            {
                if ((obj->moveDestX >= obj->moveStartX && obj->moveDestX <= obj->posX) ||
                    (obj->moveDestX <= obj->moveStartX && obj->moveDestX >= obj->posX))
                {
                    obj->posX = obj->moveDestX;
                    ((struct MotionBits *)obj)->lock |= 1;
                }
            }
            if (!(((struct MotionBits *)obj)->lock & 2))
            {
                if ((obj->moveDestY >= obj->moveStartY && obj->moveDestY <= obj->posY) ||
                    (obj->moveDestY <= obj->moveStartY && obj->moveDestY >= obj->posY))
                {
                    obj->posY = obj->moveDestY;
                    ((struct MotionBits *)obj)->lock |= 2;
                }
            }
            if (!(((struct MotionBits *)obj)->lock & 4) && !(obj->flags.bytes.b20D & 0x40) &&
                obj->jumpFrame == -1)
            {
                if ((obj->moveDestZ >= obj->moveStartZ && obj->moveDestZ <= obj->posZ + obj->zOffset) ||
                    (obj->moveDestZ <= obj->moveStartZ && obj->moveDestZ >= obj->posZ + obj->zOffset))
                {
                    obj->zOffset = obj->moveDestZ;
                    obj->posZ = 0;
                    ((struct MotionBits *)obj)->lock |= 4;
                }
            }
            speedX = obj->moveStepX;
            if (speedX < 0)
                speedX = -speedX;
            speedY = obj->moveStepY;
            if (speedY < 0)
                speedY = -speedY;
            speedZ = obj->moveStepZ;
            if (speedZ < 0)
                speedZ = -speedZ;
            /* lock bit of the axis that moves fastest */
            if (speedX >= speedY)
                mainAxis = speedX >= speedZ ? 1 : 4;
            else
                mainAxis = speedY >= speedZ ? 2 : 4;
            if (((struct MotionBits *)obj)->lock & mainAxis)
            {
                obj->posX = obj->moveDestX;
                obj->posY = obj->moveDestY;
                if (!(obj->flags.bytes.b20D & 0x40) && obj->jumpFrame == -1)
                    obj->zOffset = obj->moveDestZ - obj->posZ;
                obj_finish_move_step(obj);
            }
            break;
        case 3:
        case 5:
            if (obj->arcAngle > 0)
            {
                if (obj->arcPos >= obj->arcAngle)
                    obj_finish_move_step(obj);
            }
            else if (obj->arcAngle < 0)
            {
                if (obj->arcPos <= obj->arcAngle)
                    obj_finish_move_step(obj);
            }
            break;
        case 2:
        case 4:
            if (obj->moveTime >= obj->moveDuration)
                obj_finish_move_step(obj);
            break;
        }
        if ((obj->move.bytes.b2B5 & 8) && obj->jumpFrame == -1)
            obj_stop_motion(obj);
    }
    if (obj->flags.bytes.b20F & 2)
    {
        if (((struct MotionBits *)obj)->axisA && obj->sprite->unk04 == (s16)obj->axisATarget)
            ((struct MotionBits *)obj)->axisA = 0;
        if (((struct MotionBits *)obj)->axisB && obj->sprite->scale == (s16)obj->axisBTarget)
            ((struct MotionBits *)obj)->axisB = 0;
        if (((struct MotionBits *)obj)->axisC && obj->sprite->unk08 == (s16)obj->axisATarget)
            ((struct MotionBits *)obj)->axisC = 0;
        if (((struct MotionBits *)obj)->axisD && obj->sprite->unk0A == (s16)obj->axisBTarget)
            ((struct MotionBits *)obj)->axisD = 0;
        if (((struct MotionBits *)obj)->axisE && obj->axisEBase + obj->axisEOffset == obj->axisETarget)
            ((struct MotionBits *)obj)->axisE = 0;
    }
}

/* Ends the current move once it has run: when one is active (moveFlags2B5 bits 0-2), snaps the
 * position to whole pixels (Z only unless flags20D bit 6 is set), then clears the move's duration,
 * the v242/v244 deltas and the move type. */
void obj_finish_move_step(struct FieldObj *obj)
{
    if (obj->move.bytes.b2B5 & 7)
    {
        obj->posX = round_to_pixel(obj->posX);
        obj->posY = round_to_pixel(obj->posY);
        if (!(obj->flags.bytes.b20D & 0x40))
        {
            obj->posZ = round_to_pixel(obj->posZ);
            obj->zOffset = round_to_pixel(obj->zOffset);
        }
        obj->moveDuration = 0;
        obj->speedX = 0;
        obj->speedY = 0;
        ((struct MoveBits *)&obj->move.bytes.b2B5)->lo3 = 0;
    }
}

struct ChangeBits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

/* Ends the motion obj is running (moveFlags2B5 bit 3): clears its counter and the change-213 bit 5,
   resets v24C and v250 to -1, copies v240 back into v23E, and if a move was queued in pending268,
   moves that value to v266 and clears the queue. */
void obj_stop_motion(struct FieldObj *obj)
{
    u16 pendingStep;
    s32 *p24C;

    if (obj->move.bytes.b2B5 & 8)
    {
        obj->jumpFrame = -1;
        ((struct ChangeBits *)&obj->flags.bytes.b213)->bit5 = 0;
        p24C = &obj->jumpStartZ;
        obj->jumpStartOffset = -1;
        *p24C = -1;
        obj->moveSpeed = obj->savedMoveSpeed;
        pendingStep = obj->savedGravity;
        if ((s16)obj->savedGravity != -1)
        {
            obj->defaultGravity = pendingStep;
            obj->savedGravity = 0xFFFF;
        }
        ((struct MoveBits *)&obj->move.bytes.b2B5)->bit3 = 0;
    }
}
