/* The Beanie and the Dry Bones on the map. */

#include "global.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_state.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

enum DryBonesAnim /* one for each side, but the skull */
{
    DRY_BONES_ANIM_WALK = 0,
    DRY_BONES_ANIM_HEADLESS = 4,
    DRY_BONES_ANIM_SKULL = 8 /* its frames show it turned */
};

/* Wanders and looks for the active bro every lookInterval frames; one in sight is chased. */
void beanie_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.timer == 0)
    {
        if (room_find_able_bro(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            const struct BeanieParams *params = enemy->ai.rec;
            struct FieldObj *bro = room_entry(room, broIndex);

            ENEMY_BOX_TO_PIXELS(box, params->sight);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                enemy->ai.state = beanie_enter_chase;
                enemy->ai.nextState = beanie_chase;
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Faces the active bro and waits. Once ready it dashes if they are close enough (attack), else it goes back
 * to wandering. */
void beanie_chase(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct EnemySteps *steps;
    struct FieldObj *bro;
    u8 broIndex;
    s32 dir;

    FACE_ABLE_BRO(room, enemy, bro, broIndex, dir);

    steps = &ai->steps;
    steps->now(room, enemy, steps);

    if (ai->ready)
    {
        s16 box[BOX_SIZE];
        const s8 *edge = &((const struct BeanieParams *)ai->rec)->attack.left;

        enemy->state = OBJ_STATE_TURN_WALK;
        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, bro))
        {
            ai->state = beanie_dash;
            ai->nextState = beanie_enter_wander;
            steps->now = enemy_start_dash;
            ai->steps.next = enemy_start_dash;
        }
        else
        {
            ai->state = beanie_enter_wander;
        }
    }
}

/* As beanie_wander, for a Beanie that only goes for a bro in its zone. */
void beanie_zone_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.timer == 0)
    {
        if (room_find_able_bro(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            const struct HuntSensor *sensor = enemy->ai.sensor;
            struct FieldObj *bro = room_entry(room, broIndex);

            TILE_BOX_TO_PIXELS(box, sensor->zone);
            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const struct BeanieParams *params = enemy->ai.rec;

                ENEMY_BOX_TO_PIXELS(box, params->sight);
                if (TOUCHES_BOX(box, enemy, bro))
                {
                    enemy->ai.state = beanie_enter_chase;
                    enemy->ai.nextState = beanie_zone_chase;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Runs after the bro it has seen. When a move is over it dashes if he is in front of it, or gives up if he
 * has left its area. */
void beanie_zone_chase(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    struct FieldObj *bro;
    s32 heading;

    struct EnemySteps *steps;
    struct FieldObjAi *ai = &enemy->ai;

    FACE_ABLE_BRO(room, enemy, bro, broIndex, heading);

    steps = &ai->steps;
    steps->now(room, enemy, steps);

    if (ai->ready)
    {
        const struct HuntSensor *sensor = ai->sensor;
        s16 box[BOX_SIZE];

        bro = room_entry(room, broIndex);

        TILE_BOX_TO_PIXELS(box, sensor->zone);
        enemy->state = OBJ_STATE_TURN_WALK;

        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            const s8 *edge = &((const struct BeanieParams *)ai->rec)->attack.left;

            ENEMY_EDGES_TO_PIXELS(box, edge);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                ai->state = beanie_dash;
                ai->nextState = beanie_zone_enter_wander;
                steps->now = enemy_start_dash;
                ai->steps.next = enemy_start_dash;
                return;
            }
        }

        ai->state = beanie_zone_enter_wander;
    }
}

/* Wanders and looks for the active bro every lookInterval frames; it throws its skull at one in sight. */
void dry_bones_wander(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;
    u8 broIndex;

    steps->now(room, enemy, steps);

    if (enemy->ai.timer == 0)
    {
        if (room_find_able_bro(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            struct FieldObj *bro = room_entry(room, broIndex);
            const struct HuntParams *params = enemy->ai.rec;

            ENEMY_BOX_TO_PIXELS(box, params->sight);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                enemy->ai.ready = 0;
                enemy->ai.busy = 1;
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_throw;
                steps->now = dry_bones_ready_skull;
                return;
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Takes off its skull, on the side it faces, and picks one of the four throws; the skull flies after that
 * throw's wait. */
void dry_bones_ready_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *skull = enemy->u.enemy.body;
    struct FieldObjAi *skullAi = &skull->ai;
    struct FieldObjWander *throws = &skull->ai.params.wander;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;
    u16 throwIndex = RANDOM(4);

    enemy->allowsActions = 0;
    obj_set_dir_anim(skull, DRY_BONES_ANIM_SKULL, enemy->dir >> 1);
    obj_set_anim_speed(skull, skull->ai.params.wander.animSpeed[throwIndex]);
    obj_set_move_speed(skull, throws->speed[throwIndex]);
    obj_set_active(skull, 1);
    obj_set_visible(skull, 1);

    skull->state = OBJ_STATE_PLAY;
    skull->blockedByOpenTop = 0;
    skull->stoppedByTiles = 0;
    skull->airborne = 0;
    skull->followsFloor = 0;

    spawnX = enemy->posX;
    spawnY = enemy->posY;
    spawnZ = OBJ_Z(enemy) + PIXELS(6);

    switch ((u32)enemy->dir)
    {
    case DIR8_UP:
        spawnY -= PIXELS(1);
        break;

    case DIR8_RIGHT:
        spawnX += PIXELS(8);
        spawnY += PIXELS(1);
        break;

    case DIR8_DOWN:
        spawnY += PIXELS(1);
        break;

    default:
        spawnX -= PIXELS(8);
        spawnY += PIXELS(1);
        break;
    }

    obj_place(skull, spawnX, spawnY, spawnZ, 1, 0);
    obj_set_dir_anim(enemy, (enemy->dir >> 1) + DRY_BONES_ANIM_HEADLESS, 0);
    enemy->state = OBJ_STATE_PLAY;

    skullAi->waitTimer = throws->wait[throwIndex];
    if (skullAi->waitTimer != 0)
    {
        steps->now = dry_bones_wait_throw;
        enemy->u.enemy.body->ai.steps.afterWait = dry_bones_throw_skull;
    }
    else
    {
        skullAi->state = skullAi->nextState;
        skullAi->state(room, enemy);
    }
}

/* Runs the throw. If the skull would start inside a wall it is put away and the Dry Bones wanders on. */
void dry_bones_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *skull = enemy->u.enemy.body;

    room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    if (enemy_body_blocked(room, skull, skull->posX, skull->posY, OBJ_Z(skull), 1, NULL))
    {
        obj_set_visible(skull, 0);
        obj_set_active(skull, 0);
        enemy->state = OBJ_STATE_TURN_WALK;
        obj_set_dir_anim(enemy, enemy->dir >> 1, 0);

        enemy->ai.state = dry_bones_enter_wander;
    }
    else
    {
        dry_bones_throw_skull(room, enemy, &enemy->ai.steps);
        enemy->ai.state = enemy_run_until_ready;
        enemy->ai.nextState = dry_bones_enter_wander;
    }
}

/* Throws the skull in the direction it faces; the throw has a random length. */
void dry_bones_throw_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *skull = enemy->u.enemy.body;
    struct FieldObj *bro = room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    s32 dist;
    s32 x;
    s32 y;

    dist = SQRT((bro->posX - skull->posX) / 4 * (bro->posX - skull->posX) / 4 +
                (bro->posY - skull->posY) / 4 * (bro->posY - skull->posY) / 4);
    y = skull->ai.params.wander.length[RANDOM(2)];
    x = ((bro->posX - skull->posX) << 6) / dist * y + skull->posX;
    y = ((bro->posY - skull->posY) << 6) / dist * y + skull->posY;
    enemy_start_boomerang(skull, MOVE_ABSOLUTE, x, y);
    enemy_boomerang_step(skull);

    skull->stoppedByTiles = 1;

    skull->shadowKind = SHADOW_SMALL;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = dry_bones_fly_skull;
}

/* Flies the skull out and back. A wall turns it round. */
void dry_bones_fly_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *skull = enemy->u.enemy.body;
    s16 speed;

    if (HIT_TILE(skull))
    {
        skull->moveStepX += skull->gravity;
        speed = skull->moveStepX;
        skull->moveStepX = -speed;
        skull->stoppedByTiles = 0;
    }

    if (enemy_check_move(room, skull) == true)
    {
        enemy_boomerang_step(skull);
    }
    else
    {
        steps->now = dry_bones_catch_skull;
        skull->activeOffscreen = 0;
    }
}

/* As dry_bones_wander, for a Dry Bones that only goes for a bro in its zone. */
void dry_bones_zone_wander(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;
    u8 broIndex;

    steps->now(room, enemy, steps);

    if (enemy->ai.timer == 0)
    {
        if (room_find_able_bro(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            struct FieldObj *bro = room_entry(room, broIndex);
            const struct HuntSensor *sensor = enemy->ai.sensor;

            TILE_BOX_TO_PIXELS(box, sensor->zone);
            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const struct HuntParams *params = enemy->ai.rec;

                ENEMY_BOX_TO_PIXELS(box, params->sight);
                if (TOUCHES_BOX(box, enemy, bro))
                {
                    enemy->ai.ready = 0;
                    enemy->ai.busy = 1;
                    enemy->ai.state = enemy_run_until_ready;
                    enemy->ai.nextState = dry_bones_zone_throw;
                    steps->now = dry_bones_ready_skull;
                    return;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* As dry_bones_throw, and stops when the bro has left the zone or its sight. */
void dry_bones_zone_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *skull = enemy->u.enemy.body;
    u8 broIndex;

    room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    if (!enemy_body_blocked(room, skull, skull->posX, skull->posY, OBJ_Z(skull), 1, NULL) &&
        room_find_able_bro(room, &broIndex))
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = room_entry(room, broIndex);
        const struct HuntSensor *sensor = enemy->ai.sensor;

        TILE_BOX_TO_PIXELS(box, sensor->zone);
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            const struct HuntParams *params = enemy->ai.rec;

            ENEMY_BOX_TO_PIXELS(box, params->sight);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                dry_bones_throw_skull(room, enemy, &enemy->ai.steps);
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_zone_enter_wander;
                return;
            }
        }
    }

    obj_set_visible(skull, 0);
    obj_set_active(skull, 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    obj_set_dir_anim(enemy, enemy->dir >> 1, 0);

    ai->state = dry_bones_zone_enter_wander;
}

void dry_bones_zone_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy_load_packed_wander(enemy->u.enemy.body, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = dry_bones_zone_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    dry_bones_zone_wander(room, enemy);
}

/* Behaviour 15: a Dry Bones that only goes for a bro in its zone. */
void dry_bones_zone_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy->moveStopsAtObjs = 1;
    dry_bones_zone_enter_wander(room, enemy);
}

/* Puts the skull on again as soon as it is turned the way the body faces. */
void dry_bones_catch_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *skull = enemy->u.enemy.body;
    u8 frame = skull->sprite->frame;

    if (frame == (enemy->dir >> 1))
    {
        enemy->allowsActions = 1;
        obj_set_visible(skull, 0);
        obj_set_active(skull, 0);
        skull->shadowKind = SHADOW_NONE;
        enemy->state = OBJ_STATE_TURN_WALK;
        obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
    }
}

void dry_bones_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy_load_packed_wander(enemy->u.enemy.body, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = dry_bones_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    dry_bones_wander(room, enemy);
}

/* Behaviour 14: a Dry Bones. */
void dry_bones_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy->u.enemy.body->stoppedByTiles = 1;
    enemy->moveStopsAtObjs = 1;
    dry_bones_enter_wander(room, enemy);
}

void beanie_zone_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = beanie_zone_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    beanie_zone_wander(room, enemy);
}

/* Behaviour 13: a Beanie that only goes for a bro in its zone. */
void beanie_zone_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    beanie_zone_enter_wander(room, enemy);
}

/* Dashes at the bro. After that it either lies down for a while (glideChance percent) or wanders on. */
void beanie_dash(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);

    if (enemy->ai.ready)
    {
        if (RANDOM(100) < (u32)ENEMY_PARAMS(&enemy->ai, BeanieParams)->glideChance)
        {
            enemy_load_waits(enemy, PARAM_INDEX(struct BeanieParams, glideWait));
            steps->now = beanie_start_rest;
            enemy->ai.steps.next = beanie_start_rest;
            enemy->ai.state = beanie_rest;
        }
        else
        {
            enemy->ai.state = enemy->ai.nextState;
        }
    }
}

/* Loads the parameters of the chase and changes to ai.nextState. */
void beanie_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->ai.state(room, enemy);
}

void beanie_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = beanie_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    beanie_wander(room, enemy);
}

/* Behaviour 12: a Beanie. */
void beanie_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    beanie_enter_wander(room, enemy);
}

/* Lies on the ground, then walks back to where the dash started. */
void beanie_rest(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);

    if (enemy->ai.ready)
    {
        enemy_load_packed_wander(enemy, PARAM_INDEX(struct BeanieParams, glide));
        steps->now = beanie_start_return;
        enemy->ai.steps.next = beanie_start_return;
        enemy->ai.state = enemy_run_until_ready;
    }
}
