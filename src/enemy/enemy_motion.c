/* Enemy motion steps, hops and jumps, record and hit-box loading, and enemy helper routines. */

#include "global.h"
#include "struct/bits20_d.h"
#include "struct/flags8.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/owner.h"
#include "struct/record.h"
#include "struct/mode_bits.h"
#include "struct/byte_bits.h"
#include "struct/vec3.h"
#include "struct/sensor_box.h"
#include "struct/behavior.h"
#include "struct/flags20_c.h"
#include "struct/flags20_d.h"
#include "struct/flags1_d6.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/bit5.h"
#include "struct/bit3.h"
#include "struct/bit6.h"
#include "struct/bit2.h"
#include "struct/bit4.h"
#include "struct/bits3.h"
#include "struct/half_bit4.h"
#include "system/ram_routines.h"
#include "text/text_window.h"
#include "enemy/enemy_motion.h"
#include "enemy/enemy_state.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "structs.h"
#include "stack_arg.h"
#include "enemy/enemy_ai_states.h"
#include "field/obj_settle_on_tiles.h"
#include "gfx/sprite_parts.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/enemy_rec.h"
#include "struct/bits4.h"
#include "field/obj_entry_update.h"
#include "struct/room.h"

struct FieldObj;

struct Bits2B6
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Bits2B5
{
    u8 low3 : 3;
    u8 bit3 : 1; /* a hop/jump is under way */
    u8 high4 : 4;
};

/* The 8-way facing in the low 3 bits of unk24, clockwise from up (screen y grows downwards). */
enum Dir8
{
    DIR8_UP,
    DIR8_UP_RIGHT,
    DIR8_RIGHT,
    DIR8_DOWN_RIGHT,
    DIR8_DOWN,
    DIR8_DOWN_LEFT,
    DIR8_LEFT,
    DIR8_UP_LEFT
};

/* Starts an approach move (stepped by obj_approach_step) from the current position towards (targetX,
   targetY), relative to the position when mode is 1. The speed starts at unk23E and drops by a
   deceleration (unk248, at least 1) chosen so the object comes to rest at the target: about
   speed² / (2 * distance + speed), with the distance measured in quarter units. */
void obj_start_hop(struct FieldObj *obj, u8 mode, s32 targetX, s32 targetY)
{
    u8 **routines;
    s32 dy;
    s32 dist;
    s32 speed;
    s32 denom;

    obj->ai.moveFromX = obj->posX / 0x100;
    obj->ai.moveFromY = obj->posY / 0x100;
    obj->ai.moveFromZ = (obj->posZ + obj->zOffset) / 0x100;

    if (mode == 1)
    {
        targetX += obj->posX;
        targetY += obj->posY;
    }
    obj->moveDestX = obj->posX;
    obj->moveDestY = obj->posY;
    obj->moveStartX = targetX;
    obj->moveStartY = targetY;

    routines = &gMathRoutines;
    targetX -= obj->posX;
    targetX = targetX * (targetX / 4) / 4;
    dy = targetY - obj->posY;
    dist = ((s32 (*)(s32))*routines)(targetX + dy * (dy / 4) / 4);

    obj->moveStepX = ((u16)obj->moveSpeed);
    obj->speedX = ((u16)obj->moveSpeed);
    speed = (s16)((u16)obj->moveSpeed);
    denom = speed + dist * 8;
    obj->gravity =
        -((s32 (*)(s32, s32))(*routines + (iwram_div - iwram_sqrt)))(-speed * speed + denom / 2, denom);
    if (obj->gravity == 0)
    {
        obj->gravity = 1;
    }
    obj->moveTime = 0;
    obj->ai.thread.flags |= 0x800;
}

/* Like obj_start_move_to_target, but the recorded move start (startX/startY) is left at 0 and the move's
 * length is measured from the current position: starts a straight move at unk23E speed towards
 * (targetX, targetY) (relative to the current position when mode is 1), sets the per-axis velocity
 * (+-speed or 0), the heading (0xFF when not moving), the length and the moving flag 0x800 in unkF8. */
void obj_start_move_zero_anchor(struct FieldObj *obj, u8 mode, s32 targetX, s32 targetY)
{
    u8 *base;
    u8 **routines;
    u16 *flagp;
    u16 flagValue;
    s32 vx;
    s32 vy;

    base = (u8 *)obj + 0x58;
    obj->ai.moveFromX = obj->posX / 0x100;
    obj->ai.moveFromY = obj->posY / 0x100;
    obj->ai.moveFromZ = (obj->posZ + obj->zOffset) / 0x100;

    if (mode == 1)
    {
        targetX += obj->posX;
        targetY += obj->posY;
    }
    obj->moveStartX = 0;
    obj->moveStartY = 0;
    obj->moveDestX = targetX;
    obj->moveDestY = targetY;

    if (targetX > obj->posX)
    {
        vx = ((u16)obj->moveSpeed);
    }
    else if (targetX < obj->posX)
    {
        vx = -((u16)obj->moveSpeed);
    }
    else
    {
        obj->moveStartX = 0;
        vx = 0;
    }
    obj->speedX = vx;
    obj->moveStepX = vx;

    if (targetY > obj->posY)
    {
        vy = ((u16)obj->moveSpeed);
    }
    else if (targetY < obj->posY)
    {
        vy = -((u16)obj->moveSpeed);
    }
    else
    {
        obj->moveStartY = 0;
        vy = 0;
    }
    obj->speedY = vy;
    obj->moveStepY = vy;
    obj->moveTime = 0;

    {
        u16 stepX;
        u16 stepY;

        stepX = obj->moveStepX;
        stepY = obj->moveStepY;
        if ((stepX | stepY) != 0)
        {
            obj->heading = (u32)(angle_of_vector16(obj->moveStepX, obj->moveStepY) + 0x10) >> 8;
        }
        else
        {
            obj->heading = 0xFF;
        }
    }

    /* moveFrames = iwram_sqrt(dx * dx + dy * dy) from the current position; unkF8 |= 0x800 */
    routines = &gMathRoutines;
    *(s32 *)(base + 0x174) =
        ((s32 (*)(s32))*routines)((obj->moveDestX - obj->posX) * (obj->moveDestX - obj->posX) +
                                  (obj->moveDestY - obj->posY) * (obj->moveDestY - obj->posY));
    flagp = (u16 *)(base + 0xA0);
    flagValue = *flagp | 0x800;
    *flagp = flagValue;
}

/* Starts a move one step (unk23E) in the direction the object faces: sets the move step and the
   velocity per axis, restarts the frame count and sets the moving flag 0x800 in unkF8. */
void obj_velocity_from_facing(struct FieldObj *obj)
{
    switch (((u32)obj->touch.bytes.b24 << 29) >> 29)
    {
    case DIR8_UP:
        obj->moveStepX = 0;
        obj->moveStepY = -((u16)obj->moveSpeed);
        break;
    case DIR8_UP_RIGHT:
        obj->moveStepX = ((u16)obj->moveSpeed);
        obj->moveStepY = -((u16)obj->moveSpeed);
        break;
    case DIR8_RIGHT:
        obj->moveStepX = ((u16)obj->moveSpeed);
        obj->moveStepY = 0;
        break;
    case DIR8_DOWN_RIGHT:
        obj->moveStepX = ((u16)obj->moveSpeed);
        obj->moveStepY = ((u16)obj->moveSpeed);
        break;
    case DIR8_DOWN:
        obj->moveStepX = 0;
        obj->moveStepY = ((u16)obj->moveSpeed);
        break;
    case DIR8_DOWN_LEFT:
        obj->moveStepX = -((u16)obj->moveSpeed);
        obj->moveStepY = ((u16)obj->moveSpeed);
        break;
    case DIR8_LEFT:
        obj->moveStepX = -((u16)obj->moveSpeed);
        obj->moveStepY = 0;
        break;
    case DIR8_UP_LEFT:
        obj->moveStepX = -((u16)obj->moveSpeed);
        obj->moveStepY = -((u16)obj->moveSpeed);
        break;
    }
    obj->speedX = obj->moveStepX;
    obj->speedY = obj->moveStepY;
    obj->moveTime = 0;
    obj->ai.thread.flags |= 0x800;
}

/* When no vertical motion is running (unk25C == -1): with a hop height for the picked speed
 * (unk120[unk1D0]), starts a hop that high over the current move's length (moveFrames) from the current
 * height, at the move speed, and sets the motion bit (unk2B5 bit 3); without one, sets unk2B6 bits
 * 6 and 7. */
void obj_try_start_hop(struct FieldObj *obj)
{
    u16 hopHeight;

    hopHeight = obj->ai.params.wander.hopHeight[obj->ai.index];
    if (obj->jumpFrame == -1)
    {
        if (hopHeight != 0)
        {
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit7 = 0;
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit6 = 0;
            obj->ai.hopHeight = hopHeight;
            obj->ai.zSpan = obj->ai.moveFrames;
            obj->jumpStartZ = obj->posZ + obj->zOffset;
            obj->jumpStartOffset = obj->zOffset;
            obj->jumpSpeed = (s16)((u16)obj->moveSpeed);
            obj->jumpFrame = 0;
            ((struct Bits2B5 *)&obj->move.bytes.b2B5)->bit3 = 1;
        }
        else
        {
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit7 = 1;
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit6 = 1;
        }
    }
}

/* When no hop/jump is under way (unk25C == -1): with a jump speed or gravity for the picked speed
 * (unk110[unk1D0] / unk118[unk1D0]), starts a jump from the current height with that vertical speed
 * and gravity (run by obj_jump_arc_step) and sets the jump bit (unk2B5 bit 3); with neither, sets
 * unk2B6 bits 6 and 7. */
void obj_try_start_jump(struct FieldObj *obj)
{
    u16 speedRaw;
    u16 gravityRaw;
    s32 speed;
    s32 gravity;

    speedRaw = obj->ai.params.wander.jumpSpeed[obj->ai.index];
    gravityRaw = obj->ai.params.wander.jumpGravity[obj->ai.index];
    if (obj->jumpFrame == -1)
    {
        speed = (s16)speedRaw;
        gravity = (s16)gravityRaw;
        if ((speed | gravity) != 0)
        {
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit7 = 0;
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit6 = 0;
            obj->jumpStartZ = obj->posZ + obj->zOffset;
            obj->jumpStartOffset = obj->zOffset;
            obj->jumpSpeed = obj->speedZ = speed;
            obj->gravity = gravity;
            obj->jumpFrame = 0;
            ((struct Bits2B5 *)&obj->move.bytes.b2B5)->bit3 = 1;
        }
        else
        {
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit7 = 1;
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit6 = 1;
        }
    }
}

/* Like obj_try_start_hop, for an arc spread over the current move: when no vertical motion is
 * running (unk25C == -1) and a move length (moveFrames) is set, starts one from height unk1BC whose
 * rise (unk1BE) is the current height in pixels above unk1BC, over twice the move length at half
 * the move speed, and sets the motion bit (unk2B5 bit 3); with no move, sets unk2B6 bits 6 and 7. */
void obj_flags_2b6_update(struct FieldObj *obj)
{
    s32 height;
    s32 halfSpeed;

    if (obj->jumpFrame == -1)
    {
        if (obj->ai.moveFrames != 0)
        {
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit7 = 0;
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit6 = 0;
            height = obj->posZ + obj->zOffset;
            if (height < 0)
            {
                height += 0xFF;
            }
            height >>= 8;
            height -= ((u16)obj->ai.floorHeight);
            obj->ai.hopHeight = height;
            obj->ai.zSpan = obj->ai.moveFrames * 2;
            obj->jumpStartZ = (s16)((u16)obj->ai.floorHeight) << 8;
            obj->jumpStartOffset = 0;
            obj->jumpSpeed = halfSpeed = (s16)((u16)obj->moveSpeed) / 2;
            obj->jumpFrame = obj->ai.zSpan / (halfSpeed * 8);
            ((struct Bits2B5 *)&obj->move.bytes.b2B5)->bit3 = 1;
        }
        else
        {
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit7 = 1;
            ((struct Bits2B6 *)&obj->move.bytes.b2B6)->bit6 = 1;
        }
    }
}

/*
 * One frame of a straight move at a constant step, skipped while bit 5 of unk216 is set: moves the
 * object by the move step (unk2D8/unk2DA) and counts the frame (steps). On each axis the object
 * snaps to the target (targetX/targetY) once it is within a pixel of it in the direction it moves, or
 * when it doesn't move on that axis.
 */
void obj_step_toward_target_08138FDC(struct FieldObj *obj)
{
    s32 stepX;
    s32 stepY;

    if ((obj->flags.bytes.b216 & 0x20) == 0)
    {
        obj->posX += obj->moveStepX;
        obj->posY += obj->moveStepY;
        obj->moveTime++;
        stepX = obj->moveStepX;
        if ((stepX > 0 && obj->posX + 0x100 > obj->moveDestX) ||
            (stepX < 0 && obj->posX - 0x100 < obj->moveDestX) || stepX == 0)
        {
            obj->posX = obj->moveDestX;
        }
        stepY = obj->moveStepY;
        if ((stepY > 0 && obj->posY + 0x100 > obj->moveDestY) ||
            (stepY < 0 && obj->posY - 0x100 < obj->moveDestY) || stepY == 0)
        {
            obj->posY = obj->moveDestY;
        }
    }
}

/* Plays one frame of the straight move obj_start_move_quarter set up (unless unk216 bit 5 holds
   it): counts the frame and puts obj at start + elapsed/duration of the distance (stored in
   quarters, so the multiply stays small), or right on the target once the duration is over. */
void obj_move_interp(struct FieldObj *obj)
{
    u32 elapsed;

    if ((obj->flags.bytes.b216 & 0x20) == 0)
    {
        elapsed = obj->moveTime + 1;
        obj->moveTime = elapsed;
        if ((u16)elapsed >= obj->moveDuration)
        {
            /* arrived */
            obj->posX = obj->moveDestX;
            obj->posY = obj->moveDestY;
        }
        else
        {
            obj->posX =
                (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->moveTime * obj->moveStepX, obj->moveDuration)
                 << 2) +
                obj->moveStartX;
            obj->posY =
                (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->moveTime * obj->moveStepY, obj->moveDuration)
                 << 2) +
                obj->moveStartY;
        }
    }
}

void obj_approach_step(struct FieldObj *obj)
{
    s32 dx;
    s32 dy;
    s32 len;
    u8 **routines;

    if ((obj->flags.bytes.b216 & 0x20) == 0)
    {
        obj->moveTime++;
        dx = (obj->moveStartX - obj->moveDestX) / 4;
        dy = (obj->moveStartY - obj->moveDestY) / 4;
        if ((dx | dy) != 0)
        {
            routines = &gMathRoutines;
            len = ((s32 (*)(s32))*routines)(dx * dx + dy * dy);
            obj->posX +=
                ((s32 (*)(s32, s32))(*routines + (iwram_div - iwram_sqrt)))(dx * obj->moveStepX, len);
            obj->posY += ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(
                dy * obj->moveStepX, len);
        }
        obj->moveStepX -= obj->gravity;
        if (obj->moveStepX <= 0)
        {
            obj->flags.bits.stoppedByTiles = 0;
            if (-obj->moveStepX >= (s16)((u16)obj->moveSpeed))
            {
                obj->posX = obj->moveDestX;
                obj->posY = obj->moveDestY;
            }
        }
    }
}

/*
 * One frame of an accelerating move (as started by obj_start_move_zero_anchor), skipped while
 * bit 5 of unk216 is set. Here startX/startY hold the current speed: it moves the object, copies
 * it to the velocity (unk242/unk244), grows by the move step (unk2D8/unk2DA) up to 0x600 and counts
 * the frame. On each axis the object snaps to the target (targetX/targetY) once it is within a pixel
 * of it in the direction it moves, or when it doesn't move on that axis.
 */
void obj_drift_with_cap_step(struct FieldObj *obj)
{
    s32 speedX;
    s32 speedY;

    if ((obj->flags.bytes.b216 & 0x20) == 0)
    {
        obj->posX += obj->moveStartX;
        obj->posY += obj->moveStartY;
        obj->speedX = obj->moveStartX;
        obj->speedY = obj->moveStartY;
        obj->moveStartX += obj->moveStepX;
        obj->moveStartY += obj->moveStepY;
        if (obj->moveStartX > 0x600)
        {
            obj->moveStartX = 0x600;
        }
        if (obj->moveStartY > 0x600)
        {
            obj->moveStartY = 0x600;
        }
        obj->moveTime++;
        speedX = obj->moveStartX;
        if ((speedX > 0 && obj->posX + 0x100 > obj->moveDestX) ||
            (speedX < 0 && obj->posX - 0x100 < obj->moveDestX) || speedX == 0)
        {
            obj->posX = obj->moveDestX;
        }
        speedY = obj->moveStartY;
        if ((speedY > 0 && obj->posY + 0x100 > obj->moveDestY) ||
            (speedY < 0 && obj->posY - 0x100 < obj->moveDestY) || speedY == 0)
        {
            obj->posY = obj->moveDestY;
        }
    }
}

/* An enemy's multi-part sprite layout, loaded by load_part_offsets from its record. */
struct PartOffsets
{
    u8 filler0[0x36];
    u16 ids[4];      /* sprite id of each part */
    s16 offsZ[4];    /* z offset of each part */
    s16 offsXY[8];   /* offsets of parts 0-3, then of parts 0-3 again in a second set */
};

struct HitBox
{
    s16 wanderDist[4];
    s16 unk108[4];
    u16 unk110[4];
    u16 unk118[4];
    u8 filler20[0x30 - 0x20];
    s16 wanderSteps[2];
    u16 linkIndex;
    u8 filler36[0x38 - 0x36];
    s16 hitBottom;
    s16 hitTop;
    s16 hitLeft;
    s16 hitRight;
    u8 unk140;
    u8 unk141;
};

/* Box edge from a record: in tiles (16 px, centred) when bit 0 of the record's flags is set. */
static inline s32 hit_box_edge(s32 v, s16 *entry)
{
    s32 tiles = *(u8 *)entry & 1;
    s32 edge;

    if (tiles)
        v <<= 4;
    edge = v;
    if (tiles)
        edge += 8;
    return edge;
}

struct Nibble33D
{
    u8 filler0[0x33D];
    u8 lo4 : 4;
    u8 hi4 : 4;
};

static inline void decrement_body_timer(struct FieldObj *body)
{
    body->ai.waitTimer--;
}

struct PathFlags130
{
    u8 lo2 : 2;  /* the path record's byte 0 */
    u8 bit2 : 1; /* the path record's byte 1 */
    u8 bit3 : 1; /* cleared when a path is loaded */
};

/* The path an enemy walks, over its bytes from 0x130 (load_path_points). */
struct EnemyPath
{
    u8 filler0[0x130];
    u8 flags; /* struct PathFlags130 */
    u8 count; /* number of points */
    u16 x[16];
    u16 y[16];
    u8 filler172[0x192 - 0x172];
    u8 unk192; /* cleared when a path is loaded */
    u8 unk193; /* cleared when a path is loaded */
};

/* Advances a hop by one frame while jumpFrames is running: the height comes from the hop curve (div_scaled_fixed
   over the hop distance and speed) plus the hop's base height, less the current position height. On landing
   (height <= 0) the height is cleared, the hop ends and the motion bit (unk2B5 bit 3) is dropped. */
void obj_hop_landing_step(struct FieldObj *obj)
{
    if (obj->jumpFrame != -1)
    {
        obj->jumpFrame++;
        obj->zOffset = div_scaled_fixed(obj->jumpFrame, obj->ai.zSpan, obj->ai.hopHeight, obj->jumpSpeed) +
                       obj->jumpStartZ - obj->posZ;
        if (obj->zOffset <= 0)
        {
            obj->zOffset = 0;
            obj->jumpFrame = -1;
            ((struct Flags8 *)&obj->move.bytes.b2B5)->bit3 = 0;
        }
    }
}

/* One frame of circling round (orbitCenX, orbitCenY) (whole pixels) on an ellipse with radii
   orbitRadX/Y (quarter pixels: radius * sine / 64 is 8.8 fixed point): sets the position, the height
   that puts it at orbitCenZ, turns the phase angle unk2F4 by unk2F8 and keeps the frame's motion in
   vx/vy. */
void obj_orbit_circle_step(struct FieldObj *obj)
{
    s32 offset;
    s32 *radiusX = &obj->moveDestX;

    offset = *radiusX * gCosineTable[((u32)obj->arcPos) & 0xFF];
    if (offset < 0)
    {
        offset += 0x3F;
    }
    obj->posX = (offset >> 6) + (obj->moveStartX << 8);

    offset = obj->moveDestY * gSineTable[((u32)obj->arcPos) & 0xFF];
    if (offset < 0)
    {
        offset += 0x3F;
    }
    obj->posY = (offset >> 6) + (obj->moveStartY << 8);

    obj->zOffset = (obj->moveStartOffset << 8) - obj->posZ;
    obj->arcPos = (((u32)obj->arcPos) + obj->arcStep) & 0xFF;

    obj->speedX = obj->posX - obj->prev.posX;
    obj->speedY = obj->posY - obj->prev.posY;
}

/* Picks the direction (0-3, or 0xFF for none) an enemy steps in to head for its owner's entry.
 * unk140 is the chance of a sideways step (toward the entry's x, then 2 or 3) and unk141 the chance
 * of an up/down step (0 or 1); a step that would leave the hit box is refused. */
u32 obj_pick_dir_toward_owner(struct Room *owner, struct FieldObj *obj)
{
    struct HitBox *hitBox = (struct HitBox *)((u8 *)obj + 0x100);
    struct FieldObj *ownerEntry;
    s32 wholeX;
    s32 wholeY;
    u8 tiles;
    u16 margin;
    s32 roll;
    s32 pos;

    if (((s8)((u8)obj->ai.params.wander.unk40) | (s8)((u8)obj->ai.params.wander.unk41)) == 0)
    {
        return 0xFF;
    }
    ownerEntry = owner_entry(owner, 0xFF);
    pos = obj->posX;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    wholeX = pos >> 8;
    pos = obj->posY;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    wholeY = pos >> 8;
    tiles = obj->ai.params.wander.edgeMargin & 1;
    margin = hitBox->wanderSteps[0] * tiles;
    if (ownerEntry == NULL)
    {
        return 0xFF;
    }
    roll = rand_below(0x64, mt19937_next());
    if ((s8)((u8)obj->ai.params.wander.unk40) > (s16)roll)
    {
        if (obj->posX >= ownerEntry->posX)
        {
            if (wholeX - (s16)margin <= hitBox->hitLeft)
            {
                return 0xFF;
            }
            return 2;
        }
        if (wholeX + (s16)margin >= hitBox->hitRight)
        {
            return 0xFF;
        }
        return 3;
    }
    roll = (s16)roll - (s8)((u8)obj->ai.params.wander.unk40);
    if ((s8)((u8)obj->ai.params.wander.unk41) <= (s16)roll)
    {
        return 0xFF;
    }
    if (obj->posY >= ownerEntry->posY)
    {
        if (wholeY - (s16)margin <= hitBox->hitBottom)
        {
            return 0xFF;
        }
        return 0;
    }
    if ((s16)margin + wholeY >= hitBox->hitTop)
    {
        return 0xFF;
    }
    return 1;
}

/*
 * Loads the fields of one enemy record into obj. The record starts with a 16-bit mask whose bits pick the
 * groups that follow, in order: bit 0 four words into unk128, bit 1 four into wanderDist, bit 2 four packed
 * bytes into unk108 (a byte with bit 6 set holds a 4-bit value, otherwise it is a signed value shifted up
 * by 4), bit 3 and bit 4 four words each into unk110 and unk118, bit 5 two steps into wanderSteps, bit 6
 * two bytes into unk140/unk141, and the top nibble of the mask goes to hi4.
 */
void load_record_fields(struct FieldObj *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    u16 *src;
    u8 *cursor;
    s16 mask;
    s16 i;

    src = (u16 *)((struct Record *)obj->ai.rec) + index;
    mask = *src++;
    if (mask & 1)
    {
        for (i = 0; i <= 3; i++)
        {
            obj->ai.params.wander.wait[i] = *src++;
        }
    }
    if (mask & 2)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->wanderDist[i] = *src++;
        }
    }
    if (mask & 4)
    {
        cursor = (u8 *)src;
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->unk108[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *(s8 *)cursor << 4;
        }
        src = (u16 *)cursor;
    }
    if (mask & 8)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->unk110[i] = *src++;
        }
    }
    if (mask & 0x10)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->unk118[i] = *src++;
        }
    }
    cursor = (u8 *)src;
    if (mask & 0x20)
    {
        hit->wanderSteps[0] = *(s8 *)cursor << 4;
        cursor++;
        hit->wanderSteps[1] = *(s8 *)cursor << 4;
        cursor++;
    }
    if (mask & 0x40)
    {
        hit->unk140 = cursor[0];
        hit->unk141 = cursor[1];
    }
    if (mask & 0xF000)
    {
        ((struct Nibble33D *)obj)->hi4 = (u16)mask >> 12;
    }
}

/* Loads the scaled fields of record `index` into obj. The record's first word is a mask of the
 * groups that follow, in order: bit 0 four u16 wait times (unk128), bit 1 four u16 wander distances,
 * bit 2 four packed 4-bit values (unk108), bit 5 two wander steps, bit 6 two bytes (unk140, unk141),
 * and bits 12-15 the hi4 nibble of obj. */
void load_record_fields_scaled(struct FieldObj *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    u8 *cursor;
    s16 flags;
    s16 i;

    cursor = (u8 *)((u16 *)((struct Record *)obj->ai.rec) + index);
    flags = *(u16 *)cursor;
    cursor += 2;
    if (flags & 1)
    {
        for (i = 0; i <= 3; i++)
        {
            obj->ai.params.wander.wait[i] = *(u16 *)cursor;
            cursor += 2;
        }
    }
    if (flags & 2)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->wanderDist[i] = (*cursor & 0x40) ? (*cursor & 0xF) << 4 : *(s8 *)cursor << 8;
        }
    }
    if (flags & 4)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->unk108[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *(s8 *)cursor << 4;
        }
    }
    if (flags & 0x20)
    {
        hit->wanderSteps[0] = *(s8 *)cursor << 4;
        cursor++;
        hit->wanderSteps[1] = *(s8 *)cursor << 4;
        cursor++;
    }
    if (flags & 0x40)
    {
        hit->unk140 = cursor[0];
        hit->unk141 = cursor[1];
    }
    if (flags & 0xF000)
    {
        ((struct Nibble33D *)obj)->hi4 = (u16)flags >> 12;
    }
}

/* Loads obj's box from the s16 record at obj->box[index]: flags, then left, bottom, right, top.
 * Flag bit 0: the edges are in tiles (16 px, centred); bit 1: they are relative to obj's position. */
void load_hit_box(struct FieldObj *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    s16 *box = ((s16 *)obj->ai.sensor) + index;
    s16 *entry = box;
    s16 *edge = box + 2;
    s32 v;

    box = NULL;
    hit->hitLeft = hit_box_edge(entry[1], entry);
    {
        s32 bottom = *edge++;
        hit->hitBottom = hit_box_edge(bottom, entry);
    }
    {
        s32 right = *edge++;
        hit->hitRight = hit_box_edge(right, entry);
    }
    hit->hitTop = hit_box_edge(*edge, entry);

    v = hit->hitLeft;
    if (*(u8 *)entry & 2)
        v += obj->posX / 0x100;
    hit->hitLeft = v;
    v = hit->hitBottom;
    if (*(u8 *)entry & 2)
        v += obj->posY / 0x100;
    hit->hitBottom = v;
    v = hit->hitRight;
    if (*(u8 *)entry & 2)
        v += obj->posX / 0x100;
    hit->hitRight = v;
    v = hit->hitTop;
    if (*(u8 *)entry & 2)
        v += obj->posY / 0x100;
    hit->hitTop = v;
    box = NULL;
}

/* Loads obj's path from the record at obj->box[index]: byte 0 the mode, byte 1 a flag, then a u16
 * point count and that many (x, y) u16 pairs. */
static inline u16 dec_u16(u16 c)
{
    return ((c << 16) + 0xFFFF0000u) >> 16;
}

void load_path_points(struct FieldObj *obj, s16 index)
{
    u8 *rec = (u8 *)(((s16 *)obj->ai.sensor) + index);
    register u16 *src asm("r5") = (u16 *)(rec + 2);
    register s32 mode asm("r0") = rec[0];
    struct PathFlags130 *flags = (struct PathFlags130 *)&((struct EnemyPath *)obj)->flags;
    u16 *xs;
    u16 *ys;
    u16 count;
    u8 *countp;
    s32 zero;

    flags->lo2 = mode;
    flags->bit2 = rec[1];
    xs = ((struct EnemyPath *)obj)->x;
    ys = ((struct EnemyPath *)obj)->y;
    count = *src;
    countp = &((struct EnemyPath *)obj)->count;
    zero = 0;
    *countp = count;
    src++;
    ((struct EnemyPath *)obj)->unk193 = zero;
    ((struct EnemyPath *)obj)->unk192 = zero;
    flags->bit3 = 0;
    do
    {
        *xs = *src;
        src++;
        xs++;
        *ys = *src;
        src++;
        ys++;
        count = dec_u16(count);
    } while ((s16)count > 0);
}

/* Copies the part layout for record `index` of the enemy's rec table into the PartOffsets at obj + 0x100:
 * for each of the four parts, its sprite id (u16 list at the start), its z offset and its two offsets,
 * which follow the ids as two runs of four bytes. */
void load_part_offsets(struct FieldObj *obj, s16 index)
{
    struct PartOffsets *parts = (struct PartOffsets *)((u8 *)obj + 0x100);
    u16 *src = (u16 *)((u8 *)((struct Record *)obj->ai.rec) + index * 2);
    s8 *bytes = (s8 *)(src + 4);
    s16 i;

    for (i = 0; i < 4; i++, bytes++)
    {
        parts->ids[i] = *src++;
        parts->offsZ[i] = bytes[0];
        parts->offsXY[i] = bytes[4];
        parts->offsXY[i + 4] = bytes[8];
    }
}

/* One step of a move started by obj_start_move_* (unkF8 bit 0x800 set): returns 0 when no move is
 * running or when obj has reached the target (orbitRadX/Y hold it during a move; the move is then
 * finished), else 1. A move blocked on X (unk24 bits 3-6) or Y (unk25 bits 3-6) stops obj; if
 * unk2B6 bit 6 (X) or 7 (Y) says so, the move gives up (returns 0) there. While blocked the wait
 * count steps runs down first; otherwise obj takes the move's velocity (unk2D8, unk2DA) again. */
u8 advance_move_step(void *ctx, struct FieldObj *obj)
{
    u8 *state = (u8 *)obj + 0x58;
    s32 blocked = 0;

    if (!(obj->ai.thread.flags & 0x800))
        return 0;
    if (obj->posX == obj->moveDestX && obj->posY == obj->moveDestY)
    {
        obj_finish_move_step((struct FieldObj *)obj);
        obj->ai.thread.flags ^= 0x800;
        return 0;
    }
    // clear bits 2-5 of unk1D6
    ((struct Flags8 *)(state + 0x17E))->bit2 = 0;
    ((struct Flags8 *)(state + 0x17E))->bit3 = 0;
    ((struct Flags8 *)(state + 0x17E))->bit4 = 0;
    ((struct Flags8 *)(state + 0x17E))->bit5 = 0;
    if (obj->touch.bytes.b24 & 0x78)
    {
        // ctx holds 0x38C-byte entries, indexed by obj's first byte
        if ((obj->flags.bytes.b20E & 0x38) != 0x18 || (*(s8 *)obj & 0xFE) != 0 ||
            !(*((u8 *)ctx + *(s8 *)obj * 0x38C + 0x37A) & 8))
        {
            if (!(obj->flags.bytes.b213 & 0x1E))
            {
                obj->speedY = 0;
                obj->speedX = 0;
                if (obj->move.bytes.b2B6 & 0x40)
                {
                    if (obj->moveTime != 0)
                        obj->moveTime--;
                    obj->jumpFrame = -1;
                    ((struct Flags8 *)&obj->move.bytes.b2B5)->bit3 = 0;
                    return 0;
                }
            }
            blocked |= 1;
        }
    }
    if (obj->touch.bytes.b25 & 0x78)
    {
        // bits 3-4 of unk213
        if (!((((u32)obj->flags.bytes.b213 << 27) >> 28) & 0xC))
        {
            obj->speedY = 0;
            obj->speedX = 0;
            if (obj->move.bytes.b2B6 & 0x80)
            {
                if (obj->moveTime != 0)
                    obj->moveTime--;
                obj->jumpFrame = -1;
                ((struct Flags8 *)&obj->move.bytes.b2B5)->bit3 = 0;
                return 0;
            }
        }
        blocked |= 1;
    }
    if (blocked && obj->moveTime != 0)
    {
        obj->moveTime--;
    }
    else
    {
        obj->speedX = obj->moveStepX;
        obj->speedY = obj->moveStepY;
    }
    return 1;
}

/* Returns 1 when obj, standing at (x, y, z) (8.8 fixed point), overlaps the box of the owner's
 * second party member: only while the owner's mode (bits 2-4 of unk246) is 3, the partner's
 * unk20C bit 0 is set and both are on the same height. The boxes get 2 px of slack; obj's
 * height is compared unscaled. */
u32 position_blocked(struct Room *owner, struct FieldObj *obj, u32 x, u32 y, u32 z)
{
    struct FieldObj *partner;
    s32 t;
    s32 partnerX, partnerY, partnerZ;
    s32 px = x, py = y, pz = z;
    s32 partnerW, partnerH, halfW, myHalfW, left;

    partner = owner->entries[1];
    t = partner->posX;
    if (t < 0)
    {
        t += 0xFF;
    }
    partnerX = t >> 8;
    t = partner->posY;
    if (t < 0)
    {
        t += 0xFF;
    }
    partnerY = t >> 8;
    t = partner->posZ;
    if (t < 0)
    {
        t += 0xFF;
    }
    partnerZ = t >> 8;
    partnerW = partner->tileBoxWidth >> 8;
    partnerH = partner->tileBoxDepth >> 8;
    t = px;
    if (t < 0)
    {
        t += 0xFF;
    }
    px = t >> 8;
    t = py;
    if (t < 0)
    {
        t += 0xFF;
    }
    py = t >> 8;
    t = pz;
    if (t < 0)
    {
        t += 0xFF;
    }
    pz = t >> 8;

    if (owner->state246.bits.mode != 3)
    {
        return 0;
    }
    if (!partner->flags.bits.active)
    {
        return 0;
    }
    if (partnerZ != pz)
    {
        return 0;
    }
    halfW = (u16)partnerW >> 1;
    left = partnerX - halfW - 2;
    myHalfW = obj->tileBoxWidth >> 9;
    if (left > px + myHalfW)
    {
        return 0;
    }
    if (partnerX + halfW + 2 < px - myHalfW)
    {
        return 0;
    }
    if (partnerY - partnerH - 2 > py)
    {
        return 0;
    }
    if (partnerY + 2 < py - obj->tileBoxDepth)
    {
        return 0;
    }
    return 1;
}

/* Height of a hop's parabola after `frames` frames, in 8.8 fixed point: `dist` is the hop distance (in
 * 8-unit steps, divided by 8 here), `speed` scales the frame count, and `height` is the hop's peak. */
u32 div_scaled_fixed(u32 frames, u32 dist, u32 height, u32 speed)
{
    dist = (s32)dist / 8;
    frames *= speed;
    frames -= dist;
    return (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-height * frames * frames, dist * dist) + height) << 8;
}

/* Returns the party member at index. An index at or past unk10B (callers pass 0xFF) means the
   owner's active member, found by find_active_entry; NULL if there is none. */
struct FieldObj *owner_entry(struct Room *owner, u16 index)
{
    u8 activeIdx;

    if (index >= owner->entryCount)
    {
        if (find_active_entry(owner, &activeIdx) == 0)
        {
            goto fail;
        }
        index = activeIdx;
    }
    return (*(owner->entries + index));
fail:
    return NULL;
}

/* Loads one hop/bob table entry from the enemy's record, at halfword index: the phase angle (unk2F4) from
 * the first halfword, the phase step (unk2F8) from the second. */
void load_hop_entry(struct FieldObj *ent, s16 index)
{
    s16 *entry = (s16 *)((struct Record *)ent->ai.rec) + index;

    ent->arcPos = entry[0];
    ent->arcStep = entry[1];
}

/* Sets the enemy's timer (unk1D4) from entry index of the u16 table in its record. */
void set_timer_from_table(struct FieldObj *ent, s16 index)
{
    ent->ai.timer = ((u16 *)((struct Record *)ent->ai.rec))[index];
}

/* Sets the enemy's hit box (struct HitBox at +0x100) from the four signed bytes of its record at index * 2:
 * left, bottom, right, top. Each is in tiles, so << 4 gives pixels, and + 8 centres the edge. */
void load_hit_box_bytes(struct FieldObj *ent, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)ent + 0x100);
    s8 *edges = (s8 *)((struct Record *)ent->ai.rec) + index * 2;

    hit->hitLeft = (edges[0] << 4) + 8;
    edges++;
    hit->hitBottom = (edges[0] << 4) + 8;
    edges++;
    hit->hitRight = (edges[0] << 4) + 8;
    hit->hitTop = (edges[1] << 4) + 8;
}

/* Sets the hit box edges (left, bottom, right, top) from the four s16 values at box entry `index`.
 * Each value is a tile coordinate (16 px); the edge is centred, so 8 is added. */
void load_hit_box_words(struct FieldObj *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    s16 *entry = ((s16 *)obj->ai.sensor) + index;
    s32 tile = entry[0];

    hit->hitLeft = (tile << 4) + 8;
    entry++;
    tile = entry[0];
    hit->hitBottom = (tile << 4) + 8;
    entry++;
    tile = entry[0];
    hit->hitRight = (tile << 4) + 8;
    tile = entry[1];
    hit->hitTop = (tile << 4) + 8;
}

/* Copies the four wait times (unk128) from the enemy's record, starting at entry index. */
void load_record_words_128(struct FieldObj *ent, s16 index)
{
    u16 *src = (u16 *)((struct Record *)ent->ai.rec) + index;
    s16 i;

    for (i = 0; i < 4; i++, src++)
    {
        ent->ai.params.wander.wait[i] = *src;
    }
}

/* Picks one of the enemy's 4 wander entries at random: its wander distance and its level (unk108 table). */
void obj_pick_random_entry(struct FieldObj *ent)
{
    u16 *dist = ent->ai.params.wander.speed;
    struct Sprite *sprite;
    s32 pick;
    u16 level;

    pick = rand_below(4, mt19937_next());
    sprite = ent->sprite;
    level = ent->ai.params.wander.animSpeed[(u16)pick];
    ent->animSpeed = level;
    sprite->animSpeed = level;
    dist += (u16)pick;
    ent->moveSpeed = *dist;
}

/* Empty tick handler: does nothing. It has no direct callers in the C; it is reached through a function
 * pointer. */
void tick_fire_indirect(void)
{
}

/* Empty hook: does nothing. Nothing else in the project calls it by name. */
void enemy_motion_noop(void)
{
}

/* Counts the body's timer (unk1D2) down. When it has run out, sets the object's lined-up flag (unk1D6 bit 0),
   clears its moving flag (bit 1), and runs the body's next handler (unk1AC) on the object. */
void body_timer_tick(void *ctx, struct FieldObj *ent, EnemyFn *out)
{
    struct FieldObj *body = ent->u.enemy.body;

    decrement_body_timer(body);
    if (ent->ai.waitTimer == 0)
    {
        ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 1;
        ((struct Flags8 *)&ent->ai.flags.byte)->bit1 = 0;
        *out = body->ai.nextHandler;
        (*out)(ctx, ent, out);
    }
}

/* Counts down the body's wait timer (unk1D2). When it runs out, the object is lined up (unk1D6 bit 0),
 * stops moving (bit 1), and the body's next handler (unk1AC) is written to *next. */
void tick_body_timer(void *ctx, struct FieldObj *obj, EnemyFn *next)
{
    struct FieldObj *body = obj->u.enemy.body;
    s32 wait = body->ai.waitTimer - 1;

    body->ai.waitTimer = wait;
    if ((u16)wait == 0)
    {
        ((struct Flags8 *)&obj->ai.flags.byte)->bit0 = 1;
        ((struct Flags8 *)&obj->ai.flags.byte)->bit1 = 0;
        *next = body->ai.nextHandler;
    }
}

/* One frame of a hop or bob: unk18 moves by the sine of the phase angle unk2F4 (gSineTable / 0x80). The phase
 * then turns by unk2F8 times the signed byte unk239, rounded to 1/16, and wraps at 0x100. */
void update_hop_phase(struct FieldObj *obj)
{
    s32 step;

    obj->zOffset += gSineTable[((u32)obj->arcPos) & 0xFF] / 0x80;
    step = obj->arcStep * (s8)obj->animSpeed;
    obj->arcPos = ((step + 8) / 0x10 + ((u32)obj->arcPos)) & 0xFF;
}

/* Advances a jump by one frame while jumpFrames runs: the height (unk18) gains jumpVz, jumpVz loses
 * accel (gravity) and jumpFrames counts up. At the ground the jump ends: jumpFrames is -1 and the
 * jump bit (unk2B5 bit 3) is cleared. */
void obj_jump_arc_step(struct FieldObj *obj)
{
    if (obj->jumpFrame != -1)
    {
        obj->zOffset += obj->speedZ;
        obj->speedZ -= obj->gravity;
        obj->jumpFrame++;
        if (obj->zOffset <= 0)
        {
            obj->zOffset = 0;
            obj->jumpFrame = -1;
            ((struct Flags8 *)&obj->move.bytes.b2B5)->bit3 = 0;
        }
    }
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0813A064(void)
{
}

void start_linked_state(struct Room *owner, struct FieldObj *obj)
{
    /* Starts the linked state: the partner at the enemy's link index is looked up, the object goes to
       state 1 with its sprite slot 0 synced, its cell is set from the facing's low two bits (plus 4),
       and its mode is 0x10. The next step is obj_link_sprites. */
    owner_entry(owner, ((struct HitBox *)((u8 *)obj + 0x100))->linkIndex);
    obj_set_state((struct FieldObj *)obj, 1);
    obj_sync_sub_slot((struct FieldObj *)obj, 0);
    obj_set_cell_coord((struct FieldObj *)obj, (((u32)obj->touch.bytes.b24 << 29) >> 30) + 4, 0);
    flags_obj_set_mode((struct FieldObj *)obj, 0x10);
    obj->ai.state = obj_link_sprites;
}

/* Marks the enemy's flags 0x1D6 bit 0 on and bit 1 off, then makes its queued state (states[1]) the
 * current one. */
void set_flags_1d6_copy(void *ctx, struct FieldObj *ent, EnemyFn *states)
{
    ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 1;
    ((struct Flags8 *)&ent->ai.flags.byte)->bit1 = 0;
    states[0] = states[1];
}

/* Moves an enemy on to its next handler: if the enemy's 0x40 flag (unk214) is set, its pending state
 * is applied first (obj_apply_state_a). Then the next handler in the pair (slot 1) becomes the current one (slot 0). */
void advance_handler_slot(void *unused, struct FieldObj *enemy, EnemyFn *handlers)
{
    if (enemy->flags.bytes.b214 & 0x40)
    {
        obj_apply_state_a((struct FieldObj *)enemy);
    }
    handlers[0] = handlers[1];
}

/* Starts the enemy moving toward a party member of its owner: the active partner that
 * find_active_entry returns, or else the one picked by the owner's flag bit 2. It then sets the
 * enemy's move flags and points *nextState at move_step_handler. */
void link_to_owner_entry(struct Room *owner, struct FieldObj *obj, EnemyFn *nextState)
{
    u8 idx;

    if (find_active_entry(owner, &idx) == 0)
    {
        idx = (u32)(owner->flags208 << 29) >> 31;
    }
    {
        struct FieldObj *bro = *(owner->entries + idx);
        obj_start_move_quarter(obj, 0, bro->posX, bro->posY);
    }
    obj_move_interp(obj);
    ((struct Flags8 *)&obj->ai.flags.byte)->bit1 = 1;
    ((struct Flags8 *)&obj->ai.flags.byte)->bit0 = 0;
    ((struct Flags8 *)&obj->ai.flags.byte)->bit3 = 0;
    ((struct Flags8 *)&obj->ai.flags.byte)->bit2 = 0;
    *nextState = move_step_handler;
}

/* Runs one step of the enemy's move. While advance_move_step returns 1 the move is still going, so
 * obj_move_interp moves the enemy on. When it's over, unk1D6 bit 1 (moving) is cleared, bit 0 (lined up)
 * is set, and the next handler (out[1]) takes over. */
void move_step_handler(void *ctx, struct FieldObj *ent, EnemyFn *out)
{
    if (advance_move_step(ctx, ent) == 1)
    {
        obj_move_interp(ent);
    }
    else
    {
        ((struct Flags8 *)&ent->ai.flags.byte)->bit1 = 0;
        ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 1;
        out[0] = out[1];
    }
}

/* One frame of an enemy's run: calls its movement handler (slot 0 of unk1A0, which may move the
 * next-state slot too). When the handler sets bit 0 of unk1D6 and clears bit 1, the enemy's state
 * switches to the queued state in unk19C. */
void obj_state_run_advance(void *ctx, struct FieldObj *ent)
{
    EnemyFn *slot = &ent->ai.handler[0];
    EnemyFn moveFn = slot[0];
    u8 flags;

    moveFn(ctx, ent, slot);
    flags = ent->ai.flags.byte;
    if ((flags & 2) == 0 && (flags << 31) != 0)
    {
        ent->ai.state = ent->ai.nextState;
    }
}

/* Enters the run state: loads the enemy's record and path points, makes run_state_handler its
 * per-frame handler, sets both next-state slots to setup_offset_target_state, and runs the handler
 * once right away. */
void enter_run_state(void *ctx, struct FieldObj *ent)
{
    EnemyFn handler;

    load_record_fields(ent, 0);
    load_path_points(ent, 0);
    ent->ai.state = run_state_handler;
    handler = ent->ai.state;
    ent->ai.handler[0] = setup_offset_target_state;
    ent->ai.handler[1] = setup_offset_target_state;
    handler(ctx, ent);
}

/* Picks the direction toward the owner, offsets the enemy randomly in that direction, starts
   its move to the point (vecX, vecY) in 8.8 fixed point, takes the first step and switches
   the enemy's handler to move_handler_timed_settle. */
void setup_random_offset_state(void *ctx, struct FieldObj *ent, EnemyFn *out)
{
    u32 dir = obj_pick_dir_toward_owner(ctx, ent);

    obj_random_offset(ent, dir);
    obj_start_move_to_target(ent, 1, ent->ai.vecX << 8, ent->ai.vecY << 8);
    obj_step_toward_target_08138FDC(ent);
    *out = move_handler_timed_settle;
}

/* Enters the idle hop state: loads the record and hit box, makes obj_state_run_hop_phase the
   per-frame state, and runs setup_random_offset_state through the next-state slots to pick the
   next move. Then advances the hop phase if its phase step is set. */
void enter_idle_hop_state(void *ctx, struct FieldObj *ent)
{
    EnemyFn *nextState;
    EnemyFn pick;

    load_record_fields(ent, 0);
    load_hit_box(ent, 0);
    ent->ai.state = obj_state_run_hop_phase;
    nextState = &ent->ai.handler[0];
    ent->ai.handler[0] = setup_random_offset_state;
    ent->ai.handler[1] = setup_random_offset_state;
    pick = nextState[0];
    pick(ctx, ent, nextState);
    if (ent->arcStep != 0)
    {
        update_hop_phase(ent);
    }
}

/* Restarts the run state: clears the "give up on X block" flag (unk2B6 bit 6, see advance_move_step),
 * then enters the run state again. */
void restart_run_state(void *ctx, struct FieldObj *ent)
{
    ((struct Flags8 *)&ent->move.bytes.b2B6)->bit6 = 0;
    enter_run_state(ctx, ent);
}

/* Sets bit 6 (0x40) of the enemy's flags byte unk2B6, then enters the idle hop state. */
void set_flag_enter_idle_hop(void *ctx, struct FieldObj *ent)
{
    int flags = ent->move.bytes.b2B6;

    flags |= 0x40;
    ent->move.bytes.b2B6 = flags;
    enter_idle_hop_state(ctx, ent);
}

/* Enemy setup: picks a move vector toward the owner entry named by the enemy's link index,
   starts a move to that vector (scaled to 8.8 fixed point), tries a hop, takes one step of
   the move, and makes obj_pick_next_state the enemy's next state. */
void setup_pick_next_state(void *ctx, struct FieldObj *obj, EnemyFn *nextState)
{
    struct FieldObj *partner = owner_entry(ctx, ((struct HitBox *)((u8 *)obj + 0x100))->linkIndex);

    obj_pick_move_vector(obj, (struct FieldObj *)partner);
    obj_start_move_to_target(obj, 1, obj->ai.vecX << 8, obj->ai.vecY << 8);
    obj_try_start_hop(obj);
    obj_step_toward_target_08138FDC(obj);
    *nextState = obj_pick_next_state;
}

// Setup state for an enemy that moves relative to its owner: picks the move vector toward the
// partner its hit box links to, starts a one-step move from its own position (vec << 8), takes
// the first step, and makes move_handler_timed_settle the next state.
void setup_owner_offset_state(void *ctx, struct FieldObj *enemy, EnemyFn *nextState)
{
    struct FieldObj *partner = owner_entry(ctx, ((struct HitBox *)((u8 *)enemy + 0x100))->linkIndex);

    obj_pick_move_vector(enemy, (struct FieldObj *)partner);
    obj_start_move_to_target(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    obj_step_toward_target_08138FDC(enemy);
    *nextState = move_handler_timed_settle;
}

/* Takes one orbit step, then turns the enemy to face its movement: the 16-bit angle of this frame's
 * move is cut into 8 facing stages (0xFFFF when it did not move). A changed stage is stored in unk24's
 * low 3 bits through obj_set_stage. Leaves vx at 1. */
void update_facing_from_motion(void *ctx, struct FieldObj *obj)
{
    s32 dx;
    s32 dy;
    u32 stage;

    obj_orbit_circle_step(obj);
    dx = obj->posX - obj->prev.posX;
    dy = obj->posY - obj->prev.posY;
    if ((dx | dy) != 0)
    {
        stage = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        stage = 0xFFFF;
    }
    if (stage != (((u32)obj->touch.bytes.b24 << 29) >> 29))
    {
        obj_set_stage((struct FieldObj *)obj, stage);
    }
    obj->speedX = 1;
}

/* Enemy move handler: moves the enemy on (advance_move_step, plus the hop landing while unk2B5 bit 3
 * is set). Once the move is over it picks one of its 4 waits (unk128) at random; a non-zero wait
 * goes to tick_store to count down, and no wait goes straight on to the next handler. */
void move_handler_random_wait(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    if (advance_move_step(ctx, obj) == 1)
    {
        obj_step_toward_target_08138FDC(obj);
        if ((obj->move.bytes.b2B5 & 8) == 0)
        {
            obj_try_start_hop(obj);
        }
    }
    else
    {
        obj->ai.waitTimer = obj->ai.params.wander.wait[rand_below(4, mt19937_next())];
        out[0] = obj->ai.waitTimer == 0 ? out[1] : tick_store;
    }
}

/* Starts a random move: picks a random facing and velocity, tries a hop, steps toward the target, and
 * makes move_handler_random_wait the enemy's next handler. */
void start_random_move_wait(void *ctx, struct FieldObj *ent, EnemyFn *handlerSlot)
{
    obj_random_facing_target(ent);
    obj_velocity_from_facing(ent);
    obj_try_start_hop(ent);
    obj_step_toward_target_08138FDC(ent);
    *handlerSlot = move_handler_random_wait;
}

/* Enemy update while it hops and lands: runs the current handler from unk1A0[0] (which may move
   on to the next one through the slot), then, if the hop flag (bit 3 of unk2B5) is set, steps the landing. */
void obj_state_run_hop_landing(void *ctx, struct FieldObj *ent)
{
    EnemyFn *slot = &ent->ai.handler[0];
    EnemyFn handler = slot[0];

    handler(ctx, ent, slot);
    if (ent->move.bytes.b2B5 & 8)
    {
        obj_hop_landing_step(ent);
    }
}

/* Enemy state handler: when flag 0x40 of unk214 is set, applies the object's state A first. Then runs
 * the next handler in the slot (slot[1]) with the same arguments. */
void obj_callback_apply_and_run(void *ctx, struct FieldObj *ent, EnemyFn *slot)
{
    if (ent->flags.bytes.b214 & 0x40)
    {
        obj_apply_state_a((struct FieldObj *)ent);
    }
    slot[1](ctx, ent, slot);
}

/* Enemy setup: picks a random move that fits in the area (obj_random_offset with side 0xFF), then
   starts it along the enemy's current vector (scaled to 8.8 fixed point), tries a hop, takes one step
   and the hop landing, and makes obj_pick_next_state the enemy's next state. */
void setup_random_offset_settle(void *ctx, struct FieldObj *obj, EnemyFn *nextState)
{
    obj_random_offset(obj, 0xFF);
    obj_start_move_to_target(obj, 1, obj->ai.vecX << 8, obj->ai.vecY << 8);
    obj_try_start_hop(obj);
    obj_step_toward_target_08138FDC(obj);
    obj_hop_landing_step(obj);
    *nextState = obj_pick_next_state;
}

/* Move handler for an enemy. While advance_move_step reports the move running, the enemy is interpolated
   along it. When the move ends it picks a random wait from unk128: a nonzero wait switches to tick_store
   and keeps the saved state (unk1AC); a zero wait goes straight to the saved state and marks the enemy
   (unk1D6 bit 0). The next state goes in states[0]. */
void move_handler_timed_callback(void *ctx, struct FieldObj *obj, EnemyFn *states)
{
    if (advance_move_step(ctx, obj) == 1)
    {
        obj_move_interp(obj);
    }
    else
    {
        obj->ai.waitTimer = obj->ai.params.wander.wait[rand_below(4, mt19937_next())];
        if (obj->ai.waitTimer != 0)
        {
            states[0] = tick_store;
            obj->ai.nextHandler = states[1];
        }
        else
        {
            states[0] = states[1];
            ((struct Flags8 *)&obj->ai.flags.byte)->bit1 = 0;
            ((struct Flags8 *)&obj->ai.flags.byte)->bit0 = 1;
        }
    }
}

/* Sets up an enemy's random-offset move: steps the random offset, starts a quarter-speed move from its
 * vecX/vecY position (in 1/256 units), interpolates it once, and hands over to move_handler_timed_callback. */
void setup_offset_target_state(void *ctx, struct FieldObj *ent, EnemyFn *out)
{
    obj_random_offset_step(ent);
    obj_start_move_quarter(ent, 0, ent->ai.vecX << 8, ent->ai.vecY << 8);
    obj_move_interp(ent);
    *out = move_handler_timed_callback;
}

/* Enemy state step once a move is under way: while advance_move_step reports the move still going,
 * the enemy keeps stepping toward its target. When the move is over it picks one of its 4 waits (unk128)
 * at random. A non-zero wait hands over to tick_store, and handlers[1] is kept in unk1AC to run after the
 * wait. With no wait it goes straight on to handlers[1], clearing unk1D6 bit 1 (moving) and setting bit 0. */
void move_handler_timed_settle(void *ctx, struct FieldObj *obj, EnemyFn *handlers)
{
    if (advance_move_step(ctx, obj) == 1)
    {
        obj_step_toward_target_08138FDC(obj);
    }
    else
    {
        obj->ai.waitTimer = obj->ai.params.wander.wait[rand_below(4, mt19937_next())];
        if (obj->ai.waitTimer != 0)
        {
            handlers[0] = tick_store;
            obj->ai.nextHandler = handlers[1];
        }
        else
        {
            handlers[0] = handlers[1];
            ((struct Flags8 *)&obj->ai.flags.byte)->bit1 = 0;
            ((struct Flags8 *)&obj->ai.flags.byte)->bit0 = 1;
        }
    }
}

/* Enemy state setup for a short random move: picks a random offset (direction 0xFF), starts a move to
   that spot (vecX / vecY in 8.8 fixed point), takes its first step, then hands over to
   move_handler_timed_settle. */
void setup_random_offset_short(void *ctx, struct FieldObj *ent, EnemyFn *out)
{
    obj_random_offset(ent, 0xFF);
    obj_start_move_to_target(ent, 1, ent->ai.vecX << 8, ent->ai.vecY << 8);
    obj_step_toward_target_08138FDC(ent);
    *out = move_handler_timed_settle;
}

/* Enemy update while it hops: runs the current state handler from unk1A0[0] (which may change the
   state), then turns the hop phase by its step (unk2F8) when the step is set. */
void obj_state_run_hop_phase(void *ctx, struct FieldObj *ent)
{
    EnemyFn *handlerSlot = &ent->ai.handler[0];
    EnemyFn handler = handlerSlot[0];

    handler(ctx, ent, handlerSlot);
    if (ent->arcStep != 0)
    {
        update_hop_phase(ent);
    }
}

/* Calls start_linked_state through the state table: ctx is the owner, passed as void *. */
void call_start_linked_state(void *owner, struct FieldObj *ent)
{
    start_linked_state(owner, ent);
}

/* Enters the run state without loading the record or path points (the variant of enter_run_state
 * for enemies whose data is already in place): makes run_state_handler the per-frame handler,
 * sets both next-state slots to setup_pick_next_state, makes obj_callback_apply_and_run the
 * callback, and runs the handler once right away. */
void enter_run_state_a311(void *ctx, struct FieldObj *ent)
{
    EnemyFn handler;

    ent->ai.state = run_state_handler;
    handler = ent->ai.state;
    ent->ai.handler[0] = setup_pick_next_state;
    ent->ai.handler[1] = setup_pick_next_state;
    ent->ai.nextHandler = obj_callback_apply_and_run;
    handler(ctx, ent);
}

/* Enters the owner-offset state: obj_state_run_hop_phase becomes the enemy's update (unk198), both slots
   of unk1A0 (the next state) are set to setup_owner_offset_state, and the new update runs once. */
void enter_state_a6cd(void *ctx, struct FieldObj *ent)
{
    EnemyFn fn;

    ent->ai.state = obj_state_run_hop_phase;
    fn = ent->ai.state;
    ent->ai.handler[0] = setup_owner_offset_state;
    ent->ai.handler[1] = setup_owner_offset_state;
    fn(ctx, ent);
}

/* Enters the facing-from-motion state: update_facing_from_motion becomes the enemy's per-frame update
   (unk198) and runs once right away. */
void enter_state_a3b5(void *ctx, struct FieldObj *ent)
{
    ent->ai.state = update_facing_from_motion;
    ent->ai.state(ctx, ent);
}

/* Enters the hop-landing state: obj_state_run_hop_landing becomes the enemy's update, both slots of unk1A0 and
 * unk1AC are set to start_random_move_wait, and the update runs once now. */
void enter_state_hop_landing(void *ctx, struct FieldObj *ent)
{
    EnemyFn handler;

    ent->ai.state = obj_state_run_hop_landing;
    handler = ent->ai.state;
    ent->ai.handler[0] = start_random_move_wait;
    ent->ai.handler[1] = start_random_move_wait;
    ent->ai.nextHandler = start_random_move_wait;
    handler(ctx, ent);
}

/* Enters the run state: run_state_handler becomes the enemy's update, both slots of unk1A0 (the next
 * state and its copy) are set to setup_random_offset_settle, unk1AC is set to obj_callback_apply_and_run,
 * and the handler runs once now. */
void enter_run_state_a511(void *ctx, struct FieldObj *ent)
{
    EnemyFn fn;

    ent->ai.state = run_state_handler;
    fn = ent->ai.state;
    ent->ai.handler[0] = setup_random_offset_settle;
    ent->ai.handler[1] = setup_random_offset_settle;
    ent->ai.nextHandler = obj_callback_apply_and_run;
    fn(ctx, ent);
}

/* Makes run_state_handler the enemy's state handler, points both unk1A0 slots
 * at obj_random_pose, then runs the handler once. */
void enter_run_state_76b5(void *ctx, struct FieldObj *ent)
{
    EnemyFn handler;

    ent->ai.state = run_state_handler;
    handler = ent->ai.state;
    ent->ai.handler[0] = obj_random_pose;
    ent->ai.handler[1] = obj_random_pose;
    handler(ctx, ent);
}

/* Enters the run state for an enemy whose data is already loaded: run_state_handler becomes the
 * enemy's update, both slots of unk1A0 (the next state and its copy) are set to
 * setup_offset_target_state, and the handler runs once now. */
void enter_run_state_a5d5(void *ctx, struct FieldObj *ent)
{
    EnemyFn fn;

    ent->ai.state = run_state_handler;
    fn = ent->ai.state;
    ent->ai.handler[0] = setup_offset_target_state;
    ent->ai.handler[1] = setup_offset_target_state;
    fn(ctx, ent);
}

/* Enters the short idle-hop state: obj_state_run_hop_phase becomes the enemy's update (unk198), both slots
 * of unk1A0 (the next state) are set to setup_random_offset_short, and the new update runs once. */
void enter_idle_hop_a689(void *ctx, struct FieldObj *ent)
{
    EnemyFn fn;

    ent->ai.state = obj_state_run_hop_phase;
    fn = ent->ai.state;
    ent->ai.handler[0] = setup_random_offset_short;
    ent->ai.handler[1] = setup_random_offset_short;
    fn(ctx, ent);
}

/* Loads the enemy's movement parameters from its record: a u16 mask, then one block per set bit.
 * Bit 0: 4 u16 wait times (unk128), bit 1: 4 u16 wander distances, bit 2: 4 s8 values (unk108),
 * bit 3: 4 u16 (unk110), bit 4: 4 u16 (unk118), bit 5: 2 s8 wander steps, bit 6: the two chances
 * (percent) of stepping toward the owner along x and y; bits 12-15 go to unk33D's high nibble.
 * u16 blocks are 8 bytes. Bit 6 reads from where the last s8 block ended, as the game does. */
void reset_record_fields(struct FieldObj *obj)
{
    s32 highBits;
    u8 *fields = (u8 *)obj + 0x100;
    u8 *src;
    u8 *cursor;
    u32 maskWord;
    u32 mask;

    src = (u8 *)((struct Record *)obj->ai.rec);
    maskWord = *(u16 *)src;
    src += 2;
    maskWord <<= 16;
    mask = (s32)maskWord >> 16;
    if ((mask & 1) != 0)
    {
        cpu_set(src, (u8 *)obj + 0x128, 4); /* unk128 */
        src += 8;
    }
    if ((mask & 2) != 0)
    {
        cpu_set(src, fields, 4); /* wanderDist */
        src += 8;
    }
    if ((mask & 4) != 0)
    {
        cursor = src;
        ((s16 *)fields)[4] = *(s8 *)cursor; /* unk108[0..3] */
        cursor++;
        ((s16 *)fields)[5] = *(s8 *)cursor;
        cursor++;
        ((s16 *)fields)[6] = *(s8 *)cursor;
        cursor++;
        ((s16 *)fields)[7] = *(s8 *)cursor;
        cursor++;
        src = cursor;
    }
    if ((mask & 8) != 0)
    {
        cpu_set(src, (u8 *)obj + 0x110, 4); /* unk110 */
        src += 8;
    }
    if ((mask & 0x10) != 0)
    {
        cpu_set(src, (u8 *)obj + 0x118, 4); /* unk118 */
        src += 8;
    }
    if ((mask & 0x20) != 0)
    {
        cursor = src;
        ((s16 *)fields)[0x18] = *(s8 *)cursor; /* wanderSteps[0..1] */
        cursor++;
        ((s16 *)fields)[0x19] = *(s8 *)cursor;
        cursor++;
    }
    if ((mask & 0x40) != 0)
    {
        *((u8 *)obj + 0x140) = cursor[0]; /* unk140, unk141 */
        *((u8 *)obj + 0x141) = cursor[1];
    }
    highBits = 0xF000;
    highBits &= mask;
    if (highBits != 0)
    {
        ((struct Nibble33D *)obj)->hi4 = maskWord >> 28;
    }
}

/* Reads the four edge values of one box entry, at byte `index`, into box[] scaled by 16. The entry comes from
 * obj->rec when flags bit 4 is set and from obj->box when it is clear. Flags bits 0-3 pick the element type:
 * u8, u16, s8 or s16. */
void obj_box_to_stack(s16 *box, struct FieldObj *obj, u16 flags, u16 index)
{
    u32 flagsHigh = flags >> 4;
    u32 one = 1;
    u32 fromBox = one & ~flagsHigh;
    u32 sel = fromBox;

    if (flags & 1)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)(struct Record **)&obj->ai.rec;
        u8 *entry = *(u8 **)(base + off) + index;
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 2)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)(struct Record **)&obj->ai.rec;
        u16 *entry = (u16 *)(*(u8 **)(base + off) + index);
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 4)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)(struct Record **)&obj->ai.rec;
        s8 *entry = *(s8 **)(base + off) + index;
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)(struct Record **)&obj->ai.rec;
        s16 *entry = (s16 *)(*(u8 **)(base + off) + index);
        box[0] = *entry++ * 16;
        box[3] = *entry++ * 16;
        box[1] = entry[0] * 16;
        box[2] = entry[1] * 16;
    }
}

/* Writes the four values of one of the object's collision boxes to out. The box table is at obj + 0x1B0 (two
   pointers: box set 0 or 1, picked by flags bit 4), and index is the offset of the box in it. Flags bit 2: the values
   are signed bytes, bit 3: signed halfwords. out[0] and out[3] are negated, all four are shifted left by 4. */
void obj_box_mirror_to_stack(s16 *out, struct FieldObj *ent, u16 flags, u16 index)
{
    u32 sel;
    u32 high = flags >> 4;
    u32 set = 1;
    s32 val;
    set &= ~high;
    sel = set;
    if (flags & 4)
    {
        u32 off = set * (sizeof(void *));
        u8 *base = ((u8 *)ent) + 0x1B0;
        s8 *p = (*((s8 **)(base + off))) + index;
        out[0] = (-(*(p++))) << 4;
        out[3] = (-(*(p++))) << 4;
        out[1] = p[0] << 4;
        out[2] = p[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * (sizeof(void *));
        u8 *base = ((u8 *)ent) + 0x1B0;
        s16 *p = (s16 *)((*((u8 **)(base + off))) + index);
        val = *p;
        out[0] = (-val) << 4;
        p++;
        val = *p;
        out[3] = (-val) << 4;
        p++;
        val = p[0];
        out[1] = val << 4;
        val = p[1];
        out[2] = val << 4;
        off = off;
    }
}

/* Loads a 6-value box into out[] from the enemy's box table (obj + 0x1B0: one pointer per orientation, picked by
 * flags bit 4). The flags pick the element type (bit 0 u8, bit 1 u16, bit 2 s8, bit 3 s16) at byte offset `index`,
 * and each value is scaled to 1/16 units. */
void load_box_oriented(s16 *out, struct FieldObj *obj, u32 flagsArg, u32 offsetArg)
{
    u16 flags = flagsArg;
    u16 index = offsetArg;
    u32 high = flags >> 4;
    u32 one = 1;
    u32 mirror = one & ~high;
    u32 sel = mirror;

    if (flags & 1)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        u8 *p = *(u8 **)(base + off) + index;
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 2)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        u16 *p = (u16 *)(*(u8 **)(base + off) + index);
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 4)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        s8 *p = *(s8 **)(base + off) + index;
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        s16 *p = (s16 *)(*(u8 **)(base + off) + index);
        out[0] = *p++ * 16;
        out[3] = *p++ * 16;
        out[5] = *p++ * 16;
        out[1] = *p++ * 16;
        out[2] = p[0] * 16;
        out[4] = p[1] * 16;
    }
}

struct Box6
{
    s16 left;
    s16 right;
    s16 top;
    s16 bottom;
    s16 zTop;
    s16 zBottom;
};

struct State
{
    u8 filler0[0x1A0];
    u32 handler;
    u8 filler1A4[0x1AC - 0x1A4];
    u32 callback;
    u8 filler1B0[0x1D2 - 0x1B0];
    u16 timer;      /* frames until the callback runs */
    u8 filler1D4[0x1D6 - 0x1D4];
    u8 flags;       /* bit 0: lined up (timer ran out); bit 1: moving */
};

/* Direction bits collide_boxes returns: the axes obj may step along (each rolled against its
 * percent chance, with `margin` room left inside obj's box), or COLLIDE_DIR_NONE. */
enum CollideDir
{
    COLLIDE_DIR_NEG_Y = 1,
    COLLIDE_DIR_POS_X = 2,
    COLLIDE_DIR_POS_Y = 4,
    COLLIDE_DIR_NEG_X = 8,
    COLLIDE_DIR_NONE = 0xFF
};

/* Which of the owner's two targets (tgtA, tgtB) box_hit_kind tests a hit box against. */
enum BoxHitKind
{
    BOX_HIT_NONE = 0,   /* never hits */
    BOX_HIT_A = 1,      /* tgtA */
    BOX_HIT_B = 2,      /* tgtB */
    BOX_HIT_EITHER = 3, /* tgtA or tgtB */
    BOX_HIT_BOTH = 4    /* tgtA and tgtB */
};

/* box_overlap_xy's three tests: whether a's and b's boxes overlap along x (unk272 wide, centred
 * on x), y (unk276 deep, towards -y) and z (unk274 tall, from z + dz up). Ends count as overlap. */
static inline u32 box_overlap_x(struct FieldObj *a, struct FieldObj *b)
{
    u16 halfA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(a->boxWidth, 2);
    u16 halfB = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(b->boxWidth, 2);
    u32 hit = 0;

    if (a->posX + halfA >= b->posX - halfB && a->posX - halfA <= b->posX + halfB)
        hit = 1;
    return hit;
}

static inline u32 box_overlap_y(struct FieldObj *a, struct FieldObj *b)
{
    u32 hit = 0;

    if (a->posY >= b->posY - b->boxDepth && a->posY - a->boxDepth <= b->posY)
        hit = 1;
    return hit;
}

static inline u32 box_overlap_z(struct FieldObj *a, struct FieldObj *b)
{
    s32 za = a->posZ + a->zOffset;
    s32 zb = b->posZ + b->zOffset;
    u16 ha = a->boxHeight;
    u16 hb = b->boxHeight;
    u32 hit = 0;

    if (za + ha >= zb && za <= zb + hb)
        hit = 1;
    return hit;
}

/* What zone_point_code and zone_overlap_code return: which of obj's two entities (entA, entB)
 * are inside the zone. */
enum ZoneHit
{
    ZONE_HIT_NONE = -1,
    ZONE_HIT_A = 0,
    ZONE_HIT_B = 1,
    ZONE_HIT_BOTH = 2
};

/*
 * Tests the object's two points (entA, entB) against a zone's rectangle from its romBox, grown by
 * margin. Returns -1 when neither point is inside, 0 when only point A is, 1 when only point B is,
 * and 2 when both are.
 */
s8 zone_point_code(struct Room *obj, struct FieldObj *zone, s32 margin)
{
    s16 *p = (s16 *)zone->ai.sensor;
    s16 box[8];
    s8 code = -1;

    box[0] = *p++ * 0x10 - margin;
    box[3] = *p++ * 0x10 - margin;
    box[1] = *p++ * 0x10 + margin;
    box[2] = *p * 0x10 + margin;

    if (point_in_box(box, (struct FieldObj *)((struct FieldObj *)obj->entries[0]), 0x7FFF, 0))
        code = 0;
    if (point_in_box(box, (struct FieldObj *)((struct FieldObj *)obj->entries[1]), 0x7FFF, 0))
    {
        if (code == 0)
            code = 2;
        else
            code = 1;
    }
    return code;
}

/* Which of obj's two entities stand in zone (enum ZoneHit): first the zone's ROM rectangle
 * grown by margin (zone_point_code), at the zone's own height, then the zone's box
 * (obj_box_to_stack) against each entity's box. */
s8 zone_overlap_code(struct Room *obj, struct FieldObj *zone, u32 margin)
{
    s16 box[8];
    s8 inRect = zone_point_code(obj, zone, margin);
    s8 result;

    if (inRect == ZONE_HIT_NONE)
        return ZONE_HIT_NONE;
    if (inRect == ZONE_HIT_A)
    {
        if (zone->posZ != ((struct FieldObj *)obj->entries[0])->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_B)
    {
        if (zone->posZ != ((struct FieldObj *)obj->entries[1])->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_BOTH)
    {
        if (zone->posZ != ((struct FieldObj *)obj->entries[0])->posZ &&
            zone->posZ != ((struct FieldObj *)obj->entries[1])->posZ)
            return ZONE_HIT_NONE;
    }

    result = ZONE_HIT_NONE;
    obj_box_to_stack(box, zone, 0x28, 8);
    box[0] = -box[0];
    box[3] = -box[3];
    if ((u8)boxes_overlap(box, (struct FieldObj *)zone,
                          (struct FieldObj *)((struct FieldObj *)obj->entries[0]), 0, 0))
        result = ZONE_HIT_A;
    if ((u8)boxes_overlap(box, (struct FieldObj *)zone,
                          (struct FieldObj *)((struct FieldObj *)obj->entries[1]), 0, 0))
    {
        if (result == ZONE_HIT_A)
            result = ZONE_HIT_BOTH;
        else
            result = ZONE_HIT_B;
    }
    return result;
}

/* Loads other's hit box (boxFmt/boxOffset, see load_box_oriented) and tests it against owner's
 * targets as kind (enum BoxHitKind) says. Returns 1 on a hit, 0 otherwise; unknown kinds count as hits. */
u32 box_hit_kind(struct Room *owner, struct FieldObj *other, u16 boxFmt, u16 boxOffset, u16 kind)
{
    s16 box[8];

    if (kind == BOX_HIT_NONE)
        return 0;
    load_box_oriented(box, other, boxFmt, boxOffset);
    switch (kind)
    {
    case BOX_HIT_A:
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)other, (struct FieldObj *)owner->subA, box[4],
                                       box[5]))
            return 1;
        return 0;
    case BOX_HIT_B:
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)other, (struct FieldObj *)owner->subB, box[4],
                                       box[5]))
            return 1;
        return 0;
    case BOX_HIT_EITHER:
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)other, (struct FieldObj *)owner->subA, box[4],
                                       box[5]))
            return 1;
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)other, (struct FieldObj *)owner->subB, box[4],
                                       box[5]))
            return 1;
        return 0;
    case BOX_HIT_BOTH:
        if (!(u8)boxes_overlap_oriented(box, (struct FieldObj *)other, (struct FieldObj *)owner->subA, box[4],
                                        box[5]))
            return 0;
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)other, (struct FieldObj *)owner->subB, box[4],
                                       box[5]))
            return 1;
        return 0;
    }
    return 1;
}

/*
 * Whether obj's collision box, standing at (x, y) with its feet at height z, runs into a blocking
 * tile of ctx's map: tests the point itself, then the box's back-left, back-right, front-left and
 * front-right corners (back = bodyDepth towards -y), each bodyHeight tall. Returns 1 on the first
 * blocked point, else 0. dir and flags go to tile_blocks_move.
 */
u8 probe_body_hit(struct FieldObj *ctx, struct FieldObj *obj, s32 x, s32 y, s32 z, u8 dir, u16 *flags)
{
    s32 cornerX;
    u32 hit;

    hit = tile_blocks_move((struct Room *)ctx, x, y, z, obj->tileBoxHeight, dir, flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->tileBoxWidth, 2);
    cornerX = x - cornerX;
    hit = tile_blocks_move((struct Room *)ctx, cornerX, y - obj->tileBoxDepth, z, obj->tileBoxHeight, dir,
                           flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->tileBoxWidth, 2);
    cornerX = cornerX + x;
    hit = tile_blocks_move((struct Room *)ctx, cornerX, y - obj->tileBoxDepth, z, obj->tileBoxHeight, dir,
                           flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->tileBoxWidth, 2);
    cornerX = x - cornerX;
    hit = tile_blocks_move((struct Room *)ctx, cornerX, y, z, obj->tileBoxHeight, dir, flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->tileBoxWidth, 2);
    cornerX = cornerX + x;
    hit = tile_blocks_move((struct Room *)ctx, cornerX, y, z, obj->tileBoxHeight, dir, flags);
    return hit;
}

/* 1 when the two objects' boxes overlap on all three axes (x, y and z). */
u32 box_overlap_xy(struct FieldObj *a, struct FieldObj *b)
{
    u32 result = 0;

    if (box_overlap_x(a, b) && box_overlap_y(a, b) && box_overlap_z(a, b))
        result = 1;
    return result;
}

static inline void set_target_xy(struct FieldObj *obj, s32 x, s32 y)
{
    obj->moveDestX = x;
    obj->moveDestY = y;
}

void start_move_to(struct FieldObj *obj, s32 x, s32 y, s32 speed, SlotFlagArg zero)
{
    s32 frames;

    if (zero.value != 0)
    {
        x += obj->posX;
        y += obj->posY;
    }
    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    set_target_xy(obj, x, y);
    x -= obj->posX;
    y -= obj->posY;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x, 0x10);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y, 0x10);
    obj->ai.zSpan = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(x * x + y * y) << 4;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->ai.zSpan, speed);
    obj->ai.moveFrames = frames;
    obj->moveTime = frames;
    if ((u16)frames != 0)
    {
        obj->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x << 4, obj->moveTime);
        obj->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y << 4, obj->moveTime);
    }
    else
    {
        obj->speedY = 0;
        obj->speedX = 0;
    }
}

/* Starts a vertical move to height z (24.8; relative to the object's height z + dz if `relative`)
   at `speed` per frame: records start and target, the move's length and frame count, and the
   per-frame z speed (0 when the move takes no frames). The length is computed in 1/16 pixel like
   start_move_to_3d's. */
void start_move_to_b(struct FieldObj *obj, s32 z, s32 speed, ByteArg relative)
{
    s32 frames;

    if (relative.value != 0)
        z += obj->posZ + obj->zOffset;
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestZ = z;
    /* distance to go, in 1/16 pixel */
    z -= obj->moveStartZ;
    z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z, 0x10);
    obj->ai.zSpan = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(z * z) << 4;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->ai.zSpan, speed);
    obj->ai.moveFrames = frames;
    obj->moveTime = frames;
    if ((u16)frames != 0)
        obj->moveStepZ = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z << 4, obj->moveTime);
    else
        obj->moveStepZ = 0;
}

/* Starts a straight move to (x, y, z) (24.8; relative to the object's position if `relative`) at
   `speed` per frame: records start and target, the move's length and frame count, and the per-frame
   velocity (all 0 when the move takes no frames). The length is computed in 1/16 pixel so the squares
   don't overflow. */
void start_move_to_3d(struct FieldObj *obj, s32 x, s32 y, s32 z, s32 speed, ByteArg relative)
{
    s32 frames;

    if (relative.value != 0)
    {
        x += obj->posX;
        y += obj->posY;
        z += obj->posZ + obj->zOffset;
    }
    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestX = x;
    obj->moveDestY = y;
    obj->moveDestZ = z;
    /* distance to go, in 1/16 pixel */
    x -= obj->posX;
    y -= obj->posY;
    z -= obj->posZ + obj->zOffset;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x, 0x10);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y, 0x10);
    z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z, 0x10);
    obj->ai.zSpan = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(x * x + y * y + z * z) << 4;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->ai.zSpan, speed);
    obj->ai.moveFrames = frames;
    obj->moveTime = frames;
    if ((u16)frames != 0)
    {
        obj->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x << 4, obj->moveTime);
        obj->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y << 4, obj->moveTime);
        obj->moveStepZ = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z << 4, obj->moveTime);
    }
    else
    {
        obj->moveStepZ = 0;
        obj->speedY = 0;
        obj->speedX = 0;
    }
}

s8 wander_to_edge(struct FieldObj *obj, u16 dist, s32 speed)
{
    s16 *p = (s16 *)obj->ai.sensor;
    s32 x = obj->posX;
    s32 y = obj->posY;
    s32 step = dist << 8;
    s8 n = 0;
    s8 dirs[4];
    u32 facing;
    s32 xm;
    s32 ym;
    s32 xp;
    s32 yp;
    s32 (*divide)(s32, s32);

    xm = x - step;
    if (xm > *p++ << 12)
        dirs[n++] = 0;
    ym = y - step;
    if (ym > *p++ << 12)
        dirs[n++] = 1;
    xp = x + step;
    if (xp < *p++ << 12)
        dirs[n++] = 2;
    yp = y + step;
    if (yp < *p << 12)
        dirs[n++] = 3;
    if (n == 0)
        return -1;
    /* n is reused for the chosen direction */
    n = dirs[rand_below(n, mt19937_next())];
    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    switch (n)
    {
    case 0:
        obj->moveDestX = xm;
        obj->moveDestY = 0;
        obj->speedX = obj->moveDestX - obj->moveStartX;
        obj->speedX = obj->speedX / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        obj->speedY = 0;
        break;
    case 1:
        obj->moveDestX = 0;
        obj->moveDestY = ym;
        obj->speedX = 0;
        obj->speedY = obj->moveDestY - obj->moveStartY;
        obj->speedY = obj->speedY / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        break;
    case 2:
        obj->moveDestX = xp;
        obj->moveDestY = 0;
        obj->speedX = obj->moveDestX - obj->moveStartX;
        obj->speedX = obj->speedX / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        obj->speedY = 0;
        break;
    case 3:
        obj->moveDestX = 0;
        obj->moveDestY = yp;
        obj->speedX = 0;
        obj->speedY = obj->moveDestY - obj->moveStartY;
        obj->speedY = obj->speedY / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        break;
    }
    if ((obj->speedX | obj->speedY) != 0)
        facing = ((u32)angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8;
    else
        facing = 0xFF;
    obj->heading = facing;
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    do
    {
        obj->moveTime = divide(step, speed);
    } while (0);
    return n;
}

/*
 * Wander state for a diagonal walk: looks at the four diagonal moves of `dist` pixels that stay inside
 * the object's romBox, picks one at random, and sets up the move (start, target, velocity, facing and
 * step count, with `speed` as the step length). Returns the chosen direction 0..3, or -1 if none fits.
 */
s8 wander_diag(struct FieldObj *obj, u16 dist, s32 speed)
{
    s16 *box = (s16 *)obj->ai.sensor;
    s32 cur_x = obj->posX;
    s32 cur_y = obj->posY;
    s32 reach = dist << 8;
    s32 left = *box++ << 12;
    s32 bottom = *box++ << 12;
    s32 right = *box++ << 12;
    s32 top = *box << 12;
    s8 count = 0;
    s8 dirs[4];
    u32 facing;

    if (cur_x - reach > left)
    {
        if (cur_y - reach > bottom)
            dirs[count++] = 0;
        if (cur_y + reach < top)
            dirs[count++] = 1;
    }
    if (cur_x + reach < right)
    {
        if (cur_y - reach > bottom)
            dirs[count++] = 2;
        if (cur_y + reach < top)
            dirs[count++] = 3;
    }
    if (count == 0)
        return -1;
    /* count is reused for the chosen diagonal */
    count = dirs[rand_below(count, mt19937_next())];
    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    switch (count)
    {
    case 0:
        obj->moveDestX = cur_x - reach;
        obj->moveDestY = cur_y - reach;
        break;
    case 1:
        obj->moveDestX = cur_x - reach;
        obj->moveDestY = cur_y + reach;
        break;
    case 2:
        obj->moveDestX = cur_x + reach;
        obj->moveDestY = cur_y - reach;
        break;
    case 3:
        obj->moveDestX = cur_x + reach;
        obj->moveDestY = cur_y + reach;
        break;
    }
    obj->speedX = obj->moveDestX - obj->posX;
    obj->speedX = obj->speedX / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(reach, speed);
    obj->speedY = obj->moveDestY - obj->posY;
    obj->speedY = obj->speedY / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(reach, speed);
    if ((obj->speedX | obj->speedY) != 0)
        facing = ((u32)angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8;
    else
        facing = 0xFF;
    obj->heading = facing;
    obj->moveTime = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(reach, speed);
    return count;
}

/* Tests obj's boxes against other (collide_boxes). On a hit it starts a move of dist pixels away
   along the hit side (a random axis when both axes are hit) and returns the move's direction;
   otherwise it moves through wander_to_edge. Either way it updates the facing and the
   8-way sector from the velocity. */
s8 collide_react(unused, obj, other, dist, speed, chanceX, chanceY, boxFlags, boxIndex)
u32 unused;
struct FieldObj *obj;
struct FieldObj *other;
u16 dist;
u16 speed;
s8 chanceX;
s8 chanceY;
u16 boxFlags;
u16 boxIndex;
{
    u8 code;

    code = collide_boxes(obj, other, dist, chanceX, chanceY, boxFlags, boxIndex);
    if (code == COLLIDE_DIR_NONE)
        goto wander;
    dist = dist << 8;
    if (code & (COLLIDE_DIR_POS_X | COLLIDE_DIR_NEG_X))
    {
        if (code & (COLLIDE_DIR_NEG_Y | COLLIDE_DIR_POS_Y))
        {
            if (rand_below(100, mt19937_next()) & 1)
            {
                if (code & COLLIDE_DIR_POS_X)
                {
                    start_move_to(obj, dist, 0, speed, (u8)1);
                    code = 2;
                }
                else
                {
                    start_move_to(obj, -dist, 0, speed, (u8)1);
                    code = 0;
                }
            }
            else
            {
                if (code & COLLIDE_DIR_POS_Y)
                {
                    start_move_to(obj, 0, dist, speed, (u8)1);
                    code = 1;
                }
                else
                {
                    start_move_to(obj, 0, -dist, speed, (u8)1);
                    code = 3;
                }
            }
        }
        else if (code & COLLIDE_DIR_POS_X)
        {
            start_move_to(obj, dist, 0, speed, (u8)1);
            code = 2;
        }
        else
        {
            start_move_to(obj, -dist, 0, speed, (u8)1);
            code = 0;
        }
    }
    else if (code & (COLLIDE_DIR_NEG_Y | COLLIDE_DIR_POS_Y))
    {
        if (code & COLLIDE_DIR_POS_Y)
        {
            start_move_to(obj, 0, dist, speed, (u8)1);
            code = 1;
        }
        else
        {
            start_move_to(obj, 0, -dist, speed, (u8)1);
            code = 3;
        }
    }
    {
        u32 facing;
        u16 moving1;
        u16 moving2;
        s32 sector;

        {
            u16 *vx = &obj->speedX;
            u16 *vy = &obj->speedY;
            moving1 = *vx;
            moving1 |= *vy;
        }
        if (moving1 != 0)
            facing = ((u32)angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8;
        else
            facing = 0xFF;
        obj->heading = facing;
        {
            u16 *vx = &obj->speedX;
            u16 *vy = &obj->speedY;
            moving2 = *vx;
            moving2 |= *vy;
        }
        if (moving2 != 0)
            sector = ((angle_of_vector16(obj->speedX, obj->speedY) + 0x1000) >> 13) & 7;
        else
            sector = -1;
        ((struct Bits3 *)&obj->touch.bytes.b24)->field0 = sector;
        return code;
    }

wander:
    code = wander_to_edge(obj, dist, speed);
    {
        u32 facing;
        u16 moving1;
        u16 moving2;
        s32 sector;

        {
            u16 *vx = &obj->speedX;
            u16 *vy = &obj->speedY;
            moving1 = *vx;
            moving1 |= *vy;
        }
        if (moving1 != 0)
            facing = ((u32)angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8;
        else
            facing = 0xFF;
        obj->heading = facing;
        {
            u16 *vx = &obj->speedX;
            u16 *vy = &obj->speedY;
            moving2 = *vx;
            moving2 |= *vy;
        }
        if (moving2 != 0)
            sector = ((angle_of_vector16(obj->speedX, obj->speedY) + 0x1000) >> 13) & 7;
        else
            sector = -1;
        ((struct Bits3 *)&obj->touch.bytes.b24)->field0 = sector;
        return code;
    }
}

/* Picks a diagonal step of `dist` away from a collision with `other` (collide_boxes) and
 * returns its diagonal index (0: +x-y, 1: +x+y, 2: -x+y, 3: -x-y), else wanders diagonally
 * (wander_diag); then points obj's 256-step facing and 8-way sector along its velocity.
 * As written, a diagonal needs code to be both a single x bit and a single y bit, so the
 * diagonal branch is never taken and it always wanders. */
s8 collide_wander_diag(u32 unused, struct FieldObj *obj, struct FieldObj *other, u16 dist, u16 speed,
                       s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex)
{
    u8 code;
    s32 hasY;
    u32 facing;
    u16 moving1;
    u16 moving2;
    s32 sector;

    hasY = 1;
    code = collide_boxes(obj, other, dist, chanceX, chanceY, boxFlags, boxIndex);
    if (code == COLLIDE_DIR_NONE)
        goto wander;
    if (code != COLLIDE_DIR_POS_X)
    {
        if (code != COLLIDE_DIR_NEG_X)
            goto wander;
    }
    if (code != COLLIDE_DIR_NEG_Y)
    {
        if (code != COLLIDE_DIR_POS_Y)
            hasY = 0;
    }
    if (hasY == 0)
        goto wander;
    if (code & COLLIDE_DIR_POS_X)
    {
        if (code & COLLIDE_DIR_NEG_Y)
        {
            start_move_to(obj, dist, -dist, speed, (u8)1);
            code = 0;
            goto done;
        }
        if (code & COLLIDE_DIR_POS_Y)
        {
            start_move_to(obj, dist, dist, speed, (u8)1);
            code = 1;
        }
        goto done;
    }
    if ((code & COLLIDE_DIR_NEG_X) == 0)
        goto done;
    if (code & COLLIDE_DIR_NEG_Y)
    {
        start_move_to(obj, -dist, -dist, speed, (u8)1);
        code = 3;
        goto done;
    }
    if ((code & COLLIDE_DIR_POS_Y) == 0)
        goto done;
    start_move_to(obj, -dist, dist, speed, (u8)1);
    code = 2;
    goto done;

wander:
    code = wander_diag(obj, dist, speed);
done:
    {
        u16 *vx = &obj->speedX;
        u16 *vy = &obj->speedY;
        moving1 = *vx;
        moving1 |= *vy;
    }
    if (moving1 != 0)
        facing = ((u32)angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8;
    else
        facing = 0xFF;
    obj->heading = facing;
    {
        u16 *vx = &obj->speedX;
        u16 *vy = &obj->speedY;
        moving2 = *vx;
        moving2 |= *vy;
    }
    if (moving2 != 0)
        sector = ((angle_of_vector16(obj->speedX, obj->speedY) + 0x1000) >> 13) & 7;
    else
        sector = -1;
    ((struct Bits3 *)&obj->touch.bytes.b24)->field0 = sector;
    return code;
}

/* Steps a z move set up by start_z_move: moves dz by zSpeed towards zTarget (sign(target - start)
 * * zSpeed) and slows zSpeed by |zRest|. Once the speed has run out and dz has reached zLimit
 * (falling to it when zRest > 0, rising to it otherwise), snaps dz to zLimit and returns 0;
 * returns 1 while still moving. */
u8 z_approach(struct FieldObj *obj)
{
    s32 *limitp;
    s32 dir;
    s32 dist;
    s32 speed;
    u16 *speedp;
    s32 *decelp;
    s32 dz;
    s32 limit;

    dir = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->moveDestZ - obj->moveStartZ, 4);
    if (dir != 0)
    {
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dir * dir);
        obj->zOffset += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dir * obj->moveStepZ, dist);
    }
    speedp = &obj->moveStepZ;
    decelp = &obj->gravity;
    speed = *decelp;
    if (speed < 0)
        speed = -speed;
    speed = *speedp - speed;
    *speedp = speed;
    if (*decelp > 0)
    {
        if ((s16)speed > 0)
            goto moving;
        limitp = &obj->moveStartOffset;
        dz = obj->zOffset;
        limit = *limitp;
        if (dz > limit)
            goto moving;
    }
    else
    {
        if ((s16)speed > 0)
            goto moving;
        limitp = &obj->moveStartOffset;
        dz = obj->zOffset;
        limit = *limitp;
        if (dz < limit)
            goto moving;
    }
    obj->zOffset = limit;
    return 0;
moving:
    return 1;
}

/* Picks the directions obj may step away from `other`: one roll (0-99) is checked against each
 * axis' percent chance, and an axis counts only if a step of `margin` pixels away from other
 * stays inside obj's box (obj_box_to_stack). Returns CollideDir bits, or COLLIDE_DIR_NONE. */
u8 collide_boxes(struct FieldObj *obj, struct FieldObj *other, u16 margin, s8 chanceX, s8 chanceY,
                 u16 boxFlags, u16 boxIndex)
{
    s16 box[8];
    s32 xMin;
    s32 xMax;
    s32 yMin;
    s32 yMax;
    s32 step;
    u16 dirs;
    u8 roll;

    step = margin * 0x100;
    roll = rand_below(100, mt19937_next());
    obj_box_to_stack(box, obj, boxFlags, boxIndex);
    xMin = box[0] * 0x100;
    xMax = box[1] * 0x100;
    yMin = box[3] * 0x100;
    yMax = box[2] * 0x100;
    dirs = 0;
    if ((roll << 24) < (chanceX << 24))
    {
        if (obj->posX >= other->posX)
        {
            if (obj->posX - step >= xMin)
                dirs = COLLIDE_DIR_NEG_X;
        }
        else if (obj->posX + step <= xMax)
            dirs = COLLIDE_DIR_POS_X;
    }
    if ((roll << 24) < (chanceY << 24))
    {
        if (obj->posY >= other->posY)
        {
            if (obj->posY - step >= yMin)
                dirs |= COLLIDE_DIR_NEG_Y;
        }
        else if (obj->posY + step <= yMax)
            dirs |= COLLIDE_DIR_POS_Y;
    }
    if (dirs == 0)
        return COLLIDE_DIR_NONE;
    return dirs;
}

/* Starts a random wander move: picks a distance (two u16s at table + 0x30) and a speed (the s16s at
 * table[0..3]) and calls the wander callback (wander_to_edge or wander_diag) with them, then picks a
 * random frame (u16s at table + 8) for the record and sets the sprite cell from gFrameAttrTable for
 * the facing and sector. */
void random_cell_setup(struct FieldObj *obj, void (*callback)(struct FieldObj *, u32, u32))
{
    u8 *table;
    u8 *rec;
    u16 frame;
    u8 cell;

    table = (u8 *)obj + 0x100;
    {
        register u16 dist asm("r4") = ((u16 *)(table + 0x30))[rand_below(2, mt19937_next())];

        callback(obj, dist, ((s16 *)table)[rand_below(4, mt19937_next())]);
    }
    {
        s32 idx = rand_below(4, mt19937_next());

        rec = (u8 *)obj->sprite;
        frame = ((u16 *)(table + 8))[idx];
        rec[0x20] = frame;
    }
    cell = gFrameAttrTable[(((u32)obj->flags.bytes.b216 << 28) >> 30 << 4) +
                           (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)obj, cell, 0);
    obj->flags.bits.state = 3;
}

// Returns 1 when point's position lies inside box placed around center (both in 24.8 fixed
// point, compared in whole units): box gives how far it reaches left/right in x, down/up in y
// and below/above in z, edges included.
u32 box_contains_fixed(struct Box6 *box, struct FieldObj *center, struct FieldObj *point)
{
    s32 cx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(center->posX, 0x100);
    s32 cy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(center->posY, 0x100);
    s32 cz = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(center->posZ, 0x100);
    s32 px = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(point->posX, 0x100);
    s32 py = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(point->posY, 0x100);
    s32 pz = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(point->posZ, 0x100);

    if (cx - box->left > px)
        return 0;
    if (box->right + cx < px)
        return 0;
    if (cy - box->bottom > py)
        return 0;
    if (cy + box->top < py)
        return 0;
    if (cz - box->zBottom > pz)
        return 0;
    if (box->zTop + cz < pz)
        return 0;
    return 1;
}

/* Straight-line distance between two objects in 3D. Height is z plus dz for both. */
u32 distance_xyz(struct FieldObj *from, struct FieldObj *to)
{
    s32 dx = from->posX - to->posX;
    s32 dy = from->posY - to->posY;
    s32 dz = (from->posZ + from->zOffset) - (to->posZ + to->zOffset);
    return MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
}

/* Distance between two objects in the XY plane (ignores height). */
u32 distance_xy(struct FieldObj *from, struct FieldObj *to)
{
    s32 dx = from->posX - to->posX;
    s32 dy = from->posY - to->posY;
    return MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy);
}

/* Counts the state's timer down. When it runs out, sets the lined-up flag, clears the moving flag and
 * runs the callback on the state, which is stored in *out. */
void tick_fire(void *ctx, struct State *state, u32 *out)
{
    if (--state->timer == 0)
    {
        ((struct Flags8 *)&state->flags)->bit0 = 1;
        ((struct Flags8 *)&state->flags)->bit1 = 0;
        *out = state->callback;
        ((void (*)(void *, struct State *, u32 *))*out)(ctx, state, out);
    }
}

/* Counts the wait timer at +0x1D2 down. When it runs out, sets the lined-up flag (flags at +0x1D6, bit 0),
   clears the moving flag (bit 1) and stores the next handler from +0x1AC in *out for the caller to run. */
void tick_store(void *ctx, struct State *state, u32 *out)
{
    u8 *base = (u8 *)state;
    s32 timerOff = 0x1D2;
    s32 flagsOff = 0x1D6;
    s32 nextHandlerOff = 0x1AC;
    if (--*(u16 *)(base + timerOff) == 0)
    {
        ((struct Flags8 *)(base + flagsOff))->bit0 = 1;
        ((struct Flags8 *)(base + flagsOff))->bit1 = 0;
        *out = *(u32 *)(base + nextHandlerOff);
    }
}

/* Behaviour step: turns the actor towards its owner's target, starts it moving there at its own speed
 * and remembers where it set out from; the move is then run by step_move_set_state_8 (mode 3). */
void box_contacts_aim_at_target(struct Room *owner, struct FieldObj *actor, u32 *next)
{
    u8 *behavior = (u8 *)actor + 0x58;
    struct FieldObj *target = owner->subA;
    s32 dx = target->posX - actor->posX;
    s32 dy = target->posY - actor->posY;
    u32 facing;

    if ((dx | dy) != 0)
        facing = ((u32)angle_of_vector16(dx, dy) + 0x10) >> 8;
    else
        facing = 0xFF; /* already there: no direction */
    actor->heading = facing;
    start_move_to(actor, target->posX, target->posY, (s16)((u16)actor->moveSpeed), (u8)0);
    ((struct FieldObj *)(behavior - 0x58))->homeX = actor->posX;
    ((struct FieldObj *)(behavior - 0x58))->homeY = actor->posY;
    actor->flags.bits.state = 3;
    *next = (u32)step_move_set_state_8;
}

/* Starts a random wander: random_cell_setup picks the distance and speed and moves the object with
 * wander_to_edge, then the next state is probe_then_move. */
void start_wander(u32 unused, struct FieldObj *obj, u32 *nextState)
{
    random_cell_setup(obj, (void (*)(struct FieldObj *, u32, u32))wander_to_edge);
    *nextState = (u32)probe_then_move;
}

/* Starts a random wander move along the edge (random_cell_setup with wander_to_edge), then sets
   route_or_move_ad10 as the object's next state. */
void start_wander_edge_c888(u32 unused, struct FieldObj *obj, u32 *nextState)
{
    random_cell_setup(obj, (void (*)(struct FieldObj *, u32, u32))wander_to_edge);
    *nextState = (u32)route_or_move_ad10;
}

/* Starts a random diagonal wander: random_cell_setup moves obj with wander_diag, then the next state is
 * route_or_move_ac90. */
void start_wander_diag_c8f8(u32 unused, struct FieldObj *obj, u32 *nextState)
{
    random_cell_setup(obj, (void (*)(struct FieldObj *, u32, u32))wander_diag);
    *nextState = (u32)route_or_move_ac90;
}

/* Starts a random wander that walks to the edge (wander_to_edge), then the next state is
 * route_or_move_ac90. */
void start_wander_edge_c8f8(u32 unused, struct FieldObj *obj, u32 *nextState)
{
    random_cell_setup(obj, (void (*)(struct FieldObj *, u32, u32))wander_to_edge);
    *nextState = (u32)route_or_move_ac90;
}

/* Starts a random diagonal wander on obj, then makes step_move_set_state_4 the next state. */
void start_wander_diag_b(u32 unused, struct FieldObj *obj, u32 *nextState)
{
    random_cell_setup(obj, (void (*)(struct FieldObj *, u32, u32))wander_diag);
    *nextState = (u32)step_move_set_state_4;
}

/* Starts a random wander to the edge (wander_to_edge) for obj, then sets the next state to
 * step_move_set_state_4 in *nextState. */
void start_wander_b(u32 unused, struct FieldObj *obj, u32 *nextState)
{
    random_cell_setup(obj, (void (*)(struct FieldObj *, u32, u32))wander_to_edge);
    *nextState = (u32)step_move_set_state_4;
}

/* Runs the enemy's current per-frame handler (state->handler, at 0x1A0). The handler gets the slot
   too, so it can replace itself with the next one. */
void run_state_handler(struct FieldObj *obj, struct State *state)
{
    u32 *handlerSlot = &state->handler;
    ((void (*)(struct FieldObj *, struct State *, u32 *))*handlerSlot)(obj, state, handlerSlot);
}

/* Starts a vertical move to zTo (relative to the current height when relative is set) at the given speed,
 * capped at zLimit. zRest is set from the speed and the distance, and is at least 1. */
void start_z_move(struct FieldObj *obj, s32 zTo, u16 speed, u8 relative, s32 zLimit)
{
    s32 denom;
    s32 quotient;

    if (relative != 0)
        zTo += obj->posZ + obj->zOffset;
    obj->moveDestZ = zTo;
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveStartOffset = zLimit;
    obj->ai.zSpan = obj->moveDestZ - obj->moveStartZ;
    obj->moveStepZ = speed;
    denom = speed + 2 * obj->ai.zSpan;
    quotient = MATH_ROUTINE(s32 (*)(s32, s32),
                            iwram_div)(-speed * speed + ((denom + (s32)((u32)denom >> 31)) >> 1), denom);
    obj->gravity = -quotient;
    if (obj->gravity == 0)
        obj->gravity = 1;
}

/* One frame of vertical motion: dz is the height above z. Adds zVel to dz; while dz is above z, zVel is
 * slowed by zRest, and the result says whether the object is still in the air. */
u32 accum_step_check(struct FieldObj *obj)
{
    u32 moving;
    obj->zOffset += obj->speedZ;
    if (obj->zOffset > 0)
    {
        obj->speedZ -= obj->gravity;
        moving = 1;
    }
    else
        moving = 0;
    return moving;
}

/* Sets the object's vertical speed (zVel, added to dz each frame) and its deceleration (zRest). */
void set_z_motion(struct FieldObj *obj, s32 zVel, s32 zRest)
{
    obj->speedZ = zVel;
    obj->gravity = zRest;
}

/* Moves the object one step along its velocity (vx, vy) while steps are left. Returns 1 while steps
 * remain after this one, 0 once the move is done (or there were none). */
u32 obj_step_along_velocity(struct FieldObj *obj)
{
    u32 moving;
    if (obj->moveTime == 0)
        moving = 0;
    else
    {
        u32 remaining;
        obj->posX += obj->speedX;
        obj->posY += obj->speedY;
        remaining = obj->moveTime - 1;
        obj->moveTime = remaining;
        moving = (0u - (u16)remaining) >> 31;
    }
    return moving;
}

/* One frame of a straight-line move: adds vx/vy to x/y while steps are left. Returns 1 while the move
 * still has frames to go, 0 once it is over. */
u8 step_pos_xy(struct FieldObj *obj)
{
    u32 moving;
    if (obj->moveTime == 0)
        moving = 0;
    else
    {
        u32 left;
        obj->posX += obj->speedX;
        obj->posY += obj->speedY;
        left = obj->moveTime - 1;
        obj->moveTime = left;
        moving = (0u - (u16)left) >> 31;
    }
    return moving;
}

/* Moves the object one step along its velocity while steps remain. Returns 1 while steps are still left
 * after this one, 0 once the move is done (or had none). */
u8 step_pos_xy_b(struct FieldObj *obj)
{
    u32 moving;
    if (obj->moveTime == 0)
        moving = 0;
    else
    {
        u32 remaining;
        obj->posX += obj->speedX;
        obj->posY += obj->speedY;
        remaining = obj->moveTime - 1;
        obj->moveTime = remaining;
        moving = (0u - (u16)remaining) >> 31;
    }
    return moving;
}

u8 step_pos_xy_c(struct FieldObj *obj)
{
    /* Takes one step of the move: x and y go by vx and vy while steps is left, and steps counts down.
       Returns 1 while more steps remain after this one, 0 once the move is done (or was never started). */
    u32 moving;
    if (obj->moveTime == 0)
        moving = 0;
    else
    {
        u32 n;
        obj->posX += obj->speedX;
        obj->posY += obj->speedY;
        n = obj->moveTime - 1;
        obj->moveTime = n;
        moving = (0u - (u16)n) >> 31;
    }
    return moving;
}

/* Moves the object one step: adds its x, y and dz velocities and counts one off obj->steps.
   Returns 1 while steps are left after this one, 0 once the move is over (or there were none). */
u8 step_pos_xyz(struct FieldObj *obj)
{
    if (obj->moveTime == 0)
        return 0;
    obj->posX += obj->speedX;
    obj->posY += obj->speedY;
    obj->zOffset += obj->moveStepZ;
    obj->moveTime--;
    return obj->moveTime != 0;
}

/* One frame of a vertical-only move: adds zSpeed to dz and counts one off obj->steps.
 * Returns 1 while steps are left after this frame, 0 once the move is over (or there were none). */
u32 pos_step_countdown_running(struct FieldObj *obj)
{
    if (obj->moveTime == 0)
        return 0;
    obj->zOffset += obj->moveStepZ;
    obj->moveTime--;
    return obj->moveTime != 0;
}

// One frame of a planar move: adds (vx, vy) to x and y while steps are left, counting one step
// down. Returns 1 while more steps remain, 0 once the move is over (or was already over).
u8 step_pos_xy_plain(struct FieldObj *obj)
{
    if (obj->moveTime == 0)
        return 0;
    obj->posX += obj->speedX;
    obj->posY += obj->speedY;
    obj->moveTime--;
    return obj->moveTime != 0;
}

struct ActorChild
{
    u8 filler0[0x11];
    u8 unk11;
};

struct Flags1D6Bits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

// The tables at Actor + 0x100.
struct ActorParams
{
    s16 speeds[4];     /* 0x100: set_half_23e values */
    s16 modes[4];      /* 0x108: flags_obj_set_mode values (low byte) */
    u8 filler10[0x28 - 0x10];
    u16 waitTimes[4];  /* 0x128 */
};

struct AimSub
{
    u8 filler0[0x140];
    void *update;
    void *update2;
    void *handler;
    void *collide;
    u8 filler150[0x158 - 0x150];
    s8 *rect;
    s16 *sensor;
    u8 filler160[0x17A - 0x160];
    u16 waitTimer;
    u8 filler17C[0x17E - 0x17C];
    u8 flags1D6;
};
struct Room;
/* The tile_query calls below build its byte arguments in their stack slots (see stack_arg.h). */

/* Runs one frame of a z move: adds zSpeed to dz while the move has frames left, and counts one frame off.
 * Returns 1 while the move is still running, 0 once it is over. */
u32 step_z(struct FieldObj *obj)
{
    if (obj->moveTime == 0)
        return 0;
    obj->zOffset += obj->moveStepZ;
    obj->moveTime--;
    return obj->moveTime != 0;
}

/* Starts a move on the axis from the actor's base position (baseA + baseB) to target, over frames frames:
   stores the start and target, and sets the per-frame step to the distance / frames. With rel set, target
   is an offset from the base position. */
void start_axis_move(struct FieldObj *ent, s32 target, u16 frames, u8 rel)
{
    if (rel != 0)
        target += ent->posZ + ent->zOffset;

    ent->moveTime = frames;
    ent->moveStartZ = ent->posZ + ent->zOffset;
    ent->moveDestZ = target;
    target -= ent->moveStartZ;
    ent->moveStepZ = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(target, frames);
}

/* Moves the object one step along its (vx, vy) velocity in x and y. Returns 0 when it has no steps
   left to take; otherwise 1 while steps remain after this one, 0 once the last step is taken. */
u32 advance_move(struct FieldObj *obj)
{
    if (obj->moveTime == 0)
        return 0;
    obj->posX += obj->speedX;
    obj->posY += obj->speedY;
    obj->moveTime--;
    return obj->moveTime != 0;
}

/* Starts a straight move of the actor to (x, y) (an offset from its position when relative is set)
 * over the given number of frames: remembers start and target and sets the per-frame velocity. */
void start_move_2d(struct FieldObj *obj, s32 x, s32 y, u16 frames, ByteArg relative)
{
    if (relative.value != 0)
    {
        x += obj->posX;
        y += obj->posY;
    }
    obj->moveTime = frames;
    obj->moveStartX = obj->posX;
    obj->moveStartY = obj->posY;
    obj->moveDestX = x;
    obj->moveDestY = y;
    /* distance left to go, split evenly over the frames */
    x -= obj->posX;
    y -= obj->posY;
    obj->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x, frames);
    obj->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y, frames);
}

/* Returns 1 when the two actors' intervals along the axis (base position plus span) overlap, else 0. */
s32 box_overlap_check(struct FieldObj *a, struct FieldObj *b)
{
    s32 aStart = a->posZ + a->zOffset;
    s32 bStart = b->posZ + b->zOffset;
    s32 aSpan = a->boxHeight;
    s32 bSpan = b->boxHeight;
    s32 result = 0;

    if (aStart + aSpan >= bStart)
    {
        if (aStart <= bStart + bSpan)
        {
            result = 1;
        }
    }
    return result;
}

/* 1 when the vertical spans of the two actors overlap, where each span runs from posY down
 * by its height; otherwise 0. The x counterpart is widths_overlap_x. */
u8 heights_overlap_y(struct FieldObj *actor, struct FieldObj *other)
{
    s32 overlap = 0;

    if (actor->posY >= other->posY - other->boxDepth)
    {
        if (actor->posY - actor->boxDepth <= other->posY)
        {
            overlap = 1;
        }
    }
    return overlap;
}

/* Returns 1 when the two actors overlap on the x axis, each taking half its width to either side of its
 * position; the x counterpart of heights_overlap_y. */
u8 widths_overlap_x(struct FieldObj *a, struct FieldObj *b)
{
    s32 result;
    u16 halfA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(a->boxWidth, 2);
    u16 halfB = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(b->boxWidth, 2);

    result = 0;
    if (a->posX + halfA >= b->posX - halfB)
    {
        if (a->posX - halfA <= b->posX + halfB)
        {
            result = 1;
        }
    }
    return result;
}

/* Checks whether an actor whose body spans [z, z + span) at map position (x, y) is blocked by the
 * map tile under it. Returns 0 when it can move there, 1 when a wall or ledge stops it. Sets bit 0
 * of *hitFlags when the tile is one that the caller must react to. */
u32 tile_blocks_move(struct Room *obj, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags)
{
    s32 floorZ;
    s32 stepZ;
    s32 ceilZ;
    u8 *tile;

    tile = ((u8 * (*)(u8 *, s32, s32, s32 *, s32 *, s32 *, SlotFlagArg, ByteArg))
                tile_query)(obj->map304, x, y, &floorZ, &stepZ, &ceilZ, (u8)1, (u8)(dir != 0));
    if (hitFlags != NULL)
    {
        if ((tile[0] & 0x78) == 8 || (tile[0] & 0x78) == 0x30)
            *hitFlags |= 1;
    }
    if ((tile[0] & 0x80) == 0)
    {
        if (z <= stepZ)
        {
            if (z >= floorZ && z + span < stepZ)
                return 0;
        }
        else
        {
            if (!(z < ceilZ) && stepZ >= 0)
                return 0;
            if (z >= floorZ && stepZ == -1)
                return 0;
        }
    }
    return 1;
}

static inline u8 actor_advance_move(struct FieldObj *ent)
{
    if (ent->moveTime == 0)
        return 0;
    ent->posX += ent->speedX;
    ent->posY += ent->speedY;
    ent->moveTime--;
    return ent->moveTime != 0;
}

/* Steps the actor's move by one frame. When the move has finished, the state (state[0]) becomes the
 * follow-on state in state[2]. */
void step_move_set_state_8(struct Room *owner, struct FieldObj *ent, u32 *state)
{
    if (actor_advance_move(ent) == 0)
        state[0] = state[2];
}

/* If the actor is in a zone (zone_overlap_code != -1), its state becomes box_contacts_aim_at_target.
   Otherwise it moves one step, and when that move ends it takes the follow-on state in state[1].
   state[0] is the current state. */
void probe_then_move(struct Room *owner, struct FieldObj *ent, u32 *state)
{
    if (zone_overlap_code((struct Room *)owner, ent, 0) != -1)
    {
        state[0] = (u32)box_contacts_aim_at_target;
        return;
    }

    if (actor_advance_move(ent) == 0)
        state[0] = state[1];
}

/* Checks whether the owner's zone holds the actor. If so, the state moves to the hit target (state[2]).
 * Otherwise the actor takes one step; once its move is finished, the state moves to state[1]. */
void route_or_move_ad10(struct Room *owner, struct FieldObj *actor, u32 *state)
{
    if (zone_overlap_code((struct Room *)owner, actor, 0) != -1)
    {
        state[0] = state[2];
        return;
    }

    if (actor_advance_move(actor) == 0)
        state[0] = state[1];
}

/* If the actor is in a zone (zone_point_code != -1), its state becomes state[2]. Otherwise it moves one
   step, and when that move ends it takes the follow-on state in state[1]. state[0] is the current state. */
void route_or_move_ac90(struct Room *owner, struct FieldObj *ent, u32 *state)
{
    if (zone_point_code((struct Room *)owner, ent, 0) != -1)
    {
        state[0] = state[2];
        return;
    }

    if (actor_advance_move(ent) == 0)
        state[0] = state[1];
}

/* Takes one move step. When the move is finished, the state becomes state[1] (the follow-on
 * state). state[0] is the current state. */
void step_move_set_state_4(struct Room *owner, struct FieldObj *ent, u32 *state)
{
    if (actor_advance_move(ent) == 0)
        state[0] = state[1];
}

/* Normalizes the 3-vector v into out in 8.8 fixed point: each component is v * 256 / |v|. */
void vec3_normalize_fx8(s32 *v, s32 *out)
{
    s32 length = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    out[0] = (v[0] << 8) / length;
    out[1] = (v[1] << 8) / length;
    out[2] = (v[2] << 8) / length;
}

/* Normalizes the 2D vector vec into unit, in 8.8 fixed point (1.0 = 0x100). Uses the game's
 * square-root routine from IWRAM, which the math table copies to gMathRoutines. */
void vec2_normalize_fx8(s32 *vec, s32 *unit)
{
    s32 len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(vec[0] * vec[0] + vec[1] * vec[1]);

    unit[0] = (vec[0] << 8) / len;
    unit[1] = (vec[1] << 8) / len;
}

/* Converts the three components of an integer vector (src) to 24.8 fixed point (dst): each is shifted left
 * by 8 bits. */
void vec3_to_fx8(s32 *src, s32 *dst)
{
    dst[0] = src[0] << 8;
    dst[1] = src[1] << 8;
    dst[2] = src[2] << 8;
}

/* Converts the first two components of an integer pair (src) to 24.8 fixed point (dst): each is shifted left by
 * 8 bits. src and dst may be the same array. */
void pair_shl8(s32 *src, s32 *dst)
{
    dst[0] = src[0] << 8;
    dst[1] = src[1] << 8;
}

/* Divides a 3-component fixed-point (8.8) vector by 256 to whole units, x y z, with the division
   routine in IWRAM. out may be the same array as v. */
void vec3_div_256(s32 *v, s32 *out)
{
    out[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[0], 0x100);
    out[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[1], 0x100);
    out[2] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[2], 0x100);
}

/* Divides the x and y of the 8.8 fixed-point pair v by 256 into whole units, using the division
 * routine in IWRAM. out may be the same array as v. */
void pair_div256(s32 *v, s32 *out)
{
    out[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[0], 0x100);
    out[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[1], 0x100);
}

/* Normalizes the 3D vector v into out: each component divided by the vector's length (via the
 * ROM's sqrt and divide routines). */
void vec3_normalize_0813CB40(s32 *v, s32 *out)
{
    s32 length = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    out[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[0], length);
    out[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[1], length);
    out[2] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v[2], length);
}

/* Divides the 2D vector vec by its length (from the ROM's sqrt routine) and stores the
 * truncated quotients in dir. The components are not scaled, so each one is a whole number. */
void vec2_normalize(s32 *vec, s32 *dir)
{
    s32 len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(vec[0] * vec[0] + vec[1] * vec[1]);

    dir[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(vec[0], len);
    dir[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(vec[1], len);
}

/* Length of a 3-vector of s32 components (x, y, z in order), through the math routine table's sqrt. */
s32 vec3_length_0813cc34(s32 *v)
{
    return MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

/* Length of the 2D vector vec (vec[0] = x, vec[1] = y), using the iwram_sqrt routine. */
s32 vec2_length(s32 *vec)
{
    return MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(vec[0] * vec[0] + vec[1] * vec[1]);
}

/* Cross product of two 3-vectors: out = a x b. out may not overlap a or b (the three components
   are written in turn, so an overlap would change later results). */
void vec3_cross_0813cc90(s32 *vecA, s32 *vecB, s32 *out)
{
    out[0] = vecA[1] * vecB[2] - vecA[2] * vecB[1];
    out[1] = vecA[2] * vecB[0] - vecA[0] * vecB[2];
    out[2] = vecA[0] * vecB[1] - vecA[1] * vecB[0];
}

/* Dot product of two 3-component vectors (x, y, z), each component in s32. */
s32 vec3_dot_arrays(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1] + vecA[2] * vecB[2];
}

/* Dot product of two 2-component vectors (x, y), each component in s32. */
s32 vec2_dot(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1];
}

/* Multiplies the three s32 components at src by scale and stores them at dst (dst may be src). */
void vec3_scale_store(s32 *src, s32 scale, s32 *dst)
{
    dst[0] = src[0] * scale;
    dst[1] = src[1] * scale;
    dst[2] = src[2] * scale;
}

/* Multiplies the two s32 components at src by scale and stores them at dst (dst may be src). */
void vec2_scale(s32 *src, s32 scale, s32 *dst)
{
    dst[0] = src[0] * scale;
    dst[1] = src[1] * scale;
}

/* out = a - b, component by component. */
void vec3_sub(struct Vec3 *a, struct Vec3 *b, struct Vec3 *out)
{
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

/* out = a - b, component-wise over the first two s32 values (x and y). */
void vec2_sub(s32 *a, s32 *b, s32 *out)
{
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
}

/* Adds the three components of vector a and vector b and stores the sum in out. out may be a or b. */
void vec3_add(s32 *a, s32 *b, s32 *out)
{
    out[0] = a[0] + b[0];
    out[1] = a[1] + b[1];
    out[2] = a[2] + b[2];
}

/* out = a + b, component-wise over the first two s32 values (x and y). out may be a or b. */
void vec2_add(s32 *a, s32 *b, s32 *out)
{
    out[0] = a[0] + b[0];
    out[1] = a[1] + b[1];
}

/* Stores the three components x, y, z into out[0..2]. */
void vec3_store(s32 x, s32 y, s32 z, s32 *out)
{
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

/* Writes a 2-component vector (x, y) into out[0] and out[1]. */
void vec2_store(s32 x, s32 y, s32 *out)
{
    out[0] = x;
    out[1] = y;
}

/* Actor state: if the owner's active entry (partner) is inside the actor's hit box at
 * rect[0x1A..0x1F], the next state is pick_active_target (and flags1D6 bit 0 is cleared, bit 1 set);
 * otherwise, or with no active partner, it is setup_random_offset_state. */
void active_hit_state(struct Room *owner, struct FieldObj *ent, void **nextState)
{
    u8 activeIdx[4];
    s16 box[8];
    s8 *rect;
    void *partner;

    if (find_active_entry(owner, activeIdx) == 0)
    {
        *nextState = setup_random_offset_state;
    }
    else
    {
        /* owner->entries[activeIdx[0]] */
        partner = *(owner->entries + activeIdx[0]);
        rect = (s8 *)((struct Record *)ent->ai.rec);
        /* hit box bytes in 1/16 px: x0, y0, z above, x1, y1, z below */
        box[0] = rect[0x1A] << 4;
        box[2] = rect[0x1B] << 4;
        box[4] = rect[0x1C] << 4;
        box[1] = rect[0x1D] << 4;
        box[3] = rect[0x1E] << 4;
        box[5] = rect[0x1F] << 4;
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, partner, box[4], box[5]) == 0)
        {
            *nextState = setup_random_offset_state;
        }
        else
        {
            *nextState = pick_active_target;
            ((struct Flags1D6Bits *)&ent->ai.flags.byte)->bit0 = 0;
            ((struct Flags1D6Bits *)&ent->ai.flags.byte)->bit1 = 1;
        }
    }
}

/* Steps the actor along the dominant axis towards the active partner (step_toward gives the
 * step). If the box the step sweeps (plus 16 pixels around) holds the partner, it steps anyway
 * only on an odd roll above 90, else sidesteps the same distance along the other axis, in a
 * random direction. No active partner: back to setup_random_offset_state. */
void pick_active_target(struct Room *owner, struct FieldObj *obj, void **out)
{
    u8 activeIdx[4];
    s16 box[8];
    s32 step[2];
    void *partner;
    struct AimSub *sub;
    s32 pixX;
    s32 pixY;
    s32 side;
    s32 stepX;
    u8 roll;

    if (find_active_entry(owner, activeIdx) == 0)
    {
        *out = setup_random_offset_state;
        return;
    }
    sub = (struct AimSub *)((u8 *)obj + 0x58);
    partner = *(owner->entries + activeIdx[0]);
    step_toward(obj, partner, 0, step);
    pair_div256(step, step);
    pixX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->posX, 0x100);
    pixY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->posY, 0x100);
    box[0] = (step[0] > 0 ? 0 : step[0]) + pixX - 16; // left
    box[3] = (step[1] > 0 ? 0 : step[1]) + pixY - 16; // top
    box[1] = (step[0] < 0 ? 0 : step[0]) + pixX + 16; // right
    box[2] = (step[1] < 0 ? 0 : step[1]) + pixY + 16; // bottom
    if (point_in_box(box, partner, 0x7FFF, 0) != 0)
    {
        roll = rand_below(100, mt19937_next());
        if (roll > 90 && (roll & 1) != 0)
        {
            pair_shl8(step, step);
        }
        else
        {
            stepX = step[0];
            if (stepX != 0)
            {
                side = stepX << 8;
                if ((((u8)rand_below(2, mt19937_next()) ^ 1) & 1) != 0)
                    side = -side;
                step[1] = side;
                step[0] = 0;
            }
            else
            {
                side = step[1];
                side <<= 8;
                if ((((u8)rand_below(2, mt19937_next()) ^ 1) & 1) != 0)
                    side = -side;
                step[0] = side;
                step[1] = stepX;
            }
        }
    }
    else
    {
        pair_shl8(step, step);
    }
    obj_start_move_to_target(obj, 1, step[0], step[1]);
    *out = move_handler_timed_settle;
    sub->collide = active_hit_state;
}

/* Picks the step (step[0] = x, step[1] = y) that moves obj one step toward target: along the axis
 * with the larger gap, or at random between two equal gaps. The step length comes from
 * obj->stepLens. With snap, an axis that didn't move keeps obj's position, and one that moved
 * takes the target's coordinate; without it, the step is added to obj's position. */
void step_toward(struct FieldObj *obj, void *target, u8 snap, s32 *step)
{
    s32 dx = ((struct FieldObj *)target)->posX - obj->posX;
    s32 dy = ((struct FieldObj *)target)->posY - obj->posY;
    s32 ax;
    s32 ay;
    s32 sign;
    u8 roll;

    if (dx != 0)
    {
        if (dy != 0)
        {
            ax = dx;
            if (ax < 0)
                ax = -ax;
            ay = dy;
            if (ay < 0)
                ay = -ay;
            if (ax > ay)
            {
                dx = dx > 0 ? 1 : -1;
                step[0] = (dx << 8) * obj->ai.params.wander.length[rand_below(2, mt19937_next())];
                step[1] = 0;
            }
            else if (ax < ay)
            {
                dy = dy > 0 ? 1 : -1;
                step[0] = 0;
                step[1] = (dy << 8) * obj->ai.params.wander.length[rand_below(2, mt19937_next())];
            }
            else
            {
                roll = rand_below(2, mt19937_next());
                if (roll & 1)
                {
                    sign = dx > 0 ? 1 : -1;
                    step[0] = (sign << 8) * obj->ai.params.wander.length[roll];
                    step[1] = 0;
                }
                else
                {
                    sign = dy > 0 ? 1 : -1;
                    step[0] = 0;
                    step[1] = (sign << 8) * obj->ai.params.wander.length[roll];
                }
            }
            if (snap)
            {
                step[0] = step[0] == 0 ? obj->posX : ((struct FieldObj *)target)->posX;
                step[1] = step[1] == 0 ? obj->posY : ((struct FieldObj *)target)->posY;
            }
            return;
        }
        dx = dx > 0 ? 1 : -1;
        step[0] = (dx << 8) * obj->ai.params.wander.length[rand_below(2, mt19937_next())];
        step[1] = 0;
    }
    else if (dy != 0)
    {
        dy = dy > 0 ? 1 : -1;
        step[0] = 0;
        step[1] = (dy << 8) * obj->ai.params.wander.length[rand_below(2, mt19937_next())];
    }
    if (snap)
    {
        step[0] += ((struct FieldObj *)target)->posX;
        step[1] += ((struct FieldObj *)target)->posY;
    }
}

/* Sets bit 6 of the actor's child byte 0x11 and switches the actor to mode 4. */
void entity_mode_50(s32 unused, struct FieldObj *obj)
{
    struct ActorChild *child = (struct ActorChild *)obj->sprite;
    u8 *flags = &child->unk11;

    *flags = *flags | 0x40;
    obj->flags.bits.state = 4;
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_0813d198(void)
{
}

/* Puts the actor in no-op mode 4: sets flags33E bit 4, makes entity_mode_49_noop its update and sets
   mode to 4. The first argument is unused. */
void entity_mode_49(s32 unused, struct FieldObj *obj)
{
    u8 *flags = &obj->u.enemy.flags.bytes.b33E;

    *flags = *flags | 0x10;
    obj->ai.state = entity_mode_49_noop;
    obj->flags.bits.state = 4;
}

/* Initialises an actor from record 0: loads its field words and hit box, installs
   the update dispatcher, the first state (setup_random_offset_state) and the contact
   state (active_hit_state), and sets the actor's mode to 3. */
void set_update_dispatch(s32 unused, struct FieldObj *obj)
{
    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->ai.state = run_handler_1a0;
    obj->ai.handler[0] = setup_random_offset_state;
    obj->ai.handler[1] = active_hit_state;
    obj->flags.bits.state = 3;
}

/* Puts the actor in its no-op dispatch: sets flags33E bit 4, reloads its record fields and hit
 * box for entry 0, points update at run_handler_1a0_b and handler and collide at
 * setup_random_offset_state, and sets mode to 3. */
void set_update_dispatch_noop(s32 unused, struct FieldObj *obj)
{
    u8 *flags = &obj->u.enemy.flags.bytes.b33E;

    *flags = *flags | 0x10;
    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->ai.state = run_handler_1a0_b;
    obj->ai.handler[0] = setup_random_offset_state;
    obj->ai.handler[1] = setup_random_offset_state;
    obj->flags.bits.state = 3;
}

// Update of no-op mode 4 (set by the function above): the actor does nothing each frame.
void entity_mode_49_noop(void)
{
}

/* Update dispatcher: calls the handler function pointer stored at +0x1A0 of the actor, passing the
   argument, the actor and the handler slot. */
void run_handler_1a0(s32 arg, u8 *obj)
{
    u8 *handlerSlot = obj + 0x1A0;
    void (*handler)(s32, u8 *, u8 *) = *(void (**)(s32, u8 *, u8 *))handlerSlot;

    handler(arg, obj, handlerSlot);
}

/* Calls the actor's handler (the pointer at +0x1A0) with arg, passing the actor and the handler slot. */
void run_handler_1a0_b(s32 arg, u8 *actor)
{
    u8 *handlerSlot = actor + 0x1A0;
    void (*handler)(s32, u8 *, u8 *) = *(void (**)(s32, u8 *, u8 *))handlerSlot;

    handler(arg, actor, handlerSlot);
}

/* Wandering actor's handler while it moves: steps it toward its move target and along its jump arc.
 * Once neither is under way (no jump: jumpFrames == -1), it waits one of its four waitTimes, picked
 * at random, with flags1D6 bit 0 set (the player may be noticed), through tick_store, and then goes
 * on with the handler in handlerSlot[1] (the next move). A wait of 0 goes on with it right away. */
void random_step_pick(struct Room *owner, struct FieldObj *ent, u32 *handlerSlot)
{
    s32 done = 0;

    if (advance_move_step(owner, ent) == 1)
    {
        obj_step_toward_target_08138FDC(ent);
    }
    else
    {
        s32 noJump = 0;

        if (ent->jumpFrame + 1 == 0)
        {
            noJump = 1;
        }
        done = noJump;
    }
    if ((ent->move.bytes.b2B5 & 8) != 0)
    {
        obj_jump_arc_step(ent);
    }
    else
    {
        s32 noJump = 0;

        if (ent->jumpFrame + 1 == 0)
        {
            noJump = 1;
        }
        done = noJump;
    }
    if (done != 0)
    {
        u32 pick = rand_below(4, mt19937_next());
        u32 off = pick << 1;
        u8 *times = (u8 *)ent->ai.params.wander.wait;
        u16 wait = *(u16 *)(times + off);

        ent->ai.waitTimer = wait;
        ((struct Flags1D6Bits *)&ent->ai.flags.byte)->bit0 = 1;
        ((struct Flags1D6Bits *)&ent->ai.flags.byte)->bit1 = 0;
        if (ent->ai.waitTimer != 0)
        {
            ent->flags.bits.state = 0;
            handlerSlot[0] = (u32)tick_store;
            *(u32 *)&ent->ai.nextHandler = handlerSlot[1];
        }
        else
        {
            handlerSlot[0] = handlerSlot[1];
        }
    }
}

/* Sensor wait: runs the state's handler, then while flags1D6 bit 0 is set, looks up the owner's active
 * entry and, once that entry stands inside the sensor box (any height), switches to start_state_d405. */
void box_hit_state_d4a5(struct Room *owner, struct FieldObj *obj)
{
    void *entry;
    s16 bounds[8];
    u8 activeIdx;
    struct SensorBox *sensor;
    void **handler;

    handler = (void **)&obj->ai.handler[0];
    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, obj, handler);
    if ((obj->ai.flags.byte & 1) != 0)
    {
        sensor = (struct SensorBox *)((u8 *)obj + 0x100);
        if (find_active_entry(owner, &activeIdx) != 0)
        {
            entry = *(owner->entries + activeIdx);
            bounds[0] = sensor->minX;
            bounds[1] = sensor->maxX;
            bounds[2] = sensor->maxY;
            bounds[3] = sensor->minY;
            if (point_in_box(bounds, entry, 0x7FFF, 0) != 0)
                obj->ai.state = start_state_d405;
        }
    }
}

/* Update state while the active bro stands in the actor's sensor area: runs the state's handler, then
 * builds the area's pixel bounds from obj->sensor (tile minX, minY, maxX, maxY, each to its tile's
 * centre) and goes back to start_state_d385 once the bro has left it. */
void box_hit_state_d4ed(struct Room *owner, struct FieldObj *obj)
{
    void *bro;
    s16 bounds[8];
    u8 broIdx;
    s16 *tile;
    s32 coord;
    void **handler;
    s16 *out;

    handler = (void **)&obj->ai.handler[0];
    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, obj, handler);
    if ((obj->ai.flags.byte & 1) != 0)
    {
        if (find_active_entry(owner, &broIdx) != 0)
        {
            tile = ((s16 *)obj->ai.sensor);
            bro = *(owner->entries + broIdx);
            out = bounds;
            coord = tile[0];
            out[0] = (coord << 4) + 8; /* min x */
            tile++;
            coord = tile[0];
            out[3] = (coord << 4) + 8; /* min y */
            tile++;
            coord = tile[0];
            out[1] = (coord << 4) + 8; /* max x */
            coord = tile[1];
            out[2] = (coord << 4) + 8; /* max y */
            if (point_in_box(bounds, bro, 0x7FFF, 0) == 0)
                obj->ai.state = start_state_d385;
        }
    }
}

void start_state_d405(s32 owner, struct FieldObj *obj)
{
    /* Start state: loads the record and hit box fields, installs box_hit_state_d4ed as the update and
       setup_mode4_with_index as the handler and collide hooks, then runs the update once with the owner. */
    void (*fn)(s32, struct FieldObj *);
    load_record_fields(obj, 0x15);
    load_hit_box_bytes(obj, 0x28);
    obj->ai.state = box_hit_state_d4ed;
    fn = (void (*)(s32, struct FieldObj *))box_hit_state_d4ed;
    obj->ai.handler[0] = setup_mode4_with_index;
    obj->ai.handler[1] = setup_mode4_with_index;
    fn(owner, obj);
}

/* Enters the box-hit state for an actor: loads its record and hit-box words (mode 0), sets box_hit_state_d4a5
 * as the update step, makes setup_mode4_with_cell the handler and collide callback, then runs the update once. */
void start_state_d385(s32 arg, struct FieldObj *obj)
{
    void (*fn)(s32, struct FieldObj *);

    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->ai.state = box_hit_state_d4a5;
    fn = (void (*)(s32, struct FieldObj *))box_hit_state_d4a5;
    obj->ai.handler[0] = setup_mode4_with_cell;
    obj->ai.handler[1] = setup_mode4_with_cell;
    fn(arg, obj);
}

/* Marks the actor (flags33E bit 4 and flags2B6 bit 6 on), then enters its box-hit state
 * (start_state_d385). */
void flags_then_start_d385(s32 owner, struct FieldObj *obj)
{
    u8 flags = obj->u.enemy.flags.bytes.b33E;
    u8 flags2B6;

    obj->u.enemy.flags.bytes.b33E = flags | 0x10;
    flags2B6 = obj->move.bytes.b2B6;
    obj->move.bytes.b2B6 = flags2B6 | 0x40;
    start_state_d385(owner, obj);
}

/* Sets an actor to mode 4 for a random step: picks the direction toward the owner, starts a move from its
   current cell, jumps, and stores random_step_pick as the handler in *handlerSlot. */
void setup_mode4_with_cell(struct Room *arg, struct FieldObj *obj, s32 *handlerSlot)
{
    obj->flags.bits.state = 4;
    obj_random_offset(obj, obj_pick_dir_toward_owner(arg, obj));
    obj_start_move_to_target(obj, 1, obj->ai.vecX << 8, obj->ai.vecY << 8);
    obj_try_start_jump(obj);
    obj_step_toward_target_08138FDC(obj);
    obj_jump_arc_step(obj);
    ((struct Flags1D6Bits *)&obj->ai.flags.byte)->bit0 = 0;
    ((struct Flags1D6Bits *)&obj->ai.flags.byte)->bit1 = 1;
    *handlerSlot = (s32)random_step_pick;
}

/* Sets the actor's flags33E bit 4, flags136 to 1 and flags2B6 bit 6, then starts its c189 state. */
void flags_then_start_c189(s32 arg, struct FieldObj *obj)
{
    u8 flags = obj->u.enemy.flags.bytes.b33E;
    u8 flags2B6;

    obj->u.enemy.flags.bytes.b33E = flags | 0x10;
    obj->ai.params.wander.edgeMargin = 1;
    flags2B6 = obj->move.bytes.b2B6;
    obj->move.bytes.b2B6 = flags2B6 | 0x40;
    start_state_c189(arg, obj);
}

void setup_mode4_with_index(struct Room *owner, struct FieldObj *obj, s32 *handlerSlot)
{
    /* Puts the actor in mode 4: picks its move vector toward the owner's entry 0xFF, starts a move and a
       jump along it, clears the flags1D6 bit 0 and sets bit 1, and stores random_step_pick in *handlerSlot. */
    obj->flags.bits.state = 4;
    obj_pick_move_vector(obj, (struct FieldObj *)owner_entry(owner, 0xFF));
    obj_start_move_to_target(obj, 1, obj->ai.vecX << 8, obj->ai.vecY << 8);
    obj_try_start_jump(obj);
    obj_step_toward_target_08138FDC(obj);
    obj_jump_arc_step(obj);
    ((struct Flags1D6Bits *)&obj->ai.flags.byte)->bit0 = 0;
    ((struct Flags1D6Bits *)&obj->ai.flags.byte)->bit1 = 1;
    *handlerSlot = (s32)random_step_pick;
}

/* Starts the c189 state: loads record 0 and hit box 0 into the actor, makes run_state_handler its update and runs
 * it once. Its handler and collide become setup_mode4_with_cell. */
void start_state_c189(s32 arg, struct FieldObj *obj)
{
    void (*fn)(s32, struct FieldObj *);

    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->ai.state = run_state_handler;
    fn = (void (*)(s32, struct FieldObj *))run_state_handler;
    obj->ai.handler[0] = setup_mode4_with_cell;
    obj->ai.handler[1] = setup_mode4_with_cell;
    fn(arg, obj);
}

/* Runs the actor's handler and counts timer1D4 down. Once it is 0, if the owner's active entry
 * overlaps the actor's hit box (rect[0x18..0x1D]), goes on with advance_to_next_state and then
 * aim_and_check_overlap. */
void timer_overlap_state(struct Room *owner, struct FieldObj *obj)
{
    u8 activeIdx[4];
    s16 box[8];
    s32 timer;
    s8 *rect;
    void *target;
    void **handler;

    handler = (void **)&obj->ai.handler[0];
    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, obj, handler);
    timer = obj->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(owner, activeIdx) != 0)
        {
            rect = (s8 *)((struct Record *)obj->ai.rec);
            /* owner->entries[activeIdx[0]] */
            target = *(owner->entries + activeIdx[0]);
            /* hit box bytes in 1/16 px: x0, y0, z above, x1, y1, z below */
            box[0] = rect[0x18] << 4;
            box[2] = rect[0x19] << 4;
            box[4] = rect[0x1A] << 4;
            box[1] = rect[0x1B] << 4;
            box[3] = rect[0x1C] << 4;
            box[5] = rect[0x1D] << 4;
            if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)obj, target, box[4], box[5]) != 0)
            {
                obj->ai.state = advance_to_next_state;
                obj->ai.nextState = aim_and_check_overlap;
            }
        }
    }
    else
    {
        obj->ai.timer = timer - 1;
    }
}

/* Turns the actor to face its target (the owner's active entry, else the one picked by
 * owner bit 0x208.2) in one of 8 headings, runs its handler, and once that has finished
 * (flags1D6 bit 0) checks the hit box at rect[0x30..0x35]: on overlap it links to the
 * target and branches at random, otherwise it goes on with enter_state_d6dc. */
void aim_and_check_overlap(struct Room *owner, struct FieldObj *ent)
{
    u8 activeIdx[4];
    s16 box[8];
    struct AimSub *sub;
    struct FieldObj *target;
    s32 dx;
    s32 dy;
    s32 heading;
    s8 *hitRect;
    void **handler;

    sub = (struct AimSub *)((u8 *)ent + 0x58);
    if (find_active_entry(owner, activeIdx) == 0)
    {
        activeIdx[0] = ((u32)owner->flags208 << 29) >> 31;
    }
    target = *(owner->entries + activeIdx[0]);
    dx = target->posX - ent->posX;
    dy = target->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        /* 0x10000 units per turn, rounded to the nearest eighth. */
        heading = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        heading = 0xFFFF;
    }
    if (heading != (((u32)ent->touch.bytes.b24 << 29) >> 29))
        obj_set_stage((struct FieldObj *)ent, heading);

    handler = &sub->handler;
    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, ent, handler);
    if ((sub->flags1D6 & 1) != 0)
    {
        /* Hit box bytes in 1/16 units: x0, y0, z above, x1, y1, z below. */
        hitRect = sub->rect + 0x30;
        ent->flags.bits.state = 3;
        box[0] = hitRect[0] << 4;
        hitRect++;
        box[2] = hitRect[0] << 4;
        hitRect++;
        box[4] = hitRect[0] << 4;
        hitRect++;
        box[1] = hitRect[0] << 4;
        hitRect++;
        box[3] = hitRect[0] << 4;
        hitRect++;
        box[5] = hitRect[0] << 4;
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)target, box[4],
                                       box[5]) != 0)
        {
            sub->update = random_branch_state;
            sub->update2 = enter_state_d6dc;
            *handler = link_to_owner_entry;
            sub->collide = link_to_owner_entry;
        }
        else
        {
            sub->update = enter_state_d6dc;
        }
    }
}

/*
 * Runs the actor's handler and counts timer1D4 down. Once it is 0, if the active party member
 * stands inside the actor's zone (sensor[4..7]: left, top, right, bottom in 16 px tiles) and
 * overlaps its hit box (rect[0x18..0x1D]), goes on with advance_to_next_state and then
 * aim_and_box_state. Like timer_overlap_state, plus the zone check.
 */
void timer_overlap_state_b(struct Room *owner, struct FieldObj *obj)
{
    u8 activeIdx[4];
    s16 box[8];
    s16 *bp;
    s16 *zone;
    s8 *rect;
    void *target;
    s32 timer;
    s32 v;
    void **handler;

    handler = (void **)&obj->ai.handler[0];
    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, obj, handler);
    timer = obj->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(owner, activeIdx) != 0)
        {
            zone = ((s16 *)obj->ai.sensor);
            target = *(owner->entries + activeIdx[0]);
            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            bp = box;
            v = zone[4];
            bp[0] = (v << 4) + 8;
            v = zone[5];
            bp[3] = (v << 4) + 8;
            v = zone[6];
            bp[1] = (v << 4) + 8;
            v = zone[7];
            bp[2] = (v << 4) + 8;
            if (point_in_box(bp, target, 0x7FFF, 0) != 0)
            {
                /* hit box bytes: x0, y0, z above, x1, y1, z below */
                rect = (s8 *)((struct Record *)obj->ai.rec);
                bp[0] = rect[0x18] << 4;
                bp[2] = rect[0x19] << 4;
                bp[4] = rect[0x1A] << 4;
                bp[1] = rect[0x1B] << 4;
                bp[3] = rect[0x1C] << 4;
                bp[5] = rect[0x1D] << 4;
                if ((u8)boxes_overlap_oriented(bp, (struct FieldObj *)obj, target, bp[4], bp[5]) != 0)
                {
                    obj->ai.state = advance_to_next_state;
                    obj->ai.nextState = aim_and_box_state;
                }
            }
        }
    }
    else
    {
        obj->ai.timer = timer - 1;
    }
}

// Aims an enemy at its target, the owner's entry from find_active_entry (else the owner's byte 0x208
// bit 2), and runs its handler. Once the enemy has noticed the player (flags1D6 bit 0), it checks the
// sensor box for the target and then the hit box for an overlap; on an overlap it links to the owner's
// entry, otherwise it goes on to enter_state_d8f4.
void aim_and_box_state(struct Room *owner, struct FieldObj *ent)
{
    u8 entryIdx[4];
    s16 box[8];
    struct AimSub *sub;
    register struct FieldObj *target asm("r6");
    s32 dx;
    s32 dy;
    s32 heading;
    s16 *sensor;
    s32 v;
    s16 *boxPtr;
    s8 *rect;
    void **handler;

    sub = (struct AimSub *)((u8 *)ent + 0x58);
    if (find_active_entry(owner, entryIdx) == 0)
    {
        entryIdx[0] = ((u32)owner->flags208 << 29) >> 31;
    }
    target = *(owner->entries + entryIdx[0]);
    dx = target->posX - ent->posX;
    dy = target->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        heading = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        heading = 0xFFFF;
    }
    if (heading != (((u32)ent->touch.bytes.b24 << 29) >> 29))
        obj_set_stage((struct FieldObj *)ent, heading);

    handler = &sub->handler;
    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, ent, handler);
    if ((sub->flags1D6 & 1) != 0)
    {
        sensor = sub->sensor;
        target = *(owner->entries + entryIdx[0]);
        boxPtr = box;
        v = sensor[4];
        boxPtr[0] = (v << 4) + 8;
        v = sensor[5];
        boxPtr[3] = (v << 4) + 8;
        v = sensor[6];
        boxPtr[1] = (v << 4) + 8;
        v = sensor[7];
        boxPtr[2] = (v << 4) + 8;
        ent->flags.bits.state = 3;
        if (point_in_box(box, (struct FieldObj *)target, 0x7FFF, 0) != 0)
        {
            rect = sub->rect;
            box[0] = rect[0x30] << 4;
            box[2] = rect[0x31] << 4;
            box[4] = rect[0x32] << 4;
            box[1] = rect[0x33] << 4;
            box[3] = rect[0x34] << 4;
            box[5] = rect[0x35] << 4;
            if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)target, box[4],
                                           box[5]) != 0)
            {
                sub->update = random_branch_state;
                sub->update2 = enter_state_d8f4;
                *handler = link_to_owner_entry;
                sub->collide = link_to_owner_entry;
                return;
            }
        }
        sub->update = enter_state_d8f4;
    }
}

/* Runs the actor's handler and counts timer1D4 down. Once it is 0, if the owner's active entry
 * overlaps the actor's hit box (rect[0x18..0x1D]), sets flags1D6 bit 1 (clearing bit 0) and goes
 * on with obj_state_run_advance, then child_box_state, with place_child_by_stage as the handler.
 * Like timer_overlap_state, with other follow-up states. */
void timer_overlap_state_c(struct Room *owner, struct FieldObj *obj)
{
    u8 activeIdx[4];
    s16 box[8];
    s8 *rect;
    void *target;
    void **handler;
    s32 timer;

    handler = (void **)&obj->ai.handler[0];
    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, obj, handler);
    timer = obj->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(owner, activeIdx) != 0)
        {
            /* owner->entries[activeIdx[0]] */
            target = *(owner->entries + activeIdx[0]);
            /* hit box bytes in 1/16 px: x0, y0, z above, x1, y1, z below */
            rect = (s8 *)((struct Record *)obj->ai.rec);
            box[0] = rect[0x18] << 4;
            box[2] = rect[0x19] << 4;
            box[4] = rect[0x1A] << 4;
            box[1] = rect[0x1B] << 4;
            box[3] = rect[0x1C] << 4;
            box[5] = rect[0x1D] << 4;
            if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)obj, target, box[4], box[5]) != 0)
            {
                ((struct Flags1D6Bits *)&obj->ai.flags.byte)->bit0 = 0;
                ((struct Flags1D6Bits *)&obj->ai.flags.byte)->bit1 = 1;
                obj->ai.state = obj_state_run_advance;
                obj->ai.nextState = child_box_state;
                *handler = place_child_by_stage;
                return;
            }
        }
    }
    else
    {
        obj->ai.timer = timer - 1;
    }
}

/* Puts ent's child (its aim part) just outside ent, on the side ent's sector faces, and picks one of the
 * child's four modes and speeds at random. Its wait (waitTimes[pick]) runs first: with none the child's
 * next update runs at once, otherwise it moves toward its partner when the wait is over. */
void place_child_by_stage(s32 arg, struct FieldObj *ent, u32 *out)
{
    struct FieldObj *child = ent->u.enemy.body;
    struct AimSub *sub = (struct AimSub *)((u8 *)child + 0x58);
    struct ActorParams *params = (struct ActorParams *)((u8 *)child + 0x100);
    u16 pick;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    pick = rand_below(4, mt19937_next());
    ent->flags.bits.unk20D_2 = 0;
    obj_set_cell_coord((struct FieldObj *)child, 8, ((u32)ent->touch.bytes.b24 << 29) >> 30);
    flags_obj_set_mode((struct FieldObj *)child, (s8)child->ai.params.wander.animSpeed[pick]);
    set_half_23e((struct FieldObj *)child, params->speeds[pick]);
    obj_set_active((struct FieldObj *)child, 1);
    obj_set_sprite_link((struct FieldObj *)child, 1);
    child->flags.bits.state = 1;
    child->flags.bits.unk210_3 = 0;
    child->flags.bits.stoppedByTiles = 0;
    child->flags.bits.airborne = 0;
    child->flags.bits.unk20D_6 = 0;
    spawnX = ent->posX;
    spawnY = ent->posY;
    spawnZ = ent->posZ + ent->zOffset + 0x600;
    switch (((u32)ent->touch.bytes.b24 << 29) >> 29)
    {
    case DIR8_UP:
        spawnY -= 0x100;
        break;
    case DIR8_RIGHT:
        spawnX += 0x800;
        spawnY += 0x100;
        break;
    case DIR8_DOWN:
        spawnY += 0x100;
        break;
    default:
        spawnX -= 0x800;
        spawnY += 0x100;
        break;
    }
    obj_set_or_add_pos((struct FieldObj *)child, spawnX, spawnY, spawnZ, 1, 0);
    obj_set_cell_coord((struct FieldObj *)ent, (((u32)ent->touch.bytes.b24 << 29) >> 30) + 4, 0);
    ent->flags.bits.state = 1;
    sub->waitTimer = params->waitTimes[pick];
    if (sub->waitTimer != 0)
    {
        *out = (u32)tick_body_timer;
        ent->u.enemy.body->ai.nextHandler = move_toward_partner;
    }
    else
    {
        sub->update = sub->update2;
        ((void (*)(s32, struct FieldObj *))sub->update)(arg, ent);
    }
}

struct Flags12b
{
    u8 low3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct Flags33E
{
    u8 low4 : 4;
    u8 bit4 : 1;
    u8 high3 : 3;
};

/* Where each table of EnemyMoveTable.words starts; a move adds a random pick to it. */
enum EnemyMoveWord
{
    MOVE_SPEED = 0,       /* [4] move speed */
    MOVE_ANIM_SPEED = 4,  /* [4] sprite animation speed while moving */
    MOVE_WAIT_TIME = 0x14, /* [4] frames to wait between moves */
    MOVE_DIST = 0x18      /* [2] move distance in pixels */
};

/* The enemy's movement parameters, seen from Enemy+0x100. */
struct EnemyMoveTable
{
    u16 words[0x20];
    u8 chanceX; /* +0x40: percent chance of stepping along X (collide_boxes takes it as s8) */
    u8 chanceY; /* +0x41: same for Y */
};

/* Enemy state set by timer_overlap_state_c after a party member touched its hit box: if tiles block
 * the enemy's body where it stands, it drops the body's sprite, resets its cell and goes back to
 * enter_state_dbc0; otherwise it moves on toward the active party member (obj_state_run_advance),
 * with enter_state_dbc0 as the state after that. */
void child_box_state(void *ctx, struct FieldObj *obj)
{
    struct FieldObj *body = obj->u.enemy.body;
    u8 blocked;

    owner_entry(ctx, 0xFF);
    blocked = probe_body_hit(ctx, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL);
    if (blocked != 0)
    {
        obj_set_sprite_link((struct FieldObj *)body, 0);
        obj_set_active((struct FieldObj *)body, 0);
        obj->flags.bits.state = 3;
        obj_set_cell_coord((struct FieldObj *)obj, ((u32)obj->touch.bytes.b24 << 29) >> 30, 0);
        obj->ai.state = enter_state_dbc0; /* state */
    }
    else
    {
        move_toward_partner(ctx, obj, obj->ai.handler);
        obj->ai.state = obj_state_run_advance; /* state */
        obj->ai.nextState = enter_state_dbc0;      /* state once the move is done */
    }
}

/* Starts a hop from the enemy towards its partner, a random step (wanderSteps) long, then
 * hands the enemy's state over to bounce_and_check. */
void move_toward_partner(void *ctx, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *sprite = obj->u.enemy.body;
    struct FieldObj *partner = owner_entry(ctx, 0xFF);
    s32 dist;
    s32 x;
    s32 y;

    dist = MATH_ROUTINE(s32 (*)(s32),
                        iwram_sqrt)((partner->posX - sprite->posX) / 4 * (partner->posX - sprite->posX) / 4 +
                                    (partner->posY - sprite->posY) / 4 * (partner->posY - sprite->posY) / 4);
    y = sprite->ai.params.wander.length[rand_below(2, mt19937_next())];
    x = ((partner->posX - sprite->posX) << 6) / dist * y + sprite->posX;
    y = ((partner->posY - sprite->posY) << 6) / dist * y + sprite->posY;
    obj_start_hop(sprite, 0, x, y);
    obj_approach_step(sprite);

    sprite->flags.bits.stoppedByTiles = 1;
    *(u32 *)&sprite->flags.bytes.b20C &= 0xFFFC7FFF;
    *(u32 *)&sprite->flags.bytes.b20C |= 0x8000;
    ((struct Flags1D6 *)&obj->ai.flags.byte)->bit0 = 0;
    ((struct Flags1D6 *)&obj->ai.flags.byte)->bit1 = 1;
    *slot = bounce_and_check;
}

/*
 * Enemy step: while any bit of 0x78 in unk25 is set, adds accel to the body's speed (unk2D8) and
 * reverses it, a bounce. Then advances the body along its move: while the move has steps left it
 * runs obj_approach_step; when it ends, the body's next function becomes refresh_cell_if_changed.
 */
void bounce_and_check(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    struct FieldObj *body = obj->u.enemy.body;

    if ((body->touch.bytes.b25 & 0x78) != 0)
    {
        body->moveStepX += body->gravity;
        {
            s16 speed = body->moveStepX;
            body->moveStepX = -speed;
        }
        body->flags.bits.stoppedByTiles = 0;
    }
    if (advance_move_step(ctx, body) == 1)
    {
        obj_approach_step(body);
    }
    else
    {
        *out = refresh_cell_if_changed;
        body->flags.bits.unk20E_2 = 0;
    }
}

struct ZoneLocals
{
    u8 idx;
    u8 filler1[3];
    s16 box[8];
};

/* Enemy seek state: runs its current sub-state, then, once the unk1D4 countdown is over, looks for an
 * active party member inside the enemy's zone (its box words 4-7, in tiles) that also overlaps its
 * record's hit box. When one is found the enemy starts probe_contact_move with place_child_by_stage
 * as its sub-state; until then the countdown goes down by one a frame. */
void seek_partner(void *ctx, struct FieldObj *obj)
{
    EnemyFn *subState = obj->ai.handler;
    EnemyFn run = subState[0];
    struct ZoneLocals loc;
    struct FieldObj *partner;
    struct Record *rec;
    s16 *zone;
    s16 *bounds;

    run(ctx, obj, subState);
    if (obj->ai.timer == 0)
    {
        if (find_active_entry(ctx, &loc.idx) == 0)
        {
            return;
        }
        partner = *(struct FieldObj **)(ctx + 0x28 + (loc.idx << 2)); /* ctx->party[loc.idx] */
        /* the zone: tile coordinates to pixel centres */
        zone = ((s16 *)obj->ai.sensor);
        bounds = loc.box;
        bounds[0] = zone[4] * 0x10 + 8;
        bounds[3] = zone[5] * 0x10 + 8;
        bounds[1] = zone[6] * 0x10 + 8;
        bounds[2] = zone[7] * 0x10 + 8;
        if (point_in_box(bounds, partner, 0x7FFF, 0) == 0)
        {
            return;
        }
        /* the record's hit box, 6 signed bytes in tiles; [4] and [5] are its z extent */
        rec = ((struct Record *)obj->ai.rec);
        bounds[0] = ((s8 *)rec)[0x18] * 0x10;
        bounds[2] = ((s8 *)rec)[0x19] * 0x10;
        bounds[4] = ((s8 *)rec)[0x1A] * 0x10;
        bounds[1] = ((s8 *)rec)[0x1B] * 0x10;
        bounds[3] = ((s8 *)rec)[0x1C] * 0x10;
        bounds[5] = ((s8 *)rec)[0x1D] * 0x10;
        if ((u8)boxes_overlap_oriented(bounds, (struct FieldObj *)obj, partner, bounds[4], bounds[5]) == 0)
        {
            return;
        }
        ((struct Flags1D6 *)&obj->ai.flags.byte)->bit0 = 0;
        ((struct Flags1D6 *)&obj->ai.flags.byte)->bit1 = 1;
        obj->ai.state = obj_state_run_advance;
        obj->ai.nextState = probe_contact_move;
        *subState = place_child_by_stage;
        return;
    }
    obj->ai.timer--;
}

/* Enemy state set by seek_partner once a party member came into reach: while the enemy's body touches
 * nothing and an active party member is still inside the enemy's zone (its box words 4-7, in tiles)
 * and overlaps its record's hit box, keeps moving toward that member; otherwise it drops the body's
 * sprite, resets the cell and goes back to seeking. Either way enter_seek_state comes next. */
void probe_contact_move(struct Room *owner, struct FieldObj *ent)
{
    u8 *behavior = (u8 *)ent + 0x58;
    struct FieldObj *body = ent->u.enemy.body;
    struct ZoneLocals loc;
    struct FieldObj *partner;
    struct Record *rec;
    s16 *zone;
    s16 *bounds;

    owner_entry(owner, 0xFF);
    if (probe_body_hit((struct FieldObj *)owner, body, body->posX, body->posY, body->posZ + body->zOffset, 1,
                       NULL) == 0)
    {
        if (find_active_entry(owner, &loc.idx) != 0)
        {
            partner = *(owner->entries + loc.idx);
            /* the zone: tile coordinates to pixel centres */
            zone = ((s16 *)ent->ai.sensor);
            bounds = loc.box;
            bounds[0] = zone[4] * 0x10 + 8;
            bounds[3] = zone[5] * 0x10 + 8;
            bounds[1] = zone[6] * 0x10 + 8;
            bounds[2] = zone[7] * 0x10 + 8;
            if (point_in_box(bounds, partner, 0x7FFF, 0) != 0)
            {
                /* the record's hit box, 6 signed bytes in tiles; [4] and [5] are its z extent */
                rec = ((struct Record *)ent->ai.rec);
                bounds[0] = ((s8 *)rec)[0x18] * 0x10;
                bounds[2] = ((s8 *)rec)[0x19] * 0x10;
                bounds[4] = ((s8 *)rec)[0x1A] * 0x10;
                bounds[1] = ((s8 *)rec)[0x1B] * 0x10;
                bounds[3] = ((s8 *)rec)[0x1C] * 0x10;
                bounds[5] = ((s8 *)rec)[0x1D] * 0x10;
                if ((u8)boxes_overlap_oriented(bounds, (struct FieldObj *)ent, partner, bounds[4],
                                               bounds[5]) != 0)
                {
                    move_toward_partner(owner, ent, ent->ai.handler);
                    ent->ai.state = obj_state_run_advance;
                    ent->ai.nextState = enter_seek_state;
                    return;
                }
            }
        }
    }
    obj_set_sprite_link((struct FieldObj *)body, 0);
    obj_set_active((struct FieldObj *)body, 0);
    ent->flags.bits.state = 3;
    obj_set_cell_coord((struct FieldObj *)ent, ((u32)ent->touch.bytes.b24 << 29) >> 30, 0);
    *(EnemyFn *)(behavior + 0x140) = enter_seek_state; /* ent->unk198 */
}

/* Enters the seek state: loads the enemy's record fields and hit box, sets its timer from
 * table entry 0xB, reloads the body's record fields, then makes seek_partner the state (both
 * stored state slots fall back to setup_random_offset_state) and runs it once. */
void enter_seek_state(void *ctx, struct FieldObj *obj)
{
    EnemyFn run;

    load_record_fields_scaled(obj, 0);
    load_hit_box_words(obj, 0);
    set_timer_from_table(obj, 0xB);
    load_record_fields_scaled(obj->u.enemy.body, 0xF);
    obj->ai.state = seek_partner;
    obj->ai.handler[0] = setup_random_offset_state;
    obj->ai.handler[1] = setup_random_offset_state;
    run = seek_partner;
    run(ctx, obj);
}

/* Prepares an enemy for the seek state: sets flag 0x10 in unk33E, clears bit 2 of the body's flags at
 * 0x20D, sets flag 0x40 in unk2B6, then enters the seek state. */
void set_flags_enter_seek(void *ctx, struct FieldObj *obj)
{
    u8 *flags = &obj->u.enemy.flags.bytes.b33E;
    struct Flags20D *bodyFlags;

    *flags = *flags | 0x10;
    bodyFlags = (struct Flags20D *)&obj->u.enemy.body->flags.bytes.b20D;
    bodyFlags->bit2 = 0;
    flags = &obj->move.bytes.b2B6;
    *flags = *flags | 0x40;
    enter_seek_state(ctx, obj);
}

/*
 * When the body's sprite cell (sprite unk23) equals the cell in bits 1-2 of obj->unk24, the
 * object is done with that cell: it sets flag 0x04 in unk20D, unlinks the body's sprite and
 * deactivates it, clears bits 15-17 of the body's unk20C, sets the low 3 bits of unk214 to 3,
 * stores the cell again with obj_set_cell_coord, and sets bit 0 and clears bit 1 of unk1D6.
 */
void refresh_cell_if_changed(void *ctx, struct FieldObj *obj)
{
    struct FieldObj *body = obj->u.enemy.body;
    u8 *cellByte;
    u8 spriteCell = body->sprite->frame;

    cellByte = &obj->touch.bytes.b24;
    if (spriteCell == (((u32)*cellByte << 29) >> 30))
    {
        u8 *flagsByte = &obj->flags.bytes.b20D;

        *flagsByte = *flagsByte | 4;
        obj_set_sprite_link((struct FieldObj *)body, 0);
        obj_set_active((struct FieldObj *)body, 0);
        *(u32 *)&body->flags.bytes.b20C &= 0xFFFC7FFF;
        obj->flags.bits.state = 3;
        obj_set_cell_coord((struct FieldObj *)obj, (((u32)*cellByte << 29) >> 30), 0);
        ((struct Flags1D6 *)&obj->ai.flags.byte)->bit0 = 1;
        ((struct Flags1D6 *)&obj->ai.flags.byte)->bit1 = 0;
    }
}

/* Enters the timer-overlap state (timer_overlap_state_c): loads the enemy's record fields and hit box,
 * sets its timer from table entry 0xB, reloads the body's record fields, makes timer_overlap_state_c
 * the state (both stored state slots fall back to setup_random_offset_state) and runs it once. */
void enter_state_dbc0(void *ctx, struct FieldObj *obj)
{
    EnemyFn run;

    load_record_fields_scaled(obj, 0);
    load_hit_box_words(obj, 0);
    set_timer_from_table(obj, 0xB);
    load_record_fields_scaled(obj->u.enemy.body, 0xF);
    obj->ai.state = timer_overlap_state_c;
    obj->ai.handler[0] = setup_random_offset_state;
    obj->ai.handler[1] = setup_random_offset_state;
    run = timer_overlap_state_c;
    run(ctx, obj);
}

/* Sets the enemy's 0x33E flag 0x10, its body's 0x20D bits 2 and 3, and the 0x2B6 flag 0x40, then
   enters the dbc0 state. */
void set_flags_enter_dbc0(void *ctx, struct FieldObj *obj)
{
    u8 *flagByte = &obj->u.enemy.flags.bytes.b33E;

    *flagByte = *flagByte | 0x10;
    obj->u.enemy.body->flags.bits.unk20D_2 = 0;
    obj->u.enemy.body->flags.bits.stoppedByTiles = 1;
    flagByte = &obj->move.bytes.b2B6;
    *flagByte = *flagByte | 0x40;
    enter_state_dbc0(ctx, obj);
}

/* Enters the timed-wait state: loads the record's fields and hit box, arms the
   countdown from record table entry 0xB, points the state and wait handlers at
   their routines, then runs the wait once. */
void enter_state_d8f4(void *ctx, struct FieldObj *obj)
{
    EnemyFn state;

    load_record_fields_scaled(obj, 0);
    load_hit_box_words(obj, 0);
    set_timer_from_table(obj, 0xB);
    obj->ai.state = timer_overlap_state_b;
    obj->ai.handler[0] = setup_random_offset_state;
    obj->ai.handler[1] = setup_random_offset_state;
    state = timer_overlap_state_b;
    state(ctx, obj);
}

/* Sets flag 0x10 in unk33E and flag 0x40 in unk2B6, then enters the timed-wait state (enter_state_d8f4). */
void set_flags_enter_d8f4(void *ctx, struct FieldObj *obj)
{
    u8 *flags = &obj->u.enemy.flags.bytes.b33E;

    *flags = *flags | 0x10;
    flags = &obj->move.bytes.b2B6;
    *flags = *flags | 0x40;
    enter_state_d8f4(ctx, obj);
}

/* Runs the enemy's current sub-state. Once that has finished (flag bit 0 of unk1D6 set),
   it rolls 0-99 against the record's threshold (unk36): under it, the enemy starts a glide
   and both state slots switch to obj_begin_glide; otherwise its next state is unk19C. */
void random_branch_state(void *ctx, struct FieldObj *obj)
{
    EnemyFn *stateSlot = obj->ai.handler;
    EnemyFn subState = stateSlot[0];

    subState(ctx, obj, stateSlot);
    if ((obj->ai.flags.byte & 1) != 0)
    {
        s32 roll = rand_below(0x64, mt19937_next());

        if (roll < (u32)(s16)((struct Record *)obj->ai.rec)->speeds[0])
        {
            load_record_words_128(obj, 0x1C);
            stateSlot[0] = obj_begin_glide;
            obj->ai.handler[1] = obj_begin_glide;
            obj->ai.state = obj_sub_state_then_flag;
        }
        else
        {
            obj->ai.state = obj->ai.nextState;
        }
    }
}

/* Moves an enemy into its queued next state: loads record fields 0xF, makes the queued state
   current, points both sub-state slots at obj_random_target_b, sets the state flag to 1 and runs
   the new state once. */
void advance_to_next_state(void *ctx, struct FieldObj *obj)
{
    load_record_fields_scaled(obj, 0xF);
    obj->ai.state = obj->ai.nextState;
    obj->ai.handler[0] = obj_random_target_b;
    obj->ai.handler[1] = obj_random_target_b;
    obj->flags.bits.state = 1;
    obj->ai.state(ctx, obj);
}

/* Enters the timer-overlap state (timer_overlap_state): loads the enemy's record fields and hit box,
 * sets its timer from table entry 0xB, makes timer_overlap_state the state (both stored state slots
 * fall back to setup_random_offset_state) and runs it once. */
void enter_state_d6dc(void *ctx, struct FieldObj *obj)
{
    EnemyFn run;

    load_record_fields_scaled(obj, 0);
    load_hit_box_words(obj, 0);
    set_timer_from_table(obj, 0xB);
    obj->ai.state = timer_overlap_state;
    obj->ai.handler[0] = setup_random_offset_state;
    obj->ai.handler[1] = setup_random_offset_state;
    run = timer_overlap_state;
    run(ctx, obj);
}

/* Sets the enemy's 0x33E flag 0x10 and its 0x2B6 flag 0x40, then enters the timer-overlap state
 * (timer_overlap_state). */
void set_flags_enter_d6dc(void *ctx, struct FieldObj *obj)
{
    u8 *flags = &obj->u.enemy.flags.bytes.b33E;

    *flags = *flags | 0x10;
    flags = &obj->move.bytes.b2B6;
    *flags = *flags | 0x40;
    enter_state_d6dc(ctx, obj);
}

/* Runs the enemy's current sub-state handler. When that handler sets done flag bit 0 (unk1D6),
   reloads record 0x20 into the enemy and makes both handler slots obj_random_pose_short, with
   obj_state_run_advance as the next state. */
void obj_sub_state_then_flag(void *ctx, struct FieldObj *obj)
{
    EnemyFn *slot = obj->ai.handler;
    EnemyFn fn = slot[0];

    fn(ctx, obj, slot);
    if (obj->ai.flags.byte & 1)
    {
        load_record_fields_scaled(obj, 0x20);
        slot[0] = obj_random_pose_short;
        obj->ai.handler[1] = obj_random_pose_short;
        obj->ai.state = obj_state_run_advance;
    }
}

/* Enemy sub-state: looks for the active party member inside a box of +-0x2000 around the enemy
 * (built from posX/posY in 8.8 fixed point but stored as s16, while point_in_box compares pixels).
 * Found: sets unk239 to 0x7F, a 120-frame countdown (unk1D4), marks the enemy busy (unk1D6 bit 1)
 * and continues with partner_seek_countdown_then_state; otherwise with setup_random_offset_state. */
void enemy_check_entry_in_box(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    s16 box[8];
    u8 slot;
    u16 zero;
    struct FieldObj *partner;

    if (find_active_entry(ctx, &slot) != 0)
    {
        partner = *(struct FieldObj **)(ctx + 0x28 + (slot << 2)); /* ctx->party[slot] */
        zero = 0;
        cpu_set(&zero, box, 0x01000008); /* fill 8 halfwords with 0 */
        box[0] = obj->posX - 0x2000; /* left */
        box[3] = obj->posY - 0x2000; /* top */
        box[1] = obj->posX + 0x2000; /* right */
        box[2] = obj->posY + 0x2000; /* bottom */
        if (point_in_box(box, partner, 0x7FFF, 0) != 0)
        {
            goto found;
        }
    }
    *out = setup_random_offset_state;
    return;
found:
    *out = partner_seek_countdown_then_state;
    obj->animSpeed = 0x7F;
    obj->ai.timer = 120;
    ((struct Flags1D6 *)&obj->ai.flags.byte)->bit0 = 0;
    ((struct Flags1D6 *)&obj->ai.flags.byte)->bit1 = 1;
}

/* If the active partner stands inside the enemy's zone (its box, in 16 px tiles, tested at each tile's
 * centre), the enemy switches to tile_step_probe and flags1D6 is set to bit 1 (bit 0 cleared). */
void probe_zone_point(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    s16 *cells = (s16 *)obj->ai.sensor;
    struct ZoneLocals loc;
    struct FieldObj *partner;
    s16 *bounds;

    if (find_active_entry(ctx, &loc.idx) != 0)
    {
        partner = *(struct FieldObj **)(ctx + 0x28 + (loc.idx << 2));
        bounds = loc.box;
        bounds[0] = *cells * 0x10 + 8;
        cells++;
        bounds[3] = *cells * 0x10 + 8;
        cells++;
        bounds[1] = *cells * 0x10 + 8;
        bounds[2] = cells[1] * 0x10 + 8;
        if (point_in_box(bounds, partner, 0x7FFF, 0) != 0)
        {
            *out = tile_step_probe;
            ((struct Flags1D6 *)&obj->ai.flags.byte)->bit0 = 0;
            ((struct Flags1D6 *)&obj->ai.flags.byte)->bit1 = 1;
        }
    }
}

/* Moves the enemy to its vector position (in tiles, <<8 for pixels) and checks the spot: if no tile or
 * body blocks it, it settles there and turns to face the partner; otherwise it falls back to the next
 * action in its AI block. */
void tile_step_probe(struct Room *ctx, struct FieldObj *body, EnemyFn *nextFn)
{
    struct FieldObj *partner;
    u8 *aiBlock;
    u16 blocked16;
    u8 *tileMap;
    s32 zero;
    s32 height;
    s32 outB;
    s32 outC;
    s32 t;
    s32 qx;
    s32 qy;
    s32 dist;
    s32 x;
    s32 y;
    u8 hit;
    u8 *table;
    u8 subHit;
    struct Sprite *sprite;

    aiBlock = (u8 *)body + 0x58;
    partner = owner_entry(ctx, 0xFF);
    obj_random_orbit_offset(body, (struct FieldObj *)partner);
    zero = 0;
    blocked16 = zero;

    t = (body->ai.vecX << 8) - body->posX;
    if (t < 0)
    {
        t += 3;
    }
    qx = t >> 2;
    t = (body->ai.vecY << 8) - body->posY;
    if (t < 0)
    {
        t += 3;
    }
    qy = t >> 2;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(qx * qx + qy * qy);
    body->ai.moveFrames = dist << 2;
    body->ai.waitTimer = body->ai.params.wander.wait[body->ai.index];

    x = body->ai.vecX << 8;
    body->posX = x;
    y = body->ai.vecY << 8;
    body->posY = y;
    body->posZ = -1;
    body->zOffset = zero;

    tileMap = ctx->map304;
    ((u8 * (*)(u8 *, s32, s32, s32 *, s32 *, s32 *, ByteArg, SlotFlagArg))
         tile_query)(tileMap, x, y, &height, &outB, &outC, (u8)0, (u8)1);
    body->posZ = height;
    hit = probe_body_hit((struct FieldObj *)ctx, body, body->posX, body->posY, height + body->zOffset, 1,
                         &blocked16);
    if (hit == 0)
    {
        table = ((u8 *)body->klass) + 0x68;
        subHit = (*(u8(**)(struct FieldObj *))(table + 4))((struct FieldObj *)((u8 *)body + *(s16 *)table));
        if (subHit == 0)
        {
            if (((*(u8 *)&blocked16 ^ 1) & 1) != 0)
            {
                if ((u8)position_blocked(ctx, body, body->posX, body->posY, body->posZ + body->zOffset) == 0)
                {
                    obj_set_cell_coord((struct FieldObj *)body, 0xC, 0);
                    body->flags.bits.state = 1;
                    sprite = body->sprite;
                    sprite->flags.bits.mode = 1;
                    obj_set_sprite_link((struct FieldObj *)body, 1);
                    obj_settle_on_tiles((struct FieldObj *)body, 1);
                    body->flags.bytes.b217 |= 1;
                    body->flags.bits.unk20E_2 = 1;
                    *nextFn = face_partner;
                    return;
                }
            }
        }
    }
    if (*(u16 *)(aiBlock + 0x17A) != 0)
    {
        *nextFn = tick_store;
    }
    else
    {
        nextFn[0] = nextFn[1];
        ((struct Flags1D6 *)(aiBlock + 0x17E))->bit0 = 1;
        ((struct Flags1D6 *)(aiBlock + 0x17E))->bit1 = 0;
    }
}

/* Once the current animation has ended, turns the enemy towards the active party member
 * (8-way facing in the low 3 bits of unk24), plays the matching 4-way cell and hands over to
 * timed_step_state, running it at once. owner_entry(ctx, 0xFF) is the active party member. */
void face_partner(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    struct Sprite *sprite = obj->sprite;
    EnemyFn next;

    if (sprite->flags.bits.animDone)
    {
        struct Behavior *ai = (struct Behavior *)((u8 *)obj + 0x58);
        struct FieldObj *partner = owner_entry(ctx, 0xFF);
        s32 dx = partner->posX - obj->posX;
        s32 dy = partner->posY - obj->posY;
        u32 facing;
        u8 *flags;

        if ((dx | dy) != 0)
        {
            /* round the 16-bit angle to the nearest of 8 directions */
            s32 angle = angle_of_vector16(dx, dy) + 0x1000;

            facing = (angle >> 13) & 7;
        }
        else
        {
            facing = -1;
        }
        flags = &obj->touch.bytes.b24;
        facing &= 7;
        {
            s32 old = *flags;
            s32 value = -8;

            value &= old;
            value |= facing;
            *flags = value;
            obj_set_cell_coord((struct FieldObj *)obj, ((u32)value << 29) >> 30, 0);
        }
        flags = &obj->flags.bytes.b20C;
        {
            s32 bits = *flags;

            bits |= 0x20;
            bits |= 0x40;
            bits |= 0x80;
            *flags = bits;
        }
        flags = &obj->flags.bytes.b210;
        *flags = *flags | 0x10;
        sprite->flags.bits.mode = 1;
        sprite->flags.bits.animDone = 0;
        ai->timer = 0;
        next = timed_step_state;
        *out = next;
        next(ctx, obj, out);
    }
}

/*
 * Enemy wind-up/hold state. While the wind-up animation plays, unk274 is set from the
 * sprite's progress (unk2C). Once it ends (sprite flag 8), the hold animation (cell + 4)
 * loops for a random time picked from the four u16 at Enemy+0x136; when that runs out
 * (or the pick is 0), the closing animation (cell + 8) plays once and finish_state takes over.
 */
void timed_step_state(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    struct Sprite *sprite = obj->sprite;
    u16 *holdTimer = &obj->ai.timer;
    EnemyFn next;
    s32 pick;
    s32 pickOffset;
    s32 timeLeft;
    u8 *holdTimes;

    timeLeft = *holdTimer;
    if (timeLeft == 0)
    {
        if (sprite->flags.bits.animDone)
        {
            obj_set_cell_coord((struct FieldObj *)obj, (((u32)obj->touch.bytes.b24 << 29) >> 30) + 4, 0);
            pick = rand_below(4, mt19937_next());
            pickOffset = pick << 1;
            holdTimes = (u8 *)obj + 0x136;
            *holdTimer = *(u16 *)(holdTimes + pickOffset);
            sprite->flags.bits.animDone = 0;
            if (*holdTimer != 0)
            {
                sprite->flags.bits.mode = 0;
                return;
            }
        }
        else
        {
            if (sprite->animTime > 0x7F)
            {
                obj->boxHeight = 0x14;
            }
            else if (sprite->animTime > 0x3F)
            {
                obj->boxHeight = 0xC;
            }
            return;
        }
    }
    else
    {
        s32 left = timeLeft - 1;

        *holdTimer = left;
        if ((left << 16) != 0)
        {
            return;
        }
    }
    obj_set_cell_coord((struct FieldObj *)obj, (((u32)obj->touch.bytes.b24 << 29) >> 30) + 8, 0);
    sprite->flags.bits.mode = 1;
    sprite->flags.bits.animDone = 0;
    next = finish_state;
    *out = next;
    next(ctx, obj, out);
}

/*
 * Closing part of timed_step_state's wind-up/hold/close move: while the closing animation
 * plays, unk274 follows the sprite's progress (0xC past 0x40; past 0x80 it is 4 and the move's
 * flags are cleared). Once the animation ends (sprite flag 8) the sprite is unlinked, and the
 * enemy either goes to tick_store (unk1D2 set) or returns to the state saved in state[1].
 */
void finish_state(void *ctx, struct FieldObj *enemy, EnemyFn *state)
{
    struct Sprite *sprite = enemy->sprite;

    if (sprite->flags.bits.animDone)
    {
        sprite->flags.bits.mode = 1;
        enemy->flags.bits.unk20E_2 = 0;
        obj_set_sprite_link((struct FieldObj *)enemy, 0);
        if (enemy->ai.waitTimer != 0)
        {
            *state = tick_store;
        }
        else
        {
            state[0] = state[1];
            enemy->ai.thread.flags &= 0xFBFF;
            ((struct Flags1D6 *)&enemy->ai.flags.byte)->bit0 = 1;
            ((struct Flags1D6 *)&enemy->ai.flags.byte)->bit1 = 0;
        }
    }
    else if (sprite->animTime > 0x7F)
    {
        ((struct Flags20C *)&enemy->flags.bytes.b20C)->bit5 = 0;
        ((struct Flags20C *)&enemy->flags.bytes.b20C)->bit6 = 0;
        ((struct Flags20C *)&enemy->flags.bytes.b20C)->bit7 = 0;
        enemy->flags.bits.savedSolidToBros = 0;
        enemy->boxHeight = 4;
    }
    else if (sprite->animTime > 0x3F)
    {
        enemy->boxHeight = 0xC;
    }
}

/* Resets an enemy's move flags before a new move: clears the flags in unk33E, unk20D and unk20C, sets
 * the flag in unk210, sets the move state unk274 to 4, drops the sprite link, then enters state c188. */
void reset_move_state(void *ctx, struct FieldObj *obj)
{
    ((struct Flags33E *)&obj->u.enemy.flags.bytes.b33E)->bit4 = 0;
    obj->flags.bits.unk20D_2 = 0;
    obj->flags.bits.unk210_5 = 1;
    ((struct Flags20C *)&obj->flags.bytes.b20C)->bit5 = 0;
    ((struct Flags20C *)&obj->flags.bytes.b20C)->bit6 = 0;
    ((struct Flags20C *)&obj->flags.bytes.b20C)->bit7 = 0;
    obj->boxHeight = 4;
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    enter_state_c188(ctx, obj);
}

/* Counts the seek countdown (holdTimer, unk1D4) down one frame. When it runs out, sets unk239 to
   0x7F and moves the enemy on to partner_seek_after_countdown. */
void partner_seek_countdown_then_state(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    s32 timer = obj->ai.timer - 1;

    obj->ai.timer = timer;
    if ((timer << 16) == 0)
    {
        obj->animSpeed = 0x7F;
        *out = partner_seek_after_countdown;
    }
}

/* Sets flag 0x40 in the enemy's unk2B6 byte, then switches the enemy into its hop phase. */
void set_flag_0x40_then_call(void *ctx, struct FieldObj *ent)
{
    s32 flags = ent->move.bytes.b2B6;
    ent->move.bytes.b2B6 = 0x40 | flags;
    enter_hop_phase(ctx, ent);
}

/* Enters the run state: loads record 0's fields (scaled) and part offsets 9, points the enemy's state at
 * run_state_handler with probe_zone_point as its zone probes, then runs the state once right away. */
void enter_state_c188(void *ctx, struct FieldObj *obj)
{
    EnemyFn handler;

    load_record_fields_scaled(obj, 0);
    load_part_offsets(obj, 9);
    obj->ai.state = run_state_handler;
    obj->ai.handler[0] = probe_zone_point;
    obj->ai.handler[1] = probe_zone_point;
    obj->ai.nextHandler = probe_zone_point;
    handler = run_state_handler;
    handler(ctx, obj);
}

/* Seek state entered when the countdown ends: drops the enemy 0x40 units (posY) once. */
void partner_seek_after_countdown(void *ctx, struct FieldObj *obj)
{
    obj->posY -= 0x40;
}

/* Switches an enemy into its hop phase: loads the hop record (0xB) and its hit box, makes obj_state_run_hop_phase its
 * per-frame state, starts both of its random-offset slots at setup_random_offset_state, and runs the phase once. */
void enter_hop_phase(void *ctx, struct FieldObj *ent)
{
    EnemyFn run;

    load_record_fields_scaled(ent, 0);
    load_hop_entry(ent, 0xB);
    load_hit_box_words(ent, 0);
    ent->ai.state = obj_state_run_hop_phase;
    ent->ai.handler[0] = setup_random_offset_state;
    ent->ai.handler[1] = setup_random_offset_state;
    ent->flags.bits.state = 4;
    run = obj_state_run_hop_phase;
    run(ctx, ent);
}

/* Move state: picks a random animation speed, then has collide_react step the enemy a random
 * distance at a random speed near the active partner (or the default one), along an axis the
 * partner's box leaves free. Next: step_with_box_check. */
void random_collide(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    struct EnemyMoveTable *moves;
    u8 activeIdx;
    s32 pick;
    s32 distPick;
    u16 speed;
    u16 dist;
    u8 index;

    moves = (struct EnemyMoveTable *)((u8 *)ent + 0x100);
    pick = rand_below(4, mt19937_next());
    ent->sprite->animSpeed = (moves->words + pick)[MOVE_ANIM_SPEED];
    ent->flags.bits.state = 4;
    ent->sprite->flags.bits.mode = 0;
    pick = rand_below(4, mt19937_next());
    speed = (moves->words + pick)[MOVE_SPEED];
    distPick = rand_below(2, mt19937_next());
    dist = (moves->words + distPick)[MOVE_DIST];
    if (find_active_entry(owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = ((u32)owner->flags208 << 30) >> 31;
    }
    collide_react((u32)owner, ent, *(owner->entries + index), dist, speed, (s8)moves->chanceX,
                  (s8)moves->chanceY, 0x22, 0);
    *out = step_with_box_check;
}

/* Move state after random_collide: steps the enemy along its move. Every Record.unk1A frames it looks
 * for the active partner in its sight box (and, when the enemy has a second box, in that one too) and
 * goes to load_record_state if it finds one. When the move ends it waits a random MOVE_WAIT_TIME in
 * tick_store, then moves again with random_collide. */
void step_with_box_check(void *ctx, struct FieldObj *ent, EnemyFn *out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    u16 *moves = ent->ai.params.wander.speed;
    struct Record *rec = (struct Record *)ent->ai.rec;
    struct FieldObj *partner;
    s16 box[8];
    u16 checkInterval;
    u16 waitTime;

    if (ent->ai.timer == 0)
    {
        if (find_partner_in_box(ctx, ent, (struct FieldObj **)&partner))
        {
            if (((u16 *)((s16 *)ent->ai.sensor))[4] == 0)
            {
                out[0] = load_record_state;
                return;
            }
            obj_box_to_stack(box, ent, 0x12, 10);
            if (point_in_box(box, partner, 0x7FFF, 0))
            {
                out[0] = load_record_state;
                return;
            }
        }
        checkInterval = rec->unk1A;
        ai->timer = checkInterval;
    }
    else
    {
        ent->ai.timer = ent->ai.timer - 1;
    }
    if (step_pos_xy(ent) == 0)
    {
        s32 pick = rand_below(4, mt19937_next());
        waitTime = moves[pick + MOVE_WAIT_TIME];
        ai->timerB = waitTime;
        out[0] = tick_store;
        out[3] = random_collide;
    }
}

/* Enters the record-driven wait state of an enemy: picks one of the record's four entries at
 * random as the enemy's index, sets the sprite's animation from that entry (record byte 0x22 +
 * index), loads animation 3 on the sprite and steps it once. The next state waits for the
 * sprite's flag before loading the record. */
void load_record_state(u8 *owner, struct FieldObj *ent, EnemyFn *out)
{
    struct Record *rec = (struct Record *)ent->ai.rec;

    ent->ai.index = rand_below(4, mt19937_next());
    ent->sprite->animSpeed = ((u8 *)rec)[ent->ai.index + 0x22];
    ent->flags.bits.state = 1;
    ent->sprite->flags.bits.mode = 1;
    obj_load_record(ent->sprite, 3, 0, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    ent->sprite->flags.bits.mode = 1;
    out[0] = enemy_wait_sprite_flag_then_load;
}

/* Starts a hover enemy's wait: plays sprite record 4 at this variant's step, sets the wait timer
 * from the record, and makes tick_store the handler that counts the wait down, with
 * enemy_dash_to_owner_target after it. */
void load_record_state_b(u8 *owner, struct FieldObj *ent, EnemyFn *out)
{
    struct Record *rec = (struct Record *)ent->ai.rec;

    ent->sprite->animSpeed = ((u8 *)rec)[ent->ai.index + 0x22];
    ent->flags.bits.state = 1;
    ent->sprite->flags.bits.mode = 0;
    obj_load_record(ent->sprite, 4, 0, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    ent->ai.waitTimer = ((s8 *)rec)[ent->ai.index + 0x26];
    out[0] = tick_store;
    out[3] = enemy_dash_to_owner_target;
}

// Heads back to where the current move started (ai->homeX/homeY): sets the 256-step heading
// and the 4-way facing cell toward it, the animation speed (record byte table at +0x36) and
// the move speed (record u16 table at +0x3A) of the move's variant, and starts the move.
// Next step: enemy_box_point_then_collide.
void aim_and_start_move(void *ctx, struct FieldObj *obj, EnemyFn *out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)obj + 0x58);
    u8 *rec = (u8 *)((struct Record *)obj->ai.rec);
    s32 dx = obj->homeX - obj->posX;
    s32 dy = obj->homeY - obj->posY;
    u32 heading;
    s32 toHomeX;
    s32 toHomeY;
    s32 dir8;
    s32 cell;
    u32 speed;
    s32 (*divFn)(s32, s32);
    u8 zero = 0;

    if ((dx | dy) != 0)
    {
        u32 angle = angle_of_vector16(dx, dy);

        heading = (angle + 0x10) >> 8;
    }
    else
    {
        heading = 0xFF;
    }
    obj->heading = heading;
    obj->sprite->animSpeed = (rec + 0x36)[ai->index];
    obj->flags.bits.state = 4;
    obj->sprite->flags.bits.mode = 0;
    divFn = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    toHomeX = ai->homeX - obj->posX;
    toHomeY = ai->homeY - obj->posY;
    if ((toHomeX | toHomeY) != 0)
    {
        // nearest of 8 directions
        s32 angle = angle_of_vector16(toHomeX, toHomeY) + 0x1000;

        dir8 = angle >> 13;
        dir8 &= 7;
    }
    else
    {
        dir8 = -1;
    }
    cell = divFn(dir8, 2);
    obj_set_cell_coord((struct FieldObj *)obj, cell, 0);
    speed = ((u16 *)(rec + 0x3A))[ai->index];
    start_move_to(obj, ai->homeX, ai->homeY, speed, zero);
    *out = enemy_box_point_then_collide;
}

/* Enemy entry state for hovering hoppers: sets flag bit 4 of unk33E, reloads the record fields and
 * starts the hover bob at the current height (phase 0, bob speed Record.unk23). Parameter word 5
 * of the enemy's box data picks the mode: 1 stands on the ground (run_state_handler with
 * enemy_land_reload_sprite), anything else hovers and hops (enemy_hop_state_runner with
 * enemy_hop_start_kick). */
void init_state_from_box(void *ctx, struct FieldObj *obj)
{
    struct Record *rec = (struct Record *)obj->ai.rec;
    s16 *params = (s16 *)obj->ai.sensor;
    u8 *flags;

    flags = &obj->u.enemy.flags.bytes.b33E;
    *flags = *flags | 0x10;
    reset_record_fields(obj);
    /* hover base: ground z plus the current height above it */
    obj->pivotZ = obj->posZ + obj->zOffset;
    obj->arcPos = 0;
    obj->arcStep = rec->unk23;
    obj->ai.timer = 0;
    if (((u16 *)params)[5] == 1)
    {
        obj->ai.state = run_state_handler;
        obj->ai.handler[0] = enemy_land_reload_sprite;
    }
    else
    {
        obj->ai.state = enemy_hop_state_runner;
        obj->ai.handler[0] = enemy_hop_start_kick;
    }
}

/* Enemy main state for hovering hoppers: runs the current sub-state, then (unless it is falling,
   jumping or landing) bobs the enemy: its height above the ground is the hover base plus
   amplitude * sin(phase) / 64, the phase advancing with the sprite's animation speed, and the hover
   base drifts towards Record.unk24 * 16 px above posZ by Record.unk26 per frame. */
void enemy_hop_state_runner(u8 *owner, struct FieldObj *ent)
{
    struct Record *rec = (struct Record *)ent->ai.rec;
    EnemyFn *subState = ent->ai.handler;
    EnemyFn current;
    u8 amplitude;
    s32 *hoverZ;
    s32 baseHeight;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;
    s8 animSpeed;
    u16 height;
    u16 rate;
    s32 targetHeight;

    (*subState)(owner, ent, subState);
    current = *subState;
    if (current == enemy_hop_prepare_fall || current == enemy_hop_fall_then_next ||
        current == enemy_hop_jump_to_partner || current == enemy_xyz_step_done ||
        current == enemy_hop_land_on_partner || current == enemy_hop_land_next ||
        current == enemy_hop_fall_to_tile || current == enemy_after_fall_check_box)
    {
        return;
    }
    amplitude = rec->unk22;
    hoverZ = &ent->pivotZ;
    baseHeight = *hoverZ - ent->posZ;
    bob = gSineTable[((u32)ent->arcPos) & 0xFF] / 0x40;
    ent->zOffset = baseHeight + amplitude * bob;
    bobSpeed = ent->arcStep;
    animSpeed = ent->sprite->animSpeed;
    phaseStep = animSpeed * bobSpeed + 8;
    ent->arcPos = ((phaseStep / 0x10) + ((u32)ent->arcPos)) & 0xFF;
    height = rec->unk24;
    rate = rec->unk26;
    targetHeight = height << 12;
    if (*hoverZ - ent->posZ > targetHeight)
    {
        *hoverZ -= rate;
        if (*hoverZ - ent->posZ <= targetHeight)
            *hoverZ = ent->posZ + targetHeight;
    }
    else if (*hoverZ - ent->posZ < targetHeight)
    {
        *hoverZ += rate;
        if (*hoverZ - ent->posZ >= targetHeight)
            *hoverZ = ent->posZ + targetHeight;
    }
}

/* Hop state: starts a random step near the active partner (or the default one). Picks a
 * random animation speed, sets the sprite cell for the enemy's facing sector, then has
 * collide_react step it a random distance at a random speed along an axis the partner's
 * box leaves free. Next: enemy_hop_wait_partner. */
void enemy_hop_start_kick(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    struct EnemyMoveTable *moves;
    s32 pick;
    u16 speed;
    u16 dist;
    u8 activeIdx;
    u8 index;
    struct FieldObj *partner;

    moves = (struct EnemyMoveTable *)((u8 *)ent + 0x100);
    pick = rand_below(4, mt19937_next());
    ent->sprite->animSpeed = (moves->words + pick)[MOVE_ANIM_SPEED];
    ent->flags.bits.state = 4;
    ent->sprite->flags.bits.mode = 0;
    ent->flags.bits.state = 4;
    obj_set_cell_coord((struct FieldObj *)ent,
                       gFrameAttrTable[(((u32)ent->flags.bytes.b216 << 28) >> 30) * 0x10 +
                                       (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8],
                       0);
    if (find_active_entry(owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = *(owner->entries + index);
    pick = rand_below(4, mt19937_next());
    speed = (moves->words + pick)[MOVE_SPEED];
    pick = rand_below(2, mt19937_next());
    dist = (moves->words + pick)[MOVE_DIST];
    collide_react((u32)owner, ent, (struct FieldObj *)partner, dist, speed, (s8)moves->chanceX,
                  (s8)moves->chanceY, 0x22, 0);
    *out = enemy_hop_wait_partner;
}

/* Hop enemy waiting between moves. Counts unk1D4 down, reloading it from Record.unk1A
 * when it reaches zero. Once a partner is in sensor range it turns to the jump; when the
 * wait is over it picks one of four pauses for the next move and starts the kick. */
void enemy_hop_wait_partner(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    u16 *pauses = ent->ai.params.wander.speed;
    struct Record *rec = (struct Record *)ent->ai.rec;
    u16 *waitLeft = &ent->ai.timer;
    s32 left = *waitLeft;
    s32 next;

    if (left == 0)
    {
        if (enemy_partner_in_sensor(owner, ent))
        {
            out[0] = enemy_hop_jump_to_partner;
            return;
        }
        next = rec->unk1A;
    }
    else
    {
        next = left - 1;
    }
    *waitLeft = next;
    if (step_pos_xy_c(ent))
    {
        return;
    }
    {
        u32 rnd = mt19937_next();
        s32 pick = rand_below(4, rnd);
        ai->timerB = pauses[pick + 0x14];
    }
    out[0] = tick_store;
    out[3] = enemy_hop_start_kick;
}

// Hop state: jump at the active partner (or the default one). Picks a random variant 0-3
// for the jump height and speed, starts the jump, faces the partner along the longer
// axis, sets the jump cell and animation speed, and remembers where the jump started.
void enemy_hop_jump_to_partner(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    u8 one = 1;
    u16 variant;
    u16 variant2;
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct Record *rec = (struct Record *)ent->ai.rec;
    u8 activeIdx;
    u32 partnerIdx;
    struct FieldObj *partner;
    s32 partnerTop;
    s32 entTop;
    s32 jumpHeight;
    s32 jumpDz;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    struct Sprite *sprite;
    u8 cell;
    u16 speed;

    if (find_active_entry(owner, &activeIdx) != 0)
    {
        partnerIdx = activeIdx;
    }
    else
    {
        partnerIdx = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = *(owner->entries + partnerIdx);

    ai->index = rand_below(4, mt19937_next());
    variant = ai->index;
    jumpHeight = *((u8 *)ai->anim158 + (variant + 0x34));

    // Jump high enough to clear the partner's top (posZ + unk18 is the height above ground).
    partnerTop = partner->posZ + partner->zOffset;
    entTop = ent->posZ + ent->zOffset;
    if (entTop > partnerTop)
    {
        jumpDz = jumpHeight << 12;
    }
    else
    {
        jumpDz = partnerTop + (jumpHeight << 12) - entTop;
    }

    variant2 = ai->index;
    speed = *(u16 *)((u8 *)ai->anim158 + (variant2 * 2) + 0x2C);
    start_move_to_3d(ent, 0, 0, jumpDz, speed, one);

    dx = partner->posX - ent->posX;
    absDx = dx;
    if (dx < 0)
    {
        absDx = -dx;
    }
    dy = partner->posY - ent->posY;
    absDy = dy;
    if (dy < 0)
    {
        absDy = -dy;
    }

    // Facing (low 3 bits of unk24): 0 = -y, 2 = +x, 4 = +y, 6 = -x.
    if (absDx > absDy)
    {
        if (dx >= 0)
        {
            ((struct Flags12b *)&ent->touch.bytes.b24)->low3 = 2;
        }
        else
        {
            ((struct Flags12b *)&ent->touch.bytes.b24)->low3 = 6;
        }
    }
    else if (dy >= 0)
    {
        ((struct Flags12b *)&ent->touch.bytes.b24)->low3 = 4;
    }
    else
    {
        ((struct Flags12b *)&ent->touch.bytes.b24)->low3 = 0;
    }

    ent->flags.bits.state = 1;
    cell = gFrameAttrTable[(((u32)ent->flags.bytes.b216 << 28) >> 30) * 0x10 +
                           (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);

    sprite = ent->sprite;
    sprite->animSpeed = *((u8 *)rec + 0x28 + ai->index);

    ai->homeX = ent->posX;
    ai->homeY = ent->posY;
    ai->homeZ = ent->posZ;
    ai->homeDZ = ent->zOffset;
    *out = enemy_xyz_step_done;
}

struct DirBits
{
    u8 dir : 3;
    u8 rest : 5;
};

/* Enemy's timers seen from ent + 0x58, as some of the original's functions address them. */
struct Enemy58
{
    u8 filler0[0x158];
    u8 *moveTable;  /* Enemy+0xB0: u16 speeds, one per index, at +0x3C */
    u8 filler15C[0x178 - 0x15C];
    u16 index;  /* Enemy.index */
    u16 timerB; /* Enemy.timerB */
    u16 timer;  /* Enemy.timer */
    u8 filler17E[0x18C - 0x17E];
    s32 hopStartZ;  /* Enemy+0xE4 */
    s32 hopStartDz; /* Enemy+0xE8 */
};

/* The party member an enemy goes for: the active one, or the one flags208 bit 1 selects. */
static inline struct FieldObj *enemy_target_partner(struct Room *owner)
{
    u8 found;

    if (find_active_entry(owner, &found) != 0)
        return ((struct FieldObj *)*(owner->entries + found));
    return ((struct FieldObj *)*(owner->entries + (((u32)owner->flags208 << 30) >> 31)));
}

/* Starts a hop from ent toward the partner it goes for: it aims 16 frames ahead of the partner's
   velocity, lands at the partner's height and turns ent to face the target. If ent is already level
   with or past the partner (by height, or by the side it faces), it falls to the tile instead. */
void enemy_hop_land_on_partner(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    struct Enemy58 *hop = (struct Enemy58 *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)((struct Record *)ent->ai.rec);
    struct FieldObj *partner;
    s32 (*div)(s32, s32);
    u16 speed;
    u8 flag;

    flag = 0;
    partner = enemy_target_partner(owner);
    hop->hopStartZ = ent->posZ;
    hop->hopStartDz = ent->zOffset;
    if (ent->posZ + ent->zOffset <= partner->posZ + partner->zOffset)
    {
        *out = enemy_hop_fall_to_tile;
        return;
    }
    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    switch (div(((u32)ent->touch.bytes.b24 << 29) >> 29, 2))
    {
    case 0:
        if (ent->posY <= partner->posY)
        {
            *out = enemy_hop_fall_to_tile;
            return;
        }
        break;
    case 1:
        if (ent->posX >= partner->posX)
        {
            *out = enemy_hop_fall_to_tile;
            return;
        }
        break;
    case 2:
        if (ent->posY >= partner->posY)
        {
            *out = enemy_hop_fall_to_tile;
            return;
        }
        break;
    case 3:
        if (ent->posX <= partner->posX)
        {
            *out = enemy_hop_fall_to_tile;
            return;
        }
        break;
    }
    speed = *(u16 *)(hop->index * 2 + hop->moveTable + 0x3C);
    {
        s32 tx = partner->posX + partner->speedX * 16;
        s32 ty = partner->posY + partner->speedY * 16;
        s32 dx;
        s32 dy;
        s32 adx;
        s32 ady;

        start_move_to(ent, tx, ty, speed, flag);
        ent->speedX /= 2;
        ent->speedY /= 2;
        start_z_move(ent, partner->posZ + partner->zOffset, speed, 0, hop->hopStartZ + hop->hopStartDz);
        dx = tx - ent->posX;
        adx = dx < 0 ? -dx : dx;
        dy = ty - ent->posY;
        ady = dy < 0 ? -dy : dy;
        if (adx > ady)
        {
            if (dx >= 0)
                ((struct DirBits *)&ent->touch.bytes.b24)->dir = 2;
            else
                ((struct DirBits *)&ent->touch.bytes.b24)->dir = 6;
        }
        else
        {
            if (dy >= 0)
                ((struct DirBits *)&ent->touch.bytes.b24)->dir = 4;
            else
                ((struct DirBits *)&ent->touch.bytes.b24)->dir = 0;
        }
    }
    obj_set_cell_coord((struct FieldObj *)ent, ((u32)ent->touch.bytes.b24 << 29) >> 30, 0);
    ent->sprite->animSpeed = rec[hop->index + 0x38];
    *out = enemy_hop_land_next;
}

void enemy_hop_land_next(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    s32 h0;
    s32 h1;
    s32 h2;
    u8 *tile;
    u32 dir;

    if (z_approach(ent) == 0)
    {
        ent->arcPos = 0;
        ent->pivotZ = ent->posZ + ent->zOffset;
        *out = enemy_hop_fall_to_tile;
        return;
    }
    ent->posX += ent->speedX;
    ent->posY += ent->speedY;
    dir = ((u32)ent->touch.bytes.b24 << 29) >> 29;
    switch (dir)
    {
    case 0:
    {
        struct VtSlot *entry = (struct VtSlot *)(((u8 *)ent->klass) + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 1) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posX, 0x1000);
            s32 y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posY, 0x1000);

            y--;
            tile = obj_probe_tile_heights((struct FieldObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->posY > 0x274FF)
                    return;
                if (ent->posX <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->room == 0x83)
        {
            if ((u8)enemy_edge_limit_check((u32)owner, ent, h0, h1, h2) == 0)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->posX <= 0x8000)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->posZ + ent->zOffset <= 0x2000)
                break;
            if (ent->posY > 0x26BFF && ent->posZ + ent->zOffset <= 0x2000)
                break;
            if (ent->posX > 0x19BFF && ent->posZ + ent->zOffset <= 0x3000)
                break;
        }
        else if (owner->room == 0x157 || owner->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->zOffset <= 0x800)
                break;
            if (owner->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->room == 0x165 || owner->room == 0x170 || owner->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    }
    case 2:
    {
        struct VtSlot *entry = (struct VtSlot *)(((u8 *)ent->klass) + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 2) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posX, 0x1000);
            s32 y;

            x++;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posY, 0x1000);
            tile = obj_probe_tile_heights((struct FieldObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->room == 0x7A && ent->posX > 0x2C3FF)
            return;
        if (owner->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->posY > 0x274FF)
                    return;
                if (ent->posX <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->room == 0x83)
        {
            if (ent->posX > 0x19BFF && ent->posZ + ent->zOffset <= 0x3000)
                break;
        }
        else if (owner->room == 0x157 || owner->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->zOffset <= 0x800)
                break;
            if (owner->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->room == 0x165 || owner->room == 0x170 || owner->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    }
    case 4:
    {
        struct VtSlot *entry = (struct VtSlot *)(((u8 *)ent->klass) + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 4) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posX, 0x1000);
            s32 y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posY, 0x1000);

            y++;
            tile = obj_probe_tile_heights((struct FieldObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->posY > 0x274FF)
                    return;
                if (ent->posX <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->room == 0x83)
        {
            if ((u8)enemy_edge_limit_check((u32)owner, ent, h0, h1, h2) == 0)
                return;
            if (ent->posY > 0x26BFF && ent->posZ + ent->zOffset <= 0x2000)
                break;
            if (ent->posX > 0x19BFF && ent->posZ + ent->zOffset <= 0x3000)
                break;
        }
        else if (owner->room == 0x157 || owner->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->zOffset <= 0x800)
                break;
            if (owner->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->room == 0x165 || owner->room == 0x170 || owner->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posX, 0x1000);
            s32 y;

            x--;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posY, 0x1000);
            y++;
            obj_probe_tile_heights((struct FieldObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posX, 0x1000);
            s32 y;

            x++;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posY, 0x1000);
            y++;
            obj_probe_tile_heights((struct FieldObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        break;
    }
    case 6:
    {
        struct VtSlot *entry = (struct VtSlot *)(((u8 *)ent->klass) + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 8) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posX, 0x1000);
            s32 y;

            x--;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posY, 0x1000);
            tile = obj_probe_tile_heights((struct FieldObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->posY > 0x274FF)
                    return;
                if (ent->posX <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->room == 0x83)
        {
            if ((u8)enemy_edge_limit_check((u32)owner, ent, h0, h1, h2) == 0)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->posX <= 0x5000)
                    break;
                if (ent->posY > 0x26BFF && ent->posZ + ent->zOffset <= 0x2000)
                    break;
                if (ent->posX > 0x19BFF && ent->posZ + ent->zOffset <= 0x3000)
                    break;
            }
        }
        else if (owner->room == 0x157 || owner->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->zOffset <= 0x800)
                break;
            if (owner->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->room == 0x165 || owner->room == 0x170 || owner->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    }
    default:
        return;
    }
    out[0] = enemy_hop_prepare_fall;
    out[1] = enemy_hop_fall_to_tile;
}

// Starts the enemy's fall after a hop: movement mode 1 with its falling cell (the movement cell
// + 4), the falling flag (0x33E bit 3), the record's sprite value for its index (rec + 0x44), a
// fall time picked at random from the record's 4 (rec + 0x48), the record's starting fall speed
// (rec + 0x4C) and acceleration (rec + 0x54); then falls in enemy_hop_fall_then_next.
void enemy_hop_prepare_fall(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    u8 *rec;
    struct Sprite *sprite;
    u32 cell;
    s32 pick;

    rec = (u8 *)((struct Record *)ent->ai.rec);
    ent->flags.bits.state = 1;
    cell = gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                           (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
           4;
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    ((struct Bit3 *)&ent->u.enemy.flags.bytes.b33E)->bit3 = 1;
    sprite = ent->sprite;
    sprite->animSpeed = rec[ent->ai.index + 0x44];
    pick = rand_below(4, mt19937_next());
    ent->ai.waitTimer = ((u8 *)((struct Record *)ent->ai.rec))[pick + 0x48];
    ent->moveStepZ = ((struct Record *)ent->ai.rec)->unk4C;
    ent->gravity = ((struct Record *)ent->ai.rec)->unk54;
    *out = enemy_hop_fall_then_next;
}

// Starts the enemy moving straight up or down to 0x3000 above the floor of the tile it is on (the
// tile's upper floor when it has one), at one of the record's 4 speeds (rec + 0x58, picked at
// random), with movement mode 4 and its movement cell; then goes on to enemy_after_fall_check_box.
void enemy_hop_fall_to_tile(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    u8 zero = 0;
    s32 floorH;
    s32 layerTop;
    s32 upperFloorH;
    s32 pick;
    u16 speed;
    u32 cell;

    obj_probe_tile_heights((struct FieldObj *)ent, ent->posX / 0x1000, ent->posY / 0x1000, &floorH, &layerTop,
                           &upperFloorH);
    if (upperFloorH != -1)
    {
        floorH = upperFloorH;
    }
    pick = rand_below(4, mt19937_next());
    speed = ((u16 *)((u8 *)((struct Record *)ent->ai.rec) + 0x58))[pick];
    start_move_to_3d(ent, ent->posX, ent->posY, floorH + 0x3000, speed, zero);
    ent->flags.bits.state = 4;
    cell = gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                           (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    *out = enemy_after_fall_check_box;
}

// Turns the enemy toward its home (0xFF when it is already there) and starts moving it home at
// one of the record's 4 speeds (rec + 0x64, picked at random), with movement mode 4, its
// movement cell and the record's sprite value for its index; then waits in enemy_wait_after_step_c.
void enemy_hop_return_home(u32 r0, struct FieldObj *ent, EnemyFn *out)
{
    // rec, index and homeX/homeY read through ent + 0x58, as the original does.
    u8 *base58 = (u8 *)ent + 0x58;
    u8 *rec;
    s32 dx;
    s32 dy;
    u32 facing;
    s32 pick;
    u16 speed;
    u8 zero;
    u32 cell;

    rec = (u8 *)((struct Record *)ent->ai.rec);
    dx = ent->homeX - ent->posX;
    dy = ent->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        facing = ((u32)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        facing = 0xFF;
    }
    zero = 0;
    ent->heading = facing;
    pick = rand_below(4, mt19937_next());
    speed = ((u16 *)(*(u8 **)(base58 + 0x158) + 0x64))[pick];
    start_move_to(ent, *(s32 *)(base58 + 0x184), *(s32 *)(base58 + 0x188), speed, zero);
    ent->flags.bits.state = 4;
    cell = gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                           (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    ent->sprite->animSpeed = rec[*(u16 *)(base58 + 0x178) + 0x60];
    *out = enemy_wait_after_step_c;
}

/*
 * Returns 1 when the enemy's sensor box overlaps its active partner, unless the
 * enemy's sensor[4] flag is set and the partner lies in its inner box (0x12).
 * Returns 0 when there is no active partner.
 */
u8 enemy_partner_in_sensor(struct Room *owner, struct FieldObj *ent)
{
    u8 partnerIndex;
    s16 sensorBox[8];
    struct FieldObj *partner;

    if (find_active_entry(owner, &partnerIndex) == 0)
    {
        return 0;
    }
    partner = *(owner->entries + partnerIndex);
    if (((u16 *)((s16 *)ent->ai.sensor))[4] != 0)
    {
        obj_box_to_stack(sensorBox, ent, 0x12, 0);
        if (point_in_box(sensorBox, (struct FieldObj *)partner, 0x7FFF, 0) != 0)
        {
            return 0;
        }
    }
    load_box_oriented(sensorBox, ent, 0x11, 0x1C);
    if ((u8)boxes_overlap_oriented(sensorBox, (struct FieldObj *)ent, (struct FieldObj *)partner,
                                   sensorBox[4], sensorBox[5]) != 0)
    {
        return 1;
    }
    return 0;
}

/* Returns 1 if the enemy may land on the floor its probe found, 0 at a ledge or past the
 * left map limit (x <= 0x5000). owner is unused. h0..h2 are the probe heights from
 * obj_probe_tile_heights; 0x7FFFFFFF and -1 mark the sentinel values for "no floor". */
u32 enemy_edge_limit_check(u32 owner, struct FieldObj *ent, s32 h0, s32 h1, s32 h2)
{
    u32 dir = ((u32)ent->touch.bytes.b24 << 29) >> 29;

    switch (dir)
    {
    case 2:
        if (h0 != 0 || h1 != 0 || h2 != 0x7FFFFFFF)
        {
            return 1;
        }
    no_floor:
        return 0;
    case 0:
    case 4:
        goto check_floor;
    case 6:
        if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == h1)
        {
            goto no_floor;
        }
        goto check_floor;
    default:
        return 1;
    }
check_floor:
    if (h0 == 0 && h1 == 0 && h2 == 0x7FFFFFFF)
    {
        goto no_floor;
    }
    if (h0 != 0x2000 || h1 != -1 || h2 != h1)
    {
        return 1;
    }
    if (ent->posX <= 0x5000)
    {
        goto no_floor;
    }
    return 1;
}

// Starts a hop toward the partner: picks the active party member (or, if none is active, the one
// flags208 bit 1 selects), turns the enemy's cell to the quarter of the 8-way direction toward it,
// sets the rise target to the record's hop height (rec + 0x24, whole units) above the current
// height, and hands over to enemy_fall_step with movement mode 1.
void enemy_hop_face_partner(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    u8 *rec = (u8 *)((struct Record *)ent->ai.rec);
    u8 activeIdx;
    struct FieldObj *partner;
    s32 (*divide)(s32, s32);
    s32 dx;
    s32 dy;
    s32 dir8;

    // The party slots are indexed by byte offset, as the original does.
    if (find_active_entry(owner, &activeIdx) != 0)
        partner = *(owner->entries + activeIdx);
    else
        partner = *(owner->entries + (((u32)owner->flags208 << 30) >> 31));
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    if (dx | dy)
        dir8 = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    else
        dir8 = -1;
    obj_set_cell_coord((struct FieldObj *)ent, (u8)divide(dir8, 2), 0);
    ent->moveDestZ = ent->posZ + ent->zOffset + (*(u16 *)(rec + 0x24) << 12);
    ent->sprite->animSpeed = 0x10;
    ent->flags.bits.state = 1;
    *out = enemy_fall_step;
}

// Sets an enemy up to jump off its sibling, the party member its sensor names (signed byte 0xA:
// an offset from the enemy's own party index). It clears 0x33E bit 4 and unlinks its sprite. With
// the sibling inactive the enemy is switched off too; otherwise it sets 0x20F bit 2, clears 0x20D
// bit 2 and waits (enemy_sibling_noop_state) to run its jump in enemy_run_move.
void enemy_group_sibling_setup(struct Room *owner, struct FieldObj *ent)
{
    struct FieldObj *sibling;
    u16 *sensor;
    u32 selfIdx;
    s32 siblingOffset;

    ((struct Bit4 *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 0;
    sensor = ((s16 *)ent->ai.sensor);
    selfIdx = ent->index;
    siblingOffset = (s8)((u8 *)sensor)[0xA];
    // owner->party[selfIdx + siblingOffset]
    sibling = *(struct FieldObj **)((siblingOffset << 2) + ((selfIdx << 2) + (u32)owner) + 0x28);
    if ((sibling->flags.bytes.b20C & 1) == 0)
    {
        obj_set_sprite_link((struct FieldObj *)ent, 0);
        obj_set_active((struct FieldObj *)ent, 0);
    }
    else
    {
        ((struct Bit2 *)&ent->flags.bytes.b20F)->bit2 = 1;
        obj_set_sprite_link((struct FieldObj *)ent, 0);
        ent->flags.bits.unk20D_2 = 0;
        ent->ai.state = enemy_sibling_noop_state;
        ent->ai.handler[1] = enemy_run_move;
    }
}

// Run step of an enemy jumping off its sibling. While it still has frames to run, a step that
// would carry it into one of its sensor's blocking boxes (sensor byte 0xB of them) is taken
// back and the run stops. The run also stops on a blocking tile (flag 0x80) at its leading
// corner. It then moves in X/Y and in Z (z_approach); once it has landed, it goes back to
// cell 0 and enemy_kick_after_probe picks what comes next.
void enemy_run_move(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    ByteArg zero = { 0 };
    ByteArg one = { 1 };
    s16 box[8];
    u8 k;
    u16 *sensor;
    s32 tileA;
    s32 tileB;
    s32 tileC;
    s32 nextX;
    s32 nextY;
    s32 (*div)(s32, s32);
    s32 halfWidth;
    s32 cornerDx;
    s32 cornerDy;
    s32 cornerX;
    s32 cornerY;
    u8 *tile;
    u8 stillMoving;
    u16 vxBits;

    sensor = ((s16 *)ent->ai.sensor);
    nextX = ent->posX + ent->speedX;
    nextY = ent->posY + ent->speedY;
    if (ent->moveTime != 0)
    {
        // Box k: [0] left, [1] right, [2] bottom, [3] top, in whole units.
        for (k = 0; k < ((u8 *)sensor)[0xB]; k++)
        {
            obj_box_to_stack(box, ent, 0x22, ((k << 19) + 0xC0000) >> 16);
            if (!(ent->posX >= (box[0] << 8) && ent->posX <= (box[1] << 8) && ent->posY >= (box[3] << 8) &&
                  ent->posY <= (box[2] << 8)))
            {
                if (nextX >= (box[0] << 8) && nextX <= (box[1] << 8) && nextY >= (box[3] << 8) &&
                    nextY <= (box[2] << 8))
                {
                    ent->posX -= ent->speedX;
                    ent->posY -= ent->speedY;
                    ent->moveTime = 0;
                }
            }
        }
    }

    // The corner of the collision box that leads in the direction of motion.
    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    halfWidth = div(ent->boxWidth, 2);
    if (ent->speedX <= 0)
    {
        cornerDx = 0;
        if (ent->speedX < 0)
        {
            cornerDx = -halfWidth;
        }
    }
    else
    {
        cornerDx = halfWidth;
    }
    if (ent->speedY <= 0)
    {
        cornerDy = -ent->boxDepth;
    }
    else
    {
        cornerDy = 0;
    }
    cornerX = ent->posX + ent->speedX + cornerDx;
    cornerY = ent->posY + ent->speedY + cornerDy;
    vxBits = ent->speedX;
    if ((vxBits | *(u16 *)&ent->speedY) != 0)
    {
        tile = (u8 *)tile_query(((u8 *)ent->map), cornerX, cornerY, &tileA, &tileB, &tileC, zero, one);
        if ((*tile & 0x80) != 0)
        {
            ent->speedX = 0;
            ent->speedY = 0;
        }
    }
    step_pos_xy_plain(ent);
    stillMoving = z_approach(ent);
    if (stillMoving == 0)
    {
        ent->flags.bits.unk20D_6 = 1;
        ent->flags.bits.unk20E_2 = 0;
        obj_set_cell_coord((struct FieldObj *)ent, 0, 0);
        enemy_kick_after_probe(owner, ent, out);
    }
}

/* Enemy state after its floor probe: on a blocked tile (bit 7) it only sets the flag in unk1D6
 * and stops. Otherwise it switches to mode 4, picks a partner from the party and a random
 * strength and offset from its kick table (at +0x100), collides with it, and moves on to
 * enemy_run_until_contact. */
void enemy_kick_after_probe(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    u8 partyIdx;
    s32 h0;
    s32 h1;
    s32 h2;
    u8 *tile;
    u8 *table;
    struct FieldObj *partner;
    s32 pick;
    u16 strength;
    u16 offset;

    table = (u8 *)ent + 0x100;
    tile =
        obj_probe_tile_heights((struct FieldObj *)ent, ent->posX / 0x1000, ent->posY / 0x1000, &h0, &h1, &h2);
    if ((*tile & 0x80) != 0)
    {
        ((struct Bit5 *)&ent->ai.flags.byte)->bit5 = 1;
        return;
    }
    ent->flags.bits.state = 4;
    if (find_active_entry(owner, &partyIdx) != 0)
        partner = *(owner->entries + partyIdx);
    else
        partner = *(owner->entries + (((u32)owner->flags208 << 30) >> 31));
    pick = rand_below(4, mt19937_next());
    strength = ((u16 *)table)[pick];
    pick = rand_below(2, mt19937_next());
    offset = ((u16 *)table)[pick + 0x18];
    collide_react((u32)owner, ent, partner, offset, strength, (s8)table[0x40], (s8)table[0x41], 0x22, 0);
    *out = enemy_run_until_contact;
}

/* Runs an enemy forward until it reaches its next move: it bounces off a sensor box it
 * would enter, starts its approach when the partner is in reach, or otherwise counts down
 * its wait timer and picks a random kick timing when its step is blocked. Sets the next
 * state function in out[]. */
void enemy_run_until_contact(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    struct Enemy58 *wait = (struct Enemy58 *)((u8 *)ent + 0x58);
    u8 *timer_table = (u8 *)ent + 0x100;
    u8 *rec = (u8 *)((struct Record *)ent->ai.rec);
    u16 *sensor = (s16 *)ent->ai.sensor;
    s16 box[8];
    u8 probe;
    s32 nextX;
    s32 nextY;
    s32 (*div)(s32, s32);
    s32 halfWidth;
    struct FieldObj *partner;
    s32 pick;

    if (sensor[4] != 0)
    {
        nextX = ent->posX + ent->speedX;
        nextY = ent->posY + ent->speedY;
        div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        halfWidth = div(ent->boxWidth, 2);
        for (probe = 0; probe < ((u8 *)sensor)[0xB]; probe++)
        {
            obj_box_to_stack(box, ent, 0x22, ((probe << 19) + 0xC0000) >> 16);
            if (nextX >= (box[0] << 8) && nextX <= (box[1] << 8) && nextY >= (box[3] << 8) &&
                nextY <= (box[2] << 8))
            {
                ent->posX -= ent->speedX;
                ent->posY -= ent->speedY;
                ent->speedX = -ent->speedX;
                ent->speedY = -ent->speedY;
                *out = enemy_kick_after_probe;
                return;
            }
        }
    }
    partner = enemy_target_partner(owner);
    if (wait->timer == 0)
    {
        load_box_oriented(box, ent, 0x11, 0x1C);
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)partner, box[4],
                                       box[5]) != 0)
        {
            if (sensor[4] != 0 && enemy_sensor_hit(ent, partner) != 0)
            {
                pick = rand_below(4, mt19937_next());
                wait->timerB = ((u16 *)timer_table)[pick + 0x14];
                out[0] = tick_store;
                out[3] = enemy_kick_after_probe;
                return;
            }
            *out = enemy_start_approach;
            return;
        }
        wait->timer = *(u16 *)(rec + 0x1A);
    }
    else
    {
        wait->timer--;
    }
    if (step_pos_xy(ent) == 0)
    {
        pick = rand_below(4, mt19937_next());
        wait->timerB = ((u16 *)timer_table)[pick + 0x14];
        out[0] = tick_store;
        out[3] = enemy_kick_after_probe;
    }
}

// Starts an enemy's approach on its partner: picks one of the record's four rise heights and
// speeds at random and starts the Z move, turns to face the active party member (or the leader
// when none is active), and hands over to enemy_approach_partner.
void enemy_start_approach(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    u8 found;
    u16 choice;
    u8 *rec;
    u32 partnerIdx;
    u8 *entry;
    u16 speed;
    s32 z;
    struct FieldObj *partner;
    s32 dx;
    s32 dy;
    s32 dir;
    s32 cell;

    ((struct Bit4 *)&ent->ai.flags.byte)->bit4 = 0;
    ent->flags.bits.unk20D_6 = 0;
    ((struct Bit2 *)&ent->flags.bytes.b20F)->bit2 = 1;
    ent->ai.index = rand_below(4, mt19937_next());
    choice = ent->ai.index;
    rec = (u8 *)((struct Record *)ent->ai.rec);
    // rec + 0x22: u16 rise heights[4], rec + 0x2A: u16 rise speeds[4].
    entry = (u8 *)((choice * 2) + (u32)rec);
    speed = *(u16 *)(entry + 0x2A);
    z = ent->posZ + ent->zOffset + *(u16 *)(entry + 0x22);
    start_z_move(ent, z, speed, 0, 0);
    if (find_active_entry(owner, &found) != 0)
    {
        partnerIdx = found;
    }
    else
    {
        partnerIdx = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = *(owner->entries + partnerIdx);
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        dir = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
        cell = dir >> 1;
    }
    else
    {
        cell = 0;
    }
    obj_set_cell_coord((struct FieldObj *)ent, cell, 7);
    ent->flags.bits.state = 0;
    *out = enemy_approach_partner;
}

struct HalfBits7
{
    u16 lo : 7;
    u16 mid2 : 2;
    u16 hi : 7;
};

/* The record of a hovering enemy that leads a group (enemy_state_run_move); bobSpeed goes to
 * Actor.hopStep. */
struct HoverRec
{
    u8 bobAmp;        /* amplitude of the hover bob (times sin / 64) */
    u8 bobSpeed;
    u16 hoverHeight;  /* hover height above the ground, in 16 px units */
    u16 hoverSpeed;   /* how fast the hover height is approached, per frame */
};

/* Behavior.flags / Actor.flags1D6: a move started by start_move_to is in progress */
#define ENEMY_AI_MOVING 0x10

struct Byte56
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* Enemy AI step: turn toward the active hero and walk to it at the variant's speed (or, if its
 * sensor already sees the hero, wait a random time and kick); once the walk ends, wait the
 * variant's time before kicking. */
void enemy_approach_partner(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    u16 *table = ent->ai.params.wander.speed;
    struct EnemyRec *rec = (struct EnemyRec *)((struct Record *)ent->ai.rec);
    u8 *sensor = (u8 *)((s16 *)ent->ai.sensor);
    u8 activeIdx;
    u32 index;
    struct FieldObj *partner;
    s32 dx;
    s32 dy;
    u16 hit;
    s32 pick;
    u16 wait;
    u16 speed;

    if ((ent->ai.flags.byte & ENEMY_AI_MOVING) == 0)
    {
        if (z_approach(ent) != 0)
        {
            return;
        }
        if (find_active_entry(owner, &activeIdx) != 0)
        {
            index = activeIdx;
        }
        else
        {
            index = ((u32)owner->flags208 << 30) >> 31;
        }
        partner = *(owner->entries + index);
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        if ((dx | dy) != 0)
        {
            u16 angle = angle_of_vector16(dx, dy);
            ent->heading = (u32)(angle + 0x10) >> 8;
        }
        else
        {
            ent->heading = 0xFF;
        }
        ent->flags.bits.state = 3;
        hit = *(u16 *)(sensor + 8);
        if (hit != 0)
        {
            ent->flags.bits.unk20D_6 = 1;
            hit = enemy_sensor_hit(ent, partner);
            if (hit != 0)
            {
                pick = rand_below(4, mt19937_next());
                wait = table[pick + 0x14];
                ai->timerB = wait;
                out[0] = tick_store;
                out[3] = enemy_kick_after_probe;
                return;
            }
            ent->sprite->animSpeed = ((u8 *)rec)[ai->index + 0x32];
            speed = ((u16 *)((u8 *)rec + ai->index * 2))[0x1B];
            start_move_to(ent, partner->posX, partner->posY, speed, (u8)hit);
        }
        else
        {
            ent->sprite->animSpeed = ((u8 *)rec)[ai->index + 0x32];
            speed = ((u16 *)((u8 *)rec + ai->index * 2))[0x1B];
            start_move_to(ent, partner->posX, partner->posY, speed, (u8)hit);
        }
        /* ai->flags, written as a plain byte for the match */
        *((u8 *)ai + 0x17E) |= ENEMY_AI_MOVING;
    }
    else
    {
        if (step_pos_xy_plain(ent) == 0)
        {
            wait = ((u8 *)rec)[ent->ai.index + 0x3E];
            ent->ai.waitTimer = wait;
            out[0] = tick_store;
            out[3] = enemy_kick_after_probe;
        }
    }
}

/* Sets up the group leader of a random-attack group: the other members of the group are switched off,
   a random variant (0-3) is picked and stored in the AI block with its wait time, and the enemy takes
   that variant's leap speed and hop step from its record. Then its three state handlers are installed. */
void enemy_init_group_random(struct Room *owner, struct FieldObj *ent)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct EnemyRec *rec = (struct EnemyRec *)((struct Record *)ent->ai.rec);
    u8 *sensor = (u8 *)((s16 *)ent->ai.sensor);
    u8 n;
    s32 pick;
    u16 waitTime;
    u16 *speeds;
    u16 *indexPtr;
    u32 zero;

    ((struct HalfBit4 *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    for (n = 1; n < sensor[0] + 1; n++)
    {
        struct FieldObj *sibling = ((struct FieldObj **)((u8 *)owner + ent->index * 4 + 0x28))[n];
        ((struct Bits4 *)&sibling->u.enemy.flags.bytes.b33E)->bit4 = 0;
        obj_set_sprite_link((struct FieldObj *)sibling, 0);
        obj_set_active((struct FieldObj *)sibling, 0);
    }
    pick = rand_below(4, mt19937_next());
    indexPtr = (u16 *)(ai + 0x178);
    zero = 0;
    *indexPtr = pick;
    waitTime = ((u8 *)rec)[*indexPtr + 0x16];
    *(u16 *)(ai + 0x17A) = waitTime;
    speeds = (u16 *)((u8 *)rec + *indexPtr * 2);
    ent->moveSpeed = speeds[3];
    ent->moveStepX = speeds[3];
    ent->pivotZ = ent->posZ + ent->zOffset;
    ent->arcPos = zero;
    ent->arcStep = rec->unk1;
    ent->flags.bits.unk20E_2 = 1;
    ent->flags.bits.airborne = 1;
    *(void **)(ai + 0x140) = enemy_state_run_move;
    *(void **)(ai + 0x148) = enemy_timer_then_cell;
    *(void **)(ai + 0x150) = enemy_prepare_move_to_partner;
}

/* Per-frame movement of a hovering enemy: bobs its height with a sine, drifts its hover height toward
   the rec's target (unless the tile below blocks it), then updates the enemy's linked sibling parts to
   follow it or to park them. Calls the state's update callbacks before and after. */
void enemy_state_run_move(struct Room *owner, struct FieldObj *ent)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct HoverRec *rec = (struct HoverRec *)((struct Record *)ent->ai.rec);
    u8 idx;
    u8 bobAmp;
    s32 *landZ;
    s32 height;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;
    s8 frame;
    u16 hoverHeight;
    u16 hoverSpeed;
    s32 targetHeight;
    s32 tileA;
    s32 tileB;
    s32 tileC;
    u8 i;
    struct FieldObj *sibling;

    find_active_entry(owner, &idx);
    (*(void (**)(struct Room *, struct FieldObj *, void **))(ai + 0x150))(owner, ent, (void **)(ai + 0x148));
    bobAmp = rec->bobAmp;
    landZ = &ent->pivotZ;
    height = *landZ - ent->posZ;
    bob = gSineTable[((u32)ent->arcPos) & 0xFF] / 0x40;
    ent->zOffset = height + bobAmp * bob;
    bobSpeed = ent->arcStep;
    frame = ent->sprite->animSpeed;
    phaseStep = frame * bobSpeed + 8;
    ent->arcPos = ((phaseStep / 0x10) + ((u32)ent->arcPos)) & 0xFF;
    if (!(*((u8 * (*)(u8 *, s32, s32, s32 *, s32 *, s32 *, SlotFlagArg, SlotFlagArg))
                tile_query)(((u8 *)ent->map), ent->posX, ent->posY, &tileA, &tileB, &tileC, (u8)0, (u8)1) &
          0x80))
    {
        hoverHeight = rec->hoverHeight;
        hoverSpeed = rec->hoverSpeed;
        targetHeight = hoverHeight << 12;
        if (*landZ - ent->posZ > targetHeight)
        {
            *landZ -= hoverSpeed;
            if (*landZ - ent->posZ <= targetHeight)
                *landZ = ent->posZ + targetHeight;
        }
        else if (*landZ - ent->posZ < targetHeight)
        {
            *landZ += hoverSpeed;
            if (*landZ - ent->posZ >= targetHeight)
                *landZ = ent->posZ + targetHeight;
        }
    }
    for (i = 1; i < ((u8 *)((s16 *)ent->ai.sensor))[0] + 1; i++)
    {
        sibling = ((struct FieldObj **)((u8 *)owner + ent->index * 4 + 0x28))[i];
        if (((struct Byte56 *)&sibling->ai.flags.byte)->bit5 != 0)
        {
            sibling->ai.state = enemy_sibling_noop_state;
            ((struct HalfBits7 *)&sibling->flags.bytes.b212)->mid2 = 0;
            obj_set_sprite_link((struct FieldObj *)sibling, 0);
            obj_set_or_add_pos((struct FieldObj *)sibling, ent->posX, ent->posY, ent->posZ + ent->zOffset, 1,
                               0);
            ((struct Byte56 *)&sibling->flags.bytes.b20C)->bit5 = 0;
            ((struct Byte56 *)&sibling->flags.bytes.b20C)->bit7 = 0;
            ((struct Byte56 *)&sibling->flags.bytes.b20C)->bit6 = 0;
            sibling->u.enemy.flags.bits.unk33C_0 = 0;
            ((struct Byte56 *)&sibling->ai.flags.byte)->bit5 = 0;
        }
        else if ((*(u32 *)&sibling->flags.bytes.b20C & (u32)gDispCntHiShadow) == (u32)gDispCntHiShadow &&
                 ((sibling->flags.bytes.b216 & 0x20) ||
                  ((struct HalfBits7 *)&sibling->flags.bytes.b212)->mid2 == 2))
        {
            sibling->ai.state = enemy_sibling_noop_state;
            ((struct HalfBits7 *)&sibling->flags.bytes.b212)->mid2 = 0;
            obj_set_sprite_link((struct FieldObj *)sibling, 0);
            obj_set_active((struct FieldObj *)sibling, 0);
            obj_set_or_add_pos((struct FieldObj *)sibling, ent->posX, ent->posY, ent->posZ + ent->zOffset, 1,
                               0);
            ((struct Byte56 *)&sibling->flags.bytes.b20C)->bit5 = 0;
            ((struct Byte56 *)&sibling->flags.bytes.b20C)->bit7 = 0;
            ((struct Byte56 *)&sibling->flags.bytes.b20C)->bit6 = 0;
            sibling->u.enemy.flags.bits.unk33C_0 = 0;
        }
    }
    (*(void (**)(struct Room *, struct FieldObj *, void **))(ai + 0x148))(owner, ent, (void **)(ai + 0x148));
}

/* Enemy AI step: counts timerB down. When it runs out the enemy goes to mode 4, its sprite plays
 * once at the variant's rate (EnemyRec.frames, byte 0x1E + variant), it shows frame group 1
 * facing its direction (the 8-way facing halved to four directions) and
 * enemy_switch_to_free_partner takes over. */
void enemy_timer_then_cell(u8 *owner, struct FieldObj *ent, void **out)
{
    struct EnemyRec *rec = (struct EnemyRec *)((struct Record *)ent->ai.rec);
    u16 *timer = &ent->ai.waitTimer;
    s32 left = *timer - 1;

    *timer = left;
    if ((left << 16) == 0)
    {
        ent->flags.bits.state = 4;
        ent->sprite->flags.bits.mode = 1; /* play the animation once */
        ent->sprite->animSpeed = ((u8 *)rec)[ent->ai.index + 0x1E];
        {
            s32 dir4 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);
            obj_set_cell_coord((struct FieldObj *)ent, dir4 + 4, 0);
        }
        out[0] = enemy_switch_to_free_partner;
    }
}

/* The step of size stepX / stepY towards the facing of obj (Actor.dir bits 0-2, clockwise from up)
 * in *dx / *dy; returns the facing, 0xFF if out of range. */
static inline u8 facing_offset(struct FieldObj *obj, s32 *dx, s32 *dy, s32 stepX, s32 stepY)
{
    switch (((u32)obj->touch.bytes.b24 << 29) >> 29)
    {
    case 0:
        *dx = 0;
        *dy = -stepY;
        return 0;
    case 1:
        *dx = stepX;
        *dy = -stepY;
        return 1;
    case 2:
        *dx = stepX;
        *dy = 0;
        return 2;
    case 3:
        *dx = stepX;
        *dy = stepY;
        return 3;
    case 4:
        *dx = 0;
        *dy = stepY;
        return 4;
    case 5:
        *dx = -stepX;
        *dy = stepY;
        return 5;
    case 6:
        *dx = -stepX;
        *dy = 0;
        return 6;
    case 7:
        *dx = -stepX;
        *dy = -stepY;
        return 7;
    }
    return 0xFF;
}

/* Looks up the owner's active entry (find_active_entry); its index goes to *idx. */
static inline u8 active_entry(struct Room *owner, u8 *idx)
{
    return find_active_entry(owner, idx);
}

void enemy_switch_to_free_partner(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct EnemyRec *rec = (struct EnemyRec *)((struct Record *)ent->ai.rec);
    u8 *sensor = (u8 *)((s16 *)ent->ai.sensor);
    struct FieldObj *target;
    struct FieldObj *cand;
    s16 box[8];
    u8 idx;
    u8 k;
    u8 j;
    u8 limit;
    s32 dx;
    s32 dy;
    u8 dirAfter;
    s8 tdx;
    s8 tdy;
    s32 x;
    s32 y;
    s32 hA;
    s32 hB;
    s32 hC;
    u8 *tile;
    s32 rise = 0x180;

    if (ent->sprite->animTime <= 0x5F)
        return;
    if (active_entry(owner, &idx) != 0)
        target = *(owner->entries + idx);
    else
        target = *(owner->entries + (((u32)owner->flags208 << 30) >> 31));
    obj_box_to_stack(box, ent, 0x11, (ai->index + 0x22));
    if ((u8)boxes_overlap(box, (struct FieldObj *)ent, (struct FieldObj *)target, 0x7FFF, 0x7FFF) == 0)
        return;
    for (k = 0; k < sensor[1]; k++)
    {
        obj_box_to_stack(box, ent, 0x22, k * 8 + 2);
        if (point_in_box(box, (struct FieldObj *)target, 0x7FFF, 0))
            return;
        if (point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0))
            return;
    }
    ai->timer = 0;
    limit = ((s16 *)ent->ai.sensor)[0] + 1;
    for (k = 1; k < limit; k++)
    {
        cand = ((struct FieldObj **)((u8 *)owner + ent->index * 4 + 0x28))[k];
        if (*(u32 *)&cand->flags.bytes.b20C & (u32)gDispCntHiShadow)
            continue;
        if ((*(u16 *)&cand->flags.bytes.b212 & 0x180) == 0x80)
            continue;
        if ((*(u16 *)&cand->flags.bytes.b212 & 0x180) == 0x100)
            continue;

        dirAfter = facing_offset(target, &dx, &dy, 0x2000, 0x2000);
        switch (dirAfter)
        {
        case 0:
            tdx = 0;
            tdy = -1;
            break;
        case 1:
            tdx = 1;
            tdy = -1;
            break;
        case 2:
            tdx = 1;
            tdy = 0;
            break;
        case 3:
            tdx = 1;
            tdy = 1;
            break;
        case 4:
            tdx = 0;
            tdy = 1;
            break;
        case 5:
            tdx = -1;
            tdy = 1;
            break;
        case 6:
            tdx = -1;
            tdy = 0;
            break;
        case 7:
            tdx = -1;
            tdy = -1;
            break;
        default:
            tdx = 0;
            tdy = 0;
            break;
        }
        if (target->speedX != 0)
            dx *= 4;
        if (target->speedY != 0)
            dy *= 4;

        tile = ((u8 * (*)(u8 *, s32, s32, s32 *, s32 *, s32 *, SlotFlagArg, SlotFlagArg)) tile_query)(
            ((u8 *)ent->map), target->posX + dx, target->posY + dy, &hA, &hB, &hC, (u8)0, (u8)1);
        if (probe_body_hit((struct FieldObj *)owner, cand, target->posX + dx, target->posY + dy, 0, 1,
                           NULL) != 0)
            return;
        if (*tile & 0x80)
            return;
        tile = obj_probe_tile_heights((struct FieldObj *)ent, target->posX / 0x1000 + tdx,
                                      ent->posY / 0x1000 + tdy, &hA, &hB, &hC);
        if (*tile & 0x80)
            return;

        x = target->posX + dx;
        y = target->posY + dy;
        for (j = 0; j < sensor[1]; j++)
        {
            obj_box_to_stack(box, ent, 0x22, j * 8 + 2);
            if (x >= box[0] * 0x100 && x <= box[1] * 0x100 && y >= box[3] * 0x100 && y <= box[2] * 0x100)
                return;
        }
        x = target->posX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, 2);
        y = target->posY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, 2);
        for (j = 0; j < sensor[1]; j++)
        {
            obj_box_to_stack(box, ent, 0x22, j * 8 + 2);
            if (x >= box[0] * 0x100 && x <= box[1] * 0x100 && y >= box[3] * 0x100 && y <= box[2] * 0x100)
                return;
        }

        cand->ai.state = enemy_activate;
        obj_set_active((struct FieldObj *)cand, 1);
        obj_set_sprite_link((struct FieldObj *)cand, 1);
        cand->ai.state = enemy_activate;
        cand->flags.bits.unk20D_6 = 0;
        cand->flags.bits.unk20E_2 = 1;
        cand->flags.bits.airborne = 0;
        obj_set_or_add_pos((struct FieldObj *)cand, ent->posX, ent->posY + 0x200,
                           ent->posZ + ent->zOffset + 0x1000, 1, 0);
        start_z_move(cand, cand->posZ + cand->zOffset + rise, 0xA0, 0, 0);
        ai->timer = k;
        {
            s32 speed = 0x180;

            start_move_to(cand, target->posX + dx, target->posY + dy, speed, (u8)0);
        }
        ((struct Byte56 *)&cand->flags.bytes.b20C)->bit5 = 1;
        ((struct Byte56 *)&cand->flags.bytes.b20C)->bit7 = 1;
        ((struct Byte56 *)&cand->flags.bytes.b20C)->bit6 = 1;
        cand->u.enemy.flags.bits.unk33C_0 = 1;
        cand->u.enemy.flags.bits.linkMode = 0;
        cand->sprite->flags.bits.hold = 0;
        cand->flags.bits.state = 3;
        obj_load_record(cand->sprite, 3, 0, NULL, 0);
        sprite_step_e6a0(cand->sprite);
        break;
    }
    if (ai->timer == 0)
        return;

    ent->sprite->flags.bits.mode = 0;
    obj_set_cell_coord((struct FieldObj *)ent,
                       MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2),
                       0);
    ai->timerB = ((u8 *)rec)[ai->index + 0x16];
    *out = enemy_timer_then_cell;
}

/* Moves the bro the enemy bumped (owner's entry group + timer) by its velocity. While its push count (steps)
 * runs, a step that would carry it from outside into one of the enemy's sensor boxes is undone and the push
 * ends. When the bro's height move is done (z_approach) its flags20D bit 6 is set, flags20E bit 2 cleared, its
 * cell reset and the enemy picks a new move. */
void enemy_step_or_bump_update(struct Room *owner, struct FieldObj *ent)
{
    struct FieldObj *bro = ((struct FieldObj **)((u8 *)owner + ent->index * 4 + 0x28))[ent->ai.timer];
    u8 *sensor = (u8 *)((s16 *)ent->ai.sensor);
    s16 box[8];
    s32 nextX = bro->posX + bro->speedX;
    s32 nextY = bro->posY + bro->speedY;
    u8 i;

    if (bro->moveTime != 0)
    {
        for (i = 0; i < sensor[1]; i++)
        {
            obj_box_to_stack(box, ent, 0x22, i * 8 + 2);
            if ((bro->posX < box[0] * 0x100 || bro->posX > box[1] * 0x100 || bro->posY < box[3] * 0x100 ||
                 bro->posY > box[2] * 0x100) &&
                (nextX >= box[0] * 0x100 && nextX <= box[1] * 0x100 && nextY >= box[3] * 0x100 &&
                 nextY <= box[2] * 0x100))
            {
                bro->posX -= bro->speedX;
                bro->posY -= bro->speedY;
                bro->moveTime = 0;
            }
        }
    }
    step_pos_xy_plain(bro);
    if (z_approach(bro) == 0)
    {
        bro->flags.bits.unk20D_6 = 1;
        bro->flags.bits.unk20E_2 = 0;
        obj_set_cell_coord((struct FieldObj *)bro, 0, 0);
        enemy_rand_setup(ent);
    }
}

/* Moves an enemy towards its chosen partner unless a sensor box already covers it. The speed
 * comes from the enemy's record (index 7 when it is switching to a free partner, else 3), and
 * the enemy faces the partner before it starts the move. */
void enemy_prepare_move_to_partner(struct Room *owner, struct FieldObj *ent, void **state)
{
    u8 *aiState = (u8 *)ent + 0x58;
    struct EnemyRec *rec = (struct EnemyRec *)((struct Record *)ent->ai.rec);
    u8 *sensor = (u8 *)((s16 *)ent->ai.sensor);
    u8 idx;
    struct FieldObj *partner;
    s16 box[8];
    s32 dx;
    s32 dy;
    u32 facing;
    u8 zero;

    if (find_active_entry(owner, &idx) != 0)
    {
        partner = *(owner->entries + idx);
    }
    else
    {
        partner = *(owner->entries + (((u32)owner->flags208 << 30) >> 31));
    }
    for (idx = 0; idx < sensor[1]; idx++)
    {
        obj_box_to_stack(box, ent, 0x22, idx * 8 + 2);
        if (point_in_box(box, (struct FieldObj *)partner, 0x7FFF, 0))
        {
            return;
        }
    }
    if (*state == enemy_switch_to_free_partner)
    {
        ent->moveStepX = ((u16 *)((u8 *)rec + *(u16 *)(aiState + 0x178) * 2))[7];
    }
    else
    {
        ent->moveStepX = ((u16 *)((u8 *)rec + *(u16 *)(aiState + 0x178) * 2))[3];
    }
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        u16 angle = angle_of_vector16(dx, dy);
        facing = (u32)(angle + 0x10) >> 8;
    }
    else
    {
        facing = 0xFF;
    }
    zero = 0;
    ent->heading = facing;
    start_move_to(ent, partner->posX, partner->posY, ent->moveStepX, zero);
    step_pos_xy_plain(ent);
}
