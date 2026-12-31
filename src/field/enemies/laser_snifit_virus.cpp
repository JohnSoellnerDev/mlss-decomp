/* The Laser Snifit and the Viruses on the map. */

#include "global.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/laser_snifit_virus.h"
#include "field/enemies/troopea_and_others.h"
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

struct Room;
struct FieldObj;

enum LaserSnifitAnim /* one for each side */
{
    LASER_SNIFIT_ANIM_WALK = 0,
    LASER_SNIFIT_ANIM_CHARGE = 4,
    LASER_SNIFIT_ANIM_SHOOT = 8,
    LASER_SNIFIT_ANIM_LASER = 12 /* a ring: one that flies up or down, one to a side */
};

/* The animations of a virus: each has one picture for its back, one for the side and one for the front */
enum VirusAnim
{
    VIRUS_ANIM_LAND = 3,
    VIRUS_ANIM_MOVE,
    VIRUS_ANIM_CROUCH
};

static void laser_snifit_face_bro(struct Room *room, struct Enemy *enemy);
static void laser_snifit_line_up(struct Room *room, struct Enemy *enemy);
static void laser_snifit_charge(struct Room *room, struct Enemy *enemy);
static void laser_snifit_fire(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void laser_snifit_enter_wander(struct Room *room, struct Enemy *enemy);
static void laser_snifit_enter_face_bro(struct Room *room, struct Enemy *enemy);
static void laser_snifit_shoot(struct Room *room, struct Enemy *enemy);
static void laser_snifit_fly_laser(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_notice(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_follow(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_start_ready(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_ready(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_start_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_land(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_landed_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void virus_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 speed, bool relative,
                             struct EnemySteps *steps, EnemyStep next);
static void virus_move(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static bool virus_sees_bro(struct Room *room, struct Enemy *enemy);

/* Wanders and looks for the active bro every lookInterval frames. */
static void laser_snifit_wander(struct Room *room, struct Enemy *enemy)
{
    struct FieldObjAi *bodyAi = &enemy->body->ai;
    struct EnemySteps *steps;

    steps = &enemy->ai.steps;
    steps->now(room, enemy, steps);
    steps = &bodyAi->steps;

    if (steps->now != NULL)
        steps->now(room, enemy, steps);
    if (enemy->ai.timer == 0)
    {
        u8 broIndex;

        if (room->find_able_bro(&broIndex))
        {
            s16 box[BOX_SIZE];
            const struct HuntParams *params = enemy->ai.tables[AI_PARAMS];
            struct FieldObj *bro = *(room->entries + broIndex);

            /* hit box bytes: x0, y0, z above, x1, y1, z below */

            box[BOX_LEFT] = params->sight.left * 16;
            box[BOX_AHEAD] = params->sight.ahead * 16;
            box[BOX_ABOVE] = params->sight.above * 16;
            box[BOX_RIGHT] = params->sight.right * 16;
            box[BOX_BEHIND] = params->sight.behind * 16;
            box[BOX_BELOW] = params->sight.below * 16;

            if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
            {
                enemy->ai.state = laser_snifit_enter_face_bro;
                enemy->ai.nextState = laser_snifit_face_bro;
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Has seen a bro: keeps facing them. Once ready it lines up with them if they are close enough (attack),
 * else it wanders on. */
static void laser_snifit_face_bro(struct Room *room, struct Enemy *enemy)
{
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *bodyAi = &enemy->body->ai;
    struct FieldObj *bro;
    u16 dir;

    if (!room->find_able_bro(&broIndex))
        broIndex = room->leader;
    bro = *(room->entries + broIndex);

    dir = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
              ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
              : -1;
    if (dir != enemy->dir)
        enemy->set_dir(dir);

    ai->steps.now(room, enemy, &ai->steps);

    if (bodyAi->steps.now != NULL)
        bodyAi->steps.now(room, enemy, &bodyAi->steps);

    if (ai->ready)
    {
        s16 box[BOX_SIZE];
        const struct HuntParams *params = ai->tables[AI_PARAMS];
        const s8 *edge = &params->attack.left;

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

        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            ai->state = laser_snifit_line_up;
            ai->steps.now = laser_snifit_start_align;
            ai->steps.next = laser_snifit_start_align;
        }
        else
        {
            enemy->state = OBJ_STATE_TURN_WALK;
            ai->state = laser_snifit_enter_wander;
        }
    }
}

/* Walks until it is level with the bro. If it is, it shoots; if it was stopped it goes back to facing the
 * bro or wanders on. */
static void laser_snifit_line_up(struct Room *room, struct Enemy *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *bodyAi = &enemy->body->ai;
    s16 areaBox[BOX_SIZE];

    enemy_load_box(areaBox, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    if (obj_is_in_area(areaBox, enemy, BOX_ANY_HEIGHT, 0))
        enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    else
        enemy->ai.ready = 1;

    if (bodyAi->steps.now != NULL)
        bodyAi->steps.now(room, enemy, &bodyAi->steps);

    if (ai->ready)
    {
        /* out of range: settle at home, or wait / go idle */
        if (enemy->moveDestX == enemy->posX && enemy->moveDestY == enemy->posY && !enemy->body->active)
        {
            enemy->set_dir_anim(
                gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + LASER_SNIFIT_ANIM_CHARGE, 0);
            enemy->set_anim_speed(16);
            ai->state = laser_snifit_charge;
            ai->nextState = laser_snifit_shoot;
        }
        else if ((enemy->moved & OBJ_MOVED_XY) == 0)
        {
            const struct HuntParams *params;

            enemy->state = OBJ_STATE_TURN_WALK;
            params = ai->tables[AI_PARAMS];
            ai->waitTimer = params->lookInterval;

            if (params->lookInterval != 0)
            {
                ai->state = enemy_run_until_ready;
                ai->steps.now = enemy_wait;
                ai->nextState = laser_snifit_enter_wander;
            }
            else
            {
                ai->state = laser_snifit_enter_wander;
            }
        }
        else
        {
            ai->state = laser_snifit_enter_face_bro;
        }

        ai->state(room, enemy);
    }
    else
    {
        /* in range: lose interest once the active bro leaves the sight box */
        s16 sightBox[BOX_SIZE];
        u8 broIndex;
        struct FieldObj *bro;
        const struct HuntParams *params = ai->tables[AI_PARAMS];
        const s8 *edge = &params->attack.left;

        if (!room->find_able_bro(&broIndex))
            broIndex = room->leader;
        bro = *(room->entries + broIndex);

        sightBox[BOX_LEFT] = *edge * 16;
        edge++;
        sightBox[BOX_AHEAD] = *edge * 16;
        edge++;
        sightBox[BOX_ABOVE] = *edge * 16;
        edge++;
        sightBox[BOX_RIGHT] = *edge * 16;
        edge++;
        sightBox[BOX_BEHIND] = *edge * 16;
        edge++;
        sightBox[BOX_BELOW] = *edge * 16;

        if (!obj_sees(sightBox, enemy, bro, sightBox[BOX_ABOVE], sightBox[BOX_BELOW]))
            ai->state = laser_snifit_enter_face_bro;
    }
}

/* Charges up: the animation runs six times, then the laser appears at its mouth. */
static void laser_snifit_charge(struct Room *room, struct Enemy *enemy)
{
    struct FieldObj *body = enemy->body;
    struct FieldObjAi *ai = &enemy->ai;
    u16 broIndex;
    u16 speed;
    s32 dir;
    s32 x;
    s32 y;
    s32 z;
    u8 facing;

    if (enemy->ai.timer == 7 && enemy->sprite->animTime > 224)
        enemy->ai.timer++;
    if (ai->timer < 6 && enemy->sprite->animDone && ++ai->timer == 6)
    {
        enemy->set_dir_anim(gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + LASER_SNIFIT_ANIM_SHOOT,
                            0);
        ai->timer++;
        enemy->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (ai->timer < 8)
        return;

    ai->timer = 0;
    broIndex = rand_below(4, mt19937_next());
    speed = *(((const struct HuntParams *)ai->tables[AI_PARAMS])->throwSpeed + broIndex);
    enemy->allowsActions = 0;
    dir = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8];
    facing = dir;

    body->set_dir_anim((facing & 1) + LASER_SNIFIT_ANIM_LASER, 0);
    body->set_anim_speed(12);
    body->set_move_speed(speed);
    body->set_active(1);
    body->set_visible(1);

    body->state = OBJ_STATE_PLAY;
    body->blockedByOpenTop = 0;
    body->stoppedByTiles = 0;
    body->airborne = 0;
    body->followsFloor = 0;
    body->shadowKind = SHADOW_NONE;
    body->sprite->endMode = ANIM_HOLD_LAST;
    body->sprite->hold = 1;

    x = enemy->posX;
    y = enemy->posY;
    z = enemy->posZ + enemy->zOffset + 4 * ONE_PIXEL;

    switch (dir)
    {
    case DIR4_UP:
        y -= ONE_PIXEL;
        break;

    case DIR4_RIGHT:
        x += 8 * ONE_PIXEL;
        y += ONE_PIXEL;
        break;

    case DIR4_DOWN:
        y += 3 * ONE_PIXEL;
        break;

    default:
        x -= 8 * ONE_PIXEL;
        y += ONE_PIXEL;
        break;
    }

    body->place(x, y, z, 1, 0);
    ai->state = ai->nextState;
    body->ai.steps.now = laser_snifit_fire;
}

/* Fires the laser straight ahead, as far as it gets; if it would start inside a wall it is put away. */
static void laser_snifit_fire(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->body;
    s32 moveX;
    s32 moveY;

    room->entry_or_bro(ROOM_ACTIVE_BRO);

    if (!body->active)
    {
        steps->now = 0;
        return;
    }

    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL))
    {
        body->set_visible(0);
        body->set_active(0);
        enemy->state = OBJ_STATE_TURN_WALK;
        enemy->ai.state = laser_snifit_enter_wander;
        steps->now = 0;
        return;
    }

    /* a move relative to the body, out to the edge of the coordinate range */
    switch (gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8])
    {
    case DIR4_UP:
        moveX = 0;
        moveY = S32_MIN;
        break;

    case DIR4_RIGHT:
        moveX = 0x03FFFFFF;
        moveY = 0;
        break;

    case DIR4_DOWN:
        moveX = 0;
        moveY = 0x03FFFFFF;
        break;

    case DIR4_LEFT:
        moveX = S32_MIN;
        moveY = 0;
        break;
    }

    body->stoppedByTiles = 1;
    enemy_start_accel_move(body, MOVE_RELATIVE, moveX, moveY);
    enemy_accel_move_step(body);
    steps->now = laser_snifit_fly_laser;
}

/* Behaviour 28: a Laser Snifit; its body is the laser. */
void laser_snifit_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->body->allowsActions = 0;
    enemy->moveStopsAtObjs = 1;
    enemy->body->ai.steps.now = NULL;
    enemy->hidesBodyForBattle = 1;
    laser_snifit_enter_wander(room, enemy);
}

static void laser_snifit_enter_wander(struct Room *room, struct Enemy *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, HUNT_LOOK_INTERVAL);
    enemy->ai.state = laser_snifit_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    enemy->ai.state(room, enemy);
}

static void laser_snifit_enter_face_bro(struct Room *room, struct Enemy *enemy)
{
    enemy_load_wander(enemy, HUNT_CHASE);
    enemy->ai.state = laser_snifit_face_bro;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->ai.state(room, enemy);
}

/* Runs the laser until the animation of the shot is over; then it wanders on. */
static void laser_snifit_shoot(struct Room *room, struct Enemy *enemy)
{
    struct EnemySteps *steps = &enemy->body->ai.steps;

    if (steps->now != NULL)
        steps->now(room, enemy, steps);
    if (enemy->sprite->animDone)
    {
        enemy->state = OBJ_STATE_TURN_WALK;
        enemy->ai.state = laser_snifit_enter_wander;
    }
}

/* Flies the laser until it hits something or is off the screen. */
static void laser_snifit_fly_laser(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->body;

    if (!body->active)
    {
        steps->now = NULL;
        return;
    }

    if (body->sprite->hold)
        body->state = OBJ_STATE_STILL;

    if ((body->disabled | body->tileSides) != 0)
    {
        enemy->allowsActions = 1;
        body->set_visible(0);
        body->set_active(0);
        steps->now = NULL;
        return;
    }

    enemy_accel_move_step(body);
}

/* Starts a wandering move near the bro: along one axis, diagonally, or either (VirusParams.mode). */
static void virus_start_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 distance = *(wander->length + rand_below(2, mt19937_next()));
    u16 speed = wander->speed[rand_below(4, mt19937_next())];
    struct FieldObj *bro = room->target_bro();
    const struct VirusParams *params = ai->tables[AI_PARAMS];
    s32 mode = params->mode;

    switch (mode)
    {
    case 0:
        enemy_wander_to(room, enemy, bro, distance, speed, wander->stepChance[0], wander->stepChance[1],
                        BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        break;

    case 1:
    {
        u8 straight = rand_below(100, mt19937_next()) & mode;

        if (straight != 0)
        {
            if (enemy_wander_to(room, enemy, bro, distance, speed, wander->stepChance[0],
                                wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME) == -1)
            {
                enemy_wander_to(room, enemy, bro, DIV(distance, 2), speed, wander->stepChance[0],
                                wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            }
        }
        else if (enemy_wander_to_diagonal(room, enemy, bro, distance, speed, wander->stepChance[0],
                                          wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME) == -1)
        {
            enemy_wander_to_diagonal(room, enemy, bro, DIV(distance, 2), speed, wander->stepChance[0],
                                     wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        }
    }
    break;

    default:
        enemy_wander_to_diagonal(room, enemy, bro, distance, speed, wander->stepChance[0],
                                 wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        break;
    }

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    steps->now = virus_wander;
}

/* Wanders and looks for a bro every lookInterval frames. */
static void virus_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct VirusParams *params = enemy->ai.tables[AI_PARAMS];
    s32 unused[4];

    if (!enemy_move_step_3(enemy))
    {
        enemy->ai.waitTimer = *(ai->params.wander.wait + rand_below(4, mt19937_next()));
        steps->now = enemy_wait;
        steps->afterWait = virus_start_wander;
    }

    if (enemy->ai.timer == 0)
    {
        if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, VIRUS_SIGHT, BOX_HIT_EITHER))
        {
            if (!virus_sees_bro(room, enemy))
                return;
            steps->now = virus_notice;
        }

        enemy->ai.timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Has seen a bro: picks a mood and drifts after them for noticeTime frames. */
static void virus_notice(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct VirusParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->ai.waitTimer = *(params->noticeTime + enemy->ai.index);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->anim = VIRUS_ANIM_MOVE;
    enemy->reload_anim();
    enemy->sprite->animSpeed = 16;
    steps->now = virus_follow;
}

/* Drifts after the active bro until noticeTime is over, then gets ready to leap. */
static void virus_follow(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 distance;
    u8 prevAnim;

    if (!virus_sees_bro(room, enemy))
    {
        steps->now = virus_start_wander;
        return;
    }

    if (enemy->ai.waitTimer != 0)
    {
        enemy->ai.waitTimer--;

        if (!room->find_able_bro(&broIndex))
        {
            steps->now = virus_start_wander;
            return;
        }

        bro = *(room->entries + broIndex);
        dx = bro->posX - enemy->posX;
        dy = bro->posY - enemy->posY;
        dx = DIV(dx, 16);
        dy = DIV(dy, 16);
        distance = DIV(gSqrt(dx * dx + dy * dy), 16);
        enemy->speedX = DIV(dx << 4, distance) / 2;
        enemy->speedY = DIV(dy << 4, distance) / 2;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;

        enemy->dir =
            ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                : -1;
        enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                             ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                             : NO_HEADING;

        prevAnim = enemy->sprite->anim;
        enemy->sprite->flipX = 0;

        s32 side = DIV(enemy->dir, 2);

        switch (side)
        {
        case DIR4_UP:
            enemy->sprite->anim = VIRUS_ANIM_MOVE;
            break;
        case DIR4_LEFT:
            enemy->sprite->flipX = 1;
            /* fall through */
        case DIR4_RIGHT:
            enemy->sprite->anim = VIRUS_ANIM_MOVE + 3;
            break;
        case DIR4_DOWN:
            enemy->sprite->anim = VIRUS_ANIM_MOVE + 6;
            break;
        }

        if (prevAnim != enemy->sprite->anim)
            enemy->reload_anim();
    }
    else
    {
        steps->now = virus_start_ready;
    }
}

/* Stops and starts to crouch. */
static void virus_start_ready(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;

    s32 side = DIV(enemy->dir, 2);

    switch (side)
    {
    case DIR4_UP:
        enemy->sprite->anim = VIRUS_ANIM_MOVE;
        break;
    case DIR4_LEFT:
        enemy->sprite->flipX = 1;
        /* fall through */
    case DIR4_RIGHT:
        enemy->sprite->anim = VIRUS_ANIM_MOVE + 3;
        break;
    case DIR4_DOWN:
        enemy->sprite->anim = VIRUS_ANIM_MOVE + 6;
        break;
    }

    enemy->sprite->endMode = ANIM_HOLD_LAST;
    enemy->reload_anim();
    steps->now = virus_ready;
}

/* Turns to the bro for the leap and waits for both animations. */
static void virus_ready(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    if (!virus_sees_bro(room, enemy))
    {
        steps->now = virus_start_wander;
        return;
    }

    if (!room->find_able_bro(&broIndex))
    {
        steps->now = virus_start_wander;
        return;
    }

    if (!enemy->sprite->animDone)
        return;
    if (enemy->sprite->anim == VIRUS_ANIM_CROUCH || enemy->sprite->anim == VIRUS_ANIM_CROUCH + 3 ||
        enemy->sprite->anim == VIRUS_ANIM_CROUCH + 6)
    {
        steps->now = virus_start_leap;
        enemy->state = OBJ_STATE_STILL;
        return;
    }

    bro = *(room->entries + broIndex);
    enemy->dir = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                     ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                     : -1;
    enemy->sprite->flipX = 0;

    s32 side = DIV(enemy->dir, 2);

    switch (side)
    {
    case DIR4_UP:
        enemy->sprite->anim = VIRUS_ANIM_CROUCH;
        break;
    case DIR4_LEFT:
        enemy->sprite->flipX = 1;
        /* fall through */
    case DIR4_RIGHT:
        enemy->sprite->anim = VIRUS_ANIM_CROUCH + 3;
        break;
    case DIR4_DOWN:
        enemy->sprite->anim = VIRUS_ANIM_CROUCH + 6;
        break;
    }

    enemy->reload_anim();

    enemy->sprite->endMode = ANIM_HOLD_LAST;
}

/* Leaps at where the bro will be in 6 frames; the starting point is kept as the home to come back to. */
static void virus_start_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct VirusParams *params = enemy->ai.tables[AI_PARAMS];
    u8 height;
    struct FieldObj *bro = room->target_bro();
    u16 speed = *(params->leapSpeed + ai->index);

    /* the member's position 6 frames ahead */
    enemy_start_move(enemy, bro->posX + bro->speedX * 6, bro->posY + bro->speedY * 6, speed, MOVE_ABSOLUTE);
    height = *(params->leapHeight + ai->index);
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + height * ONE_PIXEL, speed, 0, 0);
    enemy->state = OBJ_STATE_STILL;

    /* heading 0-255, rounded; NO_HEADING when it doesn't move */
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    enemy->hasShadow = 1;
    steps->now = virus_leap;
}

/* Behaviour 29: a virus. */
void virus_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = virus_start_wander;
}

/* Leaps until it is on the ground again. */
static void virus_leap(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    s32 unused[4];

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;

    if (!enemy_leap_z_step(enemy))
    {
        enemy->hasShadow = 0;
        steps->now = virus_land;
    }
}

/* Has landed: waits 20 frames. */
static void virus_land(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    enemy->sprite->flipX = 0; /* not mirrored */

    s32 side = DIV(enemy->dir, 2);

    switch (side)
    {
    case DIR4_UP:
        enemy->sprite->anim = VIRUS_ANIM_LAND;
        break;
    case DIR4_LEFT:
        enemy->sprite->flipX = 1;
        /* fall through */
    case DIR4_RIGHT:
        enemy->sprite->anim = VIRUS_ANIM_LAND + 3;
        break;
    case DIR4_DOWN:
        enemy->sprite->anim = VIRUS_ANIM_LAND + 6;
        break;
    }

    sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);

    ai->waitTimer = 20;
    steps->now = virus_landed_wait;
}

/* Goes back to where the leap started if that has taken it out of its home, else waits and wanders on. */
static void virus_landed_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct VirusParams *params = enemy->ai.tables[AI_PARAMS];
    s16 box[BOX_SIZE];

    enemy->ai.waitTimer--;
    if (enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        enemy->ai.waitTimer = *(params->homeWait + enemy->ai.index);

        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_wait;
            steps->afterWait = virus_start_wander;
        }
        else
        {
            u16 speed = *(params->homeSpeed + enemy->ai.index);

            enemy->sprite->animSpeed = *(params->homeAnimSpeed + enemy->ai.index);
            enemy->state = OBJ_STATE_TURN_WALK;
            virus_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->posZ, speed, MOVE_ABSOLUTE,
                             steps, enemy_wait);
            steps->afterWait = virus_start_wander;
        }
    }
}

/* Starts a move through the air; `next` follows on it. */
static void virus_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 speed, bool relative,
                             struct EnemySteps *steps, EnemyStep next)
{
    struct FieldObjAi *ai = &enemy->ai;

    enemy_start_move_xyz(enemy, x, y, z, speed, relative);
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    steps->now = virus_move;
    ai->steps.next = next;
}

/* Runs the move of virus_start_move. */
static void virus_move(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_xyz(enemy))
        steps->now = enemy->ai.steps.next;
}

/* Whether the bro is on a side that the enemy looks to. One that is not oneSided looks everywhere. */
static bool virus_sees_bro(struct Room *room, struct Enemy *enemy)
{
    const struct VirusSensor *sensor = enemy->ai.tables[AI_SENSOR];
    struct FieldObj *bro;
    u8 sides;

    if (sensor->oneSided == 0)
        return true;

    bro = room->target_bro();
    sides = sensor->sides;
    if (!(sides & 1) && bro->posY - enemy->posY <= 0)
        return false;
    if ((sides & 2) == 0 && bro->posX - enemy->posX >= 0)
        return false;
    if ((sides & 4) == 0 && bro->posY - enemy->posY >= 0)
        return false;
    if (sides & 8)
        return true;
    if (bro->posX - enemy->posX > 0)
        return true;
    return false;
}
