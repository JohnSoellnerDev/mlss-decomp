/* The Beanie and the Dry Bones on the map. */

#include "global.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_state.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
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

static void beanie_chase(Room *room, Enemy *enemy);
static void beanie_zone_chase(Room *room, Enemy *enemy);
static void beanie_enter_wander(Room *room, Enemy *enemy);
static void beanie_enter_chase(Room *room, Enemy *enemy);
static void beanie_dash(Room *room, Enemy *enemy);
static void beanie_rest(Room *room, Enemy *enemy);
static void beanie_zone_enter_wander(Room *room, Enemy *enemy);

static void dry_bones_ready_skull(Room *room, Enemy *enemy, EnemySteps *steps);
static void dry_bones_throw(Room *room, Enemy *enemy);
static void dry_bones_throw_skull(Room *room, Enemy *enemy, EnemySteps *steps);
static void dry_bones_fly_skull(Room *room, Enemy *enemy, EnemySteps *steps);
static void dry_bones_zone_throw(Room *room, Enemy *enemy);
static void dry_bones_enter_wander(Room *room, Enemy *enemy);
static void dry_bones_catch_skull(Room *room, Enemy *enemy, EnemySteps *steps);
static void dry_bones_zone_enter_wander(Room *room, Enemy *enemy);

/* Wanders and looks for the active bro every lookInterval frames; one in sight is chased. */
static void beanie_wander(Room *room, Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.timer == 0)
    {
        u8 broIndex;

        if (room->find_able_bro(&broIndex))
        {
            s16 box[BOX_SIZE];
            const BeanieParams *params = enemy->ai.tables[AI_PARAMS];
            FieldObj *bro = *(room->entries + broIndex);

            box[BOX_LEFT] = params->sight.left * 16;
            box[BOX_AHEAD] = params->sight.ahead * 16;
            box[BOX_ABOVE] = params->sight.above * 16;
            box[BOX_RIGHT] = params->sight.right * 16;
            box[BOX_BEHIND] = params->sight.behind * 16;
            box[BOX_BELOW] = params->sight.below * 16;

            if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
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

/* ==========================================================================
 * Beanies: facing and dashing at the bro
 * ========================================================================== */

/* Faces the active bro and waits. Once ready it dashes if they are close enough (attack), else it goes back
 * to wandering. */
static void beanie_chase(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    u8 broIndex;

    /* no able bro: it faces the leader */
    if (!room->find_able_bro(&broIndex))
        broIndex = room->leader;

    FieldObj *bro = *(room->entries + broIndex);
    u16 dir = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                  ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                  : -1;
    if (dir != enemy->dir)
        enemy->set_dir(dir);

    /* the current step runs first: a wait, or a move */
    ai->steps.now(room, enemy, &ai->steps);

    /* once ready, it checks whether the bro is in its attack box */
    if (ai->ready)
    {
        s16 box[BOX_SIZE];
        const BeanieParams *params = ai->tables[AI_PARAMS];
        const s8 *edge = &params->attack.left;

        /* the attack box: its edges come from the parameters, in tiles */
        enemy->state = OBJ_STATE_TURN_WALK;
        box[BOX_LEFT] = *edge * 16;
        edge++;
        box[BOX_AHEAD] = *edge * 16;
        edge++;
        box[BOX_ABOVE] = *edge * 16;

        edge++;
        box[BOX_RIGHT] = *edge * 16;
        edge++;
        box[BOX_BEHIND] = *edge * 16;
        edge++;
        box[BOX_BELOW] = *edge * 16;

        /* the bro is seen in the box: it dashes, else it wanders on */
        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            /* the dash, after which it goes back to wandering */
            ai->state = beanie_dash;
            ai->nextState = beanie_enter_wander;
            ai->steps.now = enemy_start_dash;
            ai->steps.next = enemy_start_dash;
        }
        else
        {
            /* not seen: back to wandering */
            ai->state = beanie_enter_wander;
        }
    }
}

/* As beanie_wander, for a Beanie that only goes for a bro in its zone. */
static void beanie_zone_wander(Room *room, Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    /* the bro is looked for only when the timer has run out */
    if (enemy->ai.timer == 0)
    {
        u8 broIndex;

        if (room->find_able_bro(&broIndex))
        {
            s16 box[BOX_SIZE];
            const HuntSensor *sensor = enemy->ai.tables[AI_SENSOR];
            FieldObj *bro = *(room->entries + broIndex);

            /* the zone is the sensor's cells, 16 pixels each */
            box[BOX_LEFT] = sensor->zone.left * 16 + 8;
            box[BOX_TOP] = sensor->zone.top * 16 + 8;
            box[BOX_RIGHT] = sensor->zone.right * 16 + 8;
            box[BOX_BOTTOM] = sensor->zone.bottom * 16 + 8;

            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const BeanieParams *params = enemy->ai.tables[AI_PARAMS];

                box[BOX_LEFT] = params->sight.left * 16;
                box[BOX_AHEAD] = params->sight.ahead * 16;
                box[BOX_ABOVE] = params->sight.above * 16;
                box[BOX_RIGHT] = params->sight.right * 16;
                box[BOX_BEHIND] = params->sight.behind * 16;
                box[BOX_BELOW] = params->sight.below * 16;

                /* and the beanie has to see him */
                if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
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
static void beanie_zone_chase(Room *room, Enemy *enemy)
{
    u8 broIndex;
    FieldObjAi *ai = &enemy->ai;

    /* no able bro: it looks at the leader */
    if (!room->find_able_bro(&broIndex))
        broIndex = room->leader;

    FieldObj *bro = *(room->entries + broIndex);
    u16 heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                      ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                      : -1;
    if (heading != enemy->dir)
        enemy->set_dir(heading);

    /* the current step runs first */
    ai->steps.now(room, enemy, &ai->steps);

    /* ready: the bro must be inside the zone, and in the attack box */
    if (ai->ready)
    {
        const HuntSensor *sensor = ai->tables[AI_SENSOR];
        s16 box[BOX_SIZE];

        bro = *(room->entries + broIndex);

        /* the zone of the sensor, in pixels, with 8 extra */
        box[BOX_LEFT] = sensor->zone.left * 16 + 8;
        box[BOX_TOP] = sensor->zone.top * 16 + 8;
        box[BOX_RIGHT] = sensor->zone.right * 16 + 8;
        box[BOX_BOTTOM] = sensor->zone.bottom * 16 + 8;
        enemy->state = OBJ_STATE_TURN_WALK;

        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            const BeanieParams *params = ai->tables[AI_PARAMS];
            const s8 *edge = &params->attack.left;

            /* the attack box, from the parameters */
            box[BOX_LEFT] = *edge * 16;
            edge++;
            box[BOX_AHEAD] = *edge * 16;
            edge++;
            box[BOX_ABOVE] = *edge * 16;

            edge++;
            box[BOX_RIGHT] = *edge * 16;
            edge++;
            box[BOX_BEHIND] = *edge * 16;
            edge++;
            box[BOX_BELOW] = *edge * 16;

            /* seen: a dash, and afterwards it wanders in the zone again */
            if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
            {
                ai->state = beanie_dash;
                ai->nextState = beanie_zone_enter_wander;
                ai->steps.now = enemy_start_dash;
                ai->steps.next = enemy_start_dash;
                return;
            }
        }

        /* the bro is not in reach: back to wandering in the zone */
        ai->state = beanie_zone_enter_wander;
    }
}

/* ==========================================================================
 * Beanie: the dash, the rest and the zone
 * ========================================================================== */

/* Behaviour 12: a Beanie. */
void beanie_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    beanie_enter_wander(room, enemy);
}

static void beanie_enter_wander(Room *room, Enemy *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, HUNT_LOOK_INTERVAL);
    enemy->ai.state = beanie_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    beanie_wander(room, enemy);
}

/* Loads the parameters of the chase and changes to ai.nextState. */
static void beanie_enter_chase(Room *room, Enemy *enemy)
{
    enemy_load_packed_wander(enemy, HUNT_CHASE);
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->ai.state(room, enemy);
}

/* Dashes at the bro. After that it either lies down for a while (glideChance percent) or wanders on. */
static void beanie_dash(Room *room, Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.ready)
    {
        if (rand_below(100, mt19937_next()) <
            ((const BeanieParams *)enemy->ai.tables[AI_PARAMS])->glideChance)
        {
            enemy_load_waits(enemy, BEANIE_GLIDE_WAIT);
            enemy->ai.steps.now = beanie_start_rest;
            enemy->ai.steps.next = beanie_start_rest;
            enemy->ai.state = beanie_rest;
        }
        else
        {
            enemy->ai.state = enemy->ai.nextState;
        }
    }
}

/* Lies on the ground, then walks back to where the dash started. */
static void beanie_rest(Room *room, Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.ready)
    {
        enemy_load_packed_wander(enemy, BEANIE_GLIDE);
        enemy->ai.steps.now = beanie_start_return;
        enemy->ai.steps.next = beanie_start_return;
        enemy->ai.state = enemy_run_until_ready;
    }
}

/* Behaviour 13: a Beanie that only goes for a bro in its zone. */
void beanie_zone_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    beanie_zone_enter_wander(room, enemy);
}

static void beanie_zone_enter_wander(Room *room, Enemy *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, HUNT_LOOK_INTERVAL);
    enemy->ai.state = beanie_zone_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    beanie_zone_wander(room, enemy);
}

/* ==========================================================================
 * Dry Bones: looking for a bro, throwing the skull
 * ========================================================================== */

/* Wanders and looks for the active bro every lookInterval frames; it throws its skull at one in sight. */
static void dry_bones_wander(Room *room, Enemy *enemy)
{
    EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);

    /* the bro is looked for only when the timer has run out */
    if (enemy->ai.timer == 0)
    {
        u8 broIndex;

        if (room->find_able_bro(&broIndex))
        {
            s16 box[BOX_SIZE];
            FieldObj *bro = *(room->entries + broIndex);
            const HuntParams *params = enemy->ai.tables[AI_PARAMS];

            box[BOX_LEFT] = params->sight.left * 16;
            box[BOX_AHEAD] = params->sight.ahead * 16;
            box[BOX_ABOVE] = params->sight.above * 16;
            box[BOX_RIGHT] = params->sight.right * 16;
            box[BOX_BEHIND] = params->sight.behind * 16;
            box[BOX_BELOW] = params->sight.below * 16;

            /* the bro is in sight: the Dry Bones readies its skull, then throws it */
            if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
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
static void dry_bones_ready_skull(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *skull = enemy->body;
    FieldObjAi *skullAi = &skull->ai;
    FieldObjWander *throws = &skullAi->params.wander;
    u16 throwIndex = rand_below(4, mt19937_next());

    /* while the skull is off the Dry Bones does nothing else */
    enemy->allowsActions = 0;
    skull->set_dir_anim(DRY_BONES_ANIM_SKULL, enemy->dir >> 1);
    skull->set_anim_speed(skullAi->params.wander.animSpeed[throwIndex]);
    skull->set_move_speed(throws->speed[throwIndex]);
    skull->set_active(1);
    skull->set_visible(1);

    /* the flags of the skull are reset for the throw */
    skull->state = OBJ_STATE_PLAY;
    skull->blockedByOpenTop = 0;
    skull->stoppedByTiles = 0;
    skull->airborne = 0;
    skull->followsFloor = 0;

    /* the skull is put beside the body, on the side it faces */
    s32 spawnX = enemy->posX;
    s32 spawnY = enemy->posY;
    s32 spawnZ = enemy->posZ + enemy->zOffset + 6 * ONE_PIXEL;

    switch (enemy->dir)
    {
    case DIR8_UP:
        spawnY -= ONE_PIXEL;
        break;

    case DIR8_RIGHT:
        spawnX += 8 * ONE_PIXEL;
        spawnY += ONE_PIXEL;
        break;

    case DIR8_DOWN:
        spawnY += ONE_PIXEL;
        break;

    default:
        spawnX -= 8 * ONE_PIXEL;
        spawnY += ONE_PIXEL;
        break;
    }

    /* the skull is placed; the body shows the headless picture */
    skull->place(spawnX, spawnY, spawnZ, 1, 0);
    enemy->set_dir_anim((enemy->dir >> 1) + DRY_BONES_ANIM_HEADLESS, 0);
    enemy->state = OBJ_STATE_PLAY;
    skullAi->waitTimer = throws->wait[throwIndex];

    /* a wait first: the skull flies after it, else the throw starts now */
    if (skullAi->waitTimer != 0)
    {
        steps->now = dry_bones_wait_throw;
        enemy->body->ai.steps.afterWait = dry_bones_throw_skull;
    }
    else
    {
        skullAi->state = skullAi->nextState;
        skullAi->state(room, enemy);
    }
}

/* Runs the throw. If the skull would start inside a wall it is put away and the Dry Bones wanders on. */
static void dry_bones_throw(Room *room, Enemy *enemy)
{
    FieldObj *skull = enemy->body;
    FieldObj *bro = room->entry_or_bro(ROOM_ACTIVE_BRO);

    if (enemy_body_blocked(room, skull, skull->posX, skull->posY, skull->posZ + skull->zOffset, 1, NULL))
    {
        skull->set_visible(0);
        skull->set_active(0);
        enemy->state = OBJ_STATE_TURN_WALK;
        enemy->set_dir_anim(enemy->dir >> 1, 0);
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
static void dry_bones_throw_skull(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *skull = enemy->body;
    FieldObj *bro = room->entry_or_bro(ROOM_ACTIVE_BRO);
    s32 dist = gSqrt((bro->posX - skull->posX) / 4 * (bro->posX - skull->posX) / 4 +
                     (bro->posY - skull->posY) / 4 * (bro->posY - skull->posY) / 4);

    s32 y = skull->ai.params.wander.length[rand_below(2, mt19937_next())];
    s32 x = ((bro->posX - skull->posX) << 6) / dist * y + skull->posX;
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
static void dry_bones_fly_skull(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *skull = enemy->body;

    if ((skull->tileSides & OBJ_SIDES_X) || (skull->tileSides & OBJ_SIDES_Y))
    {
        skull->moveStepX += skull->gravity;
        s16 speed = skull->moveStepX;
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

/* ==========================================================================
 * Dry Bones that stay in their zone
 * ========================================================================== */

/* As dry_bones_wander, for a Dry Bones that only goes for a bro in its zone. */
static void dry_bones_zone_wander(Room *room, Enemy *enemy)
{
    EnemySteps *steps = &enemy->ai.steps;

    /* the current step runs first */
    steps->now(room, enemy, steps);

    /* the timer counts down; when it is 0 it looks for a bro */
    if (enemy->ai.timer == 0)
    {
        u8 broIndex;

        if (room->find_able_bro(&broIndex))
        {
            s16 box[BOX_SIZE];
            FieldObj *bro = *(room->entries + broIndex);
            const HuntSensor *sensor = enemy->ai.tables[AI_SENSOR];

            /* the zone from the sensor, in pixels */
            box[BOX_LEFT] = sensor->zone.left * 16 + 8;
            box[BOX_TOP] = sensor->zone.top * 16 + 8;
            box[BOX_RIGHT] = sensor->zone.right * 16 + 8;
            box[BOX_BOTTOM] = sensor->zone.bottom * 16 + 8;

            /* in the zone: the bro must also be in sight */
            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const HuntParams *params = enemy->ai.tables[AI_PARAMS];

                box[BOX_LEFT] = params->sight.left * 16;
                box[BOX_AHEAD] = params->sight.ahead * 16;
                box[BOX_ABOVE] = params->sight.above * 16;
                box[BOX_RIGHT] = params->sight.right * 16;
                box[BOX_BEHIND] = params->sight.behind * 16;
                box[BOX_BELOW] = params->sight.below * 16;

                /* seen: it runs until ready, then takes off its skull */
                if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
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
static void dry_bones_zone_throw(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObj *skull = enemy->body;
    u8 broIndex;

    /* the active bro is the one it aims at */
    room->entry_or_bro(ROOM_ACTIVE_BRO);

    /* the skull is not blocked, and a bro is able: the throw goes on */
    if (!enemy_body_blocked(room, skull, skull->posX, skull->posY, skull->posZ + skull->zOffset, 1, NULL) &&
        room->find_able_bro(&broIndex))
    {
        s16 box[BOX_SIZE];
        FieldObj *bro = *(room->entries + broIndex);
        const HuntSensor *sensor = ai->tables[AI_SENSOR];

        box[BOX_LEFT] = sensor->zone.left * 16 + 8;
        box[BOX_TOP] = sensor->zone.top * 16 + 8;
        box[BOX_RIGHT] = sensor->zone.right * 16 + 8;
        box[BOX_BOTTOM] = sensor->zone.bottom * 16 + 8;

        /* still in the zone: the sight box is checked */
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            const HuntParams *params = ai->tables[AI_PARAMS];

            box[BOX_LEFT] = params->sight.left * 16;
            box[BOX_AHEAD] = params->sight.ahead * 16;
            box[BOX_ABOVE] = params->sight.above * 16;
            box[BOX_RIGHT] = params->sight.right * 16;
            box[BOX_BEHIND] = params->sight.behind * 16;
            box[BOX_BELOW] = params->sight.below * 16;

            /* the bro is still seen: the skull throw goes on */
            if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
            {
                dry_bones_throw_skull(room, enemy, &ai->steps);
                ai->state = enemy_run_until_ready;
                ai->nextState = dry_bones_zone_enter_wander;
                return;
            }
        }
    }

    /* the bro has left: the skull is hidden and the Dry Bones goes back to wandering */
    skull->set_visible(0);
    skull->set_active(0);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->set_dir_anim(enemy->dir >> 1, 0);
    ai->state = dry_bones_zone_enter_wander;
}

/* ==========================================================================
 * Dry Bones: the skull goes back on
 * ========================================================================== */

/* Behaviour 14: a Dry Bones. */
void dry_bones_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->body->allowsActions = 0;
    enemy->body->stoppedByTiles = 1;
    enemy->moveStopsAtObjs = 1;
    dry_bones_enter_wander(room, enemy);
}

static void dry_bones_enter_wander(Room *room, Enemy *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, HUNT_LOOK_INTERVAL);
    enemy_load_packed_wander((Enemy *)enemy->body, HUNT_CHASE);

    enemy->ai.state = dry_bones_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    dry_bones_wander(room, enemy);
}

/* Puts the skull on again as soon as it is turned the way the body faces. */
static void dry_bones_catch_skull(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *skull = enemy->body;
    u8 frame = skull->sprite->frame;

    if (frame == (enemy->dir >> 1))
    {
        enemy->allowsActions = 1;
        skull->set_visible(0);
        skull->set_active(0);
        skull->shadowKind = SHADOW_NONE;

        enemy->state = OBJ_STATE_TURN_WALK;
        enemy->set_dir_anim(enemy->dir >> 1, 0);
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
    }
}

/* Behaviour 15: a Dry Bones that only goes for a bro in its zone. */
void dry_bones_zone_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->body->allowsActions = 0;
    enemy->moveStopsAtObjs = 1;
    dry_bones_zone_enter_wander(room, enemy);
}

static void dry_bones_zone_enter_wander(Room *room, Enemy *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, HUNT_LOOK_INTERVAL);
    enemy_load_packed_wander((Enemy *)enemy->body, HUNT_CHASE);

    enemy->ai.state = dry_bones_zone_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    dry_bones_zone_wander(room, enemy);
}
