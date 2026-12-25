/* Scripted moves of an object: straight ones by speed or by time, and the swing on a circle. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/tile_settle.h"
#include "math/spline_path.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

/* FieldObj.moveMode as an unsigned field */
struct FieldObjMoveMode
{
    u8 filler0[0x2B5];
    u32 moveMode : 3;
};

/* v / d rounded to nearest (d a power of two) */
#define DIV_ROUND(v, d) ((v) / (d) + (((v) / ((d) / 2)) & 1))

#define SINE_ONE 0x4000 /* 1.0 in gSineTable and gCosineTable */
#define PI       0x3243 /* 4.12 */

/* From an angle of arc_tan2 (0x10000 for a full turn) to a heading (0x100) */
#define HEADING_UNIT 0x100

/* Starts a move in a straight line to pixel (x, y, z), or by (x, y, z) if relative is 1. speedOrFrames
 * depends on kind (enum MoveKind); 0 takes moveSpeed. Returns 0 if the object is there already. */
bool obj_start_straight_move(struct FieldObj *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z,
                             u16 speedOrFrames)
{
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dxPixels;
    s32 dyPixels;
    s32 dzPixels;
    s32 angle;
    s16 speed;
    s32 groundX;
    s32 groundY;
    s32 product;
    s16 stepLen;

    x = PIXELS(x);
    y = PIXELS(y);
    z = PIXELS(z);

    if (relative == 1)
    {
        x += obj->posX;
        y += obj->posY;
        z += OBJ_Z(obj);
    }

    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    obj->moveStartZ = OBJ_Z(obj);
    obj->moveDestX = x;
    obj->moveDestY = y;
    obj->moveDestZ = z;

    /* already there in whole pixels: nothing to do */
    if (obj->moveStartX >> 8 == obj->moveDestX >> 8 && obj->moveStartY >> 8 == obj->moveDestY >> 8 &&
        (obj->followsFloor || (obj->moveStartZ >> 8) == (z >> 8)))
    {
        return false;
    }

    dx = obj->moveDestX - obj->moveStartX;
    dy = obj->moveStartY - obj->moveDestY;

    if (!obj->followsFloor)
        dz = obj->moveDestZ - obj->moveStartZ;
    else
        dz = 0;

    dxPixels = TO_PIXELS(dx);
    dyPixels = TO_PIXELS(dy);
    dzPixels = TO_PIXELS(dz);

    /* beyond 16 pixels the squares would overflow: work in whole pixels */
    if ((u32)(dx + PIXELS(16)) > PIXELS(32) || dy < -PIXELS(16) || dy > PIXELS(16) || dz < -PIXELS(16) ||
        dz > PIXELS(16))
    {
        dx = dxPixels;
        dy = dyPixels;
        dz = dzPixels;
    }

    angle = arc_tan2(dy, dx);
    obj->heading = DIV_ROUND(angle, HEADING_UNIT);

    if (!obj->followsFloor)
    {
        angle = arc_tan2(SQRT(dx * dx + dy * dy), dz);
        obj->pitch = DIV_ROUND(angle, HEADING_UNIT);
    }

    if (kind == MOVE_BY_SPEED)
    {
        if (speedOrFrames == 0)
            speed = obj->moveSpeed;
        else
            speed = speedOrFrames;

        if (obj->followsFloor)
        {
            s32 wideSpeed = speed;

            obj->moveStepX = DIV_ROUND(gSineTable[obj->heading] * wideSpeed, SINE_ONE);
            obj->moveStepY = -DIV_ROUND(gCosineTable[obj->heading] * wideSpeed, SINE_ONE);
            obj->moveStepZ = 0;
            obj->moveLock = MOVE_LOCK_Z;
        }
        else
        {
            /* split the speed into ground and height parts by the pitch */
            s32 wideSpeed = speed;

            product = gSineTable[obj->heading] * wideSpeed;
            groundX = DIV_ROUND(product, SINE_ONE);
            obj->moveStepX = DIV_ROUND(gCosineTable[obj->pitch] * groundX, SINE_ONE);
            product = gCosineTable[obj->heading] * wideSpeed;
            groundY = DIV_ROUND(product, SINE_ONE);
            obj->moveStepY = -DIV_ROUND(gCosineTable[obj->pitch] * groundY, SINE_ONE);
            obj->moveStepZ = DIV_ROUND(gSineTable[obj->pitch] * wideSpeed, SINE_ONE);
            obj->moveLock = 0;
        }

        obj->speedX = obj->moveStepX;
        obj->speedY = obj->moveStepY;
    }
    else
    {
        /* step = distance / frames */
        obj->moveDuration = speedOrFrames;
        product = SQRT(dxPixels * dxPixels + dyPixels * dyPixels + dzPixels * dzPixels);
        stepLen = (product << 8) / obj->moveDuration;
        obj->speedX = (stepLen * gSineTable[obj->heading]) / SINE_ONE;
        obj->speedY = -((stepLen * gCosineTable[obj->heading]) / SINE_ONE);
    }

    obj->moveTime = 0;
    obj->moveMode = kind;
    return true;
}

static inline u32 round_to_pixel(u32 pos)
{
    return WHOLE_PIXELS(pos + (pos & 0x80) * 2);
}

#define AXIS_ONE 0x100

/* Starts a move on an arc of `angle` (a heading) around the pixel (pivotX, pivotY, pivotZ) or, if pivotEntry
 * is not negative, around that object. The arc goes around the axis (24.8, of length 1); `scale` flattens it
 * (struct Swing). The sign of `direction` is the way round. Returns 0 if there is nothing to move. */
bool obj_start_swing_move(struct FieldObj *obj, u32 kind, u32 relative, s32 pivotX, s32 pivotY, s32 pivotZ,
                          s32 axisX, s32 axisY, s32 axisZ, u16 scaleX, u16 scaleY, u16 scaleZ, u16 angle,
                          u16 speedOrFrames, s32 direction, u32 pivotEntry)
{
    s32 radiusX;
    s32 radiusY;
    s32 radiusZ;
    s32 circumference;
    s32 frames;

    if (kind == SWING_BY_FRAMES && angle == 0)
        return false;

    pivotX = PIXELS(pivotX);
    pivotY = PIXELS(pivotY);
    pivotZ = PIXELS(pivotZ);

    if (relative == 1)
    {
        pivotX += obj->posX;
        pivotY += obj->posY;
        pivotZ += OBJ_Z(obj);
    }

    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    obj->moveStartZ = OBJ_Z(obj);
    if (pivotX == obj->moveStartX && pivotY == obj->moveStartY && pivotZ == obj->moveStartZ)
        return false;

    obj->pivotX = pivotX;
    obj->pivotY = pivotY;
    obj->pivotZ = pivotZ;

    if (direction >= 0)
        direction = 1;
    else
        direction = -1;

    obj->arcAngle = (angle * direction) * HEADING_UNIT;
    obj->arcPos = 0;

    if (kind == SWING_BY_FRAMES)
    {
        obj->moveDuration = speedOrFrames;
    }
    else
    {
        if (kind == SWING_BY_SPEED)
        {
            if (speedOrFrames == 0)
                speedOrFrames = obj->moveSpeed;

            /* the angle that is as far on the circle as the speed */
            radiusX = (obj->pivotX - obj->moveStartX) * (AXIS_ONE - axisX) / AXIS_ONE;
            radiusY = (obj->pivotY - obj->moveStartY) * (AXIS_ONE - axisY) / AXIS_ONE;
            radiusZ = (obj->pivotZ - obj->moveStartZ) * (AXIS_ONE - axisZ) / AXIS_ONE;
            circumference = (SQRT(radiusX * radiusX + radiusY * radiusY + radiusZ * radiusZ) << 1) * PI;
            frames = DIV(circumference, speedOrFrames);
            speedOrFrames = DIV(FULL_TURN << 12, frames);
        }

        obj->arcStep = speedOrFrames * direction;
    }

    obj->moveTime = 0;
    obj->moveMode = kind;
    obj->pivotEntry = pivotEntry;
    swing_init(&obj->ai.swing, obj->moveStartX - pivotX, obj->moveStartY - pivotY,
               (!obj->followsFloor && obj->jumpFrame == -1) ? obj->moveStartZ - pivotZ : 0, axisX, axisY,
               axisZ, scaleX, scaleY, scaleZ);

    return true;
}

static inline bool moves_in_x(struct FieldObj *obj)
{
    return !(obj->moveLock & MOVE_LOCK_X);
}

/* One frame of the object's move and jump. On a slope the height follows. */
void obj_step_move(struct FieldObj *obj, struct FieldObj **entries)
{
    s32 armX;
    s32 armY;
    s32 armZ;
    s32 angle;
    s32 rise;

    if (obj->active)
    {
        if (obj->moveMode)
        {
            obj->moveTime++;

            switch ((u32)((struct FieldObjMoveMode *)obj)->moveMode)
            {
            case MOVE_BY_SPEED:
                if (moves_in_x(obj) && obj->moveDestX != obj->moveStartX)
                    obj->posX += obj->moveStepX;
                if (!(obj->moveLock & MOVE_LOCK_Y) && obj->moveDestY != obj->moveStartY)
                    obj->posY += obj->moveStepY;

                if (!(obj->moveLock & MOVE_LOCK_Z) && obj->moveDestZ != obj->moveStartZ &&
                    obj->jumpFrame == -1)
                {
                    obj->zOffset += obj->moveStepZ;
                }
                break;

            case MOVE_BY_FRAMES:
                obj->posX = obj->moveStartX +
                            DIV((obj->moveDestX - obj->moveStartX) * obj->moveTime, obj->moveDuration);
                obj->posY = obj->moveStartY +
                            DIV((obj->moveDestY - obj->moveStartY) * obj->moveTime, obj->moveDuration);

                if (!obj->followsFloor && obj->jumpFrame == -1)
                {
                    obj->zOffset =
                        obj->moveStartZ +
                        DIV((obj->moveDestZ - obj->moveStartZ) * obj->moveTime, obj->moveDuration) -
                        obj->prev.posZ;
                }
                break;

            case SWING_BY_SPEED:
            case SWING_BY_FRAMES:
            case SWING_BY_ANGLE:
                if (obj->moveMode == SWING_BY_FRAMES)
                    obj->arcPos = DIV(obj->arcAngle * obj->moveTime, obj->moveDuration);
                else
                    obj->arcPos += obj->arcStep;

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

                swing_rotate(&obj->ai.swing, obj->arcPos / HEADING_UNIT, &armX, &armY, &armZ);
                if (obj->pivotEntry >= 0)
                {
                    obj->pivotX = entries[obj->pivotEntry]->posX;
                    obj->pivotY = entries[obj->pivotEntry]->posY;
                    obj->pivotZ = OBJ_Z(entries[obj->pivotEntry]);
                }

                obj->posX = obj->pivotX + armX;
                obj->posY = obj->pivotY + armY;

                if (!obj->followsFloor && obj->jumpFrame == -1)
                {
                    obj->posZ = 0;
                    obj->zOffset = obj->pivotZ + armZ;
                }

                if (obj->prev.posX != obj->posX || obj->prev.posY != obj->posY)
                {
                    obj->speedX = obj->prev.posX - obj->posX;
                    obj->speedY = obj->prev.posY - obj->posY;
                }

                if (obj->posY == obj->prev.posY && obj->posX == obj->prev.posX)
                    angle = -1;
                else
                    angle = arc_tan2(obj->prev.posY - obj->posY, obj->posX - obj->prev.posX);

                if (angle != -1)
                    obj->heading = angle / HEADING_UNIT;
                break;
            }

            /* the height follows the slope */
            rise = 0;

            switch ((u32)obj->prev.slopeDir)
            {
            case SLOPE_RISES_RIGHT:
                rise = obj->posX - obj->prev.posX;
                break;
            case SLOPE_RISES_LEFT:
                rise = obj->prev.posX - obj->posX;
                break;
            case SLOPE_RISES_BACK:
                rise = obj->prev.posY - obj->posY;
                break;
            }

            if (rise != 0)
            {
                obj->posZ += rise;
                obj->zOffset -= rise;
                if (obj->zOffset < 0)
                    obj->zOffset = 0;
            }
        }

        if (obj->jumpRuns)
            obj_step_jump(obj);
    }
}

/* Ends the move once it has arrived: a straight move when its fastest axis is there, a swing at the end of
 * its arc, a timed move after its frames. Ends the jump and the sprite tweens that are done as well. */
void obj_check_move_end(struct FieldObj *obj)
{
    s32 speedX;
    s32 speedY;
    s32 speedZ;
    u32 mainAxis;

    if (obj->active)
    {
        switch (obj->moveMode)
        {
        case MOVE_BY_SPEED:
            if (moves_in_x(obj) && ((obj->moveDestX >= obj->moveStartX && obj->moveDestX <= obj->posX) ||
                                    (obj->moveDestX <= obj->moveStartX && obj->moveDestX >= obj->posX)))
            {
                obj->posX = obj->moveDestX;
                obj->moveLock |= MOVE_LOCK_X;
            }

            if (!(obj->moveLock & MOVE_LOCK_Y) &&
                ((obj->moveDestY >= obj->moveStartY && obj->moveDestY <= obj->posY) ||
                 (obj->moveDestY <= obj->moveStartY && obj->moveDestY >= obj->posY)))
            {
                obj->posY = obj->moveDestY;
                obj->moveLock |= MOVE_LOCK_Y;
            }

            if (!(obj->moveLock & MOVE_LOCK_Z) && !obj->followsFloor && obj->jumpFrame == -1 &&
                ((obj->moveDestZ >= obj->moveStartZ && obj->moveDestZ <= OBJ_Z(obj)) ||
                 (obj->moveDestZ <= obj->moveStartZ && obj->moveDestZ >= OBJ_Z(obj))))
            {
                obj->zOffset = obj->moveDestZ;
                obj->posZ = 0;
                obj->moveLock |= MOVE_LOCK_Z;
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

            /* the axis that moves fastest */
            if (speedX >= speedY)
                mainAxis = speedX >= speedZ ? MOVE_LOCK_X : MOVE_LOCK_Z;
            else
                mainAxis = speedY >= speedZ ? MOVE_LOCK_Y : MOVE_LOCK_Z;

            if (obj->moveLock & mainAxis)
            {
                obj->posX = obj->moveDestX;
                obj->posY = obj->moveDestY;
                if (!obj->followsFloor && obj->jumpFrame == -1)
                    obj->zOffset = obj->moveDestZ - obj->posZ;
                obj_end_move(obj);
            }
            break;

        case SWING_BY_SPEED:
        case SWING_BY_ANGLE:
            if (obj->arcAngle > 0)
            {
                if (obj->arcPos >= obj->arcAngle)
                    obj_end_move(obj);
            }
            else if (obj->arcAngle < 0)
            {
                if (obj->arcPos <= obj->arcAngle)
                    obj_end_move(obj);
            }
            break;

        case MOVE_BY_FRAMES:
        case SWING_BY_FRAMES:
            if (obj->moveTime >= obj->moveDuration)
                obj_end_move(obj);
            break;
        }

        if (obj->jumpRuns && obj->jumpFrame == -1)
            obj_end_jump(obj);
    }

    if (obj->visible)
    {
        if (obj->scaleXMode && obj->sprite->scaleX == obj->scaleXTarget)
            obj->scaleXMode = 0;
        if (obj->scaleYMode && obj->sprite->scaleY == obj->scaleYTarget)
            obj->scaleYMode = 0;

        /* obj_tween_stretch_x keeps its target in scaleXTarget. BUG: obj_tween_stretch_y does not do so. */
        if (obj->stretchXMode && obj->sprite->stretchX == obj->scaleXTarget)
            obj->stretchXMode = 0;
        if (obj->stretchYMode && obj->sprite->stretchY == obj->scaleYTarget)
            obj->stretchYMode = 0;
        if (obj->rotationMode && obj->rotationStart + obj->rotationOffset == obj->rotationTarget)
            obj->rotationMode = 0;
    }
}

/* Ends the current move on whole pixels. */
void obj_end_move(struct FieldObj *obj)
{
    if (obj->moveMode)
    {
        obj->posX = round_to_pixel(obj->posX);
        obj->posY = round_to_pixel(obj->posY);

        if (!obj->followsFloor)
        {
            obj->posZ = round_to_pixel(obj->posZ);
            obj->zOffset = round_to_pixel(obj->zOffset);
        }

        obj->moveDuration = 0;
        obj->speedX = 0;
        obj->speedY = 0;
        obj->moveMode = MOVE_NONE;
    }
}

/* Ends the jump and gives back the speed and gravity from before it. */
void obj_end_jump(struct FieldObj *obj)
{
    if (obj->jumpRuns)
    {
        obj->jumpFrame = -1;
        obj->rising = 0;
        obj->jumpStartZ = obj->jumpStartOffset = -1;
        obj->moveSpeed = obj->savedMoveSpeed;

        if (obj->savedGravity != -1)
        {
            obj->defaultGravity = obj->savedGravity;
            obj->savedGravity = -1;
        }

        obj->jumpRuns = 0;
    }
}
