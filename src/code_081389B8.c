#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/owner.h"
#include "struct/bits20_d.h"
#include "struct/sprite.h"
#include "enemy/enemy_state.h"
#include "field/obj_flags.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "text/text_window.h"
#include "enemy/enemy_motion.h"
#include "struct/enemy.h"

struct Enemy;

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

struct Bits1D6
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

/* obj + 0x138: the area the enemy stays in (unk138-unk13E), at route + 0x38. */
struct EnemyArea
{
    u8 filler0[0x38];
    s16 top;
    s16 bottom;
    s16 left;
    s16 right;
};

/* The sides of the area, in the order obj_random_offset tries them. */
enum Side
{
    SIDE_UP,
    SIDE_DOWN,
    SIDE_LEFT,
    SIDE_RIGHT
};

/* obj + 0x58: the point the enemy moves back to (unk1B8/unk1BA, unk1BC) and the speed pick (unk1D0). */
struct MoveBack
{
    u8 filler0[0x160];
    s16 backX;
    s16 backY;
    u16 unk164;
    u8 filler166[0x178 - 0x166];
    u16 pick;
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

u32 mt19937_next(void);
u32 rand_below(u32 range, u32 rnd);
void move_step_handler(void);

extern const u8 gFrameAttrTable[];

/* Shows and activates `anchor` and puts it on top of `obj`, unless it is hidden (unk20C bit 0) or
   busy (unk33C bits 1-2). Returns whether it did. */
static inline u32 obj_try_link_anchor(struct Enemy *anchor, struct Enemy *obj)
{
    u32 lock;

    if ((anchor->unk20C & 1) != 0)
    {
        return 0;
    }
    lock = anchor->unk33C & 6;
    if (lock != 0)
    {
        return 0;
    }
    obj_set_sprite_link((struct FieldObj *)anchor, 1);
    obj_set_active((struct FieldObj *)anchor, 1);
    obj_set_or_add_pos((struct FieldObj *)anchor, obj->posX, obj->posY + 0x100, obj->posZ + obj->unk18 + 0x1000, 1, lock);
    return 1;
}

/* Starts an approach move (stepped by obj_approach_step) from the current position towards (targetX,
   targetY), relative to the position when mode is 1. The speed starts at unk23E and drops by a
   deceleration (unk248, at least 1) chosen so the object comes to rest at the target: about
   speed² / (2 * distance + speed), with the distance measured in quarter units. */
void obj_start_hop(struct Enemy *obj, u8 mode, s32 targetX, s32 targetY)
{
    u8 **routines;
    s32 dy;
    s32 dist;
    s32 speed;
    s32 denom;

    obj->unk1C4 = obj->posX / 0x100;
    obj->unk1C6 = obj->posY / 0x100;
    obj->unk1C8 = (obj->posZ + obj->unk18) / 0x100;

    if (mode == 1)
    {
        targetX += obj->posX;
        targetY += obj->posY;
    }
    obj->targetX = obj->posX;
    obj->targetY = obj->posY;
    obj->startX = targetX;
    obj->startY = targetY;

    routines = &gMathRoutines;
    targetX -= obj->posX;
    targetX = targetX * (targetX / 4) / 4;
    dy = targetY - obj->posY;
    dist = ((s32 (*)(s32))*routines)(targetX + dy * (dy / 4) / 4);

    obj->unk2D8 = obj->unk23E;
    obj->vx = obj->unk23E;
    speed = (s16)obj->unk23E;
    denom = speed + dist * 8;
    obj->unk248 = -((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(-speed * speed + denom / 2, denom);
    if (obj->unk248 == 0)
    {
        obj->unk248 = 1;
    }
    obj->steps = 0;
    obj->unkF8 |= 0x800;
}

/* Like obj_start_move_to_target, but the recorded move start (startX/startY) is left at 0 and the move's
 * length is measured from the current position: starts a straight move at unk23E speed towards
 * (targetX, targetY) (relative to the current position when mode is 1), sets the per-axis velocity
 * (+-speed or 0), the heading (0xFF when not moving), the length and the moving flag 0x800 in unkF8. */
void obj_start_move_zero_anchor(struct Enemy *obj, u8 mode, s32 targetX, s32 targetY)
{
    u8 *base;
    u8 **routines;
    u16 *flagp;
    u16 flagValue;
    s32 vx;
    s32 vy;
    s32 dx;
    s32 dy;

    base = (u8 *)obj + 0x58;
    obj->unk1C4 = obj->posX / 0x100;
    obj->unk1C6 = obj->posY / 0x100;
    obj->unk1C8 = (obj->posZ + obj->unk18) / 0x100;

    if (mode == 1)
    {
        targetX += obj->posX;
        targetY += obj->posY;
    }
    obj->startX = 0;
    obj->startY = 0;
    obj->targetX = targetX;
    obj->targetY = targetY;

    if (targetX > obj->posX)
    {
        vx = obj->unk23E;
    }
    else if (targetX < obj->posX)
    {
        vx = -obj->unk23E;
    }
    else
    {
        obj->startX = 0;
        vx = 0;
    }
    obj->vx = vx;
    obj->unk2D8 = vx;

    if (targetY > obj->posY)
    {
        vy = obj->unk23E;
    }
    else if (targetY < obj->posY)
    {
        vy = -obj->unk23E;
    }
    else
    {
        obj->startY = 0;
        vy = 0;
    }
    obj->vy = vy;
    obj->unk2DA = vy;
    obj->steps = 0;

    {
        u16 stepX;
        u16 stepY;

        stepX = *(u16 *)&obj->unk2D8;
        stepY = *(u16 *)&obj->unk2DA;
        if ((stepX | stepY) != 0)
        {
            obj->unk2 = (u32)((u16)angle_of_vector16(obj->unk2D8, obj->unk2DA) + 0x10) >> 8;
        }
        else
        {
            obj->unk2 = 0xFF;
        }
    }

    /* moveFrames = iwram_sqrt(dx * dx + dy * dy) from the current position; unkF8 |= 0x800 */
    routines = &gMathRoutines;
    *(s32 *)(base + 0x174) = ((s32 (*)(s32))*routines)((obj->targetX - obj->posX) * (obj->targetX - obj->posX) + (obj->targetY - obj->posY) * (obj->targetY - obj->posY));
    flagp = (u16 *)(base + 0xA0);
    flagValue = *flagp | 0x800;
    *flagp = flagValue;
}

/* Starts a move one step (unk23E) in the direction the object faces: sets the move step and the
   velocity per axis, restarts the frame count and sets the moving flag 0x800 in unkF8. */
void obj_velocity_from_facing(struct Enemy *obj)
{
    switch (((u32)obj->unk24 << 29) >> 29)
    {
    case DIR8_UP:
        obj->unk2D8 = 0;
        obj->unk2DA = -obj->unk23E;
        break;
    case DIR8_UP_RIGHT:
        obj->unk2D8 = obj->unk23E;
        obj->unk2DA = -obj->unk23E;
        break;
    case DIR8_RIGHT:
        obj->unk2D8 = obj->unk23E;
        obj->unk2DA = 0;
        break;
    case DIR8_DOWN_RIGHT:
        obj->unk2D8 = obj->unk23E;
        obj->unk2DA = obj->unk23E;
        break;
    case DIR8_DOWN:
        obj->unk2D8 = 0;
        obj->unk2DA = obj->unk23E;
        break;
    case DIR8_DOWN_LEFT:
        obj->unk2D8 = -obj->unk23E;
        obj->unk2DA = obj->unk23E;
        break;
    case DIR8_LEFT:
        obj->unk2D8 = -obj->unk23E;
        obj->unk2DA = 0;
        break;
    case DIR8_UP_LEFT:
        obj->unk2D8 = -obj->unk23E;
        obj->unk2DA = -obj->unk23E;
        break;
    }
    obj->vx = obj->unk2D8;
    obj->vy = obj->unk2DA;
    obj->steps = 0;
    obj->unkF8 |= 0x800;
}

/* When no vertical motion is running (unk25C == -1): with a hop height for the picked speed
 * (unk120[unk1D0]), starts a hop that high over the current move's length (moveFrames) from the current
 * height, at the move speed, and sets the motion bit (unk2B5 bit 3); without one, sets unk2B6 bits
 * 6 and 7. */
void obj_try_start_hop(struct Enemy *obj)
{
    u16 hopHeight;

    hopHeight = obj->unk120[obj->index];
    if (obj->jumpFrames == -1)
    {
        if (hopHeight != 0)
        {
            ((struct Bits2B6 *)&obj->unk2B6)->bit7 = 0;
            ((struct Bits2B6 *)&obj->unk2B6)->bit6 = 0;
            obj->unk1BE = hopHeight;
            obj->zSpan = obj->moveFrames;
            obj->unk24C = obj->posZ + obj->unk18;
            obj->unk250 = obj->unk18;
            obj->unk254 = (s16)obj->unk23E;
            obj->jumpFrames = 0;
            ((struct Bits2B5 *)&obj->unk2B5)->bit3 = 1;
        }
        else
        {
            ((struct Bits2B6 *)&obj->unk2B6)->bit7 = 1;
            ((struct Bits2B6 *)&obj->unk2B6)->bit6 = 1;
        }
    }
}

/* When no hop/jump is under way (unk25C == -1): with a jump speed or gravity for the picked speed
 * (unk110[unk1D0] / unk118[unk1D0]), starts a jump from the current height with that vertical speed
 * and gravity (run by obj_jump_arc_step) and sets the jump bit (unk2B5 bit 3); with neither, sets
 * unk2B6 bits 6 and 7. */
void obj_try_start_jump(struct Enemy *obj)
{
    u16 speedRaw;
    u16 gravityRaw;
    s32 speed;
    s32 gravity;

    speedRaw = obj->unk110[obj->index];
    gravityRaw = obj->unk118[obj->index];
    if (obj->jumpFrames == -1)
    {
        speed = (s16)speedRaw;
        gravity = (s16)gravityRaw;
        if ((speed | gravity) != 0)
        {
            ((struct Bits2B6 *)&obj->unk2B6)->bit7 = 0;
            ((struct Bits2B6 *)&obj->unk2B6)->bit6 = 0;
            obj->unk24C = obj->posZ + obj->unk18;
            obj->unk250 = obj->unk18;
            obj->unk254 = obj->jumpVz = speed;
            obj->unk248 = gravity;
            obj->jumpFrames = 0;
            ((struct Bits2B5 *)&obj->unk2B5)->bit3 = 1;
        }
        else
        {
            ((struct Bits2B6 *)&obj->unk2B6)->bit7 = 1;
            ((struct Bits2B6 *)&obj->unk2B6)->bit6 = 1;
        }
    }
}

/* Like obj_try_start_hop, for an arc spread over the current move: when no vertical motion is
 * running (unk25C == -1) and a move length (moveFrames) is set, starts one from height unk1BC whose
 * rise (unk1BE) is the current height in pixels above unk1BC, over twice the move length at half
 * the move speed, and sets the motion bit (unk2B5 bit 3); with no move, sets unk2B6 bits 6 and 7. */
void obj_flags_2b6_update(struct Enemy *obj)
{
    s32 height;
    s32 halfSpeed;

    if (obj->jumpFrames == -1)
    {
        if (obj->moveFrames != 0)
        {
            ((struct Bits2B6 *)&obj->unk2B6)->bit7 = 0;
            ((struct Bits2B6 *)&obj->unk2B6)->bit6 = 0;
            height = obj->posZ + obj->unk18;
            if (height < 0)
            {
                height += 0xFF;
            }
            height >>= 8;
            height -= obj->unk1BC;
            obj->unk1BE = height;
            obj->zSpan = obj->moveFrames * 2;
            obj->unk24C = (s16)obj->unk1BC << 8;
            obj->unk250 = 0;
            obj->unk254 = halfSpeed = (s16)obj->unk23E / 2;
            obj->jumpFrames = obj->zSpan / (halfSpeed * 8);
            ((struct Bits2B5 *)&obj->unk2B5)->bit3 = 1;
        }
        else
        {
            ((struct Bits2B6 *)&obj->unk2B6)->bit7 = 1;
            ((struct Bits2B6 *)&obj->unk2B6)->bit6 = 1;
        }
    }
}

/*
 * One frame of a straight move at a constant step, skipped while bit 5 of unk216 is set: moves the
 * object by the move step (unk2D8/unk2DA) and counts the frame (steps). On each axis the object
 * snaps to the target (targetX/targetY) once it is within a pixel of it in the direction it moves, or
 * when it doesn't move on that axis.
 */
void obj_step_toward_target_08138FDC(struct Enemy *obj)
{
    s32 stepX;
    s32 stepY;

    if ((obj->unk216 & 0x20) == 0)
    {
        obj->posX += obj->unk2D8;
        obj->posY += obj->unk2DA;
        obj->steps++;
        stepX = obj->unk2D8;
        if ((stepX > 0 && obj->posX + 0x100 > obj->targetX) || (stepX < 0 && obj->posX - 0x100 < obj->targetX) || stepX == 0)
        {
            obj->posX = obj->targetX;
        }
        stepY = obj->unk2DA;
        if ((stepY > 0 && obj->posY + 0x100 > obj->targetY) || (stepY < 0 && obj->posY - 0x100 < obj->targetY) || stepY == 0)
        {
            obj->posY = obj->targetY;
        }
    }
}

/* Plays one frame of the straight move obj_start_move_quarter set up (unless unk216 bit 5 holds
   it): counts the frame and puts obj at start + elapsed/duration of the distance (stored in
   quarters, so the multiply stays small), or right on the target once the duration is over. */
void obj_move_interp(struct Enemy *obj)
{
    u32 elapsed;

    if ((obj->unk216 & 0x20) == 0)
    {
        elapsed = obj->steps + 1;
        obj->steps = elapsed;
        if ((u16)elapsed >= obj->unk2E0)
        {
            /* arrived */
            obj->posX = obj->targetX;
            obj->posY = obj->targetY;
        }
        else
        {
            obj->posX = (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->steps * obj->unk2D8, obj->unk2E0) << 2) + obj->startX;
            obj->posY = (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->steps * obj->unk2DA, obj->unk2E0) << 2) + obj->startY;
        }
    }
}

void obj_approach_step(struct Enemy *obj)
{
    s32 dx;
    s32 dy;
    s32 len;
    u8 **routines;

    if ((obj->unk216 & 0x20) == 0)
    {
        obj->steps++;
        dx = (obj->startX - obj->targetX) / 4;
        dy = (obj->startY - obj->targetY) / 4;
        if ((dx | dy) != 0)
        {
            routines = &gMathRoutines;
            len = ((s32 (*)(s32))*routines)(dx * dx + dy * dy);
            obj->posX += ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(dx * obj->unk2D8, len);
            obj->posY += ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(dy * obj->unk2D8, len);
        }
        obj->unk2D8 -= obj->unk248;
        if (obj->unk2D8 <= 0)
        {
            ((struct Bits20D *)&obj->unk20D)->bit3 = 0;
            if (-obj->unk2D8 >= (s16)obj->unk23E)
            {
                obj->posX = obj->targetX;
                obj->posY = obj->targetY;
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
void obj_drift_with_cap_step(struct Enemy *obj)
{
    s32 speedX;
    s32 speedY;

    if ((obj->unk216 & 0x20) == 0)
    {
        obj->posX += obj->startX;
        obj->posY += obj->startY;
        obj->vx = obj->startX;
        obj->vy = obj->startY;
        obj->startX += obj->unk2D8;
        obj->startY += obj->unk2DA;
        if (obj->startX > 0x600)
        {
            obj->startX = 0x600;
        }
        if (obj->startY > 0x600)
        {
            obj->startY = 0x600;
        }
        obj->steps++;
        speedX = obj->startX;
        if ((speedX > 0 && obj->posX + 0x100 > obj->targetX) || (speedX < 0 && obj->posX - 0x100 < obj->targetX) || speedX == 0)
        {
            obj->posX = obj->targetX;
        }
        speedY = obj->startY;
        if ((speedY > 0 && obj->posY + 0x100 > obj->targetY) || (speedY < 0 && obj->posY - 0x100 < obj->targetY) || speedY == 0)
        {
            obj->posY = obj->targetY;
        }
    }
}

