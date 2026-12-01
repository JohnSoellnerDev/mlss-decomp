#include "global.h"
#include "ram_routines.h"
struct RomBox
{
    s16 left;
    s16 bottom;
    s16 right;
    s16 top;
};
struct Obj
{
    u8 filler0[0x2];
    u8 facing;
    u8 filler3[0xC - 0x3];
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    u8 sector;
    u8 filler25[0x28 - 0x25];
    struct Obj *entA;
    struct Obj *entB;
    u8 filler30[0x1B4 - 0x30];
    struct RomBox *romBox;
    u8 filler1B8[0x1C0 - 0x1B8];
    s32 zSpan;
    u8 filler1C4[0x1CC - 0x1C4];
    s32 unk1CC;
    u8 filler1D0[0x200 - 0x1D0];
    struct Obj *tgtA;
    struct Obj *tgtB;
    u8 filler208[0x20D - 0x208];
    u8 flags20D;
    u8 filler20E[0x214 - 0x20E];
    u8 mode;
    u8 filler215;
    u8 unk216;
    u8 filler217[0x23E - 0x217];
    s16 speed;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 filler246[0x248 - 0x246];
    s32 zRest;
    u8 filler24C[0x258 - 0x24C];
    s32 zVel;
    u8 filler25C[0x294 - 0x25C];
    u8 *rec;
    u8 filler298[0x2C4 - 0x298];
    s32 zStart;
    s32 zLimit;
    u8 filler2CC[0x2D4 - 0x2CC];
    s32 zTarget;
    u8 filler2D8[0x2DC - 0x2D8];
    s16 zSpeed;                /* z change per frame of a z move */
    u16 steps;                 /* frames left in the current z move */
    u8 filler2E0[0x344 - 0x2E0];
    struct Actor *child;
};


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

struct ModeBits
{
    u8 mode : 3;
    u8 rest : 5;
};

struct FlagBits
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

/* The actor's sensor area at Actor + 0x100: pixel bounds of the box the active entry must stand in. */
struct SensorBox
{
    u8 filler0[0x38];
    u16 minY;
    u16 maxY;
    u16 minX;
    u16 maxX;
};

struct Owner
{
    u8 filler0[0x28];
    void *entries[0];
};

struct Actor
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 baseA;
    s32 baseB;
    u8 filler1C[0x108 - 0x1C];
    s16 modes[4];          /* flags_obj_set_mode values (low byte) */
    u8 filler110[0x128 - 0x110];
    u16 waitTimes[4];      /* random_step_pick waits one of these between moves */
    s16 stepLens[2];       /* step_toward steps one of these (in pixels) */
    u8 filler134[0x136 - 0x134];
    u8 flags136;
    u8 filler137[0x198 - 0x137];
    void *update;
    void *update2;
    void *handler;
    void *collide;
    u8 filler1A8[0x1AC - 0x1A8];
    void *afterWait;       /* the handler tick_store hands over to once waitTimer runs out */
    s8 *rect;
    s16 *sensor;
    s16 vecX;
    s16 vecY;
    u8 filler1BC[0x1D2 - 0x1BC];
    u16 waitTimer;         /* frames left, counted down by tick_store */
    u16 timer1D4;
    u8 flags1D6;
    u8 filler1D7[0x20D - 0x1D7];
    u8 flags20D;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211[0x214 - 0x211];
    u8 mode;
    u8 filler215[0x242 - 0x215];
    s16 vx;
    s16 vy;
    u8 filler246[0x25C - 0x246];
    s32 jumpFrames;        /* frames into the jump obj_jump_arc_step runs, -1 when not jumping */
    u8 filler260[0x272 - 0x260];
    u16 width;
    u16 unk274;
    u16 height;
    u8 filler278[0x294 - 0x278];
    struct ActorChild *unk294;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;           /* bit 3: a jump is under way */
    u8 flags2B6;
    u8 filler2B7[0x2BC - 0x2B7];
    s32 startX;
    s32 startY;
    s32 axisStart;
    u8 filler2C8[0x2CC - 0x2C8];
    s32 targetX;
    s32 targetY;
    s32 axisTarget;
    u8 filler2D8[0x2DC - 0x2D8];
    s16 step;
    u16 frames;
    u8 filler2E0[0x304 - 0x2E0];
    void *map;
    u8 filler308[0x33E - 0x308];
    u8 flags33E;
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

/* The 8-way facing of a sector, clockwise from up (screen y grows downwards). */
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

void load_record_fields(struct Actor *ent, u32 mode);
void load_hit_box_words(struct Actor *ent, u32 mode);
void load_hit_box_bytes(struct Actor *ent, u32 mode);
void setup_random_offset_state(void);
void run_handler_1a0(s32 arg, u8 *obj);
void run_handler_1a0_b(s32 arg, u8 *obj);
void entity_mode_49_noop(void);
void box_hit_state_d4a5(struct Owner *owner, struct Actor *obj);
u8 advance_move_step(struct Owner *owner, struct Actor *ent);
void obj_step_toward_target_08138FDC(struct Actor *obj);
void tick_store(void);
void obj_state_run_advance(void);
void child_box_state(void);
void place_child_by_stage(s32 arg, struct Obj *ent, u32 *out);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
void active_hit_state(struct Owner *owner, struct Actor *ent, void **out);
void box_hit_state_d4ed(struct Owner *owner, struct Actor *obj);
void setup_mode4_with_cell(s32 arg, struct Actor *obj, s32 *slot);
void pick_active_target(struct Owner *owner, struct Actor *obj, void **out);
u8 boxes_overlap_oriented(s16 *box, struct Actor *ent, void *entry, s32 zAbove, s32 zBelow);
void setup_mode4_with_index(s32 arg, struct Actor *obj, s32 *slot);
void run_state_handler(void);
void start_state_c189(s32 arg, struct Actor *obj);
void start_state_d385(s32 arg, struct Actor *obj);
void start_state_d405(s32 arg, struct Actor *obj);
void obj_random_offset(struct Actor *obj, u16 dir);
void random_step_pick(struct Owner *owner, struct Actor *ent, u32 *out);
u32 obj_pick_dir_toward_owner(s32 arg, struct Actor *obj);
void obj_start_move_to_target(struct Actor *obj, s32 a, s32 vx, s32 vy);
void obj_try_start_jump(struct Actor *obj);
void obj_jump_arc_step(struct Actor *obj);
void obj_pick_move_vector(struct Actor *obj, u32 dir);
u32 owner_entry(s32 arg, u32 idx);
u8 find_active_entry(struct Owner *owner, u8 *idx);
u8 point_in_box(s16 *box, void *entry, s32 a, s32 b);
s8 zone_overlap_code(struct Owner *owner, struct Actor *ent, u32 zero);
void box_contacts_aim_at_target(void);
void aim_and_box_state(struct Owner *owner, struct Actor *ent);
void aim_and_check_overlap(struct Owner *owner, struct Actor *ent);
void advance_to_next_state(void);
void enter_state_d6dc(void);
void enter_state_d8f4(void);
void random_branch_state(void);
void link_to_owner_entry(void);
u16 angle_of_vector16(s32 x, s32 y);
void obj_set_stage(struct Actor *obj, u8 stage);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
// tile_query's byte `adjust` is built straight in its stack slot (slot address first, then
// the value): a BLKmode one-byte aggregate does that (see src/code_08171CAC.c).
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);

/* Runs one frame of a z move: adds zSpeed to dz while the move has frames left, and counts one frame off. Returns 1 while the move is still running, 0 once it is over. */
u32 step_z(struct Obj *obj)
{
    if (obj->steps == 0)
        return 0;
    obj->dz += obj->zSpeed;
    obj->steps--;
    return obj->steps != 0;
}

/* Starts a move on the axis from the actor's base position (baseA + baseB) to target, over frames frames:
   stores the start and target, and sets the per-frame step to the distance / frames. With rel set, target
   is an offset from the base position. */
void start_axis_move(struct Actor *ent, s32 target, u16 frames, u8 rel)
{
    if (rel != 0)
        target += ent->baseA + ent->baseB;

    ent->frames = frames;
    ent->axisStart = ent->baseA + ent->baseB;
    ent->axisTarget = target;
    target -= ent->axisStart;
    ent->step = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(target, frames);
}

/* Moves the object one step along its (vx, vy) velocity in x and y. Returns 0 when it has no steps
   left to take; otherwise 1 while steps remain after this one, 0 once the last step is taken. */
u32 advance_move(struct Obj *obj)
{
    if (obj->steps == 0)
        return 0;
    obj->x += obj->vx;
    obj->y += obj->vy;
    obj->steps--;
    return obj->steps != 0;
}

/* Starts a straight move of the actor to (x, y) (an offset from its position when relative is set)
 * over the given number of frames: remembers start and target and sets the per-frame velocity. */
void start_move_2d(struct Actor *obj, s32 x, s32 y, u16 frames, ByteArg relative)
{
    if (relative.value != 0)
    {
        x += obj->posX;
        y += obj->posY;
    }
    obj->frames = frames;
    obj->startX = obj->posX;
    obj->startY = obj->posY;
    obj->targetX = x;
    obj->targetY = y;
    /* distance left to go, split evenly over the frames */
    x -= obj->posX;
    y -= obj->posY;
    obj->vx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x, frames);
    obj->vy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y, frames);
}

/* Returns 1 when the two actors' intervals along the axis (base position plus span) overlap, else 0. */
s32 box_overlap_check(struct Actor *a, struct Actor *b)
{
    s32 aStart = a->baseA + a->baseB;
    s32 bStart = b->baseA + b->baseB;
    s32 aSpan = a->unk274;
    s32 bSpan = b->unk274;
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
s32 heights_overlap_y(struct Actor *actor, struct Actor *other)
{
    s32 overlap = 0;

    if (actor->posY >= other->posY - other->height)
    {
        if (actor->posY - actor->height <= other->posY)
        {
            overlap = 1;
        }
    }
    return overlap;
}

/* Returns 1 when the two actors overlap on the x axis, each taking half its width to either side of its
 * position; the x counterpart of heights_overlap_y. */
s32 widths_overlap_x(struct Actor *a, struct Actor *b)
{
    s32 result;
    u16 halfA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(a->width, 2);
    u16 halfB = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(b->width, 2);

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
u32 tile_blocks_move(struct Actor *obj, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags)
{
    s32 floorZ;
    s32 stepZ;
    s32 ceilZ;
    u8 *tile;

    tile = tile_query(obj->map, x, y, &floorZ, &stepZ, &ceilZ, (u8)1, (u8)(dir != 0));
    if (hitFlags != 0)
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

static inline u8 actor_advance_move(struct Actor *ent)
{
    if (ent->frames == 0)
        return 0;
    ent->posX += ent->vx;
    ent->posY += ent->vy;
    ent->frames--;
    return ent->frames != 0;
}

/* Steps the actor's move by one frame. When the move has finished, the state (state[0]) becomes the
 * follow-on state in state[2]. */
void step_move_set_state_8(struct Owner *owner, struct Actor *ent, u32 *state)
{
    if (actor_advance_move(ent) == 0)
        state[0] = state[2];
}

/* If the actor is in a zone (zone_overlap_code != -1), its state becomes box_contacts_aim_at_target.
   Otherwise it moves one step, and when that move ends it takes the follow-on state in state[1].
   state[0] is the current state. */
void probe_then_move(struct Owner *owner, struct Actor *ent, u32 *state)
{
    if (zone_overlap_code(owner, ent, 0) != -1)
    {
        state[0] = (u32)box_contacts_aim_at_target;
        return;
    }

    if (actor_advance_move(ent) == 0)
        state[0] = state[1];
}

void box_contacts_aim_at_target(void);
/* Checks whether the owner's zone holds the actor. If so, the state moves to the hit target (state[2]). Otherwise the actor takes one step; once its move is finished, the state moves to state[1]. */
void route_or_move_ad10(struct Owner *owner, struct Actor *actor, u32 *state)
{
    if (zone_overlap_code(owner, actor, 0) != -1)
    {
        state[0] = state[2];
        return;
    }

    if (actor_advance_move(actor) == 0)
        state[0] = state[1];
}

s8 zone_point_code(struct Owner *owner, struct Actor *ent, u32 zero);
/* If the actor is in a zone (zone_point_code != -1), its state becomes state[2]. Otherwise it moves one
   step, and when that move ends it takes the follow-on state in state[1]. state[0] is the current state. */
void route_or_move_ac90(struct Owner *owner, struct Actor *ent, u32 *state)
{
    if (zone_point_code(owner, ent, 0) != -1)
    {
        state[0] = state[2];
        return;
    }

    if (actor_advance_move(ent) == 0)
        state[0] = state[1];
}

/* Takes one move step. When the move is finished, the state becomes state[1] (the follow-on
 * state). state[0] is the current state. */
void step_move_set_state_4(struct Owner *owner, struct Actor *ent, u32 *state)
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

/* Converts the three components of an integer vector (src) to 24.8 fixed point (dst): each is shifted left by 8 bits. */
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
s32 sub_0813CCC4(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1] + vecA[2] * vecB[2];
}

/* Dot product of two 2-component vectors (x, y), each component in s32. */
s32 vec2_dot(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1];
}

/* Multiplies the three s32 components at src by scale and stores them at dst (dst may be src). */
void sub_0813CCF8(s32 *src, s32 scale, s32 *dst)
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

struct Vec3
{
    s32 x;
    s32 y;
    s32 z;
};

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
void active_hit_state(struct Owner *owner, struct Actor *ent, void **nextState)
{
    u8 activeIdx[4];
    s16 box[8];
    s8 *rect;
    void *partner;

    if (find_active_entry(owner, activeIdx) == 0)
    {
        *nextState = (void *)setup_random_offset_state;
    }
    else
    {
        /* owner->entries[activeIdx[0]] */
        partner = *(void **)((u8 *)owner + 0x28 + (activeIdx[0] << 2));
        rect = ent->rect;
        /* hit box bytes in 1/16 px: x0, y0, z above, x1, y1, z below */
        box[0] = rect[0x1A] << 4;
        box[2] = rect[0x1B] << 4;
        box[4] = rect[0x1C] << 4;
        box[1] = rect[0x1D] << 4;
        box[3] = rect[0x1E] << 4;
        box[5] = rect[0x1F] << 4;
        if (boxes_overlap_oriented(box, ent, partner, box[4], box[5]) == 0)
        {
            *nextState = (void *)setup_random_offset_state;
        }
        else
        {
            *nextState = (void *)pick_active_target;
            ((struct Flags1D6Bits *)&ent->flags1D6)->bit0 = 0;
            ((struct Flags1D6Bits *)&ent->flags1D6)->bit1 = 1;
        }
    }
}

void step_toward(struct Actor *obj, void *entry, u8 snap, s32 *out);
void pair_div256(s32 *dst, s32 *src);
void pair_shl8(s32 *dst, s32 *src);
void move_handler_timed_settle(void);
/* Steps the actor along the dominant axis towards the active partner (step_toward gives the
 * step). If the box the step sweeps (plus 16 pixels around) holds the partner, it steps anyway
 * only on an odd roll above 90, else sidesteps the same distance along the other axis, in a
 * random direction. No active partner: back to setup_random_offset_state. */
void pick_active_target(struct Owner *owner, struct Actor *obj, void **out)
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
        *out = (void *)setup_random_offset_state;
        return;
    }
    sub = (struct AimSub *)((u8 *)obj + 0x58);
    partner = *(void **)((u8 *)owner + 0x28 + (activeIdx[0] << 2)); // owner->entries[activeIdx[0]]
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
    *out = (void *)move_handler_timed_settle;
    sub->collide = (void *)active_hit_state;
}

/* Picks the step (step[0] = x, step[1] = y) that moves obj one step toward target: along the axis
 * with the larger gap, or at random between two equal gaps. The step length comes from
 * obj->stepLens. With snap, an axis that didn't move keeps obj's position, and one that moved
 * takes the target's coordinate; without it, the step is added to obj's position. */
void step_toward(struct Actor *obj, void *target, u8 snap, s32 *step)
{
    s32 dx = ((struct Actor *)target)->posX - obj->posX;
    s32 dy = ((struct Actor *)target)->posY - obj->posY;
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
                step[0] = (dx << 8) * obj->stepLens[rand_below(2, mt19937_next())];
                step[1] = 0;
            }
            else if (ax < ay)
            {
                dy = dy > 0 ? 1 : -1;
                step[0] = 0;
                step[1] = (dy << 8) * obj->stepLens[rand_below(2, mt19937_next())];
            }
            else
            {
                roll = rand_below(2, mt19937_next());
                if (roll & 1)
                {
                    sign = dx > 0 ? 1 : -1;
                    step[0] = (sign << 8) * obj->stepLens[roll];
                    step[1] = 0;
                }
                else
                {
                    sign = dy > 0 ? 1 : -1;
                    step[0] = 0;
                    step[1] = (sign << 8) * obj->stepLens[roll];
                }
            }
            if (snap)
            {
                step[0] = step[0] == 0 ? obj->posX : ((struct Actor *)target)->posX;
                step[1] = step[1] == 0 ? obj->posY : ((struct Actor *)target)->posY;
            }
            return;
        }
        dx = dx > 0 ? 1 : -1;
        step[0] = (dx << 8) * obj->stepLens[rand_below(2, mt19937_next())];
        step[1] = 0;
    }
    else if (dy != 0)
    {
        dy = dy > 0 ? 1 : -1;
        step[0] = 0;
        step[1] = (dy << 8) * obj->stepLens[rand_below(2, mt19937_next())];
    }
    if (snap)
    {
        step[0] += ((struct Actor *)target)->posX;
        step[1] += ((struct Actor *)target)->posY;
    }
}

/* Sets bit 6 of the actor's child byte 0x11 and switches the actor to mode 4. */
void entity_mode_50(s32 unused, struct Actor *obj)
{
    struct ActorChild *child = obj->unk294;
    u8 *flags = &child->unk11;

    *flags = *flags | 0x40;
    ((struct ModeBits *)&obj->mode)->mode = 4;
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_0813d198(void)
{
}

/* Puts the actor in no-op mode 4: sets flags33E bit 4, makes entity_mode_49_noop its update and sets
   mode to 4. The first argument is unused. */
void entity_mode_49(s32 unused, struct Actor *obj)
{
    u8 *flags = &obj->flags33E;

    *flags = *flags | 0x10;
    obj->update = (void *)entity_mode_49_noop;
    ((struct ModeBits *)&obj->mode)->mode = 4;
}

/* Initialises an actor from record 0: loads its field words and hit box, installs
   the update dispatcher, the first state (setup_random_offset_state) and the contact
   state (active_hit_state), and sets the actor's mode to 3. */
void set_update_dispatch(s32 unused, struct Actor *obj)
{
    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->update = (void *)run_handler_1a0;
    obj->handler = (void *)setup_random_offset_state;
    obj->collide = (void *)active_hit_state;
    ((struct ModeBits *)&obj->mode)->mode = 3;
}

/* Puts the actor in its no-op dispatch: sets flags33E bit 4, reloads its record fields and hit
 * box for entry 0, points update at run_handler_1a0_b and handler and collide at
 * setup_random_offset_state, and sets mode to 3. */
void set_update_dispatch_noop(s32 unused, struct Actor *obj)
{
    u8 *flags = &obj->flags33E;

    *flags = *flags | 0x10;
    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->update = (void *)run_handler_1a0_b;
    obj->handler = (void *)setup_random_offset_state;
    obj->collide = (void *)setup_random_offset_state;
    ((struct ModeBits *)&obj->mode)->mode = 3;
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
void random_step_pick(struct Owner *owner, struct Actor *ent, u32 *handlerSlot)
{
    s32 done = 0;

    if (advance_move_step(owner, ent) == 1)
    {
        obj_step_toward_target_08138FDC(ent);
    }
    else
    {
        s32 noJump = 0;

        if (ent->jumpFrames + 1 == 0)
        {
            noJump = 1;
        }
        done = noJump;
    }
    if ((ent->flags2B5 & 8) != 0)
    {
        obj_jump_arc_step(ent);
    }
    else
    {
        s32 noJump = 0;

        if (ent->jumpFrames + 1 == 0)
        {
            noJump = 1;
        }
        done = noJump;
    }
    if (done != 0)
    {
        u32 pick = rand_below(4, mt19937_next());
        u32 off = pick << 1;
        u8 *times = (u8 *)ent->waitTimes;
        u16 wait = *(u16 *)(times + off);

        ent->waitTimer = wait;
        ((struct Flags1D6Bits *)&ent->flags1D6)->bit0 = 1;
        ((struct Flags1D6Bits *)&ent->flags1D6)->bit1 = 0;
        if (ent->waitTimer != 0)
        {
            ((struct ModeBits *)&ent->mode)->mode = 0;
            handlerSlot[0] = (u32)tick_store;
            *(u32 *)&ent->afterWait = handlerSlot[1];
        }
        else
        {
            handlerSlot[0] = handlerSlot[1];
        }
    }
}

/* Sensor wait: runs the state's handler, then while flags1D6 bit 0 is set, looks up the owner's active
 * entry and, once that entry stands inside the sensor box (any height), switches to start_state_d405. */
void box_hit_state_d4a5(struct Owner *owner, struct Actor *obj)
{
    void *entry;
    s16 bounds[8];
    u8 activeIdx;
    struct SensorBox *sensor;
    void **handler;

    handler = (void **)&obj->handler;
    ((void (*)(struct Owner *, struct Actor *, void **))*handler)(owner, obj, handler);
    if ((obj->flags1D6 & 1) != 0)
    {
        sensor = (struct SensorBox *)((u8 *)obj + 0x100);
        if (find_active_entry(owner, &activeIdx) != 0)
        {
            entry = *(void **)((u8 *)owner + 0x28 + (activeIdx << 2));
            bounds[0] = sensor->minX;
            bounds[1] = sensor->maxX;
            bounds[2] = sensor->maxY;
            bounds[3] = sensor->minY;
            if (point_in_box(bounds, entry, 0x7FFF, 0) != 0)
                obj->update = (void *)start_state_d405;
        }
    }
}

/* Update state while the active bro stands in the actor's sensor area: runs the state's handler, then
 * builds the area's pixel bounds from obj->sensor (tile minX, minY, maxX, maxY, each to its tile's
 * centre) and goes back to start_state_d385 once the bro has left it. */
void box_hit_state_d4ed(struct Owner *owner, struct Actor *obj)
{
    void *bro;
    s16 bounds[8];
    u8 broIdx;
    s16 *tile;
    s32 coord;
    void **handler;
    s16 *out;

    handler = (void **)&obj->handler;
    ((void (*)(struct Owner *, struct Actor *, void **))*handler)(owner, obj, handler);
    if ((obj->flags1D6 & 1) != 0)
    {
        if (find_active_entry(owner, &broIdx) != 0)
        {
            tile = obj->sensor;
            bro = *(void **)((u8 *)owner + 0x28 + (broIdx << 2)); /* owner->entries[broIdx] */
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
                obj->update = (void *)start_state_d385;
        }
    }
}

void start_state_d405(s32 owner, struct Actor *obj)
{
    /* Start state: loads the record and hit box fields, installs box_hit_state_d4ed as the update and
       setup_mode4_with_index as the handler and collide hooks, then runs the update once with the owner. */
    void (*fn)(s32, struct Actor *);
    load_record_fields(obj, 0x15);
    load_hit_box_bytes(obj, 0x28);
    obj->update = (void *)box_hit_state_d4ed;
    fn = (void (*)(s32, struct Actor *))box_hit_state_d4ed;
    obj->handler = (void *)setup_mode4_with_index;
    obj->collide = (void *)setup_mode4_with_index;
    fn(owner, obj);
}

/* Enters the box-hit state for an actor: loads its record and hit-box words (mode 0), sets box_hit_state_d4a5
 * as the update step, makes setup_mode4_with_cell the handler and collide callback, then runs the update once. */
void start_state_d385(s32 arg, struct Actor *obj)
{
    void (*fn)(s32, struct Actor *);

    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->update = (void *)box_hit_state_d4a5;
    fn = (void (*)(s32, struct Actor *))box_hit_state_d4a5;
    obj->handler = (void *)setup_mode4_with_cell;
    obj->collide = (void *)setup_mode4_with_cell;
    fn(arg, obj);
}

/* Marks the actor (flags33E bit 4 and flags2B6 bit 6 on), then enters its box-hit state (start_state_d385). */
void flags_then_start_d385(s32 owner, struct Actor *obj)
{
    u8 flags = obj->flags33E;
    u8 flags2B6;

    obj->flags33E = flags | 0x10;
    flags2B6 = obj->flags2B6;
    obj->flags2B6 = flags2B6 | 0x40;
    start_state_d385(owner, obj);
}

/* Sets an actor to mode 4 for a random step: picks the direction toward the owner, starts a move from its
   current cell, jumps, and stores random_step_pick as the handler in *handlerSlot. */
void setup_mode4_with_cell(s32 arg, struct Actor *obj, s32 *handlerSlot)
{
    ((struct ModeBits *)&obj->mode)->mode = 4;
    obj_random_offset(obj, (u16)obj_pick_dir_toward_owner(arg, obj));
    obj_start_move_to_target(obj, 1, obj->vecX << 8, obj->vecY << 8);
    obj_try_start_jump(obj);
    obj_step_toward_target_08138FDC(obj);
    obj_jump_arc_step(obj);
    ((struct Flags1D6Bits *)&obj->flags1D6)->bit0 = 0;
    ((struct Flags1D6Bits *)&obj->flags1D6)->bit1 = 1;
    *handlerSlot = (s32)random_step_pick;
}

/* Sets the actor's flags33E bit 4, flags136 to 1 and flags2B6 bit 6, then starts its c189 state. */
void flags_then_start_c189(s32 arg, struct Actor *obj)
{
    u8 flags = obj->flags33E;
    u8 flags2B6;

    obj->flags33E = flags | 0x10;
    obj->flags136 = 1;
    flags2B6 = obj->flags2B6;
    obj->flags2B6 = flags2B6 | 0x40;
    start_state_c189(arg, obj);
}

void setup_mode4_with_index(s32 owner, struct Actor *obj, s32 *handlerSlot)
{
    /* Puts the actor in mode 4: picks its move vector toward the owner's entry 0xFF, starts a move and a
       jump along it, clears the flags1D6 bit 0 and sets bit 1, and stores random_step_pick in *handlerSlot. */
    ((struct ModeBits *)&obj->mode)->mode = 4;
    obj_pick_move_vector(obj, owner_entry(owner, 0xFF));
    obj_start_move_to_target(obj, 1, obj->vecX << 8, obj->vecY << 8);
    obj_try_start_jump(obj);
    obj_step_toward_target_08138FDC(obj);
    obj_jump_arc_step(obj);
    ((struct Flags1D6Bits *)&obj->flags1D6)->bit0 = 0;
    ((struct Flags1D6Bits *)&obj->flags1D6)->bit1 = 1;
    *handlerSlot = (s32)random_step_pick;
}

/* Starts the c189 state: loads record 0 and hit box 0 into the actor, makes run_state_handler its update and runs
 * it once. Its handler and collide become setup_mode4_with_cell. */
void start_state_c189(s32 arg, struct Actor *obj)
{
    void (*fn)(s32, struct Actor *);

    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    obj->update = (void *)run_state_handler;
    fn = (void (*)(s32, struct Actor *))run_state_handler;
    obj->handler = (void *)setup_mode4_with_cell;
    obj->collide = (void *)setup_mode4_with_cell;
    fn(arg, obj);
}

/* Runs the actor's handler and counts timer1D4 down. Once it is 0, if the owner's active entry
 * overlaps the actor's hit box (rect[0x18..0x1D]), goes on with advance_to_next_state and then
 * aim_and_check_overlap. */
void timer_overlap_state(struct Owner *owner, struct Actor *obj)
{
    u8 activeIdx[4];
    s16 box[8];
    s32 timer;
    s8 *rect;
    void *target;
    void **handler;

    handler = (void **)&obj->handler;
    ((void (*)(struct Owner *, struct Actor *, void **))*handler)(owner, obj, handler);
    timer = obj->timer1D4;
    if (timer == 0)
    {
        if (find_active_entry(owner, activeIdx) != 0)
        {
            rect = obj->rect;
            /* owner->entries[activeIdx[0]] */
            target = *(void **)((u8 *)owner + 0x28 + (activeIdx[0] << 2));
            /* hit box bytes in 1/16 px: x0, y0, z above, x1, y1, z below */
            box[0] = rect[0x18] << 4;
            box[2] = rect[0x19] << 4;
            box[4] = rect[0x1A] << 4;
            box[1] = rect[0x1B] << 4;
            box[3] = rect[0x1C] << 4;
            box[5] = rect[0x1D] << 4;
            if (boxes_overlap_oriented(box, obj, target, box[4], box[5]) != 0)
            {
                obj->update = (void *)advance_to_next_state;
                obj->update2 = (void *)aim_and_check_overlap;
            }
        }
    }
    else
    {
        obj->timer1D4 = timer - 1;
    }
}

/* Turns the actor to face its target (the owner's active entry, else the one picked by
 * owner bit 0x208.2) in one of 8 headings, runs its handler, and once that has finished
 * (flags1D6 bit 0) checks the hit box at rect[0x30..0x35]: on overlap it links to the
 * target and branches at random, otherwise it goes on with enter_state_d6dc. */
void aim_and_check_overlap(struct Owner *owner, struct Actor *ent)
{
    u8 activeIdx[4];
    s16 box[8];
    struct AimSub *sub;
    struct Actor *target;
    s32 dx;
    s32 dy;
    s32 heading;
    s8 *hitRect;
    void **handler;

    sub = (struct AimSub *)((u8 *)ent + 0x58);
    if (find_active_entry(owner, activeIdx) == 0)
    {
        activeIdx[0] = ((u32)(*(u8 *)((u8 *)owner + 0x208)) << 29) >> 31;
    }
    target = *(struct Actor **)((u8 *)owner + 0x28 + (activeIdx[0] << 2));
    dx = target->posX - ent->posX;
    dy = target->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        /* 0x10000 units per turn, rounded to the nearest eighth. */
        heading = (((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        heading = 0xFFFF;
    }
    if (heading != (((u32)*((u8 *)ent + 0x24) << 29) >> 29))
        obj_set_stage(ent, heading);

    handler = (void **)&sub->handler;
    ((void (*)(struct Owner *, struct Actor *, void **))*handler)(owner, ent, handler);
    if ((sub->flags1D6 & 1) != 0)
    {
        /* Hit box bytes in 1/16 units: x0, y0, z above, x1, y1, z below. */
        hitRect = sub->rect + 0x30;
        ((struct ModeBits *)&ent->mode)->mode = 3;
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
        if (boxes_overlap_oriented(box, ent, target, box[4], box[5]) != 0)
        {
            sub->update = (void *)random_branch_state;
            sub->update2 = (void *)enter_state_d6dc;
            *handler = (void *)link_to_owner_entry;
            sub->collide = (void *)link_to_owner_entry;
        }
        else
        {
            sub->update = (void *)enter_state_d6dc;
        }
    }
}

/*
 * Runs the actor's handler and counts timer1D4 down. Once it is 0, if the active party member
 * stands inside the actor's zone (sensor[4..7]: left, top, right, bottom in 16 px tiles) and
 * overlaps its hit box (rect[0x18..0x1D]), goes on with advance_to_next_state and then
 * aim_and_box_state. Like timer_overlap_state, plus the zone check.
 */
void timer_overlap_state_b(struct Owner *owner, struct Actor *obj)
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

    handler = (void **)&obj->handler;
    ((void (*)(struct Owner *, struct Actor *, void **))*handler)(owner, obj, handler);
    timer = obj->timer1D4;
    if (timer == 0)
    {
        if (find_active_entry(owner, activeIdx) != 0)
        {
            zone = obj->sensor;
            target = *(void **)((u8 *)owner + 0x28 + (activeIdx[0] << 2));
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
                rect = obj->rect;
                bp[0] = rect[0x18] << 4;
                bp[2] = rect[0x19] << 4;
                bp[4] = rect[0x1A] << 4;
                bp[1] = rect[0x1B] << 4;
                bp[3] = rect[0x1C] << 4;
                bp[5] = rect[0x1D] << 4;
                if (boxes_overlap_oriented(bp, obj, target, bp[4], bp[5]) != 0)
                {
                    obj->update = (void *)advance_to_next_state;
                    obj->update2 = (void *)aim_and_box_state;
                }
            }
        }
    }
    else
    {
        obj->timer1D4 = timer - 1;
    }
}

// Aims an enemy at its target, the owner's entry from find_active_entry (else the owner's byte 0x208
// bit 2), and runs its handler. Once the enemy has noticed the player (flags1D6 bit 0), it checks the
// sensor box for the target and then the hit box for an overlap; on an overlap it links to the owner's
// entry, otherwise it goes on to enter_state_d8f4.
void aim_and_box_state(struct Owner *owner, struct Actor *ent)
{
    u8 entryIdx[4];
    s16 box[8];
    struct AimSub *sub;
    register struct Actor *target asm("r6");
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
        entryIdx[0] = ((u32)(*(u8 *)((u8 *)owner + 0x208)) << 29) >> 31;
    }
    target = *(struct Actor **)((u8 *)owner + 0x28 + (entryIdx[0] << 2));
    dx = target->posX - ent->posX;
    dy = target->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        heading = (((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        heading = 0xFFFF;
    }
    if (heading != (((u32)*((u8 *)ent + 0x24) << 29) >> 29))
        obj_set_stage(ent, heading);

    handler = (void **)&sub->handler;
    ((void (*)(struct Owner *, struct Actor *, void **))*handler)(owner, ent, handler);
    if ((sub->flags1D6 & 1) != 0)
    {
        sensor = sub->sensor;
        target = *(struct Actor **)((u8 *)owner + 0x28 + (entryIdx[0] << 2));
        boxPtr = box;
        v = sensor[4];
        boxPtr[0] = (v << 4) + 8;
        v = sensor[5];
        boxPtr[3] = (v << 4) + 8;
        v = sensor[6];
        boxPtr[1] = (v << 4) + 8;
        v = sensor[7];
        boxPtr[2] = (v << 4) + 8;
        ((struct ModeBits *)&ent->mode)->mode = 3;
        if (point_in_box(box, target, 0x7FFF, 0) != 0)
        {
            rect = sub->rect;
            box[0] = rect[0x30] << 4;
            box[2] = rect[0x31] << 4;
            box[4] = rect[0x32] << 4;
            box[1] = rect[0x33] << 4;
            box[3] = rect[0x34] << 4;
            box[5] = rect[0x35] << 4;
            if (boxes_overlap_oriented(box, ent, target, box[4], box[5]) != 0)
            {
                sub->update = (void *)random_branch_state;
                sub->update2 = (void *)enter_state_d8f4;
                *handler = (void *)link_to_owner_entry;
                sub->collide = (void *)link_to_owner_entry;
                return;
            }
        }
        sub->update = (void *)enter_state_d8f4;
    }
}

/* Runs the actor's handler and counts timer1D4 down. Once it is 0, if the owner's active entry
 * overlaps the actor's hit box (rect[0x18..0x1D]), sets flags1D6 bit 1 (clearing bit 0) and goes
 * on with obj_state_run_advance, then child_box_state, with place_child_by_stage as the handler.
 * Like timer_overlap_state, with other follow-up states. */
void timer_overlap_state_c(struct Owner *owner, struct Actor *obj)
{
    u8 activeIdx[4];
    s16 box[8];
    s8 *rect;
    void *target;
    void **handler;
    s32 timer;

    handler = (void **)&obj->handler;
    ((void (*)(struct Owner *, struct Actor *, void **))*handler)(owner, obj, handler);
    timer = obj->timer1D4;
    if (timer == 0)
    {
        if (find_active_entry(owner, activeIdx) != 0)
        {
            /* owner->entries[activeIdx[0]] */
            target = *(void **)((u8 *)owner + 0x28 + (activeIdx[0] << 2));
            /* hit box bytes in 1/16 px: x0, y0, z above, x1, y1, z below */
            rect = obj->rect;
            box[0] = rect[0x18] << 4;
            box[2] = rect[0x19] << 4;
            box[4] = rect[0x1A] << 4;
            box[1] = rect[0x1B] << 4;
            box[3] = rect[0x1C] << 4;
            box[5] = rect[0x1D] << 4;
            if (boxes_overlap_oriented(box, obj, target, box[4], box[5]) != 0)
            {
                ((struct Flags1D6Bits *)&obj->flags1D6)->bit0 = 0;
                ((struct Flags1D6Bits *)&obj->flags1D6)->bit1 = 1;
                obj->update = (void *)obj_state_run_advance;
                obj->update2 = (void *)child_box_state;
                *handler = (void *)place_child_by_stage;
                return;
            }
        }
    }
    else
    {
        obj->timer1D4 = timer - 1;
    }
}
void obj_set_cell_coord(void *obj, u32 cell, u32 arg);
void flags_obj_set_mode(void *obj, s32 mode);
void set_half_23e(void *obj, s32 v);
void obj_set_active(void *obj, u32 on);
void obj_set_sprite_link(void *obj, u32 link);
void obj_set_or_add_pos(void *obj, s32 x, s32 y, s32 z, u32 copy, u32 add);
void tick_body_timer(void);
void move_toward_partner(void);
/* Puts ent's child (its aim part) just outside ent, on the side ent's sector faces, and picks one of the
 * child's four modes and speeds at random. Its wait (waitTimes[pick]) runs first: with none the child's
 * next update runs at once, otherwise it moves toward its partner when the wait is over. */
void place_child_by_stage(s32 arg, struct Obj *ent, u32 *out)
{
    struct Actor *child = ent->child;
    struct AimSub *sub = (struct AimSub *)((u8 *)child + 0x58);
    struct ActorParams *params = (struct ActorParams *)((u8 *)child + 0x100);
    u16 pick;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    pick = rand_below(4, mt19937_next());
    ((struct FlagBits *)&ent->flags20D)->bit2 = 0;
    obj_set_cell_coord(child, 8, ((u32)ent->sector << 29) >> 30);
    flags_obj_set_mode(child, (s8)child->modes[pick]);
    set_half_23e(child, params->speeds[pick]);
    obj_set_active(child, 1);
    obj_set_sprite_link(child, 1);
    ((struct ModeBits *)&child->mode)->mode = 1;
    ((struct FlagBits *)&child->flags210)->bit3 = 0;
    ((struct FlagBits *)&child->flags20D)->bit3 = 0;
    ((struct FlagBits *)&child->flags20D)->bit5 = 0;
    ((struct FlagBits *)&child->flags20D)->bit6 = 0;
    spawnX = ent->x;
    spawnY = ent->y;
    spawnZ = ent->z + ent->dz + 0x600;
    switch (((u32)ent->sector << 29) >> 29)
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
    obj_set_or_add_pos(child, spawnX, spawnY, spawnZ, 1, 0);
    obj_set_cell_coord(ent, (((u32)ent->sector << 29) >> 30) + 4, 0);
    ((struct ModeBits *)&ent->mode)->mode = 1;
    sub->waitTimer = params->waitTimes[pick];
    if (sub->waitTimer != 0)
    {
        *out = (u32)tick_body_timer;
        ent->child->afterWait = (void *)move_toward_partner;
    }
    else
    {
        sub->update = sub->update2;
        ((void (*)(s32, struct Obj *))sub->update)(arg, ent);
    }
}
