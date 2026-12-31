/* The Fighter Fly and the Super Fly on the map. */

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/flies.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"

static void fighter_fly_enter_wander(struct Room *room, struct Enemy *enemy);
static void fly_start_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void super_fly_enter_wander(struct Room *room, struct Enemy *enemy);
static void super_fly_enter_chase(struct Room *room, struct Enemy *enemy);
static void super_fly_start_chase_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);

/* Hops until both the move and the jump are over, then waits one of the four times and goes on with
 * steps->next. A bro is only noticed while it waits (ai.ready). */
static void fly_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    s32 done = 0;

    if (enemy_check_move(room, enemy) == true)
        enemy_walk_step(enemy);
    else
    {
        bool over = false;
        if (enemy->jumpFrame + 1 == 0)
            over = true;
        done = over;
    }

    if (enemy->jumpRuns)
        enemy_jump_step(enemy);
    else
    {
        bool over = false;
        if (enemy->jumpFrame + 1 == 0)
            over = true;
        done = over;
    }

    if (done != 0)
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;

        if (enemy->ai.waitTimer != 0)
        {
            enemy->state = OBJ_STATE_STILL;
            steps->now = enemy_wait;
            enemy->ai.steps.afterWait = steps->next;
        }
        else
        {
            steps->now = steps->next;
        }
    }
}

/* Wanders in hops. Goes for the bro once the active one is in its reach. */
static void super_fly_wander(struct Room *room, struct Enemy *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.ready)
    {
        struct FieldObjWander *wander = &enemy->ai.params.wander;

        if (room->find_able_bro(&broIndex))
        {
            struct FieldObj *bro = *(room->entries + broIndex);

            box[BOX_LEFT] = wander->areaLeft;
            box[BOX_RIGHT] = wander->areaRight;
            box[BOX_BOTTOM] = wander->areaBottom;
            box[BOX_TOP] = wander->areaTop;
            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
                enemy->ai.state = super_fly_enter_chase;
        }
    }
}

/* Hops after the active bro until they have left its reach. */
static void super_fly_chase(struct Room *room, struct Enemy *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->ai.ready && room->find_able_bro(&broIndex))
    {
        s16 *edge = enemy->ai.tables[AI_SENSOR];
        struct FieldObj *bro = *(room->entries + broIndex);

        box[BOX_LEFT] = *edge * 16 + 8;
        edge++;
        box[BOX_TOP] = *edge * 16 + 8;
        edge++;
        box[BOX_RIGHT] = *edge * 16 + 8;
        box[BOX_BOTTOM] = edge[1] * 16 + 8;

        if (!obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            enemy->ai.state = super_fly_enter_wander;
    }
}

/* Behaviour 10: a Fighter Fly. It hops around and never looks for a bro. */
void fighter_fly_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->ai.params.wander.edgeMargin = 1;

    enemy->moveStopsAtObjs = 1;
    fighter_fly_enter_wander(room, enemy);
}

static void fighter_fly_enter_wander(struct Room *room, struct Enemy *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = fly_start_hop;
    enemy->ai.steps.next = fly_start_hop;
    enemy->ai.state(room, enemy);
}

/* Starts a hop, more often towards the bro (enemy_pick_dir_to_bro). */
static void fly_start_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy_pick_wander_move(enemy, enemy_pick_dir_to_bro(room, enemy));
    enemy_start_walk(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_try_start_jump(enemy);
    enemy_walk_step(enemy);
    enemy_jump_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = fly_hop;
}

/* Behaviour 11: a Super Fly. */
void super_fly_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;

    enemy->moveStopsAtObjs = 1;
    super_fly_enter_wander(room, enemy);
}

static void super_fly_enter_wander(struct Room *room, struct Enemy *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = super_fly_wander;
    enemy->ai.steps.now = fly_start_hop;
    enemy->ai.steps.next = fly_start_hop;
    enemy->ai.state(room, enemy);
}

static void super_fly_enter_chase(struct Room *room, struct Enemy *enemy)
{
    enemy_load_wander(enemy, 21);
    enemy_load_area_bytes(enemy, 40);
    enemy->ai.state = super_fly_chase;
    enemy->ai.steps.now = super_fly_start_chase_hop;
    enemy->ai.steps.next = super_fly_start_chase_hop;
    enemy->ai.state(room, enemy);
}

static void super_fly_start_chase_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy_pick_move_around(enemy, room->entry_or_bro(ROOM_ACTIVE_BRO));
    enemy_start_walk(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_try_start_jump(enemy);
    enemy_walk_step(enemy);
    enemy_jump_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = fly_hop;
}
