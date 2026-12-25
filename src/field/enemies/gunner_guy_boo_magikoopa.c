/* The Gunner Guy, the Boo and the Magikoopa on the map. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/gunner_guy_boo_magikoopa.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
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
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"

/* The room in which it does not shoot at once */
#define ROOM_GUNNER_GUY_WAITS 0x197

/* ==========================================================================
 * The Gunner Guy
 * ========================================================================== */

static inline void gunner_shot_stop(struct FieldObj *shot)
{
    shot->ai.steps.now = NULL;
}

/* The bit of FieldObjAi a Boo uses while it appears or vanishes: the change of its width has begun */
#define BOO_CHANGES_WIDTH(ai) ((ai)->bit2)

/* The first picture of the four of a pose (obj_set_dir_anim) */
enum BooPose
{
    BOO_FLOATS = 0,
    BOO_HIDES_FACE = 4
};

enum MagikoopaPose
{
    MAGIKOOPA_RAISES_WAND = 4,
    MAGIKOOPA_SWINGS_WAND = 8,
    MAGIKOOPA_HOLDS_WAND = 12
};

enum SpellAnim
{
    SPELL_ANIM_FLIES = 12,
    SPELL_ANIM_FAILS
};

/* Turns the object to the side on which its target, (dx, dy) away, is farther off */
#define TURN_TO_TARGET(obj, absX, absY, down)                \
    absX = dx;                                               \
    if (dx < 0)                                              \
        absX = -dx;                                          \
                                                             \
    absY = dy;                                               \
    if (dy < 0)                                              \
        absY = -dy;                                          \
    if (absX > absY)                                         \
    {                                                        \
        (obj)->sprite->anim = DIR4_RIGHT;                    \
        (obj)->sprite->oam.flipX = dx >> 31;                 \
        (obj)->dir = dx < 0 ? DIR8_LEFT : DIR8_RIGHT;        \
    }                                                        \
    else                                                     \
    {                                                        \
        (obj)->sprite->anim = dy >= 0 ? DIR4_DOWN : DIR4_UP; \
        down = dy >= 0 ? DIR8_DOWN : DIR8_UP;                \
        (obj)->dir = down;                                   \
    }

void gunner_guy_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *shot = enemy->u.enemy.body;
    s32 flipX;
    struct Sprite *sprite;
    const struct GunnerGuySensor *sensor;

    enemy->u.enemy.startsWithBody = 1;

    if (enemy->sprite->anim == GUN_DOWN)
    {
        SET_BOX(enemy, PIXELS(10), PIXELS(16), PIXELS(10));
    }

    gunner_guy_load_params(enemy);
    enemy->state = OBJ_STATE_PLAY;
    enemy->u.enemy.hidesBodyForBattle = 1;
    gunner_shot_init(shot);

    sprite = enemy->sprite;
    sensor = enemy->ai.sensor;
    flipX = sensor->flipX;
    sprite->oam.flipX = flipX;
    GUN_DIRECTION(&enemy->ai) = enemy->sprite->anim;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.index = RANDOM(4);
    gunner_shot_stop(shot);

    enemy->ai.state = gunner_guy_run;
    enemy->ai.steps.now = gunner_guy_watch;

    if (room->room == ROOM_GUNNER_GUY_WAITS)
    {
        enemy->ai.waitTimer = 15;
        enemy->ai.steps.now = enemy_wait;
        enemy->ai.steps.afterWait = gunner_guy_watch;
    }
}

/* The Gunner Guy and its shot run at the same time. */
void gunner_guy_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *shot = enemy->u.enemy.body;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *shotAi = &shot->ai;

    ai->steps.now(room, enemy, &ai->steps);
    if (shotAi->steps.now == NULL)
        return;

    shotAi->steps.now(room, shot, &shotAi->steps);

    if (!OBJ_CALL(shot, stopAtTiles) && !shot->disabled && shot->active &&
        enemy_body_blocked(room, shot, shot->posX, shot->posY, OBJ_Z(shot), 1, 0) == 0)
    {
        return;
    }

    shotAi->steps.now = NULL;
    shot->stoppedByTiles = 1;
    gunner_shot_hide(shot);
    gunner_guy_rest(enemy, &ai->steps);
}

/* Beside the cannon it would miss the bro, so it moves after them; else it shoots. */
void gunner_guy_watch(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    u8 broIndex;

    if (room_find_able_bro(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        if (gunner_guy_bro_beside(enemy, bro))
        {
            steps->now = gunner_guy_start_follow;
            return;
        }

        broIndex = !broIndex;
        bro = room_entry(room, broIndex);
        if (bro->active & bro->u.bro.meetsEnemies && gunner_guy_bro_beside(enemy, bro))
        {
            steps->now = gunner_guy_start_follow;
            return;
        }

        if (enemy->u.enemy.body->ai.steps.now == 0)
            steps->now = gunner_guy_start_shot;
    }
}

void gunner_guy_start_shot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);

    switch (GUN_DIRECTION(&enemy->ai))
    {
    case GUN_SIDEWAYS:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_SHOOT_SIDEWAYS, -1, NULL, 0);
        break;
    case GUN_DOWN:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_SHOOT_DOWN, -1, NULL, 0);
        break;
    }

    sprite_step_anim(enemy->sprite);
    ai->index = RANDOM(4);
    steps->now = gunner_guy_shoot;
}

/* Follows the other bro when the active one is not beside the Gunner Guy, and gives up when neither is. */
#define GUNNER_GUY_CHOOSE_BRO(room, enemy, bro, broIndex, steps) \
    {                                                            \
        if (!gunner_guy_bro_beside(enemy, bro))                  \
        {                                                        \
            broIndex = !broIndex;                                \
            bro = room_entry(room, broIndex);                    \
            if (!((bro)->active & (bro)->u.bro.meetsEnemies))    \
            {                                                    \
                (steps)->now = gunner_guy_watch;                 \
                return;                                          \
            }                                                    \
                                                                 \
            if (!gunner_guy_bro_beside(enemy, bro))              \
            {                                                    \
                (steps)->now = gunner_guy_watch;                 \
                return;                                          \
            }                                                    \
        }                                                        \
    }

/* Along the axis on which it does not shoot */
void gunner_guy_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *bro;

    if (!room_find_able_bro(room, &broIndex))
    {
        steps->now = gunner_guy_watch;
        return;
    }

    bro = room_entry(room, broIndex);

    switch (GUN_DIRECTION(&enemy->ai))
    {
    case GUN_SIDEWAYS:
        GUNNER_GUY_CHOOSE_BRO(room, enemy, bro, broIndex, steps);
        break;
    case GUN_DOWN:
        GUNNER_GUY_CHOOSE_BRO(room, enemy, bro, broIndex, steps);
        break;
    }

    switch (GUN_DIRECTION(ai))
    {
    case GUN_SIDEWAYS:
        if (enemy->posY <= bro->posY)
            enemy->speedY = wander->speed[ai->index];
        else
            enemy->speedY = -wander->speed[ai->index];

        enemy->posY += enemy->speedY;
        break;

    case GUN_DOWN:
        if (bro->posY > enemy->posY)
        {
            if (enemy->posX <= bro->posX)
                enemy->speedX = wander->speed[ai->index];
            else
                enemy->speedX = -wander->speed[ai->index];

            enemy->posX += enemy->speedX;
        }
        break;
    }
}

void gunner_guy_load_params(struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &ai->params.wander;
    struct FieldObjAi *shotAi = &enemy->u.enemy.body->ai;
    struct FieldObjShot *shotParams = &shotAi->params.shot;
    u16 *params = ai->rec;
    s8 *bytes;

    CpuCopy16(params, wander->speed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;
    params = (u16 *)bytes;

    CpuCopy16(params, shotParams->speed, 8);
    params += 4;
    CpuCopy16(params, shotParams->fallSpeed, 8);
    params += 4;
    CpuCopy16(params, shotParams->fallingSpeed, 8);
    params += 4;

    bytes = (s8 *)params;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

void gunner_guy_rest(struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->allowsActions = 1;
    enemy->sprite->flags.mode = ANIM_LOOP;
    enemy->state = OBJ_STATE_PLAY;
    ENEMY_SHOW_ANIM(enemy, GUN_DIRECTION(&enemy->ai), -1);
    ENEMY_WAIT(&enemy->ai, steps, RANDOM_OF(wander->wait, 4), gunner_guy_watch);
}

void gunner_shot_init(struct FieldObj *shot)
{
    shot->state = OBJ_STATE_TURN_PLAY;
    shot->sprite->animSpeed = ANIM_SPEED(1);
    ENEMY_SHOW_ANIM(shot, GUNNER_GUY_ANIM_SHOT, -1);
    SET_BODY_BOX(shot, PIXELS(8), PIXELS(6), PIXELS(6));
    shot->stoppedByTiles = 1;
    shot->airborne = 0;
    shot->allowsActions = 0;
    shot->activeOffscreen = 0;
    shot->hasShadow = 1;
}

/* `kind`: 0 comes down after a while, 1 flies straight on. `direction` is also used where the number is just
 * 0 or 1. */
void gunner_shot_launch(struct FieldObj *shot, u8 kind)
{
    struct FieldObjAi *gunnerAi = &shot->u.enemy.body->ai;
    struct FieldObjShot *params = &shot->ai.params.shot;
    struct FieldObj *gunner;
    s32 direction;
    u32 speed;
    s32 height;

    if (kind == 0)
    {
        shot->moveStartOffset = shot->gravity = RANDOM_OF(params->fallSpeed, 4);
        speed = RANDOM_OF(params->fallingSpeed, 4);
    }
    else if (kind == 1)
    {
        speed = RANDOM_OF(params->speed, 4);
    }

    direction = gunnerAi->hopHeight;
    switch (direction)
    {
    case GUN_SIDEWAYS:
        gunner = shot->u.enemy.body;
        if (gunner->sprite->oam.flipX)
        {
            obj_place(shot, gunner->posX - PIXELS(20), gunner->posY, OBJ_Z(gunner) + PIXELS(11), 1,
                      direction);
            shot->speedX = -speed;
            shot->speedY = direction;
        }
        else
        {
            height = PIXELS(11);
            obj_place(shot, gunner->posX + PIXELS(20), gunner->posY, gunner->posZ + height + gunner->zOffset,
                      1, direction);
            shot->speedX = speed;
            shot->speedY = direction;
        }
        break;

    case GUN_DOWN:
        height = PIXELS(11);
        obj_place(shot, shot->u.enemy.body->posX, shot->u.enemy.body->posY + PIXELS(8),
                  shot->u.enemy.body->posZ + height + shot->u.enemy.body->zOffset, direction, 0);
        shot->speedX = 0;
        shot->speedY = speed;
        break;
    }

    shot->sprite->animSpeed = ANIM_SPEED(1);
    shot->state = OBJ_STATE_PLAY;
    obj_set_active(shot, 1);
    obj_set_visible(shot, 1);
}

#define SET_REACH(toLeft, toRight, toTop, toBottom) \
    {                                               \
        left = PIXELS(toLeft);                      \
        right = PIXELS(toRight);                    \
        up = PIXELS(toTop);                         \
        down = PIXELS(toBottom);                    \
        above = PIXELS(4);                          \
        below = 0;                                  \
    }

/* Whether the bro is within 100 pixels before the barrel. */
bool gunner_guy_bro_ahead_unused(struct Room *room, struct FieldObj *enemy, struct FieldObj *bro)
{
    /* how far the box reaches to each side */
    s32 left;
    s32 right;
    s32 up;
    s32 down;
    s32 above;
    s32 below;

    DIV(enemy->posX, ONE_PIXEL);
    DIV(enemy->posY, ONE_PIXEL);
    DIV(OBJ_Z(enemy), ONE_PIXEL);
    DIV(bro->posX, ONE_PIXEL);
    DIV(bro->posY, ONE_PIXEL);
    DIV(OBJ_Z(bro), ONE_PIXEL);

    switch (GUN_DIRECTION(&enemy->ai))
    {
    case GUN_SIDEWAYS:
        if (enemy->sprite->oam.flipX)
        {
            SET_REACH(100, 0, 4, 4);
        }
        else
        {
            SET_REACH(0, 100, 4, 4);
        }
        break;

    case GUN_DOWN:
        SET_REACH(4, 4, 0, 100);
        break;
    }

    if (enemy->posX + right >= bro->posX && enemy->posX - left <= bro->posX &&
        enemy->posY + down >= bro->posY && enemy->posY - up <= bro->posY &&
        OBJ_Z(enemy) + above >= OBJ_Z(bro) && OBJ_Z(enemy) - below <= OBJ_Z(bro))
    {
        return true;
    }

    return false;
}

/* Whether the bro is beside the cannon, so that it cannot hit them. */
bool gunner_guy_bro_beside(struct FieldObj *enemy, struct FieldObj *bro)
{
    const struct GunnerGuySensor *sensor = enemy->ai.sensor;

    if (GUN_DIRECTION(&enemy->ai) == GUN_SIDEWAYS)
    {
        if (sensor->kind == 1)
        {
            u16 half = DIV(enemy->tileBoxWidth, 2);

            if (enemy->posX - half <= bro->posX && enemy->posX + half >= bro->posX)
                return true;
        }
    }
    else if (GUN_DIRECTION(&enemy->ai) == GUN_DOWN && sensor->kind == 1)
    {
        if (enemy->posY >= bro->posY && enemy->posY - enemy->tileBoxDepth <= bro->posY)
            return true;
    }

    return false;
}

/* ==========================================================================
 * The Boo
 * ========================================================================== */

/* It stops as soon as the bro looks at it; the longer it has chased, the longer it will hide its face. */
void boo_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct BooSensor *sensor = enemy->ai.sensor;
    struct FieldObj *target;
    s16 box[BOX_SIZE];
    s32 dx;
    s32 dy;
    s32 absX;
    s32 absY;
    s32 z;
    s32 down;
    u16 speed;
    u8 relative = MOVE_ABSOLUTE;

    switch (enemy_bros_in_home(room, enemy, 0))
    {
    case ZONE_HIT_NONE:
        boo_change_visibility(enemy, 1);
        return;
    case ZONE_HIT_BOTH:
        target = room->front;
        break;
    case ZONE_HIT_MARIO:
        target = room->entries[0];
        break;
    case ZONE_HIT_LUIGI:
        target = room->entries[1];
        break;
    }

    if (PIXELS(sensor->minHeight) > OBJ_Z(target) || PIXELS(sensor->maxHeight) < OBJ_Z(target))
    {
        boo_change_visibility(enemy, 1);
        return;
    }

    dx = target->posX - enemy->posX;
    dy = target->posY - enemy->posY;
    TURN_TO_TARGET(enemy, absX, absY, down);

    /* the longer the chase, the longer it hides */
    if (boo_is_seen(enemy, target))
    {
        if (ai->timer >= ENEMY_PARAMS(ai, BooParams)->chaseTime)
        {
            ai->index += ENEMY_PARAMS(ai, BooParams)->moodStep;
            if (ai->index > ENEMY_PARAMS(ai, BooParams)->maxMood)
                ai->index = ENEMY_PARAMS(ai, BooParams)->maxMood;
        }

        ai->timer = 0;
        boo_play_pose(enemy, BOO_HIDES_FACE);
        steps->now = boo_hide_face;
        return;
    }

    /* faster when the bro is near; lower as well */
    enemy->heading = vector_heading(target->posX - enemy->posX, target->posY - enemy->posY);
    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, nearReach));
    box[BOX_LEFT] = -box[BOX_LEFT];
    box[BOX_TOP] = -box[BOX_TOP];
    if (obj_reaches(box, enemy, target, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT))
        speed = enemy->arcStep;
    else
        speed = enemy->moveSpeed;

    if ((s32)enemy_distance_xy(target, enemy) <= CELLS(2))
        z = OBJ_Z(target) + PIXELS(8);
    else
        z = OBJ_Z(target) + PIXELS(41);

    enemy_start_move_xyz(enemy, target->posX, target->posY, z, speed, relative);
    enemy_move_step_xyz(enemy);
    ai->timer++;
}

void boo_lurk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BooSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 absX;
    s32 absY;
    s32 down;
    u8 pick;

    if (enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
        return;

    bro = enemy_target_bro(room);
    if (PIXELS(sensor->minHeight) > OBJ_Z(bro) || PIXELS(sensor->maxHeight) < OBJ_Z(bro))
        return;

    pick = RANDOM(4);
    enemy->moveStartX = enemy->moveSpeed = wander->speed[pick];
    enemy->arcStep = *(wander->jumpSpeed + pick);
    enemy->gravity = (s16) * (wander->jumpGravity + pick);

    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    TURN_TO_TARGET(enemy, absX, absY, down);

    sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
    obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
    boo_change_visibility(enemy, 0);
}

/* It grows from a line to its full width. */
void boo_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &ai->params.wander;

    if (!BOO_CHANGES_WIDTH(&enemy->ai))
    {
        obj_set_visible(enemy, 1);
        obj_tween_scale_x(enemy, TWEEN_TIMED, 0, FIXED(1), RANDOM_OF(wander->wait, 4));
        obj_step_tweens(enemy);
        BOO_CHANGES_WIDTH(&enemy->ai) = 1;
    }

    if (obj_scale_x_tween_running(enemy) == 0)
    {
        obj_stop_scale_x_tween(enemy);
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->solidToBros = 1;
        BOO_CHANGES_WIDTH(&enemy->ai) = 0;
        steps->now = boo_chase;
    }
}

void boo_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BooParams *params;

    if (!BOO_CHANGES_WIDTH(&enemy->ai))
    {
        obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 16, RANDOM_OF(wander->wait, 4));
        obj_step_tweens(enemy);
        BOO_CHANGES_WIDTH(&enemy->ai) = 1;
    }

    if (obj_scale_x_tween_running(enemy) == 0)
    {
        obj_stop_scale_x_tween(enemy);
        obj_set_visible(enemy, 0);

        enemy->posX = enemy->ai.homeX;
        enemy->posY = enemy->ai.homeY;
        enemy->posZ = enemy->ai.homeZ;
        enemy->zOffset = enemy->ai.homeZOffset;
        params = enemy->ai.rec;
        enemy->ai.index = params->startMood;

        enemy->touchable = 0;
        enemy->stoppedByBros = 0;
        enemy->solidToBros = 0;
        BOO_CHANGES_WIDTH(&enemy->ai) = 0;
        steps->now = boo_lurk;
    }
}

void boo_load_params(struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 *params = enemy->ai.rec;
    s8 *bytes;

    CpuCopy16(params, wander->speed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;
    params = (u16 *)bytes;

    CpuCopy16(params, wander->jumpSpeed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

/* A bro close to the Boo sees it when facing it while the Boo looks elsewhere, or diagonally towards it. */
#define BOO_SEEN_CLOSE(boo, bro, side, isBefore, before, behind) \
    {                                                            \
        if ((boo)->dir != side && (bro)->dir == side)            \
            return 1;                                            \
                                                                 \
        if (isBefore)                                            \
        {                                                        \
            if ((bro)->dir == before)                            \
                return 1;                                        \
        }                                                        \
        else if ((bro)->dir == behind)                           \
        {                                                        \
            return 1;                                            \
        }                                                        \
    }

/* Whether the bro is near and looks at the Boo. Beyond 48 pixels what counts is whether it lies in the bro's
 * quadrant. */
bool boo_is_seen(struct FieldObj *boo, struct FieldObj *bro)
{
    s16 reach[BOX_SIZE];
    s32 broX = bro->posX;
    s32 broY = bro->posY;
    s32 booX = boo->posX;
    s32 booY = boo->posY;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 dist;
    s32 pastFirst; /* how far the Boo is inside what the bro sees, from its two edges */
    s32 beforeLast;

    enemy_load_box(reach, boo, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    reach[BOX_LEFT] = -reach[BOX_LEFT];
    reach[BOX_TOP] = -reach[BOX_TOP];
    if (obj_reaches(reach, boo, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) == 0)
        return false;

    dx = broX - booX;
    absDx = dx < 0 ? -dx : dx;
    dy = broY - booY;
    if (absDx >= (dy < 0 ? -dy : dy))
    {
        dist = dx;
        if ((dist < 0 ? -dist : dist) <= CELLS(3))
        {
            if (dist < 0)
            {
                BOO_SEEN_CLOSE(boo, bro, DIR8_RIGHT, broY >= booY, DIR8_UP_RIGHT, DIR8_DOWN_RIGHT);
            }
            else
            {
                BOO_SEEN_CLOSE(boo, bro, DIR8_LEFT, broY >= booY, DIR8_UP_LEFT, DIR8_DOWN_LEFT);
            }
        }
        else
        {
            dist = bro->posX - boo->posX;

            if (dist < 0)
                dist = -dist;
            pastFirst = broY - bro->boxDepth - dist;
            pastFirst = booY - pastFirst;
            beforeLast = bro->posY + dist;
            beforeLast -= booY;

            if (dx < 0)
            {
                return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_RIGHT, DIR8_UP_RIGHT,
                                              DIR8_DOWN_RIGHT);
            }

            return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_LEFT, DIR8_UP_LEFT,
                                          DIR8_DOWN_LEFT);
        }
    }
    else
    {
        dist = dy;
        if ((dist < 0 ? -dist : dist) <= CELLS(3))
        {
            if (dy < 0)
            {
                BOO_SEEN_CLOSE(boo, bro, DIR8_DOWN, broX >= booX, DIR8_DOWN_LEFT, DIR8_DOWN_RIGHT);
            }
            else
            {
                BOO_SEEN_CLOSE(boo, bro, DIR8_UP, broX >= booX, DIR8_UP_LEFT, DIR8_UP_RIGHT);
            }
        }
        else
        {
            if (dy < 0)
                dist = -dy;

            pastFirst = broX - DIV(bro->boxWidth, 2) - dist;
            pastFirst = booX - pastFirst;
            beforeLast = DIV(bro->boxWidth, 2) + broX + dist;
            beforeLast -= booX;

            if (dy < 0)
            {
                return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_DOWN, DIR8_DOWN_LEFT,
                                              DIR8_DOWN_RIGHT);
            }

            return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_UP, DIR8_UP_LEFT, DIR8_UP_RIGHT);
        }
    }

    return false;
}

/* ==========================================================================
 * The Magikoopa
 * ========================================================================== */

/* FieldObjAi.timer of a Magikoopa that casts a spell (magikoopa_wave_wand, then magikoopa_run_spell) */
enum CastPhase
{
    CAST_RAISES_WAND, /* also what magikoopa_play_cast shows */
    CAST_SWINGS_WAND,
    CAST_HOLDS_WAND, /* until the spell leaves the wand */
    SPELL_RISES,
    SPELL_AIMS, /* these two in every frame: the spell follows the bro */
    SPELL_FOLLOWS,
    SPELL_FLIES_STRAIGHT,
    SPELL_FAILS = 0x400,
    SPELL_FAILED
};

/* Where the spell leaves the wand of a Magikoopa which faces `facing`. To the right and down the place
 * depends on whether the spell is one that flies (rightY and downY: -6, 0) or fails (0, 10). */
#define WAND_PLACE(facing, enemy, x, y, rightY, downY) \
    switch (facing)                                    \
    {                                                  \
    case DIR4_UP:                                      \
        x = (enemy)->posX - PIXELS(6);                 \
        y = (enemy)->posY - PIXELS(21);                \
        break;                                         \
                                                       \
    case DIR4_RIGHT:                                   \
        x = (enemy)->posX + PIXELS(18);                \
        y = (enemy)->posY + PIXELS(rightY);            \
        break;                                         \
                                                       \
    case DIR4_DOWN:                                    \
        x = (enemy)->posX + PIXELS(5);                 \
        y = (enemy)->posY + PIXELS(downY);             \
        break;                                         \
                                                       \
    case DIR4_LEFT:                                    \
        x = (enemy)->posX - PIXELS(18);                \
        y = (enemy)->posY;                             \
        break;                                         \
    }

void magikoopa_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 broIndex;

    if (room_find_able_bro(room, &broIndex))
    {
        struct FieldObj *target = *(room->entries + broIndex);

        if (magikoopa_sees(enemy, target))
        {
            s32 aimX;
            s32 aimY;
            s32 z;

            if ((RANDOM(100) & 1) != 0)
            {
                WAND_PLACE(DIV(vector_dir8(target->posX - enemy->posX, target->posY - enemy->posY), 2), enemy,
                           aimX, aimY, -6, 0);
            }
            else
            {
                /* not halved: for most directions the place stays unset */
                WAND_PLACE(vector_dir8(target->posX - enemy->posX, target->posY - enemy->posY), enemy, aimX,
                           aimY, 0, 10);
            }

            z = OBJ_Z(enemy) + PIXELS(3);
            if (!(u8)enemy_body_blocked(room, enemy->u.enemy.body, aimX, aimY, z, 1, NULL))
            {
                magikoopa_play_cast(room, enemy, CAST_RAISES_WAND, 1);
                ai->timer = CAST_RAISES_WAND;
                steps->now = magikoopa_wave_wand;
                return;
            }
        }
    }

    if (enemy_move_step_4(enemy) == 0)
    {
        u16 length = RANDOM_OF(wander->length, 2);
        s16 speed = wander->speed[RANDOM(4)];

        enemy_wander_straight(enemy, length, speed);
    }
}

void magikoopa_wave_wand(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    switch (enemy->ai.timer)
    {
    case CAST_RAISES_WAND:
        if (enemy->sprite->flags.animDone)
        {
            magikoopa_play_cast(room, enemy, CAST_SWINGS_WAND, 1);
            enemy->ai.timer++;
        }
        break;

    case CAST_SWINGS_WAND:
        if (enemy->sprite->flags.animDone)
        {
            magikoopa_play_cast(room, enemy, CAST_HOLDS_WAND, 1);
            enemy->ai.timer++;
        }
        break;

    case CAST_HOLDS_WAND:
        if (enemy->sprite->animTime >= 96)
        {
            enemy->allowsActions = 0;
            enemy->u.enemy.body->allowsActions = 0;
            enemy->state = OBJ_STATE_STILL;
            steps->now = magikoopa_run_spell;
        }
        break;
    }
}

/* What the Magikoopa conjures up: its body */
#define SPELL(enemy) ((enemy)->u.enemy.body)

/* The bro was away from the Magikoopa since the spell was sent */
#define SPELL_LEFT_BEHIND(ai) ((ai)->bit4)

/* Sends the spell from the place of `from` straight at the target, a pixel a frame */
#define SPELL_FLY_AT(enemy, target, from) \
    dx = (target)->posX - (from)->posX;   \
    dy = (target)->posY - (from)->posY;   \
    dist = SQRT(dx * dx + dy * dy) / 256; \
    SPELL(enemy)->speedX = DIV(dx, dist); \
    SPELL(enemy)->speedY = DIV(dy, dist)

/* Below this scale the spell stops shrinking and ends */
#define SPELL_LAST_SCALE 0xA0

/* AI_STOPPED_X, AI_STOPPED_Y: the spell is as narrow and as low as it gets */
#define SPELL_STOP_SHRINKING(enemy, ai)                   \
    if (SPELL(enemy)->sprite->scaleX <= SPELL_LAST_SCALE) \
    {                                                     \
        obj_stop_scale_x_tween(SPELL(enemy));             \
        AI_STOPPED_X(ai) = 1;                             \
    }                                                     \
                                                          \
    if (SPELL(enemy)->sprite->scaleY <= SPELL_LAST_SCALE) \
    {                                                     \
        obj_stop_scale_y_tween(SPELL(enemy));             \
        AI_STOPPED_Y(ai) = 1;                             \
    }

/* It hit something or has shrunk */
#define SPELL_IS_OVER(enemy, ai) \
    (!SPELL(enemy)->active || SPELL(enemy)->disabled || (AI_STOPPED_X(ai) && AI_STOPPED_Y(ai)))

/* The spell is over: the Magikoopa waits, then strolls on */
#define SPELL_END(enemy, ai, wander, steps)                                    \
    AI_STOPPED_Y(ai) = 0;                                                      \
    AI_STOPPED_X(ai) = 0;                                                      \
    obj_place(SPELL(enemy), (enemy)->posX, (enemy)->posY, OBJ_Z(enemy), 1, 0); \
    obj_set_active(SPELL(enemy), 0);                                           \
    obj_set_visible(SPELL(enemy), 0);                                          \
    (ai)->waitTimer = RANDOM_OF((wander)->wait, 4);                            \
    (steps)->now = enemy_wait;                                                 \
    (steps)->afterWait = enemy_start_stroll;                                   \
    (ai)->steps.next = magikoopa_wander

/* Six in ten spells fail. The others rise, then follow the bro and shrink. Once the bro was away from the
 * Magikoopa and comes near it again, the spell flies straight on. It ends when it has shrunk. */
void magikoopa_run_spell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    struct FieldObj *target;
    s16 box[BOX_SIZE];
    s32 dx;
    s32 dy;
    s32 dist;
    s32 z;
    s16 scale;
    struct FieldObj *spell;
    u8 relative = MOVE_ABSOLUTE;

    ai = &enemy->ai;
    wander = &SPELL(enemy)->ai.params.wander;
    target = room->front;

    switch (enemy->ai.timer)
    {
    case CAST_HOLDS_WAND:
        if ((u32)RANDOM(100) < 60)
        {
            struct FieldObj *failed;

            magikoopa_place_spell(enemy, 0);

            obj_tween_scale_x(SPELL(enemy), TWEEN_TIMED, 0, FIXED(1), 1);
            obj_tween_scale_y(SPELL(enemy), TWEEN_TIMED, 0, FIXED(1), 1);
            obj_step_tweens(SPELL(enemy));
            obj_stop_scale_x_tween(SPELL(enemy));
            obj_stop_scale_y_tween(SPELL(enemy));
            SPELL(enemy)->state = OBJ_STATE_TURN_PLAY;
            SPELL(enemy)->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);

            failed = SPELL(enemy);
            failed->solidToBros = 0;
            failed->touchable = 0;
            failed->stoppedByBros = 0;
            SPELL(enemy)->hasShadow = 0;
            enemy->ai.timer = SPELL_FAILS;
        }
        else
        {
            struct FieldObj *whole = SPELL(enemy);

            whole->solidToBros = 1;
            whole->touchable = 1;
            whole->stoppedByBros = 1;

            magikoopa_place_spell(enemy, 1);
            SPELL(enemy)->hasShadow = 1;
            scale = spell_scale(3);
            obj_tween_scale_x(SPELL(enemy), TWEEN_TIMED, 0, scale, 1);
            obj_tween_scale_y(SPELL(enemy), TWEEN_TIMED, 0, scale, 1);
            obj_step_tweens(SPELL(enemy));
            obj_stop_scale_x_tween(SPELL(enemy));
            obj_stop_scale_y_tween(SPELL(enemy));

            SPELL(enemy)->moveStepZ = RANDOM_OF(wander->jumpSpeed, 4);
            SPELL(enemy)->gravity = (s16)RANDOM_OF(wander->jumpGravity, 4);
            SPELL(enemy)->state = OBJ_STATE_STILL;
            SPELL_FLY_AT(enemy, target, enemy);
            enemy->ai.timer++;
        }
        break;

    case SPELL_RISES:
        spell = SPELL(enemy);
        spell->posX += spell->speedX;
        spell->posY += spell->speedY;
        spell->zOffset += spell->moveStepZ;

        spell->moveStepZ -= spell->gravity;
        if (SPELL(enemy)->moveStepZ <= 0)
        {
            /* at the top it starts to shrink and hangs in the air for a while */
            obj_tween_scale_x(SPELL(enemy), TWEEN_TIMED, 0, 5, spell_scale(3) / 2);
            obj_tween_scale_y(SPELL(enemy), TWEEN_TIMED, 0, 5, spell_scale(3) / 2);

            enemy->ai.index = 30;
            SPELL(enemy)->state = OBJ_STATE_TURN_PLAY;
            SPELL(enemy)->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);

            enemy->ai.waitTimer = RANDOM_OF(wander->wait, 4);
            steps->now = enemy_wait;
            steps->afterWait = magikoopa_run_spell;
            SPELL(enemy)->moveDestX = room->front->posX;
            SPELL(enemy)->moveDestY = room->front->posY;
            enemy->ai.timer++;
        }
        break;

    case SPELL_AIMS:
        /* at the place where the bro was at first, a twentieth of the way on to where he is now */
        dx = SPELL(enemy)->moveDestX + (target->posX - SPELL(enemy)->moveDestX) / 20;
        dy = SPELL(enemy)->moveDestY + (target->posY - SPELL(enemy)->moveDestY) / 20;
        z = OBJ_Z(target) + PIXELS(15);

        enemy_start_move_xyz(SPELL(enemy), dx, dy, z, RANDOM_OF(wander->speed, 4), relative);
        if (SPELL(enemy)->speedX == 0 || SPELL(enemy)->speedY == 0)
        {
            dx = target->posX - SPELL(enemy)->posX;
            dy = target->posY - SPELL(enemy)->posY;
            dist = SQRT(dx * dx + dy * dy) / 256;

            if (SPELL(enemy)->speedX == 0)
                SPELL(enemy)->speedX = DIV(dx, dist);
            if (SPELL(enemy)->speedY == 0)
                SPELL(enemy)->speedY = DIV(dy, dist);
        }
        else
        {
            SPELL(enemy)->speedX -= DIV(SPELL(enemy)->speedY, 2); /* probably meant to be speedX */
            SPELL(enemy)->speedY -= DIV(SPELL(enemy)->speedY, 2);
        }

        ai->timer++;

    case SPELL_FOLLOWS:
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, nearReach));
        box[BOX_LEFT] = -box[BOX_LEFT];
        box[BOX_TOP] = -box[BOX_TOP];

        if (!SPELL_LEFT_BEHIND(ai))
        {
            if (!obj_reaches(box, enemy, target, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT))
                SPELL_LEFT_BEHIND(ai) = 1;
        }
        else if (obj_reaches(box, enemy, target, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) && ai->index == 0)
        {
            SPELL_FLY_AT(enemy, target, SPELL(enemy));
            SPELL_LEFT_BEHIND(ai) = 0;
            ai->timer++;
            return;
        }

        SPELL(enemy)->posX += SPELL(enemy)->speedX;
        SPELL(enemy)->posY += SPELL(enemy)->speedY;
        SPELL(enemy)->zOffset += SPELL(enemy)->moveStepZ;

        obj_step_tweens(SPELL(enemy));
        SPELL_STOP_SHRINKING(enemy, ai);
        if (SPELL_IS_OVER(enemy, ai))
        {
            SPELL_END(enemy, ai, wander, steps);
            return;
        }

        if (ai->index != 0)
            ai->index--;
        ai->timer--;
        break;

    case SPELL_FLIES_STRAIGHT:
        spell = SPELL(enemy);
        spell->posX += spell->speedX;
        spell->posY += spell->speedY;
        obj_step_tweens(spell);

        SPELL_STOP_SHRINKING(enemy, ai);
        if (SPELL_IS_OVER(enemy, ai))
        {
            enemy->allowsActions = 1;
            SPELL_END(enemy, ai, wander, steps);
            return;
        }
        break;

    case SPELL_FAILS:
        if (SPELL(enemy)->sprite->flags.animDone)
        {
            obj_set_visible(SPELL(enemy), 0);
            obj_set_active(SPELL(enemy), 0);
            enemy->ai.waitTimer = 15;
            steps->afterWait = steps->now;
            steps->now = enemy_wait;
            enemy->ai.timer++;
        }
        break;

    case SPELL_FAILED:
        magikoopa_play_cast(room, enemy, CAST_HOLDS_WAND, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->flags.mode = ANIM_LOOP;
        enemy->ai.waitTimer = 60;
        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        enemy->ai.steps.next = magikoopa_wander;
        break;
    }

    /* the scale is the Magikoopa's, not the spell's */
    SPELL(enemy)->boxWidth = spell_box_width(enemy->sprite->scaleY);
    SPELL(enemy)->boxHeight = spell_box_height(enemy->sprite->scaleY);
    SPELL(enemy)->boxDepth = spell_box_depth(enemy->sprite->scaleY);
}

void magikoopa_spell_init(struct FieldObj *spell)
{
    struct FieldObjWander *wander = &spell->ai.params.wander;
    struct MagikoopaParams *params;

    obj_place(spell, spell->u.enemy.body->posX, spell->u.enemy.body->posY, OBJ_Z(spell->u.enemy.body), 1, 0);
    spell->state = OBJ_STATE_TURN_PLAY;
    sprite_set_anim(spell->sprite, SPELL_ANIM_FLIES, -1, NULL, 0);
    spell->stoppedByTiles = 1;
    spell->airborne = 0;
    spell->followsFloor = 0;
    spell->activeOffscreen = 0;
    spell->shadowKind = SHADOW_SMALL;
    spell->hasShadow = 1;

    params = spell->ai.rec;
    CpuCopy16(params->bodyJumpSpeed, wander->jumpSpeed, 8);
    wander->jumpGravity[0] = params->bodyJumpGravity[0];
    wander->jumpGravity[1] = params->bodyJumpGravity[1];
    wander->jumpGravity[2] = params->bodyJumpGravity[2];
    wander->jumpGravity[3] = params->bodyJumpGravity[3];

    wander->animSpeed[0] = params->bodyAnimSpeed[0];
    wander->animSpeed[1] = params->bodyAnimSpeed[1];
    wander->animSpeed[2] = params->bodyAnimSpeed[2];
    wander->animSpeed[3] = params->bodyAnimSpeed[3];

    wander->wait[0] = params->bodyWait[0];
    wander->wait[1] = params->bodyWait[1];
    wander->wait[2] = params->bodyWait[2];
    wander->wait[3] = params->bodyWait[3];
    CpuCopy16(params->bodySpeed, wander->speed, 8);
}

void magikoopa_play_cast(struct Room *room, struct FieldObj *enemy, u16 phase, u8 turns)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 absDx;
    s32 absDy;
    u32 pose;
    s32 down;

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    enemy->state = OBJ_STATE_PLAY;

    if (turns)
    {
        struct FieldObj *target = enemy_target_bro(room);
        s32 dx = target->posX - enemy->posX;
        s32 dy = target->posY - enemy->posY;

        TURN_TO_TARGET(enemy, absDx, absDy, down);
    }

    switch (phase)
    {
    case CAST_RAISES_WAND:
        pose = OBJ_ANIM_DIR(enemy);
        pose += MAGIKOOPA_RAISES_WAND;
        break;

    case CAST_SWINGS_WAND:
        pose = OBJ_ANIM_DIR(enemy);
        pose += MAGIKOOPA_SWINGS_WAND;
        break;

    case CAST_HOLDS_WAND:
        pose = OBJ_ANIM_DIR(enemy);
        pose += MAGIKOOPA_HOLDS_WAND;
        break;

    default:
        return;
    }

    obj_set_dir_anim(enemy, pose, 0);
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
}

/* Puts the spell in front of the wand and shows it. */
void magikoopa_place_spell(struct FieldObj *enemy, u8 flies)
{
    struct FieldObj *spell = enemy->u.enemy.body;
    s32 x;
    s32 y;

    if (flies)
    {
        WAND_PLACE(OBJ_ANIM_DIR(enemy), enemy, x, y, -6, 0);
    }
    else
    {
        WAND_PLACE(OBJ_ANIM_DIR(enemy), enemy, x, y, 0, 10);
    }

    obj_place(spell, x, y, OBJ_Z(enemy) + PIXELS(6), 1, 0);

    if (flies)
        sprite_set_anim(spell->sprite, SPELL_ANIM_FLIES, -1, NULL, 0);
    else
        sprite_set_anim(spell->sprite, SPELL_ANIM_FAILS, -1, NULL, 0);

    sprite_step_anim(spell->sprite);
    obj_set_active(spell, 1);
    obj_set_visible(spell, 1);
}

/* The larger the spell is drawn, the larger its box */
#define RETURN_BY_SCALE(scale, a, b, c, d, e, f, g) \
    {                                               \
        if (scale <= 208)                           \
            return a;                               \
        if (scale <= 256)                           \
            return b;                               \
        if (scale <= 304)                           \
            return c;                               \
        if (scale <= 352)                           \
            return d;                               \
        if (scale <= 400)                           \
            return e;                               \
        if (scale <= 448)                           \
            return f;                               \
        if (scale <= 512)                           \
            return g;                               \
        return 0;                                   \
    }

u32 spell_box_depth(s16 scale)
{
    RETURN_BY_SCALE(scale, PIXELS(4), PIXELS(6), PIXELS(6), PIXELS(7), PIXELS(8), PIXELS(8), PIXELS(10));
}

u32 spell_box_height(s16 scale)
{
    RETURN_BY_SCALE(scale, PIXELS(5), PIXELS(7), PIXELS(9), PIXELS(11), PIXELS(12), PIXELS(13), PIXELS(15));
}

u32 spell_box_width(s16 scale)
{
    RETURN_BY_SCALE(scale, PIXELS(8), PIXELS(10), PIXELS(10), PIXELS(12), PIXELS(12), PIXELS(18), PIXELS(20));
}

s16 spell_scale(s8 kind)
{
    if (kind == 0)
        return FIXED(1);
    if (kind == 1)
        return FIXED(1.5);
    if (kind > 1)
        return 352;
    return 16;
}

/* Its sensor box lies in front of it. */
bool magikoopa_sees(struct FieldObj *enemy, struct FieldObj *bro)
{
    s16 box[BOX_SIZE];

    enemy_load_box_mirrored(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    return obj_reaches(box, enemy, bro, 48, 48) != 0;
}

void magikoopa_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;

    enemy_load_wander_raw(enemy);
    magikoopa_spell_init(enemy->u.enemy.body);
    enemy->u.enemy.hidesBodyForBattle = 1;

    enemy->ai.index = 0;
    enemy->ai.ready = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_stroll;
    enemy->ai.steps.next = magikoopa_wander;
}

/* ==========================================================================
 * The Boo
 * ========================================================================== */

void boo_change_visibility(struct FieldObj *enemy, u8 vanishes)
{
    enemy->blinkMode = 0;
    enemy->blinkTimer = 0;

    if (!vanishes)
        enemy->ai.steps.now = boo_appear;
    else
        enemy->ai.steps.now = boo_vanish;
}

static inline u8 bro_dir(struct FieldObj *bro)
{
    return bro->dir;
}

/* Whether a bro who is not close looks at the Boo: straight ahead when it is well inside what he sees there,
 * else also diagonally past the edge it is near to. */
bool boo_bro_faces_quadrant(struct FieldObj *bro, s32 pastFirst, s32 beforeLast, u8 ahead, u8 first, u8 last)
{
    s32 edge = PIXELS(bro->spriteHeight);

    if (pastFirst <= edge)
    {
        if (beforeLast <= edge)
        {
            if (bro_dir(bro) == ahead || bro_dir(bro) == first || bro_dir(bro) == last)
                return true;
        }
        else if (bro_dir(bro) == first)
        {
            return true;
        }
    }
    else if (beforeLast <= edge)
    {
        if (bro_dir(bro) == last)
            return true;
    }
    else if (bro_dir(bro) == ahead)
    {
        return true;
    }

    return false;
}

void boo_play_pose(struct FieldObj *enemy, u8 pose)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, pose + OBJ_ANIM_DIR(enemy), 0);
}

void boo_hide_face(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
    {
        boo_change_visibility(enemy, 1);
    }
    else if (!boo_is_seen(enemy, room->front))
    {
        enemy->ai.waitTimer = enemy->ai.index;
        steps->now = boo_hide_face_wait;
        steps->afterWait = boo_start_chase;
    }
}

void boo_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    boo_load_params(enemy);

    obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 16, 1);
    obj_step_tweens(enemy);
    obj_stop_scale_x_tween(enemy);
    obj_set_visible(enemy, 0);
    ENEMY_SET_HOME(enemy, &enemy->ai);

    enemy->ai.index = ENEMY_PARAMS(&enemy->ai, BooParams)->startMood;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = boo_lurk;
}

/* ==========================================================================
 * Short steps of the Gunner Guy and the Boo
 * ========================================================================== */

void gunner_shot_hide(struct FieldObj *shot)
{
    obj_set_active(shot, 0);
    obj_set_visible(shot, 0);
}

void gunner_guy_start_follow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    switch (GUN_DIRECTION(&enemy->ai))
    {
    case GUN_SIDEWAYS:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_FOLLOW_SIDEWAYS, -1, NULL, 0);
        break;
    case GUN_DOWN:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_FOLLOW_DOWN, -1, NULL, 0);
        break;
    }

    enemy->state = OBJ_STATE_PLAY;
    steps->now = gunner_guy_follow_bro;
}

/* A quarter of the shots drop out of the barrel and roll. */
void gunner_guy_shoot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *shot = enemy->u.enemy.body;
    u32 random;

    if (enemy->sprite->animTime >= 224)
    {
        enemy->state = OBJ_STATE_STILL;
        enemy->allowsActions = 0;
        shot->disabled = 0;

        random = mt19937_next();
        if ((u32)rand_below(1000, random) >= 250)
        {
            gunner_shot_launch(shot, 1);
            shot->ai.steps.now = gunner_shot_start_straight;
        }
        else
        {
            gunner_shot_launch(shot, 0);
            shot->ai.steps.now = gunner_shot_start_drop;
        }

        steps->now = gunner_guy_after_shot;
    }
}

void boo_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    boo_play_pose(enemy, BOO_FLOATS);
    steps->afterWait = boo_chase;
    boo_chase(room, enemy, steps);
}

void boo_hide_face_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
    {
        boo_change_visibility(enemy, 1);
    }
    else
    {
        enemy->ai.waitTimer--;
        if (enemy->ai.waitTimer == 0)
            steps->now = steps->afterWait;
    }
}

void gunner_shot_start_drop(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps)
{
    steps->now = gunner_shot_drop;
}

void gunner_shot_start_straight(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps)
{
    steps->now = gunner_shot_fly;
}

void gunner_guy_after_shot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;

    if (enemy->u.enemy.body == NULL)
    {
        steps->now = gunner_guy_watch;
    }
    else
    {
        room_find_able_bro(room, &broIndex);
        if (!gunner_guy_bro_beside(enemy, room_entry(room, broIndex)))
        {
            broIndex = broIndex == 0;
            if (!gunner_guy_bro_beside(enemy, room_entry(room, broIndex)))
                return;
        }

        steps->now = gunner_guy_start_follow;
    }
}

void gunner_shot_drop(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps)
{
    shot->zOffset -= shot->gravity;
    if (shot->zOffset <= 0)
    {
        shot->zOffset = 0;
        shot->stoppedByTiles = 0;
        steps->now = gunner_shot_roll;
    }
    else
    {
        shot->gravity += FIXED(0.125);
    }
}

void gunner_shot_fly(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps)
{
    shot->posX += shot->speedX;
    shot->posY += shot->speedY;
}

void gunner_shot_roll(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps)
{
    if (shot->zOffset >= ONE_PIXEL)
    {
        shot->gravity = shot->moveStartOffset;
        steps->now = gunner_shot_drop;
    }
    else
    {
        shot->posX += shot->speedX;
        shot->posY += shot->speedY;
    }
}
