/* Enemy random-pose and wander choices and the first enemy state handlers. */

#include "global.h"
#include "math/motion.h"
#include "struct/sprite.h"
#include "struct/script.h"
#include "enemy/enemy_state.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "enemy/enemy_motion.h"
#include "system/ram_routines.h"
#include "field/obj_flags.h"
#include "text/text_window.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/room.h"
#include "struct/field_obj.h"

/* Sends the enemy to the next point of its path with one of its four speeds; with every move it changes the
 * way round the path. At the path's end it wraps, bounces or stops, as path.mode says. */
void enemy_path_start_move_reversing(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *back;
    union FieldObjAiParams *params;
    u32 roll;
    u16 pick;
    struct Sprite *sprite;
    u16 palette;
    s16 value;
    s32 height;
    u32 seed;

    back = &enemy->ai;
    params = &enemy->ai.params;
    roll = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    pick = roll;
    palette = params->wander.animSpeed[pick];
    enemy->animSpeed = palette;
    sprite->animSpeed = palette;
    enemy->moveSpeed = params->wander.speed[pick];
    enemy->ai.index = pick;
    params->path.backward ^= 1;
    if ((params->path.backward == 0 && params->path.random == 0) ||
        (params->path.random && (seed = mt19937_next(), (u32)rand_below(10000, seed) < 5000)))
    {
        if (++params->path.next == params->path.count)
        {
            switch (params->path.mode)
            {
            case 0:
                params->path.next = 0;
                break;
            case 1:
                params->path.backward = 1;
                params->path.next -= 2;
                break;
            case 2:
                params->path.next = params->path.count - 1;
                break;
            }
        }
    }
    else if (--params->path.next < 0)
    {
        switch (params->path.mode)
        {
        case 0:
            params->path.next = params->path.count - 1;
            break;
        case 1:
            params->path.backward = 0;
            params->path.next += 2;
            break;
        case 2:
            params->path.next = 0;
            params->path.random = 0;
            break;
        }
    }
    params->path.cur = params->path.next;
    value = params->path.x[params->path.cur];
    back->vecX = value;
    value = params->path.y[params->path.cur];
    back->vecY = value;
    height = (enemy->posZ + enemy->zOffset) / 256;
    back->floorHeight = height;
    enemy_start_straight_move(enemy, 0, back->vecX << 8, back->vecY << 8);
    enemy_straight_move_step(enemy);
    handler[0] = enemy_path_move;
}

/* Wandering in hops. Once the move is over the enemy waits one of its four times and goes on with
 * handler[1]; with no wait it goes on at once. */
void enemy_wander_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 done;
    u32 seed;
    u32 pick;
    EnemyFn next;

    done = 0;
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
    }
    else
    {
        u8 stopped = 0;
        if (enemy->ai.hopHeight == 0)
        {
            stopped = 1;
        }
        done = stopped;
    }
    if (enemy->moveHeld)
    {
        enemy_hop_step(enemy);
    }
    else
    {
        done |= enemy->ai.hopHeight;
    }
    if (done != 0)
    {
        seed = mt19937_next();
        pick = rand_below(4, seed);
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[pick];
        if (enemy->ai.waitTimer != 0)
        {
            obj_set_state(enemy, enemy->ai.params.wander.waitState);
            next = enemy_wait;
        }
        else
        {
            next = handler[1];
        }
        handler[0] = next;
    }
}

/* Starts walking along the axis across its facing until it is level with the active bro; if it is already,
 * goes straight on to handler[1]. */
void laser_snifit_start_align(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 member;
    struct FieldObj *bro;
    struct FieldObjAi *base58;
    u8 axis;

    base58 = &enemy->ai;
    if (find_active_entry(room, &member) == 0)
    {
        member = room->leader;
    }
    bro = *(room->entries + member);
    axis = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8];
    switch (axis)
    {
    case 0:
    case 2:
        if (enemy->posX > bro->posX)
        {
            enemy_start_walk(enemy, 1, 0x80000000, 0); /* left */
        }
        else if (enemy->posX < bro->posX)
        {
            enemy_start_walk(enemy, 1, 0xFFFFF, 0); /* right */
        }
        else
        {
            base58->busy = 0;
            base58->ready = 1;
            handler[0] = handler[1];
            return;
        }
        break;
    case 1:
    default:
        if (enemy->posY > bro->posY)
        {
            enemy_start_walk(enemy, 1, 0, 0x80000000); /* up */
        }
        else if (enemy->posY >= bro->posY)
        {
            base58->busy = 0;
            base58->ready = 1;
            handler[0] = handler[1];
            return;
        }
        else
        {
            enemy_start_walk(enemy, 1, 0, 0xFFFFF); /* down */
        }
        break;
    }
    enemy_walk_step(enemy);
    handler[0] = laser_snifit_align;
    base58->busy = 1;
    base58->ready = 0;
}

static inline void set_flip_x(struct Sprite *spr, u32 v)
{
    spr->oam.bits.flipX = v;
}

/* Lies down after its dash for one of the four waits, then gets up (beanie_get_up). */
void beanie_start_rest(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct Sprite *sprite;
    u32 bit6;

    sprite = enemy->sprite;
    bit6 = sprite->oam.bits.flipX;
    obj_set_state(enemy, 1);
    obj_sync_sub_slot(enemy, 0);
    obj_set_cell_coord(enemy, sprite->anim + 4, 0);
    set_flip_x(sprite, bit6);
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
    if (enemy->ai.waitTimer != 0)
    {
        handler[0] = enemy_wait_then_run;
        enemy->ai.nextHandler = beanie_get_up;
        enemy->ai.busy = 1;
        enemy->ai.ready = 0;
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        enemy->ai.thread.flags &= 0xFBFF;
    }
}

/* The sides of the area, in the order enemy_pick_wander_move tries them. */
enum Side
{
    SIDE_UP,
    SIDE_DOWN,
    SIDE_LEFT,
    SIDE_RIGHT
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

/* Picks the speeds of the chase and waits one of the four times before it, facing the bro it has seen. */
void enemy_start_notice(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_pick_speed(enemy);
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    if (enemy->ai.waitTimer != 0)
    {
        handler[0] = enemy_wait;
        enemy->ai.nextHandler = handler[1];
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        enemy->ai.thread.flags &= 0xFBFF;
    }
}

/* Walks until it is level with the active bro on the axis across its facing. When less than a step is left
 * the move is cut short to end exactly there. */
void laser_snifit_align(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 heroSlot;
    struct FieldObj *bro;
    s32 pos;
    s32 heroPos;
    s32 step;

    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
        if (find_active_entry(room, &heroSlot) == 0)
            heroSlot = room->leader;
        bro = *(room->entries + heroSlot);
        switch (gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8])
        {
        case 0:
        case 2:
            /* walking along x: wait until it has reached or passed the hero */
            if (enemy->moveStepX >= 0)
            {
                pos = enemy->posX;
                heroPos = bro->posX;
                if (pos < heroPos)
                    return;
                step = enemy->moveStepX;
            }
            else
            {
                pos = enemy->posX;
                heroPos = bro->posX;
                if (pos >= heroPos)
                    return;
                step = -enemy->moveStepX;
            }
            if (enemy->prev.posX - step < heroPos && enemy->prev.posX + step > heroPos)
                enemy->moveDestX = heroPos;
            else
                enemy->moveDestX = enemy->prev.posX - enemy->moveStepX;
            enemy->posX = enemy->moveDestX;
            enemy->moveDestY = enemy->posY;
            break;
        case 1:
        default:
            /* walking along y */
            if (enemy->moveStepY >= 0)
            {
                pos = enemy->posY;
                heroPos = bro->posY;
                if (pos < heroPos)
                    return;
                step = enemy->moveStepY;
            }
            else
            {
                pos = enemy->posY;
                heroPos = bro->posY;
                if (pos >= heroPos)
                    return;
                step = -enemy->moveStepY;
            }
            if (enemy->prev.posY - step < heroPos && enemy->prev.posY + step > heroPos)
                enemy->moveDestY = heroPos;
            else
                enemy->moveDestY = enemy->prev.posY - enemy->moveStepY;
            enemy->moveDestX = enemy->posX;
            enemy->posY = enemy->moveDestY;
            break;
        }
    }
    else
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        handler[0] = handler[1];
    }
}

/* Heads straight back to where the dash started, at one of the four speeds. */
void beanie_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u16 *speed;
    struct Sprite *sprite;
    u32 pick;
    u16 palette;
    u16 startPos;

    speed = enemy->ai.params.wander.speed;
    startPos = enemy->ai.moveFromX;
    enemy->ai.vecX = startPos;
    startPos = enemy->ai.moveFromY;
    enemy->ai.vecY = startPos;
    pick = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    palette = enemy->ai.params.wander.animSpeed[(u16)pick];
    enemy->animSpeed = palette;
    sprite->animSpeed = palette;
    speed += (u16)pick;
    enemy->moveSpeed = *speed;
    enemy_start_straight_move(enemy, 0, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_straight_move_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    handler[0] = enemy_dash;
}

/* Brings the hidden enemy `spawned` out on top of the spawner; 0 if it is in use already. */
static inline u32 spawner_show_at(struct FieldObj *anchor, struct FieldObj *enemy)
{
    if (anchor->active || anchor->u.enemy.linkMode != 0)
    {
        return 0;
    }
    obj_set_sprite_link(anchor, 1);
    obj_set_active(anchor, 1);
    obj_set_or_add_pos(anchor, enemy->posX, enemy->posY + 0x100, enemy->posZ + enemy->zOffset + 0x1000, 1, 0);
    return 1;
}

/* Unused enemy that brings out others: at the end of its animation the first free one of the two room
 * entries after it appears on top of it, then it waits 120 frames. */
void enemy_spawner_spawn(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *fields58; /* obj + 0x58, kept from the start: the timer store goes through it */

    fields58 = &enemy->ai;
    if (enemy->sprite->flags.bits.animDone)
    {
        obj_apply_state_a(enemy);
        enemy->ai.state = enemy_spawner_open;
        if (!spawner_show_at(*(room->entries + enemy->index + 1), enemy))
        {
            spawner_show_at(*(room->entries + enemy->index + 2), enemy);
        }
        fields58->waitTimer = 120;
    }
}

/* Picks the next move of a wandering enemy: speed, length and direction into ai.vecX/vecY. side 0-3 is that
 * side of its home; a larger value picks one of the sides where the move still fits. */
void enemy_pick_wander_move(struct FieldObj *enemy, u16 side)
{
    struct FieldObjAi *moveBack;
    struct FieldObjWander *wander;
    s32 x;
    s32 y;
    s16 moveLen;
    s16 margin;
    u32 openSides[4];
    u32 pick;
    struct Sprite *sprite;
    u16 palette;

    moveBack = &enemy->ai;
    wander = &enemy->ai.params.wander;
    x = enemy->posX / 0x100;
    y = enemy->posY / 0x100;
    moveLen = enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
    if (side > SIDE_RIGHT)
    {
        margin = (enemy->ai.params.wander.edgeMargin & 1) * moveLen;
        side = 0;
        if (y - margin > wander->areaTop)
            openSides[side++] = SIDE_UP;
        if (y + margin < wander->areaBottom)
            openSides[side++] = SIDE_DOWN;
        if (x - margin > wander->areaLeft)
            openSides[side++] = SIDE_LEFT;
        if (x + margin < wander->areaRight)
            openSides[side++] = SIDE_RIGHT;
        if (side == 0)
            return;
        side = openSides[rand_below(side, mt19937_next())];
    }
    /* Only the move's own axis is kept: x for up/down moves is 0, y for left/right is 0. */
    x *= side >> 1;
    if (side >> 1)
        y = 0;
    switch (side)
    {
    case SIDE_UP:
        if (y - moveLen < wander->areaTop)
            y = wander->areaTop - y;
        else
            y = -moveLen;
        break;
    case SIDE_DOWN:
        if (y + moveLen > wander->areaBottom)
            y = wander->areaBottom - y;
        else
            y = moveLen;
        break;
    case SIDE_LEFT:
        if (x - moveLen < wander->areaLeft)
            x = wander->areaLeft - x;
        else
            x = -moveLen;
        break;
    case SIDE_RIGHT:
        if (x + moveLen > wander->areaRight)
            x = wander->areaRight - x;
        else
            x = moveLen;
        break;
    }
    pick = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    side = pick;
    palette = wander->animSpeed[side];
    enemy->animSpeed = palette;
    sprite->animSpeed = palette;
    enemy->moveSpeed = wander->speed[side];
    moveBack->index = side;
    moveBack->vecX = x;
    moveBack->vecY = y;
    moveBack->floorHeight = 0;
}

/* Picks one of the four speeds and steps on to the next point of the enemy's path. The path's end follows
 * path.mode. */
void enemy_pick_path_point(struct FieldObj *enemy)
{
    union FieldObjAiParams *params;
    u32 roll;
    u16 pick;
    struct Sprite *sprite;
    u16 palette;
    u32 seed;

    params = &enemy->ai.params;
    roll = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    pick = roll;
    palette = params->wander.animSpeed[pick];
    enemy->animSpeed = palette;
    sprite->animSpeed = palette;
    enemy->moveSpeed = params->wander.speed[pick];
    enemy->ai.index = pick;
    params->path.next = params->path.cur;
    enemy->ai.vecX = params->path.x[params->path.cur];
    enemy->ai.vecY = params->path.y[params->path.cur];
    enemy->ai.floorHeight = (enemy->posZ + enemy->zOffset) / 256;
    enemy->ai.ready = 0;
    if ((params->path.backward == 0 && params->path.random == 0) ||
        (params->path.random && (seed = mt19937_next(), (u32)rand_below(10000, seed) < 5000)))
    {
        if (++params->path.cur == params->path.count)
        {
            switch (params->path.mode)
            {
            case 0:
                params->path.cur = 0;
                break;
            case 1:
                params->path.backward = 1;
                params->path.cur -= 2;
                break;
            case 2:
                params->path.cur = params->path.count - 1;
                enemy->ai.ready = 1;
                break;
            }
        }
    }
    else if (--params->path.cur < 0)
    {
        switch (params->path.mode)
        {
        case 0:
            params->path.cur = params->path.count - 1;
            break;
        case 1:
            params->path.backward = 0;
            params->path.cur += 2;
            break;
        case 2:
            params->path.cur = 0;
            params->path.random = 0;
            break;
        }
    }
}

/* Picks the next move of an enemy that turns by 90 degrees each time: up or down after a sideways move, else
 * left or right, for a random length but not out of its home. */
void enemy_pick_turn_move(struct FieldObj *enemy)
{
    u8 turns[2];
    struct FieldObjWander *wander;
    u16 pick;
    u32 rnd;
    u32 facing;
    struct Sprite *sprite;
    u16 palette;

    wander = &enemy->ai.params.wander;
    enemy->ai.moveFrames = enemy->ai.params.wander.length[rand_below(2, mt19937_next())] << 8;
    rnd = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    pick = rnd;
    palette = enemy->ai.params.wander.animSpeed[pick];
    sprite->animSpeed = palette;
    enemy->animSpeed = palette;
    enemy->moveSpeed = wander->speed[pick];
    enemy->ai.index = pick;

    facing = enemy->dir;
    if ((facing & 2) != 0)
    {
        turns[0] = DIR8_UP;
        turns[1] = DIR8_DOWN;
    }
    else
    {
        turns[0] = DIR8_RIGHT;
        turns[1] = DIR8_LEFT;
    }
    obj_set_stage(enemy, turns[rand_below(2, mt19937_next())]);
    enemy->moveDestX = enemy->posX;
    enemy->moveDestY = enemy->posY;

    switch ((u32)enemy->dir)
    {
    case DIR8_UP:
        enemy->moveDestY = wander->areaTop << 8;
        break;
    case DIR8_RIGHT:
        enemy->moveDestX = wander->areaRight << 8;
        break;
    case DIR8_DOWN:
        enemy->moveDestY = wander->areaBottom << 8;
        break;
    case DIR8_LEFT:
        enemy->moveDestX = wander->areaLeft << 8;
        break;
    }
}

/* As enemy_pick_wander_move, but the home lies around `center`. */
void enemy_pick_move_around(struct FieldObj *enemy, struct FieldObj *center)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    s32 x;
    s32 y;
    s32 seed;
    s16 top;
    s16 bottom;
    s16 left;
    s16 right;
    s16 len;
    s32 margin;
    u16 dir;
    u32 dirs[4];
    u32 r;
    struct Sprite *sprite;
    u16 palette;

    ai = &enemy->ai;
    wander = &enemy->ai.params.wander;
    x = enemy->posX / 0x100;
    y = enemy->posY / 0x100;
    top = center->posY / 0x100 - wander->areaTop;
    bottom = wander->areaBottom + center->posY / 0x100;
    left = center->posX / 0x100 - wander->areaLeft;
    right = wander->areaRight + center->posX / 0x100;
    seed = mt19937_next();
    len = enemy->ai.params.wander.length[rand_below(2, seed)];
    margin = (enemy->ai.params.wander.edgeMargin & 1) * len;
    dir = 0;
    if (y - (s16)margin > top)
        dirs[dir++] = 0;
    if (y + (s16)margin < bottom)
        dirs[dir++] = 1;
    if (x - (s16)margin > left)
        dirs[dir++] = 2;
    if (x + (s16)margin < right)
        dirs[dir++] = 3;
    if (dir == 0)
        return;
    dir = dirs[rand_below(dir, mt19937_next())];
    x *= dir >> 1;
    if (dir >> 1)
        y = 0;
    switch (dir)
    {
    case 0:
        if (y - len < top)
            y = top - y;
        else
            y = -len;
        break;
    case 1:
        if (y + len > bottom)
            y = bottom - y;
        else
            y = len;
        break;
    case 2:
        if (x - len < left)
            x = left - x;
        else
            x = -len;
        break;
    case 3:
        if (x + len > right)
            x = right - x;
        else
            x = len;
        break;
    }
    r = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    dir = r;
    palette = wander->animSpeed[dir];
    enemy->animSpeed = palette;
    sprite->animSpeed = palette;
    enemy->moveSpeed = wander->speed[dir];
    ai->index = dir;
    ai->vecX = x;
    ai->vecY = y;
    ai->floorHeight = 0;
}

/* Picks the spot where the Sworm comes up next: at one of the four radii around `center`, in one of eight
 * sectors with their own chances. */
void sworm_pick_spot(struct FieldObj *enemy, struct FieldObj *center)
{
    struct FieldObjAi *moveBack;
    union FieldObjAiParams *params;
    s16 *sectorWeights;
    s16 *w;
    s16 sector;
    s32 total;
    s32 cur;
    s32 radiusX;
    s32 radiusY;
    s32 speed;
    s16 pick;
    struct Sprite *sprite;
    u16 palette;

    moveBack = &enemy->ai;
    params = &enemy->ai.params;
    sectorWeights = enemy->ai.params.orbit.sectorWeights;
    w = sectorWeights;
    sector = 8;
    total = 0;
    do
    {
        total += *w++;
    } while (--sector > 0);
    sector = 0;
    total = rand_below(total, mt19937_next());
    cur = *sectorWeights;
    while (total > cur)
    {
        total -= cur;
        sectorWeights++;
        sector++;
        cur = *sectorWeights;
    }
    total = (u8)(sector * 32 - 0x40 + center->heading + rand_below(0x20, mt19937_next()) - 0x10);
    radiusX = params->orbit.radii[rand_below(4, mt19937_next())] << 4;
    radiusY = radiusX;
    moveBack->vecX = center->posX / 0x100 + (gCosineTable[total & 0xFF] * radiusX) / 0x4000;
    moveBack->vecY = center->posY / 0x100 + (gSineTable[total & 0xFF] * radiusY) / 0x4000;
    moveBack->floorHeight = enemy->posZ / 0x100;
    pick = moveBack->index = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    palette = params->wander.animSpeed[pick];
    enemy->animSpeed = palette;
    sprite->animSpeed = palette;
    speed = (s16)params->wander.speed[pick];
    enemy->moveSpeed = speed << 4;
}

/* Starts a walk with moveSpeed on each axis to (targetX, targetY), relative to the enemy if mode is 1. An
 * axis stops when it has arrived, so the enemy goes diagonally first and then straight. */
void enemy_start_walk(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    struct FieldObjAi *base;
    s32 vx;
    s32 vy;

    base = &enemy->ai;
    enemy->ai.moveFromX = enemy->posX / 0x100;
    enemy->ai.moveFromY = enemy->posY / 0x100;
    enemy->ai.moveFromZ = (enemy->posZ + enemy->zOffset) / 0x100;

    if (mode == 1)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveDestX = targetX;
    enemy->moveDestY = targetY;

    if (targetX > enemy->posX)
    {
        vx = (u16)enemy->moveSpeed;
    }
    else if (targetX < enemy->posX)
    {
        vx = -((u16)enemy->moveSpeed);
    }
    else
    {
        vx = 0;
    }
    enemy->speedX = vx;
    enemy->moveStepX = vx;

    if (targetY > enemy->posY)
    {
        vy = (u16)enemy->moveSpeed;
    }
    else if (targetY < enemy->posY)
    {
        vy = -((u16)enemy->moveSpeed);
    }
    else
    {
        vy = 0;
    }
    enemy->speedY = vy;
    enemy->moveStepY = vy;
    enemy->moveTime = 0;

    enemy->heading = speed_heading(&enemy->moveStepX, &enemy->moveStepY);

    base->moveFrames = SQRT((enemy->moveDestX - enemy->moveStartX) * (enemy->moveDestX - enemy->moveStartX) +
                            (enemy->moveDestY - enemy->moveStartY) * (enemy->moveDestY - enemy->moveStartY));
    base->thread.flags |= 0x800;
}

/* Starts a move in a straight line to (targetX, targetY), relative to the enemy if mode is 1;
 * enemy_straight_move_step runs it. */
void enemy_start_straight_move(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    struct FieldObjAi *base58;
    u16 flagValue;
    s32 len;
    s32 quarterX;
    s32 quarterY;
    u16 rawVelX;
    u16 rawVelY;

    base58 = &enemy->ai;
    enemy->ai.moveFromX = enemy->posX / 0x100;
    enemy->ai.moveFromY = enemy->posY / 0x100;
    enemy->ai.moveFromZ = (enemy->posZ + enemy->zOffset) / 0x100;
    if (mode == 1)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveDestX = targetX;
    enemy->moveDestY = targetY;

    quarterX = (targetX - enemy->posX) / 4;
    enemy->speedX = quarterX;
    enemy->moveStepX = quarterX;
    quarterY = (targetY - enemy->posY) / 4;
    enemy->speedY = quarterY;
    enemy->moveStepY = quarterY;

    /* duration = length / speed, both scaled back up by 4 */
    len = SQRT(enemy->speedX * enemy->speedX + enemy->speedY * enemy->speedY);
    enemy->moveDuration = DIV(len, enemy->moveSpeed) << 2;
    enemy->ai.moveFrames = len << 2;
    enemy->moveTime = 0;
    rawVelX = enemy->speedX;
    rawVelY = enemy->speedY;
    if ((rawVelX | rawVelY) != 0)
        enemy->heading = (u32)(angle_of_vector16(enemy->speedX, enemy->speedY) + 0x10) >> 8;
    else
        enemy->heading = 0xFF;
    flagValue = base58->thread.flags | 0x800;
    base58->thread.flags = flagValue;
}
