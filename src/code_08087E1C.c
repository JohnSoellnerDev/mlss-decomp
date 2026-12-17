#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/rec.h"
#include "struct/cand_mgr.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "struct/world.h"
#include "struct/actor.h"

extern struct World *gWorld;

struct Pose
{
    u8 filler0[0x6];
    s16 unk6;
    u8 filler8[0x2];
    s16 unkA;
    u8 filler0C[0x11 - 0x0C];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 amount20;
    u8 filler21[0x40 - 0x21];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler4C[0x54 - 0x4C];
    s32 unk54;
    u8 filler58[0xE4 - 0x58];
    struct Frame *frame;
    u8 fillerE8[0x111 - 0xE8];
    u8 status111;
};

struct HalfPair
{
    s16 lo;
    s16 hi;
};

struct PoseFlags12Bit4
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

/* Actor.flags bit (FlagsBits.rebuild) the step_motion functions set when the motion is done */
#define ACTOR_FLAG_MOTION_DONE 0x20

struct RecPos
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 h;
};

/* Tries every frame entry of self against every frame entry of other until contact_face reports a
 * contact face for one pair. Returns that face, or 0 when no pair touches. */
u32 search_frame_pairs(struct Actor *self, struct Actor *other)
{
    s32 selfIdx;
    s32 otherIdx;
    s32 face;

    selfIdx = 0;
    while (selfIdx >= 0)
    {
        selfIdx = find_frame_entry((struct FrameObj *)self, selfIdx);
        otherIdx = 0;
        while (otherIdx >= 0)
        {
            otherIdx = find_frame_entry((struct FrameObj *)other, otherIdx);
            face = contact_face(self, other);
            if (face != 0)
                return face;
        }
    }
    return 0;
}

/* Returns the candidate held in obj's slot (the slot table is indexed by obj->slot + 8), or NULL
 * while the manager has no target. */
struct Rec *candidate_for_slot(struct Rec *obj)
{
    struct CandMgr *mgr = (struct CandMgr *)gWorld;

    if (mgr->target != NULL)
        return mgr->slotTab[obj->slot + 8];
    return NULL;
}

/* Returns the candidate to use for rec: the manager's current candidate, or its target when the current one
   is rec itself. Only a candidate whose flags7E bits 1-2 equal 2 counts as active; otherwise returns NULL. */
struct Rec *active_candidate(struct Rec *rec)
{
    struct CandMgr *mgr = (struct CandMgr *)gWorld;
    struct Rec *cand = mgr->cur;

    if (cand == rec)
        cand = mgr->target;
    if (cand != NULL && (cand->flags7E & 6) == 2)
        return cand;
    return NULL;
}

/* Height of the actor for its current frame: the frame's height value k6 in pixels, scaled by the
 * pose's two scale factors (unk6, unkA) when it has a pose (1/256 px), plus the actor's h. */
s32 height_from_frame_scale(struct Actor *obj)
{
    s32 height = ((struct Rec *)obj->part)->frame->k6;

    if ((struct Pose *)obj->sprite != NULL)
    {
        s32 scaled = height * ((struct Pose *)obj->sprite)->unk6 * ((struct Pose *)obj->sprite)->unkA;
        if (scaled < 0)
            scaled += 0xFF;
        height = scaled >> 8;
    }
    else
    {
        height = height << 8;
    }
    height += obj->posZ;
    return height;
}

/* Copies the actor's position (x, y, h) onto the active candidate's record, the one active_candidate() returns for the actor's data. */
void copy_pos_to_active_candidate(struct Actor *actor)
{
    struct RecPos *pos = (struct RecPos *)((u8 *)active_candidate((struct Rec *)actor->part) + 8);

    pos->x = actor->posX;
    pos->y = actor->posY;
    pos->h = actor->posZ;
}

/* Sets the actor's progress counter (its 16-bit progress field) to the given value. */
void set_progress(struct Actor *obj, s32 progress)
{
    obj->progress = progress;
}

/* Counts the actor's progress down by one while it is above zero. Returns 1 once it has reached zero, else 0. */
u32 tick_progress(struct Actor *obj)
{
    s16 *progress = &obj->progress;
    s32 value;
    u32 done;

    if (*progress > 0) {
        (*progress)--;
    }
    value = *progress;
    done = 1;
    if (value != 0) {
        done = 0;
    }
    return done;
}

/* Condition check: returns 1 once the actor's progress counter has run down to zero, else 0. */
u32 progress_is_zero(struct Actor *obj)
{
    if (obj->progress != 0)
        return 0;
    return 1;
}

/* Sets motionSpeed to speed / |delta| in 12-bit fixed point, where delta is the actor's (dx, dy, dh)
 * offset. The move's speed is scaled so that it is 'speed' per length of the offset. */
void set_speed_from_delta(struct Actor *obj, s32 speed)
{
    s32 len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(obj->dx * obj->dx + obj->dy * obj->dy + obj->dh * obj->dh);

    obj->motionSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed << 12, len);
}

/* Sets motionSpeed to 4 / divisor in 12-bit fixed point (the same as speed / |delta| below, with
 * speed 4: 0x4000 = 4 << 12), so a divisor of 0x4000 gives motionSpeed 0x1000 = 1.0. */
void sub_08087FCC(struct Actor *obj, s32 divisor)
{
    obj->motionSpeed = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, divisor);
}

/* Raises the object's height by one frame: adds the speed offsetA to heightStep and sets h to baseH plus it.
   Returns 0 while h is still below heightLimit; otherwise clamps h there, stops the speed and returns 1. */
u8 advance_height(struct Actor *obj)
{
    obj->arcHeight += obj->dhStep;
    obj->posZ = obj->baseZ + obj->arcHeight;
    if (obj->ground < obj->posZ)
        return 0;
    obj->posZ = obj->ground;
    obj->dhStep = 0;
    return 1;
}

/* Height of a parabolic arc at fraction `fraction` (0x4000 = the end) of a span `span`, from
   base height `baseHeight` with offset `offset`. A negative offset makes the arc a two-sided curve
   (sums the three squared terms); otherwise it is the single squared term. Fixed-point: 14 fraction
   bits, 8 for the square. */
s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight)
{
    if (offset < 0)
    {
        s32 scaled = span * (0x4000 - fraction);
        s32 a;
        s32 b;
        s32 c;
        s32 d;

        if (scaled < 0)
            scaled += 0x3FFF;
        a = (scaled >> 14) - offset;
        b = span - offset;
        {
            s32 sq = offset * offset;

            if (sq < 0)
                sq += 0xFF;
            c = baseHeight - (sq >> 8);
        }
        {
            s32 e = b * b;

            if (e < 0)
                e += 0xFF;
            d = c - (e >> 8);
        }
        {
            s32 e = a * a;

            if (e < 0)
                e += 0xFF;
            return d + (e >> 8);
        }
    }
    else
    {
        s32 scaled = span * fraction;
        s32 a;
        s32 e;

        if (scaled < 0)
            scaled += 0x3FFF;
        a = (scaled >> 14) - offset;
        e = a * a;
        if (e < 0)
            e += 0xFF;
        return baseHeight - (e >> 8);
    }
}

// Folds the position v into the range [lo, hi], works out two distances from its ends with
// iwram_sqrt (8.8 fixed point) and returns v in whole units. outA gets the sum of the two
// distances and outB the one from lo; both are negated when v was folded.
u32 clamp_reflect_offsets(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v)
{
    s32 flip = 0;
    s32 distHi;
    s32 distLo;

    if (v < lo)
    {
        if (v < hi)
        {
            v = lo + hi - v;
            flip = 1;
        }
        else
        {
            v = lo;
        }
    }
    else if (v < hi)
    {
        v = hi;
    }
    distHi = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)((v - hi) << 8);
    distLo = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)((v - lo) << 8);
    *outA = distLo + distHi;
    *outB = distLo;
    if (flip)
    {
        *outA = -*outA;
        *outB = -*outB;
    }
    {
        s32 r = v;

        if (r < 0)
            r += 0xFF;
        return r >> 8;
    }
}

/* Returns t, the root of y*t*t + (2x + y)*t - 2z = 0 that takes the minus sign on the square root. The square
   root and the division go through gMathRoutines (iwram_sqrt, iwram_div). */
s32 distance_step(s32 x, s32 y, s32 z)
{
    s32 halfB = (x << 1) + y;
    u32 root = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(halfB * halfB + ((z * y) << 3));
    s32 numer = -(s32)root - halfB;

    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(numer, y << 1);
}

/* Frames the object takes to rise from its base height to heightLimit, given its vertical speed (dh)
 * and gravity (offsetA). Uses distance_step. */
s32 distance_step_for_height(struct Actor *obj)
{
    return distance_step(obj->dh, obj->dhStep, obj->ground - obj->baseZ);
}

/* Velocity of length `speed` pointing along (dx, dy, dh): the delta is scaled down by 4 so the squares
 * can't overflow, each component becomes delta * speed / |delta|. Returns |delta| (in quarter units),
 * or 0 with a zero velocity when the delta is too small to move. */
s32 move_step(u16 *outX, u16 *outY, u16 *outH, s32 dx, s32 dy, s32 dh, s32 speed)
{
    s32 qx = dx;
    s32 qy = dy;
    s32 qh = dh;
    s32 dist;

    qx = qx / 4;
    qy = qy / 4;
    qh = qh / 4;
    if (qx == 0 && qy == 0 && qh == 0)
    {
        *outX = 0;
        *outY = 0;
        *outH = 0;
        return 0;
    }
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(qx * qx + qy * qy + qh * qh);
    *outX = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qx * speed, dist);
    *outY = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qy * speed, dist);
    *outH = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qh * speed, dist);
    return dist;
}

/* Scales the vector (dx, dy) to length `speed`: writes that step to *outX / *outY and returns the
   vector's length. dx and dy are quartered first so their squares stay within 32 bits (the length
   is in those quarter units); a zero vector gives a zero step and length 0. */
s32 step_vector(u16 *outX, u16 *outY, s32 dx, s32 dy, s32 speed)
{
    s32 qx = dx;
    s32 qy = dy;
    s32 length;

    qx = qx / 4;
    qy = qy / 4;
    if (qx == 0 && qy == 0)
    {
        *outX = qy;
        *outY = qy;
        return 0;
    }
    length = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(qx * qx + qy * qy);
    *outX = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qx * speed, length);
    *outY = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qy * speed, length);
    return length;
}

/* One step of a link-candidate pair: each candidate still waiting (flags7E bits 1-2 equal to 2)
   gets flags81 bit 2 set, then the object moves on to arbitrate_candidates. */
void mark_candidate_pair(struct Actor *obj)
{
    struct Rec *candA = (struct Rec *)gWorld->slots[HERO_SLOT_A];
    struct Rec *candB = (struct Rec *)gWorld->slots[HERO_SLOT_B];

    if ((candA->flags7E & 6) == 2)
    {
        u8 *flags = &candA->flags81;
        *flags |= 4;
    }
    if ((candB->flags7E & 6) == 2)
    {
        u8 *flags = &candB->flags81;
        *flags |= 4;
    }
    obj->node = (struct SpriteNode *)arbitrate_candidates;
}

/* Runs the object's step motion. When it's done (returns 0), clears the pose's bit 4, spawns the
 * placement effect 0x33 at the object's base, sets the pose mode to 1 and goes on to obj_finish_placement. */
void finish_step_and_place(struct Actor *obj)
{
    if ((u8)step_motion(obj) == 0)
    {
        set_slot_value(0x2E, -1);
        ((struct PoseFlags12Bit4 *)&((struct Pose *)obj->sprite)->flags12)->bit4 = 0;
        effect_spawn_at(0x33, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        ((struct PoseFlagsBits *)&((struct Pose *)obj->sprite)->flags12)->mode = 1;
        obj->state = obj_finish_placement;
    }
}

/* Idle state: the actor does nothing. timed_wait_step switches to it once the placement wait is over. */
void noop_state_080883dc(struct Actor *obj)
{
}

/* Counts the timer down each frame. When it reaches 1, the pose's blend amount goes back to 0x10
 * and the actor returns to the state it saved in motion_timed. */
void timed_motion_done(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 1)
    {
        ((struct Pose *)obj->sprite)->amount20 = 0x10;
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}

/* Plays the current frame's effect at the pose's base position, if the frame names one, owned by the
 * pose's filler8 slot. Then clears pose->unk54 and actor->unk4. */
void place_part_sprite(struct Actor *actor)
{
    struct Pose *pose = (struct Pose *)actor->sprite;

    if (pose->frame->count != 0) {
        u16 effectId = pose->frame->count;

        effect_spawn_at(effectId, pose->baseX / 0x100, pose->baseY / 0x100, pose->baseH / 0x100, (struct Actor *)&pose->filler8);
    }
    pose->unk54 = 0;
    actor->node = 0;
}

/* Queued task: stops the object unless its pose's status111 bit 1 is set (the record is still in use). */
void stop_unless_flagged(struct Actor *obj)
{
    struct Pose *pose = (struct Pose *)obj->sprite;
    u8 flagged = pose->status111 & 2;

    if (flagged == 0)
    {
        obj_stop((struct Actor *)pose->filler8);
        obj->node = 0;
    }
}

/* Waits for the object's index to reach 0. Then it runs callback68 if the object has one, and sets link to 0 (the index value). */
void link_index_state(struct Actor *obj)
{
    u32 index = obj->motionLeft;

    if (index == 0)
    {
        if (obj->handler68 != NULL)
            obj->handler68(obj);
        obj->anim = (const u8 *)index;
    }
}

/* Waits for the motion to finish, then plays the rebuild action (image 0x2000 for a free slot,
   0x204D otherwise) and hands the actor over to finish_rebuild. */
void start_rebuild(struct Actor *obj)
{
    step_motion(obj);
    if (obj->flags & ACTOR_FLAG_MOTION_DONE)
    {
        u32 modeBits = obj->mode & 6;

        if (modeBits == 2 || modeBits == 4)
        {
            if (((struct Rec *)obj->part)->slot == -1)
                sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
            ((struct PoseFlagsBits *)&((struct Pose *)obj->sprite)->flags12)->mode = 1;
        }
        obj->state = finish_rebuild;
    }
}

/* Advances obj's motion by motionStart * motionSpeed and moves it from the start point (low
 * halves of targetX/Y/H, in pixels) straight to the end point (high halves); with a heightLimit
 * the height follows a parabola (parabola_height) instead. Once progress passes 0x3FFF (or there
 * is no motion) obj snaps to the end point, gets its "motion done" flag and 0 is returned;
 * 1 while it is still moving. */
u8 step_motion(struct Actor *obj)
{
    s32 progress;
    s32 height;

    progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress <= 0x3FFF && obj->motionStart != 0)
    {
        obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (0x4000 - progress)) / 0x40;
        obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (0x4000 - progress)) / 0x40;
        if (obj->ground == 0)
            height = ((obj->targetZ >> 16) * progress + (s16)obj->targetZ * (0x4000 - progress)) / 0x40;
        else
            height = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
        obj->posZ = height;
        return 1;
    }
    obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
    obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
    obj->posZ = ((struct HalfPair *)&obj->targetZ)->hi << 8;
    *((u8 *)obj + 0x79) |= ACTOR_FLAG_MOTION_DONE;
    return 0;
}

/* Jump step: advances obj's motion by motionStart * motionSpeed and moves it in x/y from the
 * start point (low halves of targetX/Y, in pixels) to the end point (high halves), with the
 * height on a parabola (parabola_height). Past the end point obj stays there and keeps falling
 * until its height drops below 0: then it lands at height 0, gets its "motion done" flag and 0
 * is returned. Returns 1 while it is still in the air. */
u32 step_motion_checked(struct Actor *obj)
{
    s32 progress;
    s32 height;

    progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress <= 0x3FFF)
    {
        obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (0x4000 - progress)) / 0x40;
        obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (0x4000 - progress)) / 0x40;
        obj->posZ = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
        return 1;
    }
    obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
    obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
    height = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
    obj->posZ = height;
    if (height < 0)
    {
        /* landed */
        obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
        obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
        obj->posZ = 0;
        ((struct FlagsBits *)&obj->flags)->rebuild = 1;
        return 0;
    }
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
    return 1;
}

/* Advances obj's motion by motionStart * motionSpeed and moves it from the start point (low
 * halves of targetX/Y/H, in pixels) towards the end point (high halves) along an eased curve:
 * the distance covered is heightLimit * p^2 + offsetA * p (8.8 weights, p = progress / 0x4000).
 * Once progress passes 0x3FFF (or there is no motion) obj snaps to the end point, gets its
 * "motion done" flag and 0 is returned; 1 while it is still moving. */
u32 step_motion_scaled(struct Actor *obj)
{
    s16 *progress;
    s32 p;
    s32 dist;
    s32 dx;
    s32 dy;
    s32 dh;
    s32 quadWeight;
    s32 linWeight;

    progress = &obj->progress;
    p = *progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = *progress;
    *progress = p;
    if (p <= 0x3FFF && obj->motionStart != 0)
    {
        quadWeight = obj->ground;
        linWeight = obj->dhStep;
        dist = ((quadWeight * p) / 0x100 * p) / 0x40 + linWeight * p;
        dx = (obj->targetX >> 16) - (s16)obj->targetX;
        dy = (obj->targetY >> 16) - (s16)obj->targetY;
        dh = (obj->targetZ >> 16) - (s16)obj->targetZ;
        obj->posX = ((s16)obj->targetX << 8) + (dx * dist) / 0x4000;
        obj->posY = ((s16)obj->targetY << 8) + (dy * dist) / 0x4000;
        obj->posZ = ((s16)obj->targetZ << 8) + (dh * dist) / 0x4000;
        return 1;
    }
    obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
    obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
    obj->posZ = ((struct HalfPair *)&obj->targetZ)->hi << 8;
    *((u8 *)obj + 0x79) |= 0x20; /* FlagsBits.rebuild: the motion is done */
    return 0;
}

/* Coarse variant of step_motion: progress runs to 0x800 (motionStart * motionSpeed / 0x800 per
 * frame) and obj moves straight from the start point (low halves of targetX/Y/H, in pixels) to the
 * end point (high halves); each coordinate is the weighted sum / 8 (rounded towards 0).
 * It neither snaps to the end nor sets the "motion done" flag.
 * Returns 1 while progress is below 0x800, 0 once it got there. */
u32 step_motion_d(struct Actor *obj)
{
    s32 progress;
    s32 pos;

    progress = obj->progress;
    progress += (obj->motionStart * obj->motionSpeed) / 0x800;
    obj->timer = obj->progress;
    obj->progress = progress;

    pos = (obj->targetX >> 16) * progress + (s16)obj->targetX * (0x800 - progress);
    if (pos < 0)
        pos += 7;
    obj->posX = pos >> 3;

    pos = (obj->targetY >> 16) * progress + (s16)obj->targetY * (0x800 - progress);
    if (pos < 0)
        pos += 7;
    obj->posY = pos >> 3;

    pos = (obj->targetZ >> 16) * progress + (s16)obj->targetZ * (0x800 - progress);
    if (pos < 0)
        pos += 7;
    obj->posZ = pos >> 3;

    if (progress <= 0x7FF)
        return 1;
    return 0;
}

/* Sets obj's motion rate (motionStart) so the straight move from the start point (low halves of
 * targetX/Y/H) to the end point (high halves) runs at `speed`: rate = speed * 0x40 / distance,
 * rounded, capped at 0x4000 (the whole path in one step; also used for a zero distance).
 * Clears the "motion done" flag. */
void set_motion_start(struct Actor *obj, u32 speed)
{
    s32 dx = (obj->targetX >> 16) - (s16)obj->targetX;
    s32 dy = (obj->targetY >> 16) - (s16)obj->targetY;
    s32 dh = (obj->targetZ >> 16) - (s16)obj->targetZ;
    s32 distance = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + dh * dh);
    s32 rate;

    if (distance != 0)
        rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((speed << 6) + distance / 2, distance);
    else
        rate = 0x4000;
    if (rate > 0x4000)
        rate = 0x4000;
    obj->motionStart = rate;
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
}

/* Clamps the height offsets with clamp_reflect_offsets and stores the new height step, then starts the
 * motion at `value` over the X/Y distance plus a height term built from the clamped offsets. */
void set_motion_offsets(struct Actor *obj, u32 value)
{
    s32 outA;
    s32 outB;
    struct HalfPair *th;
    s32 lo;
    s32 hi;
    u32 clamped;
    s32 step;
    s32 dx;
    s32 dy;
    s32 sum;
    s32 root;

    th = (struct HalfPair *)&obj->targetZ;
    lo = th->lo << 8;
    hi = th->hi << 8;
    step = obj->arcHeight;
    clamped = clamp_reflect_offsets(&outA, &outB, lo, hi, step << 8);
    obj->arcHeight = clamped;
    step = (s16)clamped;
    {
        s32 key = obj->targetX;
        s32 keyHi = key >> 16;
        s16 keyLo = key;
        dx = keyHi - keyLo;
    }
    {
        s32 key = obj->targetY;
        s32 keyHi = key >> 16;
        s16 keyLo = key;
        dy = keyHi - keyLo;
    }
    sum = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((outA * (step - th->lo)) / 0x40) * outA), outB * (outB / 0x40));
    root = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + sum * sum);
    obj->motionStart = root != 0 ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((value << 6) + root / 2, root) : 0x4000;
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
    obj->dhStep = outA;
    obj->ground = outB;
}
