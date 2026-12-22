/* The Blooper and the enemy that drifts, with their copies of the move helpers of enemy_motion.c. */

#include "global.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "system/ram_routines.h"
#include "actor/companion_ai.h"
#include "enemy/enemy_fall_landing.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

u8 enemy_move_step_xyz(struct FieldObj *enemy);
void enemy_start_move_xyz(struct FieldObj *enemy, s32 x, s32 y, s32 z, u16 speed, SlotFlagArg flag);
s8 enemy_wander_straight(struct FieldObj *enemy, u16 dist, s32 speed);
void enemy_start_timed_move(struct FieldObj *enemy, s32 x, s32 y, u16 frames, ByteArg flag);
void enemy_start_timed_move_z(struct FieldObj *enemy, s32 a, s32 b, s32 c);
s8 enemy_wander_to(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, s32 distArg,
                   s32 speedArg, s8 chanceX, s8 chanceY, s32 boxFlagsArg, s32 boxIndexArg);

/* Swims up: picks a mood, moves to a side near the bro and rises by flyHeight. */
void blooper_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    u32 speed;
    u16 kick;
    u16 rise;

    enemy->ai.index = RANDOM(4);
    speed = *(wander->speed + enemy->ai.index);
    kick = RANDOM_OF(wander->length, 2);
    rise = sensor->flyHeight;
    enemy_wander_to(room, enemy, enemy_target_bro(room), kick, speed, wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy_start_timed_move_z(enemy, enemy->posZ + PIXELS(rise), enemy->moveTime, 0);
    obj_set_dir_anim(enemy, 0, 2);
    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = DIR8_UP;
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    ai->ready = 0;
    steps->now = blooper_rise_and_sink;
}

/* Rises, then sinks to dropHeight. After that it either rises again or goes for the bro. */
void blooper_rise_and_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct DiveSensor *sensor = enemy->ai.sensor;

    if (enemy->ai.ready == 0)
    {
        if (enemy->sprite->frame > 1)
        {
            enemy->state = OBJ_STATE_STILL;
        }
        if (enemy_move_step_xyz(enemy) == 0)
        {
            /* moveDestZ: floor height, 24.8 fixed point */
            enemy->moveDestZ = PIXELS(sensor->dropHeight);
            enemy->moveStepZ = *(wander->wait + enemy->ai.index);
            enemy->state = OBJ_STATE_PLAY;
            enemy->dir = DIR8_UP;
            enemy->ai.ready = 1;
        }
    }
    else
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            enemy->state = OBJ_STATE_STILL;
        }
        enemy->zOffset -= enemy->moveStepZ;
        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;
            if (RANDOM(0x64) & 1)
            {
                steps->now = blooper_start_rise;
            }
            else
            {
                steps->now = blooper_start_chase;
            }
        }
    }
}

/* Swims hopLength pixels towards the bro and to flyHeight above them. It goes on with blooper_start_rise, not with
 * blooper_chase, so that the next frame replaces this move: the Blooper never really goes for a bro. */
void blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BlooperParams *rec = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    u32 speed;
    u32 scale;
    u16 rise;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 len;
    s32 z;

    enemy->ai.index = RANDOM(4);
    speed = *(rec->hopSpeed + enemy->ai.index);
    scale = *(rec->hopLength + enemy->ai.index);
    rise = sensor->flyHeight;
    bro = enemy_target_bro(room);
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    dx = DIV(dx, 0x10);
    dy = DIV(dy, 0x10);
    len = SQRT(dx * dx + dy * dy) << 4;
    dx = DIV(dx, len) * scale;
    dy = DIV(dy, len) * scale;
    z = bro->posZ + PIXELS(rise) - (enemy->posZ + enemy->zOffset);
    bro = enemy_target_bro(room);
    enemy_start_move_xyz(enemy, dx, dy, z, speed, MOVE_RELATIVE);
    obj_set_dir_anim(enemy, 0, 2);
    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = DIR8_UP;
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    ai->ready = 0;
    steps->now = blooper_start_rise;
}

/* Unused: as blooper_rise_and_sink, sinking with fallSpeed; then it rises again. */
void blooper_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct BlooperParams *rec = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;

    if (enemy->ai.ready == 0)
    {
        if (enemy->sprite->frame > 1)
        {
            enemy->state = OBJ_STATE_STILL;
        }
        if (enemy_move_step_xyz(enemy) == 0)
        {
            /* moveDestZ: floor height, 24.8 fixed point */
            enemy->moveDestZ = PIXELS(sensor->dropHeight);
            enemy->moveStepZ = *(rec->fallSpeed + enemy->ai.index);
            enemy->state = OBJ_STATE_PLAY;
            enemy->dir = DIR8_UP;
            enemy->ai.ready = 1;
        }
    }
    else
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            enemy->state = OBJ_STATE_STILL;
        }
        enemy->zOffset -= enemy->moveStepZ;
        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;
            steps->now = blooper_start_rise;
        }
    }
}

/* As drifter_run without a zone for the chase: any bro in the air is chased. */
void drifter_run_unused(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIdx;

    enemy->sprite->animSpeed = enemy_chases_bro(enemy) ? 0x40 : 0x20;
    drifter_check_reach(room, enemy, &enemy->ai.steps);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        find_active_entry(room, &broIdx) != 0)
    {
        ai->chasesBro = 1;
    }
    if (room->front->zOffset == 0 && room->back->zOffset == 0)
    {
        ai->chasesBro = 0;
    }
    ai->steps.now(room, enemy, &ai->steps);
}

/* Sets ai.broInReach while the active bro is in the enemy's home, grown by 32 pixels to each side. */
void drifter_check_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 *sensor;
    s16 box[BOX_SIZE];
    u8 activeSlot;

    sensor = enemy->ai.sensor;
    if (find_active_entry(room, &activeSlot) == 0)
    {
        enemy->ai.broInReach = 0;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, activeSlot);

        box[BOX_LEFT] = *sensor * 0x10 - 0x20;
        sensor++;
        box[BOX_TOP] = *sensor * 0x10 - 0x20;
        sensor++;
        box[BOX_RIGHT] = *sensor * 0x10 + 0x20;
        box[BOX_BOTTOM] = sensor[1] * 0x10 + 0x20;
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0) == 0)
        {
            enemy->ai.broInReach = 0;
        }
        else
        {
            enemy->ai.broInReach = 1;
        }
    }
}

/* As drifter_start_sink, but the sinking ends near the ground or a bro (drifter_sink_unused). */
void drifter_start_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 chance[2];
    volatile u8 *roll;
    s32 percent;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    chance[0] = 3; /* percent */
    roll = &chance[1];
    *roll = RANDOM(100);
    percent = (s8) * (volatile u8 *)chance;
    if ((s8)*roll - percent < 0)
        enemy->moveDestZ = 0x1800;
    else
        enemy->moveDestZ = enemy->posZ + enemy->zOffset - 0x2400;
    enemy->moveStepZ = 0x100;
    enemy->state = OBJ_STATE_TURN_PLAY;
    ai->ready = 0;
    ai->busy = 1;
    steps->now = drifter_drop_low_unused;
}

/* Sinks until it touches something or is 45 pixels above the bro, then swims to a bro in reach that is
 * chased, else somewhere. */
void drifter_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIdx;
    struct FieldObj *bro;

    enemy->zOffset -= enemy->moveStepZ;
    if ((enemy->tileContact & 1) || (enemy->tileContact & 2))
    {
        if (enemy->ai.broInReach)
        {
            if (enemy->ai.chasesBro && find_active_entry(room, &broIdx))
            {
                steps->now = drifter_start_chase_unused;
            }
            else
            {
                steps->now = drifter_start_wander_unused;
            }
        }
        else
        {
            steps->now = drifter_start_wander_unused;
        }
        return;
    }
    if (find_active_entry(room, &broIdx) == 0)
    {
        enemy->ai.broInReach = 0;
        return;
    }
    bro = room_entry(room, broIdx);
    if (enemy->posZ + enemy->zOffset > bro->posZ + bro->zOffset + 0x2D00)
    {
        return;
    }
    if (enemy->ai.broInReach)
    {
        if (enemy->ai.chasesBro)
        {
            steps->now = drifter_start_chase_unused;
        }
        else
        {
            steps->now = drifter_start_wander_unused;
        }
    }
    else
    {
        steps->now = drifter_start_wander_unused;
    }
}

/* Swims to the bro and 32 pixels above them within 40 frames; with no active bro it wanders. */
void drifter_start_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 relative = TRUE;
    u8 idx;

    if (find_active_entry(room, &idx) == 0)
    {
        enemy_wander_straight(enemy, 0x40, wanderDist);
        enemy_start_timed_move_z(enemy, height, 0, 1);
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->ai.ready = 0;
        enemy->ai.busy = 1;
        steps->now = drifter_wander_unused;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, idx);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;
        s32 scale = SQRT(dx * dx + dy * dy + 0x2D900000) / 0x100;
        s32 zTarget;

        dx = ((dx / scale) * 5) << 5;
        dy = ((dy / scale) * 5) << 5;
        zTarget = bro->posZ + bro->zOffset + 0x2000;
        enemy_start_timed_move(enemy, dx, dy, 0x28, relative);
        enemy_start_timed_move_z(enemy, zTarget, 0x28, 1);
        do
        {
            enemy->state = OBJ_STATE_TURN_PLAY;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
            enemy->ai.movesInZ = 1;
        } while (0);
        steps->now = drifter_chase_unused;
    }
}

/* Unused behaviour 35, a sibling of the Blooper: runs the current step. It chases a bro who jumps in its
 * zone (ai.chasesBro) until both bros are on the ground. */
void drifter_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai;
    s16 *sensor;
    s16 box[BOX_SIZE];
    u8 slot;

    ai = &enemy->ai;
    sensor = enemy->ai.sensor + 8;
    enemy->sprite->animSpeed = enemy_chases_bro(enemy) ? 0x40 : 0x20;
    drifter_check_reach(room, enemy, &enemy->ai.steps);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        find_active_entry(room, &slot) != 0)
    {
        struct FieldObj *bro = room_entry(room, slot);
        s16 pixX = TO_PIXELS(enemy->posX);
        s16 pixY = TO_PIXELS(enemy->posY);

        box[BOX_LEFT] = pixX - sensor[0] * 0x10;
        sensor++;
        box[BOX_TOP] = pixY - sensor[0] * 0x10;
        sensor++;
        box[BOX_RIGHT] = pixX + sensor[0] * 0x10;
        box[BOX_BOTTOM] = pixY + sensor[1] * 0x10;
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            ai->chasesBro = 1;
        }
    }
    if (room->front->zOffset == 0 && room->back->zOffset == 0)
    {
        ai->chasesBro = 0;
    }
    ai->steps.now(room, enemy, &ai->steps);
}

/* Sinks 36 pixels at 1 pixel a frame, in 3 of 100 cases down to a height of 24 pixels. */
void drifter_start_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 chance[2];
    volatile u8 *roll;
    s32 percent;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    chance[0] = 3; /* percent */
    roll = &chance[1];
    *roll = RANDOM(100);
    percent = (s8) * (volatile u8 *)chance;
    if ((s8)*roll - percent < 0)
        enemy->moveDestZ = 0x1800;
    else
        enemy->moveDestZ = enemy->posZ + enemy->zOffset - 0x2400;
    enemy->moveStepZ = 0x100;
    enemy->state = OBJ_STATE_TURN_PLAY;
    ai->ready = 0;
    ai->busy = 1;
    steps->now = drifter_sink;
}
