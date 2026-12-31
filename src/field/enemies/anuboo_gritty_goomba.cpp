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
#include "system/ram_routines.h"

struct Room;
struct FieldObj;

enum AnubooAnim /* one for each side */
{
    ANUBOO_ANIM_WALK = 0,
    ANUBOO_ANIM_AIM = 4, /* its eyes light up */
    ANUBOO_ANIM_SHOOT = 8
};

/* The pictures of what an Anuboo throws; CROSSWISE is for when it flies more to the side than away from
 * it. */
enum AnubooBodyAnim
{
    ANUBOO_BODY_ALONG_Y = 9,
    ANUBOO_BODY_ALONG_X,
    ANUBOO_BODY_CROSSWISE
};

static void gritty_goomba_start_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void gritty_goomba_start_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void gritty_goomba_start_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void gritty_goomba_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void gritty_goomba_start_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void gritty_goomba_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_look(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_start_vanish(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_vanish(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_appear(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_appear_shake(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_aim(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_throw(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_fly_body(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_return_shake(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void anuboo_reset_body(struct FieldObj *enemy);

/* Wanders until a bro is in its zone, or in its sight if it has no zone. */
static void gritty_goomba_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (((const struct GuardSensor *)enemy->ai.tables[AI_SENSOR])->hasZone != 0)
    {
        bro = enemy_target_bro(room);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, GUARD_ZONE);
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
        ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        steps->now = enemy_wait;
        steps->afterWait = gritty_goomba_start_wander;
    }
}

/* Hops on the spot `hops` times, facing the bro, then leaps. */
static void gritty_goomba_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *params = enemy->ai.tables[AI_PARAMS];
    u8 facing;
    u8 height;

    if (enemy->ai.bit4)
    {
        if (enemy->ai.timer != 0)
        {
            u32 index = room->find_able_bro(&facing) ? facing : room->playerSteers;
            struct FieldObj *bro = *(room->entries + index);

            facing = DIV(
                ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                    ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                    : -1,
                2);
            if (DIV(enemy->dir, 2) != facing)
                enemy->set_dir_anim(facing, 0);

            height = *(params->hopHeight + rand_below(4, mt19937_next()));
            enemy_start_leap_z(enemy, height * ONE_PIXEL, *(params->hopSpeed + rand_below(4, mt19937_next())),
                               0, 0);
            ai->timer--;
            ai->bit4 = 0;
        }
        else
        {
            enemy->hasShadow = 0;
            steps->now = gritty_goomba_start_leap;
        }
    }
    else if (!enemy_leap_z_step(enemy))
    {
        enemy->ai.bit4 = 1;
    }
}

/* Behaviour 30: a Gritty Goomba. */
void gritty_goomba_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = gritty_goomba_start_wander;
}

static void gritty_goomba_start_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed = *(wander->speed + rand_below(4, mt19937_next()));
    u16 distance = *(wander->length + rand_below(2, mt19937_next()));

    enemy_wander_straight(enemy, distance, speed);
    enemy->state = OBJ_STATE_TURN_WALK;
    steps->now = gritty_goomba_wander;
}

/* Has seen a bro: picks how often it hops. */
static void gritty_goomba_start_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->ai.timer = *(params->hops + rand_below(4, mt19937_next()));
    enemy->ai.bit4 = 1;
    enemy->shadowKind = SHADOW_SMALL;
    enemy->hasShadow = 1;
    enemy->state = OBJ_STATE_PLAY;
    steps->now = gritty_goomba_hop;
}

/* Leaps to where the bro is; the starting point is the home to come back to. */
static void gritty_goomba_start_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *params = enemy->ai.tables[AI_PARAMS];
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed = *(params->leapSpeed + rand_below(4, mt19937_next()));

    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    steps->now = gritty_goomba_leap;
}

/* Leaps until the move is over. */
static void gritty_goomba_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
        steps->now = gritty_goomba_start_return;
}

static void gritty_goomba_start_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.tables[AI_PARAMS];
    u16 speed = *(params->homeSpeed + rand_below(4, mt19937_next()));

    enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, MOVE_ABSOLUTE);
    steps->now = gritty_goomba_return;
}

/* Goes back to where the leap started, waits and wanders on. */
static void gritty_goomba_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.tables[AI_PARAMS];

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = params->homeWait;
        steps->now = enemy_wait;
        steps->afterWait = gritty_goomba_start_wander;
    }
}

/* Behaviour 31: an Anuboo. */
void anuboo_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;

    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;

    enemy->hidesBodyForBattle = 1;
    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed =
        *(((const struct AnubooParams *)enemy->ai.tables[AI_PARAMS])->waitAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = anuboo_look;
}

/* Stands and turns to a random side every 30 frames. A bro in its sight makes it vanish and come up next to
 * them. */
static void anuboo_look(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (enemy->ai.bit2)
    {
        enemy->ai.bit2 = 0;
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
        enemy->dir = rand_below(8, mt19937_next());
        enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
        enemy->ai.waitTimer = 30;
    }

    if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, ANUBOO_SIGHT, BOX_HIT_EITHER))
    {
        struct FieldObj *bro = enemy_target_bro(room);
        u8 facing =
            DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                    ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                    : -1,
                2);

        if (DIV(enemy->dir, 2) != facing)
            enemy->set_dir_anim(facing, 0);
        ai->bit2 = 1;
    }
}

/* Starts to vanish; from now on the bros can walk through it. */
static void anuboo_start_vanish(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct AnubooParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->moveStepZ = 0x200;
    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->moveTime = *(params->runTime + enemy->ai.index);
    enemy->solidToBros = 0;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->savedSolidToBros = 0;
    enemy->allowsActions = 0;
    steps->now = anuboo_vanish;
}

/* A step to one side unseen, to the other one seen */
static void anuboo_shake_step(struct Enemy *enemy)
{
    s32 step;

    if (enemy->ai.bit2)
    {
        enemy->set_visible(0);
        enemy->speedX = enemy->moveStepZ;
        step = enemy->speedX;
    }
    else
    {
        enemy->set_visible(1);
        enemy->speedX = -enemy->moveStepZ;
        step = enemy->speedX;
    }

    enemy->posX += step;
}

/* Shakes from side to side, two steps each way, flickering; after moveTime frames goes on with
 * steps->extra. */
static void anuboo_vanish(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    /* An Anuboo that vanishes or comes up shakes from side to side, two steps each way, and flickers. */
    if (++enemy->ai.timer > 1)
    {
        enemy->ai.waitTimer++;

        anuboo_shake_step(enemy);

        /* turns round */
        if (ai->waitTimer > 1)
        {
            if (ai->bit2)
                (ai->bit2) = 0;
            else
                ai->bit2 = 1;

            ai->waitTimer = 0;
        }

        ai->timer = 0;
    }

    if (--enemy->moveTime == 0)
    {
        enemy->set_visible(0);
        steps->now = steps->extra;
    }
}

/* Comes up on one of four random spots around the bro, two of them in front of and behind them. Without a
 * free one in four tries it stays where it was. */
static void anuboo_appear(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct AnubooParams *params = enemy->ai.tables[AI_PARAMS];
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
    enemy->set_visible(1);
    enemy->moveTime = *(params->shakeTime + enemy->ai.index);
    enemy->moveStepZ = 0x200;
    index = room->find_able_bro(&broIndex) ? broIndex : room->playerSteers;

    bro = *(room->entries + index);
    for (attempt = 0; attempt < 4; attempt++)
    {
        s32 facing = DIV(bro->dir, 2);

        target = bro;

        switch (facing)
        {
        case DIR4_UP:
            switch (rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                enemy->place(target->posX, target->posY - 6 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 1:
                enemy->place(target->posX + 2 * ONE_CELL, target->posY - 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 2:
                enemy->place(target->posX, target->posY + 3 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 3:
                enemy->place(target->posX - 2 * ONE_CELL, target->posY - 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            }
            break;

        case DIR4_RIGHT:
            switch (rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                enemy->place(target->posX + 2 * ONE_CELL, target->posY - 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 1:
                enemy->place(target->posX + 6 * ONE_CELL, target->posY, target->posZ, 0, 0);
                break;
            case 2:
                enemy->place(target->posX + 2 * ONE_CELL, target->posY + 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 3:
                enemy->place(target->posX - 3 * ONE_CELL, target->posY, target->posZ, 0, 0);
                break;
            }
            break;

        case DIR4_DOWN:
            switch (rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                enemy->place(target->posX, target->posY - 3 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 1:
                enemy->place(target->posX + 2 * ONE_CELL, target->posY + 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 2:
                enemy->place(target->posX, target->posY + 6 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 3:
                enemy->place(target->posX - 2 * ONE_CELL, target->posY + 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            }
            break;

        case DIR4_LEFT:
            switch (rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                enemy->place(target->posX - 2 * ONE_CELL, target->posY - 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 1:
                enemy->place(target->posX + 3 * ONE_CELL, target->posY, target->posZ, 0, 0);
                break;
            case 2:
                enemy->place(target->posX - 2 * ONE_CELL, target->posY + 2 * ONE_CELL, target->posZ, 0, 0);
                break;
            case 3:
                enemy->place(target->posX - 6 * ONE_CELL, target->posY, target->posZ, 0, 0);
                break;
            }
            break;
        }

        if (!enemy->map->map_tile_heights(enemy->posX, enemy->posY, &floor, &underside, &top, false, true)
                 ->openTop &&
            !enemy_body_blocked(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, NULL))
        {
            steps->now = anuboo_appear_shake;
            return;
        }
    }

    enemy->place(enemy->prev.posX, enemy->prev.posY, enemy->prev.posZ, 0, 0);
    steps->now = anuboo_appear_shake;
}

/* Shakes as in anuboo_vanish, then is solid again and aims. */
static void anuboo_appear_shake(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    /* An Anuboo that vanishes or comes up shakes from side to side, two steps each way, and flickers. */
    if (++enemy->ai.timer > 1)
    {
        enemy->ai.waitTimer++;

        anuboo_shake_step(enemy);

        /* turns round */
        if (ai->waitTimer > 1)
        {
            if (ai->bit2)
                (ai->bit2) = 0;
            else
                ai->bit2 = 1;

            ai->waitTimer = 0;
        }

        ai->timer = 0;
    }

    if (--enemy->moveTime == 0)
    {
        enemy->set_visible(1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        steps->now = anuboo_aim;
    }
}

/* Turns to the bro and aims for aimTime frames. */
static void anuboo_aim(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct AnubooParams *params = enemy->ai.tables[AI_PARAMS];
    struct FieldObj *bro = enemy_target_bro(room);

    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = *(params->aimAnimSpeed + ai->index);
    enemy->set_dir_anim(
        DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                : -1,
            2) +
            ANUBOO_ANIM_AIM,
        0);

    ai->waitTimer = *(params->aimTime + ai->index);
    steps->now = enemy_wait;
    steps->afterWait = anuboo_throw;
}

/* Throws at the bro, unless they are no longer in front of it: then it vanishes again. The picture and the
 * box of what it throws depend on the way it flies. */
static void anuboo_throw(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->body;
    const struct AnubooParams *params = enemy->ai.tables[AI_PARAMS];
    u16 speed;
    struct FieldObj *bro = enemy_target_bro(room);
    u8 facing = DIV(enemy->dir, 2);

    anuboo_reset_body(body);
    body->set_active(1);
    body->set_visible(1);

    switch (facing)
    {
    case DIR4_UP:
        if (bro->posY - enemy->posY >= -ONE_CELL)
        {
            body->set_active(0);
            body->set_visible(0);
            steps->now = anuboo_start_vanish;

            return;
        }

        body->place(enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 20 * ONE_PIXEL, 1, facing);
        break;

    case DIR4_RIGHT:
        if (bro->posX - enemy->posX <= ONE_CELL)
        {
            body->set_active(0);
            body->set_visible(0);
            steps->now = anuboo_start_vanish;

            return;
        }

        body->place(enemy->posX + 10 * ONE_PIXEL, enemy->posY, enemy->posZ + enemy->zOffset + 20 * ONE_PIXEL,
                    facing, 0);
        break;

    case DIR4_DOWN:
        if (bro->posY - enemy->posY <= ONE_CELL)
        {
            body->set_active(0);
            body->set_visible(0);
            steps->now = anuboo_start_vanish;

            return;
        }

        body->place(enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 20 * ONE_PIXEL, 1, 0);
        break;

    case DIR4_LEFT:
        if (bro->posX - enemy->posX >= -ONE_CELL)
        {
            body->set_active(0);
            body->set_visible(0);
            steps->now = anuboo_start_vanish;

            return;
        }

        body->place(enemy->posX - 10 * ONE_PIXEL, enemy->posY, enemy->posZ + enemy->zOffset + 20 * ONE_PIXEL,
                    1, 0);
        break;

    default:
        break;
    }

    enemy->set_dir_anim(facing + ANUBOO_ANIM_SHOOT, 0);
    body->state = OBJ_STATE_PLAY;
    speed = *(params->throwSpeed + ai->index);
    enemy_start_move(body, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);

    if (facing == DIR4_UP)
    {
        if (abs(body->speedX) >= abs(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->flipX = (u32)body->speedX >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_Y, -1, NULL, 0);

            body->tileBoxWidth = 16;
            body->boxWidth = 16;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else if (facing == DIR4_RIGHT)
    {
        if (abs(body->speedX) <= abs(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->flipX = (u32)~body->speedY >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_X, -1, NULL, 0);

            body->tileBoxWidth = 6;
            body->boxWidth = 6;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else if (facing == DIR4_DOWN)
    {
        if (abs(body->speedX) >= abs(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->flipX = (u32)~body->speedX >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_Y, -1, NULL, 0);

            body->tileBoxWidth = 16;
            body->boxWidth = 16;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else
    {
        if (abs(body->speedX) <= abs(body->speedY))
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_CROSSWISE, -1, NULL, 0);
            body->sprite->flipX = (u32)body->speedY >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, ANUBOO_BODY_ALONG_X, -1, NULL, 0);

            body->tileBoxWidth = 6;
            body->boxWidth = 6;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }

    sprite_step_anim(body->sprite);
    ai->waitTimer = 15;
    ai->bit4 = 0;
    enemy->allowsActions = 0;
    steps->now = anuboo_fly_body;
}

/* Flies what it has thrown until it hits something. Then the Anuboo vanishes, and comes up next to a bro if
 * one is in its zone, else at home. */
static void anuboo_fly_body(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->body;

    if (!enemy->ai.bit4 && --enemy->ai.waitTimer == 0)
    {
        enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
        enemy->ai.bit4 = 1;
    }

    body->posX += body->speedX;
    body->posY += body->speedY;
    if (body->visible && !body->disabled && body->active && !body->stop_at_tiles())
        return;

    enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
    body->set_active(0);
    body->set_visible(0);
    ai->waitTimer = 1;
    enemy->allowsActions = 1;
    steps->now = enemy_wait;
    steps->afterWait = anuboo_start_vanish;

    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
        steps->extra = anuboo_appear;
    else
        steps->extra = anuboo_return;
}

/* Comes up at home. */
static void anuboo_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->place(enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0, 0);
    enemy->moveStepZ = 0x200;
    enemy->moveTime = 60;
    steps->now = anuboo_return_shake;
}

/* Shakes as in anuboo_vanish, then is solid again and looks around. */
static void anuboo_return_shake(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    /* An Anuboo that vanishes or comes up shakes from side to side, two steps each way, and flickers. */
    if (++enemy->ai.timer > 1)
    {
        enemy->ai.waitTimer++;

        anuboo_shake_step(enemy);

        /* turns round */
        if (ai->waitTimer > 1)
        {
            if (ai->bit2)
                (ai->bit2) = 0;
            else
                ai->bit2 = 1;

            ai->waitTimer = 0;
        }

        ai->timer = 0;
    }

    if (--enemy->moveTime == 0)
    {
        enemy->set_visible(1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->animSpeed =
            *(((const struct AnubooParams *)ai->tables[AI_PARAMS])->waitAnimSpeed + ai->index);
        steps->now = anuboo_look;
    }
}

/* Sets how the thrown body meets the bros and the map. */
static void anuboo_reset_body(struct FieldObj *enemy)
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
