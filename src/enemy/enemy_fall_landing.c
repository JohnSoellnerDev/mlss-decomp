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
#include "enemy/enemy_motion.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

/* Swims up: picks a mood, moves to a side near the bro and rises by flyHeight. */
void blooper_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    u32 speed;
    u16 length;
    u16 rise;

    enemy->ai.index = RANDOM(4);
    speed = *(wander->speed + enemy->ai.index);
    length = RANDOM_OF(wander->length, 2);
    rise = sensor->flyHeight;
    enemy_wander_to(room, enemy, enemy_target_bro(room), length, speed, wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy_start_timed_move_z(enemy, enemy->posZ + PIXELS(rise), enemy->moveTime, 0);
    obj_set_dir_anim(enemy, 0, 2);
    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = DIR8_UP;
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    ai->ready = 0;
    steps->now = blooper_rise_and_sink;
}

/* The way up. At its end the Blooper sinks by fallSpeed a frame until it is dropHeight pixels above the ground. */
#define BLOOPER_RISE(enemy, dropHeight, fallSpeed)   \
    {                                                \
        if ((enemy)->sprite->frame > 1)              \
            (enemy)->state = OBJ_STATE_STILL;        \
        if (!enemy_move_step_xyz(enemy))             \
        {                                            \
            (enemy)->moveDestZ = PIXELS(dropHeight); \
            (enemy)->moveStepZ = fallSpeed;          \
            (enemy)->state = OBJ_STATE_PLAY;         \
            (enemy)->dir = DIR8_UP;                  \
            (enemy)->ai.ready = 1;                   \
        }                                            \
    }

/* Rises, then sinks to dropHeight. After that it either rises again or goes for the bro. */
void blooper_rise_and_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct DiveSensor *sensor = enemy->ai.sensor;

    if (!enemy->ai.ready)
    {
        BLOOPER_RISE(enemy, sensor->dropHeight, OF_MOOD(wander->wait, &enemy->ai));
    }
    else
    {
        if (enemy->sprite->flags.bits.animDone)
            enemy->state = OBJ_STATE_STILL;
        enemy->zOffset -= enemy->moveStepZ;
        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;
            if (RANDOM(100) & 1)
                steps->now = blooper_start_rise;
            else
                steps->now = blooper_start_chase;
        }
    }
}

/* Swims hopLength pixels towards the bro and to flyHeight above them. It goes on with blooper_start_rise, not with
 * blooper_chase, so that the next frame replaces this move: the Blooper never really goes for a bro. */
void blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BlooperParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    u32 speed;
    u32 hopLength;
    u16 rise;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 distance;
    s32 z;

    enemy->ai.index = RANDOM(4);
    speed = OF_MOOD(params->hopSpeed, &enemy->ai);
    hopLength = OF_MOOD(params->hopLength, &enemy->ai);
    rise = sensor->flyHeight;
    bro = enemy_target_bro(room);
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    dx = DIV(dx, 0x10);
    dy = DIV(dy, 0x10);
    distance = SQRT(dx * dx + dy * dy) * 16;
    dx = DIV(dx, distance) * hopLength;
    dy = DIV(dy, distance) * hopLength;
    z = bro->posZ + PIXELS(rise) - (enemy->posZ + enemy->zOffset);
    bro = enemy_target_bro(room);
    ENEMY_START_MOVE_XYZ_CONST(enemy, dx, dy, z, speed, MOVE_RELATIVE);
    obj_set_dir_anim(enemy, 0, 2);
    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = DIR8_UP;
    enemy->sprite->animSpeed = OF_MOOD(wander->animSpeed, ai);
    ai->ready = 0;
    steps->now = blooper_start_rise;
}

/* Unused: as blooper_rise_and_sink, sinking with fallSpeed; then it rises again. */
void blooper_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct BlooperParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;

    if (!enemy->ai.ready)
    {
        BLOOPER_RISE(enemy, sensor->dropHeight, OF_MOOD(params->fallSpeed, &enemy->ai));
    }
    else
    {
        if (enemy->sprite->flags.bits.animDone)
            enemy->state = OBJ_STATE_STILL;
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
    u8 broIndex;

    enemy->sprite->animSpeed = enemy_chases_bro(enemy) ? 0x40 : 0x20;
    drifter_check_reach(room, enemy, &enemy->ai.steps);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        room_find_able_bro(room, &broIndex) != 0)
        ai->chasesBro = 1;
    if (room->front->zOffset == 0 && room->back->zOffset == 0)
        ai->chasesBro = 0;
    ai->steps.now(room, enemy, &ai->steps);
}

/* Sets ai.broInReach while the active bro is in the enemy's home, grown by 32 pixels to each side. */
void drifter_check_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 *home;
    s16 box[BOX_SIZE];
    u8 broIndex;

    home = enemy->ai.sensor;
    if (room_find_able_bro(room, &broIndex) == 0)
        enemy->ai.broInReach = 0;
    else
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        box[BOX_LEFT] = CELL_PIXELS(*home) - 32;
        home++;
        box[BOX_TOP] = CELL_PIXELS(*home) - 32;
        home++;
        box[BOX_RIGHT] = *home * 0x10 + 0x20;
        box[BOX_BOTTOM] = home[1] * 0x10 + 0x20;
        if (!obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            enemy->ai.broInReach = 0;
        else
            enemy->ai.broInReach = 1;
    }
}

/* Starts to sink by 36 pixels, or now and then down to 24 pixels. */
#define DRIFTER_START_SINK(sink)                                      \
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;                 \
    percents[0] = 3;                                                  \
    rolled = &percents[1];                                            \
    *rolled = RANDOM(100);                                            \
    percent = (s8) * (volatile u8 *)percents;                         \
    if ((s8) * rolled - percent < 0)                                  \
        enemy->moveDestZ = PIXELS(24);                                \
    else                                                              \
        enemy->moveDestZ = enemy->posZ + enemy->zOffset - PIXELS(36); \
    enemy->moveStepZ = ONE_PIXEL;                                     \
    enemy->state = OBJ_STATE_TURN_PLAY;                               \
    ai->ready = 0;                                                    \
    ai->busy = 1;                                                     \
    steps->now = sink

/* As drifter_start_sink, but the sinking ends near the ground or a bro (drifter_sink_unused). */
void drifter_start_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 percents[2];
    volatile u8 *rolled;
    s32 percent;

    DRIFTER_START_SINK(drifter_drop_low_unused);
}

/* Sinks until it touches something or is 45 pixels above the bro, then swims to a bro in reach that is
 * chased, else somewhere. */
void drifter_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    enemy->zOffset -= enemy->moveStepZ;
    if (HIT_TILE_Z(enemy))
    {
        if (enemy->ai.broInReach)
        {
            if (enemy->ai.chasesBro && room_find_able_bro(room, &broIndex))
                steps->now = drifter_start_chase_unused;
            else
                steps->now = drifter_start_wander_unused;
        }
        else
            steps->now = drifter_start_wander_unused;
        return;
    }
    if (room_find_able_bro(room, &broIndex) == 0)
    {
        enemy->ai.broInReach = 0;
        return;
    }
    bro = room_entry(room, broIndex);
    if (enemy->posZ + enemy->zOffset > bro->posZ + bro->zOffset + PIXELS(45))
        return;
    if (enemy->ai.broInReach)
    {
        if (enemy->ai.chasesBro)
            steps->now = drifter_start_chase_unused;
        else
            steps->now = drifter_start_wander_unused;
    }
    else
        steps->now = drifter_start_wander_unused;
}

/* Swims to the bro and 32 pixels above them within 40 frames; with no active bro it wanders. */
void drifter_start_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 speed = DRIFTER_WANDER_SPEED;
    s32 height = DRIFTER_HEIGHT;
    u8 relative = MOVE_RELATIVE;
    u8 broIndex;

    if (room_find_able_bro(room, &broIndex) == 0)
    {
        enemy_wander_straight(enemy, 64, speed);
        enemy_start_timed_move_z(enemy, height, 0, MOVE_RELATIVE);
        DRIFTER_START_MOVE(enemy);
        steps->now = drifter_wander_unused;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;
        s32 distance = SQRT(dx * dx + dy * dy + DRIFTER_HEIGHT * DRIFTER_HEIGHT) / 0x100;
        s32 targetZ;

        dx = dx / distance * 160;
        dy = dy / distance * 160;
        targetZ = bro->posZ + bro->zOffset + CELLS(2);
        enemy_start_timed_move(enemy, dx, dy, 40, relative);
        enemy_start_timed_move_z(enemy, targetZ, 40, 1);
        DRIFTER_START_MOVE(enemy);
        enemy->ai.movesInZ = 1;
        steps->now = drifter_chase_unused;
    }
}

/* Unused behaviour 35, a sibling of the Blooper: runs the current step. It chases a bro who jumps in its
 * zone (ai.chasesBro) until both bros are on the ground. */
void drifter_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai;
    s16 *reach;
    s16 box[BOX_SIZE];
    u8 broIndex;

    ai = &enemy->ai;
    reach = enemy->ai.sensor + 8; /* DiveSensor.reach */
    enemy->sprite->animSpeed = enemy_chases_bro(enemy) ? 0x40 : 0x20;
    drifter_check_reach(room, enemy, &enemy->ai.steps);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        room_find_able_bro(room, &broIndex) != 0)
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s16 x = TO_PIXELS(enemy->posX);
        s16 y = TO_PIXELS(enemy->posY);

        box[BOX_LEFT] = x - *reach * 16;
        reach++;
        box[BOX_TOP] = y - *reach * 16;
        reach++;
        box[BOX_RIGHT] = x + *reach * 16;
        box[BOX_BOTTOM] = y + reach[1] * 16;
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            ai->chasesBro = 1;
    }
    if (room->front->zOffset == 0 && room->back->zOffset == 0)
        ai->chasesBro = 0;
    ai->steps.now(room, enemy, &ai->steps);
}

/* Sinks 36 pixels at 1 pixel a frame, in 3 of 100 cases down to a height of 24 pixels. */
void drifter_start_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 percents[2];
    volatile u8 *rolled;
    s32 percent;

    DRIFTER_START_SINK(drifter_sink);
}
