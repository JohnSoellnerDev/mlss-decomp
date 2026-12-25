/* The Pestnut and the Chuck Guy on the map. */

#include "global.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/pestnut_chuck_guy.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "gfx/sprite.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/bro_action.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

struct Room;

struct FieldObj;

enum ChuckGuyAnim /* the numbers in the sprite: up, to the side and down */
{
    CHUCK_GUY_ANIM_WALK = 0,
    CHUCK_GUY_ANIM_THROW = 3,
    CHUCK_GUY_ANIM_SPEAR = 6
};

enum PestnutAnim /* 0 to 3: rolls, one for each side */
{
    PESTNUT_ANIM_CLOSED = 5,
    PESTNUT_ANIM_OPEN = 6
};

/* Hangs in its tree until the active bro is in its zone, then lets go. */
void pestnut_wait_hidden(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    if (room_find_able_bro(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s16 box[BOX_SIZE];
        const struct HuntSensor *sensor = enemy->ai.sensor;

        TILE_BOX_TO_PIXELS(box, sensor->zone);
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            enemy_load_packed_wander(enemy, 0);

            enemy->shadowKind = SHADOW_SMALL;
            enemy->followsFloor = 1;
            enemy->zOffset += 1;
            enemy->activeOffscreen = 1;
            enemy->ai.busy = 1;
            enemy->ai.ready = 0;

            enemy->ai.state = enemy_run_until_ready;
            enemy->ai.nextState = pestnut_enter_wander;
            enemy->ai.steps.now = pestnut_fall;
            enemy->ai.steps.next = pestnut_fall;
            enemy_run_until_ready(room, enemy);
        }
    }
}

/* Once it has opened: walks to the point `next` of its sensor, away from the tree. */
void pestnut_start_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->flags.animDone)
    {
        struct FieldObjWander *wander = &enemy->ai.params.wander;
        const struct HuntSensor *sensor = enemy->ai.sensor;
        struct Sprite *sprite;
        u32 move;
        u16 offset;

        enemy->state = OBJ_STATE_TURN_WALK;
        move = RANDOM(4);
        sprite = enemy->sprite;
        offset = move;
        sprite->animSpeed = enemy->animSpeed = enemy->ai.params.wander.animSpeed[offset];
        enemy->moveSpeed = wander->speed[offset];

        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;

        enemy->ai.vecX = CELL_PIXELS(sensor->nextX);
        enemy->ai.vecY = CELL_PIXELS(sensor->nextY);
        enemy->ai.floorHeight = CELL_PIXELS(sensor->nextFloor);
        enemy_start_straight_move(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
        enemy_straight_move_step(enemy);
        steps->now = pestnut_leave;
    }
}

/* Wanders and looks for the active bro every lookInterval frames; it goes for one that is in its zone and in
 * its sight. */
void pestnut_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.timer == 0)
    {
        if (room_find_able_bro(room, &broIndex))
        {
            const struct HuntSensor *zone = enemy->ai.sensor;
            struct FieldObj *bro = room_entry(room, broIndex);
            s16 box[BOX_SIZE];

            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            TILE_BOX_TO_PIXELS(box, zone->nextZone);
            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const struct HuntParams *params = enemy->ai.rec;

                ENEMY_BOX_TO_PIXELS(box, params->sight);
                if (TOUCHES_BOX(box, enemy, bro))
                {
                    enemy->ai.state = pestnut_enter_chase;
                    enemy->ai.nextState = pestnut_chase;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Follows the bro it has seen. When a move is over it dashes at him if he is near enough, or gives up if he
 * has left its area. */
void pestnut_chase(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex;
    struct FieldObj *bro;
    s32 dir;
    struct EnemySteps *steps;

    FACE_ABLE_BRO(room, enemy, bro, broIndex, dir);
    steps = &ai->steps;
    steps->now(room, enemy, steps);

    if (ai->ready)
    {
        const struct HuntSensor *sensor = ai->sensor;
        s16 box[BOX_SIZE];

        bro = room_entry(room, broIndex);
        TILE_BOX_TO_PIXELS(box, sensor->nextZone);
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            const s8 *edge = &((const struct HuntParams *)ai->rec)->attack.left;

            enemy->state = OBJ_STATE_TURN_WALK;
            ENEMY_EDGES_TO_PIXELS(box, edge);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                ai->state = enemy_run_until_ready;
                ai->nextState = pestnut_enter_wander;
                steps->now = pestnut_start_dash;
                return;
            }
        }

        ai->state = pestnut_enter_wander;
    }
}

/* Behaviour 27: a Chuck Guy. The body it throws is put away. */
void chuck_guy_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;

    enemy->u.enemy.startsWithBody = 1;

    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->u.enemy.hidesBodyForBattle = 1;

    body->allowsActions = 0;
    body->state = OBJ_STATE_STILL;
    body->blockedByOpenTop = 0;
    body->stoppedByTiles = 1;
    body->airborne = 0;
    body->followsFloor = 0;
    body->shadowKind = SHADOW_SMALL;
    body->hasShadow = 1;
    obj_set_visible(body, 0);
    obj_set_active(body, 0);

    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = chuck_guy_start_wander;
}

/* Starts a wandering move near the bro. */
void chuck_guy_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 mood = RANDOM(4);
    struct FieldObj *bro = enemy_target_bro(room);
    u16 distance = RANDOM_OF(wander->length, 2);

    enemy_wander_to(room, enemy, bro, distance, *(wander->speed + mood), wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->sprite->flags.mode = ANIM_LOOP;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
    ai->index = mood;
    steps->now = chuck_guy_wander;
}

/* Wanders and looks for the active bro every lookInterval frames. */
void chuck_guy_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ChuckGuyParams *params = enemy->ai.rec;

    if (enemy->ai.timer == 0)
    {
        s16 box[BOX_SIZE];
        u8 broIndex;

        if (room_find_able_bro(room, &broIndex))
        {
            struct FieldObj *bro = room_entry(room, broIndex);

            enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8,
                                    OFFSET_OF(struct ChuckGuyParams, sight));
            if (TOUCHES_BOX(box, enemy, bro))
            {
                enemy->ai.waitTimer = OF_MOOD(params->noticeTime, &enemy->ai);
                enemy->sprite->animSpeed = OF_MOOD(params->noticeAnimSpeed, &enemy->ai);
                enemy->state = OBJ_STATE_PLAY;
                steps->now = chuck_guy_notice_wait;
                return;
            }
        }

        ai->timer = params->lookInterval; /* ai.timer */
    }
    else
    {
        enemy->ai.timer--;
    }

    if (!enemy_move_step_2(enemy))
    {
        ENEMY_WAIT(ai, steps, ai->params.wander.wait[RANDOM(4)], chuck_guy_start_wander);
    }
}

/* Has seen a bro: keeps facing them for noticeTime frames, then throws. */
void chuck_guy_notice_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 broIndex;
    s8 found = room_find_able_bro(room, &broIndex);

    if (!found)
    {
        ENEMY_WAIT(&enemy->ai, steps, RANDOM_OF(wander->wait, 4), chuck_guy_start_wander);
    }
    else
    {
        enemy->ai.waitTimer--;
        if (enemy->ai.waitTimer == 0)
        {
            enemy->ai.index = RANDOM(4);
            steps->now = chuck_guy_start_throw;
        }
        else
        {
            struct FieldObj *bro = room_entry(room, broIndex);

            broIndex = DIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
            if (DIV(enemy->dir, 2) != broIndex)
                obj_set_dir_anim(enemy, broIndex, enemy->sprite->frame);
        }
    }
}

/* Picks a mood and starts to throw at the bro, if the body has room in front of it. */
void chuck_guy_start_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ChuckGuyParams *params = ai->rec;
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;

    enemy->allowsActions = 0;
    obj_place(body, enemy->posX, enemy->posY, (OBJ_Z(enemy)) + PIXELS(24), 1, 0);
    if (enemy_body_blocked(room, body, body->posX, body->posY, OBJ_Z(body), 1, NULL))
    {
        chuck_guy_start_wander(room, enemy, steps);
        return;
    }

    bro = enemy_target_bro(room);
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    enemy->gravity = OF_MOOD(params->jumpGravity, ai);

    if (axis_length(dx) > axis_length(dy))
    {
        enemy->sprite->anim = CHUCK_GUY_ANIM_THROW + DIR4_RIGHT;
        enemy->sprite->oam.flipX = dx >> 31;
    }
    else
    {
        enemy->sprite->anim = (dy >= 0) ? CHUCK_GUY_ANIM_THROW + DIR4_DOWN : CHUCK_GUY_ANIM_THROW + DIR4_UP;
        enemy->sprite->oam.flipX = 0;
    }

    obj_reload_anim(enemy);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = OF_MOOD(params->jumpAnimSpeed, ai);
    steps->now = chuck_guy_wind_up;
}

/* Throws the body: it flies over the bro to the point as far behind them as the Chuck Guy is in front. */
void chuck_guy_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = false;
    struct FieldObjAi *ai = &enemy->ai;
    const struct ChuckGuyParams *params = enemy->ai.rec;
    struct FieldObj *body = enemy->u.enemy.body;
    s32 targetZ;
    s32 dx;
    s32 dy;

    u16 speed;
    struct FieldObj *bro = enemy_target_bro(room);
    s32 mirrorX = bro->posX + (bro->posX - enemy->posX);
    s32 mirrorY = bro->posY + (bro->posY - enemy->posY);

    if (room->front->action == BRO_BARREL_RIDE)
        targetZ = OBJ_Z(room->back) + PIXELS(54);
    else
        targetZ = room->front->posZ + PIXELS(24);

    speed = OF_MOOD(params->chaseSpeed, ai);
    dx = mirrorX - enemy->posX;
    dy = mirrorY - enemy->posY;
    enemy_start_move_xyz(body, mirrorX, mirrorY, targetZ, speed, relative);

    if (axis_length(dx) > axis_length(dy))
    {
        enemy->sprite->anim = CHUCK_GUY_ANIM_THROW + DIR4_RIGHT;
        enemy->sprite->oam.flipX = dx >> 31;
    }
    else
    {
        enemy->sprite->anim = dy >= 0 ? CHUCK_GUY_ANIM_THROW + DIR4_DOWN : CHUCK_GUY_ANIM_THROW + DIR4_UP;
        enemy->sprite->oam.flipX = 0;
    }

    sprite_set_anim(enemy->sprite, enemy->sprite->anim, 1, NULL, 0);
    enemy->state = OBJ_STATE_STILL;
    body->sprite->anim = enemy->sprite->anim + CHUCK_GUY_ANIM_SPEAR - CHUCK_GUY_ANIM_THROW;
    body->sprite->oam.flipX = enemy->sprite->oam.flipX;
    obj_reload_anim(body);
    obj_set_active(body, 1);
    obj_set_visible(body, 1);
    steps->now = chuck_guy_fly_body;
}

/* Flies the thrown body until it hits a tile, a rock or a bro, then waits and goes on wandering. */
void chuck_guy_fly_body(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ChuckGuyParams *params = enemy->ai.rec;
    struct FieldObj *body = enemy->u.enemy.body;
    u8 hit;
    u8 i;

    if (enemy->sprite->flags.animDone)
        enemy->state = OBJ_STATE_STILL;

    body->posX += body->speedX;
    body->posY += body->speedY;
    body->zOffset += body->moveStepZ;
    body->moveStepZ -= enemy->gravity;
    hit = 0;

    if (room->rockCount != 0)
    {
        for (i = room->rockStart; i < room->rockStart + room->rockCount; i++)
        {
            struct FieldObj *other = room_entry(room, i);

            if (other->active && body->posX + (body->boxWidth >> 1) >= other->posX - (other->boxWidth >> 1) &&
                body->posX - (body->boxWidth >> 1) <= other->posX + (other->boxWidth >> 1) &&
                body->posY >= other->posY - other->boxDepth && body->posY - body->boxDepth <= other->posY)
            {
                s32 bz = OBJ_Z(body);

                if (bz + body->boxHeight >= OBJ_Z(other) && bz <= OBJ_Z(other) + other->boxHeight)
                {
                    hit = 1;
                    break;
                }
            }
        }
    }

    if ((!body->active && !body->visible) || (body->tileSides || body->tileContact) || body->disabled ||
        body->touchedBro || body->prev.objSides != 0 || hit != 0)
    {
        enemy->allowsActions = 1;
        obj_set_visible(body, 0);
        obj_set_active(body, 0);
        ENEMY_WAIT(ai, steps, OF_MOOD(params->wait, ai), enemy_start_stroll);
        steps->next = chuck_guy_start_wander;
    }
}

/* Waits for the first frame of the throw to end. */
void chuck_guy_wind_up(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 0 && FRAME_ENDS(enemy->sprite))
        steps->now = chuck_guy_throw;
}

/* Starts a dash at the active bro, or at the leader if none is active. */
void pestnut_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    FIND_ABLE_BRO(room, bro, broIndex);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, bro->posX, bro->posY);
    enemy_straight_move_step(enemy);
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    steps->now = enemy_dash;
}

/* Loads the parameters of the chase and changes to ai.nextState. */
void pestnut_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->ai.state(room, enemy);
}

void pestnut_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = pestnut_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    enemy->ai.state(room, enemy);
}

/* Walks away from the tree. From then on tiles stop it. */
void pestnut_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        enemy->stoppedByTiles = 1;
        enemy->blockedByOpenTop = 1;
        enemy->usesUpperFloor = 1;
    }
}

/* Falls from the tree and starts to open. */
void pestnut_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        enemy->activeOffscreen = 0;
        obj_set_dir_anim(enemy, PESTNUT_ANIM_OPEN, 0);
        obj_set_anim_speed(enemy, ANIM_SPEED(1));
        enemy->state = OBJ_STATE_PLAY;
        steps->now = pestnut_start_leave;
    }
}

/* Behaviour 26: a Pestnut. */
void pestnut_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    obj_set_dir_anim(enemy, PESTNUT_ANIM_CLOSED, 0);
    enemy->state = OBJ_STATE_STILL;
    enemy->blockedByOpenTop = 0;
    enemy->usesUpperFloor = 0;
    enemy->moveStopsAtObjs = 1;
    pestnut_wait_hidden(room, enemy);
}
