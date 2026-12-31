/* Moves of an actor that nothing in the game uses. */

#include "global.h"
#include "battle/actor.h"
#include "battle/unused_lib.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/obj_list.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"

bool unused_motion_step(struct Actor *obj)
{
    s32 remaining = obj->motionLeft;
    s32 dx = obj->targetX - obj->pos.x;
    s32 dy = obj->targetY - obj->pos.y;
    s32 dh = obj->targetZ - obj->pos.z;
    s32 step = obj->progress;

    if (remaining < step)
        step = remaining;
    if (dx != 0)
        obj->pos.x += DIV(dx * step, remaining);
    if (dy != 0)
        obj->pos.y += DIV(dy * step, remaining);
    if (dh != 0)
        obj->pos.z += DIV(dh * step, remaining);

    obj->motionLeft -= step;
    if (remaining != 0)
        return false;
    return true;
}

void unused_motion_start(struct Actor *m)
{
    s32 motionIndex = m->motionStart << 8;
    s32 tx = m->targetX;
    s32 ty = m->targetY;
    s32 th = m->targetZ;

    if (!m->arrived)
    {
        tx += m->pos.x;
        ty += m->pos.y;
        th += m->pos.z;
    }

    m->targetX = tx;
    m->targetY = ty;
    m->targetZ = th;

    if (motionIndex == 0)
    {
        s32 dist;

        tx = (tx - m->pos.x) / 4;
        ty = (ty - m->pos.y) / 4;
        th = (th - m->pos.z) / 4;
        dist = gSqrt(tx * tx + ty * ty + th * th);
        motionIndex = DIV(dist << 6, m->motionSpeed / 16);
    }

    m->motionLeft = motionIndex;
    m->arrived = 0;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->progress = 0x100;
}

void unused_other_hero_go_home(struct Actor *obj)
{
    struct ActorPart *part = obj->part;

    if (part->id == PART_ID_MARIO)
    {
        if (part[1].hp != 0)
            actor_walk_home(&part[1].body);
    }
    else if (part[-1].hp != 0)
    {
        actor_walk_home(&part[-1].body);
    }
}

bool unused_fall_step(struct Actor *obj)
{
    obj->arcHeight += obj->dhStep;
    obj->pos.z = obj->baseZ + obj->arcHeight;
    if (obj->ground < obj->pos.z)
        return false;

    obj->pos.z = obj->ground;
    obj->dhStep = 0;
    return true;
}
