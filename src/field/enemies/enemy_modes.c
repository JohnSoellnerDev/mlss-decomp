/* The simple behaviours of enemies on the map (enemy_mode_*): wandering, hopping, circling, following a path,
 * spawning others, with their moves and their parameters from the ROM. */

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"

/* 0 to 3: walks or waits, one for each side */
#define BEANIE_ANIM_LIE   4
#define SPAWNER_ANIM_OPEN 4

/* Moves the number `point` of a path one on, or one back if the path is run backwards, or either by chance if
 * it is `random`. Behind an end the path starts over, turns round or stays; `atEnd` is what else happens when
 * it stays at the last point. */
#define STEP_ALONG_PATH(path, point, atEnd)                                              \
    if (((path).backward == 0 && (path).random == 0) ||                                  \
        ((path).random && (seed = mt19937_next(), (u32)rand_below(10000, seed) < 5000))) \
    {                                                                                    \
        if (++(path).point == (path).count)                                              \
        {                                                                                \
            switch ((path).mode)                                                         \
            {                                                                            \
            case PATH_WRAPS:                                                             \
                (path).point = 0;                                                        \
                break;                                                                   \
                                                                                         \
            case PATH_TURNS:                                                             \
                (path).backward = 1;                                                     \
                (path).point -= 2;                                                       \
                break;                                                                   \
                                                                                         \
            case PATH_ENDS:                                                              \
                (path).point = (path).count - 1;                                         \
                atEnd;                                                                   \
                break;                                                                   \
            }                                                                            \
        }                                                                                \
    }                                                                                    \
    else if (--(path).point < 0)                                                         \
    {                                                                                    \
        switch ((path).mode)                                                             \
        {                                                                                \
        case PATH_WRAPS:                                                                 \
            (path).point = (path).count - 1;                                             \
            break;                                                                       \
                                                                                         \
        case PATH_TURNS:                                                                 \
            (path).backward = 0;                                                         \
            (path).point += 2;                                                           \
            break;                                                                       \
                                                                                         \
        case PATH_ENDS:                                                                  \
            (path).point = 0;                                                            \
            (path).random = 0;                                                           \
            break;                                                                       \
        }                                                                                \
    }

/* Sends the enemy to the next point of its path with one of its four speeds; with every move it changes the
 * way round the path. At the path's end it wraps, bounces or stops, as path.mode says. */
void enemy_path_start_move_reversing(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai;
    union FieldObjAiParams *params;
    u32 rolled;
    u16 mood;
    struct Sprite *sprite;
    u32 seed;

    ai = &enemy->ai;
    params = &enemy->ai.params;
    rolled = RANDOM(4);
    sprite = enemy->sprite;
    mood = rolled;
    sprite->animSpeed = enemy->animSpeed = params->wander.animSpeed[mood];
    enemy->moveSpeed = params->wander.speed[mood];
    enemy->ai.index = mood;

    params->path.backward ^= 1;
    STEP_ALONG_PATH(params->path, next, );
    params->path.cur = params->path.next;
    ai->vecX = params->path.x[params->path.cur];
    ai->vecY = params->path.y[params->path.cur];
    ai->floorHeight = TO_PIXELS(OBJ_Z(enemy));

    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, PIXELS(ai->vecX), PIXELS(ai->vecY));
    enemy_straight_move_step(enemy);
    steps->now = enemy_path_move;
}

/* Wandering in hops. Once the move is over the enemy waits one of its four times and goes on with
 * steps->next; with no wait it goes on at once. */
void enemy_wander_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 done = 0;

    if (enemy_check_move(room, enemy) == true)
        enemy_walk_step(enemy);
    else
        done = enemy->ai.hopHeight == 0;

    if (enemy->jumpRuns)
        enemy_hop_step(enemy);
    else
        done |= enemy->ai.hopHeight;

    if (done != 0)
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
        if (enemy->ai.waitTimer != 0)
        {
            obj_set_state(enemy, enemy->ai.params.wander.waitState);
            steps->now = enemy_wait;
        }
        else
        {
            steps->now = steps->next;
        }
    }
}

/* Further than it can come before it is level with the bro */
#define WALK_ENDLESS      0xFFFFF
#define WALK_ENDLESS_BACK 0x80000000

/* Starts walking along the axis across its facing until it is level with the active bro; if it is already,
 * goes straight on to steps->next. */
void laser_snifit_start_align(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex;
    struct FieldObj *bro;

    FIND_ABLE_BRO(room, bro, broIndex);

    switch (OBJ_ANIM_DIR(enemy))
    {
    case DIR4_UP:
    case DIR4_DOWN:
        if (enemy->posX > bro->posX)
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, WALK_ENDLESS_BACK, 0); /* left */
        }
        else if (enemy->posX < bro->posX)
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, WALK_ENDLESS, 0); /* right */
        }
        else
        {
            ai->busy = 0;
            ai->ready = 1;
            steps->now = steps->next;
            return;
        }
        break;

    case DIR4_RIGHT:
    default:
        if (enemy->posY > bro->posY)
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, 0, WALK_ENDLESS_BACK); /* up */
        }
        else if (enemy->posY >= bro->posY)
        {
            ai->busy = 0;
            ai->ready = 1;
            steps->now = steps->next;
            return;
        }
        else
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, 0, WALK_ENDLESS); /* down */
        }
        break;
    }

    enemy_walk_step(enemy);
    steps->now = laser_snifit_align;
    ai->busy = 1;
    ai->ready = 0;
}

static inline void set_flip_x(struct Sprite *sprite, u32 flipX)
{
    sprite->oam.flipX = flipX;
}

/* Lies down after its dash for one of the four waits, then gets up (beanie_get_up). */
void beanie_start_rest(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;
    u32 flipX = sprite->oam.flipX;

    obj_set_state(enemy, OBJ_STATE_PLAY);
    obj_save_anim(enemy, 0);
    obj_set_dir_anim(enemy, sprite->anim + BEANIE_ANIM_LIE, 0);
    set_flip_x(sprite, flipX);

    enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
    if (enemy->ai.waitTimer != 0)
    {
        steps->now = enemy_wait_then_run;
        enemy->ai.steps.afterWait = beanie_get_up;
        enemy->ai.busy = 1;
        enemy->ai.ready = 0;
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        enemy->ai.thread.flags &= ALL_BUT(FIELD_SCRIPT_BEHAVE);
    }
}

/* Picks the speeds of the chase and waits one of the four times before it, facing the bro it has seen. */
void enemy_start_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_speed(enemy);
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;

    if (enemy->ai.waitTimer != 0)
    {
        steps->now = enemy_wait;
        enemy->ai.steps.afterWait = steps->next;
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        enemy->ai.thread.flags &= ALL_BUT(FIELD_SCRIPT_BEHAVE);
    }
}

/* Walks until it is level with the active bro on the axis across its facing. When less than a step is left
 * the move is cut short to end exactly there. */
void laser_snifit_align(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;
    s32 pos;
    s32 broPos;
    s32 step;

    if (enemy_check_move(room, enemy) == true)
    {
        enemy_walk_step(enemy);
        FIND_ABLE_BRO(room, bro, broIndex);

        switch (OBJ_ANIM_DIR(enemy))
        {
        case DIR4_UP:
        case DIR4_DOWN:
            /* walking along x: wait until it has reached or passed the hero */
            if (enemy->moveStepX >= 0)
            {
                pos = enemy->posX;
                broPos = bro->posX;
                if (pos < broPos)
                    return;
                step = enemy->moveStepX;
            }
            else
            {
                pos = enemy->posX;
                broPos = bro->posX;
                if (pos >= broPos)
                    return;
                step = -enemy->moveStepX;
            }

            if (enemy->prev.posX - step < broPos && enemy->prev.posX + step > broPos)
                enemy->moveDestX = broPos;
            else
                enemy->moveDestX = enemy->prev.posX - enemy->moveStepX;

            enemy->posX = enemy->moveDestX;
            enemy->moveDestY = enemy->posY;
            break;

        case DIR4_RIGHT:
        default:
            /* walking along y */
            if (enemy->moveStepY >= 0)
            {
                pos = enemy->posY;
                broPos = bro->posY;
                if (pos < broPos)
                    return;
                step = enemy->moveStepY;
            }
            else
            {
                pos = enemy->posY;
                broPos = bro->posY;
                if (pos >= broPos)
                    return;
                step = -enemy->moveStepY;
            }

            if (enemy->prev.posY - step < broPos && enemy->prev.posY + step > broPos)
                enemy->moveDestY = broPos;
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
        steps->now = steps->next;
    }
}

/* Heads straight back to where the dash started, at one of the four speeds. */
void beanie_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u16 *speed = enemy->ai.params.wander.speed;
    u32 mood;

    enemy->ai.vecX = enemy->ai.moveFromX;
    enemy->ai.vecY = enemy->ai.moveFromY;

    mood = RANDOM(4);
    enemy->sprite->animSpeed = enemy->animSpeed = enemy->ai.params.wander.animSpeed[(u16)mood];
    speed += (u16)mood;
    enemy->moveSpeed = *speed;
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_straight_move_step(enemy);

    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = enemy_dash;
}

/* Brings the hidden enemy `spawned` out on top of the spawner; 0 if it is in use already. */
static inline u32 spawner_show_at(struct FieldObj *spawned, struct FieldObj *spawner)
{
    if (spawned->active || spawned->u.enemy.afterBattle != 0)
        return 0;

    obj_set_visible(spawned, 1);
    obj_set_active(spawned, 1);
    obj_place(spawned, spawner->posX, spawner->posY + ONE_PIXEL, OBJ_Z(spawner) + ONE_CELL, 1, 0);

    return 1;
}

/* Unused enemy that brings out others: at the end of its animation the first free one of the two room
 * entries after it appears on top of it, then it waits 120 frames. */
void enemy_spawner_spawn(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (enemy->sprite->flags.animDone)
    {
        obj_undo_override_0(enemy);
        enemy->ai.state = enemy_spawner_open;
        if (!spawner_show_at(*(room->entries + enemy->index + 1), enemy))
            spawner_show_at(*(room->entries + enemy->index + 2), enemy);
        ai->waitTimer = 120;
    }
}

/* Picks the next move of a wandering enemy: speed, length and direction into ai.vecX/vecY. side 0-3 is that
 * side of its home; a larger value picks one of the sides where the move still fits. */
void enemy_pick_wander_move(struct FieldObj *enemy, u16 side)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    s32 x;
    s32 y;
    s16 length;
    u32 openSides[4];
    u32 rolled;
    struct Sprite *sprite;

    ai = &enemy->ai;
    wander = &enemy->ai.params.wander;
    x = TO_PIXELS(enemy->posX);
    y = TO_PIXELS(enemy->posY);
    length = enemy->ai.params.wander.length[RANDOM(2)];

    if (side > SIDE_RIGHT)
    {
        s16 margin = (enemy->ai.params.wander.edgeMargin & 1) * length;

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
        side = openSides[RANDOM(side)];
    }

    /* only the coordinate on the axis of the move is kept */
    x *= side >> 1;
    if (side >> 1)
        y = 0;

    switch (side)
    {
    case SIDE_UP:
        if (y - length < wander->areaTop)
            y = wander->areaTop - y;
        else
            y = -length;
        break;

    case SIDE_DOWN:
        if (y + length > wander->areaBottom)
            y = wander->areaBottom - y;
        else
            y = length;
        break;

    case SIDE_LEFT:
        if (x - length < wander->areaLeft)
            x = wander->areaLeft - x;
        else
            x = -length;
        break;

    case SIDE_RIGHT:
        if (x + length > wander->areaRight)
            x = wander->areaRight - x;
        else
            x = length;
        break;
    }

    rolled = RANDOM(4);
    sprite = enemy->sprite;
    side = rolled;
    sprite->animSpeed = enemy->animSpeed = wander->animSpeed[side];
    enemy->moveSpeed = wander->speed[side];
    ai->index = side;
    ai->vecX = x;
    ai->vecY = y;
    ai->floorHeight = 0;
}

/* Picks one of the four speeds and steps on to the next point of the enemy's path. The path's end follows
 * path.mode. */
void enemy_pick_path_point(struct FieldObj *enemy)
{
    union FieldObjAiParams *params;
    u32 rolled;
    u16 mood;
    struct Sprite *sprite;
    u32 seed;

    params = &enemy->ai.params;
    rolled = RANDOM(4);
    sprite = enemy->sprite;
    mood = rolled;

    sprite->animSpeed = enemy->animSpeed = params->wander.animSpeed[mood];
    enemy->moveSpeed = params->wander.speed[mood];
    enemy->ai.index = mood;

    params->path.next = params->path.cur;
    enemy->ai.vecX = params->path.x[params->path.cur];
    enemy->ai.vecY = params->path.y[params->path.cur];
    enemy->ai.floorHeight = TO_PIXELS(OBJ_Z(enemy));
    enemy->ai.ready = 0;
    STEP_ALONG_PATH(params->path, cur, enemy->ai.ready = 1);
}

/* Picks the next move of an enemy that turns by 90 degrees each time: up or down after a sideways move, else
 * left or right, for a random length but not out of its home. */
void enemy_pick_turn_move(struct FieldObj *enemy)
{
    u8 turns[2];
    struct FieldObjWander *wander;
    u16 mood;
    u32 rolled;

    struct Sprite *sprite;

    wander = &enemy->ai.params.wander;
    enemy->ai.moveFrames = PIXELS(enemy->ai.params.wander.length[RANDOM(2)]);
    rolled = RANDOM(4);
    sprite = enemy->sprite;
    mood = rolled;
    enemy->animSpeed = sprite->animSpeed = enemy->ai.params.wander.animSpeed[mood];
    enemy->moveSpeed = wander->speed[mood];
    enemy->ai.index = mood;

    if (obj_dir(enemy) & 2) /* to the right or left */
    {
        turns[0] = DIR8_UP;
        turns[1] = DIR8_DOWN;
    }
    else
    {
        turns[0] = DIR8_RIGHT;
        turns[1] = DIR8_LEFT;
    }

    obj_set_dir(enemy, turns[RANDOM(2)]);
    enemy->moveDestX = enemy->posX;
    enemy->moveDestY = enemy->posY;

    switch ((u32)enemy->dir)
    {
    case DIR8_UP:
        enemy->moveDestY = PIXELS(wander->areaTop);
        break;
    case DIR8_RIGHT:
        enemy->moveDestX = PIXELS(wander->areaRight);
        break;
    case DIR8_DOWN:
        enemy->moveDestY = PIXELS(wander->areaBottom);
        break;
    case DIR8_LEFT:
        enemy->moveDestX = PIXELS(wander->areaLeft);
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
    s16 top;
    s16 bottom;
    s16 left;
    s16 right;
    s16 length;
    s32 margin;
    u16 side;
    u32 openSides[4];
    u32 rolled;
    struct Sprite *sprite;
    u16 animSpeed;

    ai = &enemy->ai;
    wander = &enemy->ai.params.wander;
    x = TO_PIXELS(enemy->posX);
    y = TO_PIXELS(enemy->posY);

    top = TO_PIXELS(center->posY) - wander->areaTop;
    bottom = wander->areaBottom + TO_PIXELS(center->posY);
    left = TO_PIXELS(center->posX) - wander->areaLeft;
    right = wander->areaRight + TO_PIXELS(center->posX);

    length = enemy->ai.params.wander.length[RANDOM(2)];
    margin = (enemy->ai.params.wander.edgeMargin & 1) * length;
    side = 0;

    if (y - (s16)margin > top)
        openSides[side++] = SIDE_UP;
    if (y + (s16)margin < bottom)
        openSides[side++] = SIDE_DOWN;
    if (x - (s16)margin > left)
        openSides[side++] = SIDE_LEFT;
    if (x + (s16)margin < right)
        openSides[side++] = SIDE_RIGHT;
    if (side == 0)
        return;

    side = openSides[RANDOM(side)];
    x *= side >> 1;
    if (side >> 1)
        y = 0;

    switch (side)
    {
    case SIDE_UP:
        if (y - length < top)
            y = top - y;
        else
            y = -length;
        break;

    case SIDE_DOWN:
        if (y + length > bottom)
            y = bottom - y;
        else
            y = length;
        break;

    case SIDE_LEFT:
        if (x - length < left)
            x = left - x;
        else
            x = -length;
        break;

    case SIDE_RIGHT:
        if (x + length > right)
            x = right - x;
        else
            x = length;
        break;
    }

    rolled = RANDOM(4);
    sprite = enemy->sprite;
    side = rolled;

    animSpeed = wander->animSpeed[side];
    enemy->animSpeed = animSpeed;
    sprite->animSpeed = animSpeed;
    enemy->moveSpeed = wander->speed[side];
    ai->index = side;

    ai->vecX = x;
    ai->vecY = y;
    ai->floorHeight = 0;
}

/* Picks the spot where the Sworm comes up next: at one of the four radii around `center`, in one of eight
 * sectors with their own chances. */
void sworm_pick_spot(struct FieldObj *enemy, struct FieldObj *center)
{
    struct FieldObjAi *ai;
    union FieldObjAiParams *params;
    s16 *sectorWeights;
    s16 *weight;
    s16 sector;
    s32 number; /* the sum of the weights, one drawn from it, then the angle */
    s32 sectorWeight;
    s32 radiusX;
    s32 radiusY;
    s32 speed;
    s16 mood;
    struct Sprite *sprite;
    u16 animSpeed;

    ai = &enemy->ai;
    params = &enemy->ai.params;
    sectorWeights = enemy->ai.params.orbit.sectorWeights;

    weight = sectorWeights;
    sector = 8;
    number = 0;
    do
    {
        number += *weight++;
    } while (--sector > 0);

    sector = 0;
    number = RANDOM(number);
    sectorWeight = *sectorWeights;
    while (number > sectorWeight)
    {
        number -= sectorWeight;
        sectorWeights++;
        sector++;
        sectorWeight = *sectorWeights;
    }

    number = (u8)(sector * 32 - 64 + center->heading + RANDOM(32) - 16);
    radiusX = params->orbit.radii[RANDOM(4)] << 4;
    radiusY = radiusX;
    ai->vecX = TO_PIXELS(center->posX) + (gCosineTable[number & 0xFF] * radiusX) / SINE_ONE;
    ai->vecY = TO_PIXELS(center->posY) + (gSineTable[number & 0xFF] * radiusY) / SINE_ONE;
    ai->floorHeight = TO_PIXELS(enemy->posZ);

    mood = ai->index = RANDOM(4);
    sprite = enemy->sprite;
    animSpeed = params->wander.animSpeed[mood];
    enemy->animSpeed = animSpeed;
    sprite->animSpeed = animSpeed;
    speed = (s16)params->wander.speed[mood];
    enemy->moveSpeed = speed << 4;
}

/* Starts a walk with moveSpeed on each axis to (targetX, targetY), relative to the enemy if mode is 1. An
 * axis stops when it has arrived, so the enemy goes diagonally first and then straight. */
void enemy_start_walk(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 stepX;
    s32 stepY;

    MOVE_FROM_HERE(enemy, mode, targetX, targetY);
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveDestX = targetX;
    enemy->moveDestY = targetY;

    if (targetX > enemy->posX)
        stepX = (u16)enemy->moveSpeed;
    else if (targetX < enemy->posX)
        stepX = -((u16)enemy->moveSpeed);
    else
        stepX = 0;

    enemy->speedX = stepX;
    enemy->moveStepX = stepX;

    if (targetY > enemy->posY)
        stepY = (u16)enemy->moveSpeed;
    else if (targetY < enemy->posY)
        stepY = -((u16)enemy->moveSpeed);
    else
        stepY = 0;

    enemy->speedY = stepY;
    enemy->moveStepY = stepY;
    enemy->moveTime = 0;

    enemy->heading = speed_heading(&enemy->moveStepX, &enemy->moveStepY);

    ai->moveFrames = SQRT((enemy->moveDestX - enemy->moveStartX) * (enemy->moveDestX - enemy->moveStartX) +
                          (enemy->moveDestY - enemy->moveStartY) * (enemy->moveDestY - enemy->moveStartY));
    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a move in a straight line to (targetX, targetY), relative to the enemy if mode is 1;
 * enemy_straight_move_step runs it. */
void enemy_start_straight_move(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 quarterLength;
    s32 quarterX;
    s32 quarterY;

    MOVE_FROM_HERE(enemy, mode, targetX, targetY);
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

    /* the way was divided by 4 so that its square fits */
    quarterLength = SQRT(enemy->speedX * enemy->speedX + enemy->speedY * enemy->speedY);
    enemy->moveDuration = DIV(quarterLength, enemy->moveSpeed) * 4;
    enemy->ai.moveFrames = quarterLength * 4;
    enemy->moveTime = 0;

    if ((enemy->speedX | enemy->speedY) != 0)
        enemy->heading = (u32)(vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8;
    else
        enemy->heading = NO_HEADING;

    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a throw to (targetX, targetY), relative to the enemy if mode is 1: it slows down so that it stops
 * at the target and then comes back the same way (enemy_boomerang_step). */
void enemy_start_boomerang(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    s32 dist;

    MOVE_FROM_HERE(enemy, mode, targetX, targetY);
    enemy->moveDestX = enemy->posX;
    enemy->moveDestY = enemy->posY;
    enemy->moveStartX = targetX;
    enemy->moveStartY = targetY;

    dist = SQRT((targetX - enemy->posX) * ((targetX - enemy->posX) / 4) / 4 +
                (targetY - enemy->posY) * ((targetY - enemy->posY) / 4) / 4);

    enemy->moveStepX = enemy->moveSpeed;
    enemy->speedX = enemy->moveSpeed;
    enemy->gravity = -stop_accel(enemy->moveSpeed, dist * 4);
    if (enemy->gravity == 0)
        enemy->gravity = 1;

    enemy->moveTime = 0;
    enemy->ai.thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a move towards (targetX, targetY) that gets faster on the way (enemy_accel_move_step); moveStartX/Y
 * hold the speed reached so far. */
void enemy_start_accel_move(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 vx;
    s32 vy;

    MOVE_FROM_HERE(enemy, mode, targetX, targetY);
    enemy->moveStartX = 0;
    enemy->moveStartY = 0;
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
        enemy->moveStartX = 0;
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
        enemy->moveStartY = 0;
        vy = 0;
    }

    enemy->speedY = vy;
    enemy->moveStepY = vy;
    enemy->moveTime = 0;

    enemy->heading = speed_heading(&enemy->moveStepX, &enemy->moveStepY);

    ai->moveFrames = SQRT((enemy->moveDestX - enemy->posX) * (enemy->moveDestX - enemy->posX) +
                          (enemy->moveDestY - enemy->posY) * (enemy->moveDestY - enemy->posY));
    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a walk with moveSpeed in the direction the enemy faces. */
void enemy_start_move_forward(struct FieldObj *enemy)
{
    switch (enemy->dir)
    {
    case DIR8_UP:
        enemy->moveStepX = 0;
        enemy->moveStepY = -enemy->moveSpeed;
        break;

    case DIR8_UP_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = -enemy->moveSpeed;
        break;

    case DIR8_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = 0;
        break;

    case DIR8_DOWN_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = enemy->moveSpeed;
        break;

    case DIR8_DOWN:
        enemy->moveStepX = 0;
        enemy->moveStepY = enemy->moveSpeed;
        break;

    case DIR8_DOWN_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = enemy->moveSpeed;
        break;

    case DIR8_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = 0;
        break;

    case DIR8_UP_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = -enemy->moveSpeed;
        break;
    }

    enemy->speedX = enemy->moveStepX;
    enemy->speedY = enemy->moveStepY;
    enemy->moveTime = 0;
    enemy->ai.thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Makes the enemy hop along with its move if its speed has a hop height and it is on the ground. */
void enemy_try_start_hop(struct FieldObj *enemy)
{
    u16 hopHeight = enemy->ai.params.wander.hopHeight[enemy->ai.index];

    if (enemy->jumpFrame == -1)
    {
        if (hopHeight != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->ai.hopHeight = hopHeight;
            enemy->ai.moveLength = enemy->ai.moveFrames;

            enemy->jumpStartZ = OBJ_Z(enemy);
            enemy->jumpStartOffset = enemy->zOffset;
            enemy->jumpSpeed = enemy->moveSpeed;
            enemy->jumpFrame = 0;
            enemy->jumpRuns = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* Makes the enemy jump with the jump speed and gravity of its walking speed, unless it is in the air
 * already. */
void enemy_try_start_jump(struct FieldObj *enemy)
{
    s16 jumpSpeed = enemy->ai.params.wander.jumpSpeed[enemy->ai.index];
    s16 gravity = enemy->ai.params.wander.jumpGravity[enemy->ai.index];

    if (enemy->jumpFrame == -1)
    {
        if ((jumpSpeed | gravity) != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;

            enemy->jumpStartZ = OBJ_Z(enemy);
            enemy->jumpStartOffset = enemy->zOffset;
            enemy->jumpSpeed = enemy->speedZ = jumpSpeed;
            enemy->gravity = gravity;
            enemy->jumpFrame = 0;
            enemy->jumpRuns = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* Unused: as enemy_try_start_hop, for an arc from floorHeight that lasts as long as the move. */
void enemy_try_start_swoop(struct FieldObj *enemy)
{
    if (enemy->jumpFrame == -1)
    {
        if (enemy->ai.moveFrames != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->ai.hopHeight = TO_PIXELS(OBJ_Z(enemy)) - enemy->ai.floorHeight;
            enemy->ai.moveLength = enemy->ai.moveFrames * 2;

            enemy->jumpStartZ = PIXELS(enemy->ai.floorHeight);
            enemy->jumpStartOffset = 0;
            enemy->jumpSpeed = enemy->moveSpeed / 2;
            enemy->jumpFrame = enemy->ai.moveLength / (enemy->jumpSpeed * 8);
            enemy->jumpRuns = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* One frame of a walk. An axis that has reached its target stops there. */
void enemy_walk_step(struct FieldObj *enemy)
{
    s32 stepX;
    s32 stepY;

    if (!enemy->disabled)
    {
        enemy->posX += enemy->moveStepX;
        enemy->posY += enemy->moveStepY;
        enemy->moveTime++;

        stepX = enemy->moveStepX;
        if ((stepX > 0 && enemy->posX + ONE_PIXEL > enemy->moveDestX) ||
            (stepX < 0 && enemy->posX - ONE_PIXEL < enemy->moveDestX) || stepX == 0)
        {
            enemy->posX = enemy->moveDestX;
        }

        stepY = enemy->moveStepY;
        if ((stepY > 0 && enemy->posY + ONE_PIXEL > enemy->moveDestY) ||
            (stepY < 0 && enemy->posY - ONE_PIXEL < enemy->moveDestY) || stepY == 0)
        {
            enemy->posY = enemy->moveDestY;
        }
    }
}

/* One frame of a straight move: the enemy stands at the elapsed part of the way, so it ends exactly at the
 * target. */
void enemy_straight_move_step(struct FieldObj *enemy)
{
    if (!enemy->disabled)
    {
        if (++enemy->moveTime >= enemy->moveDuration)
        {
            /* arrived */
            enemy->posX = enemy->moveDestX;
            enemy->posY = enemy->moveDestY;
        }
        else
        {
            enemy->posX =
                (DIV(enemy->moveTime * enemy->moveStepX, enemy->moveDuration) << 2) + enemy->moveStartX;
            enemy->posY =
                (DIV(enemy->moveTime * enemy->moveStepY, enemy->moveDuration) << 2) + enemy->moveStartY;
        }
    }
}

/* One frame of a throw (enemy_start_boomerang): out until the speed is used up, then back faster and faster
 * until it has the speed of the start again. */
void enemy_boomerang_step(struct FieldObj *enemy)
{
    s32 dx;
    s32 dy;

    if (!enemy->disabled)
    {
        enemy->moveTime++;

        /* one step along the line from the start (moveDestX, moveDestY) to the target (moveStartX,
         * moveStartY) */
        dx = (enemy->moveStartX - enemy->moveDestX) / 4;
        dy = (enemy->moveStartY - enemy->moveDestY) / 4;
        if ((dx | dy) != 0)
        {
            s32 len = SQRT(dx * dx + dy * dy);

            enemy->posX += DIV(dx * enemy->moveStepX, len);
            enemy->posY += DIV(dy * enemy->moveStepX, len);
        }

        enemy->moveStepX -= enemy->gravity;
        if (enemy->moveStepX <= 0)
        {
            enemy->stoppedByTiles = 0;
            if (-enemy->moveStepX >= enemy->moveSpeed)
            {
                enemy->posX = enemy->moveDestX;
                enemy->posY = enemy->moveDestY;
            }
        }
    }
}

/* The fastest an accelerating move gets, to the right or down (not checked for the other two sides) */
#define ACCEL_MOVE_MAX_SPEED PIXELS(6)

/* One frame of an accelerating move; an axis that has reached its target stops there. */
void enemy_accel_move_step(struct FieldObj *enemy)
{
    s32 speedX;
    s32 speedY;

    if (!enemy->disabled)
    {
        enemy->posX += enemy->moveStartX;
        enemy->posY += enemy->moveStartY;
        enemy->speedX = enemy->moveStartX;
        enemy->speedY = enemy->moveStartY;
        enemy->moveStartX += enemy->moveStepX;
        enemy->moveStartY += enemy->moveStepY;

        if (enemy->moveStartX > ACCEL_MOVE_MAX_SPEED)
            enemy->moveStartX = ACCEL_MOVE_MAX_SPEED;
        if (enemy->moveStartY > ACCEL_MOVE_MAX_SPEED)
            enemy->moveStartY = ACCEL_MOVE_MAX_SPEED;

        enemy->moveTime++;
        speedX = enemy->moveStartX;
        if ((speedX > 0 && enemy->posX + ONE_PIXEL > enemy->moveDestX) ||
            (speedX < 0 && enemy->posX - ONE_PIXEL < enemy->moveDestX) || speedX == 0)
        {
            enemy->posX = enemy->moveDestX;
        }

        speedY = enemy->moveStartY;
        if ((speedY > 0 && enemy->posY + ONE_PIXEL > enemy->moveDestY) ||
            (speedY < 0 && enemy->posY - ONE_PIXEL < enemy->moveDestY) || speedY == 0)
        {
            enemy->posY = enemy->moveDestY;
        }
    }
}

/* Flags at the start of a hit box record */
#define HIT_BOX_IN_TILES 1
#define HIT_BOX_RELATIVE 2 /* to the object's position */

/* An edge of a hit box record in pixels: of a tile, its middle */
static inline s32 hit_box_edge(s32 stored, u8 *flags)
{
    s32 inTiles = *flags & HIT_BOX_IN_TILES;
    s32 edge;

    if (inTiles)
        stored <<= 4;
    edge = stored;
    if (inTiles)
        edge += 8;

    return edge;
}

static inline void count_wait_timer(struct FieldObj *body)
{
    body->ai.waitTimer--;
}

/* One frame of a hop: the height above the ground follows the parabola until the enemy is down again. */
void enemy_hop_step(struct FieldObj *enemy)
{
    if (enemy->jumpFrame != -1)
    {
        enemy->jumpFrame++;
        enemy->zOffset =
            hop_height(enemy->jumpFrame, enemy->ai.moveLength, enemy->ai.hopHeight, enemy->jumpSpeed) +
            enemy->jumpStartZ - enemy->posZ;
        if (enemy->zOffset <= 0)
        {
            enemy->zOffset = 0;
            enemy->jumpFrame = -1;
            enemy->jumpRuns = 0;
        }
    }
}

/* One frame of circling round (moveStartX, moveStartY) on an ellipse with the radii moveDestX and moveDestY,
 * at the height moveStartOffset (all in pixels). */
void enemy_circle_step(struct FieldObj *enemy)
{
    enemy->posX = (enemy->moveDestX * gCosineTable[enemy->arcPos & 0xFF]) / 64 + PIXELS(enemy->moveStartX);

    enemy->posY = (enemy->moveDestY * gSineTable[enemy->arcPos & 0xFF]) / 64 + PIXELS(enemy->moveStartY);

    enemy->zOffset = PIXELS(enemy->moveStartOffset) - enemy->posZ;
    enemy->arcPos = (enemy->arcPos + enemy->arcStep) & 0xFF;

    enemy->speedX = enemy->posX - enemy->prev.posX;
    enemy->speedY = enemy->posY - enemy->prev.posY;
}

/* Picks the side (enum Side) for the next move: with stepXChance percent towards the bro sideways, with
 * stepYChance percent up or down; SIDE_ANY if neither comes up or the area ends there. */
u32 enemy_pick_dir_to_bro(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *bro;
    s32 x;
    s32 y;
    u8 keepsClear;
    s16 margin;
    s16 roll;

    if ((wander->stepXChance | wander->stepYChance) == 0)
        return SIDE_ANY;

    bro = room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    x = TO_PIXELS(enemy->posX);
    y = TO_PIXELS(enemy->posY);
    keepsClear = wander->edgeMargin & 1;
    margin = wander->length[0] * keepsClear;

    if (bro == NULL)
        return SIDE_ANY;

    roll = RANDOM(100);
    if (wander->stepXChance > roll)
    {
        if (enemy->posX >= bro->posX)
        {
            if (x - margin <= wander->areaLeft)
                return SIDE_ANY;
            return SIDE_LEFT;
        }

        if (x + margin >= wander->areaRight)
            return SIDE_ANY;
        return SIDE_RIGHT;
    }

    roll -= wander->stepXChance;
    if (wander->stepYChance <= roll)
        return SIDE_ANY;

    if (enemy->posY >= bro->posY)
    {
        if (y - margin <= wander->areaTop)
            return SIDE_ANY;
        return SIDE_UP;
    }

    if (margin + y >= wander->areaBottom)
        return SIDE_ANY;
    return SIDE_DOWN;
}

/* Loads the wandering parameters at `index` of the enemy's record into ai.params. The first word says which
 * of the groups follow (enum WanderGroup). */
void enemy_load_wander(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *cursor;
    s16 i;
    u16 *src = (u16 *)enemy->ai.rec + index;
    s16 groups = *src++;

    if (groups & WANDER_WAIT)
    {
        for (i = 0; i <= 3; i++)
            wander->wait[i] = *src++;
    }

    if (groups & WANDER_SPEED)
    {
        for (i = 0; i <= 3; i++)
            wander->speed[i] = *src++;
    }

    if (groups & WANDER_ANIM_SPEED)
    {
        cursor = (u8 *)src;
        for (i = 0; i <= 3; i++, cursor++)
            wander->animSpeed[i] = SPEED_BYTE_16THS(*cursor);

        src = (u16 *)cursor;
    }

    if (groups & WANDER_JUMP_SPEED)
    {
        for (i = 0; i <= 3; i++)
            wander->jumpSpeed[i] = *src++;
    }

    if (groups & WANDER_JUMP_GRAVITY)
    {
        for (i = 0; i <= 3; i++)
            wander->jumpGravity[i] = *src++;
    }

    cursor = (u8 *)src;

    if (groups & WANDER_LENGTH)
    {
        wander->length[0] = *cursor << 4;
        cursor++;
        wander->length[1] = *cursor << 4;
        cursor++;
    }

    if (groups & WANDER_CHANCE)
    {
        wander->stepXChance = cursor[0];
        wander->stepYChance = cursor[1];
    }

    if (groups & WANDER_SPIKED)
        enemy->u.enemy.spiked = (u16)groups >> 12;
}

/* The same for PackedWanderParams, whose speeds are one byte each. */
void enemy_load_packed_wander(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *cursor;
    s16 i;
    u16 *src = (u16 *)enemy->ai.rec + index;
    s16 groups = *src++;

    if (groups & WANDER_WAIT)
    {
        for (i = 0; i <= 3; i++)
            wander->wait[i] = *src++;
    }

    cursor = (s8 *)src;

    if (groups & WANDER_SPEED)
    {
        for (i = 0; i <= 3; i++, cursor++)
            wander->speed[i] = SPEED_BYTE(*cursor);
    }

    if (groups & WANDER_ANIM_SPEED)
    {
        for (i = 0; i <= 3; i++, cursor++)
            wander->animSpeed[i] = SPEED_BYTE_16THS(*cursor);
    }

    if (groups & WANDER_LENGTH)
    {
        wander->length[0] = *cursor << 4;
        cursor++;
        wander->length[1] = *cursor << 4;
        cursor++;
    }

    if (groups & WANDER_CHANCE)
    {
        wander->stepXChance = cursor[0];
        wander->stepYChance = cursor[1];
    }

    if (groups & WANDER_SPIKED)
        enemy->u.enemy.spiked = (u16)groups >> 12;
}

/* Loads the enemy's home from its sensor. The first word says whether it is in tiles (bit 0) and relative to
 * where the enemy stands (bit 1). */
void enemy_load_area(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 *record = (s16 *)enemy->ai.sensor + index;
    s16 *edge = record + 1;
    u8 *flags = (u8 *)record;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    left = *edge++;
    wander->areaLeft = hit_box_edge(left, flags);
    top = *edge++;
    wander->areaTop = hit_box_edge(top, flags);
    right = *edge++;
    wander->areaRight = hit_box_edge(right, flags);
    bottom = *edge;
    wander->areaBottom = hit_box_edge(bottom, flags);

    wander->areaLeft = wander->areaLeft + (*flags & HIT_BOX_RELATIVE ? TO_PIXELS(enemy->posX) : 0);
    wander->areaTop = wander->areaTop + (*flags & HIT_BOX_RELATIVE ? TO_PIXELS(enemy->posY) : 0);
    wander->areaRight = wander->areaRight + (*flags & HIT_BOX_RELATIVE ? TO_PIXELS(enemy->posX) : 0);
    wander->areaBottom = wander->areaBottom + (*flags & HIT_BOX_RELATIVE ? TO_PIXELS(enemy->posY) : 0);
}

/* Loads the enemy's path from its sensor: mode, flag, number of points and the points. */
void enemy_load_path(struct FieldObj *enemy, s16 index)
{
    struct FieldObjPath *path = &enemy->ai.params.path;
    u8 *params = (u8 *)((s16 *)enemy->ai.sensor + index);
    u16 *point = (u16 *)&params[2];
    s16 *x;
    s16 *y;
    s16 count;

    path->mode = *params++;
    path->random = *params;
    x = path->x;
    y = path->y;
    path->count = count = *point++;
    path->next = 0;
    path->cur = 0;
    path->backward = 0;

    do
    {
        *x++ = *point++;
        *y++ = *point++;
    } while (--count > 0);
}

/* Loads where the Sworm may come up: hold times, radii and the chances of the eight sectors. */
void sworm_load_orbit(struct FieldObj *enemy, s16 index)
{
    struct FieldObjOrbit *orbit = &enemy->ai.params.orbit;
    u16 *holdTime = enemy->ai.rec + index * 2;
    s8 *bytes = (s8 *)(holdTime + 4);
    s16 i;

    for (i = 0; i < 4; i++, bytes++)
    {
        orbit->holdTimes[i] = *holdTime++;
        orbit->radii[i] = bytes[0];
        orbit->sectorWeights[i] = bytes[4];
        orbit->sectorWeights[i + 4] = bytes[8];
    }
}

/* Whether the enemy's move still goes on (1) or has ended (0): it has arrived, or something blocked it. */
bool enemy_check_move(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 blocked = 0;

    if (!(enemy->ai.thread.flags & FIELD_SCRIPT_ENEMY_MOVES))
        return false;
    if (enemy->posX == enemy->moveDestX && enemy->posY == enemy->moveDestY)
    {
        obj_end_move(enemy);
        enemy->ai.thread.flags ^= FIELD_SCRIPT_ENEMY_MOVES;
        return false;
    }

    AI_STOPPED_X(ai) = 0;
    AI_STOPPED_Y(ai) = 0;
    ai->bit4 = 0;
    ai->bit5 = 0;

    if (enemy->objSides)
    {
        /* Something is in the way. Meant is probably to go on into an enemy with some bit set, but this takes
         * the room for an array of objects, so the byte is some other one of the room. */
        if (enemy->type != FIELD_OBJ_ENEMY || (enemy->touchedIndex & 0xFE) != 0 ||
            !(((struct FieldObj *)room)[enemy->touchedIndex].u.bro.attachedSave.filler2 & 8))
        {
            if (!(enemy->moved & OBJ_MOVED_XY) && !(enemy->moved & OBJ_MOVED_UP_DOWN))
            {
                enemy->speedY = 0;
                enemy->speedX = 0;

                if (enemy->moveStopsAtObjs)
                {
                    if (enemy->moveTime != 0)
                        enemy->moveTime--;

                    enemy->jumpFrame = -1;
                    enemy->jumpRuns = 0;
                    return false;
                }
            }

            blocked |= 1;
        }
    }

    if (HIT_TILE(enemy))
    {
        if (!(enemy->moved & OBJ_MOVED_UP_DOWN))
        {
            enemy->speedY = 0;
            enemy->speedX = 0;

            if (enemy->moveStopsAtTiles)
            {
                if (enemy->moveTime != 0)
                    enemy->moveTime--;

                enemy->jumpFrame = -1;
                enemy->jumpRuns = 0;
                return false;
            }
        }

        blocked |= 1;
    }

    if (blocked && enemy->moveTime != 0)
    {
        enemy->moveTime--;
    }
    else
    {
        enemy->speedX = enemy->moveStepX;
        enemy->speedY = enemy->moveStepY;
    }

    return true;
}

/* Whether an enemy at (x, y, z) would stand on Luigi while he is buried in the ground. (The last test mixes
 * pixels with the 24.8 depth of the enemy, so it never fails.) */
bool enemy_on_buried_luigi(struct Room *room, struct FieldObj *enemy, u32 x, u32 y, u32 z)
{
    s32 luigiX, luigiY, luigiZ;
    s32 pixelX = x, pixelY = y, pixelZ = z;
    s32 luigiWidth, luigiDepth, halfWidth, left;
    u16 luigiHalfWidth;

    luigiX = TO_PIXELS(room->entries[1]->posX);
    luigiY = TO_PIXELS(room->entries[1]->posY);
    luigiZ = TO_PIXELS(room->entries[1]->posZ);
    luigiWidth = room->entries[1]->tileBoxWidth >> 8;
    luigiDepth = room->entries[1]->tileBoxDepth >> 8;
    pixelX /= 256;
    pixelY /= 256;
    pixelZ /= 256;

    if (room->pairMove != PAIR_MOVE_UNDERGROUND)
        return false;
    if (!room->entries[1]->active)
        return false;
    if (luigiZ != pixelZ)
        return false;

    luigiHalfWidth = luigiWidth >> 1;
    left = luigiX - luigiHalfWidth - 2;
    halfWidth = enemy->tileBoxWidth >> 9;
    if (left > pixelX + halfWidth)
        return false;
    if (luigiX + luigiHalfWidth + 2 < pixelX - halfWidth)
        return false;
    if (luigiY - luigiDepth - 2 > pixelY)
        return false;
    if (luigiY + 2 < pixelY - enemy->tileBoxDepth)
        return false;
    return true;
}

/* Height of a hop after `frames` frames: a parabola as wide as the hop's length and `height` high. */
u32 hop_height(u32 frames, u32 dist, u32 height, u32 speed)
{
    dist = (s32)dist / 8;
    frames *= speed;
    frames -= dist;
    return PIXELS(DIV(-height * frames * frames, dist * dist) + height);
}

/* The room entry at index; for an index behind the last one (ROOM_ACTIVE_BRO) the active bro, NULL if there
 * is none. */
struct FieldObj *room_entry_or_bro(struct Room *room, u16 index)
{
    u8 active;

    if (index < room->entryCount)
        return room_entry(room, index);
    if (!room_find_able_bro(room, &active))
        return NULL;
    return room_entry(room, active);
}

/* Loads the start and the speed of the bobbing. */
void enemy_load_bob(struct FieldObj *enemy, s16 index)
{
    s16 *bob = (s16 *)enemy->ai.rec + index;

    enemy->arcPos = bob[0];
    enemy->arcStep = bob[1];
}

/* Loads the time between two looks for a bro. */
void enemy_load_timer(struct FieldObj *enemy, s16 index)
{
    enemy->ai.timer = ((u16 *)enemy->ai.rec)[index];
}

/* Loads the enemy's home from four bytes of its record: the tiles at its corners. */
void enemy_load_area_bytes(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *edge = enemy->ai.rec + index * 2;

    wander->areaLeft = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaTop = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaRight = CELL_MIDDLE(edge[0]);
    wander->areaBottom = CELL_MIDDLE(edge[1]);
}

/* Loads the enemy's home from its sensor: the tiles at its corners. The edges go through the middle of these
 * tiles. */
void enemy_load_area_tiles(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 *edge = (s16 *)enemy->ai.sensor + index;

    wander->areaLeft = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaTop = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaRight = CELL_MIDDLE(edge[0]);
    wander->areaBottom = CELL_MIDDLE(edge[1]);
}

/* Loads only the four wait times. */
void enemy_load_waits(struct FieldObj *enemy, s16 index)
{
    u16 *wait = (u16 *)enemy->ai.rec + index;
    s16 i;

    for (i = 0; i < 4; i++, wait++)
        enemy->ai.params.wander.wait[i] = *wait;
}

/* Picks one of the four walking speeds with its animation speed. */
void enemy_pick_speed(struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 pick = RANDOM(4);

    enemy->sprite->animSpeed = enemy->animSpeed = wander->animSpeed[(u16)pick];
    enemy->moveSpeed = wander->speed[(u16)pick];
}

void enemy_noop_1(void)
{
}

void enemy_noop_2(void)
{
}

/* Unused: as dry_bones_wait_throw, but the next step runs at once. */
void dry_bones_wait_then_run(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;

    count_wait_timer(body);

    if (enemy->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = body->ai.steps.afterWait;
        steps->now(room, enemy, steps);
    }
}

/* Counts down the wait before the bone flies; then the bone's next step comes up. */
void dry_bones_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;

    if (--body->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = body->ai.steps.afterWait;
    }
}

/* One frame of bobbing up and down on a sine. */
void enemy_bob_step(struct FieldObj *enemy)
{
    enemy->zOffset += gSineTable[enemy->arcPos & 0xFF] / 128;
    enemy->arcPos = (((enemy->arcStep * enemy->animSpeed) + 8) / 16 + enemy->arcPos) & 0xFF;
}

/* One frame of a jump, until the enemy is on the ground again. */
void enemy_jump_step(struct FieldObj *enemy)
{
    if (enemy->jumpFrame != -1)
    {
        enemy->zOffset += enemy->speedZ;
        enemy->speedZ -= enemy->gravity;
        enemy->jumpFrame++;

        if (enemy->zOffset <= 0)
        {
            enemy->zOffset = 0;
            enemy->jumpFrame = -1;
            enemy->jumpRuns = 0;
        }
    }
}

void enemy_noop_3(void)
{
}

/* Opens the spawner (enemy_spawner_spawn). */
void enemy_spawner_open(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    room_entry_or_bro(room, wander->linkIndex);
    obj_set_state(enemy, OBJ_STATE_PLAY);
    obj_save_anim(enemy, 0);
    obj_set_dir_anim(enemy, (enemy->dir >> 1) + SPAWNER_ANIM_OPEN, 0);
    obj_set_anim_speed(enemy, ANIM_SPEED(1));

    enemy->ai.state = enemy_spawner_spawn;
}

/* Goes on with steps->next. */
void enemy_next_handler(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.ready = 1;
    enemy->ai.busy = 0;
    steps->now = steps->next;
}

/* Puts the state from before the rest back and goes on with steps->next. */
void beanie_get_up(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->stateChanged)
        obj_undo_override_0(enemy);
    steps->now = steps->next;
}

/* Starts a dash at the active bro, or at the leader if none is active. */
void enemy_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    FIND_ABLE_BRO(room, bro, broIndex);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, bro->posX, bro->posY);
    enemy_straight_move_step(enemy);
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    AI_STOPPED_Y(&enemy->ai) = 0;
    AI_STOPPED_X(&enemy->ai) = 0;
    steps->now = enemy_dash;
}

/* Dashes until the move is over, then goes on with steps->next. */
void enemy_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        steps->now = steps->next;
    }
}

/* Runs the current step until it is done, then changes to ai.nextState. */
void enemy_run_until_ready(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (!enemy->ai.busy && (enemy->ai.ready & 1))
        enemy->ai.state = enemy->ai.nextState;
}

/* Loads the path and starts walking it. */
void spiny_walker_enter(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_path(enemy, 0);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move;
    enemy->ai.steps.next = enemy_path_start_move;
    enemy->ai.state(room, enemy);
}

/* Starts the next move of a wandering enemy, more often towards the bro (enemy_pick_dir_to_bro). */
void enemy_start_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, enemy_pick_dir_to_bro(room, enemy));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Loads the wandering parameters and starts to wander. */
void spiny_wanderer_enter(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps;

    enemy_load_wander(enemy, 0);
    enemy_load_area(enemy, 0);
    enemy->ai.state = enemy_run_bobbing;
    steps = &enemy->ai.steps;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    steps->now(room, enemy, steps);

    if (enemy->arcStep != 0)
        enemy_bob_step(enemy);
}

/* Behaviour 9: a Spiny that walks along a path. */
void spiny_walker_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 0;
    spiny_walker_enter(room, enemy);
}

/* Behaviour 8: a Spiny that only wanders. */
void spiny_wanderer_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 1;
    spiny_wanderer_enter(room, enemy);
}

/* Starts a hop within the home that moves along with the room entry linkIndex. */
void enemy_start_hop_around(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy_pick_move_around(enemy, room_entry_or_bro(room, wander->linkIndex));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    steps->now = enemy_wander_hop;
}

/* Starts a move within the home that moves along with the room entry linkIndex. */
void enemy_start_move_around(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy_pick_move_around(enemy, room_entry_or_bro(room, wander->linkIndex));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Circles, facing the way it goes. */
void enemy_circle(struct Room *room, struct FieldObj *enemy)
{
    u32 dir;

    enemy_circle_step(enemy);
    dir = vector_dir8_u16(enemy->posX - enemy->prev.posX, enemy->posY - enemy->prev.posY);
    if (dir != enemy->dir)
        obj_set_dir(enemy, dir);
    enemy->speedX = 1; /* so that it counts as moving */
}

/* Hopping with a turn after each move. Once the move is over the enemy waits one of its four times and goes
 * on with steps->next. */
void enemy_turn_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
    {
        enemy_walk_step(enemy);
        if (!enemy->jumpRuns)
            enemy_try_start_hop(enemy);
    }
    else
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
        steps->now = enemy->ai.waitTimer == 0 ? steps->next : enemy_wait;
    }
}

/* Starts a hop at right angles to the last one. */
void enemy_start_turn_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_turn_move(enemy);
    enemy_start_move_forward(enemy);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    steps->now = enemy_turn_hop;
}

/* Runs the current step of an enemy that hops. */
void enemy_run_hopping(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->jumpRuns)
        enemy_hop_step(enemy);
}

/* Follows on a wait: puts the state from before it back and runs steps->next at once. */
void enemy_end_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->stateChanged)
        obj_undo_override_0(enemy);
    steps->next(room, enemy, steps);
}

/* Starts a hop to a random side of its home. */
void enemy_start_wander_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, SIDE_ANY);
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    enemy_hop_step(enemy);
    steps->now = enemy_wander_hop;
}

/* Waits one of the four times and goes on with steps->next after it. */
static inline void enemy_rest_after_move(struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
    if (enemy->ai.waitTimer != 0)
    {
        steps->now = enemy_wait;
        enemy->ai.steps.afterWait = steps->next;
    }
    else
    {
        steps->now = steps->next;
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
    }
}

/* Walks to the next point of the path, then waits one of the four times and goes on with
 * ai.steps.afterWait. */
void enemy_path_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
        enemy_straight_move_step(enemy);
    else
        enemy_rest_after_move(enemy, steps);
}

/* Starts the way to the next point of the path. */
void enemy_path_start_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_path_point(enemy);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_straight_move_step(enemy);
    steps->now = enemy_path_move;
}

/* Wandering. Once the move is over the enemy waits one of its four times, then starts the next one. */
void enemy_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
        enemy_walk_step(enemy);
    else
        enemy_rest_after_move(enemy, steps);
}

/* Starts a move to a random side of its home. */
void enemy_start_random_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, SIDE_ANY);
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Runs the current step of an enemy that bobs up and down, if arcStep is set. */
void enemy_run_bobbing(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->arcStep != 0)
        enemy_bob_step(enemy);
}

void enemy_mode_spawner(struct Room *room, struct FieldObj *enemy)
{
    enemy_spawner_open(room, enemy);
}

/* Behaviour 7, unused: hops around a room entry. */
void enemy_mode_hop_around(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_hop_around;
    enemy->ai.steps.next = enemy_start_hop_around;
    enemy->ai.steps.afterWait = enemy_end_wait;
    enemy->ai.state(room, enemy);
}

/* Behaviour 6, unused: wanders around a room entry. */
void enemy_mode_wander_around(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_move_around;
    enemy->ai.steps.next = enemy_start_move_around;
    enemy->ai.state(room, enemy);
}

/* Behaviour 5, unused: circles round a point. */
void enemy_mode_circle(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_circle;
    enemy->ai.state(room, enemy);
}

/* Behaviour 4, unused: hops and turns by 90 degrees after each hop. */
void enemy_mode_turn_hop(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run_hopping;
    enemy->ai.steps.now = enemy_start_turn_hop;
    enemy->ai.steps.next = enemy_start_turn_hop;
    enemy->ai.steps.afterWait = enemy_start_turn_hop;
    enemy->ai.state(room, enemy);
}

/* Behaviour 3, unused: wanders in hops. */
void enemy_mode_wander_hop(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_wander_hop;
    enemy->ai.steps.next = enemy_start_wander_hop;
    enemy->ai.steps.afterWait = enemy_end_wait;
    enemy->ai.state(room, enemy);
}

/* Behaviour 2, unused: walks along a path and turns round with every move. */
void enemy_mode_path_reversing(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move_reversing;
    enemy->ai.steps.next = enemy_path_start_move_reversing;
    enemy->ai.state(room, enemy);
}

/* Behaviour 1, unused: walks along a path. */
void enemy_mode_path(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move;
    enemy->ai.steps.next = enemy_path_start_move;
    enemy->ai.state(room, enemy);
}

/* Behaviour 0, unused: wanders. */
void enemy_mode_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_random_move;
    enemy->ai.steps.next = enemy_start_random_move;
    enemy->ai.state(room, enemy);
}
