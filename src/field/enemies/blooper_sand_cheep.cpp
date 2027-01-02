/* The Bloopers, the enemy that drifts, and the fish in the sand of Teehee Valley on the map. */

#include "global.h"
#include "field/enemies/blooper_sand_cheep.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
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

/* What the sprite sets of the enemies in this file have */
enum HiddenBlooperAnim
{
    HIDDEN_BLOOPER_ANIM_SWIM,
    HIDDEN_BLOOPER_ANIM_APPEAR,
    HIDDEN_BLOOPER_ANIM_LEAVE,
};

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

/* FieldObjAi flag of a hidden Blooper: its appearing animation runs */
#define HIDDEN_BLOOPER_APPEARING(ai) ((ai)->bit4)

/* FieldObjAi flags of a fish in the sand: the side of the next step of its shaking, and that it still
 * goes up in its leap */
#define BURIED_FISH_SHAKES_RIGHT(ai) ((ai)->bit2)
#define BURIED_FISH_RISING(ai)       ((ai)->bit4)

/* Step length of a hop: the per-frame speed decrease that brings a jump started at `speed` back
   down after rising `height`, for the given gravity term. */
static s32 hop_step_len(s32 height, s32 speed, s32 gravity)
{
    s32 sum = height * 2 + speed;

    return DIV((sum >> 1) - gravity, sum);
}

static void blooper_rise_and_sink(Room *room, Enemy *enemy, EnemySteps *steps);
static void blooper_start_chase(Room *room, Enemy *enemy, EnemySteps *steps);

static void drifter_check_reach(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_wander_unused(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_drop_low_unused(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_start_sink_on_unused(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_sink_unused(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_start_chase_unused(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_chase_unused(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_start_drop_unused(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_drop_unused(Room *room, Enemy *enemy, EnemySteps *steps);

static void drifter_start_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_sink(Room *room, Enemy *enemy, EnemySteps *steps);
static bool drifter_bro_in_reach(Room *room, Enemy *enemy);
static void drifter_start_sink_on(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_sink_on(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_chase(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_start_drop(Room *room, Enemy *enemy, EnemySteps *steps);
static void drifter_drop(Room *room, Enemy *enemy, EnemySteps *steps);

static void hidden_blooper_first_dive(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_first_drop(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_start_home(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_go_home(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_reset(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_wait(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_first_chase(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_chase(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_drop(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_drop_on_way_home(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_start_leave(Room *room, Enemy *enemy, EnemySteps *steps);
static void hidden_blooper_hide(Room *room, Enemy *enemy, EnemySteps *steps);

static void buried_fish_play_state(Room *room, FieldObj *enemy, u8 state);
static void buried_fish_go_home(Room *room, Enemy *enemy, EnemySteps *steps);
static void buried_fish_leap_upright(Room *room, Enemy *enemy, EnemySteps *steps);
static bool buried_fish_bro_in_reach(Room *room, Enemy *enemy);
static void buried_fish_set_state(Room *room, FieldObj *enemy, u8 state);

/* ==========================================================================
 * Blooper: rising, sinking and chasing the bro
 * ========================================================================== */

/* Swims up: picks a mood, moves to a side near the bro and rises by flyHeight. */
static void blooper_start_rise(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const DiveSensor *sensor = ai->tables[AI_SENSOR];
    u16 speed;
    u16 length;
    u16 rise;

    ai->index = rand_below(4, mt19937_next());
    speed = *(wander->speed + ai->index);
    length = *(wander->length + rand_below(2, mt19937_next()));
    rise = sensor->flyHeight;
    enemy_wander_to(room, enemy, room->target_bro(), length, speed, wander->stepChance[0],
                    wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

    enemy_start_timed_move_z(enemy, enemy->posZ + rise * ONE_PIXEL, enemy->moveTime, 0);
    enemy->set_dir_anim(0, 2);
    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = DIR8_UP;
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);

    ai->ready = 0;
    steps->now = blooper_rise_and_sink;
}

/* Rises, then sinks to dropHeight. After that it either rises again or goes for the bro. */
static void blooper_rise_and_sink(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    const DiveSensor *sensor = enemy->ai.tables[AI_SENSOR];

    /* first it finishes its move, then it is set to sink to the drop height */
    if (!enemy->ai.ready)
    {
        if (enemy->sprite->frame > 1)
            enemy->state = OBJ_STATE_STILL;

        if (!enemy_move_step_xyz(enemy))
        {
            enemy->moveDestZ = sensor->dropHeight * ONE_PIXEL;
            enemy->moveStepZ = *(wander->wait + enemy->ai.index);
            enemy->state = OBJ_STATE_PLAY;
            enemy->dir = DIR8_UP;
            enemy->ai.ready = 1;
        }
    }
    else
    {
        if (enemy->sprite->animDone)
            enemy->state = OBJ_STATE_STILL;

        /* it sinks by its step each frame */
        enemy->zOffset -= enemy->moveStepZ;

        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;

            /* at the bottom it picks at random: rise again, or chase the bro */
            if (rand_below(100, mt19937_next()) & 1)
                steps->now = blooper_start_rise;
            else
                steps->now = blooper_start_chase;
        }
    }
}

/* Swims hopLength pixels toward the bro and to flyHeight above them. It goes on with blooper_start_rise, not
 * with blooper_chase, so that the next frame replaces this move: the Blooper never really goes for a bro. */
static void blooper_start_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const BlooperParams *params = ai->tables[AI_PARAMS];
    const DiveSensor *sensor = ai->tables[AI_SENSOR];
    u32 speed;
    u32 hopLength;

    /* a random kind of hop is picked from four: its speed and length */
    ai->index = rand_below(4, mt19937_next());
    speed = *(params->hopSpeed + ai->index);
    hopLength = *(params->hopLength + ai->index);
    u16 rise = sensor->flyHeight;

    /* the hop goes toward the bro it is after */
    FieldObj *bro = room->target_bro();
    s32 dx = bro->posX - enemy->posX;
    s32 dy = bro->posY - enemy->posY;
    dx = DIV(dx, 16);
    dy = DIV(dy, 16);
    s32 distance = gSqrt(dx * dx + dy * dy) * 16;
    dx = DIV(dx, distance) * hopLength;
    dy = DIV(dy, distance) * hopLength;
    s32 z = bro->posZ + rise * ONE_PIXEL - (enemy->posZ + enemy->zOffset);

    bro = room->target_bro();
    enemy_start_move_xyz(enemy, dx, dy, z, speed, MOVE_RELATIVE);
    enemy->set_dir_anim(0, 2);
    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = DIR8_UP;
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);

    /* the hop is on: when it is done, it rises again */
    ai->ready = 0;
    steps->now = blooper_start_rise;
}

void blooper_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = blooper_start_rise;
}

/* Unused: as blooper_rise_and_sink, sinking with fallSpeed; then it rises again. */
void blooper_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const BlooperParams *params = enemy->ai.tables[AI_PARAMS];
    const DiveSensor *sensor = enemy->ai.tables[AI_SENSOR];

    if (!enemy->ai.ready)
    {
        if (enemy->sprite->frame > 1)
            enemy->state = OBJ_STATE_STILL;

        /* when the move is done, it starts to sink to the drop height */
        if (!enemy_move_step_xyz(enemy))
        {
            enemy->moveDestZ = sensor->dropHeight * ONE_PIXEL;
            enemy->moveStepZ = *(params->fallSpeed + enemy->ai.index);
            enemy->state = OBJ_STATE_PLAY;
            enemy->dir = DIR8_UP;
            enemy->ai.ready = 1;
        }
    }
    else
    {
        if (enemy->sprite->animDone)
            enemy->state = OBJ_STATE_STILL;

        enemy->zOffset -= enemy->moveStepZ;

        /* at the drop height it rises again */
        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;
            steps->now = blooper_start_rise;
        }
    }
}

/* ==========================================================================
 * Drifter: unused moves that chase any bro in the air
 * ========================================================================== */

/* As drifter_run without a zone for the chase: any bro in the air is chased. */
void drifter_run_unused(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    u8 broIndex;

    enemy->sprite->animSpeed = ai->chasesBro ? 64 : 32;
    drifter_check_reach(room, enemy, &ai->steps);

    if (((!ai->movesInZ && !ai->chasesBro && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        room->find_able_bro(&broIndex))
    {
        ai->chasesBro = 1;
    }

    if (room->front->zOffset == 0 && room->back->zOffset == 0)
        ai->chasesBro = 0;

    ai->steps.now(room, enemy, &ai->steps);
}

/* Sets ai.broInReach while the active bro is in the enemy's home, grown by 32 pixels to each side. */
static void drifter_check_reach(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 *home;
    s16 box[BOX_SIZE];
    u8 broIndex;

    home = enemy->ai.tables[AI_SENSOR];

    if (!room->find_able_bro(&broIndex))
    {
        enemy->ai.broInReach = 0;
    }
    else
    {
        FieldObj *bro = *(room->entries + broIndex);

        box[BOX_LEFT] = *home * 16 - 32;
        home++;
        box[BOX_TOP] = *home * 16 - 32;
        home++;
        box[BOX_RIGHT] = *home * 16 + 32;
        box[BOX_BOTTOM] = home[1] * 16 + 32;

        if (!obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            enemy->ai.broInReach = 0;
        else
            enemy->ai.broInReach = 1;
    }
}

/* As drifter_start_sink, but the sinking ends near the ground or a bro (drifter_drop_low_unused). */
static void drifter_start_sink_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;

    /* Both really are volatile: the ROM keeps them on the stack and reads each one back. */
    volatile s8 percent = 3;
    volatile s8 roll = rand_below(100, mt19937_next());
    if (-percent + roll < 0)
        enemy->moveDestZ = 24 * ONE_PIXEL;
    else
        enemy->moveDestZ = enemy->posZ + enemy->zOffset - 36 * ONE_PIXEL;

    enemy->moveStepZ = ONE_PIXEL;
    enemy->state = OBJ_STATE_TURN_PLAY;
    ai->ready = 0;
    ai->busy = 1;
    steps->now = drifter_drop_low_unused;
}

static void drifter_start_wander_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_wander_straight(enemy, 64, DRIFTER_WANDER_SPEED);
    enemy_start_timed_move_z(enemy, DRIFTER_HEIGHT, 0, MOVE_RELATIVE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander_unused;
}

static void drifter_wander_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
        enemy->state = OBJ_STATE_TURN_STILL;

    enemy_move_step_4(enemy);
    if (!enemy_move_step_z_2(enemy))
        steps->now = drifter_start_sink_unused;
}

static void drifter_drop_low_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    if (enemy->sprite->animDone)
        enemy->state = OBJ_STATE_STILL;

    enemy->zOffset -= enemy->moveStepZ;

    if (enemy->tileContact != 0)
    {
        if (enemy->ai.broInReach && (enemy->ai.chasesBro && room->find_able_bro(&broIndex)))
            steps->now = drifter_start_chase_unused;
        else
            steps->now = drifter_start_wander_unused;
    }
    else if (enemy->posZ + enemy->zOffset <= enemy->moveDestZ)
    {
        steps->now = drifter_start_sink_on_unused;
    }
}

static void drifter_start_sink_on_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_sink_unused;
}

/* Goes for the bro in reach, if its kind does so, or on its way */
static void drifter_go_on_unused(Enemy *enemy, EnemySteps *steps)
{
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

/* Sinks until it touches something or is 45 pixels above the bro, then swims to a bro in reach that is
 * chased, else somewhere. */
static void drifter_sink_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 broIndex;
    FieldObj *bro;

    enemy->zOffset -= enemy->moveStepZ;

    if (enemy->tileContact != 0)
    {
        if (enemy->ai.broInReach)
        {
            /* it chases a bro only if it is set to chase */
            if (enemy->ai.chasesBro && room->find_able_bro(&broIndex))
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

    /* without a bro it forgets the one in reach */
    if (!room->find_able_bro(&broIndex))
    {
        enemy->ai.broInReach = 0;
        return;
    }

    bro = *(room->entries + broIndex);
    if (enemy->posZ + enemy->zOffset > bro->posZ + bro->zOffset + 45 * ONE_PIXEL)
        return;

    drifter_go_on_unused(enemy, steps);
}

/* Swims 160 pixels toward the bro in 40 frames, and rises by their height plus 32 pixels (meant was
 * probably: to 32 pixels above them). With no active bro it wanders. */
static void drifter_start_chase_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 broIndex;

    if (!room->find_able_bro(&broIndex))
    {
        drifter_start_wander_unused(room, enemy, steps);
    }
    else
    {
        FieldObj *bro = *(room->entries + broIndex);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;
        s32 distance = gSqrt(dx * dx + dy * dy + DRIFTER_HEIGHT * DRIFTER_HEIGHT) / 256;
        s32 targetZ;

        dx = dx / distance * 160;
        dy = dy / distance * 160;
        targetZ = bro->posZ + bro->zOffset + 2 * ONE_CELL;
        enemy_start_timed_move(enemy, dx, dy, 40, MOVE_RELATIVE);
        enemy_start_timed_move_z(enemy, targetZ, 40, MOVE_RELATIVE);

        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->ai.ready = 0;
        enemy->ai.busy = 1;
        enemy->ai.movesInZ = 1;
        steps->now = drifter_chase_unused;
    }
}

static void drifter_chase_unused(Room *room, Enemy *enemy, EnemySteps *steps)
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

static void drifter_start_drop_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = room->front->posZ + room->front->zOffset;
    enemy->moveStepZ = Q8(3.0);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_drop_unused;
}

/* Drops until it reaches its height or a tile; then it goes for a bro in reach, if its kind does so, or
 * on its way. */
static void drifter_drop_unused(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->animDone)
        enemy->state = OBJ_STATE_STILL;

    enemy->zOffset -= enemy->moveStepZ;
    if (enemy->tileContact == 0 && enemy->posZ + enemy->zOffset > enemy->moveDestZ)
        return;

    drifter_go_on_unused(enemy, steps);
}

/* ==========================================================================
 * Drifter: sinking and diving at a bro
 * ========================================================================== */

/* Unused behavior 35, a sibling of the Blooper: runs the current step. It chases a bro who jumps in its
 * zone (ai.chasesBro) until both bros are on the ground. */
static void drifter_run(Room *room, Enemy *enemy)
{
    FieldObjAi *ai;
    s16 *reach;
    s16 box[BOX_SIZE];
    u8 broIndex;

    ai = &enemy->ai;
    reach = ai->tables[AI_SENSOR] + 8; /* DiveSensor.reach */
    enemy->sprite->animSpeed = ai->chasesBro ? 64 : 32;
    drifter_check_reach(room, enemy, &ai->steps);

    if (((!ai->movesInZ && !ai->chasesBro && room->entries[0]->action == BRO_SWIM) ||
         room->entries[1]->action == BRO_SWIM) &&
        room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);
        s16 x = enemy->posX / ONE_PIXEL;
        s16 y = enemy->posY / ONE_PIXEL;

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

void drifter_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->sprite->frame = 0;
    enemy->sprite->animSpeed = 32;
    enemy->ai.state = drifter_run;
    enemy->ai.steps.now = drifter_start_wander;
}

static void drifter_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_wander_straight(enemy, 64, DRIFTER_WANDER_SPEED);
    enemy_start_timed_move_z(enemy, DRIFTER_HEIGHT, 0, MOVE_RELATIVE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander;
}

/* Sinks 36 pixels at 1 pixel a frame, in 3 of 100 cases down to a height of 24 pixels. */
static void drifter_start_sink(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;

    /* Both really are volatile: the ROM keeps them on the stack and reads each one back. */
    volatile s8 percent = 3;
    volatile s8 roll = rand_below(100, mt19937_next());
    if (-percent + roll < 0)
        enemy->moveDestZ = 24 * ONE_PIXEL;
    else
        enemy->moveDestZ = enemy->posZ + enemy->zOffset - 36 * ONE_PIXEL;

    enemy->moveStepZ = ONE_PIXEL;
    enemy->state = OBJ_STATE_TURN_PLAY;
    ai->ready = 0;
    ai->busy = 1;
    steps->now = drifter_sink;
}

/* It dives 160 pixels far toward the bro, to a place above them; without one it wanders. */
static void drifter_start_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 broIndex;

    if (!room->find_able_bro(&broIndex))
    {
        drifter_start_wander(room, enemy, steps);
    }
    else
    {
        FieldObj *bro = *(room->entries + broIndex);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;
        s32 distance = gSqrt(dx * dx + dy * dy + DRIFTER_HEIGHT * DRIFTER_HEIGHT) / 256;
        s32 targetZ;

        dx = dx / distance * 160;
        dy = dy / distance * 160;
        targetZ = bro->posZ + bro->zOffset + 2 * ONE_CELL;
        enemy_start_timed_move(enemy, dx, dy, 40, MOVE_RELATIVE);
        enemy_start_timed_move_z(enemy, targetZ, 40, MOVE_RELATIVE);

        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->ai.ready = 0;
        enemy->ai.busy = 1;
        enemy->ai.movesInZ = 1;
        steps->now = drifter_chase;
    }
}

static void drifter_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->frame == 2 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
        enemy->state = OBJ_STATE_TURN_STILL;

    enemy_move_step_4(enemy);
    if (!enemy_move_step_z_2(enemy))
        steps->now = drifter_start_sink;
}

static void drifter_sink(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];

    if (enemy->sprite->animDone)
        enemy->state = OBJ_STATE_STILL;

    enemy->zOffset -= enemy->moveStepZ;

    if (enemy->tileContact != 0)
    {
        if (drifter_bro_in_reach(room, enemy))
            steps->now = drifter_start_chase;
        else
            steps->now = drifter_start_wander;
    }
    else if (enemy->posZ + enemy->zOffset <= enemy->moveDestZ)
    {
        steps->now = drifter_start_sink_on;
    }
}

/* Whether the bro is in the box around the drifter in which it goes for them */
static bool drifter_bro_in_reach(Room *room, Enemy *enemy)
{
    const DiveSensor *sensor;
    s16 box[BOX_SIZE];
    u8 slot;
    FieldObj *member;
    s16 x;

    sensor = enemy->ai.tables[AI_SENSOR];
    if (!enemy->ai.broInReach)
        return false;
    if (!room->find_able_bro(&slot))
        return false;
    if (!enemy->ai.chasesBro)
        return false;

    member = *(room->entries + slot);
    x = enemy->posX / ONE_PIXEL;
    s16 y = enemy->posY / ONE_PIXEL;
    box[BOX_LEFT] = x - sensor->reach.left * 16;
    box[BOX_TOP] = y - sensor->reach.top * 16;
    box[BOX_RIGHT] = x + sensor->reach.right * 16;
    box[BOX_BOTTOM] = y + sensor->reach.bottom * 16;
    return obj_is_in_area(box, member, BOX_ANY_HEIGHT, 0) == true;
}

static void drifter_start_sink_on(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_sink_on;
}

/* On to 45 pixels above the bro */
static void drifter_sink_on(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 broIndex;
    FieldObj *bro;

    enemy->zOffset -= enemy->moveStepZ;

    /* it touched something: it chases a bro in reach, else it wanders */
    if (enemy->tileContact != 0)
    {
        if (drifter_bro_in_reach(room, enemy))
            steps->now = drifter_start_chase;
        else
            steps->now = drifter_start_wander;

        return;
    }

    /* no bro can be found: none is in reach */
    if (!room->find_able_bro(&broIndex))
    {
        enemy->ai.broInReach = 0;
        return;
    }

    bro = *(room->entries + broIndex);
    if (enemy->posZ + enemy->zOffset > bro->posZ + bro->zOffset + 45 * ONE_PIXEL)
        return;

    if (drifter_bro_in_reach(room, enemy))
        steps->now = drifter_start_chase;
    else
        steps->now = drifter_start_wander;
}

static void drifter_chase(Room *room, Enemy *enemy, EnemySteps *steps)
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

static void drifter_start_drop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = room->front->posZ + room->front->zOffset;
    enemy->moveStepZ = Q8(3.0);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_drop;
}

/* Drops until it reaches its height or a tile; then it goes for a bro in reach, if its kind does so, or
 * on its way. */
static void drifter_drop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->animDone)
        enemy->state = OBJ_STATE_STILL;

    enemy->zOffset -= enemy->moveStepZ;
    if (enemy->tileContact == 0 && enemy->posZ + enemy->zOffset > enemy->moveDestZ)
        return;

    if (enemy->ai.broInReach)
    {
        if (enemy->ai.chasesBro)
            steps->now = drifter_start_chase;
        else
            steps->now = drifter_start_wander;
    }
    else
    {
        steps->now = drifter_start_wander;
    }
}

/* ==========================================================================
 * Hidden Blooper: appearing, diving and going home
 * ========================================================================== */

static void hidden_blooper_appear(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const DiveParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->set_visible(1);
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    enemy->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->sprite, HIDDEN_BLOOPER_ANIM_APPEAR, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);

    enemy->sprite->animSpeed = params->appearAnimSpeed[enemy->ai.index];
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    HIDDEN_BLOOPER_APPEARING(&enemy->ai) = 1;

    steps->now = hidden_blooper_first_dive;
    steps->next = hidden_blooper_first_chase;
}

/* The dive starts from the home, once it has appeared. */
static void hidden_blooper_first_dive(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const DiveParams *params = ai->tables[AI_PARAMS];
    const DiveSensor *sensor = ai->tables[AI_SENSOR];
    s32 dx, dy;

    /* the dive starts when its appearing animation is over */
    if (HIDDEN_BLOOPER_APPEARING(ai))
    {
        if (enemy->sprite->animDone)
        {
            s32 distance;
            FieldObj *bro = room->target_bro();

            enemy->place(ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, 1, 0);
            dx = bro->posX - enemy->posX;
            dy = bro->posY - enemy->posY;
            distance = DIV(gSqrt(dx * dx + dy * dy), ONE_PIXEL);
            s32 dz = bro->posZ + sensor->flyHeight * ONE_PIXEL - (enemy->posZ + enemy->zOffset);

            /* the dive is a table length in the direction of the bro, at a table speed */
            u8 length = *(params->diveLength + ai->index);
            dx = length * DIV(dx, distance);
            dy = length * DIV(dy, distance);
            enemy_start_move_xyz(enemy, dx, dy, dz, *(params->diveSpeed + ai->index), MOVE_RELATIVE);
            sprite_set_anim(enemy->sprite, HIDDEN_BLOOPER_ANIM_SWIM, 2, NULL, 0);
            sprite_step_anim(enemy->sprite);

            /* from now on it can be hit, and the bros stop at it */
            enemy->sprite->animSpeed = *(params->diveAnimSpeed + ai->index);
            enemy->touchable = 1;
            enemy->stoppedByBros = 1;
            enemy->solidToBros = 1;
            HIDDEN_BLOOPER_APPEARING(ai) = 0;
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

static void hidden_blooper_first_drop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const DiveParams *params = ai->tables[AI_PARAMS];
    const DiveSensor *sensor = ai->tables[AI_SENSOR];
    FieldObj *bro = room->target_bro();
    u16 height;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    height = sensor->dropHeight;
    enemy->moveDestZ = bro->posZ + height * ONE_PIXEL;
    enemy->moveStepZ = *(params->dropSpeed + ai->index);
    enemy->state = OBJ_STATE_TURN_PLAY;
    steps->now = hidden_blooper_drop;
}

/* Below a roof it swims straight to the bro, else a fixed length in their direction. */
static void hidden_blooper_start_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const DiveParams *params = ai->tables[AI_PARAMS];
    const DiveSensor *sensor = ai->tables[AI_SENSOR];
    FieldObj *bro = room->target_bro();
    s32 dx = bro->posX - enemy->posX;
    s32 dy = bro->posY - enemy->posY;
    s32 distance = DIV(gSqrt(dx * dx + dy * dy), ONE_PIXEL);
    s32 dz;
    u8 length;
    u16 speed;
    s32 floor;
    s32 underside;
    s32 top;
    s32 height = sensor->flyHeight * ONE_PIXEL;

    /* the height it aims for is the bro's height plus its fly height */
    dz = bro->posZ + height - (enemy->posZ + enemy->zOffset);
    length = *(params->chaseLength + ai->index);
    dx = DIV(dx, distance) * length;
    dy = DIV(dy, distance) * length;
    speed = *(params->chaseSpeed + ai->index);

    /* under a block without an upper end it swims straight to the bro */
    if (room->map->map_tile_heights(enemy->posX, enemy->posY, &floor, &underside, &top, false, true)->openTop)
        enemy_start_move_xyz(enemy, bro->posX, bro->posY, bro->posZ + height, speed, MOVE_ABSOLUTE);
    else
        enemy_start_move_xyz(enemy, dx, dy, dz, speed, MOVE_RELATIVE);

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(params->chaseAnimSpeed + ai->index);
    steps->now = hidden_blooper_chase;
}

static void hidden_blooper_start_drop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    FieldObjAi *ai = &enemy->ai;
    const DiveParams *params = ai->tables[AI_PARAMS];
    const DiveSensor *sensor = ai->tables[AI_SENSOR];
    FieldObj *bro = room->target_bro();
    u16 height;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    height = sensor->dropHeight;
    enemy->moveDestZ = bro->posZ + height * ONE_PIXEL;
    enemy->moveStepZ = *(params->sinkSpeed + ai->index);
    enemy->state = OBJ_STATE_TURN_PLAY;

    steps->now = hidden_blooper_drop;
    enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);

    if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        steps->next = hidden_blooper_start_chase;
    else
        steps->next = hidden_blooper_start_home;
}

/* A fixed length toward the home, ending two cells above it; higher up it goes up two more cells. */
static void hidden_blooper_start_home(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s32 above = -2 * ONE_CELL;
    FieldObjAi *ai = &enemy->ai;
    const DiveParams *params = ai->tables[AI_PARAMS];
    s32 dx = ai->homeX - enemy->posX;
    s32 dy = ai->homeY - enemy->posY;
    s32 distance = DIV(gSqrt(dx * dx + dy * dy), ONE_PIXEL);
    u8 length = *(params->homeLength + ai->index);
    s32 z;
    s32 homeZ;
    s32 rise;
    u16 speed;

    dx = DIV(dx, distance) * length;
    dy = DIV(dy, distance) * length;

    z = enemy->posZ + enemy->zOffset;
    homeZ = ai->homeZ + ai->homeZOffset;
    if (z > homeZ)
        rise = 2 * ONE_CELL;
    else
        rise = homeZ - (z + above);

    speed = *(params->homeSpeed + ai->index);
    enemy_start_move_xyz(enemy, dx, dy, rise, speed, MOVE_RELATIVE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(params->homeAnimSpeed + ai->index);
    steps->now = hidden_blooper_go_home;
    steps->next = hidden_blooper_drop_on_way_home;
}

/* Over the home (25 pixels to the sides, 19 up and down) it hides when this move is done. */
static void hidden_blooper_go_home(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 homeBox[BOX_SIZE];
    s16 homeX, homeY;
    u8 moving;

    homeX = enemy->ai.homeX / ONE_PIXEL;
    homeY = enemy->ai.homeY / ONE_PIXEL;
    s16 x = DIV(enemy->posX, ONE_PIXEL);
    s16 y = DIV(enemy->posY, ONE_PIXEL);
    u16 halfWidth = DIV(enemy->tileBoxWidth, 2 * ONE_PIXEL);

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
static void hidden_blooper_leave(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const DiveParams *params = enemy->ai.tables[AI_PARAMS];

    if (enemy->ai.timer != 0)
    {
        enemy->zOffset -= enemy->moveStepZ;

        if (enemy->posZ + enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->state = OBJ_STATE_PLAY;
            enemy->sprite->endMode = ANIM_HOLD_LAST;
            sprite_set_anim(enemy->sprite, HIDDEN_BLOOPER_ANIM_LEAVE, -1, NULL, 0);
            sprite_step_anim(enemy->sprite);

            enemy->sprite->animSpeed = *(params->leaveAnimSpeed + enemy->ai.index);
            enemy->touchable = 0;
            enemy->stoppedByBros = 0;
            enemy->solidToBros = 0;
            enemy->ai.timer = 0;
        }
    }
    else if (enemy->sprite->animTime >= 2128)
    {
        enemy->state = OBJ_STATE_STILL;
        steps->now = hidden_blooper_hide;
        steps->next = hidden_blooper_reset;
        hidden_blooper_hide(room, enemy, steps);
    }
}

void hidden_blooper_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 0;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;

    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = hidden_blooper_reset;
    enemy->ai.steps.next = NULL;
}

static void hidden_blooper_reset(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->state = OBJ_STATE_STILL;
    enemy->set_visible(0);
    enemy->place(enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0, 0);
    steps->now = hidden_blooper_wait;
}

/* Hidden at its home until a bro comes near, at most 32 pixels higher or lower */
static void hidden_blooper_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    s16 z;

    if (room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        z = DIV(enemy->posZ + enemy->zOffset, ONE_PIXEL);
        if (obj_is_in_area(box, bro, z + 32, z - 32))
            steps->now = hidden_blooper_appear;
    }
}

static void hidden_blooper_first_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->activeOffscreen = 1;
    steps->now = hidden_blooper_start_chase;
    hidden_blooper_start_chase(room, enemy, steps);
}

static void hidden_blooper_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
        enemy->state = OBJ_STATE_TURN_STILL;
    if (!enemy_move_step_xyz(enemy))
        steps->now = hidden_blooper_start_drop;
}

static void hidden_blooper_drop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->animDone)
        enemy->state = OBJ_STATE_STILL;

    enemy->zOffset -= enemy->moveStepZ;
    if (enemy->tileContact == 0 && enemy->posZ + enemy->zOffset > enemy->moveDestZ)
        return;

    steps->now = steps->next;
}

static void hidden_blooper_drop_on_way_home(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const DiveParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = enemy->posZ + enemy->zOffset - 3 * ONE_CELL;
    enemy->moveStepZ = *(params->leaveSpeed + enemy->ai.index);
    enemy->state = OBJ_STATE_TURN_PLAY;
    steps->now = hidden_blooper_drop;
    steps->next = hidden_blooper_start_home;
}

static void hidden_blooper_start_leave(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const DiveParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = enemy->ai.homeZ + enemy->ai.homeZOffset;
    enemy->moveStepZ = *(params->leaveSpeed + enemy->ai.index);
    enemy->ai.timer = 1;
    steps->now = hidden_blooper_leave;
}

static void hidden_blooper_hide(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const DiveParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->ai.waitTimer = *(params->leaveWait + enemy->ai.index);
    enemy->set_visible(0);
    enemy->activeOffscreen = 0;
    steps->now = enemy_wait;
    steps->afterWait = steps->next;
}

/* ==========================================================================
 * Buried fish: chasing and leaping at Luigi
 * ========================================================================== */

/* Moves at a bro in its home area, at the chase speed. It submerges when a bro in reach is rising. */
void buried_fish_chase_unused(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    u8 broIndex;
    FieldObj *bro;
    u16 speed;
    const SandCheepSensor *sensor;

    /* no bro in its home area: back to wandering */
    if (!room->find_able_bro(&broIndex) || enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
        return;
    }

    sensor = ai->tables[AI_SENSOR];

    /* a bro in reach who is rising: it submerges, if this kind strikes */
    if (sensor->strikes != 0 && buried_fish_bro_in_reach(room, enemy) &&
        (room->front->action == ACTION_RISE || room->back->action == ACTION_RISE))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_SUBMERGE);
        return;
    }

    /* the bro it moves at, and the speed of the chase */
    bro = *(room->entries + broIndex);
    speed = *(((const SandCheepParams *)ai->tables[AI_PARAMS])->chaseSpeed + ai->index);
    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}

/* First its fin sinks into the sand (ai.timer), then it jumps up out of it. */
static void buried_fish_submerge(Room *room, Enemy *enemy, EnemySteps *steps)
{
    Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        if (sprite->frame > 8)
        {
            enemy->solidToBros = false;
            enemy->touchable = false;
            enemy->stoppedByBros = false;
        }

        if (sprite->frame > 13 && sprite->frameTime - sprite->animSpeed <= 0)
        {
            enemy->solidToBros = true;
            enemy->touchable = true;
            enemy->stoppedByBros = true;
            buried_fish_play_state(room, enemy, BURIED_FISH_JUMP_UP);
            enemy->ai.timer = 0;
        }
    }
    else if (sprite->frame > 1 && sprite->frameTime - sprite->animSpeed <= 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_LEAP);
    }
}

/* It flies along with a quarter of the bro's own speed. */
static void buried_fish_leap(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s32 dirZ = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (dirZ != 0)
    {
        s32 length = gSqrt(dirZ * dirZ);
        s32 rise = DIV(dirZ * enemy->moveStepZ, length);

        enemy->zOffset += rise;
    }

    enemy->moveStepZ -= enemy->gravity;

    if (enemy->moveStepZ < 0)
    {
        if (BURIED_FISH_RISING(&enemy->ai))
        {
            buried_fish_play_state(room, enemy, BURIED_FISH_FALL);
            BURIED_FISH_RISING(&enemy->ai) = 0;
        }

        if (enemy->zOffset <= 4 * ONE_PIXEL)
        {
            /* On the ground it digs itself in; on a hidden Luigi it shakes. */
            enemy->zOffset = 0;
            enemy->hasShadow = 0;

            if (enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset))
                buried_fish_set_state(room, enemy, BURIED_FISH_SHAKE);
            else
                buried_fish_set_state(room, enemy, BURIED_FISH_DIG_IN);

            return;
        }
    }

    enemy->posX += enemy->speedX + room->front->speedX / 4;
    enemy->posY += enemy->speedY + room->front->speedY / 4;
}

/* First it slips into the sand (ai.timer); when its fin is out again, it wanders on or swims home. */
static void buried_fish_dig_in(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        /* well down in the sand: it is no longer solid or touchable */
        if (sprite->frame > 2)
        {
            enemy->solidToBros = false;
            enemy->touchable = false;
            enemy->stoppedByBros = false;
        }

        if (sprite->frame > 3 && sprite->frameTime - sprite->animSpeed <= 0)
        {
            buried_fish_play_state(room, enemy, BURIED_FISH_RESURFACE);
            enemy->ai.timer = 0;
        }
    }
    else
    {
        /* out of the sand it is solid and can be hit again */
        if (sprite->frame != 0)
        {
            enemy->solidToBros = true;
            enemy->touchable = true;
            enemy->stoppedByBros = true;
        }

        /* at the end it wanders when it is in its home area, else it goes home */
        if (sprite->frame > 2 && sprite->frameTime - sprite->animSpeed <= 0)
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
static void buried_fish_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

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
        enemy_wander_straight(enemy, *(wander->length + rand_below(2, mt19937_next())),
                              *(wander->speed + rand_below(4, mt19937_next())));
}

/* Straight at the bro, jumping at them when they are in reach; it gives up outside its home and stops before
 * buried Luigi. */
static void buried_fish_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    FieldObjAi *ai = &enemy->ai;
    FieldObj *bro;
    u16 speed;

    /* no able bro: it wanders in its home, or goes back to it */
    if (!room->find_able_bro(&broIndex))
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
        /* the home area: outside it, the fish goes home */
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

        if (!obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            buried_fish_set_state(room, enemy, BURIED_FISH_GO_HOME);
            return;
        }
    }

    /* a bro in reach: it submerges, unless the pair is underground */
    if (room->pairMove != PAIR_MOVE_UNDERGROUND &&
        ((const SandCheepSensor *)ai->tables[AI_SENSOR])->strikes != 0 &&
        buried_fish_bro_in_reach(room, enemy))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_SUBMERGE);
        return;
    }

    /* the chase: heading to the bro, then one step */
    bro = *(room->entries + broIndex);
    speed = *(((const SandCheepParams *)ai->tables[AI_PARAMS])->chaseSpeed + ai->index);
    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);

    /* the next step would put it on buried Luigi: it wanders instead */
    if (enemy_on_buried_luigi(room, enemy, enemy->posX + enemy->speedX, enemy->posY + enemy->speedY,
                              enemy->posZ + enemy->zOffset))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    }
    else
    {
        enemy_move_step_5(enemy);
    }
}

/* On top of buried Luigi it shakes for two seconds at least and until he is gone. */
static void buried_fish_shake(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;

    if (++enemy->moveTime > 3)
    {
        if (BURIED_FISH_SHAKES_RIGHT(ai))
            enemy->posX += 4 * ONE_PIXEL;
        else
            enemy->posX -= 4 * ONE_PIXEL;

        enemy->speedX = enemy->posX - enemy->prev.posX;
        enemy->moveTime = 0;
        if (ai->timer < U16_MAX)
            ai->timer++;

        BURIED_FISH_SHAKES_RIGHT(ai) = !BURIED_FISH_SHAKES_RIGHT(ai);
    }

    if (ai->timer >= 30 &&
        !enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset))
        buried_fish_set_state(room, enemy, BURIED_FISH_HOP_OFF);
}

/* A hop of ten pixels off Luigi (ai.timer: it has started) */
static void buried_fish_hop_off(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s32 rise;

    /* first the hop is set up: 10 pixels up from where it stands */
    if (enemy->ai.timer == 0)
    {
        enemy->moveDestZ = enemy->posZ + 10 * ONE_PIXEL;
        enemy->moveStartZ = enemy->posZ + enemy->zOffset;
        enemy->ai.moveLength = enemy->moveDestZ - enemy->moveStartZ;
        enemy->moveStepZ = Q8(2.0);
        enemy->moveSpeed = Q8(2.0);
        enemy->gravity = -hop_step_len(enemy->ai.moveLength, 0x200, 0x200 * 0x200);

        if (enemy->gravity == 0)
            enemy->gravity = 1;

        enemy->ai.timer = 1;
        return;
    }

    if (enemy->ai.timer != 1)
        return;

    /* each frame moves it toward the height it hops to */
    rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);
    if (rise != 0)
    {
        s32 length = gSqrt(rise * rise);

        enemy->zOffset += DIV(rise * enemy->moveStepZ, length);
    }

    enemy->moveStepZ -= enemy->gravity;

    /* it is back near the ground and falling: it lands */
    if (enemy->moveStepZ < 0 && enemy->zOffset <= 4 * ONE_PIXEL)
    {
        enemy->zOffset = 0;
        enemy->hasShadow = 0;

        if (enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset))
            buried_fish_set_state(room, enemy, BURIED_FISH_SHAKE);
        else
            buried_fish_set_state(room, enemy, BURIED_FISH_DIG_IN);
    }
}

/* ==========================================================================
 * Buried fish: the state changes, pictures and timers
 * ========================================================================== */

/* The step function for the state and what the move needs that it starts */
static void buried_fish_set_handler(Room *room, FieldObj *enemy, u8 state)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;
    u32 roll;
    FieldObj *bro;

    /* wandering: a random move is started, with a random speed */
    if (state == BURIED_FISH_WANDER)
    {
        enemy->stopsBuried = 1;
        enemy->ai.waitTimer = 80;
        speed = *(wander->speed + rand_below(4, mt19937_next()));
        enemy_wander_straight(enemy, *(wander->length + rand_below(2, mt19937_next())), speed);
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
        speed = 0x580;
        enemy_start_move(enemy, room->front->posX, room->front->posY, speed, MOVE_ABSOLUTE);
        bro = room->front;
        enemy->speedX = bro->posX + bro->speedX * 6 - enemy->posX;
        enemy->speedY = bro->posY + bro->speedY * 6 - enemy->posY;
        enemy_distance_xy(enemy, bro);
        enemy->speedX = DIV(enemy->speedX, 32);
        enemy->speedY = DIV(enemy->speedY, 32);

        enemy->moveDestZ = enemy->posZ + enemy->zOffset + 40 * ONE_PIXEL;
        enemy->moveStartZ = enemy->posZ + enemy->zOffset;
        enemy->ai.moveLength = DIV(enemy->moveDestZ - enemy->moveStartZ, 1);
        enemy->moveStepZ = speed;
        enemy->moveSpeed = speed;
        enemy->gravity = -hop_step_len(enemy->ai.moveLength, speed, 0x580 * 0x580);

        if (enemy->gravity == 0)
            enemy->gravity = 1;

        enemy->hasShadow = 1;
        buried_fish_play_state(room, enemy, BURIED_FISH_LEAP);

        /* four leaps in five go forward, one goes straight up */
        roll = rand_below(100, mt19937_next());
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
        speed = *(wander->speed + rand_below(4, mt19937_next()));
        enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, MOVE_ABSOLUTE);
        enemy->ai.steps.now = buried_fish_go_home;
    }
    else if (state == BURIED_FISH_WAIT)
    {
        enemy->ai.waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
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
static void buried_fish_play_state(Room *room, FieldObj *enemy, u8 state)
{
    FieldObjAi *ai = &enemy->ai;

    /* wandering: a random animation speed, and the picture turns */
    if (state == BURIED_FISH_WANDER)
    {
        FieldObjWander *wander = &ai->params.wander;

        enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
        enemy->sprite->endMode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        FieldObj *bro;

        enemy->sprite->animSpeed = 48;
        enemy->sprite->endMode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;

        /* chasing: the picture turns to face the front bro */
        bro = room->front;
        enemy->set_dir_anim(
            (((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                 ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                 : -1) /
                2,
            0);
    }
    else if (state == BURIED_FISH_SUBMERGE)
    {
        enemy->sprite->animSpeed = 49;
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_FIN_SINKS, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_JUMP_UP)
    {
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;

        /* jumping out: the picture faces the way it goes */
        if (enemy->moveDestX >= enemy->posX)
            enemy->sprite->flipX = 0;
        else
            enemy->sprite->flipX = 1;

        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_JUMP_OUT, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_LEAP)
    {
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_STILL;
        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_FLY_UP, 0, NULL, 0);

        if (enemy->moveDestX >= enemy->posX)
            enemy->sprite->flipX = 0;
        else
            enemy->sprite->flipX = 1;

        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_5)

    { /* no picture of its own */
    }
    else if (state == BURIED_FISH_FALL)
    {
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_STILL;
        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_FALL, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_DIG_IN, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_RESURFACE)
    {
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_FIN_RISES, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
        /* going home: the picture turns toward home */
        enemy->heading = ((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                             ? (vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 16) >> 8
                             : NO_HEADING;
        enemy->sprite->endMode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;

        enemy->set_dir_anim(
            (((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                 ? ((vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 0x1000) >> 13) & 7
                 : -1) /
                2,
            0);
    }
    else if (state == BURIED_FISH_WAIT)
    {
        /* waiting: the picture shows the way it last moved */
        enemy->sprite->endMode = ANIM_LOOP;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite,
                        (enemy->speedX | enemy->speedY) != 0
                            ? ((vector_angle(enemy->speedX, enemy->speedY) + 0x1000) >> 13) & 7
                            : -1,
                        -1, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
    }
    else if (state == BURIED_FISH_SHAKE)
    {
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        /* hopping off: the fly-up picture */
        enemy->sprite->animSpeed = 17;
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, SAND_CHEEP_ANIM_FLY_UP, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
}

/* Sets the wait or the timer that a state needs when it starts. Most states have none. */
static void buried_fish_set_timers(Room *room, FieldObj *enemy, u8 state)
{
    if (state == BURIED_FISH_WANDER)
    {
        /* a pause of 80 frames */
        enemy->ai.waitTimer = 80;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        /* a wait of 65 frames */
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
        BURIED_FISH_RISING(&enemy->ai) = 1;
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
        /* hopping off: the timer is cleared */
        enemy->ai.timer = 0;
    }
}

void buried_fish_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->allowsActions = 0;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;

    buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    enemy->ai.state = enemy_run;
    enemy->ai.index = rand_below(4, mt19937_next());
}

static void buried_fish_go_home(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
}

/* One jump in five goes straight up; it lands shaking. */
static void buried_fish_leap_upright(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s32 rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (rise != 0)
    {
        s32 length = gSqrt(rise * rise);

        enemy->zOffset += DIV(rise * enemy->moveStepZ, length);
    }

    enemy->moveStepZ -= enemy->gravity;

    if (enemy->moveStepZ < 0 && enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        buried_fish_set_state(room, enemy, BURIED_FISH_SHAKE);
    }
}

/* Whether the bro in front is close enough to jump at */
static bool buried_fish_bro_in_reach(Room *room, Enemy *enemy)
{
    s16 box[BOX_SIZE];

    enemy_load_box_mirrored(box, enemy, BOX_IN_SENSOR | BOX_S8, SAND_CHEEP_STRIKE_REACH);
    return obj_reaches(box, enemy, room->front, 48, 48) != 0;
}

static void buried_fish_set_state(Room *room, FieldObj *enemy, u8 state)
{
    buried_fish_set_timers(room, enemy, state);
    buried_fish_set_handler(room, enemy, state);
    buried_fish_play_state(room, enemy, state);
}
