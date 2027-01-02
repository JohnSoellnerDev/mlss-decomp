/* What all battle actors share: planned jumps, straight lines and glides, the contacts, starting an enemy's
 * attack, going home after it, being defeated. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/bros/flee.h"
#include "battle/bros/shell.h"
#include "battle/damage.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/script.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* the way home of a beaten hero */
enum HopHomeWork
{
    HOP_HOME_LEFT = 3 /* hops, then the frames until it gets up */
};

static void actor_walk_home_step(Actor *obj);
static void hero_hop_home(Actor *obj);
static void hero_hop_home_step(Actor *obj);

static s32 fall_frames(s32 speed, s32 accel, s32 distance);
static void actor_set_glide_frames(Actor *obj, s32 frames);
static void enemy_wait_attack(Actor *obj);
static void enemy_go_home_wait(Actor *obj);
static void enemy_defeat_when_down(TaskNode *task);
static void enemy_defeated_wait(Actor *obj);
static void enemy_defeat_land(TaskNode *task);
static void enemy_defeat_effect(TaskNode *task);

static void actor_play_timed_wait(Actor *obj);
static void hero_hop_home_wait(Actor *obj);
static void hero_defeated_wait(Actor *obj);
static void hero_drop_back(Actor *obj);
static void hero_drop_back_land(Actor *obj);
static void heroes_in_front_start(TaskNode *task);

s32 jump_velocity(s16 *outVx, s16 *outVy, s16 *outVh, s32 dx, s32 dy, s32 height, s32 rise, s32 speed,
                  s32 damping, s32 *outLandFrame)
{
    s32 dist = gSqrt(dx * dx + dy * dy);

    /* what a start speed of 1.0 covers in all frames */
    s32 accel;
    s32 fallPart = (rise * (rise / 2)) / 2 - (rise * (height / 2)) / 2;
    s32 apex = rise + gSqrt(fallPart) * 2;
    s32 pathSq = ((apex * (apex / 2)) / 2) + (dist * (dist / 4)) / 4;
    s32 path = gSqrt(pathSq) * 4;

    *outVh = DIV((speed * apex) * 2 + (path >> 1), path);
    s32 frames = DIV(path + speed / 2, speed);
    s32 way = 0;

    s32 framesLeft = frames;
    do
    {
        s32 frameSpeed = 0x4000;

        for (s32 i = 0; i < framesLeft; i++)
            frameSpeed = (frameSpeed * damping) / 256;
        way += frameSpeed;
        framesLeft--;
    } while (framesLeft != 0);

    *outVx = DIV((dx << 14) + way / 2, way);
    *outVy = DIV((dy << 14) + way / 2, way);
    s32 frameProduct = frames * (frames + 1);
    accel = DIV(2 * (height - *outVh * frames) + frameProduct / 2, frameProduct);

    if (outLandFrame != NULL)
        *outLandFrame = fall_frames(*outVh, accel, height);

    return accel;
}

/* ==========================================================================
 * Jumps and straight moves between points
 * ========================================================================== */

/* The same with a rise above the higher end, of which high jumps get less (rise^(3/4)). */
s32 plan_jump_deltas_damped(s16 *outVx, s16 *outVy, s16 *outVh, s32 dx, s32 dy, s32 height, s32 rise,
                            s32 speed, s32 damping, s32 *outLandFrame)
{
    s32 dist = gSqrt(dx * dx + dy * dy);

    /* a start above the ground adds to the rise */
    if (height > 0)
        rise += height;
    rise = gSqrt(rise * ((rise * (rise / ONE_PIXEL)) / 256));
    rise = gSqrt(rise << 14);

    s32 fallPart;
    s32 apex;
    s32 pathSq;
    s32 path;
    s32 frames;
    s32 way;

    /* what a start speed of 1.0 covers in all frames */
    s32 framesLeft;
    s32 i;
    s32 frameSpeed;
    s32 frameProduct;
    s32 accel;

    /* the peak of the jump: the rise, and the fall from it */
    fallPart = (rise * (rise / 2)) / 2 - (rise * (height / 2)) / 2;
    apex = rise + gSqrt(fallPart) * 2;
    pathSq = ((apex * (apex / 2)) / 2) + (dist * (dist / 4)) / 4;
    path = gSqrt(pathSq) * 4;
    *outVh = DIV((speed * apex) * 2 + (path >> 1), path);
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
    accel = DIV(2 * (height - *outVh * frames) + frameProduct / 2, frameProduct);

    /* the landing frame is worked out only when the caller asks for it */
    if (outLandFrame != NULL)
        *outLandFrame = fall_frames(*outVh, accel, height);

    return accel;
}

/* Plans a jump like jump_velocity, but only its height: returns the acceleration and puts the start speed
 * into *outVelH. */
s32 plan_jump_axis(s32 *outLandFrame, s32 *outVelH, s32 distance, s32 height, s32 peak, s32 speed)
{
    s32 rise = gSqrt((peak * (peak / 2)) / 2 - (peak * (height / 2)) / 2);
    s32 apex = peak + rise * 2;
    s32 path = gSqrt((apex * (apex / 2)) / 2 + (distance * (distance / 4)) / 4);
    s32 gravity;

    *outVelH = DIV(speed * apex * 16 + path / 2, path) << 3;
    s32 frames = DIV(path * 4 + speed / 2, speed);
    s32 frameProduct = frames * (frames + 1);
    gravity = DIV((height * 256 - *outVelH * frames) * 2 + frameProduct / 2, frameProduct);
    *outLandFrame = fall_frames(*outVelH, gravity, height);
    return gravity;
}

/* One frame of a straight line: the part progress / motionLeft of the way that is left. Returns 1 at its
 * end. */
bool motion_step(Actor *m)
{
    s32 left = m->motionLeft;
    s32 dx = m->targetX - m->pos.x;
    s32 dy = m->targetY - m->pos.y;
    s32 dh = m->targetZ - m->pos.z;
    s32 step = m->progress;
    if (left < step)
        step = left;

    if (dx != 0)
        m->pos.x += DIV(dx * step, left);
    if (dy != 0)
        m->pos.y += DIV(dy * step, left);
    if (dh != 0)
        m->pos.z += DIV(dh * step, left);

    m->motionLeft -= step;
    if (m->motionLeft != 0)
        return false;

    return true;
}

/* Starts a straight line to the target, which is an offset unless arrived is set. It takes motionStart
 * frames, or as many as motionSpeed needs. */
void start_motion(Actor *m)
{
    s32 index = m->motionStart << 8;
    s32 tx = m->targetX;
    s32 ty = m->targetY;
    s32 th = m->targetZ;

    /* the target was given as an offset from the position */
    if (!m->arrived)
    {
        tx += m->pos.x;
        ty += m->pos.y;
        th += m->pos.z;
    }

    m->targetX = tx;
    m->targetY = ty;
    m->targetZ = th;

    /* no time given: the frames come from the distance and the speed */
    if (index == 0)
    {
        tx = (tx - m->pos.x) / 4;
        ty = (ty - m->pos.y) / 4;
        th = (th - m->pos.z) / 4;
        s32 len = gSqrt(tx * tx + ty * ty + th * th);
        index = DIV(len << 6, m->motionSpeed / 16);
    }

    /* the move starts now and has not arrived yet */
    m->motionLeft = index;
    m->arrived = 0;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->progress = 0x100;
}

/* The same on the ground. */
s32 set_velocity_2d(s16 *outX, s16 *outY, s32 dx, s32 dy, s32 speed)
{
    s32 length;

    dx /= 4;
    dy /= 4;
    if (dx == 0 && dy == 0)
    {
        *outX = 0;
        *outY = 0;
        return 0;
    }

    length = gSqrt(dx * dx + dy * dy);
    *outX = DIV(dx * speed, length);
    *outY = DIV(dy * speed, length);
    return length;
}

/* Sets the velocity to `speed` in the direction (dx, dy, dh); returns the distance / 4. The distances are
 * taken / 4 so that their squares don't overflow. */
s32 set_velocity_3d(s16 *outX, s16 *outY, s16 *outH, s32 dx, s32 dy, s32 dh, s32 speed)
{
    s32 dist;

    dx /= 4;

    dy /= 4;
    dh /= 4;
    if (dx == 0 && dy == 0 && dh == 0)
    {
        *outX = 0;
        *outY = 0;
        *outH = 0;
        return 0;
    }

    dist = gSqrt(dx * dx + dy * dy + dh * dh);
    *outX = DIV(dx * speed, dist);
    *outY = DIV(dy * speed, dist);
    *outH = DIV(dh * speed, dist);
    return dist;
}

s32 actor_fall_frames(Actor *obj)
{
    return fall_frames(obj->dh, obj->dhStep, obj->ground - obj->baseZ);
}

/* Frames until something with this speed and acceleration has moved by `distance` (the later root of the
 * quadratic equation). */
static s32 fall_frames(s32 speed, s32 accel, s32 distance)
{
    s32 halfB = speed * 2 + accel;
    u32 root = gSqrt(halfB * halfB + (distance * accel) * 8);
    s32 numer = -root - halfB;

    return DIV(numer, accel << 1);
}

/* Works out the curve of a jump from height lo to height hi over the peak v: outA gets the square roots of
 * fall and rise added up, outB that of the rise, both negative for a curve that hangs through. Returns the
 * peak in pixels, at least the higher end. */
u32 arc_through_peak(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v)
{
    s32 flip = 0;

    /* a peak below both heights is mirrored above them, and the curve is flipped */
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

    /* the square roots of the distances from the peak to both heights */
    s32 distHi = gSqrt((v - hi) << 8);
    s32 distLo = gSqrt((v - lo) << 8);
    *outA = distLo + distHi;
    *outB = distLo;

    /* a mirrored curve gets negative values */
    if (flip)
    {
        *outA = -*outA;
        *outB = -*outB;
    }

    return v / 256;
}

/* Height on a jump's curve at `fraction` (PATH_END: the end) of the way. span and offset are the square roots
 * of the fall and rise around its top; a negative offset turns the curve upside down. */
s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight)
{
    if (offset < 0)
    {
        s32 rest = span * (PATH_END - fraction) / PATH_END - offset;
        s32 top = span - offset;

        return baseHeight - offset * offset / 256 - top * top / 256 + rest * rest / 256;
    }
    else
    {
        s32 rest = span * fraction / PATH_END - offset;

        return baseHeight - rest * rest / 256;
    }
}

/* One frame of a jump that start_jump_to_point has set up; progress counts down from PATH_END. Returns true
 * at its end. */
bool glide_step_to_base(Actor *mover)
{
    mover->progress -= mover->motionSpeed;

    if (mover->progress > 0)
    {
        s32 remaining = mover->progress;

        mover->pos.x = mover->targetX - (mover->dx * remaining) / 4096;
        mover->pos.y = mover->targetY - (mover->dy * remaining) / 4096;
        mover->pos.z = mover->dhStep != 0 ? parabola_height(PATH_END - remaining, mover->dhStep,
                                                            mover->ground, mover->targetZ)
                                          : mover->targetZ - (mover->dh * remaining) / 4096;
        return false;
    }

    mover->pos.x = mover->targetX;
    mover->pos.y = mover->targetY;
    mover->pos.z = mover->dhStep != 0
                       ? parabola_height(PATH_END, mover->dhStep, mover->ground, mover->targetZ)
                       : mover->targetZ;
    mover->progress = 0;
    return true;
}

/* Starts a jump of 32 frames to (x, y, z), in pixels, over the height peakH; with a lower peakH it is a
 * straight line. The shape of the arc: ground is the square root of the rise, dhStep that of the rise plus
 * that of the fall (0: a straight line). */
void start_jump_to_point(Actor *obj, s32 x, s32 y, s32 z, s32 peakH)
{
    x <<= 8;
    y *= ONE_PIXEL;
    z <<= 8;
    peakH <<= 8;

    obj->targetX = x;
    obj->targetY = y;
    obj->dx = (x - obj->pos.x) / 4;
    obj->dy = (y - obj->pos.y) / 4;

    if (peakH < z || peakH < obj->pos.z)
    {
        obj->targetZ = z;
        obj->dh = (z - obj->pos.z) / 4;
        obj->dhStep = 0;
    }
    else
    {
        obj->targetZ = peakH;
        obj->dh = 0;
        arc_through_peak(&obj->dhStep, &obj->ground, obj->pos.z, z, obj->targetZ);
    }

    obj->progress = PATH_END;
    actor_set_glide_frames(obj, 32);
}

/* ==========================================================================
 * Where two hit boxes touch
 * ========================================================================== */

/* Where the hit box of the other one touches one's own (enum ContactFace). Each axis gives the gap between
 * the boxes and how fast they close; the axis with the shortest time to contact wins. */
static s32 contact_face(Actor *obj, Actor *other)
{
    s8 *selfBox = &obj->boxMinX;
    s8 *otherBox = &other->boxMinX;
    s32 face;
    s32 selfRight;
    s32 selfLeft;
    s32 otherRight;
    s32 otherLeft;
    s32 newFace;

    /* a flipped sprite has its box mirrored */
    if (obj->sprite->flipX)
    {
        selfRight = -selfBox[0];
        selfLeft = -selfBox[1];
    }
    else
    {
        selfRight = selfBox[1];
        selfLeft = selfBox[0];
    }

    if (other->sprite->flipX)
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
    s32 gap = (other->baseX + otherLeft * ONE_PIXEL) - (obj->baseX + selfRight * ONE_PIXEL);
    s32 approach = (other->baseX - obj->baseX) - (other->pos.x - obj->pos.x);

    if (gap >= 0)
    {
        face = FACE_RIGHT;
    }
    else
    {
        gap = (obj->baseX + selfLeft * ONE_PIXEL) - (other->baseX + otherRight * ONE_PIXEL);
        approach = -approach;
        face = FACE_NONE;
        if (gap >= 0)
            face = FACE_LEFT;
    }

    /* the boxes are still too far apart to touch on this axis */
    if (face != FACE_NONE && gap > approach)
        return 0;

    /* y */
    s32 newGap = (other->baseY + otherBox[4] * ONE_PIXEL) - (obj->baseY + selfBox[5] * ONE_PIXEL);
    s32 newApproach = (other->baseY - obj->baseY) - (other->pos.y - obj->pos.y);

    if (newGap >= 0)
    {
        newFace = FACE_FRONT;
    }
    else
    {
        newGap = (obj->baseY + selfBox[4] * ONE_PIXEL) - (other->baseY + otherBox[5] * ONE_PIXEL);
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
    newGap = (other->baseZ + otherBox[2] * ONE_PIXEL) - (obj->baseZ + selfBox[3] * ONE_PIXEL);
    newApproach = (other->baseZ - obj->baseZ) - (other->pos.z - obj->pos.z);

    if (newGap >= 0)
    {
        newFace = FACE_TOP;
    }
    else
    {
        newGap = (obj->baseZ + selfBox[2] * ONE_PIXEL) - (other->baseZ + otherBox[3] * ONE_PIXEL);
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

/* ==========================================================================
 * Enemy attacks and the way home
 * ========================================================================== */

/* Swings back to its home position (x and height) on a damped spring. */
static void actor_spring_home(Actor *obj)
{
    s32 pullX = (obj->part->homeX - obj->baseX) / 32;
    s32 pullH = (obj->part->homeZ - obj->baseZ) / 32;

    obj->dx += pullX;
    obj->dh += pullH;
    obj->dx = (obj->dx * 242) / 256;
    obj->dh = (obj->dh * 242) / 256;
    obj->pos.x += obj->dx;
    obj->pos.z += obj->dh;

    if (obj->dx * obj->dx + pullX * pullX <= 0x40 && obj->dh * obj->dh + pullH * pullH <= 64)
    {
        obj->pos.x = obj->part->homeX;
        obj->pos.z = obj->part->homeZ;
        obj->state = NULL;
    }
}

/* Starts attack `index` of the enemy's template on `target`. Everything attached to the enemy and the
 * other parts of its ring do the attack's damage, too. */
void enemy_start_attack(Actor *obj, Actor *target, u32 index)
{
    /* only enemies attack */
    if (obj->side != SIDE_ENEMY)
        return;

    /* the bros may dodge this attack */
    gWorld->canDodge = 1;
    obj->target = target;
    obj->hitMario = 0;
    obj->hitLuigi = 0;
    EnemyAttack *attack = &obj->part->tmpl->attacks[index];

    s32 unset;
    unset =
        (attack->attack.hitFlags & (ATTACK_HITS_AGAIN | ATTACK_HURTS)) ^ (ATTACK_HITS_AGAIN | ATTACK_HURTS);
    obj->hitOnce = unset >> 5;
    obj->skipHurt = unset >> 6;
    obj->attack = &attack->attack;

    ActorPart *part = obj->part;
    if (part != NULL && (&part->body == obj || obj->attached))
    {
        Actor *child2 = part->body.child;

        for (; child2 != NULL; child2 = child2->child)
        {
            if (child2->attached)
                child2->attack = &attack->attack;
        }

        ActorPart *cur = part->link;
        if (cur != NULL && cur != part)
        {
            do
            {
                cur->body.attack = &attack->attack;

                child2 = cur->body.child;
                for (; child2 != NULL; child2 = child2->child)
                {
                    if (child2->attached)
                        child2->attack = &attack->attack;
                }

                cur = cur->link;
            } while (cur != part);
        }
    }

    /* the part remembers which attack runs */
    obj->part->attackIndex = index;
    obj->onEnd = actor_end_attack;
    obj->onHit = enemy_go_home;
    obj->work[ARG_DELAY] = attack->delay;
    obj->work[ARG_SPEED] = attack->speed;
    obj->work[ARG_X] = attack->x;

    /* a status kept from before is not cleared */
    if (obj->keepStatus != 0)
        obj->keepStatus = 0;
    else
    {
        obj->hitStatus = 0;
        obj->statusArg = 0;
        obj->statusExtra = 0;
    }

    /* the dodge signs show the attack, and its pictures are loaded */
    dodge_signs_show_attack(obj);
    load_attack_sprites(obj);
    obj->state = enemy_wait_attack;
}

/* The same for this object only: the rest of the enemy stays as it is. */
void enemy_start_attack_alone(Actor *obj, Actor *target, s32 index)
{
    if (obj->side != SIDE_ENEMY)
        return;

    gWorld->canDodge = 1;
    obj->target = target;
    obj->hitMario = 0;
    obj->hitLuigi = 0;
    EnemyAttack *attack = &obj->part->tmpl->attacks[index];

    s32 unset;
    unset =
        (attack->attack.hitFlags & (ATTACK_HITS_AGAIN | ATTACK_HURTS)) ^ (ATTACK_HITS_AGAIN | ATTACK_HURTS);
    obj->hitOnce = unset >> 5;
    obj->skipHurt = unset >> 6;
    obj->attack = &attack->attack;

    /* the part remembers the attack; when it hits, the enemy goes home */
    obj->part->attackIndex = index;
    obj->onEnd = actor_end_attack;
    obj->onHit = enemy_go_home;
    obj->work[ARG_DELAY] = attack->delay;
    obj->work[ARG_SPEED] = attack->speed;
    obj->work[ARG_X] = attack->x;

    /* a kept status stays this time, otherwise it is cleared */
    if (obj->keepStatus != 0)
        obj->keepStatus = 0;
    else
    {
        obj->hitStatus = 0;
        obj->statusArg = 0;
        obj->statusExtra = 0;
    }

    /* the sprites of the attack are loaded, then the enemy waits for it */
    load_attack_sprites(obj);
    obj->state = enemy_wait_attack;
}

/* Turns toward its home position and walks there; when it is there already, goes back to the state it had
 * before. */
void actor_walk_home(Actor *obj)
{
    set_velocity_3d(&obj->dx, &obj->dy, &obj->dh, obj->part->homeX - obj->baseX,
                    obj->part->homeY - obj->baseY, obj->part->homeZ - obj->baseZ, Q8(2.0));

    if (obj->dx == 0 && obj->dy == 0 && obj->dh == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->sprite->flipX = 0;
        obj->handlers[CONTACT_BODY] = NULL;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
    else
    {
        if (obj->part->id == PART_ID_MARIO &&
            (obj->sprite->spriteId | ((obj->sprite->bank + 1) << 12)) != SPRITE_MARIO_WALK)
            sprite_set_action(obj, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        if (obj->part->id == PART_ID_LUIGI &&
            (obj->sprite->spriteId | ((obj->sprite->bank + 1) << 12)) != SPRITE_LUIGI_WALK)
            sprite_set_action(obj, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);
        if (obj->dx < 0)
            obj->sprite->flipX = 1;

        obj->state = actor_walk_home_step;
    }
}

/* One step home. It is there once a step no longer brings it closer (the distances are in 1/16 units, their
 * squares would overflow). */
static void actor_walk_home_step(Actor *obj)
{
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    s32 nextH = obj->baseZ + obj->dh;
    obj->pos.z = nextH;

    ActorPart *part = obj->part;
    s32 targetX = part->homeX;
    s32 nextDx = (obj->pos.x - targetX) / 16;
    s32 nextDy = (obj->pos.y - part->homeY) / 16;
    s32 nextDh = (nextH - part->homeZ) / 16;
    s32 baseDx = (obj->baseX - targetX) / 16;

    s32 baseDy = (obj->baseY - part->homeY) / 16;
    s32 baseDh = (obj->baseZ - part->homeZ) / 16;
    if (nextDx * nextDx + nextDy * nextDy + nextDh * nextDh >=
        baseDx * baseDx + baseDy * baseDy + baseDh * baseDh)
    {
        obj->pos.x = targetX;
        obj->pos.y = part->homeY;
        obj->pos.z = part->homeZ;
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->sprite->flipX = 0;
        obj->handlers[CONTACT_BODY] = NULL;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Takes an enemy out of the battle. Does nothing for heroes, for what is out already and while the part stays
 * up in spite of its last hit. Returns true when it is out. */
bool enemy_defeat(Actor *obj)
{
    if (obj->side == SIDE_OUT)
        return false;
    if (obj->side == SIDE_HERO)
        return false;

    ActorPart *part = obj->part;
    if (part == NULL)
        return false;
    if (part->staysUp)
        return false;

    obj->state = enemy_defeated_wait;
    obj->motionLeft = 0;
    late_task_add(enemy_defeat_land, part);
    part->goingDown = 1;
    part_release(obj->part);
    return true;
}

/* ==========================================================================
 * Heroes' way back after an attack
 * ========================================================================== */

/* Starts a hero's way back after a bros attack. The partner goes home as well: on foot when it is on the
 * ground, else it drops off the hero when both are to return. */
void hero_start_return(Actor *obj)
{
    ActorPart *luigi;
    ActorPart *mario;

    /* the partner is the other bro, if he is in the battle */
    if (obj->part->id == PART_ID_MARIO)
    {
        mario = obj->part;

        if (gWorld->heroes[1] != NULL)
            luigi = gWorld->slots[obj->part->id + SLOT_LUIGI + 1];
        else
            luigi = NULL;
    }
    else
    {
        luigi = obj->part;

        if (gWorld->heroes[1] != NULL)
            mario = gWorld->slots[obj->part->id + SLOT_LUIGI + 1];
        else
            mario = NULL;
    }

    /* the partner walks home on foot, or drops back when both return */
    if (obj->part == mario)
    {
        if (luigi->body.side == SIDE_HERO)
        {
            if (luigi->body.baseZ <= 0)
                actor_walk_home(&luigi->body);
            else if (gWorld->bothReturn)
                luigi->body.state = hero_drop_back;
        }
    }
    else if (mario->body.side == SIDE_HERO)
    {
        if (mario->body.baseZ <= 0)
            actor_walk_home(&mario->body);
        else if (gWorld->bothReturn)
            mario->body.state = hero_drop_back;
    }

    /* the both-return flag is used up, and this hero hops home */
    gWorld->bothReturn = 0;
    obj->state = hero_hop_home;
}

/* Spawns an invisible object that does the attack's damage where obj's current action has its weapon. The row
 * of gEffectScriptTable gives its box and its offset from obj for every picture of the action. */
Actor *actor_spawn_hitbox(Actor *obj, u32 row)
{
    Actor *follower;
    void (*follow)(Actor *);
    const s16 *header;

    follower = actor_spawn(obj->part, 0, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                           obj->baseZ / ONE_PIXEL, 0, 1);
    header = &gEffectScriptTable[row + 2];

    follower->noContact = 1;
    follower->boxMinX = header[0];
    follower->boxMaxX = header[1];
    follower->boxMinZ = header[2];
    follower->boxMaxZ = header[3];
    follower->boxMinY = header[4];
    follower->boxMaxY = header[5];
    follower->target = obj->target;

    follower->targetX = obj->pos.x;
    follower->targetY = obj->pos.y;
    follower->targetZ = obj->pos.z;
    follower->motionSpeed = obj->sprite->anim; /* the action it belongs to */
    follower->child = obj;
    follower->motionStart = row;
    follower->sprite->flipX = obj->sprite->flipX;
    follower->noShadow = 1;
    follower->attack = obj->attack;

    follow = hitbox_follow;
    follower->state = follow;
    contact_list_add_enemy(follower);
    follow(follower);
    follower->baseX = follower->pos.x;
    follower->baseY = follower->pos.y;
    follower->baseZ = follower->pos.z;

    for (s32 i = 0; i < 4; i++)
        obj->handlers[i] = follower->handlers[i];

    return follower;
}

/* Stays with the picture its actor shows; gone once the actor plays another action or no other attack object
 * is left. */
void hitbox_follow(Actor *obj)
{
    Sprite *pose = obj->child->sprite;
    s32 x;

    if (pose == NULL || pose->anim != obj->motionSpeed || pose->hidden)
    {
        actor_release(obj);
        return;
    }

    Actor *cur = gWorld->layers;

    for (;;)
    {
        if (cur == NULL)
        {
            actor_release(obj);
            return;
        }

        if (cur != obj && cur->state != NULL)
            break;

        cur = cur->next;
    }

    /* the row starts with a 6-halfword header, then (x, y, z) per frame */
    const s16 *row = &gEffectScriptTable[obj->motionStart + 2];
    const s16 *offset = &row[6 + pose->frame * 3];
    s32 anchorX = obj->targetX;

    if (pose->flipX)
        x = anchorX - offset[0] * ONE_PIXEL;
    else
        x = anchorX + offset[0] * ONE_PIXEL;

    obj->pos.x = x;
    obj->pos.y = obj->targetY + offset[1] * ONE_PIXEL;
    obj->pos.z = obj->targetZ + offset[2] * ONE_PIXEL;
}

/* A hero goes home in three hops. */
static void hero_hop_home(Actor *obj)
{
    s32 spriteId = gHeroPoseSprites[0][1][HURT_UPWARDS];

    if (obj->part->id == PART_ID_LUIGI)
        spriteId += 1;
    sprite_set_action(obj, ONLY_ACTION, spriteId, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->work[HOP_HOME_LEFT] = 3;

    s32 jumpsLeft = obj->work[HOP_HOME_LEFT];
    path_set_end(obj, DIV((obj->part->homeX + obj->baseX * (jumpsLeft - 1)) / ONE_PIXEL, jumpsLeft),
                 DIV((obj->part->homeY + obj->baseY * (jumpsLeft - 1)) / ONE_PIXEL, jumpsLeft), 0, Q8(1.0));
    path_set_jump(obj, 7 * ONE_PIXEL, obj->baseZ / ONE_PIXEL + 24);
    obj->work[HOP_HOME_LEFT]--;
    obj->state = hero_hop_home_step;
}

/* Each hop covers an equal part of the way that is left. */
static void hero_hop_home_step(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        s32 jumpsLeft = obj->work[HOP_HOME_LEFT];

        if (jumpsLeft != 0)
        {
            s32 x = DIV((obj->part->homeX + obj->baseX * (jumpsLeft - 1)) / ONE_PIXEL, jumpsLeft);
            s32 y = DIV((obj->part->homeY + obj->baseY * (jumpsLeft - 1)) / ONE_PIXEL, jumpsLeft);

            path_set_end(obj, x, y, 0, Q8(1.0));
            path_set_jump(obj, 7 * ONE_PIXEL, obj->baseZ / ONE_PIXEL + 20);
            obj->work[HOP_HOME_LEFT]--;
        }
        else
        {
            obj->work[HOP_HOME_LEFT] = 20;
            obj->state = hero_hop_home_wait;
        }
    }
}

/* Gets up and walks home. */
static void hero_drop_back_walk(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *hero = obj->part;

        path_set_end(obj, hero->homeX / ONE_PIXEL, hero->homeY / ONE_PIXEL, hero->homeZ / ONE_PIXEL, Q8(1.0));
        path_set_speed(obj, Q8(4.0));
        sprite_set_action(obj, ONLY_ACTION,
                          (hero->id == PART_ID_MARIO) ? SPRITE_MARIO_WALK : SPRITE_LUIGI_WALK, 0);
        obj->sprite->flipX = 1;
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = NULL;
        hero_finish_walk(obj);
    }
}

/* ==========================================================================
 * Falls, glides and timed actions
 * ========================================================================== */

/* One frame of a fall: returns 1 once it has landed on `ground`. */
bool actor_fall_step(Actor *obj)
{
    obj->arcHeight += obj->dhStep;
    obj->pos.z = obj->baseZ + obj->arcHeight;
    if (obj->ground < obj->pos.z)
        return false;

    obj->pos.z = obj->ground;
    obj->dhStep = 0;
    return true;
}

/* Speed of a glide that takes `frames` frames. */
static void actor_set_glide_frames(Actor *obj, s32 frames)
{
    obj->motionSpeed = DIV(PATH_END, frames);
}

/* Speed of a glide (glide_step_to_base) that covers `speed` a frame of the way (dx, dy, dh). */
void actor_set_glide_speed(Actor *obj, s32 speed)
{
    s32 len = gSqrt(obj->dx * obj->dx + obj->dy * obj->dy + obj->dh * obj->dh);

    obj->motionSpeed = DIV(speed << 12, len);
}

bool actor_progress_done(Actor *obj)
{
    if (obj->progress != 0)
        return false;

    return true;
}

/* Counts down; returns 1 at the end. */
u32 actor_tick_progress(Actor *obj)
{
    u32 done;

    if (obj->progress > 0)
        obj->progress--;

    s32 value = obj->progress;
    done = 1;
    if (value != 0)
        done = 0;
    return done;
}

void actor_set_progress(Actor *obj, s32 progress)
{
    obj->progress = progress;
}

void actor_carry_other_hero(Actor *obj)
{
    Actor *body = &other_active_hero(obj->part)->body;

    body->pos.x = obj->pos.x;
    body->pos.y = obj->pos.y;
    body->pos.z = obj->pos.z;
}

/* Height of the top of the actor's sprite as it is scaled at the moment (8.8). */
s32 actor_top_z(Actor *obj)
{
    s32 height = obj->part->setup->ofsZ;

    if (obj->sprite != NULL)
        height = (height * obj->sprite->scaleY * obj->sprite->stretchY) / 256;
    else
        height <<= 8;

    height += obj->pos.z;
    return height;
}

/* The other hero when it can still act, else NULL. For an enemy's part: Mario, or whoever leads. */
ActorPart *other_active_hero(ActorPart *rec)
{
    ActorPart *cand = gWorld->heroes[0];

    if (cand == rec)
        cand = gWorld->heroes[1];
    if (cand != NULL && cand->body.side == SIDE_HERO)
        return cand;

    return NULL;
}

/* The other hero, NULL when there is only one. */
ActorPart *other_hero(ActorPart *obj)
{
    if (gWorld->heroes[1] != NULL)
        return gWorld->slots[obj->id + SLOT_LUIGI + 1];

    return NULL;
}

/* The face on which one of self's boxes touches one of other's, 0: none do. */
u32 actors_touch(Actor *obj, Actor *other)
{
    s32 selfIdx = 0;
    s32 face;

    while (selfIdx >= 0)
    {
        selfIdx = actor_load_touch_box(obj, selfIdx);

        s32 otherIdx = 0;
        while (otherIdx >= 0)
        {
            otherIdx = actor_load_touch_box(other, otherIdx);
            face = contact_face(obj, other);
            if (face != 0)
                return face;
        }
    }

    return 0;
}

void actor_spring_home_delayed(Actor *obj)
{
    if (obj->timer > 0)
        obj->timer--;
    else
        obj->state = actor_spring_home;
}

/* Runs the routine of the attack as soon as the battle is not busy. */
static void enemy_wait_attack(Actor *obj)
{
    if (is_unpacking() == 0)
        obj->attack->routine(obj);
}

/* Ends an attack: the actor stands again, touches nobody any more and is ready for its next action. */
void actor_end_attack(Actor *obj)
{
    ActorPart *part = obj->part;

    if (part != NULL && obj == &part->body && obj->sprite != NULL)
    {
        part->body.returnSprite = 0;
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
    }

    contact_list_remove(obj);
    obj->onEnd = NULL;
    obj->onHit = NULL;
    obj->state = NULL;
    obj->attack = NULL;
    obj->target = NULL;

    if (obj->side == SIDE_HERO)
        battle_raise_events(BATTLE_EVENT_BRO_READY);
}

/* Goes home once the enemy stands (action 0) again after a hit. */
static void enemy_go_home_when_standing(Actor *obj)
{
    if (obj->sprite->anim == 0)
        obj->state = enemy_go_home;
}

/* Goes home once the move under way has ended. */
void enemy_go_home_when_there(Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = enemy_go_home;
}

/* Slides back to its home position; that ends the attack. */
void enemy_go_home(Actor *obj)
{
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->arrived = 1;
    obj->motionSpeed = Q8(8.0);
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = enemy_go_home_wait;
}

static void enemy_go_home_wait(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->onEnd != NULL)
            obj->onEnd(obj);

        obj->attack = NULL;
    }
}

/* ==========================================================================
 * Defeating enemies and their parts
 * ========================================================================== */

/* Defeats all parts of an enemy, those that stay up in spite of their last hit when that ends. */
bool enemy_defeat_all_parts(Actor *obj)
{
    ActorPart *head = obj->part;

    if (head->link != NULL)
    {
        for (ActorPart *cur = head->link;; cur = cur->link)
        {
            if (cur->staysUp)
                late_task_add(enemy_defeat_when_down, cur);
            else
                enemy_defeat(&cur->body);

            if (cur->link == head)
                break;
        }
    }

    if (head->staysUp)
        late_task_add(enemy_defeat_when_down, head);
    else
        enemy_defeat(obj);

    return true;
}

/* Task: waits until the part no longer stays up, then defeats it. */
static void enemy_defeat_when_down(TaskNode *task)
{
    ActorPart *part = task->obj;

    if (!part->staysUp)
    {
        enemy_defeat(&part->body);
        task->fn = NULL;
    }
}

static void enemy_defeated_wait(Actor *obj) {}

/* Task of a defeated enemy, first frame. */
static void enemy_defeat_land(TaskNode *task)
{
    ActorPart *part = task->obj;

    part->body.dh = 0;
    task->fn = enemy_defeat_effect;
}

/* Second frame: the enemy bursts. */
static void enemy_defeat_effect(TaskNode *task)
{
    ActorPart *part = task->obj;

    if (part->setup->defeatEffect != 0)
    {
        effect_spawn_at(part->setup->defeatEffect, part->body.baseX / ONE_PIXEL, part->body.baseY / ONE_PIXEL,
                        part->body.baseZ / ONE_PIXEL, &part->body);
    }

    part->body.state = NULL;
    task->fn = NULL;
}

/* Plays an action for obj->timer frames and then goes on to savedState. With a duration the action is
 * stretched to it and played once, else it is repeated. */
void actor_play_timed(Actor *obj, s32 action, s32 duration)
{
    sprite_set_action(obj, action, SAME_SPRITE, 0);
    Sprite *pose = obj->sprite;

    if (duration != 0)
    {
        duration = DIV(duration << 4, obj->timer);
        if (duration <= 0)
            duration = 1;
        if (duration > 126)
            duration = 127;

        pose->animSpeed = duration;
        pose->endMode = ANIM_HOLD_LAST;
    }
    else
    {
        pose->endMode = ANIM_LOOP;
    }

    obj->state = actor_play_timed_wait;
}

static void actor_play_timed_wait(Actor *obj)
{
    if (--obj->timer <= 1)
    {
        obj->sprite->animSpeed = 16;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Takes a part out of the battle for good; the copy of its template is free again. */
void part_remove(ActorPart *obj)
{
    if (obj != NULL)
    {
        part_release(obj);
        part_leave_ring(obj);
        if (obj->slot <= 5)
            obj->tmpl = NULL;
    }
}

/* The bros run from the battle: both, or the one that carries the other. */
void bros_start_fleeing(void)
{
    if (gWorld->carrying)
        flee_carrying_start(&gWorld->active->body);
    else
        flee_start(&gWorld->active->body);
}

/* ==========================================================================
 * Bros jumping, hopping and falling back
 * ========================================================================== */

/* Jumps up and lands on the same spot. */
void hero_jump_in_place(Actor *obj, u32 peak, u32 speed)
{
    path_set_end(obj, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, 0, Q8(1.0));
    path_set_jump(obj, speed, peak);
    obj->state = NULL;
    hero_jump(obj);
}

/* Stands up after the hops; a hero without HP is taken out of the battle instead. */
static void hero_hop_home_wait(Actor *obj)
{
    if (obj->part->hp == 0)
    {
        obj->part->goingDown = 1;
        late_task_add(hero_ko_start, obj);
        obj->work[HOP_HOME_LEFT] = 0;
        obj->state = hero_defeated_wait;
    }
    else
    {
        if (obj->work[HOP_HOME_LEFT] > 0)
        {
            obj->work[HOP_HOME_LEFT]--;
            return;
        }

        sprite_set_action(obj, HERO_STAND, OWN_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = NULL;
    }
}

static void hero_defeated_wait(Actor *obj) {}

/* The hero on top of the other falls off backwards and lands on the ground. */
static void hero_drop_back(Actor *obj)
{
    path_set_end(obj, obj->baseX / ONE_PIXEL - 64, obj->baseY / ONE_PIXEL, 0, Q8(1.0));
    path_set_jump(obj, 7 * ONE_PIXEL, obj->baseZ / ONE_PIXEL + 24);
    sprite_set_action(obj, ONLY_ACTION, gHeroPoseSprites[0][0][HURT_BACKWARDS] + ~obj->part->id, 0);
    obj->sprite->hold = 1;
    obj->state = hero_drop_back_land;
}

static void hero_drop_back_land(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        play_sound(SE_FALL_FLAT, -1);
        obj->sprite->hold = 0;
        effect_spawn_at(EFFECT_FALL_FLAT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = hero_drop_back_walk;
    }
}

/* ==========================================================================
 * Contacts of jumps and hammers with enemies
 * ========================================================================== */

/* Whether a hero comes down on obj while obj's attack can be jumped on. */
u32 jump_contact_check(Actor *obj, Actor *other, u32 face)
{
    if (face != FACE_TOP)
        return CONTACT_HITS;
    if (obj->side == SIDE_ENEMY && obj->attack != NULL && (obj->attack->openFlags & ATTACK_OPEN) == 0)
        return CONTACT_HITS;

    play_sound(SE_STOMP, -1);
    if (other->part->id == PART_ID_MARIO)
        gWorld->attackKinds = ATTACK_KIND_JUMP;
    if (other->part->id == PART_ID_LUIGI)
        gWorld->attackKinds = ATTACK_KIND_JUMP << 2;

    return CONTACT_PARRIED;
}

/* Contact handler of an attack that can be jumped on: the enemy takes the counter hit and breaks off its
 * attack. */
s32 enemy_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    s32 result = jump_contact_check(obj, partner, face);

    if (result != 0)
        return result;

    /* the bro's jump hits back as a counter hit */
    result = bro_attack_hit(partner, obj, 0, 0,
                            partner->part->id == PART_ID_MARIO ? HIT_MARIO | HIT_COUNTER_JUMP
                                                               : HIT_LUIGI | HIT_COUNTER_JUMP);
    if (result > 0)
        return result;

    ActorPart *part = obj->part;
    if (part == NULL)
        return CONTACT_PARRIED;

    u8 found = false;

    /* a piece of the enemy counts only if it is one of the part's children */
    if (obj != &part->body)
    {
        for (Actor *cur = part->body.child; cur != NULL; cur = cur->child)
        {
            if (obj == cur)
            {
                found = true;
                break;
            }
        }

        if (!found)
            return CONTACT_PARRIED;
    }

    obj->motionLeft = 0;

    /* after a dodge by jumping, the enemy goes home once it stands */
    if (gWorld->dodge == DODGE_JUMP)
    {
        obj->state = enemy_go_home_when_standing;
        return CONTACT_PARRIED;
    }

    /* otherwise the enemy bounces off the partner */
    obj->target = partner;
    shell_start_bouncing(obj);
    return CONTACT_IGNORED;
}

/* Contact handler of an attack that can be hit back with the hammer. */
s32 enemy_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    s32 result = hammer_contact_check(obj, partner, face);

    /* the hammer check decides first: only a parried contact goes on */
    if (result != CONTACT_PARRIED)
        return result;

    /* the bro's hammer hit back counts as a counter hit */
    result = bro_attack_hit(partner, obj, 0, 0,
                            partner->part->id == PART_ID_MARIO ? HIT_MARIO | HIT_COUNTER_HAMMER
                                                               : HIT_LUIGI | HIT_COUNTER_HAMMER);
    if (result > 0)
        return result;

    ActorPart *part = obj->part;
    if (part != NULL)
    {
        u8 found = false;

        if (obj != &part->body)
        {
            for (Actor *cur = part->body.child; cur != NULL; cur = cur->child)
            {
                if (obj == cur)
                {
                    found = true;
                    break;
                }
            }

            if (!found)
                return CONTACT_PARRIED;
        }

        /* the enemy stops and goes home once it stands */
        obj->motionLeft = 0;
        obj->state = enemy_go_home_when_standing;
    }

    return CONTACT_PARRIED;
}

/* Whether a hero's hammer (partner) hits obj: only in the half circle in front of
 * it (else CONTACT_IGNORED). */
s32 hammer_contact_check(Actor *obj, Actor *partner, s32 face)
{
    if (partner != partner->part->body.child)
        return CONTACT_HITS;

    s32 partnerX = partner->pos.x / ONE_PIXEL;
    s32 partnerH = -partner->pos.z / ONE_PIXEL;
    s32 objX = obj->pos.x / ONE_PIXEL;
    s32 objH = -obj->pos.z / ONE_PIXEL;
    s32 angle = arc_tan2(objX - partnerX, objH - partnerH);

    /* degrees (8.8) to a 16-bit binary angle */
    s32 facing = DIV((-partner->work[WORK_SWING_ANGLE]) << 8, 360) & 0xFFFF;
    if (partner->part->body.sprite->flipX)
        angle = (angle + FULL_TURN / 2) & 0xFFFF;
    if (angle < facing)
        angle += 0xFFFF; /* FULL_TURN - 1 */
    if (angle - facing > FULL_TURN / 2)
        return CONTACT_IGNORED;

    play_sound(SE_HAMMER_HIT, -1);

    /* A bug: the hammer counts as a jump. */
    if (partner->part->id == PART_ID_MARIO)
        gWorld->attackKinds = ATTACK_KIND_JUMP;
    if (partner->part->id == PART_ID_LUIGI)
        gWorld->attackKinds = ATTACK_KIND_JUMP << 2;

    return CONTACT_PARRIED;
}

/* ==========================================================================
 * Heroes drawn in front of enemies
 * ========================================================================== */

/* The sprite drawn in front of all others of an enemy that consists of several. */
Sprite *enemy_front_sprite(Actor *obj)
{
    Sprite *lowest = obj->sprite;

    /* the sprite with the smallest depth is the front one */
    for (Actor *child = obj->child; child != NULL; child = child->child)
    {
        if (child->attached && child->sprite->depth < lowest->depth)
            lowest = child->sprite;
    }

    /* each part of the enemy is checked, with its attached pieces */
    ActorPart *head = obj->part;
    ActorPart *part = head->link;
    if (part != NULL)
    {
        while (part != head)
        {
            if (part->body.sprite->depth < lowest->depth)
                lowest = part->body.sprite;

            Actor *child = part->body.child;
            for (; child != NULL; child = child->child)
            {
                if (child->attached && child->sprite->depth < lowest->depth)
                    lowest = child->sprite;
            }

            part = part->link;
        }
    }

    return lowest;
}

/* Keeps the heroes in front of the sprite task->obj, the lower one on the screen before the other, until both
 * have finished what they do. */
static void heroes_in_front_step(TaskNode *task)
{
    Sprite *sprite = task->obj;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* the heroes go just in front of the sprite of the task */
    if (mario->side == SIDE_HERO)
        mario->sprite->depth = sprite->depth - 2;
    if (luigi->side == SIDE_HERO)
        luigi->sprite->depth = sprite->depth - 2;

    /* with both heroes, the draw group and depth decide the order */
    if (mario->side == SIDE_HERO)
    {
        if (luigi->side == SIDE_HERO)
        {
            s32 marioDepth = mario->drawGroup + mario->drawDepth;
            s32 luigiDepth = luigi->drawGroup + luigi->drawDepth;

            if (marioDepth < luigiDepth)
                luigi->sprite->depth++;
            else if (luigiDepth < marioDepth)
                mario->sprite->depth++;
            else if (mario->pos.y < luigi->pos.y)
                mario->sprite->depth++;
            else
                luigi->sprite->depth++;
        }

        /* a hero who is still busy keeps the task running */
        if (mario->side == SIDE_HERO && mario->state != NULL)
            return;
    }

    if (luigi->side == SIDE_HERO && luigi->state != NULL)
        return;

    /* both are done: the draw order is reset and the task ends */
    mario->drawGroup = 0;
    mario->drawDepth = 0;
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;

    mario->ownDepth = 0;
    luigi->ownDepth = 0;
    task->fn = NULL;
}

/* Gives the heroes their normal depth back once both have finished what they do. */
static void heroes_in_front_end(TaskNode *task)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->side == SIDE_HERO && mario->state != NULL)
        return;
    if (luigi->side == SIDE_HERO && luigi->state != NULL)
        return;

    mario->drawGroup = 0;
    mario->drawDepth = 0;
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;

    mario->ownDepth = 0;
    luigi->ownDepth = 0;
    task->fn = NULL;
}

/* Routine of an attack that does nothing. */
bool attack_routine_none(Actor *obj)
{
    obj->state = NULL;
    return true;
}

/* Draws the heroes in front of an enemy they touch. Only an enemy of several sprites needs the task that
 * watches its frontmost one. */
void heroes_draw_in_front(Actor *obj)
{
    s32 single; /* bit 0: no other parts, bit 1: no attached objects */

    if (obj == NULL)
        return;

    single = 0;

    ActorPart *part = obj->part;
    if (part->link == NULL)
        single = 1;
    else if (part->link == part)
        single = 1;

    for (Actor *child = obj->child;; child = child->child)
    {
        if (child == NULL)
        {
            single |= 2;
            break;
        }

        if (child->attached)
            break;
    }

    if (single == 3)
        late_task_add(heroes_in_front_end, obj);
    else
        late_task_add(heroes_in_front_start, enemy_front_sprite(obj));
}

static void heroes_in_front_start(TaskNode *task)
{
    ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.side == SIDE_HERO)
        marioPart->body.ownDepth = 1;
    if (luigiPart->body.side == SIDE_HERO)
        luigiPart->body.ownDepth = 1;

    task->fn = heroes_in_front_step;
}
