/* The states of the enemies on the map, one group of functions per enemy; the others are in enemy_motion.c. */

#include "global.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/sensor.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "enemy/enemy_ai_states.h"
#include "field/obj_state.h"
#include "gfx/sprite_parts.h"
#include "text/text_window.h"
#include "enemy/enemy_hover.h"
#include "enemy/enemy_motion.h"
#include "struct/stack_arg.h"
#include "enemy/enemy_state.h"
#include "field/obj_flags.h"
#include "field/obj_entry_update.h"
#include "scene/zone_hits.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "field/obj_tweens.h"
#include "struct/room.h"
#include "struct/map_tile.h"

struct Room;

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
    {
        return;
    }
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
    obj_set_dir_anim(enemy, facing + 4, 0);
    ai->bit4 = 0;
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
        {
            obj_set_dir_anim(enemy, facing + 4, 0);
        }
        if (--ai->waitTimer == 0)
        {
            enemy_start_move_xyz(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16,
                                 bro->posZ + bro->zOffset, OF_MOOD(params->leapSpeed, ai), MOVE_ABSOLUTE);
            ai->homeX = enemy->posX;
            ai->homeY = enemy->posY;
            ai->homeZ = enemy->posZ;
            ai->homeZOffset = enemy->zOffset;
            ai->bit4 = 1;
        }
    }
    else if (enemy->ai.bit4)
    {
        if (!enemy_move_step_xyz(enemy))
        {
            steps->now = parabeanie_start_return;
        }
    }
}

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
            if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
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
    {
        return;
    }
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
    {
        obj_set_dir_anim(enemy, facing, 0);
    }
    ai->index = RANDOM(4);
    ai->waitTimer = OF_MOOD(params->noticeTime, ai);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->noticeAnimSpeed, ai);
    sprite_set_anim(enemy->sprite, 3, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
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
    sprite_set_anim(enemy->sprite, 3, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->sprite->animSpeed = OF_MOOD(params->walkAnimSpeed, &enemy->ai);
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    enemy->state = OBJ_STATE_PLAY;
    bro = enemy_target_bro(room);
    enemy->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->sprite, 3, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    speed = OF_MOOD(params->walkSpeed, ai);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
    ai->ready = 0;
    ai->bit4 = 0;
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
        if (enemy->sprite->flags.bits.animDone && --enemy->ai.waitTimer == 0)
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
        if (!point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = tanoomba_start_return;
            return;
        }
        if (!find_active_entry(room, &broIndex))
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
        if (ai->bit4)
        {
            enemy->state = OBJ_STATE_TURN_WALK;
            obj_set_dir_anim(enemy, UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2),
                             0);
            speed = OF_MOOD(params->dashSpeed, ai);
        }
        else
        {
            enemy->state = OBJ_STATE_PLAY;
            sprite_set_anim(enemy->sprite, 3, -1, NULL, 0);
            sprite_step_anim(enemy->sprite);
            speed = OF_MOOD(params->walkSpeed, ai);
        }
        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        enemy_start_move(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16, speed,
                         MOVE_ABSOLUTE);
        ai->bit4 = !ai->bit4;
        ai->waitTimer = OF_MOOD(params->walkTime, ai);
    }
    enemy_move_step_5(enemy);
}

struct FieldObj;

struct Room;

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

/* tanoomba_sees_bro without the test for NULL. */
static inline u8 bob_omb_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!find_active_entry(room, &broIndex))
    {
        return 0;
    }
    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (!TOUCHES_BOX(box, enemy, bro))
    {
        return 0;
    }
    if (out)
    {
        *out = bro;
    }
    return 1;
}

/* Starts a wandering move near the bro; with its fuse lit (ai.bit4) it runs fast. */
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
    if (enemy->ai.bit4)
    {
        enemy->state = OBJ_STATE_WALK;
        enemy->sprite->animSpeed = OF_MOOD(params->litAnimSpeed, &enemy->ai);
        speed = OF_MOOD(params->litSpeed, &enemy->ai);
        distance = RANDOM_OF(params->litLength, 2);
        stepXChance = params->litStepXChance;
        stepYChance = params->litStepYChance;
        firstAnim = 4;
    }
    else
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->sprite->animSpeed = *(wander->animSpeed + enemy->ai.index);
        speed = *(wander->speed + enemy->ai.index);
        distance = RANDOM_OF(wander->length, 2);
        stepXChance = enemy->ai.params.wander.stepXChance;
        stepYChance = enemy->ai.params.wander.stepYChance;
        firstAnim = 0;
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

    if (!ai->bit4)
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
    if (ai->bit4)
    {
        if (--ai->waitTimer == 0)
        {
            enemy->state = OBJ_STATE_WALK;
            obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
            ai->homeZOffset = params->litPause;
            ai->bit4 = 0;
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
    if (!ai->bit4 && ai->homeZOffset == 0 && (u8)RANDOM(100) < params->litChance)
    {
        enemy->state = OBJ_STATE_WALK;
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + 4, 0);
        ai->bit4 = 1;
        steps->now = bob_omb_start_swell;
    }
    else if (ai->bit4)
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
        {
            return;
        }
        if (!find_active_entry(room, &broIndex))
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
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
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

    enemy->sprite->animSpeed = DIV((s16)enemy->scaleXStart, 0x100);
    enemy->scaleXStart += enemy->scaleXStep;
    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_PLAY;
        /* facing / 2 */
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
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
    enemy->ai.bit4 = 0;
    enemy->ai.homeZOffset = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = bob_omb_start_wander;
}

/* Whether the active bro is in the enemy's sight; they go to *out, which may be NULL. */
u8 tanoomba_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!find_active_entry(room, &broIndex))
    {
        return 0;
    }
    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (!TOUCHES_BOX(box, enemy, bro))
    {
        return 0;
    }
    if (out)
    {
        *out = bro;
    }
    return 1;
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
    if (enemy->sprite->flags.bits.animDone && --enemy->ai.waitTimer == 0)
    {
        steps->now = tanoomba_start_chase;
    }
}

/* Behaviour 21: a Tanoomba. */
void tanoomba_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = tanoomba_start_wander;
}

/* Flies home, then waits and goes on wandering. */
void parabeanie_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParabeanieParams *params = enemy->ai.rec;
    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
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
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->ai.timer = 0;
    enemy->ai.state = parabeanie_run;
    enemy->ai.steps.now = parabeanie_start_wander;
}

/* Unused: picks one of the four moods. */
void lakipea_pick_mood(struct FieldObj *enemy)
{
    const struct LakipeaParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    enemy->sprite->animSpeed = OF_MOOD(params->followAnimSpeed, &enemy->ai);
    enemy->ai.waitTimer = OF_MOOD(((const struct LakipeaParams *)enemy->ai.rec)->wait, &enemy->ai);
    enemy->ai.steps.now = lakipea_wait_throw;
}

/* Whether `target` is behind one of the enemy's barriers, seen from the enemy. */
u8 sharpea_behind_barrier(struct FieldObj *enemy, struct FieldObj *bro)
{
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    u8 count = sensor->barrierCount;
    u8 i;
    s16 box[BOX_SIZE];

    for (i = 0; i < count; i++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[i]));
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            return 1;
        }
    }
    return 0;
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
    sprite_set_anim(enemy->sprite, 3, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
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

/* Rises to its hovering height, faster and faster. */
void paratroopea_take_off_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->zOffset += PIXELS(1);
    if (enemy->posZ + enemy->zOffset >= enemy->moveDestZ)
    {
        enemy->ai.state = paratroopea_run;
        steps->now = paratroopea_start_wander;
    }
}

/* Sits down on the ground. */
void paratroopea_sit(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    sprite_set_anim(enemy->sprite, enemy->sprite->anim, 2, NULL, 0);
    sprite_step_anim(enemy->sprite);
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
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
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
        {
            enemy->zOffset = 0;
        }
        else
        {
            enemy->moveStepZ += enemy->gravity;
        }
    }
    if (--ai->waitTimer == 0)
    {
        enemy->u.enemy.unk33E_3 = 0;
        steps->now = steps->next;
    }
}

/* Rises above the bro. */
void paratroopea_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_xyz(enemy))
    {
        steps->now = paratroopea_start_strike;
    }
}

/* Whether the active bro is in the enemy's sight; they go to *out, which may be NULL. */
u8 troopea_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!find_active_entry(room, &broIndex))
    {
        return 0;
    }
    bro = room_entry(room, broIndex);
    if (out)
    {
        *out = bro;
    }
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (TOUCHES_BOX(box, enemy, bro))
    {
        return 1;
    }
    return 0;
}

/* Walks back until it is in its home or can get no further. */
void troopea_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    if (!point_in_box(box, enemy, box[BOX_ABOVE], box[BOX_BELOW]) && enemy_move_step_5(enemy))
    {
        return;
    }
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
    if (enemy->sprite->flags.bits.animDone)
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
    enemy->moveSpeed = 0x200;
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
            obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 0x100, params->shrinkTime);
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

    if (find_active_entry(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[0]));
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            steps->now = paratroopea_take_off;
        }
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
        enemy->ai.waitTimer = ((const struct TroopeaParams *)enemy->ai.rec)->homeWait[0];
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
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
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_set_anim(enemy->sprite, 5, 0, NULL, 0);
    sprite_step_anim(enemy->sprite);
    steps->now = troopea_leave_shell_wait;
}

/* Waits until it stands again; it is 18 pixels high then. */
void troopea_leave_shell_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->animTime > 0x18F)
    {
        enemy->boxHeight = PIXELS(18);
        sprite_set_anim(enemy->sprite, 5, 7, NULL, 0);
        sprite_step_anim(enemy->sprite);
        enemy->state = OBJ_STATE_STILL;
        steps->now = steps->extra;
    }
}

/* Wanders until the active bro is in its sight. */
void spiny_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (find_active_entry(room, &broIndex))
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = room_entry(room, broIndex);
        const struct SpinyParams *params = enemy->ai.rec;

        ENEMY_BOX_TO_PIXELS(box, params->sight);
        if (TOUCHES_BOX(box, enemy, bro))
        {
            enemy->ai.state = spiny_enter_chase;
            enemy->ai.nextState = spiny_chase;
        }
    }
}

/* Turns to the bro. Once ready it dashes if they are close enough (attack), else it goes back to wandering. */
void spiny_chase(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct EnemySteps *steps = &enemy->ai.steps;
    u8 broIndex;

    steps->now(room, enemy, steps);
    if (!enemy->ai.ready)
        return;

    if (find_active_entry(room, &broIndex))
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = room_entry(room, broIndex);
        const s8 *edge = &((const struct SpinyParams *)enemy->ai.rec)->attack.left;

        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, bro))
        {
            enemy->ai.state = spiny_dash;
            enemy->ai.nextState = spiny_enter_wander;
            steps->now = enemy_start_dash;
            enemy->ai.steps.next = enemy_start_dash;
            return;
        }
    }
    ai->state = spiny_enter_wander;
}

/* Dashes until the move is over or something stops it. */
void spiny_dash(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.ready || (enemy->ai.bit2 & enemy->ai.bit3))
    {
        enemy->ai.state = enemy->ai.nextState;
    }
}

/* Loads the parameters of the chase and changes to ai.nextState. */
void spiny_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, PARAM_INDEX(struct SpinyParams, chaseGroups));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, 4, 0);
    enemy->ai.state(room, enemy);
}

void spiny_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->ai.state = spiny_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    spiny_wander(room, enemy);
}

/* Behaviour 25: a Spiny that dashes at the bros. */
void spiny_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    spiny_enter_wander(room, enemy);
}

/* Hangs in its tree until the active bro is in its zone, then lets go. */
void pestnut_wait_hidden(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    if (find_active_entry(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s16 box[BOX_SIZE];
        const struct HuntSensor *sensor = enemy->ai.sensor;

        TILE_BOX_TO_PIXELS(box, sensor->zone);
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            enemy_load_packed_wander(enemy, 0);
            enemy->shadowKind = 1;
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
    if (enemy->sprite->flags.bits.animDone)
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
        if (find_active_entry(room, &broIndex))
        {
            const struct HuntSensor *zone = enemy->ai.sensor;
            struct FieldObj *bro = room_entry(room, broIndex);
            s16 box[BOX_SIZE];

            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            TILE_BOX_TO_PIXELS(box, zone->nextZone);
            if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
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

    if (!find_active_entry(room, &broIndex))
    {
        broIndex = room->leader;
    }
    bro = room_entry(room, broIndex);
    dir = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (dir != enemy->dir)
    {
        obj_set_dir(enemy, dir);
    }
    steps = &ai->steps;
    steps->now(room, enemy, steps);
    if (ai->ready)
    {
        const struct HuntSensor *sensor = ai->sensor;
        s16 box[BOX_SIZE];

        bro = room_entry(room, broIndex);
        TILE_BOX_TO_PIXELS(box, sensor->nextZone);
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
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
    body->shadowKind = 1;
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
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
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

        if (find_active_entry(room, &broIndex))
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
    u8 found;
    register struct Room *own asm("r6");

    found = find_active_entry(room, &broIndex);
    own = room;
    if (found == 0)
    {
        ENEMY_WAIT(&enemy->ai, steps, RANDOM_OF(wander->wait, 4), chuck_guy_start_wander);
    }
    else if (--enemy->ai.waitTimer == 0)
    {
        enemy->ai.index = RANDOM(4);
        steps->now = chuck_guy_start_throw;
    }
    else
    {
        struct FieldObj *bro = *(own->entries + broIndex);
        u8 *facing = &broIndex;
        s32 (*div)(s32, s32) = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        s32 dir;

        dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
        *facing = div(dir, 2);
        if (DIV(enemy->dir, 2) != broIndex)
        {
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
    obj_place(body, enemy->posX, enemy->posY, (enemy->posZ + enemy->zOffset) + PIXELS(24), 1, 0);
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL))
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
        enemy->sprite->anim = 4;
        enemy->sprite->oam.bits.flipX = dx >> 31;
    }
    else
    {
        enemy->sprite->anim = (dy >= 0) ? 5 : 3;
        enemy->sprite->oam.bits.flipX = 0;
    }
    obj_reload_anim(enemy);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = OF_MOOD(params->jumpAnimSpeed, ai);
    steps->now = chuck_guy_wind_up;
}

/* Throws the body: it flies over the bro to the point as far behind them as the Chuck Guy is in front. */
void chuck_guy_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = FALSE;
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
    {
        targetZ = room->back->posZ + room->back->zOffset + PIXELS(54);
    }
    else
    {
        targetZ = room->front->posZ + PIXELS(24);
    }
    speed = OF_MOOD(params->chaseSpeed, ai);
    dx = mirrorX - enemy->posX;
    dy = mirrorY - enemy->posY;
    enemy_start_move_xyz(body, mirrorX, mirrorY, targetZ, speed, relative);
    if (axis_length(dx) > axis_length(dy))
    {
        enemy->sprite->anim = 4;
        enemy->sprite->oam.bits.flipX = dx >> 31;
    }
    else
    {
        enemy->sprite->anim = dy >= 0 ? 5 : 3;
        enemy->sprite->oam.bits.flipX = 0;
    }
    sprite_set_anim(enemy->sprite, enemy->sprite->anim, 1, NULL, 0);
    enemy->state = OBJ_STATE_STILL;
    body->sprite->anim = enemy->sprite->anim + 3;
    body->sprite->oam.bits.flipX = enemy->sprite->oam.bits.flipX;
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

    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = OBJ_STATE_STILL;
    }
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
                s32 bz = body->posZ + body->zOffset;

                if (bz + body->boxHeight >= other->posZ + other->zOffset &&
                    bz <= other->posZ + other->zOffset + other->boxHeight)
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
    if (enemy->sprite->frame == 0 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        steps->now = chuck_guy_throw;
    }
}

/* Starts a dash at the active bro, or at the leader if none is active. */
void pestnut_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    if (!find_active_entry(room, &broIndex))
    {
        broIndex = room->leader;
    }
    bro = room_entry(room, broIndex);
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
    if (enemy_check_move(room, enemy) == 1)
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
        obj_set_dir_anim(enemy, 6, 0);
        obj_set_anim_speed(enemy, 0x10);
        enemy->state = OBJ_STATE_PLAY;
        steps->now = pestnut_start_leave;
    }
}

/* Behaviour 26: a Pestnut. */
void pestnut_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    obj_set_dir_anim(enemy, 5, 0);
    enemy->state = OBJ_STATE_STILL;
    enemy->blockedByOpenTop = 0;
    enemy->usesUpperFloor = 0;
    enemy->moveStopsAtObjs = 1;
    pestnut_wait_hidden(room, enemy);
}

/* Wanders and looks for the active bro every lookInterval frames. */
void laser_snifit_wander(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *bodyAi = &enemy->u.enemy.body->ai;
    struct EnemySteps *steps;

    steps = &enemy->ai.steps;
    steps->now(room, enemy, steps);
    steps = &bodyAi->steps;
    if (steps->now != NULL)
    {
        steps->now(room, enemy, steps);
    }
    if (enemy->ai.timer == 0)
    {
        u8 broIndex;
        if (find_active_entry(room, &broIndex))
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

    if (!find_active_entry(room, &broIndex))
    {
        broIndex = room->leader;
    }
    bro = room_entry(room, broIndex);
    dir = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (dir != enemy->dir)
    {
        obj_set_dir(enemy, dir);
    }
    steps = &ai->steps;
    steps->now(room, enemy, steps);
    if (bodyAi->steps.now != NULL)
    {
        bodyAi->steps.now(room, enemy, &bodyAi->steps);
    }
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
    if (point_in_box(areaBox, enemy, BOX_ANY_HEIGHT, 0))
    {
        enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    }
    else
    {
        enemy->ai.ready = 1;
    }
    if (bodyAi->steps.now != NULL)
    {
        bodyAi->steps.now(room, enemy, &bodyAi->steps);
    }
    if (ai->ready)
    {
        /* out of range: settle at home, or wait / go idle */
        if (enemy->moveDestX == enemy->posX && enemy->moveDestY == enemy->posY &&
            !enemy->u.enemy.body->active)
        {
            obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 4, 0);
            obj_set_anim_speed(enemy, 0x10);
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

        if (!find_active_entry(room, &broIndex))
        {
            broIndex = room->leader;
        }
        bro = room_entry(room, broIndex);
        ENEMY_EDGES_TO_PIXELS(sightBox, edge);
        if (!TOUCHES_BOX(sightBox, enemy, bro))
        {
            ai->state = laser_snifit_enter_face_bro;
        }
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

    if (enemy->ai.timer == 7 && enemy->sprite->animTime > 0xE0)
        enemy->ai.timer++;
    if (ai->timer < 6 && enemy->sprite->flags.bits.animDone && ++ai->timer == 6)
    {
        obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 8, 0);
        ai->timer++;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ai->timer < 8)
        return;

    ai->timer = 0;
    broIndex = RANDOM(4);
    speed = *(((const struct HuntParams *)ai->rec)->throwSpeed + broIndex);
    enemy->allowsActions = 0;
    dir = OBJ_ANIM_DIR(enemy);
    facing = dir;

    obj_set_dir_anim(body, (facing & 1) + 0xC, 0);
    obj_set_anim_speed(body, 0xC);
    obj_set_move_speed(body, speed);
    obj_set_active(body, 1);
    obj_set_visible(body, 1);
    body->state = OBJ_STATE_PLAY;
    body->blockedByOpenTop = 0;
    body->stoppedByTiles = 0;
    body->airborne = 0;
    body->followsFloor = 0;
    body->shadowKind = 0;
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    body->sprite->flags.bits.hold = 1;
    x = enemy->posX;
    y = enemy->posY;
    z = enemy->posZ + enemy->zOffset + PIXELS(4);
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
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL))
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
    case 0:
        moveX = 0;
        moveY = -0x80000000;
        break;
    case 1:
        moveX = 0x03FFFFFF;
        moveY = 0;
        break;
    case 2:
        moveX = 0;
        moveY = 0x03FFFFFF;
        break;
    case 3:
        moveX = -0x80000000;
        moveY = 0;
        break;
    }
    body->stoppedByTiles = 1;
    enemy_start_accel_move(body, MOVE_RELATIVE, moveX, moveY);
    enemy_accel_move_step(body);
    steps->now = laser_snifit_fly_laser;
}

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
            (enemy)->sprite->oam.bits.flipX = 1;     \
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
                enemy_wander_to(room, enemy, bro, (u16)DIV(distance, 2), speed, wander->stepXChance,
                                wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        }
        else if (enemy_wander_to_diagonal(room, enemy, bro, distance, speed, wander->stepXChance,
                                          wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME) == -1)
            enemy_wander_to_diagonal(room, enemy, bro, DIV(distance, 2), speed, wander->stepXChance,
                                     wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    }
    break;
    default:
        enemy_wander_to_diagonal(room, enemy, bro, distance, speed, wander->stepXChance, wander->stepYChance,
                                 0x22, 0);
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
                                BOX_HIT_EITHER) != 0)
        {
            if (!virus_sees_bro(room, enemy))
            {
                return;
            }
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
    enemy->sprite->anim = 4;
    obj_reload_anim(enemy);
    enemy->sprite->animSpeed = 0x10;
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
        if (!find_active_entry(room, &broIndex))
        {
            steps->now = virus_start_wander;
            return;
        }
        bro = room_entry(room, broIndex);
        dx = bro->posX - enemy->posX;
        dy = bro->posY - enemy->posY;
        dx = DIV(dx, 0x10);
        dy = DIV(dy, 0x10);
        distance = DIV(SQRT(dx * dx + dy * dy), 0x10);
        enemy->speedX = DIV(dx << 4, distance) / 2;
        enemy->speedY = DIV(dy << 4, distance) / 2;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        prevAnim = enemy->sprite->anim;
        enemy->sprite->oam.bits.flipX = 0;
        VIRUS_SHOW(enemy, VIRUS_ANIM_MOVE);
        if (prevAnim != enemy->sprite->anim)
        {
            obj_reload_anim(enemy);
        }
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
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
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
    if (!find_active_entry(room, &broIndex))
    {
        steps->now = virus_start_wander;
        return;
    }
    if (!enemy->sprite->flags.bits.animDone)
    {
        return;
    }
    if (enemy->sprite->anim == 5 || enemy->sprite->anim == 8 || enemy->sprite->anim == 0xB)
    {
        steps->now = virus_start_leap;
        enemy->state = OBJ_STATE_STILL;
        return;
    }
    bro = room_entry(room, broIndex);
    enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy->sprite->oam.bits.flipX = 0;
    VIRUS_SHOW(enemy, VIRUS_ANIM_CROUCH);
    obj_reload_anim(enemy);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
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
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + (height << 8), speed, 0, 0);
    enemy->state = OBJ_STATE_STILL;
    /* heading 0-255, rounded; 0xFF when it doesn't move */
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

    enemy->sprite->oam.bits.flipX = 0; /* not mirrored */
    VIRUS_SHOW(enemy, VIRUS_ANIM_LAND);
    sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    ai->waitTimer = 20; /* wait timer */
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
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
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
u8 virus_sees_bro(struct Room *room, struct FieldObj *enemy)
{
    const struct VirusSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u8 sides;

    if (sensor->oneSided == 0)
    {
        return 1;
    }
    bro = enemy_target_bro(room);
    sides = sensor->sides;
    if (((sides ^ 1) & 1) != 0 && bro->posY - enemy->posY <= 0)
    {
        return 0;
    }
    if ((sides & 2) == 0 && bro->posX - enemy->posX >= 0)
    {
        return 0;
    }
    if ((sides & 4) == 0 && bro->posY - enemy->posY >= 0)
    {
        return 0;
    }
    if (sides & 8)
    {
        return 1;
    }
    if (bro->posX - enemy->posX > 0)
    {
        return 1;
    }
    return 0;
}

/* Starts a move through the air; `next` follows on it. */
void virus_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 speed, ByteArg relative,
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

/* Flies the laser until it hits something or is off the screen. */
void laser_snifit_fly_laser(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;

    if (!body->active)
    {
        steps->now = NULL;
        return;
    }
    if (body->sprite->flags.bits.hold)
    {
        body->state = OBJ_STATE_STILL;
    }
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
    if (enemy->sprite->flags.bits.animDone)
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

/* Runs the move of virus_start_move. */
void virus_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_xyz(enemy))
    {
        steps->now = enemy->ai.steps.next;
    }
}

/* Wanders until a bro is in its zone, or in its sight if it has no zone. */
void gritty_goomba_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (((const struct GuardSensor *)enemy->ai.sensor)->hasZone != 0)
    {
        bro = enemy_target_bro(room);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            steps->now = gritty_goomba_start_hop;
            return;
        }
    }
    else if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, 0x18, BOX_HIT_EITHER))
    {
        steps->now = gritty_goomba_start_hop;
        return;
    }
    if (!enemy_move_step_4(enemy))
    {
        ENEMY_WAIT(ai, steps, RANDOM_OF(wander->wait, 4), gritty_goomba_start_wander);
    }
}

/* Hops on the spot `hops` times, facing the bro, then leaps. */
void gritty_goomba_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *params = enemy->ai.rec;
    u8 facing;
    u8 height;

    if (enemy->ai.bit4)
    {
        if (enemy->ai.timer != 0)
        {
            u32 index = find_active_entry(room, &facing) ? facing : room->playerSteers;
            struct FieldObj *bro = room_entry(room, index);

            facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
            if (UDIV(enemy->dir, 2) != facing)
                obj_set_dir_anim(enemy, facing, 0);
            height = RANDOM_OF(params->hopHeight, 4);
            enemy_start_leap_z(enemy, PIXELS(height), RANDOM_OF(params->hopSpeed, 4), 0, 0);
            ai->timer--;
            ai->bit4 = 0;
        }
        else
        {
            enemy->hasShadow = 0;
            steps->now = gritty_goomba_start_leap;
        }
    }
    else if (!enemy_leap_z_step(enemy))
        enemy->ai.bit4 = 1;
}

/* Behaviour 31: an Anuboo. */
void anuboo_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.index = RANDOM(4);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed =
        *(((const struct AnubooParams *)enemy->ai.rec)->waitAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = anuboo_look;
}

/* Stands and turns to a random side every 30 frames. A bro in its sight makes it vanish and come up next to
 * them. */
void anuboo_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (enemy->ai.bit2)
    {
        enemy->ai.bit2 = 0;
        steps->now = anuboo_start_vanish;
        steps->extra = anuboo_appear;
        return;
    }
    if (enemy->ai.waitTimer != 0)
        enemy->ai.waitTimer -= 1;
    else
    {
        enemy->dir = RANDOM(8);
        obj_set_dir_anim(enemy, UDIV(enemy->dir, 2), 0);
        enemy->ai.waitTimer = 30;
    }
    if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct AnubooParams, sight),
                            BOX_HIT_EITHER) != 0)
    {
        struct FieldObj *bro = enemy_target_bro(room);
        u8 facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);

        if (UDIV(enemy->dir, 2) != facing)
            obj_set_dir_anim(enemy, facing, 0);
        ai->bit2 = 1;
    }
}

/* Starts to vanish; from now on the bros can walk through it. */
void anuboo_start_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct AnubooParams *params = enemy->ai.rec;

    enemy->moveStepZ = 0x200;
    enemy->ai.index = RANDOM(4);
    enemy->moveTime = OF_MOOD(params->runTime, &enemy->ai);
    enemy->solidToBros = 0;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->savedSolidToBros = 0;
    enemy->allowsActions = 0;
    steps->now = anuboo_vanish;
}

/* An Anuboo that vanishes or comes up shakes from side to side, two steps each way, and flickers. */
#define ANUBOO_SHAKE(enemy, ai)                    \
    if (++(enemy)->ai.timer > 1)                   \
    {                                              \
        s32 step;                                  \
                                                   \
        (enemy)->ai.waitTimer++;                   \
        if ((enemy)->ai.bit2)                      \
        {                                          \
            obj_set_visible(enemy, 0);             \
            (enemy)->speedX = (enemy)->moveStepZ;  \
            step = (enemy)->speedX;                \
        }                                          \
        else                                       \
        {                                          \
            obj_set_visible(enemy, 1);             \
            (enemy)->speedX = -(enemy)->moveStepZ; \
            step = (enemy)->speedX;                \
        }                                          \
        (enemy)->posX += step;                     \
        /* turns round */                          \
        if ((ai)->waitTimer > 1)                   \
        {                                          \
            if ((ai)->bit2)                        \
                (ai)->bit2 = 0;                    \
            else                                   \
                (ai)->bit2 = 1;                    \
            (ai)->waitTimer = 0;                   \
        }                                          \
        (ai)->timer = 0;                           \
    }

/* Shakes from side to side, two steps each way, flickering; after moveTime frames goes on with steps->extra. */
void anuboo_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    ANUBOO_SHAKE(enemy, ai);
    if (--enemy->moveTime == 0)
    {
        obj_set_visible(enemy, 0);
        steps->now = steps->extra;
    }
}

#define APPEAR_NEAR(bro, dx, dy) obj_place(enemy, (bro)->posX + (dx), (bro)->posY + (dy), (bro)->posZ, 0, 0)

/* Comes up on one of four random spots around the bro, two of them in front of and behind them. Without a
 * free one in four tries it stays where it was. */
void anuboo_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct AnubooParams *params = enemy->ai.rec;
    u8 broIndex;
    s32 floor;
    s32 underside;
    s32 top;
    u32 index;
    struct FieldObj *bro;
    struct FieldObj *target = NULL;
    s32 attempt;

    enemy->activeOffscreen = 1;
    enemy->state = OBJ_STATE_STILL;
    obj_set_visible(enemy, 1);
    enemy->moveTime = OF_MOOD(params->shakeTime, &enemy->ai);
    enemy->moveStepZ = 0x200;
    index = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
    bro = room_entry(room, index);
    for (attempt = 0; attempt < 4; attempt++)
    {
        s32 facing = DIV(bro->dir, 2);

        target = bro;
        switch (facing)
        {
        case DIR4_UP:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, 0, -CELLS(6));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(2), -CELLS(2));
                break;
            case 2:
                APPEAR_NEAR(target, 0, CELLS(3));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(2), -CELLS(2));
                break;
            }
            break;
        case DIR4_RIGHT:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, CELLS(2), -CELLS(2));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(6), 0);
                break;
            case 2:
                APPEAR_NEAR(target, CELLS(2), CELLS(2));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(3), 0);
                break;
            }
            break;
        case DIR4_DOWN:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, 0, -CELLS(3));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(2), CELLS(2));
                break;
            case 2:
                APPEAR_NEAR(target, 0, CELLS(6));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(2), CELLS(2));
                break;
            }
            break;
        case DIR4_LEFT:
            switch ((u32)RANDOM(100) & 3)
            {
            case 0:
                APPEAR_NEAR(target, -CELLS(2), -CELLS(2));
                break;
            case 1:
                APPEAR_NEAR(target, CELLS(3), 0);
                break;
            case 2:
                APPEAR_NEAR(target, -CELLS(2), CELLS(2));
                break;
            case 3:
                APPEAR_NEAR(target, -CELLS(6), 0);
                break;
            }
            break;
        }
        if (!TILE_QUERY_CONST(enemy->map, enemy->posX, enemy->posY, &floor, &underside, &top, (u8)0, (u8)1)
                 ->openTop &&
            !enemy_body_blocked(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, NULL))
        {
            steps->now = anuboo_appear_shake;
            return;
        }
    }
    obj_place(enemy, enemy->prev.posX, enemy->prev.posY, enemy->prev.posZ, 0, 0);
    steps->now = anuboo_appear_shake;
}

/* Shakes as in anuboo_vanish, then is solid again and aims. */
void anuboo_appear_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    ANUBOO_SHAKE(enemy, ai);
    if (--enemy->moveTime == 0)
    {
        obj_set_visible(enemy, 1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        steps->now = anuboo_aim;
    }
}

/* Turns to the bro and aims for aimTime frames. */
void anuboo_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct AnubooParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);

    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->aimAnimSpeed, ai);
    obj_set_dir_anim(enemy, (UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2)) + 4, 0);
    ENEMY_WAIT(ai, steps, OF_MOOD(params->aimTime, ai), anuboo_throw);
}

#define SET_BODY_BOX(body, width, height, depth) \
    {                                            \
        (body)->tileBoxWidth = (width);          \
        (body)->boxWidth = (width);              \
        (body)->tileBoxHeight = (height);        \
        (body)->boxHeight = (height);            \
        (body)->tileBoxDepth = (depth);          \
        (body)->boxDepth = (depth);              \
    }

/* Throws at the bro, unless they are no longer in front of it: then it vanishes again. The picture and the box of
 * what it throws depend on the way it flies. */
void anuboo_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->u.enemy.body;
    const struct AnubooParams *params = enemy->ai.rec;
    u16 speed;

    struct FieldObj *bro = enemy_target_bro(room);
    u8 facing = UDIV(enemy->dir, 2);

    anuboo_reset_body(body);
    obj_set_active(body, 1);
    obj_set_visible(body, 1);

    switch (facing)
    {
    case DIR4_UP:
        if (bro->posY - enemy->posY >= -CELLS(1))
        {
            obj_set_active(body, 0);
            obj_set_visible(body, 0);
            steps->now = anuboo_start_vanish;
            return;
        }
        obj_place(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + PIXELS(20), 1, facing);
        break;
    case DIR4_RIGHT:
        if (bro->posX - enemy->posX <= CELLS(1))
        {
            obj_set_active(body, 0);
            obj_set_visible(body, 0);
            steps->now = anuboo_start_vanish;
            return;
        }
        obj_place(body, enemy->posX + PIXELS(10), enemy->posY, enemy->posZ + enemy->zOffset + PIXELS(20),
                  facing, 0);
        break;
    case DIR4_DOWN:
        if (bro->posY - enemy->posY <= CELLS(1))
        {
            obj_set_active(body, 0);
            obj_set_visible(body, 0);
            steps->now = anuboo_start_vanish;
            return;
        }
        obj_place(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + PIXELS(20), 1, 0);
        break;
    case DIR4_LEFT:
        if (bro->posX - enemy->posX >= -CELLS(1))
        {
            obj_set_active(body, 0);
            obj_set_visible(body, 0);
            steps->now = anuboo_start_vanish;
            return;
        }
        obj_place(body, enemy->posX - PIXELS(10), enemy->posY, enemy->posZ + enemy->zOffset + PIXELS(20), 1,
                  0);
        break;
    default:
        break;
    }

    obj_set_dir_anim(enemy, facing + 8, 0);
    body->state = OBJ_STATE_PLAY;
    speed = OF_MOOD(params->throwSpeed, ai);
    enemy_start_move(body, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);

    if (facing == DIR4_UP)
    {
        if (axis_length(body->speedX) >= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)body->speedX >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, 9, -1, NULL, 0);
            SET_BODY_BOX(body, 16, 6, 6);
        }
    }
    else if (facing == DIR4_RIGHT)
    {
        if (axis_length(body->speedX) <= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)~body->speedY >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, 0xA, -1, NULL, 0);
            SET_BODY_BOX(body, 6, 6, 6);
        }
    }
    else if (facing == DIR4_DOWN)
    {
        if (axis_length(body->speedX) >= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)~body->speedX >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, 9, -1, NULL, 0);
            SET_BODY_BOX(body, 16, 6, 6);
        }
    }
    else
    {
        if (axis_length(body->speedX) <= axis_length(body->speedY))
        {
            sprite_set_anim(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)body->speedY >> 31;
        }
        else
        {
            sprite_set_anim(body->sprite, 0xA, -1, NULL, 0);
            SET_BODY_BOX(body, 6, 6, 6);
        }
    }

    sprite_step_anim(body->sprite);
    ai->waitTimer = 15;
    ai->bit4 = 0;
    enemy->allowsActions = 0;
    steps->now = anuboo_fly_body;
}

/* Flies what it has thrown until it hits something. Then the Anuboo vanishes, and comes up next to a bro if
 * one is in its zone, else at home. */
void anuboo_fly_body(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->u.enemy.body;

    if (!enemy->ai.bit4 && --enemy->ai.waitTimer == 0)
    {
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
        enemy->ai.bit4 = 1;
    }
    body->posX += body->speedX;
    body->posY += body->speedY;
    if (body->visible && !body->disabled && body->active && !(u8)OBJ_CALL(body, stopAtTiles))
        return;
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
    obj_set_active(body, 0);
    obj_set_visible(body, 0);
    ai->waitTimer = 1;
    enemy->allowsActions = 1;
    steps->now = enemy_wait;
    steps->afterWait = anuboo_start_vanish;
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->extra = anuboo_appear;
    }
    else
    {
        steps->extra = anuboo_return;
    }
}

/* Shakes as in anuboo_vanish, then is solid again and looks around. */
void anuboo_return_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    ANUBOO_SHAKE(enemy, ai);
    if (--enemy->moveTime == 0)
    {
        obj_set_visible(enemy, 1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->animSpeed = OF_MOOD(((const struct AnubooParams *)ai->rec)->waitAnimSpeed, ai);
        steps->now = anuboo_look;
    }
}

/* Sets how the thrown body meets the bros and the map. */
void anuboo_reset_body(struct FieldObj *enemy)
{
    enemy->activeOffscreen = 0;
    enemy->stoppedByTiles = 1;
    enemy->airborne = 0;
    enemy->followsFloor = 0;
    enemy->shadowKind = 0;
    enemy->hasShadow = 0;
    enemy->touchable = 1;
    enemy->stoppedByBros = 1;
    enemy->solidToBros = 1;
    enemy->activeOffscreen = 0;
    enemy->allowsActions = 0;
}

/* Comes up at home. */
void anuboo_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    obj_place(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0, 0);
    enemy->moveStepZ = 0x200;
    enemy->moveTime = 60;
    steps->now = anuboo_return_shake;
}

/* Leaps to where the bro is; the starting point is the home to come back to. */
void gritty_goomba_start_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed = RANDOM_OF(params->leapSpeed, 4);

    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    steps->now = gritty_goomba_leap;
}

/* Has seen a bro: picks how often it hops. */
void gritty_goomba_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.rec;

    enemy->ai.timer = RANDOM_OF(params->hops, 4);
    enemy->ai.bit4 = 1;
    enemy->shadowKind = 1;
    enemy->hasShadow = 1;
    enemy->state = OBJ_STATE_PLAY;
    steps->now = gritty_goomba_hop;
}

void gritty_goomba_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed = RANDOM_OF(wander->speed, 4);
    u16 distance = RANDOM_OF(wander->length, 2);

    enemy_wander_straight(enemy, distance, speed);
    enemy->state = OBJ_STATE_TURN_WALK;
    steps->now = gritty_goomba_wander;
}

/* Behaviour 30: a Gritty Goomba. */
void gritty_goomba_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = gritty_goomba_start_wander;
}

/* Leaps until the move is over. */
void gritty_goomba_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
    {
        steps->now = gritty_goomba_start_return;
    }
}

void gritty_goomba_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.rec;
    u16 speed = RANDOM_OF(params->homeSpeed, 4);
    enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, MOVE_ABSOLUTE);
    steps->now = gritty_goomba_return;
}

/* Goes back to where the leap started, waits and wanders on. */
void gritty_goomba_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct GrittyGoombaParams *params = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        ENEMY_WAIT(&enemy->ai, steps, params->homeWait, gritty_goomba_start_wander);
    }
}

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
    u8 broIndex = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
    struct FieldObj *bro = room_entry(room, broIndex);

    if (room->front->action == BRO_SWIM && room->back->action == BRO_SWIM)
    {
        if (TILE_QUERY_CONST(enemy->map, bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, &floor,
                             &underside, &top, (u8)0, (u8)1)
                ->openTop)
            return;
        if (enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, floor,
                               1, NULL))
            return;
        obj_place(body, bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, floor, 1, 0);
    }
    else
    {
        if (TILE_QUERY_CONST(enemy->map, bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, &floor,
                             &underside, &top, (u8)0, (u8)1)
                ->openTop)
            return;
        if (enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, floor,
                               1, NULL))
            return;
        obj_place(body, bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, floor, 1, 0);
    }
    body->sprite->oam.bits.flipY = 1;
    ai->homeY = bro->posY;
    enemy->u.enemy.body->stoppedByTiles = 0;
    obj_set_active(enemy->u.enemy.body, 1);
    obj_set_visible(enemy->u.enemy.body, 1);
    enemy->u.enemy.body->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->u.enemy.body->sprite, 1, -1, NULL, 0);
    sprite_step_anim(enemy->u.enemy.body->sprite);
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

    broIndex = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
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

/* Moves the hovering height towards `target` above the ground, 0x60 a frame. */
static inline void cheep_cheep_hover(s32 *hoverZ, struct FieldObj *enemy, s32 target)
{
    s32 z;

    if (*hoverZ - enemy->posZ > target)
    {
        *hoverZ -= 0x60;
        z = enemy->posZ;
        if (*hoverZ - z > target)
            return;
        *hoverZ = z + target;
    }
    else
    {
        if (*hoverZ - enemy->posZ >= target)
            return;
        *hoverZ += 0x60;
        z = enemy->posZ;
        if (*hoverZ - z < target)
            return;
        *hoverZ = z + 0x2000;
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
        if (find_active_entry(room, &broIndex))
        {
            struct FieldObj *bro = room_entry(room, broIndex);

            enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8,
                                    OFFSET_OF(struct CheepCheepParams, chaseReach));
            if ((u8)boxes_overlap(box, enemy, bro, 0x7ff, 0x7fff) != 0 &&
                cheep_cheep_sees_bro(room, enemy) != 0)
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
    if ((u8)boxes_overlap(box, enemy, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) == 0)
        steps->now = cheep_cheep_start_hop;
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
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + (height << 8), speed, 0, 0);
    height = DIV(speed_dir8(&enemy->speedX, &enemy->speedY), 2);
    if (DIV(enemy->dir, 2) != height)
    {
        obj_set_dir_anim(enemy, height, 0);
    }
    enemy->state = OBJ_STATE_STILL;
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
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
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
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
        if ((u8)starkiss_sees_bro(room, enemy))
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
    {
        return;
    }
    roll = RANDOM(100);
    if (roll > 59)
    {
        ai->waitTimer = RANDOM_OF(((const struct StarkissParams *)ai->rec)->wait, 4);
        obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 0x10, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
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
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 4, 0);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = OF_MOOD(params->poseAnimSpeed, &enemy->ai);
    enemy->ai.ready = 1;
    enemy->allowsActions = 0;
    steps->now = starkiss_pose;
}

/* Holds the pose for poseTime frames, then turns to the bro and starts to let its star go. */
void starkiss_pose(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct StarkissParams *params = enemy->ai.rec;

    s32 down;

    if (enemy->ai.ready != 0)
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            enemy->ai.waitTimer = OF_MOOD(params->poseTime, &enemy->ai);
            obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 8, 0);
            enemy->sprite->flags.bits.mode = ANIM_LOOP;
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
            enemy->sprite->anim = 1;
            enemy->sprite->oam.bits.flipX = dx >> 31;
            enemy->dir = dx < 0 ? 6 : 2;
        }
        else
        {
            /* dy >= 0: down (direction 4, sprite row 2), else up (0) */
            enemy->sprite->anim = dy >= 0 ? 2 : 0;
            down = dy >= 0 ? 4 : 0;
            enemy->dir = down;
        }
        obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 0xC, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        steps->now = starkiss_release_star;
    }
}

/* At the end of the animation the star (its body) appears in front of it and starts to circle. */
void starkiss_release_star(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *params = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *body = enemy->u.enemy.body;

    if (!enemy->sprite->flags.bits.animDone)
    {
        return;
    }
    starkiss_place_star(body);
    switch (DIV(enemy->dir, 2))
    {
    case DIR4_UP:
        obj_place(body, enemy->posX, enemy->posY - enemy->boxDepth, enemy->posZ + enemy->zOffset + PIXELS(8),
                  1, 0);
        break;
    case DIR4_RIGHT:
        obj_place(body, enemy->posX + PIXELS(10), enemy->posY, enemy->posZ + enemy->zOffset + PIXELS(8), 1,
                  0);
        break;
    case DIR4_DOWN:
        obj_place(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + PIXELS(8), 1, 0);
        break;
    case DIR4_LEFT:
        obj_place(body, enemy->posX - PIXELS(10), enemy->posY, enemy->posZ + enemy->zOffset + PIXELS(8), 1,
                  0);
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
    body->scaleXStep = 0x100;
    body->scaleYStep = 0x180;
    body->rotationOffset = 0;
    body->rotationTarget = 0;
    body->stretchXStep = 0xC0;
    body->stretchYStep = 0x140;

    ai->waitTimer = OF_MOOD(params->swingTime, ai);
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 0x10, 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    steps->now = starkiss_swing_star;
}

/* The star circles on an ellipse that grows and shrinks, and the middle of the ellipse follows the bro. When it
 * has hit one, or after swingTime, it goes back up; without an active bro the enemy just waits. */
void starkiss_swing_star(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = FALSE;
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
    if (!find_active_entry(room, &broIndex))
    {
        ENEMY_WAIT(&enemy->ai, steps, *(wander->wait + enemy->ai.index), starkiss_start_wander);
        return;
    }
    bro = room_entry(room, broIndex);
    /* the body touches a brother in state 5: fast turn rates, go on with the body step */
    if (objs_overlap_x_1(body, bro) != 0 && objs_overlap_y_1(body, bro) != 0 &&
        bro->action == BRO_HAMMER_SWING)
    {
        body->stretchXStep = 0x500;
        body->stretchYStep = 0x500;
        body->stoppedByTiles = 0;
        steps->now = starkiss_star_rise;
    }
    else
    {
        /* target height and speed depend on whether a brother is in state 4 */
        if (room->front->action != BRO_SWIM && room->back->action != BRO_SWIM)
        {
            targetZ = room->front->posZ + room->front->zOffset + PIXELS(41);
            speed = OF_MOOD(params->returnSpeed, ai);
        }
        else
        {
            targetZ = room->front->posZ + room->front->zOffset;
            speed = OF_MOOD(params->swingSpeed, ai);
        }
        /* the radius rates follow the speed and keep their sign */
        rateX = speed;
        if ((s16)body->scaleXStep < 0)
        {
            rateX = -rateX;
        }
        body->scaleXStep = rateX;
        rateY = speed + 0x80;
        if ((s16)body->scaleYStep < 0)
        {
            rateY = -rateY;
        }
        body->scaleYStep = rateY;

        /* the angle along the longer axis to the brother turns faster */
        if (axis_length(bro->posX - body->posX) >= axis_length(bro->posY - body->posY))
        {
            body->stretchXStep = 0x140;
            body->stretchYStep = 0xC0;
        }
        else
        {
            body->stretchXStep = 0xC0;
            body->stretchYStep = 0x140;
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
            s32 cosX = gCosineTable[(body->rotationOffset / 0x100) & 0xFF] / 0x40;
            s32 sinY = gSineTable[(body->rotationTarget / 0x100) & 0xFF] / 0x40;

            body->posX = body->pivotX + cosX * DIV(body->arcPos, 0x100);
            body->posY = body->pivotY + sinY * DIV(body->arcAngle, 0x100);
        }
        body->zOffset += body->gravity;
        body->rotationOffset = (((body->rotationOffset + (s16)body->stretchXStep) / 0x100) & 0xFF) << 8;
        body->rotationTarget = (((body->rotationTarget + (s16)body->stretchYStep) / 0x100) & 0xFF) << 8;
        /* the radii bounce between 0 and 22 * speed */
        body->arcPos += (s16)body->scaleXStep;
        if (body->arcPos < 0 || body->arcPos > speed * 22)
        {
            body->scaleXMode = 1;
        }
        body->arcAngle += (s16)body->scaleYStep;
        if (body->arcAngle < 0 || body->arcAngle > speed * 22)
        {
            body->scaleYMode = 1;
        }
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
        {
            return;
        }
        body->pivotX = body->posX;
        body->pivotY = body->posY;
        body->arcPos = 0;
        body->arcAngle = 0;
        body->scaleXStep = 0x100;
        body->scaleYStep = 0x100;
        body->rotationOffset = 0;
        body->rotationTarget = 0;
        body->stretchXStep = 0x500;
        body->stretchYStep = 0x500;
        body->stoppedByTiles = 0;
        steps->now = starkiss_star_rise;
    }
}

/* The star circles upwards around a fixed centre with a growing radius and disappears at a height of 320
 * pixels. */
void starkiss_star_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;
    s32 cos = gCosineTable[(body->rotationOffset / 0x100) & 0xFF] / 0x40;
    s32 sin = gSineTable[(body->rotationTarget / 0x100) & 0xFF] / 0x40;
    u16 step;

    body->posX = body->pivotX + cos * DIV(body->arcPos, 0x100);
    body->posY = body->pivotY + sin * DIV(body->arcAngle, 0x100);
    step = *(((const struct StarkissParams *)body->ai.rec)->shrinkStep + body->ai.index);
    body->zOffset += step;
    body->scaleXStep = step;
    body->scaleYStep = step + 0x80;
    body->arcPos += (s16)body->scaleXStep;
    if (body->arcPos < 0 || body->arcPos > step + PIXELS(12))
    {
        body->arcPos = step + PIXELS(12);
    }
    body->arcAngle += (s16)body->scaleYStep;
    if (body->arcAngle < 0 || body->arcAngle > step + PIXELS(12))
    {
        body->arcAngle = step + PIXELS(12);
    }
    body->rotationOffset += (s16)body->stretchXStep;
    if (body->rotationOffset > 0xFF00)
    {
        body->rotationOffset = 0;
    }
    body->rotationTarget += (s16)body->stretchYStep;
    if (body->rotationTarget > 0xFF00)
    {
        body->rotationTarget = 0;
    }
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

/* Puts the star next to the Starkiss, on the side it faces. */
void starkiss_place_star(struct FieldObj *star)
{
    struct FieldObj *enemy = star->u.enemy.body;

    switch (OBJ_ANIM_DIR(enemy))
    {
    case DIR4_UP:
        obj_place(star, enemy->posX, enemy->posY - star->boxDepth, enemy->posZ + enemy->zOffset + PIXELS(9),
                  1, 0);
        break;
    case DIR4_RIGHT:
        obj_place(star, enemy->posX + PIXELS(10), enemy->posY + PIXELS(5),
                  enemy->posZ + enemy->zOffset + PIXELS(15), 1, 0);
        break;
    case DIR4_DOWN:
        obj_place(star, enemy->posX, enemy->posY + PIXELS(3), enemy->posZ + enemy->zOffset + PIXELS(9), 1, 0);
        break;
    case DIR4_LEFT:
        obj_place(star, enemy->posX - PIXELS(10), enemy->posY + PIXELS(5),
                  enemy->posZ + enemy->zOffset + PIXELS(15), 1, 0);
        break;
    }
}

/* Whether the active bro is in the enemy's sight. */
u32 starkiss_sees_bro(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObj *bro;
    u32 seen;

    if (!find_active_entry(room, &broIndex))
    {
        return 0;
    }
    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    seen = boxes_overlap_oriented(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]);
    if ((u8)seen)
    {
        seen = 1;
    }
    return seen;
}

/* Behaviour 37: a Starkiss; its body is the star. */
void starkiss_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;

    enemy->u.enemy.body->allowsActions = 0;
    enemy_load_wander_raw(enemy);
    starkiss_reset_star(enemy->u.enemy.body);
    enemy->ai.timer = 0;
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = starkiss_start_wander;
}

/* Whether the active bro is in the enemy's sight. */
u8 cheep_cheep_sees_bro(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObj *bro;

    if (!find_active_entry(room, &broIndex))
    {
        return 0;
    }
    bro = room_entry(room, broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (TOUCHES_BOX(box, enemy, bro))
    {
        return 1;
    }
    return 0;
}

/* Flies home, then waits and goes on wandering. */
void cheep_cheep_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct CheepCheepParams *params = enemy->ai.rec;

    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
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
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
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
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    timer = 0x10;
    enemy->arcStep = timer;
    enemy->ai.timer = 0;
    enemy->ai.state = cheep_cheep_run;
    enemy->ai.steps.now = cheep_cheep_start_wander;
}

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
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    enemy->moveStepZ = ((const struct GoomdiverParams *)enemy->ai.rec)->returnSpeed;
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

    body->spriteOfsY = 0xF0;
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

/* Puts the star away and sets how it meets the map. */
void starkiss_reset_star(struct FieldObj *body)
{
    obj_set_active(body, 0);
    obj_set_visible(body, 0);
    body->airborne = 0;
    body->followsFloor = 0;
    body->stoppedByTiles = 1;
    body->activeOffscreen = 1;
    body->shadowKind = 1;
    body->hasShadow = 1;
    sprite_set_anim(body->sprite, 0xF, -1, NULL, 0);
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
