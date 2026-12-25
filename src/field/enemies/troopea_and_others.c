/* The Troopea, Paratroopea, Sharpea, Lakipea, Parabeanie, Tanoomba and Bob-omb on the map. */

#include "global.h"
#include "enemy/enemy_hover.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_floor.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_sprites.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/ram_routines.h"

/* The animations; the first ones are walking or flying, one for each side. */
enum TroopeaAnim
{
    TROOPEA_ANIM_HIDE = 3, /* in its shell */
    TROOPEA_ANIM_SPIN = 4,
    TROOPEA_ANIM_COME_OUT = 5
};

#define PARATROOPEA_ANIM_FALL 4 /* one for each side */
#define SHARPEA_ANIM_BALL     3
#define LAKIPEA_ANIM_THROW    4 /* one for each side */
#define PARABEANIE_ANIM_AIM   4 /* one for each side */
#define TANOOMBA_ANIM_WHIRL   3
#define BOB_OMB_ANIM_WALK     0
#define BOB_OMB_ANIM_LIT      4

/* The bits of FieldObjAi that each of them uses in its own way */
#define SHARPEA_RUSHES(ai)       ((ai)->bit4) /* it has risen and is on its way to the bro */
#define SHARPEA_IN_HOLE(ai)      ((ai)->bit5) /* the Lakipea takes it back */
#define PARABEANIE_DIVES(ai)     ((ai)->bit4)
#define TANOOMBA_DASHES_NEXT(ai) ((ai)->bit4) /* it whirls and dashes in turns */
#define BOB_OMB_IS_LIT(ai)       ((ai)->bit4)

struct Room;

/* ==========================================================================
 * The Troopea
 * ========================================================================== */

/* Starts a wandering move near the bro. */
void troopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;
    u16 dist;

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.mode = ANIM_LOOP;
    speed = RANDOM_OF(wander->speed, 4);
    dist = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, enemy_target_bro(room), dist, speed, wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = troopea_wander;
}

/* Wanders and looks for the active bro every lookInterval frames, in its sight and, if it has one, in its
 * zone. */
void troopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &ai->params.wander;
    const struct TroopeaParams *params = enemy->ai.rec;
    struct FieldObj *bro;

    if (enemy->ai.timer == 0)
    {
        if (troopea_sees_bro(room, enemy, &bro))
        {
            s16 box[BOX_SIZE];

            if (ENEMY_SENSOR(&enemy->ai, GuardSensor)->hasZone == 0)
            {
                steps->now = troopea_notice;
                return;
            }

            enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                steps->now = troopea_notice;
                return;
            }
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }

    if (!enemy_move_step_2(enemy))
    {
        ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), troopea_start_wander);
    }
}

/* Has seen a bro: picks one of the four moods and starts to go into its shell. */
void troopea_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct TroopeaParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    enemy->sprite->animSpeed = OF_MOOD(params->noticeAnimSpeed, &enemy->ai);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    ENEMY_SHOW_ANIM(enemy, TROOPEA_ANIM_HIDE, 0);
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    steps->now = troopea_notice_wait;
}

/* In its shell: waits noticeTime frames, then dashes. */
void troopea_ready_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct TroopeaParams *params = enemy->ai.rec;

    enemy->sprite->animSpeed = OF_MOOD(params->noticeAnimSpeed, &enemy->ai);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.mode = ANIM_LOOP;
    ENEMY_SHOW_ANIM(enemy, TROOPEA_ANIM_SPIN, 0);
    ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->noticeTime, &enemy->ai), troopea_start_dash);
}

/* Walks back to its home. */
void troopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TroopeaParams *params = enemy->ai.rec;
    u32 speed;

    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, ai);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.mode = ANIM_LOOP;
    obj_set_dir_anim(enemy, DIV(vector_dir8(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 2), 0);
    speed = OF_MOOD(params->homeSpeed, ai);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, MOVE_ABSOLUTE);
    steps->now = troopea_return;
}

/* ==========================================================================
 * The Paratroopea
 * ========================================================================== */

/* Behaviour 24: a Paratroopea or Scaratroopea. One with onGround starts sitting on the ground. */
void paratroopea_start(struct Room *room, struct FieldObj *enemy)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;
    const struct ParatroopeaSensor *sensor = enemy->ai.sensor;

    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);

    /* hover base: ground z plus the current height above it */
    enemy->pivotZ = OBJ_Z(enemy);
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->ai.timer = 0;

    if (sensor->onGround == 1)
    {
        enemy->ai.state = enemy_run;
        enemy->ai.steps.now = paratroopea_sit;
    }
    else
    {
        enemy->ai.state = paratroopea_run;
        enemy->ai.steps.now = paratroopea_start_wander;
    }
}

/* Runs the current step and lets the Paratroopea hover and bob, except while it strikes, falls or climbs. */
void paratroopea_run(struct Room *room, struct FieldObj *enemy)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;
    EnemyStep current;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    current = enemy->ai.steps.now;
    if (current != paratroopea_start_fall && current != paratroopea_fall &&
        current != paratroopea_start_rise && current != paratroopea_rise &&
        current != paratroopea_start_strike && current != paratroopea_strike &&
        current != paratroopea_start_climb && current != paratroopea_climb)
    {
        ENEMY_BOB(enemy, params->hover);
        ENEMY_KEEP_HEIGHT(enemy, params->hover);
    }
}

/* Starts a wandering move near the bro. */
void paratroopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;
    u16 dist;
    struct FieldObj *bro;

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.mode = ANIM_LOOP;
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);

    bro = enemy_target_bro(room);
    speed = RANDOM_OF(wander->speed, 4);
    dist = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, bro, dist, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = paratroopea_wander;
}

/* Wanders and looks for a bro every lookInterval frames; one in sight is attacked. */
void paratroopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct ParatroopeaParams *params = enemy->ai.rec;

    if (enemy->ai.timer == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            steps->now = paratroopea_start_rise;
            return;
        }

        enemy->ai.timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }

    if (enemy_move_step_4(enemy))
        return;
    ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), paratroopea_start_wander);
}

/* Rises for its attack, to one of four heights above the bro and turned to them. Where it began is kept for
 * the way back. */
void paratroopea_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = true;
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *params = enemy->ai.rec;
    s32 broZ;
    s32 enemyZ;
    s32 cells;
    s32 rise;
    s32 dx;
    s32 dy;
    s32 lengthX;
    s32 lengthY;
    struct FieldObj *bro = enemy_target_bro(room);

    ai->index = RANDOM(4);
    cells = OF_MOOD(((const struct ParatroopeaParams *)ai->rec)->riseHeight, ai);

    broZ = OBJ_Z(bro);
    enemyZ = OBJ_Z(enemy);
    if (enemyZ > broZ)
        rise = CELLS(cells);
    else
        rise = broZ + CELLS(cells) - enemyZ;

    enemy_start_move_xyz(enemy, 0, 0, rise,
                         OF_MOOD(((const struct ParatroopeaParams *)ai->rec)->riseSpeed, ai), relative);

    dx = bro->posX - enemy->posX;
    lengthX = axis_length(dx);
    dy = bro->posY - enemy->posY;
    lengthY = axis_length(dy);

    if (lengthX > lengthY)
    {
        if (dx >= 0)
            enemy->dir = DIR8_RIGHT;
        else
            enemy->dir = DIR8_LEFT;
    }
    else if (dy >= 0)
    {
        enemy->dir = DIR8_DOWN;
    }
    else
    {
        enemy->dir = DIR8_UP;
    }

    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);

    enemy->sprite->animSpeed = OF_MOOD(params->riseAnimSpeed, ai);

    ENEMY_SET_HOME(enemy, ai);
    steps->now = paratroopea_rise;
}

/* Aims at where the bro will be in 16 frames and drops on them. If it is not above the bro it rises again. */
void paratroopea_start_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *params = enemy->ai.rec;
    u16 speed;

    struct FieldObj *bro = enemy_target_bro(room);

    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;

    if (OBJ_Z(enemy) <= OBJ_Z(bro))
    {
        steps->now = paratroopea_start_climb;
        return;
    }

    switch (DIV(enemy->dir, 2))
    {
    case DIR4_UP:
        if (enemy->posY <= bro->posY)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;

    case DIR4_RIGHT:
        if (enemy->posX >= bro->posX)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;

    case DIR4_DOWN:
        if (enemy->posY >= bro->posY)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;

    case DIR4_LEFT:
        if (enemy->posX <= bro->posX)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;
    }

    speed = OF_MOOD(((const struct ParatroopeaParams *)ai->rec)->strikeSpeed, ai);
    {
        s32 targetX = bro->posX + bro->speedX * 16;
        s32 targetY = bro->posY + bro->speedY * 16;
        s32 dx;
        s32 dy;
        s32 lengthX;

        enemy_start_move(enemy, targetX, targetY, speed, MOVE_ABSOLUTE);
        enemy->speedX /= 2;
        enemy->speedY /= 2;
        enemy_start_leap_z(enemy, OBJ_Z(bro), speed, 0, ai->homeZ + ai->homeZOffset);
        dx = targetX - enemy->posX;

        lengthX = axis_length(dx);
        dy = targetY - enemy->posY;
        if (lengthX > axis_length(dy))
        {
            if (dx >= 0)
                enemy->dir = DIR8_RIGHT;
            else
                enemy->dir = DIR8_LEFT;
        }
        else if (dy >= 0)
        {
            enemy->dir = DIR8_DOWN;
        }
        else
        {
            enemy->dir = DIR8_UP;
        }
    }

    obj_set_dir_anim(enemy, obj_dir(enemy) >> 1, 0);
    enemy->sprite->animSpeed = OF_MOOD(params->strikeAnimSpeed, ai);
    steps->now = paratroopea_strike;
}

/* What obj_tile_heights finds in the way: `floor` is the height of the ground there, `underside` and `top`
 * those of a block above it (NO_HEIGHT: there is none). */
#define IS_ENDLESS_WALL(floor, underside, top) \
    ((floor) == ENDLESS_HEIGHT && (underside) == NO_HEIGHT && (top) == NO_HEIGHT)
#define IS_FILLED_FROM(height, floor, underside, top) \
    ((floor) == (height) && (underside) == (height) && (top) == ENDLESS_HEIGHT)

#define IS_ENDLESS_BLOCK(floor, underside, top) \
    ((((floor) != 0 && (underside) != 0) || ((floor) == 0 && (underside) == 0)) && (top) == ENDLESS_HEIGHT)

/* The rooms where paratroopea_strike treats the walls in a way of its own: in the northeast and southeast of
 * the fields, the others in Joke's End */
#define ROOM_NE_BEANBEAN 129
#define ROOM_SE_BEANBEAN 131

/* What it does there, the same for every direction. The second one goes on after the `if` for
 * ROOM_SE_BEANBEAN. */
#define RULES_OF_NE_BEANBEAN                        \
    if (room->room == ROOM_NE_BEANBEAN)             \
    {                                               \
        if (IS_ENDLESS_WALL(floor, underside, top)) \
        {                                           \
            if (enemy->posY >= PIXELS(629))         \
                return;                             \
            if (enemy->posX <= PIXELS(10))          \
                return;                             \
        }                                           \
                                                    \
        if (tile->openTop)                          \
            break;                                  \
    }

#define RULES_OF_JOKES_END                                                                   \
    else if (room->room == 343 || room->room == 365)                                         \
    {                                                                                        \
        if (IS_ENDLESS_WALL(floor, underside, top))                                          \
            return;                                                                          \
        if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->zOffset <= PIXELS(8)) \
            break;                                                                           \
        if (room->room == 365 && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)   \
        {                                                                                    \
            if (enemy->zOffset <= PIXELS(12))                                                \
                break;                                                                       \
            return;                                                                          \
        }                                                                                    \
    }                                                                                        \
    else if (room->room == 357 || room->room == 368 || room->room == 369)                    \
    {                                                                                        \
        if (IS_ENDLESS_WALL(floor, underside, top))                                          \
            return;                                                                          \
        if (IS_FILLED_FROM(CELLS(14), floor, underside, top))                                \
            break;                                                                           \
        if (IS_FILLED_FROM(CELLS(14), floor, underside, top))                                \
        {                                                                                    \
            /* never reached, the test is the same as the one before */                      \
            if (enemy->zOffset <= CELLS(3))                                                  \
                break;                                                                       \
        }                                                                                    \
        else if (IS_FILLED_FROM(CELLS(4), floor, underside, top))                            \
            break;                                                                           \
    }                                                                                        \
    else if (room->room == 363)                                                              \
    {                                                                                        \
        if (IS_ENDLESS_WALL(floor, underside, top))                                          \
            return;                                                                          \
        if (IS_FILLED_FROM(CELLS(14), floor, underside, top))                                \
            break;                                                                           \
    }

/* Flies down at the bro; at the height of their feet it climbs again. If it bumps into something on the way
 * it may fall to the ground: in the cases below and in the rules above `break` lets it fall and `return` lets
 * it fly on. Which tiles stop it depends on the room. */
void paratroopea_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 floor;
    s32 underside;
    s32 top;
    struct MapTile *tile;

    if (!enemy_leap_z_step(enemy))
    {
        enemy->arcPos = 0;
        enemy->pivotZ = OBJ_Z(enemy);
        steps->now = paratroopea_start_climb;
        return;
    }

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;

    switch (obj_dir(enemy))
    {
    case DIR8_UP:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_UP))
            return;

        {
            s32 x = DIV(enemy->posX, ONE_CELL);
            s32 y = DIV(enemy->posY, ONE_CELL);

            y--;
            tile = obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }

        RULES_OF_NE_BEANBEAN;

        if (room->room == ROOM_SE_BEANBEAN)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->posX <= CELLS(8))
                break;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && OBJ_Z(enemy) <= CELLS(2))
                break;
            if (enemy->posY >= PIXELS(620) && OBJ_Z(enemy) <= CELLS(2))
                break;
            if (enemy->posX >= PIXELS(412) && OBJ_Z(enemy) <= CELLS(3))
                break;
        }

        RULES_OF_JOKES_END;
        if (!IS_ENDLESS_BLOCK(floor, underside, top))
            break;
        return;

    case DIR8_RIGHT:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_RIGHT))
            return;

        {
            s32 x = DIV(enemy->posX, ONE_CELL);
            s32 y;

            x++;
            y = DIV(enemy->posY, ONE_CELL);
            tile = obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }

        if (room->room == 122 && enemy->posX >= PIXELS(708))
            return;

        RULES_OF_NE_BEANBEAN;

        if (room->room == ROOM_SE_BEANBEAN)
        {
            if (enemy->posX >= PIXELS(412) && OBJ_Z(enemy) <= CELLS(3))
                break;
        }

        RULES_OF_JOKES_END;
        if (!IS_ENDLESS_BLOCK(floor, underside, top))
            break;
        return;

    case DIR8_DOWN:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_DOWN))
            return;

        {
            s32 x = DIV(enemy->posX, ONE_CELL);
            s32 y = DIV(enemy->posY, ONE_CELL);

            y++;
            tile = obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }

        RULES_OF_NE_BEANBEAN;

        if (room->room == ROOM_SE_BEANBEAN)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;
            if (enemy->posY >= PIXELS(620) && OBJ_Z(enemy) <= CELLS(2))
                break;
            if (enemy->posX >= PIXELS(412) && OBJ_Z(enemy) <= CELLS(3))
                break;
        }

        RULES_OF_JOKES_END;
        if (IS_ENDLESS_BLOCK(floor, underside, top))
            return;

        {
            s32 x = DIV(enemy->posX, ONE_CELL);
            s32 y;

            x--;
            y = DIV(enemy->posY, ONE_CELL);
            y++;
            obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }

        if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            return;

        {
            s32 x = DIV(enemy->posX, ONE_CELL);
            s32 y;

            x++;
            y = DIV(enemy->posY, ONE_CELL);
            y++;
            obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }

        if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            return;
        break;

    case DIR8_LEFT:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_LEFT))
            return;

        {
            s32 x = DIV(enemy->posX, ONE_CELL);

            x--;
            tile = obj_tile_heights(enemy, x, DIV(enemy->posY, ONE_CELL), &floor, &underside, &top);
        }

        RULES_OF_NE_BEANBEAN;

        if (room->room == ROOM_SE_BEANBEAN)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;

            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            {
                if (enemy->posX <= CELLS(5))
                    break;
                if (enemy->posY >= PIXELS(620) && OBJ_Z(enemy) <= CELLS(2))
                    break;
                if (enemy->posX >= PIXELS(412) && OBJ_Z(enemy) <= CELLS(3))
                    break;
            }
        }

        RULES_OF_JOKES_END;
        if (!IS_ENDLESS_BLOCK(floor, underside, top))
            break;
        return;

    default:
        return;
    }

    steps->now = paratroopea_start_fall;
    steps->next = paratroopea_start_climb;
}

/* Drops onto the bro; it stays on the ground for one of the four waits. */
void paratroopea_start_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;

    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + PARATROOPEA_ANIM_FALL, 0);
    enemy->u.enemy.dropped = 1;
    enemy->sprite->animSpeed = OF_MOOD(params->fallAnimSpeed, &enemy->ai);
    enemy->ai.waitTimer = *(ENEMY_PARAMS(&enemy->ai, ParatroopeaParams)->fallWait + RANDOM(4));
    enemy->moveStepZ = ENEMY_PARAMS(&enemy->ai, ParatroopeaParams)->fallSpeed[0];
    enemy->gravity = ENEMY_PARAMS(&enemy->ai, ParatroopeaParams)->fallGravity[0];
    steps->now = paratroopea_fall;
}

/* Climbs to three cells above the floor. */
void paratroopea_start_climb(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = false;
    s32 floor;
    s32 underside;
    s32 top;

    u16 speed;

    obj_tile_heights(enemy, TO_CELL(enemy->posX), TO_CELL(enemy->posY), &floor, &underside, &top);
    if (top != NO_HEIGHT)
        floor = top;

    speed = RANDOM_OF(ENEMY_PARAMS(&enemy->ai, ParatroopeaParams)->climbSpeed, 4);
    enemy_start_move_xyz(enemy, enemy->posX, enemy->posY, floor + CELLS(3), speed, relative);
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    steps->now = paratroopea_climb;
}

/* Flies back to its home. */
void paratroopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *params = enemy->ai.rec;

    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    enemy_start_move(enemy, ai->homeX, ai->homeY,
                     *(((const struct ParatroopeaParams *)ai->rec)->homeSpeed + RANDOM(4)), MOVE_ABSOLUTE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, ai);
    steps->now = paratroopea_return;
}

/* Whether the active bro is in the enemy's sight. If it has a zone, a bro in there is not seen. */
bool enemy_bro_in_sight(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!room_find_able_bro(room, &broIndex))
        return false;

    bro = room_entry(room, broIndex);

    if (ENEMY_SENSOR(&enemy->ai, ParatroopeaSensor)->hasZone)
    {
        enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return false;
    }

    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (TOUCHES_BOX(box, enemy, bro))
        return true;
    return false;
}

/* Whether it may come down on the floor that was found: not at a ledge and not left of the room's edge. */
bool paratroopea_can_land(struct Room *room, struct FieldObj *enemy, s32 floor, s32 underside, s32 top)
{
    switch ((u32)enemy->dir)
    {
    case DIR8_RIGHT:
        if (IS_FILLED_FROM(0, floor, underside, top))
            return false;
        break;

    case DIR8_LEFT:
        if (IS_ENDLESS_WALL(floor, underside, top))
            return false;

    case DIR8_UP:
    case DIR8_DOWN:
        if (IS_FILLED_FROM(0, floor, underside, top))
            return false;
        if (floor == CELLS(2) && underside == NO_HEIGHT && top == underside && enemy->posX <= CELLS(5))
            return false;
        break;
    }

    return true;
}

/* Turns to the bro and takes off from the ground, up to the height at which it hovers. */
void paratroopea_take_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);

    obj_set_dir_anim(enemy, (u8)DIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2), 0);
    enemy->moveDestZ = OBJ_Z(enemy) + CELLS(params->hover.height);
    enemy->sprite->animSpeed = ANIM_SPEED(1);
    enemy->state = OBJ_STATE_PLAY;
    steps->now = paratroopea_take_off_rise;
}

/* ==========================================================================
 * The Sharpea
 * ========================================================================== */

/* Behaviour 20: a Sharpea that its Lakipea holds until it throws it. Without a Lakipea it is switched off. */
void sharpea_held_start(struct Room *room, struct FieldObj *enemy)
{
    const struct SharpeaSensor *sensor;
    s8 siblingOffset;

    enemy->u.enemy.startsWithBody = 0;
    sensor = enemy->ai.sensor;

    siblingOffset = sensor->sibling;
    if (!(&room->entries[enemy->index])[siblingOffset]->active)
    {
        obj_set_visible(enemy, 0);
        obj_set_active(enemy, 0);
    }
    else
    {
        enemy->hasShadow = 1;
        obj_set_visible(enemy, 0);
        enemy->allowsActions = 0;
        enemy->ai.state = sharpea_held;
        enemy->ai.steps.next = sharpea_fly;
    }
}

/* Flies where the Lakipea threw it, but not behind a barrier or into a wall, and falls to the ground; then
 * it walks on by itself. */
void sharpea_fly(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 i;
    const struct SharpeaSensor *sensor;
    s32 floor;
    s32 underside;
    s32 top;
    s32 nextX;
    s32 nextY;
    s32 halfWidth;
    s32 cornerDx;
    s32 cornerDy;
    s32 cornerX;
    s32 cornerY;
    u16 vxBits;

    sensor = enemy->ai.sensor;
    nextX = enemy->posX + enemy->speedX;
    nextY = enemy->posY + enemy->speedY;

    if (enemy->moveTime != 0)
    {
        /* it does not cross into a barrier */
        for (i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[i]));
            if (!IN_BOX(box, enemy->posX, enemy->posY) && IN_BOX(box, nextX, nextY))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->moveTime = 0;
            }
        }
    }

    /* the corner of its box that goes ahead */
    halfWidth = DIV(enemy->boxWidth, 2);
    cornerDx = enemy->speedX > 0 ? halfWidth : enemy->speedX < 0 ? -halfWidth : 0;
    cornerDy = enemy->speedY > 0 ? 0 : -enemy->boxDepth;

    cornerX = enemy->posX + enemy->speedX + cornerDx;
    cornerY = enemy->posY + enemy->speedY + cornerDy;
    vxBits = enemy->speedX;
    if ((vxBits | (u16)enemy->speedY) != 0 &&
        TILE_QUERY_CONST(enemy->map, cornerX, cornerY, &floor, &underside, &top, false, true)->openTop)
    {
        enemy->speedX = 0;
        enemy->speedY = 0;
    }

    enemy_move_step_5(enemy);
    if (!enemy_leap_z_step(enemy))
    {
        enemy->followsFloor = 1;
        enemy->activeOffscreen = 0;
        obj_set_dir_anim(enemy, 0, 0);
        sharpea_start_wander(room, enemy, steps);
    }
}

/* Starts a wandering move near the bro once it is on the ground. */
void sharpea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 floor;
    s32 underside;
    s32 top;
    struct FieldObj *bro;
    u16 speed;
    u16 distance;

    if (obj_tile_heights(enemy, TO_CELL(enemy->posX), TO_CELL(enemy->posY), &floor, &underside, &top)
            ->openTop != 0)
    {
        SHARPEA_IN_HOLE(&enemy->ai) = 1;
        return;
    }

    enemy->state = OBJ_STATE_TURN_PLAY;
    bro = enemy_target_bro(room);
    speed = RANDOM_OF(wander->speed, 4);
    distance = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, bro, distance, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = sharpea_wander;
}

/* Wanders, turns round at a barrier and rushes at a bro in sight. */
void sharpea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct SharpeaParams *params = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    s16 box[BOX_SIZE];
    u8 i;
    struct FieldObj *bro;

    if (sensor->hasBarriers != 0)
    {
        s32 nextX = enemy->posX + enemy->speedX;
        s32 nextY = enemy->posY + enemy->speedY;
        s32 halfWidth = DIV(enemy->boxWidth, 2);

        for (i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[i]));
            if (IN_BOX(box, nextX, nextY))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->speedX = -enemy->speedX;
                enemy->speedY = -enemy->speedY;
                steps->now = sharpea_start_wander;
                return;
            }
        }
    }

    bro = enemy_target_bro(room);

    if (ai->timer == 0)
    {
        enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SharpeaParams, sight));
        if (TOUCHES_BOX(box, enemy, bro))
        {
            if (sensor->hasBarriers != 0 && sharpea_behind_barrier(enemy, bro))
            {
                ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), sharpea_start_wander);
                return;
            }

            steps->now = sharpea_start_rush;
            return;
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        ai->timer--;
    }

    if (!enemy_move_step_2(enemy))
    {
        ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), sharpea_start_wander);
    }
}

/* Picks the height and the speed of its rush and turns to the bro. */
void sharpea_start_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u16 mood;
    const struct SharpeaParams *params;
    u16 speed;
    struct FieldObj *bro;

    SHARPEA_RUSHES(&enemy->ai) = 0;
    enemy->followsFloor = 0;
    enemy->hasShadow = 1;

    enemy->ai.index = RANDOM(4);
    mood = enemy->ai.index;
    params = enemy->ai.rec;
    speed = *(params->riseSpeed + mood);
    enemy_start_leap_z(enemy, OBJ_Z(enemy) + *(params->riseHeight + mood), speed, 0, 0);

    bro = enemy_target_bro(room);
    obj_set_dir_anim(enemy, vector_dir4(bro->posX - enemy->posX, bro->posY - enemy->posY), 7);
    enemy->state = OBJ_STATE_STILL;
    steps->now = sharpea_rush;
}

/* Rushes at the active bro until it has arrived or a barrier is between them. */
void sharpea_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct SharpeaParams *params = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u16 behindBarrier;
    u16 speed;

    if (!SHARPEA_RUSHES(&enemy->ai))
    {
        if (enemy_leap_z_step(enemy))
            return;

        bro = enemy_target_bro(room);
        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        enemy->state = OBJ_STATE_TURN_WALK;

        behindBarrier = sensor->hasBarriers;
        if (behindBarrier != 0)
        {
            enemy->followsFloor = 1;
            behindBarrier = sharpea_behind_barrier(enemy, bro);
            if (behindBarrier != 0)
            {
                ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), sharpea_start_wander);
                return;
            }

            enemy->sprite->animSpeed = OF_MOOD(params->rushAnimSpeed, ai);
            speed = OF_MOOD(params->rushSpeed, ai);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, (u8)behindBarrier);
        }
        else
        {
            enemy->sprite->animSpeed = OF_MOOD(params->rushAnimSpeed, ai);
            speed = OF_MOOD(params->rushSpeed, ai);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, (u8)behindBarrier);
        }

        SHARPEA_RUSHES(ai) = 1;
    }
    else if (!enemy_move_step_5(enemy))
    {
        ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->wait, &enemy->ai), sharpea_start_wander);
    }
}

/* ==========================================================================
 * The Lakipea
 * ========================================================================== */

/* Behaviour 18: a Lakipea. It holds the first of its Sharpeas, the others are switched off. */
void lakipea_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    u8 i;

    enemy->u.enemy.startsWithBody = 1;

    for (i = 1; i < sensor->others + 1; i++)
    {
        struct FieldObj *sharpea = (&room->entries[enemy->index])[i];

        sharpea->u.enemy.startsWithBody = 0;
        obj_set_visible(sharpea, 0);
        obj_set_active(sharpea, 0);
    }

    ai->index = RANDOM(4);
    ai->waitTimer = OF_MOOD(params->wait, ai);
    enemy->moveStepX = enemy->moveSpeed = OF_MOOD(params->followSpeed, ai);

    enemy->pivotZ = OBJ_Z(enemy);
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->activeOffscreen = 1;
    enemy->airborne = 1;

    ai->state = lakipea_run;
    ai->steps.now = lakipea_wait_throw;
    ai->steps.extra = lakipea_follow_bro;
}

/* Runs the current step and lets the Lakipea hover and bob; the Sharpea it holds moves along. */
void lakipea_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    u8 broIndex;
    s32 floor;
    s32 underside;
    s32 top;
    u8 i;

    room_find_able_bro(room, &broIndex);
    ai->steps.extra(room, enemy, &ai->steps);

    ENEMY_BOB(enemy, params->hover);
    if (!TILE_QUERY_CONST(enemy->map, enemy->posX, enemy->posY, &floor, &underside, &top, false, true)
             ->openTop)
    {
        ENEMY_KEEP_HEIGHT(enemy, params->hover);
    }

    for (i = 1; i < ENEMY_SENSOR(&enemy->ai, LakipeaSensor)->others + 1; i++)
    {
        struct FieldObj *sharpea = (&room->entries[enemy->index])[i];

        if (SHARPEA_IN_HOLE(&sharpea->ai))
        {
            /* it has landed in a hole: the Lakipea has it again */
            sharpea->ai.state = sharpea_held;
            sharpea->blinkMode = 0;
            obj_set_visible(sharpea, 0);
            obj_place(sharpea, enemy->posX, enemy->posY, OBJ_Z(enemy), 1, 0);

            sharpea->solidToBros = 0;
            sharpea->touchable = 0;
            sharpea->stoppedByBros = 0;
            sharpea->u.enemy.behaves = 0;
            SHARPEA_IN_HOLE(&sharpea->ai) = 0;
        }
        else if (sharpea->active && sharpea->visible &&
                 (sharpea->disabled || sharpea->blinkMode == BLINK_FASTER))
        {
            /* it has been beaten */
            sharpea->ai.state = sharpea_held;
            sharpea->blinkMode = 0;
            obj_set_visible(sharpea, 0);
            obj_set_active(sharpea, 0);
            obj_place(sharpea, enemy->posX, enemy->posY, OBJ_Z(enemy), 1, 0);

            sharpea->solidToBros = 0;
            sharpea->touchable = 0;
            sharpea->stoppedByBros = 0;
            sharpea->u.enemy.behaves = 0;
        }
    }

    ai->steps.now(room, enemy, &ai->steps);
}

/* Waits, then plays the throw. */
void lakipea_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct LakipeaParams *params = enemy->ai.rec;

    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->sprite->flags.mode = ANIM_HOLD_LAST; /* play the animation once */
        enemy->sprite->animSpeed = OF_MOOD(params->sendAnimSpeed, &enemy->ai);
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + LAKIPEA_ANIM_THROW, 0);
        steps->now = lakipea_throw_sharpea;
    }
}

/* The way of stepX and stepY in the direction the enemy looks in; returns that direction. */
static inline u8 facing_offset(struct FieldObj *enemy, s32 *dx, s32 *dy, s32 stepX, s32 stepY)
{
    switch (enemy->dir)
    {
    case DIR8_UP:
        *dx = 0;
        *dy = -stepY;
        return 0;

    case DIR8_UP_RIGHT:
        *dx = stepX;
        *dy = -stepY;
        return 1;

    case DIR8_RIGHT:
        *dx = stepX;
        *dy = 0;
        return 2;

    case DIR8_DOWN_RIGHT:
        *dx = stepX;
        *dy = stepY;
        return 3;

    case DIR8_DOWN:
        *dx = 0;
        *dy = stepY;
        return 4;

    case DIR8_DOWN_LEFT:
        *dx = -stepX;
        *dy = stepY;
        return 5;

    case DIR8_LEFT:
        *dx = -stepX;
        *dy = 0;
        return 6;

    case DIR8_UP_LEFT:
        *dx = -stepX;
        *dy = -stepY;
        return 7;
    }

    return (u8)-1;
}

static inline bool active_bro(struct Room *room, u8 *broIndex)
{
    return room_find_able_bro(room, broIndex);
}

void lakipea_throw_sharpea(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    s16 box[BOX_SIZE];
    u8 broIndex;
    u8 i;
    u8 barrier;
    u8 limit;
    s32 dx;
    s32 dy;
    s8 cellsX;
    s8 cellsY;
    s32 x;
    s32 y;
    s32 floor;
    s32 underside;
    s32 top;
    struct MapTile *tile;
    s32 rise = PIXELS(3) / 2;
    s32 speed;

    if (enemy->sprite->animTime < 96)
        return;

    if (active_bro(room, &broIndex))
        bro = room_entry(room, broIndex);
    else
        bro = room_entry(room, room->playerSteers);

    enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct LakipeaParams, sendBox) + ai->index);
    if (obj_reaches(box, enemy, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) == 0)
        return;

    for (i = 0; i < sensor->barrierCount; i++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[i]));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return;
        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
            return;
    }

    ai->timer = 0;
    limit = ((const struct LakipeaSensor *)enemy->ai.sensor)->others + 1;
    for (i = 1; i < limit; i++)
    {
        struct FieldObj *sharpea = (&room->entries[enemy->index])[i];

        if (sharpea->active || sharpea->visible)
            continue;
        if (sharpea->blinkMode == BLINK_SLOWER)
            continue;
        if (sharpea->blinkMode == BLINK_FASTER)
            continue;

        switch (facing_offset(bro, &dx, &dy, CELLS(2), CELLS(2)))
        {
        case DIR8_UP:
            cellsX = 0;
            cellsY = -1;
            break;

        case DIR8_UP_RIGHT:
            cellsX = 1;
            cellsY = -1;
            break;

        case DIR8_RIGHT:
            cellsX = 1;
            cellsY = 0;
            break;

        case DIR8_DOWN_RIGHT:
            cellsX = 1;
            cellsY = 1;
            break;

        case DIR8_DOWN:
            cellsX = 0;
            cellsY = 1;
            break;

        case DIR8_DOWN_LEFT:
            cellsX = -1;
            cellsY = 1;
            break;

        case DIR8_LEFT:
            cellsX = -1;
            cellsY = 0;
            break;

        case DIR8_UP_LEFT:
            cellsX = -1;
            cellsY = -1;
            break;

        default:
            cellsX = 0;
            cellsY = 0;
            break;
        }

        if (bro->speedX != 0)
            dx *= 4;
        if (bro->speedY != 0)
            dy *= 4;

        tile = TILE_QUERY_CONST(enemy->map, bro->posX + dx, bro->posY + dy, &floor, &underside, &top, false,
                                true);
        if (enemy_body_blocked(room, sharpea, bro->posX + dx, bro->posY + dy, 0, 1, NULL))
            return;
        if (tile->openTop)
            return;

        tile = obj_tile_heights(enemy, TO_CELL(bro->posX) + cellsX, TO_CELL(enemy->posY) + cellsY, &floor,
                                &underside, &top);
        if (tile->openTop)
            return;

        x = bro->posX + dx;
        y = bro->posY + dy;
        for (barrier = 0; barrier < sensor->barrierCount; barrier++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16,
                           OFFSET_OF(struct LakipeaSensor, barriers[barrier]));
            if (IN_BOX(box, x, y))
                return;
        }

        x = bro->posX + DIV(dx, 2);
        y = bro->posY + DIV(dy, 2);
        for (barrier = 0; barrier < sensor->barrierCount; barrier++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16,
                           OFFSET_OF(struct LakipeaSensor, barriers[barrier]));
            if (IN_BOX(box, x, y))
                return;
        }

        sharpea->ai.state = sharpea_thrown_start;
        obj_set_active(sharpea, 1);
        obj_set_visible(sharpea, 1);
        sharpea->ai.state = sharpea_thrown_start;
        sharpea->followsFloor = 0;
        sharpea->activeOffscreen = 1;
        sharpea->airborne = 0;

        obj_place(sharpea, enemy->posX, enemy->posY + PIXELS(2), OBJ_Z(enemy) + CELLS(1), 1, 0);
        enemy_start_leap_z(sharpea, OBJ_Z(sharpea) + rise, 160, 0, 0);
        ai->timer = i;
        speed = PIXELS(3) / 2;

        enemy_start_move(sharpea, bro->posX + dx, bro->posY + dy, speed, MOVE_ABSOLUTE);

        sharpea->solidToBros = 1;
        sharpea->touchable = 1;
        sharpea->stoppedByBros = 1;
        sharpea->u.enemy.behaves = 1;
        sharpea->u.enemy.afterBattle = 0;
        sharpea->sprite->flags.hold = 0;
        sharpea->state = OBJ_STATE_TURN_WALK;
        ENEMY_SHOW_ANIM(sharpea, SHARPEA_ANIM_BALL, 0);
        break;
    }

    if (ai->timer == 0)
        return;

    enemy->sprite->flags.mode = ANIM_LOOP;
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
    ai->waitTimer = OF_MOOD(params->wait, ai);
    steps->now = lakipea_wait_throw;
}

/* Unused, an older form of sharpea_fly: moves the Sharpea it has thrown, but not behind a barrier. */
void lakipea_move_thrown(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *sharpea = (&room->entries[enemy->index])[enemy->ai.timer];
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    s16 box[BOX_SIZE];
    s32 nextX = sharpea->posX + sharpea->speedX;
    s32 nextY = sharpea->posY + sharpea->speedY;
    u8 i;

    if (sharpea->moveTime != 0)
    {
        for (i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[i]));
            if (!IN_BOX(box, sharpea->posX, sharpea->posY) && IN_BOX(box, nextX, nextY))
            {
                sharpea->posX -= sharpea->speedX;
                sharpea->posY -= sharpea->speedY;
                sharpea->moveTime = 0;
            }
        }
    }

    enemy_move_step_5(sharpea);
    if (!enemy_leap_z_step(sharpea))
    {
        sharpea->followsFloor = 1;
        sharpea->activeOffscreen = 0;
        obj_set_dir_anim(sharpea, 0, 0);
        lakipea_pick_mood(enemy);
    }
}

/* Flies one step after the active bro, unless they stand behind a barrier. */
void lakipea_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    u8 index;
    struct FieldObj *bro;
    s16 box[BOX_SIZE];

    if (room_find_able_bro(room, &index))
        bro = room_entry(room, index);
    else
        bro = room_entry(room, room->playerSteers);

    for (index = 0; index < sensor->barrierCount; index++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[index]));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return;
    }

    if (steps->now == lakipea_throw_sharpea)
        enemy->moveStepX = OF_MOOD(params->sendSpeed, ai);
    else
        enemy->moveStepX = OF_MOOD(params->followSpeed, ai);

    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveStepX, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}

/* ==========================================================================
 * The Parabeanie
 * ========================================================================== */

/* Runs the current step and lets the Parabeanie hover and bob, except while it aims, dives or flies home. */
void parabeanie_run(struct Room *room, struct FieldObj *enemy)
{
    const struct ParabeanieParams *params = enemy->ai.rec;
    EnemyStep current;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    current = enemy->ai.steps.now;
    if (current != parabeanie_start_aim && current != parabeanie_dive && current != parabeanie_start_return &&
        current != parabeanie_return)
    {
        ENEMY_BOB(enemy, params->hover);
        ENEMY_KEEP_HEIGHT(enemy, params->hover);
    }
}

/* Wanders and looks for a bro every lookInterval frames; one in sight is dived at. */
void parabeanie_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct ParabeanieParams *params = enemy->ai.rec;

    if (enemy->ai.timer == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            steps->now = parabeanie_start_aim;
            return;
        }

        enemy->ai.timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }

    if (enemy_move_step_4(enemy))
        return;
    ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), parabeanie_start_wander);
}

/* Has seen a bro: turns to them and aims for aimTime frames. */
void parabeanie_start_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParabeanieParams *params = enemy->ai.rec;
    struct FieldObj *bro;
    u8 facing;

    /* the hero in front, or the leading one (playerSteers) */
    bro = enemy_target_bro(room);
    ai->index = RANDOM(4);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->aimAnimSpeed, ai);
    facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
    obj_set_dir_anim(enemy, facing + PARABEANIE_ANIM_AIM, 0);

    PARABEANIE_DIVES(ai) = 0;
    ai->waitTimer = OF_MOOD(params->aimTime, ai);
    steps->now = parabeanie_dive;
}

/* Keeps facing the bro while it aims, then dives to where they will be in 16 frames. */
void parabeanie_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParabeanieParams *params = enemy->ai.rec;
    struct FieldObj *bro;
    u8 facing;

    if (enemy->ai.waitTimer != 0)
    {
        /* the hero in front, or the leading one (playerSteers) */
        bro = enemy_target_bro(room);
        facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
        if (DIV(enemy->dir, 2) != facing)
            obj_set_dir_anim(enemy, facing + PARABEANIE_ANIM_AIM, 0);

        if (--ai->waitTimer == 0)
        {
            enemy_start_move_xyz(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16,
                                 OBJ_Z(bro), OF_MOOD(params->leapSpeed, ai), MOVE_ABSOLUTE);
            ENEMY_SET_HOME(enemy, ai);
            PARABEANIE_DIVES(ai) = 1;
        }
    }
    else if (PARABEANIE_DIVES(&enemy->ai))
    {
        if (!enemy_move_step_xyz(enemy))
            steps->now = parabeanie_start_return;
    }
}

/* ==========================================================================
 * The Tanoomba
 * ========================================================================== */

/* Starts a wandering move near the bro. */
void tanoomba_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;
    u16 distance;
    s8 mood = RANDOM(4);

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    speed = wander->speed[mood];
    distance = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, enemy_target_bro(room), distance, speed, wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = tanoomba_wander;
}

/* Wanders and looks for the bros every lookInterval frames. It only goes for one that stands on its own
 * floor. */
void tanoomba_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    struct FieldObj *bro;

    if (enemy->ai.timer == 0)
    {
        if (tanoomba_sees_bro(room, enemy, &bro))
        {
            s16 box[BOX_SIZE];

            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
            {
                if (bro->posZ == enemy->posZ)
                {
                    steps->now = tanoomba_notice;
                    return;
                }

                if (bro != room->back && room->back->posZ == enemy->posZ)
                {
                    steps->now = tanoomba_notice;
                    return;
                }
            }
        }

        ai->timer = ((const struct TanoombaParams *)ai->rec)->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }

    if (enemy_move_step_2(enemy))
        return;
    ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), tanoomba_start_wander);
}

/* Has seen a bro: turns to them and shows it for noticeTime frames. */
void tanoomba_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *params = enemy->ai.rec;

    struct FieldObj *bro = enemy_target_bro(room);
    u8 facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);

    if (DIV(enemy->dir, 2) != facing)
        obj_set_dir_anim(enemy, facing, 0);

    ai->index = RANDOM(4);
    ai->waitTimer = OF_MOOD(params->noticeTime, ai);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->noticeAnimSpeed, ai);
    ENEMY_SHOW_ANIM(enemy, TANOOMBA_ANIM_WHIRL, -1);
    steps->now = tanoomba_notice_wait;
}

/* Starts walking to the bro; where it stands is the home to come back to. */
void tanoomba_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *params = enemy->ai.rec;
    struct FieldObj *bro;
    u16 speed;

    enemy->ai.waitTimer = OF_MOOD(params->walkTime, &enemy->ai);
    ENEMY_SHOW_ANIM(enemy, TANOOMBA_ANIM_WHIRL, -1);
    enemy->sprite->animSpeed = OF_MOOD(params->walkAnimSpeed, &enemy->ai);
    enemy->sprite->flags.mode = ANIM_LOOP;
    enemy->state = OBJ_STATE_PLAY;

    bro = enemy_target_bro(room);
    enemy->state = OBJ_STATE_PLAY;
    ENEMY_SHOW_ANIM(enemy, TANOOMBA_ANIM_WHIRL, -1);
    speed = OF_MOOD(params->walkSpeed, ai);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);

    ENEMY_SET_HOME(enemy, ai);
    ai->ready = 0;
    TANOOMBA_DASHES_NEXT(ai) = 0;
    steps->now = tanoomba_chase;
}

/* Walks after the active bro in short bursts, each aimed anew, and goes home when it has left its area or
 * there is no active bro. */
void tanoomba_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *params = enemy->ai.rec;
    struct FieldObj *bro;
    u8 broIndex;
    s16 box[BOX_SIZE];

    u32 speed;

    if (enemy->ai.ready)
    {
        if (enemy->sprite->flags.animDone && --enemy->ai.waitTimer == 0)
        {
            enemy->ai.waitTimer = (s8)OF_MOOD(params->walkTime, &enemy->ai);
            enemy->state = OBJ_STATE_TURN_WALK;
            obj_set_dir_anim(enemy, UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2),
                             0);
            ai->ready = 0;
        }

        return;
    }

    if (--enemy->ai.waitTimer == 0)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (!obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = tanoomba_start_return;
            return;
        }

        if (!room_find_able_bro(room, &broIndex))
        {
            steps->now = tanoomba_start_return;
            return;
        }

        bro = room_entry(room, broIndex);
        if (bro->posZ != enemy->posZ)
        {
            if (bro != room->back && room->back->posZ != enemy->posZ)
            {
                steps->now = tanoomba_start_return;
                return;
            }

            bro = room->back;
        }

        if (TANOOMBA_DASHES_NEXT(ai))
        {
            enemy->state = OBJ_STATE_TURN_WALK;
            obj_set_dir_anim(enemy, UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2),
                             0);
            speed = OF_MOOD(params->dashSpeed, ai);
        }
        else
        {
            enemy->state = OBJ_STATE_PLAY;
            ENEMY_SHOW_ANIM(enemy, TANOOMBA_ANIM_WHIRL, -1);
            speed = OF_MOOD(params->walkSpeed, ai);
        }

        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        enemy_start_move(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16, speed,
                         MOVE_ABSOLUTE);
        TANOOMBA_DASHES_NEXT(ai) = !TANOOMBA_DASHES_NEXT(ai);
        ai->waitTimer = OF_MOOD(params->walkTime, ai);
    }

    enemy_move_step_5(enemy);
}

struct FieldObj;

/* Starts the way home. */
void tanoomba_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *params = enemy->ai.rec;
    u16 speed;

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, &enemy->ai);
    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);

    /* eight-way facing towards ai, -1 when already there */
    obj_set_dir_anim(enemy, DIV(vector_dir8(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 2), 0);
    speed = OF_MOOD(params->homeSpeed, ai);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, MOVE_ABSOLUTE);
    steps->now = tanoomba_return;
}

/* ==========================================================================
 * The Bob-omb
 * ========================================================================== */

/* tanoomba_sees_bro without the test for NULL. */
static inline bool bob_omb_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!room_find_able_bro(room, &broIndex))
        return false;

    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (!TOUCHES_BOX(box, enemy, bro))
        return false;

    if (out)
        *out = bro;
    return true;
}

/* Starts a wandering move near the bro; with its fuse lit (BOB_OMB_IS_LIT(ai)) it runs fast. */
void bob_omb_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BobOmbParams *params = enemy->ai.rec;
    u32 speed;
    u16 distance;
    s8 stepXChance;
    s8 stepYChance;
    s8 firstAnim;

    enemy->ai.index = RANDOM(4);

    if (BOB_OMB_IS_LIT(&enemy->ai))
    {
        enemy->state = OBJ_STATE_WALK;

        enemy->sprite->animSpeed = OF_MOOD(params->litAnimSpeed, &enemy->ai);
        speed = OF_MOOD(params->litSpeed, &enemy->ai);
        distance = RANDOM_OF(params->litLength, 2);
        stepXChance = params->litStepXChance;
        stepYChance = params->litStepYChance;
        firstAnim = BOB_OMB_ANIM_LIT;
    }
    else
    {
        enemy->state = OBJ_STATE_TURN_PLAY;

        enemy->sprite->animSpeed = *(wander->animSpeed + enemy->ai.index);
        speed = *(wander->speed + enemy->ai.index);
        distance = RANDOM_OF(wander->length, 2);
        stepXChance = enemy->ai.params.wander.stepXChance;
        stepYChance = enemy->ai.params.wander.stepYChance;
        firstAnim = BOB_OMB_ANIM_WALK;
    }

    enemy_wander_to(room, enemy, enemy_target_bro(room), distance, speed, stepXChance, stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + firstAnim, 0);
    steps->now = bob_omb_wander;
}

/* Wanders and charges at a bro on its own floor. With litChance percent after a move its fuse is lit: then
 * it only runs around for litTime frames and swells at the end. litPause (counted in homeZOffset) lies
 * between two of these runs. */
void bob_omb_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BobOmbParams *params = enemy->ai.rec;
    struct FieldObj *bro;

    if (!BOB_OMB_IS_LIT(ai))
    {
        if (ai->timer == 0)
        {
            if (bob_omb_sees_bro(room, enemy, &bro))
            {
                if (bro->posZ == enemy->posZ)
                {
                    steps->now = bob_omb_notice;
                    return;
                }

                if (bro != room->back && room->back->posZ == enemy->posZ)
                {
                    steps->now = bob_omb_notice;
                    return;
                }
            }

            ai->timer = ((const struct BobOmbParams *)ai->rec)->lookInterval;
        }
        else
        {
            ai->timer--;
        }
    }

    if (BOB_OMB_IS_LIT(ai))
    {
        if (--ai->waitTimer == 0)
        {
            enemy->state = OBJ_STATE_WALK;

            obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
            ai->homeZOffset = params->litPause;
            BOB_OMB_IS_LIT(ai) = 0;
            steps->now = bob_omb_start_swell;
            return;
        }
    }
    else if (ai->homeZOffset != 0)
    {
        ai->homeZOffset--;
    }

    if (enemy_move_step_4(enemy))
        return;

    if (!BOB_OMB_IS_LIT(ai) && ai->homeZOffset == 0 && (u8)RANDOM(100) < params->litChance)
    {
        enemy->state = OBJ_STATE_WALK;
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + BOB_OMB_ANIM_LIT, 0);
        BOB_OMB_IS_LIT(ai) = 1;
        steps->now = bob_omb_start_swell;
    }
    else if (BOB_OMB_IS_LIT(ai))
    {
        steps->now = bob_omb_start_wander;
    }
    else
    {
        ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), bob_omb_start_wander);
    }
}

/* Has seen a bro: turns to them and waits noticeTime frames; where it stands is the home to come back to. */
void bob_omb_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct BobOmbParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);

    enemy->state = OBJ_STATE_PLAY;
    enemy->animSpeed = OF_MOOD(params->noticeAnimSpeed, ai);
    enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);

    ai->waitTimer = OF_MOOD(params->noticeTime, ai);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    steps->now = bob_omb_charge;
}

/* Charges at where the bro will be in 20 frames once the wait is over. After that it wanders on if it is
 * still in its home, else it goes back. */
void bob_omb_charge(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct BobOmbParams *params = enemy->ai.rec;
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObj *bro;
    u16 speed;

    if (enemy->ai.waitTimer != 0)
    {
        s32 left = enemy->ai.waitTimer - 1;

        enemy->ai.waitTimer = left;
        if ((left << 16) != 0)
            return;

        if (!room_find_able_bro(room, &broIndex))
        {
            steps->now = bob_omb_lost_bro;
            return;
        }

        bro = room_entry(room, broIndex);
        enemy->state = OBJ_STATE_PLAY;
        enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
        speed = OF_MOOD(params->chargeSpeed, ai);
        enemy_start_move(enemy, bro->posX + bro->speedX * 20, bro->posY + bro->speedY * 20, speed,
                         MOVE_ABSOLUTE);
        return;
    }

    if (!enemy_move_step_5(enemy))
    {
        enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->homeWait, ai), enemy_start_stroll);
            steps->next = bob_omb_start_wander;
        }
        else
        {
            steps->now = bob_omb_start_return;
        }
    }
}

/* No active bro to charge at: its animation slows down or speeds up until the time is over. */
void bob_omb_lost_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    enemy->sprite->animSpeed = DIV(enemy->scaleXStart, 256);
    enemy->scaleXStart += enemy->scaleXStep;

    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_PLAY;

        /* facing / 2 */
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_start_stroll;
            steps->next = bob_omb_start_wander;
        }
        else
        {
            steps->now = bob_omb_start_return;
        }
    }
}

/* Starts the way home. */
void bob_omb_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct BobOmbParams *params = enemy->ai.rec;
    u16 speed;

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, &enemy->ai);
    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);

    /* eight-way facing towards ai, -1 when already there */
    obj_set_dir_anim(enemy, DIV(vector_dir8(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 2), 0);
    speed = OF_MOOD(params->homeSpeed, ai);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, MOVE_ABSOLUTE);
    steps->now = bob_omb_return;
}

/* Walks home, then waits and goes on wandering. */
void bob_omb_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct BobOmbParams *params = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->homeWait, &enemy->ai), enemy_start_stroll);
        steps->next = bob_omb_start_wander;
    }
}

/* The fuse has burnt down: swells to swellScale. */
void bob_omb_start_swell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct BobOmbParams *params = enemy->ai.rec;

    obj_tween_scale_x(enemy, TWEEN_TIMED, 0, params->swellScale, params->swellTime);
    obj_step_tweens(enemy);
    enemy->ai.ready = 0;
    steps->now = bob_omb_swell;
}

/* Behaviour 22: a Bob-omb. */
void bob_omb_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    BOB_OMB_IS_LIT(&enemy->ai) = 0;
    enemy->ai.homeZOffset = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = bob_omb_start_wander;
}

/* ==========================================================================
 * The Tanoomba
 * ========================================================================== */

/* Whether the active bro is in the enemy's sight; they go to *out, which may be NULL. */
bool tanoomba_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!room_find_able_bro(room, &broIndex))
        return false;

    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (!TOUCHES_BOX(box, enemy, bro))
        return false;

    if (out)
        *out = bro;
    return true;
}

/* Walks home, then waits and goes on wandering. */
void tanoomba_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct TanoombaParams *params = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->homeWait, &enemy->ai), enemy_start_stroll);
        steps->next = tanoomba_start_wander;
    }
}

/* Waits for the end of the animation and the noticeTime, then chases. */
void tanoomba_notice_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->flags.animDone && --enemy->ai.waitTimer == 0)
        steps->now = tanoomba_start_chase;
}

/* Behaviour 21: a Tanoomba. */
void tanoomba_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = tanoomba_start_wander;
}

/* ==========================================================================
 * The Parabeanie
 * ========================================================================== */

/* Flies home, then waits and goes on wandering. */
void parabeanie_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParabeanieParams *params = enemy->ai.rec;

    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = OBJ_Z(enemy);
        enemy->arcPos = 0;
        ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->homeWait, &enemy->ai), enemy_start_stroll);
        steps->next = parabeanie_start_wander;
    }
}

/* Starts the way back up to where the dive began. */
void parabeanie_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParabeanieParams *params = enemy->ai.rec;
    u16 speed;

    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, &enemy->ai);
    speed = OF_MOOD(params->homeSpeed, &enemy->ai);

    enemy_start_move_xyz(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset,
                         speed, MOVE_ABSOLUTE);
    steps->now = parabeanie_return;
}

/* Starts a wandering move near the bro. */
void parabeanie_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed = RANDOM_OF(wander->speed, 4);

    enemy_wander_straight(enemy, RANDOM_OF(wander->length, 2), speed);
    steps->now = parabeanie_wander;
}

/* Behaviour 17: a Parabeanie. */
void parabeanie_start(struct Room *room, struct FieldObj *enemy)
{
    const struct ParabeanieParams *params = enemy->ai.rec;

    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = OBJ_Z(enemy);
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->ai.timer = 0;
    enemy->ai.state = parabeanie_run;
    enemy->ai.steps.now = parabeanie_start_wander;
}

/* ==========================================================================
 * The Lakipea and the Sharpea
 * ========================================================================== */

/* Unused: picks one of the four moods. */
void lakipea_pick_mood(struct FieldObj *enemy)
{
    const struct LakipeaParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    enemy->sprite->animSpeed = OF_MOOD(params->followAnimSpeed, &enemy->ai);
    enemy->ai.waitTimer = OF_MOOD(ENEMY_PARAMS(&enemy->ai, LakipeaParams)->wait, &enemy->ai);
    enemy->ai.steps.now = lakipea_wait_throw;
}

/* Whether `target` is behind one of the enemy's barriers, seen from the enemy. */
bool sharpea_behind_barrier(struct FieldObj *enemy, struct FieldObj *bro)
{
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    u8 count = sensor->barrierCount;
    u8 i;
    s16 box[BOX_SIZE];

    for (i = 0; i < count; i++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[i]));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return true;
    }

    return false;
}

/* Does nothing while the Lakipea holds it. */
void sharpea_held(struct Room *room, struct FieldObj *enemy)
{
}

/* The Lakipea has thrown it: it becomes visible and flies (sharpea_fly). */
void sharpea_thrown_start(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander_raw(enemy);
    enemy->allowsActions = 0;
    enemy->savedSolidToBros = 1;
    enemy->ai.timer = 0;
    obj_set_visible(enemy, 1);
    enemy->state = OBJ_STATE_PLAY;
    ENEMY_SHOW_ANIM(enemy, SHARPEA_ANIM_BALL, -1);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = sharpea_fly;
}

/* Behaviour 19: a Sharpea on its own. */
void sharpea_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = sharpea_start_wander;
}

/* ==========================================================================
 * The Paratroopea
 * ========================================================================== */

/* Rises to its hovering height, faster and faster. */
void paratroopea_take_off_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->zOffset += PIXELS(1);
    if (OBJ_Z(enemy) >= enemy->moveDestZ)
    {
        enemy->ai.state = paratroopea_run;
        steps->now = paratroopea_start_wander;
    }
}

/* Sits down on the ground. */
void paratroopea_sit(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    ENEMY_SHOW_ANIM(enemy, enemy->sprite->anim, 2);
    enemy->zOffset = 0;
    steps->now = paratroopea_sit_wait;
}

/* Flies home, then waits and goes on wandering. */
void paratroopea_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->homeWait, &enemy->ai), enemy_start_stroll);
        steps->next = paratroopea_start_wander;
    }
}

/* Climbs back to its hovering height. After that it wanders on if it is still in its home, else it goes
 * back. */
void paratroopea_climb(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = OBJ_Z(enemy);
        enemy->arcPos = 0;

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_start_stroll;
            steps->next = paratroopea_start_wander;
        }
        else
        {
            steps->now = paratroopea_start_return;
        }
    }
}

/* Falls after the strike until fallWait is over, then goes on with steps->next. */
void paratroopea_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (enemy->zOffset > 0)
    {
        enemy->zOffset -= enemy->moveStepZ;
        if (enemy->zOffset <= 0)
            enemy->zOffset = 0;
        else
            enemy->moveStepZ += enemy->gravity;
    }

    if (--ai->waitTimer == 0)
    {
        enemy->u.enemy.dropped = 0;
        steps->now = steps->next;
    }
}

/* Rises above the bro. */
void paratroopea_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_xyz(enemy))
        steps->now = paratroopea_start_strike;
}

/* ==========================================================================
 * The Troopea
 * ========================================================================== */

/* Whether the active bro is in the enemy's sight; they go to *out, which may be NULL. */
bool troopea_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!room_find_able_bro(room, &broIndex))
        return false;

    bro = room_entry(room, broIndex);
    if (out)
        *out = bro;

    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (TOUCHES_BOX(box, enemy, bro))
        return true;
    return false;
}

/* Walks back until it is in its home or can get no further. */
void troopea_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    if (!obj_is_in_area(box, enemy, box[BOX_ABOVE], box[BOX_BELOW]) && enemy_move_step_5(enemy))
        return;
    steps->now = troopea_start_wander;
}

/* Dashes at where the bro will be in 16 frames; where it stands is the home to come back to. */
void troopea_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro = room->front;
    u16 speed;

    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    speed = OF_MOOD(((const struct TroopeaParams *)ai->rec)->dashSpeed, ai);
    enemy_start_move(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16, speed, MOVE_ABSOLUTE);
    steps->now = troopea_dash;
}

/* Waits until it is in its shell; the shell is only 6 pixels high. */
void troopea_notice_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->flags.animDone)
    {
        enemy->boxHeight = PIXELS(6);
        enemy->state = OBJ_STATE_STILL;
        steps->now = troopea_ready_dash;
    }
}

/* Behaviour 23: a Troopea or an Elite Troopea. */
void troopea_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = troopea_start_wander;
}

/* ==========================================================================
 * Short steps of several enemies
 * ========================================================================== */

/* Behaviour 46, unused: does nothing. */
void enemy_mode_none(struct Room *room, struct FieldObj *enemy)
{
}

/* Unused: wanders and rushes at a bro in reach. */
void enemy_mode_wander_rush(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.waitTimer = 30;
    enemy->ai.steps.now = enemy_wait;
    enemy->ai.steps.extra = enemy_start_stroll;
    enemy->moveSpeed = FIXED(2);
    enemy->ai.steps.afterWait = enemy_start_wander_rush;
}

/* Shrinks again once it is as big as it gets, then goes on wandering. */
void bob_omb_swell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct BobOmbParams *params = enemy->ai.rec;

    if (!enemy->ai.ready)
    {
        if (!obj_scale_x_tween_running(enemy))
        {
            obj_tween_scale_x(enemy, TWEEN_TIMED, 0, FIXED(1), params->shrinkTime);
            obj_step_tweens(enemy);
            enemy->ai.ready = 1;
        }
    }
    else if (!obj_scale_x_tween_running(enemy))
    {
        enemy->ai.waitTimer = params->litTime;
        steps->now = bob_omb_start_wander;
    }
}

/* Sits until the active bro is in its zone. */
void paratroopea_sit_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    s16 box[BOX_SIZE];

    if (room_find_able_bro(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[0]));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            steps->now = paratroopea_take_off;
    }
}

/* Dashes, then comes out of its shell. After that it wanders on if it is still in its home, else it goes
 * back. */
void troopea_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    if (!enemy_move_step_5(enemy))
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        enemy->ai.waitTimer = ENEMY_PARAMS(&enemy->ai, TroopeaParams)->homeWait[0];

        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_wait;
            steps->afterWait = troopea_leave_shell;
            steps->extra = enemy_start_stroll;
            steps->next = troopea_start_wander;
        }
        else
        {
            steps->now = enemy_wait;
            steps->afterWait = troopea_leave_shell;
            steps->extra = troopea_start_return;
        }
    }
}

/* Starts to come out of its shell. */
void troopea_leave_shell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct TroopeaParams *params = enemy->ai.rec;

    enemy->sprite->animSpeed = OF_MOOD(params->shrinkAnimSpeed, &enemy->ai);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    ENEMY_SHOW_ANIM(enemy, TROOPEA_ANIM_COME_OUT, 0);
    steps->now = troopea_leave_shell_wait;
}

/* Waits until it stands again; it is 18 pixels high then. */
void troopea_leave_shell_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->animTime >= 400)
    {
        enemy->boxHeight = PIXELS(18);
        ENEMY_SHOW_ANIM(enemy, TROOPEA_ANIM_COME_OUT, 7);
        enemy->state = OBJ_STATE_STILL;
        steps->now = steps->extra;
    }
}
