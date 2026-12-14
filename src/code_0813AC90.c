#include "global.h"
#include "ram_routines.h"

struct RomBox
{
    s16 left;
    s16 bottom;
    s16 right;
    s16 top;
};

struct Box6
{
    s16 left;
    s16 right;
    s16 top;
    s16 bottom;
    s16 zTop;
    s16 zBottom;
};

struct Obj
{
    u8 filler0[0x2];
    u8 facing;
    u8 filler3[0xC - 0x3];
    s32 x;
    s32 y;
    s32 z;
    s32 dz; /* height above z, in the vertical move's fixed-point units */
    u8 filler1C[0x24 - 0x1C];
    u8 sector;
    u8 filler25[0x28 - 0x25];
    struct Obj *entA;
    struct Obj *entB;
    u8 filler30[0x1B4 - 0x30];
    struct RomBox *romBox;
    u8 filler1B8[0x1C0 - 0x1B8];
    s32 zSpan; /* start_move_to*: length of the move (24.8); jumps: z distance */
    u8 filler1C4[0x1CC - 0x1C4];
    s32 moveFrames;
    u8 filler1D0[0x1DC - 0x1D0];
    s32 homeX; /* where it set out from */
    s32 homeY;
    u8 filler1E4[0x200 - 0x1E4];
    struct Obj *tgtA;
    struct Obj *tgtB;
    u8 filler208[0x214 - 0x208];
    u8 mode;
    u8 filler215;
    u8 unk216;
    u8 filler217[0x23E - 0x217];
    s16 speed;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 filler246[0x248 - 0x246];
    s32 zRest; /* deceleration subtracted from zVel each frame while rising */
    u8 filler24C[0x258 - 0x24C];
    s32 zVel; /* vertical speed added to dz each frame */
    u8 filler25C[0x272 - 0x25C];
    u16 unk272;
    u16 unk274;
    u16 unk276;
    u16 bodyWidth;  /* collision box: full width, centred on x */
    u16 bodyHeight; /* collision box: height above its z */
    u16 bodyDepth;  /* collision box: depth behind its y (towards -y) */
    u8 filler280[0x294 - 0x280];
    u8 *rec;
    u8 filler298[0x2BC - 0x298];
    s32 startX;
    s32 startY;
    s32 zStart;
    s32 zLimit;
    s32 targetX;
    s32 targetY;
    s32 zTarget;
    u8 filler2D8[0x2DC - 0x2D8];
          s16 zSpeed;
    u16 steps; /* frames left in the current move; each frame adds vx/vy to x/y */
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

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
/* A flag byte the caller builds straight in its stack slot (slot address first, then the value):
 * the zero-length array makes the one-byte struct BLKmode, so it never goes through a register. */
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));

struct Lo3
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct Flags8
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

void probe_then_move(void);
void route_or_move_ac90(void);
void route_or_move_ad10(void);
void step_move_set_state_4(void);
void step_move_set_state_8(void);
s8 wander_to_edge(struct Obj *obj, u16 steps, s32 dist);
s8 wander_diag(struct Obj *obj, u16 dist, s32 speed);
u32 angle_of_vector16(s32 x, s32 y);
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

u8 collide_boxes(struct Obj *obj, struct Obj *other, u16 margin, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex);

/* Which of the owner's two targets (tgtA, tgtB) box_hit_kind tests a hit box against. */
enum BoxHitKind
{
    BOX_HIT_NONE = 0,   /* never hits */
    BOX_HIT_A = 1,      /* tgtA */
    BOX_HIT_B = 2,      /* tgtB */
    BOX_HIT_EITHER = 3, /* tgtA or tgtB */
    BOX_HIT_BOTH = 4    /* tgtA and tgtB */
};
void start_move_to(struct Obj *obj, s32 x, s32 y, s32 speed, SlotFlagArg zero);
void random_cell_setup(struct Obj *obj, u32 callback);
u8 point_in_box(s16 *bounds, struct Obj *entry, s32 zMax, s32 zMin);
u32 boxes_overlap(s16 *bounds, struct Obj *a, struct Obj *b, s32 zAbove, s32 zBelow);
u32 boxes_overlap_oriented(s16 *box, struct Obj *a, struct Obj *b, s32 zAbove, s32 zBelow);
void obj_box_to_stack(s16 *out, struct Obj *obj, u16 flags, u16 index);
void load_box_oriented(s16 *out, struct Obj *obj, u32 flags, u32 offset);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
u32 tile_blocks_move(struct Obj *obj, s32 x, s32 y, s32 pos, s32 span, u8 dir, u16 *flags);
extern u8 gFrameAttrTable[];
void obj_set_cell_coord(struct Obj *obj, u32 cell, u32 arg);

/* box_overlap_xy's three tests: whether a's and b's boxes overlap along x (unk272 wide, centred
 * on x), y (unk276 deep, towards -y) and z (unk274 tall, from z + dz up). Ends count as overlap. */
static inline u32 box_overlap_x(struct Obj *a, struct Obj *b)
{
    u16 halfA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(a->unk272, 2);
    u16 halfB = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(b->unk272, 2);
    u32 hit = 0;

    if (a->x + halfA >= b->x - halfB && a->x - halfA <= b->x + halfB)
        hit = 1;
    return hit;
}

static inline u32 box_overlap_y(struct Obj *a, struct Obj *b)
{
    u32 hit = 0;

    if (a->y >= b->y - b->unk276 && a->y - a->unk276 <= b->y)
        hit = 1;
    return hit;
}

static inline u32 box_overlap_z(struct Obj *a, struct Obj *b)
{
    s32 za = a->z + a->dz;
    s32 zb = b->z + b->dz;
    u16 ha = a->unk274;
    u16 hb = b->unk274;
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
s8 zone_point_code(struct Obj *obj, struct Obj *zone, s32 margin)
{
    s16 *p = (s16 *)zone->romBox;
    s16 box[8];
    s8 code = -1;

    box[0] = *p++ * 0x10 - margin;
    box[3] = *p++ * 0x10 - margin;
    box[1] = *p++ * 0x10 + margin;
    box[2] = *p * 0x10 + margin;

    if (point_in_box(box, obj->entA, 0x7FFF, 0))
        code = 0;
    if (point_in_box(box, obj->entB, 0x7FFF, 0))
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
s8 zone_overlap_code(struct Obj *obj, struct Obj *zone, s32 margin)
{
    s16 box[8];
    s8 inRect = zone_point_code(obj, zone, margin);
    s8 result;

    if (inRect == ZONE_HIT_NONE)
        return ZONE_HIT_NONE;
    if (inRect == ZONE_HIT_A)
    {
        if (zone->z != obj->entA->z)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_B)
    {
        if (zone->z != obj->entB->z)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_BOTH)
    {
        if (zone->z != obj->entA->z && zone->z != obj->entB->z)
            return ZONE_HIT_NONE;
    }

    result = ZONE_HIT_NONE;
    obj_box_to_stack(box, zone, 0x28, 8);
    box[0] = -box[0];
    box[3] = -box[3];
    if ((u8)boxes_overlap(box, zone, obj->entA, 0, 0))
        result = ZONE_HIT_A;
    if ((u8)boxes_overlap(box, zone, obj->entB, 0, 0))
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
u32 box_hit_kind(struct Obj *owner, struct Obj *other, u16 boxFmt, u16 boxOffset, u16 kind)
{
    s16 box[8];

    if (kind == BOX_HIT_NONE)
        return 0;
    load_box_oriented(box, other, boxFmt, boxOffset);
    switch (kind)
    {
    case BOX_HIT_A:
        if ((u8)boxes_overlap_oriented(box, other, owner->tgtA, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_B:
        if ((u8)boxes_overlap_oriented(box, other, owner->tgtB, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_EITHER:
        if ((u8)boxes_overlap_oriented(box, other, owner->tgtA, box[4], box[5]))
            return 1;
        if ((u8)boxes_overlap_oriented(box, other, owner->tgtB, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_BOTH:
        if (!(u8)boxes_overlap_oriented(box, other, owner->tgtA, box[4], box[5]))
            return 0;
        if ((u8)boxes_overlap_oriented(box, other, owner->tgtB, box[4], box[5]))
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
u8 probe_body_hit(struct Obj *ctx, struct Obj *obj, s32 x, s32 y, s32 z, u8 dir, u16 *flags)
{
    s32 cornerX;
    u32 hit;

    hit = tile_blocks_move(ctx, x, y, z, obj->bodyHeight, dir, flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->bodyWidth, 2);
    cornerX = x - cornerX;
    hit = tile_blocks_move(ctx, cornerX, y - obj->bodyDepth, z, obj->bodyHeight, dir, flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->bodyWidth, 2);
    cornerX = cornerX + x;
    hit = tile_blocks_move(ctx, cornerX, y - obj->bodyDepth, z, obj->bodyHeight, dir, flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->bodyWidth, 2);
    cornerX = x - cornerX;
    hit = tile_blocks_move(ctx, cornerX, y, z, obj->bodyHeight, dir, flags);
    if ((u8)hit != 0)
        return 1;
    cornerX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->bodyWidth, 2);
    cornerX = cornerX + x;
    hit = tile_blocks_move(ctx, cornerX, y, z, obj->bodyHeight, dir, flags);
    return (u8)hit;
}

/* 1 when the two objects' boxes overlap on all three axes (x, y and z). */
u32 box_overlap_xy(struct Obj *a, struct Obj *b)
{
    u32 result = 0;

    if (box_overlap_x(a, b) && box_overlap_y(a, b) && box_overlap_z(a, b))
        result = 1;
    return result;
}

void start_move_to(struct Obj *obj, s32 x, s32 y, s32 speed, SlotFlagArg zero)
{
    s32 frames;

    if (zero.value != 0)
    {
        x += obj->x;
        y += obj->y;
    }
    obj->startX = obj->x;
    obj->startY = obj->y;
    obj->targetX = x;
    do
    {
        obj->targetY = y;
    } while (0);
    x -= obj->x;
    y -= obj->y;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x, 0x10);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y, 0x10);
    obj->zSpan = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(x * x + y * y) << 4;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zSpan, speed);
    obj->moveFrames = frames;
    obj->steps = frames;
    if ((u16)frames != 0)
    {
        obj->vx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x << 4, obj->steps);
        obj->vy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y << 4, obj->steps);
    }
    else
    {
        obj->vy = 0;
        obj->vx = 0;
    }
}

/* Starts a vertical move to height z (24.8; relative to the object's height z + dz if `relative`)
   at `speed` per frame: records start and target, the move's length and frame count, and the
   per-frame z speed (0 when the move takes no frames). The length is computed in 1/16 pixel like
   start_move_to_3d's. */
void start_move_to_b(struct Obj *obj, s32 z, s32 speed, ByteArg relative)
{
    s32 frames;

    if (relative.value != 0)
        z += obj->z + obj->dz;
    obj->zStart = obj->z + obj->dz;
    obj->zTarget = z;
    /* distance to go, in 1/16 pixel */
    z -= obj->zStart;
    z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z, 0x10);
    obj->zSpan = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(z * z) << 4;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zSpan, speed);
    obj->moveFrames = frames;
    obj->steps = frames;
    if ((u16)frames != 0)
        obj->zSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z << 4, obj->steps);
    else
        obj->zSpeed = 0;
}

/* Starts a straight move to (x, y, z) (24.8; relative to the object's position if `relative`) at
   `speed` per frame: records start and target, the move's length and frame count, and the per-frame
   velocity (all 0 when the move takes no frames). The length is computed in 1/16 pixel so the squares
   don't overflow. */
void start_move_to_3d(struct Obj *obj, s32 x, s32 y, s32 z, s32 speed, ByteArg relative)
{
    s32 frames;

    if (relative.value != 0)
    {
        x += obj->x;
        y += obj->y;
        z += obj->z + obj->dz;
    }
    obj->startX = obj->x;
    obj->startY = obj->y;
    obj->zStart = obj->z + obj->dz;
    obj->targetX = x;
    obj->targetY = y;
    obj->zTarget = z;
    /* distance to go, in 1/16 pixel */
    x -= obj->x;
    y -= obj->y;
    z -= obj->z + obj->dz;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x, 0x10);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y, 0x10);
    z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z, 0x10);
    obj->zSpan = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(x * x + y * y + z * z) << 4;
    frames = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zSpan, speed);
    obj->moveFrames = frames;
    obj->steps = frames;
    if ((u16)frames != 0)
    {
        obj->vx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x << 4, obj->steps);
        obj->vy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y << 4, obj->steps);
        obj->zSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(z << 4, obj->steps);
    }
    else
    {
        obj->zSpeed = 0;
        obj->vy = 0;
        obj->vx = 0;
    }
}

s8 wander_to_edge(struct Obj *obj, u16 dist, s32 speed)
{
    s16 *p = (s16 *)obj->romBox;
    s32 x = obj->x;
    s32 y = obj->y;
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
    obj->startX = obj->x;
    obj->startY = obj->y;
    switch (n)
    {
    case 0:
        obj->targetX = xm;
        obj->targetY = 0;
        obj->vx = obj->targetX - obj->startX;
        obj->vx = obj->vx / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        obj->vy = 0;
        break;
    case 1:
        obj->targetX = 0;
        obj->targetY = ym;
        obj->vx = 0;
        obj->vy = obj->targetY - obj->startY;
        obj->vy = obj->vy / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        break;
    case 2:
        obj->targetX = xp;
        obj->targetY = 0;
        obj->vx = obj->targetX - obj->startX;
        obj->vx = obj->vx / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        obj->vy = 0;
        break;
    case 3:
        obj->targetX = 0;
        obj->targetY = yp;
        obj->vx = 0;
        obj->vy = obj->targetY - obj->startY;
        obj->vy = obj->vy / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(step, speed);
        break;
    }
    if ((obj->vx | obj->vy) != 0)
        facing = ((u32)(u16)angle_of_vector16(obj->vx, obj->vy) + 0x10) >> 8;
    else
        facing = 0xFF;
    obj->facing = facing;
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    do {
        obj->steps = divide(step, speed);
    } while (0);
    return n;
}

/*
 * Wander state for a diagonal walk: looks at the four diagonal moves of `dist` pixels that stay inside
 * the object's romBox, picks one at random, and sets up the move (start, target, velocity, facing and
 * step count, with `speed` as the step length). Returns the chosen direction 0..3, or -1 if none fits.
 */
s8 wander_diag(struct Obj *obj, u16 dist, s32 speed)
{
    s16 *box = (s16 *)obj->romBox;
    s32 cur_x = obj->x;
    s32 cur_y = obj->y;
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
    obj->startX = obj->x;
    obj->startY = obj->y;
    switch (count)
    {
    case 0:
        obj->targetX = cur_x - reach;
        obj->targetY = cur_y - reach;
        break;
    case 1:
        obj->targetX = cur_x - reach;
        obj->targetY = cur_y + reach;
        break;
    case 2:
        obj->targetX = cur_x + reach;
        obj->targetY = cur_y - reach;
        break;
    case 3:
        obj->targetX = cur_x + reach;
        obj->targetY = cur_y + reach;
        break;
    }
    obj->vx = obj->targetX - obj->x;
    obj->vx = obj->vx / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(reach, speed);
    obj->vy = obj->targetY - obj->y;
    obj->vy = obj->vy / MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(reach, speed);
    if ((obj->vx | obj->vy) != 0)
        facing = ((u32)(u16)angle_of_vector16(obj->vx, obj->vy) + 0x10) >> 8;
    else
        facing = 0xFF;
    obj->facing = facing;
    obj->steps = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(reach, speed);
    return count;
}

/* Tests obj's boxes against other (collide_boxes). On a hit it starts a move of dist pixels away
   along the hit side (a random axis when both axes are hit) and returns the move's direction;
   otherwise it moves through wander_to_edge. Either way it updates the facing and the
   8-way sector from the velocity. */
s8 collide_react(u32 unused, struct Obj *obj, struct Obj *other, u16 dist, u16 speed, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex)
{
    u8 code;

    code = collide_boxes(obj, other, dist, chanceX, chanceY, boxFlags, boxIndex);
    if (code == COLLIDE_DIR_NONE)
        goto wander;
    dist = (u8)dist << 8;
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
            u16 *vx = (u16 *)&obj->vx;
            u16 *vy = (u16 *)&obj->vy;
            moving1 = *vx;
            moving1 |= *vy;
        }
        if (moving1 != 0)
            facing = ((u32)(u16)angle_of_vector16(obj->vx, obj->vy) + 0x10) >> 8;
        else
            facing = 0xFF;
        obj->facing = facing;
        {
            u16 *vx = (u16 *)&obj->vx;
            u16 *vy = (u16 *)&obj->vy;
            moving2 = *vx;
            moving2 |= *vy;
        }
        if (moving2 != 0)
            sector = (((u16)angle_of_vector16(obj->vx, obj->vy) + 0x1000) >> 13) & 7;
        else
            sector = -1;
        ((struct Lo3 *)&obj->sector)->lo3 = sector;
        return (s8)code;
    }

wander:
    code = wander_to_edge(obj, dist, speed);
    {
        u32 facing;
        u16 moving1;
        u16 moving2;
        s32 sector;

        {
            u16 *vx = (u16 *)&obj->vx;
            u16 *vy = (u16 *)&obj->vy;
            moving1 = *vx;
            moving1 |= *vy;
        }
        if (moving1 != 0)
            facing = ((u32)(u16)angle_of_vector16(obj->vx, obj->vy) + 0x10) >> 8;
        else
            facing = 0xFF;
        obj->facing = facing;
        {
            u16 *vx = (u16 *)&obj->vx;
            u16 *vy = (u16 *)&obj->vy;
            moving2 = *vx;
            moving2 |= *vy;
        }
        if (moving2 != 0)
            sector = (((u16)angle_of_vector16(obj->vx, obj->vy) + 0x1000) >> 13) & 7;
        else
            sector = -1;
        ((struct Lo3 *)&obj->sector)->lo3 = sector;
        return (s8)code;
    }
}

/* Picks a diagonal step of `dist` away from a collision with `other` (collide_boxes) and
 * returns its diagonal index (0: +x-y, 1: +x+y, 2: -x+y, 3: -x-y), else wanders diagonally
 * (wander_diag); then points obj's 256-step facing and 8-way sector along its velocity.
 * As written, a diagonal needs code to be both a single x bit and a single y bit, so the
 * diagonal branch is never taken and it always wanders. */
s8 collide_wander_diag(u32 unused, struct Obj *obj, struct Obj *other, u16 dist, u16 speed, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex)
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
        u16 *vx = (u16 *)&obj->vx;
        u16 *vy = (u16 *)&obj->vy;
        moving1 = *vx;
        moving1 |= *vy;
    }
    if (moving1 != 0)
        facing = ((u32)(u16)angle_of_vector16(obj->vx, obj->vy) + 0x10) >> 8;
    else
        facing = 0xFF;
    obj->facing = facing;
    {
        u16 *vx = (u16 *)&obj->vx;
        u16 *vy = (u16 *)&obj->vy;
        moving2 = *vx;
        moving2 |= *vy;
    }
    if (moving2 != 0)
        sector = (((u16)angle_of_vector16(obj->vx, obj->vy) + 0x1000) >> 13) & 7;
    else
        sector = -1;
    ((struct Lo3 *)&obj->sector)->lo3 = sector;
    return (s8)code;
}

/* Steps a z move set up by start_z_move: moves dz by zSpeed towards zTarget (sign(target - start)
 * * zSpeed) and slows zSpeed by |zRest|. Once the speed has run out and dz has reached zLimit
 * (falling to it when zRest > 0, rising to it otherwise), snaps dz to zLimit and returns 0;
 * returns 1 while still moving. */
u32 z_approach(struct Obj *obj)
{
    s32 *limitp;
    s32 dir;
    s32 dist;
    s32 speed;
    u16 *speedp;
    s32 *decelp;
    s32 dz;
    s32 limit;

    dir = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zTarget - obj->zStart, 4);
    if (dir != 0)
    {
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dir * dir);
        obj->dz += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dir * obj->zSpeed, dist);
    }
    speedp = (u16 *)&obj->zSpeed;
    decelp = &obj->zRest;
    speed = *decelp;
    if (speed < 0)
        speed = -speed;
    speed = *speedp - speed;
    *speedp = speed;
    if (*decelp > 0)
    {
        if ((s16)speed > 0)
            goto moving;
        limitp = &obj->zLimit;
        dz = obj->dz;
        limit = *limitp;
        if (dz > limit)
            goto moving;
    }
    else
    {
        if ((s16)speed > 0)
            goto moving;
        limitp = &obj->zLimit;
        dz = obj->dz;
        limit = *limitp;
        if (dz < limit)
            goto moving;
    }
    obj->dz = limit;
    return 0;
moving:
    return 1;
}

/* Picks the directions obj may step away from `other`: one roll (0-99) is checked against each
 * axis' percent chance, and an axis counts only if a step of `margin` pixels away from other
 * stays inside obj's box (obj_box_to_stack). Returns CollideDir bits, or COLLIDE_DIR_NONE. */
u8 collide_boxes(struct Obj *obj, struct Obj *other, u16 margin, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex)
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
        if (obj->x >= other->x)
        {
            if (obj->x - step >= xMin)
                dirs = COLLIDE_DIR_NEG_X;
        }
        else if (obj->x + step <= xMax)
            dirs = COLLIDE_DIR_POS_X;
    }
    if ((roll << 24) < (chanceY << 24))
    {
        if (obj->y >= other->y)
        {
            if (obj->y - step >= yMin)
                dirs |= COLLIDE_DIR_NEG_Y;
        }
        else if (obj->y + step <= yMax)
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
void random_cell_setup(struct Obj *obj, u32 callback)
{
    u8 *table;
    u8 *rec;
    u16 frame;
    u8 cell;

    table = (u8 *)obj + 0x100;
    {
        register u16 dist asm("r4") = ((u16 *)(table + 0x30))[rand_below(2, mt19937_next())];

        ((void (*)(struct Obj *, u32, u32))callback)(obj, dist, ((s16 *)table)[rand_below(4, mt19937_next())]);
    }
    {
        s32 idx = rand_below(4, mt19937_next());

        rec = obj->rec;
        frame = ((u16 *)(table + 8))[idx];
        rec[0x20] = frame;
    }
    cell = gFrameAttrTable[(((u32)obj->unk216 << 28) >> 30 << 4) + (((u32)obj->sector << 29) >> 29) + 8];
    obj_set_cell_coord(obj, cell, 0);
    ((struct Lo3 *)&obj->mode)->lo3 = 3;
}

// Returns 1 when point's position lies inside box placed around center (both in 24.8 fixed
// point, compared in whole units): box gives how far it reaches left/right in x, down/up in y
// and below/above in z, edges included.
u32 box_contains_fixed(struct Box6 *box, struct Obj *center, struct Obj *point)
{
    s32 cx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(center->x, 0x100);
    s32 cy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(center->y, 0x100);
    s32 cz = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(center->z, 0x100);
    s32 px = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(point->x, 0x100);
    s32 py = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(point->y, 0x100);
    s32 pz = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(point->z, 0x100);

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
u32 distance_xyz(struct Obj *from, struct Obj *to)
{
    s32 dx = from->x - to->x;
    s32 dy = from->y - to->y;
    s32 dz = (from->z + from->dz) - (to->z + to->dz);
    return MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
}

/* Distance between two objects in the XY plane (ignores height). */
u32 distance_xy(struct Obj *from, struct Obj *to)
{
    s32 dx = from->x - to->x;
    s32 dy = from->y - to->y;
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

u8 point_in_box(s16 *bounds, struct Obj *entry, s32 zMax, s32 zMin);
u32 boxes_overlap(s16 *bounds, struct Obj *a, struct Obj *b, s32 zAbove, s32 zBelow);
u32 boxes_overlap_oriented(s16 *box, struct Obj *a, struct Obj *b, s32 zAbove, s32 zBelow);
void obj_box_to_stack(s16 *out, struct Obj *obj, u16 flags, u16 index);
void load_box_oriented(s16 *out, struct Obj *obj, u32 flags, u32 offset);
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

u32 angle_of_vector16(s32 x, s32 y);
void start_move_to(struct Obj *obj, s32 x, s32 y, s32 speed, SlotFlagArg zero);
/* Behaviour step: turns the actor towards its owner's target, starts it moving there at its own speed
 * and remembers where it set out from; the move is then run by step_move_set_state_8 (mode 3). */
void box_contacts_aim_at_target(struct Obj *owner, struct Obj *actor, u32 *next)
{
    u8 *behavior = (u8 *)actor + 0x58;
    struct Obj *target = owner->tgtA;
    s32 dx = target->x - actor->x;
    s32 dy = target->y - actor->y;
    u32 facing;

    if ((dx | dy) != 0)
        facing = ((u32)(u16)angle_of_vector16(dx, dy) + 0x10) >> 8;
    else
        facing = 0xFF; /* already there: no direction */
    actor->facing = facing;
    start_move_to(actor, target->x, target->y, actor->speed, (u8)0);
    ((struct Obj *)(behavior - 0x58))->homeX = actor->x;
    ((struct Obj *)(behavior - 0x58))->homeY = actor->y;
    ((struct Lo3 *)&actor->mode)->lo3 = 3;
    *next = (u32)step_move_set_state_8;
}

/* Starts a random wander: random_cell_setup picks the distance and speed and moves the object with
 * wander_to_edge, then the next state is probe_then_move. */
void start_wander(u32 unused, struct Obj *obj, u32 *nextState)
{
    random_cell_setup(obj, (u32)wander_to_edge);
    *nextState = (u32)probe_then_move;
}

/* Starts a random wander move along the edge (random_cell_setup with wander_to_edge), then sets
   route_or_move_ad10 as the object's next state. */
void start_wander_edge_c888(u32 unused, struct Obj *obj, u32 *nextState)
{
    random_cell_setup(obj, (u32)wander_to_edge);
    *nextState = (u32)route_or_move_ad10;
}

/* Starts a random diagonal wander: random_cell_setup moves obj with wander_diag, then the next state is route_or_move_ac90. */
void start_wander_diag_c8f8(u32 unused, struct Obj *obj, u32 *nextState)
{
    random_cell_setup(obj, (u32)wander_diag);
    *nextState = (u32)route_or_move_ac90;
}

/* Starts a random wander that walks to the edge (wander_to_edge), then the next state is route_or_move_ac90. */
void start_wander_edge_c8f8(u32 unused, struct Obj *obj, u32 *nextState)
{
    random_cell_setup(obj, (u32)wander_to_edge);
    *nextState = (u32)route_or_move_ac90;
}

/* Starts a random diagonal wander on obj, then makes step_move_set_state_4 the next state. */
void start_wander_diag_b(u32 unused, struct Obj *obj, u32 *nextState)
{
    random_cell_setup(obj, (u32)wander_diag);
    *nextState = (u32)step_move_set_state_4;
}

/* Starts a random wander to the edge (wander_to_edge) for obj, then sets the next state to
 * step_move_set_state_4 in *nextState. */
void start_wander_b(u32 unused, struct Obj *obj, u32 *nextState)
{
    random_cell_setup(obj, (u32)wander_to_edge);
    *nextState = (u32)step_move_set_state_4;
}

/* Runs the enemy's current per-frame handler (state->handler, at 0x1A0). The handler gets the slot
   too, so it can replace itself with the next one. */
void run_state_handler(struct Obj *obj, struct State *state)
{
    u32 *handlerSlot = &state->handler;
    ((void (*)(struct Obj *, struct State *, u32 *))*handlerSlot)(obj, state, handlerSlot);
}

/* Starts a vertical move to zTo (relative to the current height when relative is set) at the given speed, capped at zLimit. zRest is set from the speed and the distance, and is at least 1. */
void start_z_move(struct Obj *obj, s32 zTo, u16 speed, u8 relative, s32 zLimit)
{
    s32 denom;
    s32 quotient;

    if (relative != 0)
        zTo += obj->z + obj->dz;
    obj->zTarget = zTo;
    obj->zStart = obj->z + obj->dz;
    obj->zLimit = zLimit;
    obj->zSpan = obj->zTarget - obj->zStart;
    obj->zSpeed = speed;
    denom = speed + 2 * obj->zSpan;
    quotient = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-speed * speed + ((denom + (s32)((u32)denom >> 31)) >> 1), denom);
    obj->zRest = -quotient;
    if (obj->zRest == 0)
        obj->zRest = 1;
}

/* One frame of vertical motion: dz is the height above z. Adds zVel to dz; while dz is above z, zVel is slowed by zRest, and the result says whether the object is still in the air. */
u32 accum_step_check(struct Obj *obj)
{
    u32 moving;
    obj->dz += obj->zVel;
    if (obj->dz > 0)
    {
        obj->zVel -= obj->zRest;
        moving = 1;
    }
    else
        moving = 0;
    return moving;
}

/* Sets the object's vertical speed (zVel, added to dz each frame) and its deceleration (zRest). */
void set_z_motion(struct Obj *obj, s32 zVel, s32 zRest)
{
    obj->zVel = zVel;
    obj->zRest = zRest;
}

/* Moves the object one step along its velocity (vx, vy) while steps are left. Returns 1 while steps
 * remain after this one, 0 once the move is done (or there were none). */
u32 sub_0813C27C(struct Obj *obj)
{
    u32 moving;
    if (obj->steps == 0)
        moving = 0;
    else
    {
        u32 remaining;
        obj->x += obj->vx;
        obj->y += obj->vy;
        remaining = obj->steps - 1;
        obj->steps = remaining;
        moving = (0u - (u16)remaining) >> 31;
    }
    return moving;
}

/* One frame of a straight-line move: adds vx/vy to x/y while steps are left. Returns 1 while the move
 * still has frames to go, 0 once it is over. */
u32 step_pos_xy(struct Obj *obj)
{
    u32 moving;
    if (obj->steps == 0)
        moving = 0;
    else
    {
        u32 left;
        obj->x += obj->vx;
        obj->y += obj->vy;
        left = obj->steps - 1;
        obj->steps = left;
        moving = (0u - (u16)left) >> 31;
    }
    return moving;
}

/* Moves the object one step along its velocity while steps remain. Returns 1 while steps are still left
 * after this one, 0 once the move is done (or had none). */
u32 step_pos_xy_b(struct Obj *obj)
{
    u32 moving;
    if (obj->steps == 0)
        moving = 0;
    else
    {
        u32 remaining;
        obj->x += obj->vx;
        obj->y += obj->vy;
        remaining = obj->steps - 1;
        obj->steps = remaining;
        moving = (0u - (u16)remaining) >> 31;
    }
    return moving;
}

u32 step_pos_xy_c(struct Obj *obj)
{
    /* Takes one step of the move: x and y go by vx and vy while steps is left, and steps counts down.
       Returns 1 while more steps remain after this one, 0 once the move is done (or was never started). */
    u32 moving;
    if (obj->steps == 0)
        moving = 0;
    else
    {
        u32 n;
        obj->x += obj->vx;
        obj->y += obj->vy;
        n = obj->steps - 1;
        obj->steps = n;
        moving = (0u - (u16)n) >> 31;
    }
    return moving;
}

/* Moves the object one step: adds its x, y and dz velocities and counts one off obj->steps.
   Returns 1 while steps are left after this one, 0 once the move is over (or there were none). */
u32 step_pos_xyz(struct Obj *obj)
{
    if (obj->steps == 0)
        return 0;
    obj->x += obj->vx;
    obj->y += obj->vy;
    obj->dz += obj->zSpeed;
    obj->steps--;
    return obj->steps != 0;
}

/* One frame of a vertical-only move: adds zSpeed to dz and counts one off obj->steps.
 * Returns 1 while steps are left after this frame, 0 once the move is over (or there were none). */
u32 pos_step_countdown_running(struct Obj *obj)
{
    if (obj->steps == 0)
        return 0;
    obj->dz += obj->zSpeed;
    obj->steps--;
    return obj->steps != 0;
}

// One frame of a planar move: adds (vx, vy) to x and y while steps are left, counting one step
// down. Returns 1 while more steps remain, 0 once the move is over (or was already over).
u32 step_pos_xy_plain(struct Obj *obj)
{
    if (obj->steps == 0)
        return 0;
    obj->x += obj->vx;
    obj->y += obj->vy;
    obj->steps--;
    return obj->steps != 0;
}
