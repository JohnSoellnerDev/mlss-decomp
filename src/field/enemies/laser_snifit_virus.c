/* The Laser Snifit and the Viruses on the map. */

#include "global.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/laser_snifit_virus.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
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

/* ==========================================================================
 * The Laser Snifit
 * ========================================================================== */

/* Wanders and looks for the active bro every lookInterval frames. */
void laser_snifit_wander(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *bodyAi = &enemy->u.enemy.body->ai;
    struct EnemySteps *steps;

    steps = &enemy->ai.steps;
    steps->now(room, enemy, steps);
    steps = &bodyAi->steps;

    if (steps->now != NULL)
        steps->now(room, enemy, steps);
    if (enemy->ai.timer == 0)
    {
        u8 broIndex;

        if (room_find_able_bro(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            const struct HuntParams *params = enemy->ai.rec;
            struct FieldObj *bro = room_entry(room, broIndex);

            /* hit box bytes: x0, y0, z above, x1, y1, z below */
            ENEMY_BOX_TO_PIXELS(box, params->sight);
            if (TOUCHES_BOX(box, enemy, bro))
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
void laser_snifit_face_bro(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *bodyAi = &enemy->u.enemy.body->ai;
    struct FieldObj *bro;
    s32 dir;
    struct EnemySteps *steps;

    FACE_ABLE_BRO(room, enemy, bro, broIndex, dir);
    steps = &ai->steps;
    steps->now(room, enemy, steps);

    if (bodyAi->steps.now != NULL)
        bodyAi->steps.now(room, enemy, &bodyAi->steps);

    if (ai->ready)
    {
        s16 box[BOX_SIZE];
        const s8 *edge = &((const struct HuntParams *)ai->rec)->attack.left;

        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, bro))
        {
            ai->state = laser_snifit_line_up;
            steps->now = laser_snifit_start_align;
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
void laser_snifit_line_up(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *bodyAi = &enemy->u.enemy.body->ai;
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
        if (enemy->moveDestX == enemy->posX && enemy->moveDestY == enemy->posY &&
            !enemy->u.enemy.body->active)
        {
            obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + LASER_SNIFIT_ANIM_CHARGE, 0);
            obj_set_anim_speed(enemy, ANIM_SPEED(1));
            ai->state = laser_snifit_charge;
            ai->nextState = laser_snifit_shoot;
        }
        else if ((enemy->moved & OBJ_MOVED_XY) == 0)
        {
            const struct HuntParams *params;

            enemy->state = OBJ_STATE_TURN_WALK;
            params = ai->rec;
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
        const s8 *edge = &((const struct HuntParams *)ai->rec)->attack.left;

        FIND_ABLE_BRO(room, bro, broIndex);
        ENEMY_EDGES_TO_PIXELS(sightBox, edge);
        if (!TOUCHES_BOX(sightBox, enemy, bro))
            ai->state = laser_snifit_enter_face_bro;
    }
}

/* Charges up: the animation runs six times, then the laser appears at its mouth. */
void laser_snifit_charge(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;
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
    if (ai->timer < 6 && enemy->sprite->flags.animDone && ++ai->timer == 6)
    {
        obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + LASER_SNIFIT_ANIM_SHOOT, 0);
        ai->timer++;
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (ai->timer < 8)
        return;

    ai->timer = 0;
    broIndex = RANDOM(4);
    speed = *(((const struct HuntParams *)ai->rec)->throwSpeed + broIndex);
    enemy->allowsActions = 0;
    dir = OBJ_ANIM_DIR(enemy);
    facing = dir;

    obj_set_dir_anim(body, (facing & 1) + LASER_SNIFIT_ANIM_LASER, 0);
    obj_set_anim_speed(body, 12);
    obj_set_move_speed(body, speed);
    obj_set_active(body, 1);
    obj_set_visible(body, 1);

    body->state = OBJ_STATE_PLAY;
    body->blockedByOpenTop = 0;
    body->stoppedByTiles = 0;
    body->airborne = 0;
    body->followsFloor = 0;
    body->shadowKind = SHADOW_NONE;
    body->sprite->flags.mode = ANIM_HOLD_LAST;
    body->sprite->flags.hold = 1;

    x = enemy->posX;
    y = enemy->posY;
    z = OBJ_Z(enemy) + PIXELS(4);

    switch (dir)
    {
    case DIR4_UP:
        y -= PIXELS(1);
        break;

    case DIR4_RIGHT:
        x += PIXELS(8);
        y += PIXELS(1);
        break;

    case DIR4_DOWN:
        y += PIXELS(3);
        break;

    default:
        x -= PIXELS(8);
        y += PIXELS(1);
        break;
    }

    obj_place(body, x, y, z, 1, 0);
    ai->state = ai->nextState;
    body->ai.steps.now = laser_snifit_fire;
}

/* Fires the laser straight ahead, as far as it gets; if it would start inside a wall it is put away. */
void laser_snifit_fire(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;
    s32 moveX;
    s32 moveY;

    room_entry_or_bro(room, ROOM_ACTIVE_BRO);

    if (!body->active)
    {
        steps->now = 0;
        return;
    }

    if (enemy_body_blocked(room, body, body->posX, body->posY, OBJ_Z(body), 1, NULL))
    {
        obj_set_visible(body, 0);
        obj_set_active(body, 0);
        enemy->state = OBJ_STATE_TURN_WALK;
        enemy->ai.state = laser_snifit_enter_wander;
        steps->now = 0;
        return;
    }

    /* a move relative to the body, out to the edge of the coordinate range */
    switch (OBJ_ANIM_DIR(enemy))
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

/* ==========================================================================
 * The Virus
 * ========================================================================== */

/* The animations of a virus: each has one picture for its back, one for the side and one for the front */
enum VirusAnim
{
    VIRUS_ANIM_LAND = 3,
    VIRUS_ANIM_MOVE,
    VIRUS_ANIM_CROUCH
};

#define VIRUS_SHOW(enemy, animation)                 \
    {                                                \
        s32 side = UDIV((enemy)->dir, 2);            \
                                                     \
        switch (side)                                \
        {                                            \
        case DIR4_UP:                                \
            (enemy)->sprite->anim = (animation);     \
            break;                                   \
        case DIR4_LEFT:                              \
            (enemy)->sprite->oam.flipX = 1;          \
            /* fall through */                       \
        case DIR4_RIGHT:                             \
            (enemy)->sprite->anim = (animation) + 3; \
            break;                                   \
        case DIR4_DOWN:                              \
            (enemy)->sprite->anim = (animation) + 6; \
            break;                                   \
        }                                            \
    }

/* Starts a wandering move near the bro: along one axis, diagonally, or either (VirusParams.mode). */
void virus_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 distance = RANDOM_OF(wander->length, 2);
    u16 speed = wander->speed[RANDOM(4)];
    struct FieldObj *bro = enemy_target_bro(room);
    const struct VirusParams *params = ai->rec;
    s32 mode = params->mode;

    switch (mode)
    {
    case 0:
        enemy_wander_to(room, enemy, bro, distance, speed, wander->stepXChance, wander->stepYChance,
                        BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        break;

    case 1:
    {
        u8 straight = RANDOM(100) & mode;

        if (straight != 0)
        {
            if (enemy_wander_to(room, enemy, bro, distance, speed, wander->stepXChance, wander->stepYChance,
                                BOX_IN_SENSOR | BOX_U16, SENSOR_HOME) == -1)
            {
                enemy_wander_to(room, enemy, bro, (u16)DIV(distance, 2), speed, wander->stepXChance,
                                wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            }
        }
        else if (enemy_wander_to_diagonal(room, enemy, bro, distance, speed, wander->stepXChance,
                                          wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME) == -1)
        {
            enemy_wander_to_diagonal(room, enemy, bro, DIV(distance, 2), speed, wander->stepXChance,
                                     wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        }
    }
    break;

    default:
        enemy_wander_to_diagonal(room, enemy, bro, distance, speed, wander->stepXChance, wander->stepYChance,
                                 BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        break;
    }

    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    steps->now = virus_wander;
}

/* Wanders and looks for a bro every lookInterval frames. */
void virus_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct VirusParams *params = enemy->ai.rec;
    s32 unused[4];

    if (!enemy_move_step_3(enemy))
    {
        ENEMY_WAIT(&enemy->ai, steps, RANDOM_OF(ai->params.wander.wait, 4), virus_start_wander);
    }

    if (enemy->ai.timer == 0)
    {
        if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct VirusParams, sight),
                                BOX_HIT_EITHER))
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
void virus_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct VirusParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    enemy->ai.waitTimer = OF_MOOD(params->noticeTime, &enemy->ai);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->anim = VIRUS_ANIM_MOVE;
    obj_reload_anim(enemy);
    enemy->sprite->animSpeed = ANIM_SPEED(1);
    steps->now = virus_follow;
}

/* Drifts after the active bro until noticeTime is over, then gets ready to leap. */
void virus_follow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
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

        if (!room_find_able_bro(room, &broIndex))
        {
            steps->now = virus_start_wander;
            return;
        }

        bro = room_entry(room, broIndex);
        dx = bro->posX - enemy->posX;
        dy = bro->posY - enemy->posY;
        dx = DIV(dx, 16);
        dy = DIV(dy, 16);
        distance = DIV(SQRT(dx * dx + dy * dy), 16);
        enemy->speedX = DIV(dx << 4, distance) / 2;
        enemy->speedY = DIV(dy << 4, distance) / 2;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;

        enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);

        prevAnim = enemy->sprite->anim;
        enemy->sprite->oam.flipX = 0;
        VIRUS_SHOW(enemy, VIRUS_ANIM_MOVE);
        if (prevAnim != enemy->sprite->anim)
            obj_reload_anim(enemy);
    }
    else
    {
        steps->now = virus_start_ready;
    }
}

/* Stops and starts to crouch. */
void virus_start_ready(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;
    VIRUS_SHOW(enemy, VIRUS_ANIM_MOVE);
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    obj_reload_anim(enemy);
    steps->now = virus_ready;
}

/* Turns to the bro for the leap and waits for both animations. */
void virus_ready(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    if (!virus_sees_bro(room, enemy))
    {
        steps->now = virus_start_wander;
        return;
    }

    if (!room_find_able_bro(room, &broIndex))
    {
        steps->now = virus_start_wander;
        return;
    }

    if (!enemy->sprite->flags.animDone)
        return;
    if (enemy->sprite->anim == VIRUS_ANIM_CROUCH || enemy->sprite->anim == VIRUS_ANIM_CROUCH + 3 ||
        enemy->sprite->anim == VIRUS_ANIM_CROUCH + 6)
    {
        steps->now = virus_start_leap;
        enemy->state = OBJ_STATE_STILL;
        return;
    }

    bro = room_entry(room, broIndex);
    enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy->sprite->oam.flipX = 0;
    VIRUS_SHOW(enemy, VIRUS_ANIM_CROUCH);
    obj_reload_anim(enemy);

    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
}

/* Leaps at where the bro will be in 6 frames; the starting point is kept as the home to come back to. */
void virus_start_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct VirusParams *params = enemy->ai.rec;
    u8 height;
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed = OF_MOOD(params->leapSpeed, ai);

    /* the member's position 6 frames ahead */
    enemy_start_move(enemy, bro->posX + bro->speedX * 6, bro->posY + bro->speedY * 6, speed, MOVE_ABSOLUTE);
    height = OF_MOOD(params->leapHeight, ai);
    enemy_start_leap_z(enemy, OBJ_Z(enemy) + PIXELS(height), speed, 0, 0);
    enemy->state = OBJ_STATE_STILL;

    /* heading 0-255, rounded; NO_HEADING when it doesn't move */
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    enemy->hasShadow = 1;
    steps->now = virus_leap;
}

/* Has landed: waits 20 frames. */
void virus_land(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    enemy->sprite->oam.flipX = 0; /* not mirrored */
    VIRUS_SHOW(enemy, VIRUS_ANIM_LAND);
    ENEMY_SHOW_ANIM(enemy, enemy->sprite->anim, -1);
    ai->waitTimer = 20;
    steps->now = virus_landed_wait;
}

/* Goes back to where the leap started if that has taken it out of its home, else waits and wanders on. */
void virus_landed_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct VirusParams *params = enemy->ai.rec;
    s16 box[BOX_SIZE];

    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        obj_set_dir_anim(enemy, UDIV(enemy->dir, 2), 0);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        enemy->ai.waitTimer = *(params->homeWait + enemy_mood(enemy));

        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_wait;
            steps->afterWait = virus_start_wander;
        }
        else
        {
            u16 speed = *(params->homeSpeed + enemy_mood(enemy));

            enemy->sprite->animSpeed = *(params->homeAnimSpeed + enemy_mood(enemy));
            enemy->state = OBJ_STATE_TURN_WALK;
            virus_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->posZ, speed, MOVE_ABSOLUTE,
                             steps, enemy_wait);
            steps->afterWait = virus_start_wander;
        }
    }
}

/* Whether the bro is on a side that the enemy looks to. One that is not oneSided looks everywhere. */
bool virus_sees_bro(struct Room *room, struct FieldObj *enemy)
{
    const struct VirusSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u8 sides;

    if (sensor->oneSided == 0)
        return true;

    bro = enemy_target_bro(room);
    sides = sensor->sides;
    if (((sides ^ 1) & 1) != 0 && bro->posY - enemy->posY <= 0)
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

/* Starts a move through the air; `next` follows on it. */
void virus_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 speed, BoolArg relative,
                      struct EnemySteps *steps, EnemyStep next)
{
    struct FieldObjAi *ai = &enemy->ai;

    enemy_start_move_xyz(enemy, x, y, z, speed, relative);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    steps->now = virus_move;
    ai->steps.next = next;
}

/* Leaps until it is on the ground again. */
void virus_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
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

/* Behaviour 29: a virus. */
void virus_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = virus_start_wander;
}

/* ==========================================================================
 * The Laser Snifit
 * ========================================================================== */

/* Flies the laser until it hits something or is off the screen. */
void laser_snifit_fly_laser(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;

    if (!body->active)
    {
        steps->now = NULL;
        return;
    }

    if (body->sprite->flags.hold)
        body->state = OBJ_STATE_STILL;

    if ((body->disabled | body->tileSides) != 0)
    {
        enemy->allowsActions = 1;
        obj_set_visible(body, 0);
        obj_set_active(body, 0);
        steps->now = NULL;
        return;
    }

    enemy_accel_move_step(body);
}

/* Runs the laser until the animation of the shot is over; then it wanders on. */
void laser_snifit_shoot(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->u.enemy.body->ai.steps;

    if (steps->now != NULL)
        steps->now(room, enemy, steps);
    if (enemy->sprite->flags.animDone)
    {
        enemy->state = OBJ_STATE_TURN_WALK;
        enemy->ai.state = laser_snifit_enter_wander;
    }
}

void laser_snifit_enter_face_bro(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = laser_snifit_face_bro;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->ai.state(room, enemy);
}

void laser_snifit_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = laser_snifit_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    enemy->ai.state(room, enemy);
}

/* Behaviour 28: a Laser Snifit; its body is the laser. */
void laser_snifit_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy->moveStopsAtObjs = 1;
    enemy->u.enemy.body->ai.steps.now = NULL;
    enemy->u.enemy.hidesBodyForBattle = 1;
    laser_snifit_enter_wander(room, enemy);
}

/* ==========================================================================
 * The Virus
 * ========================================================================== */

/* Runs the move of virus_start_move. */
void virus_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_xyz(enemy))
        steps->now = enemy->ai.steps.next;
}
