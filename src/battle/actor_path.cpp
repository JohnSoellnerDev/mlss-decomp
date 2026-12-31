/* Moves of a battle actor along a path (path_*), and how a hero ends one. */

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
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/bros_attack.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Actor.motionStart of a path is at most this: 11 frames at normal speed */
#define PATH_FASTEST 0x600

static void hero_finish_walk_wait(struct Actor *obj);
static void actor_finish_path_wait(struct Actor *obj);
static void hero_crouch_release(struct Actor *obj);
static void hero_jump_landed(struct Actor *obj);

static void hero_jump_wait_landing(struct Actor *obj)
{
    path_step(obj);
    if (obj->arrived)
    {
        if (obj->side == SIDE_HERO || obj->side == SIDE_ENEMY)
        {
            if (obj->part->id == PART_ID_MARIO)
                sprite_set_action(obj, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(obj, HERO_LAND, SPRITE_LUIGI, 0);

            obj->sprite->endMode = ANIM_HOLD_LAST;
        }

        obj->state = hero_jump_landed;
    }
}

/* One step along the path from PathEnds.from to PathEnds.to, straight or, with Actor.ground set, on a jump's curve.
 * Returns false at the end. */
bool path_step(struct Actor *obj)
{
    s32 progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;
    s32 height;

    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress < PATH_END && obj->motionStart != 0)
    {
        obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (PATH_END - progress)) / 64;
        obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (PATH_END - progress)) / 64;

        if (obj->ground == 0)
        {
            height = ((obj->targetZ >> 16) * progress + (s16)obj->targetZ * (PATH_END - progress)) / 64;
        }
        else
        {
            height = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight * ONE_PIXEL);
        }

        obj->posZ = height;
        return true;
    }

    obj->posX = ((struct PathEnds *)&obj->targetX)->to * ONE_PIXEL;
    obj->posY = ((struct PathEnds *)&obj->targetY)->to * ONE_PIXEL;
    obj->posZ = ((struct PathEnds *)&obj->targetZ)->to * ONE_PIXEL;
    obj->arrived = 1;

    return false;
}

/* The same for a jump that may end above the ground: past the end of the path the actor goes on falling. */
bool path_jump_step(struct Actor *obj)
{
    s32 progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress < PATH_END)
    {
        obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (PATH_END - progress)) / 64;
        obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (PATH_END - progress)) / 64;
        obj->posZ = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight * ONE_PIXEL);
        return true;
    }

    obj->posX = ((struct PathEnds *)&obj->targetX)->to * ONE_PIXEL;
    obj->posY = ((struct PathEnds *)&obj->targetY)->to * ONE_PIXEL;

    obj->posZ = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight * ONE_PIXEL);
    if (obj->posZ < 0)
    {
        /* landed */
        obj->posX = ((struct PathEnds *)&obj->targetX)->to * ONE_PIXEL;
        obj->posY = ((struct PathEnds *)&obj->targetY)->to * ONE_PIXEL;
        obj->posZ = 0;
        obj->arrived = 1;
        return false;
    }

    obj->arrived = 0;
    return true;
}

/* The same with a changing speed: the way covered is Actor.ground * p^2 + dhStep * p (path_set_accel). */
bool path_accel_step(struct Actor *obj)
{
    s32 p = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = p;

    if (p < PATH_END && obj->motionStart != 0)
    {
        s32 quadWeight = obj->ground;
        s32 linWeight = obj->dhStep;
        s32 dist = ((quadWeight * p) / 256 * p) / 64 + linWeight * p;
        s32 dx = (obj->targetX >> 16) - (s16)obj->targetX;
        s32 dy = (obj->targetY >> 16) - (s16)obj->targetY;
        s32 dh = (obj->targetZ >> 16) - (s16)obj->targetZ;

        obj->posX = (s16)obj->targetX * ONE_PIXEL + (dx * dist) / PATH_END;
        obj->posY = (s16)obj->targetY * ONE_PIXEL + (dy * dist) / PATH_END;
        obj->posZ = (s16)obj->targetZ * ONE_PIXEL + (dh * dist) / PATH_END;
        return true;
    }

    obj->posX = ((struct PathEnds *)&obj->targetX)->to * ONE_PIXEL;
    obj->posY = ((struct PathEnds *)&obj->targetY)->to * ONE_PIXEL;
    obj->posZ = ((struct PathEnds *)&obj->targetZ)->to * ONE_PIXEL;
    obj->arrived = 1;

    return false;
}

/* A straight path whose end is at progress 0x800. The actor isn't put on the end point. */
bool path_coarse_step(struct Actor *obj)
{
    s32 progress = obj->progress + ((obj->motionStart * obj->motionSpeed) / 2048);

    obj->timer = obj->progress;
    obj->progress = progress;

    obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (PATH_END / 8 - progress)) / 8;

    obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (PATH_END / 8 - progress)) / 8;

    obj->posZ = ((obj->targetZ >> 16) * progress + (s16)obj->targetZ * (PATH_END / 8 - progress)) / 8;

    if (progress < PATH_END / 8)
        return true;
    return false;
}

/* Sets the progress per frame for a straight path at `speed`. */
void path_set_speed(struct Actor *obj, u32 speed)
{
    s32 dx = (obj->targetX >> 16) - (s16)obj->targetX;
    s32 dy = (obj->targetY >> 16) - (s16)obj->targetY;
    s32 dh = (obj->targetZ >> 16) - (s16)obj->targetZ;
    s32 distance = gSqrt(dx * dx + dy * dy + dh * dh);
    s32 rate;

    if (distance != 0)
        rate = DIV((speed << 6) + distance / 2, distance);
    else
        rate = PATH_END;

    if (rate > PATH_END)
        rate = PATH_END;
    obj->motionStart = rate;
    obj->arrived = 0;
}

/* Works out the curve of a jump to the height arcHeight and the progress per frame at `speed`,
 * measured along the ground and over the peak. */
void path_set_jump_speed(struct Actor *obj, u32 speed)
{
    s32 outA;
    s32 outB;
    s32 dx;
    s32 dy;
    s32 sum;
    s32 root;

    struct PathEnds *th = (struct PathEnds *)&obj->targetZ;
    s32 lo = th->from * ONE_PIXEL;
    s32 hi = th->to * ONE_PIXEL;
    s32 step = obj->arcHeight;
    u32 clamped = arc_through_peak(&outA, &outB, lo, hi, step * ONE_PIXEL);

    obj->arcHeight = clamped;
    step = (s16)clamped;

    s32 toX = obj->targetX >> 16;
    s16 fromX = obj->targetX;
    dx = toX - fromX;

    s32 toY = obj->targetY >> 16;
    s16 fromY = obj->targetY;
    dy = toY - fromY;

    sum = DIV(((outA * (step - th->from)) / 64) * outA, outB * (outB / 64));
    root = gSqrt(dx * dx + dy * dy + sum * sum);

    obj->motionStart = root != 0 ? DIV((speed << 6) + root / 2, root) : PATH_END;
    obj->arrived = 0;
    obj->dhStep = outA;
    obj->ground = outB;
}

/* Sets up a path that begins at startSpeed and gets faster by accel every frame (8.8). */
void path_set_accel(struct Actor *obj, u32 startSpeed, u32 accel)
{
    s32 dx = (obj->targetX >> 16) - (s16)obj->targetX;
    s32 dy = (obj->targetY >> 16) - (s16)obj->targetY;
    s32 dz = (obj->targetZ >> 16) - (s16)obj->targetZ;
    s32 dist = gSqrt(dx * dx + dy * dy + dz * dz);
    s32 endSpeed = gSqrt((((dist << 1) * accel) << 8) + startSpeed * startSpeed);
    s32 step;

    obj->ground = DIV((endSpeed - startSpeed) << 8, endSpeed + startSpeed);
    s32 gain = endSpeed - startSpeed;
    obj->dhStep = DIV(startSpeed << 9, endSpeed + startSpeed);

    if (accel != 0)
    {
        /* frames = gain / accel */
        if (gain != 0)
            step = DIV((accel << 14) + gain / 2, gain);
        else
            step = PATH_END;
    }
    else
    {
        /* frames = distance / speed */
        if (dist != 0)
            step = DIV((startSpeed << 6) + dist / 2, dist);
        else
            step = PATH_END;
    }

    if (step > PATH_FASTEST)
        step = PATH_FASTEST;
    obj->motionStart = step;
    obj->arrived = 0;
}

/* The same for a walking hero, who stands at the end. */
void hero_finish_walk(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = hero_finish_walk_wait;
}

static void hero_finish_walk_wait(struct Actor *obj)
{
    path_step(obj);

    /* A hero whose move along a path is done stands, and the state it had before comes back. */
    if (obj->arrived)
    {
        if (obj->side == SIDE_HERO || obj->side == SIDE_ENEMY)
        {
            sprite_set_action(obj, HERO_STAND, OWN_SPRITE, 0);
            obj->sprite->flipX = 0;
            obj->sprite->endMode = ANIM_LOOP;
        }

        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Moves to the end of the path, then goes back to its state. */
void actor_finish_path(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = actor_finish_path_wait;
}

static void actor_finish_path_wait(struct Actor *obj)
{
    path_step(obj);
    if (obj->arrived)
    {
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* The same with a crouch before it. */
void hero_crouch_and_jump(struct Actor *obj)
{
    if (obj->side == SIDE_HERO || obj->side == SIDE_ENEMY)
    {
        if (obj->part->id == PART_ID_MARIO)
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_LUIGI, 0);

        obj->sprite->endMode = ANIM_HOLD_LAST;
    }

    obj->savedState = obj->state;
    obj->state = hero_crouch_release;
}

static void hero_crouch_release(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->side == SIDE_HERO || obj->side == SIDE_ENEMY)
        {
            if (obj->part->id == PART_ID_MARIO)
                sprite_set_action(obj, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(obj, HERO_FALL, SPRITE_LUIGI, 0);

            obj->sprite->endMode = ANIM_HOLD_LAST;
        }

        obj->state = hero_jump_wait_landing;
    }
}

/* A hero jumps along its path; the state it has comes back after the landing. */
void hero_jump(struct Actor *obj)
{
    if (obj->side == SIDE_HERO || obj->side == SIDE_ENEMY)
    {
        if (obj->part->id == PART_ID_MARIO)
            sprite_set_action(obj, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_JUMP, SPRITE_LUIGI, 0);

        obj->sprite->endMode = ANIM_HOLD_LAST;
    }

    obj->state = hero_jump_wait_landing;
}

static void hero_jump_landed(struct Actor *obj)
{
    /* A hero whose move along a path is done stands, and the state it had before comes back. */
    if (obj->arrived)
    {
        if (obj->side == SIDE_HERO || obj->side == SIDE_ENEMY)
        {
            sprite_set_action(obj, HERO_STAND, OWN_SPRITE, 0);
            obj->sprite->flipX = 0;
            obj->sprite->endMode = ANIM_LOOP;
        }

        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Advances only the progress; returns 0 and marks the move as done at the end. */
bool path_advance_flagged(struct Actor *obj)
{
    s32 next = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = next;
    if (next < PATH_END)
        return true;

    obj->arrived = 1;
    return false;
}

/* Sets a path from the current position to (toX, toY, toH), in pixels. */
void path_set_end(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed)
{
    obj->targetX = (toX << 16) | ((obj->baseX / ONE_PIXEL) & 0xFFFF);
    obj->targetY = (toY << 16) | ((obj->baseY / ONE_PIXEL) & 0xFFFF);
    obj->targetZ = (toH << 16) | ((obj->baseZ / ONE_PIXEL) & 0xFFFF);
    obj->ground = 0;
    obj->progress = 0;

    if (speed > 0)
        obj->motionSpeed = speed;
}

/* Makes the path a jump up to the height `peak` (pixels), at `speed` (24.8 pixels a frame). */
void path_set_jump(struct Actor *obj, s32 speed, s32 peak)
{
    obj->arcHeight = peak;
    path_set_jump_speed(obj, speed);
}

/* Advances only the progress; returns 0 at the end. */
bool path_advance(struct Actor *obj)
{
    obj->progress += obj->motionStart * obj->motionSpeed / 256;
    if (obj->progress < PATH_END)
        return true;
    return false;
}

/* Makes the path take `frames` frames. */
void path_set_frames(struct Actor *obj, s32 frames)
{
    if (frames != 0)
    {
        obj->progress = 0;
        obj->motionSpeed = 0x100;
        obj->motionStart = DIV(frames / 2 + PATH_END, frames);
    }
}
