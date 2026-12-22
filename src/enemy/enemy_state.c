/* Starts of enemy states that begin with a random choice: where to wander, when to rest. */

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
#include "struct/enemy_params.h"

/* Moves the number `point` of a path one on, or one back if the path is run backwards, or either by chance if it is
 * `random`. Behind an end the path starts over, turns round or stays; `atEnd` is what else happens when it stays at the
 * last point. */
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
            case PATH_TURNS:                                                             \
                (path).backward = 1;                                                     \
                (path).point -= 2;                                                       \
                break;                                                                   \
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
        case PATH_TURNS:                                                                 \
            (path).backward = 0;                                                         \
            (path).point += 2;                                                           \
            break;                                                                       \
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
    ai->floorHeight = TO_PIXELS(enemy->posZ + enemy->zOffset);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, PIXELS(ai->vecX), PIXELS(ai->vecY));
    enemy_straight_move_step(enemy);
    steps->now = enemy_path_move;
}

/* Wandering in hops. Once the move is over the enemy waits one of its four times and goes on with
 * steps->next; with no wait it goes on at once. */
void enemy_wander_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 done = 0;
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
    }
    else
    {
        done = enemy->ai.hopHeight == 0;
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
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
        if (enemy->ai.waitTimer != 0)
        {
            obj_set_state(enemy, enemy->ai.params.wander.waitState);
            steps->now = enemy_wait;
        }
        else
            steps->now = steps->next;
    }
}

/* Further than it can come before it is level with the bro */
#define WALK_ENDLESS 0xFFFFF
#define WALK_ENDLESS_BACK 0x80000000

/* Starts walking along the axis across its facing until it is level with the active bro; if it is already,
 * goes straight on to steps->next. */
void laser_snifit_start_align(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex;
    struct FieldObj *bro;

    if (room_find_able_bro(room, &broIndex) == 0)
    {
        broIndex = room->leader;
    }
    bro = room_entry(room, broIndex);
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
    sprite->oam.bits.flipX = flipX;
}

/* Lies down after its dash for one of the four waits, then gets up (beanie_get_up). */
void beanie_start_rest(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;
    u32 flipX = sprite->oam.bits.flipX;

    obj_set_state(enemy, OBJ_STATE_PLAY);
    obj_save_anim(enemy, 0);
    obj_set_dir_anim(enemy, sprite->anim + 4, 0);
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
        enemy->ai.thread.flags &= 0xFFFF ^ FIELD_SCRIPT_BEHAVE;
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
        enemy->ai.thread.flags &= 0xFFFF ^ FIELD_SCRIPT_BEHAVE;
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

    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
        if (room_find_able_bro(room, &broIndex) == 0)
            broIndex = room->leader;
        bro = room_entry(room, broIndex);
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
    {
        return 0;
    }
    obj_set_visible(spawned, 1);
    obj_set_active(spawned, 1);
    obj_place(spawned, spawner->posX, spawner->posY + ONE_PIXEL, spawner->posZ + spawner->zOffset + ONE_CELL,
              1, 0);
    return 1;
}

/* Unused enemy that brings out others: at the end of its animation the first free one of the two room
 * entries after it appears on top of it, then it waits 120 frames. */
void enemy_spawner_spawn(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (enemy->sprite->flags.bits.animDone)
    {
        obj_undo_override_0(enemy);
        enemy->ai.state = enemy_spawner_open;
        if (!spawner_show_at(*(room->entries + enemy->index + 1), enemy))
        {
            spawner_show_at(*(room->entries + enemy->index + 2), enemy);
        }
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
    enemy->ai.floorHeight = TO_PIXELS(enemy->posZ + enemy->zOffset);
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
    number = (u8)(sector * 32 - 0x40 + center->heading + RANDOM(0x20) - 0x10);
    radiusX = params->orbit.radii[RANDOM(4)] << 4;
    radiusY = radiusX;
    ai->vecX = TO_PIXELS(center->posX) + (gCosineTable[number & 0xFF] * radiusX) / 0x4000;
    ai->vecY = TO_PIXELS(center->posY) + (gSineTable[number & 0xFF] * radiusY) / 0x4000;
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

    enemy->ai.moveFromX = TO_PIXELS(enemy->posX);
    enemy->ai.moveFromY = TO_PIXELS(enemy->posY);
    enemy->ai.moveFromZ = TO_PIXELS(enemy->posZ + enemy->zOffset);

    if (mode == MOVE_RELATIVE)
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
        stepX = (u16)enemy->moveSpeed;
    }
    else if (targetX < enemy->posX)
    {
        stepX = -((u16)enemy->moveSpeed);
    }
    else
    {
        stepX = 0;
    }
    enemy->speedX = stepX;
    enemy->moveStepX = stepX;

    if (targetY > enemy->posY)
    {
        stepY = (u16)enemy->moveSpeed;
    }
    else if (targetY < enemy->posY)
    {
        stepY = -((u16)enemy->moveSpeed);
    }
    else
    {
        stepY = 0;
    }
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

    enemy->ai.moveFromX = TO_PIXELS(enemy->posX);
    enemy->ai.moveFromY = TO_PIXELS(enemy->posY);
    enemy->ai.moveFromZ = TO_PIXELS(enemy->posZ + enemy->zOffset);
    if (mode == MOVE_RELATIVE)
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

    /* the way was divided by 4 so that its square fits */
    quarterLength = SQRT(enemy->speedX * enemy->speedX + enemy->speedY * enemy->speedY);
    enemy->moveDuration = DIV(quarterLength, enemy->moveSpeed) * 4;
    enemy->ai.moveFrames = quarterLength * 4;
    enemy->moveTime = 0;
    if ((enemy->speedX | enemy->speedY) != 0)
        enemy->heading = (u32)(vector_angle(enemy->speedX, enemy->speedY) + 0x10) >> 8;
    else
        enemy->heading = 0xFF;
    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}
