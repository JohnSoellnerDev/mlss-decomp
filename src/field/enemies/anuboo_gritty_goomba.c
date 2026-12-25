/* The Anuboo and the Gritty Goomba on the map. */

#include "global.h"
#include "field/enemies/anuboo_gritty_goomba.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "gfx/sprite.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/vtable.h"
#include "system/ram_routines.h"

/* The bits of FieldObjAi that the two use in their own way */
#define GRITTY_GOOMBA_ON_GROUND(ai) ((ai)->bit4) /* between two hops */
#define ANUBOO_SEES_BRO(ai)         ((ai)->bit2)
#define ANUBOO_SHAKES_LEFT(ai)      ((ai)->bit2) /* while it vanishes or comes up; it cannot be seen then */
#define ANUBOO_THROW_OVER(ai)       ((ai)->bit4) /* it stands as usual again */

struct Room;

struct FieldObj;

enum AnubooAnim /* one for each side */
{
    ANUBOO_ANIM_WALK = 0,
    ANUBOO_ANIM_AIM = 4, /* its eyes light up */
    ANUBOO_ANIM_SHOOT = 8
};

/* ==========================================================================
 * The Gritty Goomba
 * ========================================================================== */

/* Wanders until a bro is in its zone, or in its sight if it has no zone. */
void gritty_goomba_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (ENEMY_SENSOR(&enemy->ai, GuardSensor)->hasZone != 0)
    {
        bro = enemy_target_bro(room);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            steps->now = gritty_goomba_start_hop;
            return;
        }
    }
    else if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, 24, BOX_HIT_EITHER))
    {
        steps->now = gritty_goomba_start_hop;
        return;
    }

    if (!enemy_move_step_4(enemy))
    {
        ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), gritty_goomba_start_wander);
    }
}

/* Hops on the spot `hops` times, facing the bro, then leaps. */
void gritty_goomba_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *params = enemy->ai.rec;
    u8 facing;
    u8 height;

    if (GRITTY_GOOMBA_ON_GROUND(&enemy->ai))
    {
        if (enemy->ai.timer != 0)
        {
            u32 index = room_find_able_bro(room, &facing) ? facing : room->playerSteers;
            struct FieldObj *bro = room_entry(room, index);

            facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
            if (UDIV(enemy->dir, 2) != facing)
                obj_set_dir_anim(enemy, facing, 0);

            height = RANDOM_OF(params->hopHeight, 4);
            enemy_start_leap_z(enemy, PIXELS(height), RANDOM_OF(params->hopSpeed, 4), 0, 0);
            ai->timer--;
            GRITTY_GOOMBA_ON_GROUND(ai) = 0;
        }
        else
        {
            enemy->hasShadow = 0;
            steps->now = gritty_goomba_start_leap;
        }
    }
    else if (!enemy_leap_z_step(enemy))
    {
        GRITTY_GOOMBA_ON_GROUND(&enemy->ai) = 1;
    }
}

/* ==========================================================================
 * The Anuboo
 * ========================================================================== */

/* Behaviour 31: an Anuboo. */
void anuboo_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    ENEMY_SET_HOME(enemy, &enemy->ai);
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.index = RANDOM(4);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = *(ENEMY_PARAMS(&enemy->ai, AnubooParams)->waitAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = anuboo_look;
}

/* Stands and turns to a random side every 30 frames. A bro in its sight makes it vanish and come up next to
 * them. */
void anuboo_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (ANUBOO_SEES_BRO(&enemy->ai))
    {
        ANUBOO_SEES_BRO(&enemy->ai) = 0;
        steps->now = anuboo_start_vanish;
        steps->extra = anuboo_appear;
        return;
    }

    if (enemy->ai.waitTimer != 0)
    {
        enemy->ai.waitTimer -= 1;
    }
    else
    {
        enemy->dir = RANDOM(8);
        obj_set_dir_anim(enemy, UDIV(enemy->dir, 2), 0);
        enemy->ai.waitTimer = 30;
    }

    if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct AnubooParams, sight),
                            BOX_HIT_EITHER))
    {
        struct FieldObj *bro = enemy_target_bro(room);
        u8 facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);

        if (UDIV(enemy->dir, 2) != facing)
            obj_set_dir_anim(enemy, facing, 0);
        ANUBOO_SEES_BRO(ai) = 1;
    }
}

/* Starts to vanish; from now on the bros can walk through it. */
void anuboo_start_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct AnubooParams *params = enemy->ai.rec;

    enemy->moveStepZ = FIXED(2);
    enemy->ai.index = RANDOM(4);
    enemy->moveTime = OF_MOOD(params->runTime, &enemy->ai);
    enemy->solidToBros = 0;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->savedSolidToBros = 0;
    enemy->allowsActions = 0;
    steps->now = anuboo_vanish;
}

/* An Anuboo that vanishes or comes up shakes from side to side, two steps each way, and flickers. */
#define ANUBOO_SHAKE(enemy, ai)                    \
    if (++(enemy)->ai.timer > 1)                   \
    {                                              \
        s32 step;                                  \
                                                   \
        (enemy)->ai.waitTimer++;                   \
                                                   \
        if (ANUBOO_SHAKES_LEFT(&(enemy)->ai))      \
        {                                          \
            obj_set_visible(enemy, 0);             \
            (enemy)->speedX = (enemy)->moveStepZ;  \
            step = (enemy)->speedX;                \
        }                                          \
        else                                       \
        {                                          \
            obj_set_visible(enemy, 1);             \
            (enemy)->speedX = -(enemy)->moveStepZ; \
            step = (enemy)->speedX;                \
        }                                          \
                                                   \
        (enemy)->posX += step;                     \
                                                   \
        /* turns round */                          \
        if ((ai)->waitTimer > 1)                   \
        {                                          \
            if (ANUBOO_SHAKES_LEFT(ai))            \
                ANUBOO_SHAKES_LEFT(ai) = 0;        \
            else                                   \
                ANUBOO_SHAKES_LEFT(ai) = 1;        \
                                                   \
            (ai)->waitTimer = 0;                   \
        }                                          \
                                                   \
        (ai)->timer = 0;                           \
    }

/* Shakes from side to side, two steps each way, flickering; after moveTime frames goes on with
 * steps->extra. */
void anuboo_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    ANUBOO_SHAKE(enemy, ai);
    if (--enemy->moveTime == 0)
    {
        obj_set_visible(enemy, 0);
        steps->now = steps->extra;
    }
}

#define APPEAR_NEAR(bro, dx, dy) obj_place(enemy, (bro)->posX + (dx), (bro)->posY + (dy), (bro)->posZ, 0, 0)

/* Comes up on one of four random spots around the bro, two of them in front of and behind them. Without a
 * free one in four tries it stays where it was. */
void anuboo_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct AnubooParams *params = enemy->ai.rec;
    u8 broIndex;
    s32 floor;
    s32 underside;
    s32 top;
    u32 index;
    struct FieldObj *bro;
    struct FieldObj *target = NULL;
    s32 attempt;

    enemy->activeOffscreen = 1;
    enemy->state = OBJ_STATE_STILL;
    obj_set_visible(enemy, 1);
    enemy->moveTime = OF_MOOD(params->shakeTime, &enemy->ai);
    enemy->moveStepZ = FIXED(2);
    index = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;

    bro = room_entry(room, index);
    for (attempt = 0; attempt < 4; attempt++)
    {
        s32 facing = DIV(bro->dir, 2);

        target = bro;

        switch (facing)
        {
        case DIR4_UP:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, 0, -CELLS(6));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(2), -CELLS(2));
                break;
            case 2:
                APPEAR_NEAR(target, 0, CELLS(3));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(2), -CELLS(2));
                break;
            }
            break;

        case DIR4_RIGHT:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, CELLS(2), -CELLS(2));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(6), 0);
                break;
            case 2:
                APPEAR_NEAR(target, CELLS(2), CELLS(2));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(3), 0);
                break;
            }
            break;

        case DIR4_DOWN:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, 0, -CELLS(3));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(2), CELLS(2));
                break;
            case 2:
                APPEAR_NEAR(target, 0, CELLS(6));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(2), CELLS(2));
                break;
            }
            break;

        case DIR4_LEFT:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, -CELLS(2), -CELLS(2));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(3), 0);
                break;
            case 2:
                APPEAR_NEAR(target, -CELLS(2), CELLS(2));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(6), 0);
                break;
            }
            break;
        }

        if (!TILE_QUERY_CONST(enemy->map, enemy->posX, enemy->posY, &floor, &underside, &top, false, true)
                 ->openTop &&
            !enemy_body_blocked(room, enemy, enemy->posX, enemy->posY, OBJ_Z(enemy), 1, NULL))
        {
            steps->now = anuboo_appear_shake;
            return;
        }
    }

    obj_place(enemy, enemy->prev.posX, enemy->prev.posY, enemy->prev.posZ, 0, 0);
    steps->now = anuboo_appear_shake;
}

/* Shakes as in anuboo_vanish, then is solid again and aims. */
void anuboo_appear_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    ANUBOO_SHAKE(enemy, ai);
    if (--enemy->moveTime == 0)
    {
        obj_set_visible(enemy, 1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        steps->now = anuboo_aim;
    }
}

/* Turns to the bro and aims for aimTime frames. */
void anuboo_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct AnubooParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);

    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->aimAnimSpeed, ai);
    obj_set_dir_anim(
        enemy, (UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2)) + ANUBOO_ANIM_AIM, 0);
    ENEMY_WAIT(ai, steps, OF_MOOD(params->aimTime, ai), anuboo_throw);
}

/* The pictures of what an Anuboo throws; CROSSWISE is for when it flies more to the side than away from
 * it. */
enum AnubooBodyAnim
{
    ANUBOO_BODY_ALONG_Y = 9,
    ANUBOO_BODY_ALONG_X,
    ANUBOO_BODY_CROSSWISE
};

/* Throws nothing and vanishes again. */
#define ANUBOO_KEEP_BODY(body, steps)       \
    {                                       \
        obj_set_active(body, 0);            \
        obj_set_visible(body, 0);           \
        (steps)->now = anuboo_start_vanish; \
    }

/* Throws at the bro, unless they are no longer in front of it: then it vanishes again. The picture and the
 * box of what it throws depend on the way it flies. */
void anuboo_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->u.enemy.body;
    const struct AnubooParams *params = enemy->ai.rec;
    u16 speed;
    struct FieldObj *bro = enemy_target_bro(room);
    u8 facing = UDIV(enemy->dir, 2);

    anuboo_reset_body(body);
    obj_set_active(body, 1);
    obj_set_visible(body, 1);

    switch (facing)
    {
    case DIR4_UP:
        if (bro->posY - enemy->posY >= -CELLS(1))
        {
            ANUBOO_KEEP_BODY(body, steps);
            return;
        }

        obj_place(body, enemy->posX, enemy->posY, OBJ_Z(enemy) + PIXELS(20), 1, facing);
        break;

    case DIR4_RIGHT:
        if (bro->posX - enemy->posX <= CELLS(1))
        {
            ANUBOO_KEEP_BODY(body, steps);
            return;
        }

        obj_place(body, enemy->posX + PIXELS(10), enemy->posY, OBJ_Z(enemy) + PIXELS(20), facing, 0);
        break;

    case DIR4_DOWN:
        if (bro->posY - enemy->posY <= CELLS(1))
        {
            ANUBOO_KEEP_BODY(body, steps);
            return;
        }

        obj_place(body, enemy->posX, enemy->posY, OBJ_Z(enemy) + PIXELS(20), 1, 0);
        break;

    case DIR4_LEFT:
        if (bro->posX - enemy->posX >= -CELLS(1))
        {
            ANUBOO_KEEP_BODY(body, steps);
            return;
        }

        obj_place(body, enemy->posX - PIXELS(10), enemy->posY, OBJ_Z(enemy) + PIXELS(20), 1, 0);
        break;

    default:
        break;
    }

    obj_set_dir_anim(enemy, facing + ANUBOO_ANIM_SHOOT, 0);
    body->state = OBJ_STATE_PLAY;
    speed = OF_MOOD(params->throwSpeed, ai);
    enemy_start_move(body, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);

    if (facing == DIR4_UP)
    {
        if (axis_length(body->speedX) >= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->oam.flipX = (u32)body->speedX >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_Y, -1, NULL, 0);
            SET_BODY_BOX(body, 16, 6, 6);
        }
    }
    else if (facing == DIR4_RIGHT)
    {
        if (axis_length(body->speedX) <= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->oam.flipX = (u32)~body->speedY >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_X, -1, NULL, 0);
            SET_BODY_BOX(body, 6, 6, 6);
        }
    }
    else if (facing == DIR4_DOWN)
    {
        if (axis_length(body->speedX) >= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->oam.flipX = (u32)~body->speedX >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_Y, -1, NULL, 0);
            SET_BODY_BOX(body, 16, 6, 6);
        }
    }
    else
    {
        if (axis_length(body->speedX) <= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->oam.flipX = (u32)body->speedY >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_X, -1, NULL, 0);
            SET_BODY_BOX(body, 6, 6, 6);
        }
    }

    sprite_step_anim(body->sprite);
    ai->waitTimer = 15;
    ANUBOO_THROW_OVER(ai) = 0;
    enemy->allowsActions = 0;
    steps->now = anuboo_fly_body;
}

/* Flies what it has thrown until it hits something. Then the Anuboo vanishes, and comes up next to a bro if
 * one is in its zone, else at home. */
void anuboo_fly_body(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->u.enemy.body;

    if (!ANUBOO_THROW_OVER(&enemy->ai) && --enemy->ai.waitTimer == 0)
    {
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
        ANUBOO_THROW_OVER(&enemy->ai) = 1;
    }

    body->posX += body->speedX;
    body->posY += body->speedY;
    if (body->visible && !body->disabled && body->active && !OBJ_CALL(body, stopAtTiles))
        return;

    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
    obj_set_active(body, 0);
    obj_set_visible(body, 0);
    ai->waitTimer = 1;
    enemy->allowsActions = 1;
    steps->now = enemy_wait;
    steps->afterWait = anuboo_start_vanish;

    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
        steps->extra = anuboo_appear;
    else
        steps->extra = anuboo_return;
}

/* Shakes as in anuboo_vanish, then is solid again and looks around. */
void anuboo_return_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    ANUBOO_SHAKE(enemy, ai);

    if (--enemy->moveTime == 0)
    {
        obj_set_visible(enemy, 1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->animSpeed = OF_MOOD(((const struct AnubooParams *)ai->rec)->waitAnimSpeed, ai);
        steps->now = anuboo_look;
    }
}

/* Sets how the thrown body meets the bros and the map. */
void anuboo_reset_body(struct FieldObj *enemy)
{
    enemy->activeOffscreen = 0;
    enemy->stoppedByTiles = 1;
    enemy->airborne = 0;
    enemy->followsFloor = 0;

    enemy->shadowKind = SHADOW_NONE;
    enemy->hasShadow = 0;

    enemy->touchable = 1;
    enemy->stoppedByBros = 1;
    enemy->solidToBros = 1;
    enemy->activeOffscreen = 0;
    enemy->allowsActions = 0;
}

/* Comes up at home. */
void anuboo_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    obj_place(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0, 0);
    enemy->moveStepZ = FIXED(2);
    enemy->moveTime = 60;
    steps->now = anuboo_return_shake;
}

/* ==========================================================================
 * The Gritty Goomba
 * ========================================================================== */

/* Leaps to where the bro is; the starting point is the home to come back to. */
void gritty_goomba_start_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed = RANDOM_OF(params->leapSpeed, 4);

    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    steps->now = gritty_goomba_leap;
}

/* Has seen a bro: picks how often it hops. */
void gritty_goomba_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.rec;

    enemy->ai.timer = RANDOM_OF(params->hops, 4);
    GRITTY_GOOMBA_ON_GROUND(&enemy->ai) = 1;
    enemy->shadowKind = SHADOW_SMALL;
    enemy->hasShadow = 1;
    enemy->state = OBJ_STATE_PLAY;
    steps->now = gritty_goomba_hop;
}

void gritty_goomba_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed = RANDOM_OF(wander->speed, 4);
    u16 distance = RANDOM_OF(wander->length, 2);

    enemy_wander_straight(enemy, distance, speed);
    enemy->state = OBJ_STATE_TURN_WALK;
    steps->now = gritty_goomba_wander;
}

/* Behaviour 30: a Gritty Goomba. */
void gritty_goomba_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = gritty_goomba_start_wander;
}

/* Leaps until the move is over. */
void gritty_goomba_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
        steps->now = gritty_goomba_start_return;
}

void gritty_goomba_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.rec;
    u16 speed = RANDOM_OF(params->homeSpeed, 4);

    enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, MOVE_ABSOLUTE);
    steps->now = gritty_goomba_return;
}

/* Goes back to where the leap started, waits and wanders on. */
void gritty_goomba_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        ENEMY_WAIT(&enemy->ai, steps, params->homeWait, gritty_goomba_start_wander);
    }
}
