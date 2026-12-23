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

/* Wanders and looks for the active bro every lookInterval frames; it throws its bone at one in sight. */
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
                steps->now = dry_bones_ready_bone;
                return;
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Puts the bone into its hand, on the side it faces, and picks one of the four throws; the bone flies after
 * that throw's wait. */
void dry_bones_ready_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    struct FieldObjAi *boneAi = &bone->ai;
    struct FieldObjWander *throws = &bone->ai.params.wander;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;
    u16 throwIndex = RANDOM(4);

    enemy->allowsActions = 0;
    obj_set_dir_anim(bone, 8, enemy->dir >> 1);
    obj_set_anim_speed(bone, bone->ai.params.wander.animSpeed[throwIndex]);
    obj_set_move_speed(bone, throws->speed[throwIndex]);
    obj_set_active(bone, 1);
    obj_set_visible(bone, 1);
    bone->state = OBJ_STATE_PLAY;
    bone->blockedByOpenTop = 0;
    bone->stoppedByTiles = 0;
    bone->airborne = 0;
    bone->followsFloor = 0;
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
    obj_place(bone, spawnX, spawnY, spawnZ, 1, 0);
    obj_set_dir_anim(enemy, (enemy->dir >> 1) + 4, 0);
    enemy->state = OBJ_STATE_PLAY;
    boneAi->waitTimer = throws->wait[throwIndex];
    if (boneAi->waitTimer != 0)
    {
        steps->now = dry_bones_wait_throw;
        enemy->u.enemy.body->ai.steps.afterWait = dry_bones_throw_bone;
    }
    else
    {
        boneAi->state = boneAi->nextState;
        boneAi->state(room, enemy);
    }
}

/* Runs the throw. If the bone would start inside a wall it is put away and the Dry Bones wanders on. */
void dry_bones_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *bone = enemy->u.enemy.body;

    room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    if (enemy_body_blocked(room, bone, bone->posX, bone->posY, OBJ_Z(bone), 1, NULL))
    {
        obj_set_visible(bone, 0);
        obj_set_active(bone, 0);
        enemy->state = OBJ_STATE_TURN_WALK;
        obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
        enemy->ai.state = dry_bones_enter_wander;
    }
    else
    {
        dry_bones_throw_bone(room, enemy, &enemy->ai.steps);
        enemy->ai.state = enemy_run_until_ready;
        enemy->ai.nextState = dry_bones_enter_wander;
    }
}

/* Throws the bone in the direction it faces; the throw has a random length. */
void dry_bones_throw_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    struct FieldObj *bro = room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    s32 dist;
    s32 x;
    s32 y;

    dist = SQRT((bro->posX - bone->posX) / 4 * (bro->posX - bone->posX) / 4 +
                (bro->posY - bone->posY) / 4 * (bro->posY - bone->posY) / 4);
    y = bone->ai.params.wander.length[RANDOM(2)];
    x = ((bro->posX - bone->posX) << 6) / dist * y + bone->posX;
    y = ((bro->posY - bone->posY) << 6) / dist * y + bone->posY;
    enemy_start_boomerang(bone, MOVE_ABSOLUTE, x, y);
    enemy_boomerang_step(bone);

    bone->stoppedByTiles = 1;

    bone->shadowKind = SHADOW_SMALL;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = dry_bones_fly_bone;
}

/* Flies the bone out and back. A wall turns it round. */
void dry_bones_fly_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    s16 speed;

    if (HIT_TILE(bone))
    {
        bone->moveStepX += bone->gravity;
        speed = bone->moveStepX;
        bone->moveStepX = -speed;
        bone->stoppedByTiles = 0;
    }
    if (enemy_check_move(room, bone) == true)
    {
        enemy_boomerang_step(bone);
    }
    else
    {
        steps->now = dry_bones_catch_bone;
        bone->activeOffscreen = 0;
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
                    steps->now = dry_bones_ready_bone;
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
    struct FieldObj *bone = enemy->u.enemy.body;
    u8 broIndex;

    room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    if (!enemy_body_blocked(room, bone, bone->posX, bone->posY, OBJ_Z(bone), 1, NULL) &&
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
                dry_bones_throw_bone(room, enemy, &enemy->ai.steps);
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_zone_enter_wander;
                return;
            }
        }
    }
    obj_set_visible(bone, 0);
    obj_set_active(bone, 0);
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

/* Takes the bone back once the animation shows the hand closing: the bone disappears. */
void dry_bones_catch_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    u8 frame = bone->sprite->frame;

    if (frame == (enemy->dir >> 1))
    {
        enemy->allowsActions = 1;
        obj_set_visible(bone, 0);
        obj_set_active(bone, 0);
        bone->shadowKind = SHADOW_NONE;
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
