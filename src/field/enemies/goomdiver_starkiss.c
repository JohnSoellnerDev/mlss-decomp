/* The Goomdiver, the Cheep Cheep and the Starkiss on the map. */

#include "global.h"
#include "enemy/enemy_hover.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/goomdiver_starkiss.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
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

#define GOOMDIVER_ANIM_BUBBLES 1 /* rise where it is going to come down */

enum StarkissAnim /* one for each side, but the heart */
{
    STARKISS_ANIM_WALK = 0,
    STARKISS_ANIM_LEAN = 4,
    STARKISS_ANIM_HOLD_KISS = 8,
    STARKISS_ANIM_KISS = 12,
    STARKISS_ANIM_BOB = 16,  /* it rests, or watches its heart */
    STARKISS_ANIM_HEART = 15 /* the number in the sprite */
};

/* ==========================================================================
 * The Goomdiver
 * ========================================================================== */

/* Behaviour 32: a Goomdiver; its body is the shadow that falls ahead of a bro. It is invisible until it
 * dives. */
void goomdiver_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    goomdiver_reset_body(enemy->u.enemy.body);

    enemy->state = OBJ_STATE_STILL;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    obj_set_visible(enemy, 0);
    enemy->hasShadow = 0;
    enemy->activeOffscreen = 1;

    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = goomdiver_wait;
}

/* Puts the shadow on the ground ahead of the running bro (further ahead when both bros are in the air), if
 * there is room. */
void goomdiver_mark(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->u.enemy.body->ai;
    struct FieldObj *body = enemy->u.enemy.body;
    s32 floor;
    s32 underside;
    s32 top;
    u8 broIndex = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;
    struct FieldObj *bro = room_entry(room, broIndex);

    if (room->front->action == BRO_SWIM && room->back->action == BRO_SWIM)
    {
        if (TILE_QUERY_CONST(enemy->map, bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, &floor,
                             &underside, &top, false, true)
                ->openTop)
        {
            return;
        }

        if (enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, floor,
                               1, NULL))
        {
            return;
        }

        obj_place(body, bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, floor, 1, 0);
    }
    else
    {
        if (TILE_QUERY_CONST(enemy->map, bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, &floor,
                             &underside, &top, false, true)
                ->openTop)
        {
            return;
        }

        if (enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, floor,
                               1, NULL))
        {
            return;
        }

        obj_place(body, bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, floor, 1, 0);
    }

    body->sprite->oam.flipY = 1;
    ai->homeY = bro->posY;

    enemy->u.enemy.body->stoppedByTiles = 0;
    obj_set_active(enemy->u.enemy.body, 1);
    obj_set_visible(enemy->u.enemy.body, 1);
    enemy->u.enemy.body->state = OBJ_STATE_PLAY;
    ENEMY_SHOW_ANIM(enemy->u.enemy.body, GOOMDIVER_ANIM_BUBBLES, -1);
    enemy->u.enemy.body->ai.vecY = enemy->u.enemy.body->prevSpriteY;
    ai->timer = 0;
    steps->now = goomdiver_mark_wait;
}

/* Appears high above the shadow and dives. */
void goomdiver_start_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    struct
    {
        const struct GoomdiverParams *params;
        const struct SharpeaSensor *sensor;
    } tables;
    struct FieldObj *bro;
    u8 broIndex;
    s32 dy;
    u8 blocked;

    broIndex = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;
    bro = room_entry(room, broIndex);
    enemy->posX = enemy->u.enemy.body->posX;
    enemy->posY = enemy->u.enemy.body->posY;
    enemy->posZ = enemy->u.enemy.body->posZ;

    dy = enemy->u.enemy.body->ai.homeY - bro->posY;
    if (dy >= 0)
    {
        dy += CELLS(10);
        enemy->zOffset = bro->zOffset + dy;
    }
    else
    {
        enemy->zOffset = bro->zOffset + CELLS(10);
    }

    tables.params = ai->rec;
    tables.sensor = ai->sensor;
    enemy->moveStepZ = *&tables.params->riseSpeed;
    ai->waitTimer = *&tables.params->fallDelay;

    blocked = enemy_cell_blocks(room, enemy->posX, enemy->posY, enemy->posZ, enemy->tileBoxHeight, 1, NULL);
    if (blocked != 0)
    {
        steps->now = goomdiver_start_return;
        return;
    }

    enemy->touchable = 1;
    enemy->stoppedByBros = 1;
    enemy->solidToBros = 1;
    obj_set_visible(enemy, 1);
    enemy->hasShadow = 1;
    ai->timer = *&tables.params->jumpTime;
    enemy->moveSpeed = *&tables.params->jumpSpeed;
    steps->now = goomdiver_dive;
}

/* ==========================================================================
 * The Cheep Cheep
 * ========================================================================== */

/* Moves the hovering height towards `target` above the ground, 0x60 a frame. */
static inline void cheep_cheep_hover(s32 *hoverZ, struct FieldObj *enemy, s32 target)
{
    s32 z;

    if (*hoverZ - enemy->posZ > target)
    {
        *hoverZ -= 96;
        z = enemy->posZ;
        if (*hoverZ - z > target)
            return;
        *hoverZ = z + target;
    }
    else
    {
        if (*hoverZ - enemy->posZ >= target)
            return;

        *hoverZ += 96;
        z = enemy->posZ;
        if (*hoverZ - z < target)
            return;
        *hoverZ = z + PIXELS(32);
    }
}

/* Runs the current step and lets the Cheep Cheep bob 32 pixels above the ground, except while it hops. */
void cheep_cheep_run(struct Room *room, struct FieldObj *enemy)
{
    EnemyStep current;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    current = enemy->ai.steps.now;
    if (current != cheep_cheep_start_hop && current != cheep_cheep_hop)
    {
        enemy->zOffset = (enemy->pivotZ - enemy->posZ) + SINE(enemy->arcPos) * 2;
        ENEMY_BOB_ADVANCE(enemy);
        cheep_cheep_hover(&enemy->pivotZ, enemy, CELLS(2));
    }
}

/* Starts a wandering move near the bro. */
void cheep_cheep_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 mood = RANDOM(4);
    struct FieldObj *bro = enemy_target_bro(room);
    u16 distance = RANDOM_OF(wander->length, 2);

    enemy_wander_to(room, enemy, bro, distance, *(wander->speed + mood), wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    steps->now = cheep_cheep_wander;
}

/* Wanders and looks for the active bro every lookInterval frames; one in its sight and near enough
 * (chaseReach) is chased. */
void cheep_cheep_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 box[BOX_SIZE];
    u8 broIndex;

    if (enemy->ai.timer == 0)
    {
        if (room_find_able_bro(room, &broIndex))
        {
            struct FieldObj *bro = room_entry(room, broIndex);

            enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8,
                                    OFFSET_OF(struct CheepCheepParams, chaseReach));
            if (obj_reaches(box, enemy, bro, 2047, S16_MAX) != 0 && cheep_cheep_sees_bro(room, enemy))
            {
                steps->now = cheep_cheep_start_chase;
                return;
            }
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }

    if (!enemy_move_step_4(enemy))
    {
        ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), cheep_cheep_start_wander);
    }
}

/* Heads for where the bro is now, for chaseTime frames. */
void cheep_cheep_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed;

    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy->sprite->animSpeed = OF_MOOD(params->chaseAnimSpeed, ai);
    speed = OF_MOOD(params->chaseSpeed, ai);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    ai->waitTimer = OF_MOOD(params->chaseTime, ai);
    steps->now = cheep_cheep_chase;
}

/* Chases until the bro gets out of hopReach, then hops at them. */
void cheep_cheep_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro;

    s16 box[BOX_SIZE];

    bro = enemy_target_bro(room);
    enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8, OFFSET_OF(struct CheepCheepParams, hopReach));
    if (obj_reaches(box, enemy, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) == 0)
    {
        steps->now = cheep_cheep_start_hop;
    }
    else
    {
        u16 *counter = &ai->waitTimer;
        int value = *counter - 1;

        *counter = value;
        if ((u16)value != 0 && enemy_move_step_5(enemy))
            return;
        steps->now = cheep_cheep_start_chase;
    }
}

/* Hops at the bro; the starting point is kept as the home to come back to. */
void cheep_cheep_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.rec;
    u8 height;
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed = OF_MOOD(params->hopSpeed, ai);

    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    height = OF_MOOD(params->hopHeight, ai);
    enemy_start_leap_z(enemy, OBJ_Z(enemy) + PIXELS(height), speed, 0, 0);
    height = DIV(speed_dir8(&enemy->speedX, &enemy->speedY), 2);
    if (DIV(enemy->dir, 2) != height)
        obj_set_dir_anim(enemy, height, 0);

    enemy->state = OBJ_STATE_STILL;
    ENEMY_SET_HOME(enemy, ai);
    steps->now = cheep_cheep_hop;
}

void cheep_cheep_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.rec;

    u16 speed;

    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    speed = OF_MOOD(params->homeSpeed, ai);
    enemy_start_move_xyz(enemy, ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, speed, MOVE_ABSOLUTE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = params->homeAnimSpeed[0];
    steps->now = cheep_cheep_return;
}

/* ==========================================================================
 * The Starkiss
 * ========================================================================== */

/* Starts a wandering move near the bro. */
void starkiss_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 mood = RANDOM(4);

    enemy_wander_to(room, enemy, enemy_target_bro(room), (u16) * (wander->length + mood), wander->speed[mood],
                    wander->stepXChance, wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    enemy->sprite->flags.mode = ANIM_LOOP;
    steps->now = starkiss_wander;
}

/* Wanders and looks for the active bro every lookInterval frames. After a move it stands still, in 40 of 100
 * cases for a longer time with an animation of its own. */
void starkiss_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *params = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    u32 roll;

    if (enemy->ai.timer == 0)
    {
        if (starkiss_sees_bro(room, enemy))
        {
            steps->now = starkiss_notice;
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

    roll = RANDOM(100);
    if (roll > 59)
    {
        ai->waitTimer = RANDOM_OF(((const struct StarkissParams *)ai->rec)->wait, 4);
        obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + STARKISS_ANIM_BOB, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->flags.mode = ANIM_LOOP;
    }
    else
    {
        ai->waitTimer = RANDOM_OF(wander->wait, 4);
        obj_reload_anim(enemy);
        enemy->state = OBJ_STATE_STILL;
    }

    /* enemy_wait counts ai.waitTimer down, then switches to out[3] */
    steps->now = enemy_wait;
    steps->afterWait = starkiss_start_wander;
}

/* Has seen a bro: picks a mood and strikes a pose. */
void starkiss_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct StarkissParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + STARKISS_ANIM_LEAN, 0);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = OF_MOOD(params->poseAnimSpeed, &enemy->ai);
    enemy->ai.ready = 1;
    enemy->allowsActions = 0;
    steps->now = starkiss_pose;
}

/* Holds the pose for poseTime frames, then turns to the bro and starts to blow a kiss. */
void starkiss_pose(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct StarkissParams *params = enemy->ai.rec;

    s32 down;

    if (enemy->ai.ready != 0)
    {
        if (enemy->sprite->flags.animDone)
        {
            enemy->ai.waitTimer = OF_MOOD(params->poseTime, &enemy->ai);
            obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + STARKISS_ANIM_HOLD_KISS, 0);
            enemy->sprite->flags.mode = ANIM_LOOP;
            enemy->ai.ready = 0;
        }
    }
    else if (--enemy->ai.waitTimer == 0)
    {
        struct FieldObj *bro = enemy_target_bro(room);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;

        if (axis_length(dx) > axis_length(dy))
        {
            enemy->sprite->anim = DIR4_RIGHT;
            enemy->sprite->oam.flipX = dx >> 31;
            enemy->dir = dx < 0 ? 6 : 2;
        }
        else
        {
            /* dy >= 0: down (direction 4, sprite row 2), else up (0) */
            enemy->sprite->anim = dy >= 0 ? DIR4_DOWN : DIR4_UP;
            down = dy >= 0 ? 4 : 0;
            enemy->dir = down;
        }

        obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + STARKISS_ANIM_KISS, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        steps->now = starkiss_release_heart;
    }
}

/* At the end of the animation the heart (its body) appears in front of it and starts to circle. */
void starkiss_release_heart(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *params = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *body = enemy->u.enemy.body;

    if (!enemy->sprite->flags.animDone)
        return;

    starkiss_place_heart(body);

    switch (DIV(enemy->dir, 2))
    {
    case DIR4_UP:
        obj_place(body, enemy->posX, enemy->posY - enemy->boxDepth, OBJ_Z(enemy) + PIXELS(8), 1, 0);
        break;
    case DIR4_RIGHT:
        obj_place(body, enemy->posX + PIXELS(10), enemy->posY, OBJ_Z(enemy) + PIXELS(8), 1, 0);
        break;
    case DIR4_DOWN:
        obj_place(body, enemy->posX, enemy->posY, OBJ_Z(enemy) + PIXELS(8), 1, 0);
        break;
    case DIR4_LEFT:
        obj_place(body, enemy->posX - PIXELS(10), enemy->posY, OBJ_Z(enemy) + PIXELS(8), 1, 0);
        break;
    }

    obj_set_active(body, 1);
    obj_set_visible(body, 1);
    body->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);

    /* swing: centre where the body is, radii and angles from zero */
    body->pivotX = body->posX;
    body->pivotY = body->posY;
    body->pivotZ = body->posZ;

    body->arcPos = 0;
    body->arcAngle = 0;
    body->scaleXStep = FIXED(1);
    body->scaleYStep = FIXED(1.5);

    body->rotationOffset = 0;
    body->rotationTarget = 0;
    body->stretchXStep = 192;
    body->stretchYStep = FIXED(1.25);

    ai->waitTimer = OF_MOOD(params->swingTime, ai);
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + STARKISS_ANIM_BOB, 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.mode = ANIM_LOOP;
    steps->now = starkiss_swing_heart;
}

/* The heart circles on an ellipse that grows and shrinks, and the middle of the ellipse follows the bro. When
 * it has hit one, or after swingTime, it goes back up; without an active bro the enemy just waits. */
void starkiss_swing_heart(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = false;
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *params = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObj *bro;
    u8 broIndex;
    u16 speed;
    s32 targetZ;
    s32 rateX;
    s32 rateY;

    /* no active brother: wait, then settle */
    if (!room_find_able_bro(room, &broIndex))
    {
        ENEMY_WAIT(&enemy->ai, steps, *(wander->wait + enemy->ai.index), starkiss_start_wander);
        return;
    }

    bro = room_entry(room, broIndex);

    /* the body touches a brother in state 5: fast turn rates, go on with the body step */
    if (objs_overlap_x_1(body, bro) && objs_overlap_y_1(body, bro) && bro->action == BRO_HAMMER_SWING)
    {
        body->stretchXStep = FIXED(5);
        body->stretchYStep = FIXED(5);
        body->stoppedByTiles = 0;
        steps->now = starkiss_star_rise;
    }
    else
    {
        /* target height and speed depend on whether a brother is in state 4 */
        if (room->front->action != BRO_SWIM && room->back->action != BRO_SWIM)
        {
            targetZ = OBJ_Z(room->front) + PIXELS(41);
            speed = OF_MOOD(params->returnSpeed, ai);
        }
        else
        {
            targetZ = OBJ_Z(room->front);
            speed = OF_MOOD(params->swingSpeed, ai);
        }

        /* the radius rates follow the speed and keep their sign */
        rateX = speed;
        if (body->scaleXStep < 0)
            rateX = -rateX;
        body->scaleXStep = rateX;
        rateY = speed + 128;

        if (body->scaleYStep < 0)
            rateY = -rateY;
        body->scaleYStep = rateY;

        /* the angle along the longer axis to the brother turns faster */
        if (axis_length(bro->posX - body->posX) >= axis_length(bro->posY - body->posY))
        {
            body->stretchXStep = FIXED(1.25);
            body->stretchYStep = 192;
        }
        else
        {
            body->stretchXStep = 192;
            body->stretchYStep = FIXED(1.25);
        }

        enemy_start_move_xyz(body, bro->posX, bro->posY, targetZ, speed, relative);

        /* move the centre along, then place the body on the ellipse around it */
        body->moveStepX = body->speedX;
        body->moveStepY = body->speedY;
        body->gravity = body->moveStepZ << 1;
        body->pivotX += body->moveStepX;
        body->pivotY += body->moveStepY;
        body->pivotZ += body->gravity;

        {
            s32 cosX = COSINE(body->rotationOffset / 256);
            s32 sinY = SINE(body->rotationTarget / 256);

            body->posX = body->pivotX + cosX * DIV(body->arcPos, 256);
            body->posY = body->pivotY + sinY * DIV(body->arcAngle, 256);
        }

        body->zOffset += body->gravity;
        body->rotationOffset = (((body->rotationOffset + body->stretchXStep) / 256) & 0xFF) << 8;
        body->rotationTarget = (((body->rotationTarget + body->stretchYStep) / 256) & 0xFF) << 8;

        /* the radii bounce between 0 and 22 * speed */
        body->arcPos += body->scaleXStep;
        if (body->arcPos < 0 || body->arcPos > speed * 22)
            body->scaleXMode = 1;

        body->arcAngle += body->scaleYStep;
        if (body->arcAngle < 0 || body->arcAngle > speed * 22)
            body->scaleYMode = 1;

        if (body->scaleXMode != 0)
        {
            body->scaleXStep = -body->scaleXStep;
            body->scaleXMode = 0;
        }

        if (body->scaleYMode != 0)
        {
            body->scaleYStep = -body->scaleYStep;
            body->scaleYMode = 0;
        }

        if (!body->active)
        {
            obj_set_visible(body, 0);
            enemy->allowsActions = 1;
            steps->now = starkiss_start_wander;
        }

        body->speedX = body->posX - body->prev.posX;
        body->speedY = body->posY - body->prev.posY;

        /* when the swing timer runs out: recentre the swing, reset radii, angles and rates */
        if (--ai->waitTimer != 0)
            return;

        body->pivotX = body->posX;
        body->pivotY = body->posY;
        body->arcPos = 0;
        body->arcAngle = 0;

        body->scaleXStep = FIXED(1);
        body->scaleYStep = FIXED(1);
        body->rotationOffset = 0;
        body->rotationTarget = 0;
        body->stretchXStep = FIXED(5);
        body->stretchYStep = FIXED(5);

        body->stoppedByTiles = 0;
        steps->now = starkiss_star_rise;
    }
}

/* The heart circles upwards around a fixed centre with a growing radius and disappears at a height of 320
 * pixels. */
void starkiss_star_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;
    s32 cos = COSINE(body->rotationOffset / 256);
    s32 sin = SINE(body->rotationTarget / 256);
    u16 step;

    body->posX = body->pivotX + cos * DIV(body->arcPos, 256);
    body->posY = body->pivotY + sin * DIV(body->arcAngle, 256);
    step = *(ENEMY_PARAMS(&body->ai, StarkissParams)->shrinkStep + body->ai.index);
    body->zOffset += step;
    body->scaleXStep = step;
    body->scaleYStep = step + 128;
    body->arcPos += body->scaleXStep;
    if (body->arcPos < 0 || body->arcPos > step + PIXELS(12))
        body->arcPos = step + PIXELS(12);

    body->arcAngle += body->scaleYStep;
    if (body->arcAngle < 0 || body->arcAngle > step + PIXELS(12))
        body->arcAngle = step + PIXELS(12);

    body->rotationOffset += body->stretchXStep;
    if (body->rotationOffset > PIXELS(255))
        body->rotationOffset = 0;

    body->rotationTarget += body->stretchYStep;
    if (body->rotationTarget > PIXELS(255))
        body->rotationTarget = 0;

    body->speedX = body->posX - body->prev.posX;
    body->speedY = body->posY - body->prev.posY;

    if (body->zOffset >= CELLS(20))
    {
        obj_set_active(body, 0);
        obj_set_visible(body, 0);
        enemy->allowsActions = 1;
        steps->now = starkiss_start_wander;
    }
}

/* Puts the heart next to the Starkiss, on the side it faces. */
void starkiss_place_heart(struct FieldObj *heart)
{
    struct FieldObj *enemy = heart->u.enemy.body;

    switch (OBJ_ANIM_DIR(enemy))
    {
    case DIR4_UP:
        obj_place(heart, enemy->posX, enemy->posY - heart->boxDepth, OBJ_Z(enemy) + PIXELS(9), 1, 0);
        break;
    case DIR4_RIGHT:
        obj_place(heart, enemy->posX + PIXELS(10), enemy->posY + PIXELS(5), OBJ_Z(enemy) + PIXELS(15), 1, 0);
        break;
    case DIR4_DOWN:
        obj_place(heart, enemy->posX, enemy->posY + PIXELS(3), OBJ_Z(enemy) + PIXELS(9), 1, 0);
        break;
    case DIR4_LEFT:
        obj_place(heart, enemy->posX - PIXELS(10), enemy->posY + PIXELS(5), OBJ_Z(enemy) + PIXELS(15), 1, 0);
        break;
    }
}

/* Whether the active bro is in the enemy's sight. */
bool starkiss_sees_bro(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObj *bro;

    if (!room_find_able_bro(room, &broIndex))
        return false;

    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    return obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]) != 0;
}

/* Behaviour 37: a Starkiss; its body is the heart it blows. */
void starkiss_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;

    enemy->u.enemy.body->allowsActions = 0;
    enemy_load_wander_raw(enemy);
    starkiss_reset_heart(enemy->u.enemy.body);
    enemy->ai.timer = 0;
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = starkiss_start_wander;
}

/* ==========================================================================
 * The Cheep Cheep
 * ========================================================================== */

/* Whether the active bro is in the enemy's sight. */
bool cheep_cheep_sees_bro(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObj *bro;

    if (!room_find_able_bro(room, &broIndex))
        return false;

    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (TOUCHES_BOX(box, enemy, bro))
        return true;
    return false;
}

/* Flies home, then waits and goes on wandering. */
void cheep_cheep_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct CheepCheepParams *params = enemy->ai.rec;

    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = OBJ_Z(enemy);
        enemy->arcPos = 0;
        ENEMY_WAIT(&enemy->ai, steps, OF_MOOD(params->homeWait, &enemy->ai), cheep_cheep_start_wander);
    }
}

/* Hops until it is back at the height it started from. */
void cheep_cheep_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;

    if (!enemy_leap_z_step(enemy))
    {
        enemy->pivotZ = OBJ_Z(enemy);
        enemy->arcPos = 0;
        steps->now = cheep_cheep_start_return;
    }
}

/* Behaviour 33: a Cheep Cheep. */
void cheep_cheep_start(struct Room *room, struct FieldObj *enemy)
{
    u16 timer;

    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = OBJ_Z(enemy);
    enemy->arcPos = 0;
    timer = 16;
    enemy->arcStep = timer;
    enemy->ai.timer = 0;
    enemy->ai.state = cheep_cheep_run;
    enemy->ai.steps.now = cheep_cheep_start_wander;
}

/* ==========================================================================
 * The Goomdiver, and the Starkiss's heart
 * ========================================================================== */

/* Lets the shadow lie anywhere and touch nothing. */
void goomdiver_reset_body(struct FieldObj *body)
{
    body->stoppedByTiles = 0;
    body->stoppedByBros = 0;
    body->touchable = 0;
    body->solidToBros = 0;
    body->hasShadow = 0;
}

void goomdiver_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.mode = ANIM_LOOP;
    enemy->moveStepZ = ENEMY_PARAMS(&enemy->ai, GoomdiverParams)->returnSpeed;
    steps->now = goomdiver_return;
}

/* Falls faster and faster until it is on the ground. */
void goomdiver_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->zOffset -= enemy->moveStepZ;
    enemy->u.enemy.body->ai.vecY = enemy->u.enemy.body->prevSpriteY;
    enemy->moveStepZ += enemy->ai.waitTimer;

    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        steps->now = goomdiver_start_return;
    }
}

/* Shows the shadow for 60 frames. */
void goomdiver_mark_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;

    body->spriteOfsY = -16;

    if (++body->ai.timer >= 60)
    {
        obj_set_active(enemy->u.enemy.body, 0);
        obj_set_visible(enemy->u.enemy.body, 0);
        steps->now = goomdiver_start_dive;
    }
}

/* Waits until a bro is in its zone. */
void goomdiver_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
    {
        u8 mood = RANDOM(4);
        const struct GoomdiverParams *params = enemy->ai.rec;

        enemy->ai.waitTimer = *(params->noticeTime + mood);
        enemy->ai.index = mood;
        enemy->state = OBJ_STATE_STILL;
        steps->now = goomdiver_mark;
    }
}

/* Puts the heart away and sets how it meets the map. */
void starkiss_reset_heart(struct FieldObj *body)
{
    obj_set_active(body, 0);
    obj_set_visible(body, 0);
    body->airborne = 0;
    body->followsFloor = 0;
    body->stoppedByTiles = 1;
    body->activeOffscreen = 1;
    body->shadowKind = SHADOW_SMALL;
    body->hasShadow = 1;
    sprite_set_anim(body->sprite, STARKISS_ANIM_HEART, -1, NULL, 0);
}

/* Goes up until it is off the screen. */
void goomdiver_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 offY;

    enemy->zOffset += enemy->moveStepZ;
    offY = enemy->prevSpriteY;
    if (offY < -enemy->spriteHeight)
    {
        enemy->touchable = 0;
        enemy->stoppedByBros = 0;
        enemy->solidToBros = 0;
        obj_set_visible(enemy, 0);
        enemy->hasShadow = 0;
        steps->now = goomdiver_wait;
    }
}
