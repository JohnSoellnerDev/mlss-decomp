/* The Bloopers, the enemy that drifts, and the fish in the sand of Teehee Valley on the map. */

#include "global.h"
#include "field/enemies/blooper_sand_cheep.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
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

/* What the sprite sets of the enemies in this file have */
enum HiddenBlooperAnim
{
    HIDDEN_BLOOPER_ANIM_SWIM,
    HIDDEN_BLOOPER_ANIM_APPEAR,
    HIDDEN_BLOOPER_ANIM_LEAVE,
};

/* ==========================================================================
 * The Blooper
 * ========================================================================== */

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

/* The way up. At its end the Blooper sinks by fallSpeed a frame until it is dropHeight pixels above the
 * ground. */
#define BLOOPER_RISE(enemy, dropHeight, fallSpeed)   \
    {                                                \
        if ((enemy)->sprite->frame > 1)              \
            (enemy)->state = OBJ_STATE_STILL;        \
                                                     \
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
        ENEMY_SINK(enemy);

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

/* Swims hopLength pixels towards the bro and to flyHeight above them. It goes on with blooper_start_rise, not
 * with blooper_chase, so that the next frame replaces this move: the Blooper never really goes for a bro. */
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
    dx = DIV(dx, 16);
    dy = DIV(dy, 16);
    distance = SQRT(dx * dx + dy * dy) * 16;
    dx = DIV(dx, distance) * hopLength;
    dy = DIV(dy, distance) * hopLength;
    z = bro->posZ + PIXELS(rise) - (OBJ_Z(enemy));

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
        ENEMY_SINK(enemy);
        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;
            steps->now = blooper_start_rise;
        }
    }
}

/* ==========================================================================
 * The enemy that drifts
 * ========================================================================== */

/* As drifter_run without a zone for the chase: any bro in the air is chased. */
void drifter_run_unused(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex;

    enemy->sprite->animSpeed = enemy_chases_bro(enemy) ? ANIM_SPEED(4) : ANIM_SPEED(2);
    drifter_check_reach(room, enemy, &enemy->ai.steps);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        room_find_able_bro(room, &broIndex))
    {
        ai->chasesBro = 1;
    }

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

    if (!room_find_able_bro(room, &broIndex))
    {
        enemy->ai.broInReach = 0;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        box[BOX_LEFT] = CELL_PIXELS(*home) - 32;
        home++;
        box[BOX_TOP] = CELL_PIXELS(*home) - 32;
        home++;

        box[BOX_RIGHT] = *home * 16 + 32;
        box[BOX_BOTTOM] = home[1] * 16 + 32;
        if (!obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            enemy->ai.broInReach = 0;
        else
            enemy->ai.broInReach = 1;
    }
}

/* Starts to sink by 36 pixels, or in 3 of 100 cases down to 24 pixels. The two numbers are read back from
 * memory (volatile), although they have just been set. */
#define DRIFTER_START_SINK(sink)                      \
    enemy->moveStartZ = OBJ_Z(enemy);                 \
    percents[0] = 3;                                  \
                                                      \
    rolled = &percents[1];                            \
    *rolled = RANDOM(100);                            \
    percent = (s8) * (volatile u8 *)percents;         \
    if ((s8) * rolled - percent < 0)                  \
        enemy->moveDestZ = PIXELS(24);                \
    else                                              \
        enemy->moveDestZ = OBJ_Z(enemy) - PIXELS(36); \
                                                      \
    enemy->moveStepZ = ONE_PIXEL;                     \
    enemy->state = OBJ_STATE_TURN_PLAY;               \
    ai->ready = 0;                                    \
    ai->busy = 1;                                     \
    steps->now = sink

/* As drifter_start_sink, but the sinking ends near the ground or a bro (drifter_drop_low_unused). */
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
        {
            steps->now = drifter_start_wander_unused;
        }

        return;
    }

    if (!room_find_able_bro(room, &broIndex))
    {
        enemy->ai.broInReach = 0;
        return;
    }

    bro = room_entry(room, broIndex);
    if (OBJ_Z(enemy) > OBJ_Z(bro) + PIXELS(45))
        return;

    if (enemy->ai.broInReach)
    {
        if (enemy->ai.chasesBro)
            steps->now = drifter_start_chase_unused;
        else
            steps->now = drifter_start_wander_unused;
    }
    else
    {
        steps->now = drifter_start_wander_unused;
    }
}

/* Swims 160 pixels towards the bro in 40 frames, and rises by their height plus 32 pixels (meant was
 * probably: to 32 pixels above them). With no active bro it wanders. */
void drifter_start_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 speed = DRIFTER_WANDER_SPEED;
    s32 height = DRIFTER_HEIGHT;
    u8 relative = MOVE_RELATIVE;
    u8 broIndex;

    if (!room_find_able_bro(room, &broIndex))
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
        s32 distance = SQRT(dx * dx + dy * dy + DRIFTER_HEIGHT * DRIFTER_HEIGHT) / 256;
        s32 targetZ;

        dx = dx / distance * 160;
        dy = dy / distance * 160;
        targetZ = OBJ_Z(bro) + CELLS(2);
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
    enemy->sprite->animSpeed = enemy_chases_bro(enemy) ? ANIM_SPEED(4) : ANIM_SPEED(2);

    drifter_check_reach(room, enemy, &enemy->ai.steps);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        room_find_able_bro(room, &broIndex))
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

/* It dives 160 pixels far towards the bro, to a place above them; without one it wanders. */
void drifter_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 speed = DRIFTER_WANDER_SPEED;
    s32 height = DRIFTER_HEIGHT;
    u8 relative = MOVE_RELATIVE;
    u8 broIndex;

    if (!room_find_able_bro(room, &broIndex))
    {
        enemy_wander_straight(enemy, 64, speed);
        enemy_start_timed_move_z(enemy, height, 0, MOVE_RELATIVE);
        DRIFTER_START_MOVE(enemy);
        steps->now = drifter_wander;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;
        s32 distance = SQRT(dx * dx + dy * dy + DRIFTER_HEIGHT * DRIFTER_HEIGHT) / 256;
        s32 targetZ;

        dx = dx / distance * 160;
        dy = dy / distance * 160;
        targetZ = OBJ_Z(bro) + CELLS(2);
        enemy_start_timed_move(enemy, dx, dy, 40, relative);
        enemy_start_timed_move_z(enemy, targetZ, 40, MOVE_RELATIVE);
        DRIFTER_START_MOVE(enemy);
        enemy->ai.movesInZ = 1;
        steps->now = drifter_chase;
    }
}

/* Whether the bro is in the box around the drifter in which it goes for them */
bool drifter_bro_in_reach(struct Room *room, struct FieldObj *enemy)
{
    const struct DiveSensor *sensor;
    s16 box[BOX_SIZE];
    u8 slot;
    struct FieldObj *member;
    s16 x;
    s16 y;

    sensor = enemy->ai.sensor;
    if (!enemy->ai.broInReach)
        return false;
    if (!room_find_able_bro(room, &slot))
        return false;
    if (!enemy->ai.chasesBro)
        return false;

    member = room_entry(room, slot);
    x = TO_PIXELS(enemy->posX);
    y = TO_PIXELS(enemy->posY);
    box[BOX_LEFT] = x - CELL_PIXELS(sensor->reach.left);
    box[BOX_TOP] = y - CELL_PIXELS(sensor->reach.top);
    box[BOX_RIGHT] = x + CELL_PIXELS(sensor->reach.right);
    box[BOX_BOTTOM] = y + CELL_PIXELS(sensor->reach.bottom);
    return obj_is_in_area(box, member, BOX_ANY_HEIGHT, 0) == true;
}

/* ==========================================================================
 * The hidden Blooper
 * ========================================================================== */

/* The hidden Blooper: it lurks unseen at its home, appears when a bro comes near and dives at them, sinks
 * down on them and starts again; away from its home it returns, sinking now and then, and hides. */
#define HIDDEN_BLOOPER_APPEARS(ai) ((ai)->bit4) /* its picture still changes */

void hidden_blooper_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);

    obj_set_visible(enemy, 1);
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    enemy->state = OBJ_STATE_PLAY;
    ENEMY_SHOW_ANIM(enemy, HIDDEN_BLOOPER_ANIM_APPEAR, -1);
    enemy->sprite->animSpeed = params->appearAnimSpeed[enemy->ai.index];

    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    HIDDEN_BLOOPER_APPEARS(&enemy->ai) = 1;
    steps->now = hidden_blooper_first_dive;
    steps->next = hidden_blooper_first_chase;
}

/* The dive starts from the home, once it has appeared. */
void hidden_blooper_first_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    s32 dx;
    s32 dy;
    s32 distance;
    s32 dz;
    u8 length;

    if (HIDDEN_BLOOPER_APPEARS(&enemy->ai))
    {
        if (enemy->sprite->flags.animDone)
        {
            struct FieldObj *bro = enemy_target_bro(room);

            obj_place(enemy, ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, 1, 0);

            dx = bro->posX - enemy->posX;
            dy = bro->posY - enemy->posY;
            distance = DIV(SQRT(dx * dx + dy * dy), ONE_PIXEL);
            dz = bro->posZ + PIXELS(sensor->flyHeight) - (OBJ_Z(enemy));
            length = OF_MOOD(params->diveLength, ai);
            dx = length * DIV(dx, distance);
            dy = length * DIV(dy, distance);
            enemy_start_move_xyz(enemy, dx, dy, dz, OF_MOOD(params->diveSpeed, ai), MOVE_RELATIVE);
            ENEMY_SHOW_ANIM(enemy, HIDDEN_BLOOPER_ANIM_SWIM, 2);
            enemy->sprite->animSpeed = OF_MOOD(params->diveAnimSpeed, ai);

            enemy->touchable = 1;
            enemy->stoppedByBros = 1;
            enemy->solidToBros = 1;
            HIDDEN_BLOOPER_APPEARS(ai) = 0;
        }
    }
    else
    {
        if (enemy->sprite->animTime >= 256)
            enemy->state = OBJ_STATE_TURN_STILL;
        if (!enemy_move_step_xyz(enemy))
            steps->now = hidden_blooper_first_drop;
    }
}

/* Drops from where it floats to a bit above the bro. */
#define HIDDEN_BLOOPER_AIM_DROP(room, enemy, speed)           \
    {                                                         \
        struct FieldObjAi *ai = &(enemy)->ai;                 \
        const struct DiveParams *params = (enemy)->ai.rec;    \
        const struct DiveSensor *sensor = (enemy)->ai.sensor; \
        struct FieldObj *bro = enemy_target_bro(room);        \
        u16 height;                                           \
                                                              \
        (enemy)->moveStartZ = OBJ_Z(enemy);                   \
        height = sensor->dropHeight;                          \
        (enemy)->moveDestZ = bro->posZ + PIXELS(height);      \
        (enemy)->moveStepZ = OF_MOOD(params->speed, ai);      \
        (enemy)->state = OBJ_STATE_TURN_PLAY;                 \
    }

void hidden_blooper_first_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    HIDDEN_BLOOPER_AIM_DROP(room, enemy, dropSpeed);
    steps->now = hidden_blooper_drop;
}

/* Below a roof it swims straight to the bro, else a fixed length in their direction. */
void hidden_blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro = enemy_target_bro(room);
    s32 dx = bro->posX - enemy->posX;
    s32 dy = bro->posY - enemy->posY;
    s32 distance = DIV(SQRT(dx * dx + dy * dy), ONE_PIXEL);
    s32 dz;
    u8 length;
    u16 speed;
    s32 floor;
    s32 underside;
    s32 top;
    s32 height = PIXELS(sensor->flyHeight);

    dz = bro->posZ + height - (OBJ_Z(enemy));
    length = OF_MOOD(params->chaseLength, ai);
    dx = DIV(dx, distance) * length;
    dy = DIV(dy, distance) * length;
    speed = OF_MOOD(params->chaseSpeed, ai);

    if (TILE_QUERY_CONST(room->map, enemy->posX, enemy->posY, &floor, &underside, &top, false, true)->openTop)
        enemy_start_move_xyz(enemy, bro->posX, bro->posY, bro->posZ + height, speed, MOVE_ABSOLUTE);
    else
        enemy_start_move_xyz(enemy, dx, dy, dz, speed, MOVE_RELATIVE);

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->chaseAnimSpeed, ai);
    steps->now = hidden_blooper_chase;
}

void hidden_blooper_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    HIDDEN_BLOOPER_AIM_DROP(room, enemy, sinkSpeed);
    steps->now = hidden_blooper_drop;

    enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
    if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        steps->next = hidden_blooper_start_chase;
    else
        steps->next = hidden_blooper_start_home;
}

/* A fixed length towards the home, ending two cells above it; higher up it goes up two more cells. */
void hidden_blooper_start_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 above = -CELLS(2);
    u8 relative = MOVE_RELATIVE;
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    s32 dx = enemy->ai.homeX - enemy->posX;
    s32 dy = enemy->ai.homeY - enemy->posY;
    s32 distance = DIV(SQRT(dx * dx + dy * dy), ONE_PIXEL);
    u8 length = OF_MOOD(params->homeLength, &enemy->ai);
    s32 z;
    s32 homeZ;
    s32 rise;
    u16 speed;

    dx = DIV(dx, distance) * length;
    dy = DIV(dy, distance) * length;

    z = OBJ_Z(enemy);
    homeZ = enemy->ai.homeZ + enemy->ai.homeZOffset;
    if (z > homeZ)
        rise = CELLS(2);
    else
        rise = homeZ - (z + above);

    speed = OF_MOOD(params->homeSpeed, ai);
    enemy_start_move_xyz(enemy, dx, dy, rise, speed, relative);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, ai);
    steps->now = hidden_blooper_go_home;
    steps->next = hidden_blooper_drop_on_way_home;
}

/* Over the home (25 pixels to the sides, 19 up and down) it hides when this move is done. */
void hidden_blooper_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 homeBox[BOX_SIZE];
    s16 homeX;
    s16 homeY;
    u8 moving;
    s16 x;
    s16 y;
    u16 halfWidth;

    homeX = TO_PIXELS(enemy->ai.homeX);
    homeY = TO_PIXELS(enemy->ai.homeY);
    x = DIV(enemy->posX, ONE_PIXEL);
    y = DIV(enemy->posY, ONE_PIXEL);
    halfWidth = DIV(enemy->tileBoxWidth, 2 * ONE_PIXEL);

    if (enemy->sprite->frame == 2)
        enemy->state = OBJ_STATE_TURN_STILL;

    moving = enemy_move_step_xyz(enemy);
    homeBox[BOX_LEFT] = homeX - 25;

    homeBox[BOX_TOP] = homeY - 19;
    homeBox[BOX_RIGHT] = homeX + 25;
    homeBox[BOX_BOTTOM] = homeY + 19;
    if (steps->next != hidden_blooper_start_leave && x + halfWidth >= homeBox[BOX_LEFT] &&
        x - halfWidth <= homeBox[BOX_RIGHT] && y >= homeBox[BOX_TOP] &&
        y - DIV(enemy->tileBoxDepth, ONE_PIXEL) <= homeBox[BOX_BOTTOM])
    {
        steps->next = hidden_blooper_start_leave;
    }

    if (moving == 0)
        steps->now = steps->next;
}

/* ai.timer: it still sinks to its home; then it goes out of sight. */
void hidden_blooper_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    if (enemy->ai.timer != 0)
    {
        enemy->zOffset -= enemy->moveStepZ;

        if (OBJ_Z(enemy) <= enemy->moveDestZ)
        {
            enemy->state = OBJ_STATE_PLAY;

            enemy->sprite->flags.mode = ANIM_HOLD_LAST;
            ENEMY_SHOW_ANIM(enemy, HIDDEN_BLOOPER_ANIM_LEAVE, -1);
            enemy->sprite->animSpeed = OF_MOOD(params->leaveAnimSpeed, &enemy->ai);

            enemy->touchable = 0;
            enemy->stoppedByBros = 0;
            enemy->solidToBros = 0;
            enemy->ai.timer = 0;
        }
    }
    else if (enemy->sprite->animTime >= ANIM_SPEED(133))
    {
        enemy->state = OBJ_STATE_STILL;
        steps->now = hidden_blooper_hide;
        steps->next = hidden_blooper_reset;
        hidden_blooper_hide(room, enemy, steps);
    }
}

/* ==========================================================================
 * The fish in the sand
 * ========================================================================== */

enum SandCheepAnim /* 0 to 2: its fin, seen from behind, from the side and from the front */
{
    SAND_CHEEP_ANIM_FIN_SINKS = 3,
    SAND_CHEEP_ANIM_JUMP_OUT = 4,
    SAND_CHEEP_ANIM_FLY_UP = 5,
    SAND_CHEEP_ANIM_FALL = 7,
    SAND_CHEEP_ANIM_DIG_IN = 8,
    SAND_CHEEP_ANIM_FIN_RISES = 9
};

/* States of the fish in the sand. The jump out of the sand, the fall and the fin that comes out
 * again are only pictures. */
enum BuriedFishState
{
    BURIED_FISH_WANDER,
    BURIED_FISH_CHASE,
    BURIED_FISH_SUBMERGE,
    BURIED_FISH_JUMP_UP,
    BURIED_FISH_LEAP,
    BURIED_FISH_5, /* does nothing */
    BURIED_FISH_FALL,
    BURIED_FISH_DIG_IN,
    BURIED_FISH_RESURFACE,
    BURIED_FISH_GO_HOME,
    BURIED_FISH_WAIT,
    BURIED_FISH_LEAP_UPRIGHT,
    BURIED_FISH_SHAKE,
    BURIED_FISH_HOP_OFF,
};

/* The bits of FieldObjAi that it uses */
#define BURIED_FISH_SHAKES_RIGHT(ai) ((ai)->bit2)
#define BURIED_FISH_RISES(ai)        ((ai)->bit4) /* in a leap: its picture is still the one for the way up */

/* The fish can be touched only while it is out of the sand. */
#define BURIED_FISH_SET_SOLID(enemy, on) \
    {                                    \
        (enemy)->solidToBros = (on);     \
        (enemy)->touchable = (on);       \
        (enemy)->stoppedByBros = (on);   \
    }

void buried_fish_chase_unused(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex;
    struct FieldObj *bro;
    u16 speed;
    const struct SandCheepSensor *sensor;

    if (!room_find_able_bro(room, &broIndex) || enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
        return;
    }

    sensor = enemy->ai.sensor;
    if (sensor->strikes != 0 && buried_fish_bro_in_reach(room, enemy) &&
        (room->front->action == ACTION_RISE || room->back->action == ACTION_RISE))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_SUBMERGE);
        return;
    }

    bro = room_entry(room, broIndex);
    speed = OF_MOOD(ENEMY_PARAMS(ai, SandCheepParams)->chaseSpeed, ai);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}

/* First its fin sinks into the sand (ai.timer), then it jumps up out of it. */
void buried_fish_submerge(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        if (sprite->frame > 8)
        {
            BURIED_FISH_SET_SOLID(enemy, false);
        }

        if (sprite->frame > 13 && FRAME_TIME_LEFT(sprite) <= 0)
        {
            BURIED_FISH_SET_SOLID(enemy, true);
            buried_fish_play_state(room, enemy, BURIED_FISH_JUMP_UP);
            enemy->ai.timer = 0;
        }
    }
    else if (sprite->frame > 1 && FRAME_TIME_LEFT(sprite) <= 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_LEAP);
    }
}

/* On the ground it digs itself in; on a hidden Luigi it shakes. */
static inline void buried_fish_land(struct Room *room, struct FieldObj *enemy)
{
    enemy->zOffset = 0;
    enemy->hasShadow = 0;

    if (enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, OBJ_Z(enemy)))
        buried_fish_set_state(room, enemy, BURIED_FISH_SHAKE);
    else
        buried_fish_set_state(room, enemy, BURIED_FISH_DIG_IN);
}

/* It flies along with a quarter of the bro's own speed. */
void buried_fish_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 dirZ = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (dirZ != 0)
    {
        s32 length = SQRT(dirZ * dirZ);
        s32 rise = DIV(dirZ * enemy->moveStepZ, length);

        enemy->zOffset += rise;
    }

    enemy->moveStepZ -= enemy->gravity;
    if (enemy->moveStepZ < 0)
    {
        if (BURIED_FISH_RISES(&enemy->ai))
        {
            buried_fish_play_state(room, enemy, BURIED_FISH_FALL);
            BURIED_FISH_RISES(&enemy->ai) = 0;
        }

        if (enemy->zOffset <= PIXELS(4))
        {
            buried_fish_land(room, enemy);
            return;
        }
    }

    enemy->posX += enemy->speedX + room->front->speedX / 4;
    enemy->posY += enemy->speedY + room->front->speedY / 4;
}

/* First it slips into the sand (ai.timer); when its fin is out again, it wanders on or swims home. */
void buried_fish_dig_in(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    struct Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        if (sprite->frame > 2)
        {
            BURIED_FISH_SET_SOLID(enemy, false);
        }

        if (sprite->frame > 3 && FRAME_TIME_LEFT(sprite) <= 0)
        {
            buried_fish_play_state(room, enemy, BURIED_FISH_RESURFACE);
            enemy->ai.timer = 0;
        }
    }
    else
    {
        if (sprite->frame != 0)
        {
            BURIED_FISH_SET_SOLID(enemy, true);
        }

        if (sprite->frame > 2 && FRAME_TIME_LEFT(sprite) <= 0)
        {
            enemy->state = OBJ_STATE_STILL;
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
                buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
            else
                buried_fish_set_state(room, enemy, BURIED_FISH_GO_HOME);
        }
    }
}

/* Every 40 frames it looks for a bro. */
void buried_fish_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    if (enemy->ai.waitTimer == 0)
    {
        if (buried_fish_bro_in_reach(room, enemy))
        {
            buried_fish_set_state(room, enemy, BURIED_FISH_CHASE);
            return;
        }

        enemy->ai.waitTimer = 40;
    }
    else
    {
        enemy->ai.waitTimer--;
    }

    if (!enemy_move_step_4(enemy))
        enemy_wander_straight(enemy, RANDOM_OF(wander->length, 2), (s16)RANDOM_OF(wander->speed, 4));
}

/* Straight at the bro, jumping at them when they are in reach; it gives up outside its home and stops before
 * buried Luigi. */
void buried_fish_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro;
    u16 speed;

    if (!room_find_able_bro(room, &broIndex))
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
            return;
        }

        buried_fish_set_state(room, enemy, BURIED_FISH_GO_HOME);
        return;
    }
    else
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (!obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            buried_fish_set_state(room, enemy, BURIED_FISH_GO_HOME);
            return;
        }
    }

    if (room->pairMove != PAIR_MOVE_UNDERGROUND && ENEMY_SENSOR(&enemy->ai, SandCheepSensor)->strikes != 0 &&
        buried_fish_bro_in_reach(room, enemy))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_SUBMERGE);
        return;
    }

    bro = room_entry(room, broIndex);
    speed = OF_MOOD(ENEMY_PARAMS(ai, SandCheepParams)->chaseSpeed, ai);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);

    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    if (enemy_on_buried_luigi(room, enemy, enemy->posX + enemy->speedX, enemy->posY + enemy->speedY,
                              OBJ_Z(enemy)))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    }
    else
    {
        enemy_move_step_5(enemy);
    }
}

/* On top of buried Luigi it shakes for two seconds at least and until he is gone. */
void buried_fish_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (++enemy->moveTime > 3)
    {
        if (BURIED_FISH_SHAKES_RIGHT(&enemy->ai))
            enemy->posX += PIXELS(4);
        else
            enemy->posX -= PIXELS(4);

        enemy->speedX = enemy->posX - enemy->prev.posX;
        enemy->moveTime = 0;
        if (ai->timer < U16_MAX)
            ai->timer++;
        BURIED_FISH_SHAKES_RIGHT(ai) = !BURIED_FISH_SHAKES_RIGHT(ai);
    }

    if (ai->timer >= 30 && !enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, OBJ_Z(enemy)))
        buried_fish_set_state(room, enemy, BURIED_FISH_HOP_OFF);
}

/* Step length of a hop: the per-frame speed decrease that brings a jump started at `speed` back
   down after rising `height`, for the given gravity term. */
static inline s32 hop_step_len(s32 height, s32 speed, s32 gravity)
{
    s32 sum = height * 2 + speed;

    return DIV((sum >> 1) - gravity, sum);
}

/* A hop of ten pixels off Luigi (ai.timer: it has started) */
void buried_fish_hop_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 rise;

    if (enemy->ai.timer == 0)
    {
        enemy->moveDestZ = enemy->posZ + PIXELS(10);
        enemy->moveStartZ = OBJ_Z(enemy);
        enemy->ai.moveLength = enemy->moveDestZ - enemy->moveStartZ;
        enemy->moveStepZ = FIXED(2);
        enemy->moveSpeed = FIXED(2);
        enemy->gravity = -hop_step_len(enemy->ai.moveLength, FIXED(2), FIXED(2) * FIXED(2));
        if (enemy->gravity == 0)
            enemy->gravity = 1;

        enemy->ai.timer = 1;
        return;
    }

    if (enemy->ai.timer != 1)
        return;

    rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);
    if (rise != 0)
    {
        s32 length = SQRT(rise * rise);

        enemy->zOffset += DIV(rise * enemy->moveStepZ, length);
    }

    enemy->moveStepZ -= enemy->gravity;
    if (enemy->moveStepZ < 0 && enemy->zOffset <= PIXELS(4))
        buried_fish_land(room, enemy);
}

/* The step function for the state and what the move needs that it starts */
void buried_fish_set_handler(struct Room *room, struct FieldObj *enemy, u8 state)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;

    u32 roll;

    struct FieldObj *bro;

    if (state == BURIED_FISH_WANDER)
    {
        enemy->stopsBuried = 1;
        enemy->ai.waitTimer = 80;
        speed = RANDOM_OF(wander->speed, 4);
        enemy_wander_straight(enemy, RANDOM_OF(wander->length, 2), speed);
        enemy->ai.steps.now = buried_fish_wander;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        enemy->stopsBuried = 1;
        enemy->ai.steps.now = buried_fish_chase;
    }
    else if (state == BURIED_FISH_SUBMERGE)
    {
        enemy->ai.steps.now = buried_fish_submerge;
    }
    else if (state == BURIED_FISH_LEAP)
    {
        /* where the bro will be in six frames, 40 pixels high */
        speed = FIXED(5.5);
        enemy_start_move(enemy, room->front->posX, room->front->posY, speed, MOVE_ABSOLUTE);
        bro = room->front;

        enemy->speedX = bro->posX + bro->speedX * 6 - enemy->posX;
        enemy->speedY = bro->posY + bro->speedY * 6 - enemy->posY;
        enemy_distance_xy(enemy, bro);
        enemy->speedX = DIV(enemy->speedX, 32);
        enemy->speedY = DIV(enemy->speedY, 32);

        enemy->moveDestZ = OBJ_Z(enemy) + PIXELS(40);
        enemy->moveStartZ = OBJ_Z(enemy);
        enemy->ai.moveLength = DIV(enemy->moveDestZ - enemy->moveStartZ, 1);
        enemy->moveStepZ = speed;
        enemy->moveSpeed = speed;
        enemy->gravity = -hop_step_len(enemy->ai.moveLength, speed, FIXED(5.5) * FIXED(5.5));
        if (enemy->gravity == 0)
            enemy->gravity = 1;

        enemy->hasShadow = 1;
        buried_fish_play_state(room, enemy, BURIED_FISH_LEAP);

        roll = RANDOM(100);
        if (roll >= 20)
            enemy->ai.steps.now = buried_fish_leap;
        else
            enemy->ai.steps.now = buried_fish_leap_upright;
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->stopsBuried = 1;
        enemy->ai.steps.now = buried_fish_dig_in;
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
        speed = RANDOM_OF(wander->speed, 4);
        enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, MOVE_ABSOLUTE);
        enemy->ai.steps.now = buried_fish_go_home;
    }
    else if (state == BURIED_FISH_WAIT)
    {
        enemy->ai.waitTimer = RANDOM_OF(wander->wait, 4);
        enemy->ai.steps.now = enemy_wait;
        enemy->ai.steps.afterWait = buried_fish_wander;
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
        enemy->ai.steps.now = buried_fish_leap_upright;
    }
    else if (state == BURIED_FISH_SHAKE)
    {
        enemy->stopsBuried = 0;
        enemy->ai.steps.now = buried_fish_shake;
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        enemy->stopsBuried = 0;
        enemy->ai.steps.now = buried_fish_hop_off;
    }
}

/* The picture for the state */
void buried_fish_play_state(struct Room *room, struct FieldObj *enemy, u8 state)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (state == BURIED_FISH_WANDER)
    {
        struct FieldObjWander *wander = &enemy->ai.params.wander;

        enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
        enemy->sprite->flags.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        struct FieldObj *bro;

        enemy->sprite->animSpeed = ANIM_SPEED(3);
        enemy->sprite->flags.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
        bro = room->front;
        obj_set_dir_anim(enemy, vector_dir4(bro->posX - enemy->posX, bro->posY - enemy->posY), 0);
    }
    else if (state == BURIED_FISH_SUBMERGE)
    {
        enemy->sprite->animSpeed = 49;
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, SAND_CHEEP_ANIM_FIN_SINKS, 0);
    }
    else if (state == BURIED_FISH_JUMP_UP)
    {
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;

        if (enemy->moveDestX >= enemy->posX)
            enemy->sprite->oam.flipX = 0;
        else
            enemy->sprite->oam.flipX = 1;

        ENEMY_SHOW_ANIM(enemy, SAND_CHEEP_ANIM_JUMP_OUT, 0);
    }
    else if (state == BURIED_FISH_LEAP)
    {
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_STILL;

        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_FLY_UP, 0, NULL, 0);
        if (enemy->moveDestX >= enemy->posX)
            enemy->sprite->oam.flipX = 0;
        else
            enemy->sprite->oam.flipX = 1;

        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_5)
    { /* no picture of its own */
    }
    else if (state == BURIED_FISH_FALL)
    {
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_STILL;
        ENEMY_SHOW_ANIM(enemy, SAND_CHEEP_ANIM_FALL, 0);
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, SAND_CHEEP_ANIM_DIG_IN, 0);
    }
    else if (state == BURIED_FISH_RESURFACE)
    {
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, SAND_CHEEP_ANIM_FIN_RISES, 0);
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
        enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
        enemy->sprite->flags.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
        obj_set_dir_anim(enemy, vector_dir4(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 0);
    }
    else if (state == BURIED_FISH_WAIT)
    {
        enemy->sprite->flags.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, speed_dir8(&enemy->speedX, &enemy->speedY), -1);
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
    }
    else if (state == BURIED_FISH_SHAKE)
    {
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        enemy->sprite->animSpeed = 17;
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, SAND_CHEEP_ANIM_FLY_UP, 0);
    }
}

void buried_fish_set_timers(struct Room *room, struct FieldObj *enemy, u8 state)
{
    if (state == BURIED_FISH_WANDER)
    {
        enemy->ai.waitTimer = 80;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        enemy->ai.waitTimer = 65;
    }
    else if (state == BURIED_FISH_SUBMERGE)
    {
        enemy->ai.timer = 1;
    }
    else if (state == BURIED_FISH_JUMP_UP)
    {
    }
    else if (state == BURIED_FISH_LEAP)
    {
        BURIED_FISH_RISES(&enemy->ai) = 1;
    }
    else if (state == BURIED_FISH_5)
    {
    }
    else if (state == BURIED_FISH_FALL)
    {
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->ai.timer = 1;
    }
    else if (state == BURIED_FISH_RESURFACE)
    {
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
    }
    else if (state == BURIED_FISH_WAIT)
    {
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
    }
    else if (state == BURIED_FISH_SHAKE)
    {
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        enemy->ai.timer = 0;
    }
}

void buried_fish_set_state(struct Room *room, struct FieldObj *enemy, u8 state)
{
    buried_fish_set_timers(room, enemy, state);
    buried_fish_set_handler(room, enemy, state);
    buried_fish_play_state(room, enemy, state);
}

/* Whether the bro in front is close enough to jump at */
bool buried_fish_bro_in_reach(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];

    enemy_load_box_mirrored(box, enemy, BOX_IN_SENSOR | BOX_S8,
                            OFFSET_OF(struct SandCheepSensor, strikeReach));
    return obj_reaches(box, enemy, room->front, 48, 48) != 0;
}

/* One jump in five goes straight up; it lands shaking. */
void buried_fish_leap_upright(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (rise != 0)
    {
        s32 length = SQRT(rise * rise);

        enemy->zOffset += DIV(rise * enemy->moveStepZ, length);
    }

    enemy->moveStepZ -= enemy->gravity;
    if (enemy->moveStepZ < 0 && enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        buried_fish_set_state(room, enemy, BURIED_FISH_SHAKE);
    }
}

void buried_fish_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
}

void buried_fish_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->allowsActions = 0;
    ENEMY_SET_HOME(enemy, &enemy->ai);
    buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    enemy->ai.state = enemy_run;
    enemy->ai.index = RANDOM(4);
}

/* ==========================================================================
 * The hidden Blooper
 * ========================================================================== */

void hidden_blooper_hide(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->ai.waitTimer = OF_MOOD(params->leaveWait, &enemy->ai);
    obj_set_visible(enemy, 0);
    enemy->activeOffscreen = 0;
    steps->now = enemy_wait;
    steps->afterWait = steps->next;
}

void hidden_blooper_start_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveDestZ = enemy->ai.homeZ + enemy->ai.homeZOffset;
    enemy->moveStepZ = OF_MOOD(params->leaveSpeed, &enemy->ai);
    enemy->ai.timer = 1;
    steps->now = hidden_blooper_leave;
}

void hidden_blooper_drop_on_way_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveDestZ = OBJ_Z(enemy) - CELLS(3);
    enemy->moveStepZ = OF_MOOD(params->leaveSpeed, &enemy->ai);
    enemy->state = OBJ_STATE_TURN_PLAY;
    steps->now = hidden_blooper_drop;
    steps->next = hidden_blooper_start_home;
}

void hidden_blooper_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    ENEMY_SINK(enemy);
    if (!HIT_TILE_Z(enemy) && OBJ_Z(enemy) > enemy->moveDestZ)
        return;
    steps->now = steps->next;
}

void hidden_blooper_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
        enemy->state = OBJ_STATE_TURN_STILL;
    if (!enemy_move_step_xyz(enemy))
        steps->now = hidden_blooper_start_drop;
}

void hidden_blooper_first_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->activeOffscreen = 1;
    steps->now = hidden_blooper_start_chase;
    hidden_blooper_start_chase(room, enemy, steps);
}

void hidden_blooper_reset(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_STILL;
    obj_set_visible(enemy, 0);
    obj_place(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0, 0);
    steps->now = hidden_blooper_wait;
}

void hidden_blooper_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    ENEMY_SET_HOME(enemy, &enemy->ai);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = hidden_blooper_reset;
    enemy->ai.steps.next = NULL;
}

/* ==========================================================================
 * The enemy that drifts
 * ========================================================================== */

void drifter_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
        enemy->state = OBJ_STATE_TURN_STILL;
    enemy_move_step_6(enemy);
    if (!enemy_move_step_z_2(enemy))
    {
        enemy->ai.movesInZ = 0;
        steps->now = drifter_start_drop;
    }
}

void drifter_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];

    ENEMY_SINK(enemy);
    if (HIT_TILE_Z(enemy))
    {
        if (drifter_bro_in_reach(room, enemy))
            steps->now = drifter_start_chase;
        else
            steps->now = drifter_start_wander;
    }
    else if (OBJ_Z(enemy) <= enemy->moveDestZ)
    {
        steps->now = drifter_start_sink_on;
    }
}

void drifter_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2 && FRAME_ENDS(enemy->sprite))
        enemy->state = OBJ_STATE_TURN_STILL;
    enemy_move_step_4(enemy);
    if (!enemy_move_step_z_2(enemy))
        steps->now = drifter_start_sink;
}

void drifter_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_wander_straight(enemy, 64, DRIFTER_WANDER_SPEED);
    enemy_start_timed_move_z(enemy, DRIFTER_HEIGHT, 0, MOVE_RELATIVE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander;
}

void drifter_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->sprite->frame = 0;
    enemy->sprite->animSpeed = ANIM_SPEED(2);
    enemy->ai.state = drifter_run;
    enemy->ai.steps.now = drifter_start_wander;
}

void drifter_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
        enemy->state = OBJ_STATE_TURN_STILL;
    enemy_move_step_6(enemy);
    if (!enemy_move_step_z_2(enemy))
    {
        enemy->ai.movesInZ = 0;
        steps->now = drifter_start_drop_unused;
    }
}

void drifter_drop_low_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    ENEMY_SINK(enemy);
    if (HIT_TILE_Z(enemy))
    {
        if (enemy->ai.broInReach && (enemy->ai.chasesBro && room_find_able_bro(room, &broIndex)))
            steps->now = drifter_start_chase_unused;
        else
            steps->now = drifter_start_wander_unused;
    }
    else if (OBJ_Z(enemy) <= enemy->moveDestZ)
    {
        steps->now = drifter_start_sink_on_unused;
    }
}

void drifter_wander_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
        enemy->state = OBJ_STATE_TURN_STILL;
    enemy_move_step_4(enemy);
    if (!enemy_move_step_z_2(enemy))
        steps->now = drifter_start_sink_unused;
}

void drifter_start_wander_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_wander_straight(enemy, 64, DRIFTER_WANDER_SPEED);
    enemy_start_timed_move_z(enemy, DRIFTER_HEIGHT, 0, MOVE_RELATIVE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander_unused;
}

/* ==========================================================================
 * Short steps of the Bloopers and the enemy that drifts
 * ========================================================================== */

void blooper_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = blooper_start_rise;
}

static inline bool bro_comes_near(s16 *box, struct FieldObj *bro, s16 zAbove, s16 zBelow)
{
    return obj_is_in_area(box, bro, zAbove, zBelow);
}

/* Hidden at its home until a bro comes near, at most 32 pixels higher or lower */
void hidden_blooper_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    s16 z;

    if (room_find_able_bro(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        z = DIV(OBJ_Z(enemy), ONE_PIXEL);
        if (bro_comes_near(box, bro, z + 32, z - 32))
            steps->now = hidden_blooper_appear;
    }
}

void drifter_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveDestZ = OBJ_Z(room->front);
    enemy->moveStepZ = FIXED(3);
    DRIFTER_START_MOVE(enemy);
    steps->now = drifter_drop;
}

void drifter_start_sink_on(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_sink_on;
}

void drifter_start_drop_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveDestZ = OBJ_Z(room->front);
    enemy->moveStepZ = FIXED(3);
    DRIFTER_START_MOVE(enemy);
    steps->now = drifter_drop_unused;
}

void drifter_start_sink_on_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_sink_unused;
}

/* Drops until it reaches its height or a tile; then it goes for a bro in reach, if its kind does so, or on
 * its way. */
#define DRIFTER_DROP(enemy, steps, chase, wander)                    \
    {                                                                \
        if ((enemy)->sprite->flags.animDone)                         \
            (enemy)->state = OBJ_STATE_STILL;                        \
                                                                     \
        (enemy)->zOffset -= (enemy)->moveStepZ;                      \
        if (!HIT_TILE_Z(enemy) && OBJ_Z(enemy) > (enemy)->moveDestZ) \
            return;                                                  \
                                                                     \
        if ((enemy)->ai.broInReach)                                  \
        {                                                            \
            if ((enemy)->ai.chasesBro)                               \
                (steps)->now = chase;                                \
            else                                                     \
                (steps)->now = wander;                               \
        }                                                            \
        else                                                         \
        {                                                            \
            (steps)->now = wander;                                   \
        }                                                            \
    }

void drifter_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    DRIFTER_DROP(enemy, steps, drifter_start_chase, drifter_start_wander);
}

/* On to 45 pixels above the bro */
void drifter_sink_on(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    enemy->zOffset -= enemy->moveStepZ;

    if (HIT_TILE_Z(enemy))
    {
        if (drifter_bro_in_reach(room, enemy))
            steps->now = drifter_start_chase;
        else
            steps->now = drifter_start_wander;

        return;
    }

    if (!room_find_able_bro(room, &broIndex))
    {
        enemy->ai.broInReach = 0;
        return;
    }

    bro = room_entry(room, broIndex);
    if (OBJ_Z(enemy) > OBJ_Z(bro) + PIXELS(45))
        return;
    if (drifter_bro_in_reach(room, enemy))
        steps->now = drifter_start_chase;
    else
        steps->now = drifter_start_wander;
}

void drifter_drop_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    DRIFTER_DROP(enemy, steps, drifter_start_chase_unused, drifter_start_wander_unused);
}
