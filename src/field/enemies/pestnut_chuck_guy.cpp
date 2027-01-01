/* The Pestnut and the Chuck Guy on the map. */

#include "global.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/pestnut_chuck_guy.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "struct/bro_action.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

class Room;
class FieldObj;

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

static void pestnut_fall(Room *room, Enemy *enemy, EnemySteps *steps);
static void pestnut_leave(Room *room, Enemy *enemy, EnemySteps *steps);
static void pestnut_enter_wander(Room *room, Enemy *enemy);
static void pestnut_wander(Room *room, Enemy *enemy);
static void pestnut_chase(Room *room, Enemy *enemy);
static void pestnut_enter_chase(Room *room, Enemy *enemy);
static void pestnut_start_dash(Room *room, Enemy *enemy, EnemySteps *steps);

static void chuck_guy_start_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void chuck_guy_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void chuck_guy_notice_wait(Room *room, Enemy *enemy, EnemySteps *steps);
static void chuck_guy_start_throw(Room *room, Enemy *enemy, EnemySteps *steps);
static void chuck_guy_wind_up(Room *room, Enemy *enemy, EnemySteps *steps);
static void chuck_guy_throw(Room *room, Enemy *enemy, EnemySteps *steps);
static void chuck_guy_fly_body(Room *room, Enemy *enemy, EnemySteps *steps);

/* Hangs in its tree until the active bro is in its zone, then lets go. */
static void pestnut_wait_hidden(Room *room, Enemy *enemy)
{
    u8 broIndex;

    if (room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);
        s16 box[BOX_SIZE];
        const HuntSensor *sensor = enemy->ai.tables[AI_SENSOR];

        box[BOX_LEFT] = sensor->zone.left * 16 + 8;
        box[BOX_TOP] = sensor->zone.top * 16 + 8;
        box[BOX_RIGHT] = sensor->zone.right * 16 + 8;
        box[BOX_BOTTOM] = sensor->zone.bottom * 16 + 8;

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

/* ==========================================================================
 * The Pestnut: falling and leaving the tree
 * ========================================================================== */

/* Once it has opened: walks to the point `next` of its sensor, away from the tree. */
static void pestnut_start_leave(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->animDone)
    {
        FieldObjWander *wander = &enemy->ai.params.wander;
        const HuntSensor *sensor = enemy->ai.tables[AI_SENSOR];
        Sprite *sprite;

        enemy->state = OBJ_STATE_TURN_WALK;
        u32 move = rand_below(4, mt19937_next());
        sprite = enemy->sprite;
        u16 offset = move;
        sprite->animSpeed = enemy->animSpeed = wander->animSpeed[offset];

        enemy->moveSpeed = wander->speed[offset];
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;

        enemy->ai.vecX = sensor->nextX * 16;
        enemy->ai.vecY = sensor->nextY * 16;
        enemy->ai.floorHeight = sensor->nextFloor * 16;
        enemy_start_straight_move(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL,
                                  enemy->ai.vecY * ONE_PIXEL);
        enemy_straight_move_step(enemy);
        steps->now = pestnut_leave;
    }
}

/* Behaviour 26: a Pestnut. */
void pestnut_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->set_dir_anim(PESTNUT_ANIM_CLOSED, 0);
    enemy->state = OBJ_STATE_STILL;
    enemy->blockedByOpenTop = 0;
    enemy->usesUpperFloor = 0;
    enemy->moveStopsAtObjs = 1;
    pestnut_wait_hidden(room, enemy);
}

/* Falls from the tree and starts to open. */
static void pestnut_fall(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        enemy->activeOffscreen = 0;
        enemy->set_dir_anim(PESTNUT_ANIM_OPEN, 0);
        enemy->set_anim_speed(16);
        enemy->state = OBJ_STATE_PLAY;
        steps->now = pestnut_start_leave;
    }
}

/* Walks away from the tree. From then on tiles stop it. */
static void pestnut_leave(Room *room, Enemy *enemy, EnemySteps *steps)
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

static void pestnut_enter_wander(Room *room, Enemy *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, HUNT_LOOK_INTERVAL);
    enemy->ai.state = pestnut_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    enemy->ai.state(room, enemy);
}

/* Wanders and looks for the active bro every lookInterval frames; it goes for one that is in its zone and in
 * its sight. */
static void pestnut_wander(Room *room, Enemy *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.timer == 0)
    {
        if (room->find_able_bro(&broIndex))
        {
            const HuntSensor *zone = enemy->ai.tables[AI_SENSOR];
            FieldObj *bro = *(room->entries + broIndex);
            s16 box[BOX_SIZE];

            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            box[BOX_LEFT] = zone->nextZone.left * 16 + 8;
            box[BOX_TOP] = zone->nextZone.top * 16 + 8;
            box[BOX_RIGHT] = zone->nextZone.right * 16 + 8;
            box[BOX_BOTTOM] = zone->nextZone.bottom * 16 + 8;

            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const HuntParams *params = enemy->ai.tables[AI_PARAMS];

                box[BOX_LEFT] = params->sight.left * 16;
                box[BOX_AHEAD] = params->sight.ahead * 16;
                box[BOX_ABOVE] = params->sight.above * 16;
                box[BOX_RIGHT] = params->sight.right * 16;
                box[BOX_BEHIND] = params->sight.behind * 16;
                box[BOX_BELOW] = params->sight.below * 16;

                if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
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
static void pestnut_chase(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    u8 broIndex;
    FieldObj *bro;

    /* no bro is active: it follows the leader */
    if (!room->find_able_bro(&broIndex))
        broIndex = room->leader;

    /* the bro it follows: it turns to face the bro */
    bro = *(room->entries + broIndex);
    u16 dir = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                  ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                  : -1;
    if (dir != enemy->dir)
        enemy->set_dir(dir);

    /* the current step of the chase runs */
    ai->steps.now(room, enemy, &ai->steps);

    /* the step is done: the bro is close and in sight, or it wanders on */
    if (ai->ready)
    {
        const HuntSensor *sensor = ai->tables[AI_SENSOR];
        s16 box[BOX_SIZE];

        /* the zone of the sensor, in pixels, must hold the bro */
        bro = *(room->entries + broIndex);
        box[BOX_LEFT] = sensor->nextZone.left * 16 + 8;
        box[BOX_TOP] = sensor->nextZone.top * 16 + 8;
        box[BOX_RIGHT] = sensor->nextZone.right * 16 + 8;
        box[BOX_BOTTOM] = sensor->nextZone.bottom * 16 + 8;

        /* the bro is in the zone: the attack area is set up */
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            const HuntParams *params = ai->tables[AI_PARAMS];
            const s8 *edge = &params->attack.left;

            /* the attack area is read from the chase parameters */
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

            /* in sight: it dashes at the bro, then wanders again */
            if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
            {
                ai->state = enemy_run_until_ready;
                ai->nextState = pestnut_enter_wander;
                ai->steps.now = pestnut_start_dash;
                return;
            }
        }

        /* otherwise the chase ends and it wanders */
        ai->state = pestnut_enter_wander;
    }
}

/* Loads the parameters of the chase and changes to ai.nextState. */
static void pestnut_enter_chase(Room *room, Enemy *enemy)
{
    enemy_load_wander(enemy, HUNT_CHASE);
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->ai.state(room, enemy);
}

/* Starts a dash at the active bro, or at the leader if none is active. */
static void pestnut_start_dash(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 broIndex;
    FieldObj *bro;

    if (!room->find_able_bro(&broIndex))
        broIndex = room->leader;

    bro = *(room->entries + broIndex);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, bro->posX, bro->posY);
    enemy_straight_move_step(enemy);
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    steps->now = enemy_dash;
}

/* ==========================================================================
 * The Chuck Guy: wandering and throwing its body
 * ========================================================================== */

/* Behaviour 27: a Chuck Guy. The body it throws is put away. */
void chuck_guy_start(Room *room, Enemy *enemy)
{
    FieldObj *body = enemy->body;

    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->hidesBodyForBattle = 1;

    body->allowsActions = 0;
    body->state = OBJ_STATE_STILL;
    body->blockedByOpenTop = 0;
    body->stoppedByTiles = 1;
    body->airborne = 0;
    body->followsFloor = 0;
    body->shadowKind = SHADOW_SMALL;
    body->hasShadow = 1;
    body->set_visible(0);
    body->set_active(0);

    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = chuck_guy_start_wander;
}

/* Starts a wandering move near the bro. */
static void chuck_guy_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    u8 mood = rand_below(4, mt19937_next());
    FieldObj *bro = room->target_bro();
    u16 distance = *(wander->length + rand_below(2, mt19937_next()));
    enemy_wander_to(room, enemy, bro, distance, *(wander->speed + mood), wander->stepChance[0],
                    wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

    enemy->dir = (enemy->speedX | enemy->speedY) != 0
                     ? ((vector_angle(enemy->speedX, enemy->speedY) + 0x1000) >> 13) & 7
                     : -1;

    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->sprite->endMode = ANIM_LOOP;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
    ai->index = mood;
    steps->now = chuck_guy_wander;
}

/* Wanders and looks for the active bro every lookInterval frames. */
static void chuck_guy_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const ChuckGuyParams *params = ai->tables[AI_PARAMS];

    if (ai->timer == 0)
    {
        s16 box[BOX_SIZE];
        u8 broIndex;

        if (room->find_able_bro(&broIndex))
        {
            FieldObj *bro = *(room->entries + broIndex);

            enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, SIGHT_BOX);

            if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
            {
                ai->waitTimer = *(params->noticeTime + ai->index);
                enemy->sprite->animSpeed = *(params->noticeAnimSpeed + ai->index);
                enemy->state = OBJ_STATE_PLAY;
                steps->now = chuck_guy_notice_wait;
                return;
            }
        }

        ai->timer = params->lookInterval; /* ai.timer */
    }
    else
    {
        ai->timer--;
    }

    if (!enemy_move_step_2(enemy))
    {
        ai->waitTimer = ai->params.wander.wait[rand_below(4, mt19937_next())];
        steps->now = enemy_wait;
        steps->afterWait = chuck_guy_start_wander;
    }
}

/* Has seen a bro: keeps facing them for noticeTime frames, then throws. */
static void chuck_guy_notice_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u8 broIndex;
    s8 found = room->find_able_bro(&broIndex);

    if (!found)
    {
        enemy->ai.waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        steps->now = enemy_wait;
        steps->afterWait = chuck_guy_start_wander;
    }
    else
    {
        /* the Chuck Guy counts its notice time down while it faces the bro */
        enemy->ai.waitTimer--;

        if (enemy->ai.waitTimer == 0)
        {
            /* a random one of four moods is picked; it sets the gravity and the animation speed of the
             * throw */
            enemy->ai.index = rand_below(4, mt19937_next());
            steps->now = chuck_guy_start_throw;
        }
        else
        {
            FieldObj *bro = *(room->entries + broIndex);

            /* the Chuck Guy turns to face the bro, one of four directions */
            broIndex = DIV(
                ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                    ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                    : -1,
                2);
            if (DIV(enemy->dir, 2) != broIndex)
                enemy->set_dir_anim(broIndex, enemy->sprite->frame);
        }
    }
}

/* Picks a mood and starts to throw at the bro, if the body has room in front of it. */
static void chuck_guy_start_throw(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const ChuckGuyParams *params = ai->tables[AI_PARAMS];
    FieldObj *body = enemy->body;
    FieldObj *bro;

    enemy->allowsActions = 0;
    body->place(enemy->posX, enemy->posY, (enemy->posZ + enemy->zOffset) + 24 * ONE_PIXEL, 1, 0);

    /* no room for the body in front: the Chuck Guy goes back to wandering */
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL))
    {
        chuck_guy_start_wander(room, enemy, steps);
        return;
    }

    bro = room->target_bro();
    s32 dx = bro->posX - enemy->posX;
    s32 dy = bro->posY - enemy->posY;

    /* the mood picked above (ai.index) sets the gravity and the animation speed of the throw */
    enemy->gravity = *(params->jumpGravity + ai->index);

    /* the throw faces the bro: sideways, or up or down */
    if (abs(dx) > abs(dy))
    {
        enemy->sprite->anim = CHUCK_GUY_ANIM_THROW + DIR4_RIGHT;
        enemy->sprite->flipX = dx >> 31;
    }
    else
    {
        enemy->sprite->anim = (dy >= 0) ? CHUCK_GUY_ANIM_THROW + DIR4_DOWN : CHUCK_GUY_ANIM_THROW + DIR4_UP;
        enemy->sprite->flipX = 0;
    }

    enemy->reload_anim();
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = *(params->jumpAnimSpeed + ai->index);
    steps->now = chuck_guy_wind_up;
}

/* Waits for the first frame of the throw to end. */
static void chuck_guy_wind_up(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->frame == 0 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
        steps->now = chuck_guy_throw;
}

/* Throws the body: it flies over the bro to the point as far behind them as the Chuck Guy is in front. */
static void chuck_guy_throw(Room *room, Enemy *enemy, EnemySteps *steps)
{
    bool relative = false;
    FieldObjAi *ai = &enemy->ai;
    const ChuckGuyParams *params = ai->tables[AI_PARAMS];
    FieldObj *body = enemy->body;
    s32 targetZ;
    s32 dx;

    FieldObj *bro = room->target_bro();
    s32 mirrorX = bro->posX + (bro->posX - enemy->posX);
    s32 mirrorY = bro->posY + (bro->posY - enemy->posY);

    /* where it lands: above the front bro, or above the back bro while the front one rides a barrel */
    if (room->front->action == BRO_BARREL_RIDE)
        targetZ = room->back->posZ + room->back->zOffset + 54 * ONE_PIXEL;
    else
        targetZ = room->front->posZ + 24 * ONE_PIXEL;

    /* the speed of the throw is taken from the table for the picked mood */
    u16 speed = *(params->chaseSpeed + ai->index);
    dx = mirrorX - enemy->posX;
    s32 dy = mirrorY - enemy->posY;
    enemy_start_move_xyz(body, mirrorX, mirrorY, targetZ, speed, relative);

    if (abs(dx) > abs(dy))
    {
        enemy->sprite->anim = CHUCK_GUY_ANIM_THROW + DIR4_RIGHT;
        enemy->sprite->flipX = dx >> 31;
    }
    else
    {
        enemy->sprite->anim = dy >= 0 ? CHUCK_GUY_ANIM_THROW + DIR4_DOWN : CHUCK_GUY_ANIM_THROW + DIR4_UP;
        enemy->sprite->flipX = 0;
    }

    sprite_set_anim(enemy->sprite, enemy->sprite->anim, 1, NULL, 0);
    enemy->state = OBJ_STATE_STILL;

    /* the body shows the spear picture of the same direction */
    body->sprite->anim = enemy->sprite->anim + CHUCK_GUY_ANIM_SPEAR - CHUCK_GUY_ANIM_THROW;
    body->sprite->flipX = enemy->sprite->flipX;
    body->reload_anim();
    body->set_active(1);
    body->set_visible(1);
    steps->now = chuck_guy_fly_body;
}

/* Flies the thrown body until it hits a tile, a rock or a bro, then waits and goes on wandering. */
static void chuck_guy_fly_body(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const ChuckGuyParams *params = ai->tables[AI_PARAMS];
    FieldObj *body = enemy->body;
    u8 hit;

    /* the throw animation is over: the Chuck Guy stands still */
    if (enemy->sprite->animDone)
        enemy->state = OBJ_STATE_STILL;

    /* one step of the flight: along the ground, then up, with gravity pulling down */
    body->posX += body->speedX;
    body->posY += body->speedY;
    body->zOffset += body->moveStepZ;
    body->moveStepZ -= enemy->gravity;
    hit = 0;

    /* rocks in the room can stop the body */
    if (room->rockCount != 0)
    {
        for (u8 i = room->rockStart; i < room->rockStart + room->rockCount; i++)
        {
            FieldObj *other = *(room->entries + i);

            /* the body's ground area touches a rock */
            if (other->active && body->posX + (body->boxWidth >> 1) >= other->posX - (other->boxWidth >> 1) &&
                body->posX - (body->boxWidth >> 1) <= other->posX + (other->boxWidth >> 1) &&
                body->posY >= other->posY - other->boxDepth && body->posY - body->boxDepth <= other->posY)
            {
                s32 bz = body->posZ + body->zOffset;

                /* and the body is at the height of the rock */
                if (bz + body->boxHeight >= other->posZ + other->zOffset &&
                    bz <= other->posZ + other->zOffset + other->boxHeight)
                {
                    hit = 1;
                    break;
                }
            }
        }
    }

    /* the body hit a wall, the ground, a bro or a rock, or it is gone: it stops */
    if ((!body->active && !body->visible) || (body->tileSides || body->tileContact) || body->disabled ||
        body->touchedBro || body->prev.objSides != 0 || hit != 0)
    {
        /* the Chuck Guy may act again; the body disappears */
        enemy->allowsActions = 1;
        body->set_visible(0);
        body->set_active(0);
        ai->waitTimer = *(params->wait + ai->index);

        /* it waits, strolls, then wanders again */
        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        steps->next = chuck_guy_start_wander;
    }
}
