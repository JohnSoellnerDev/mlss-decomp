/* The simple behaviours of enemies on the map (enemy_mode_*): wandering, hopping, circling, following a path,
 * spawning others, with their moves and their parameters from the ROM. */

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"

/* 0 to 3: walks or waits, one for each side */
#define BEANIE_ANIM_LIE 4

#define SPAWNER_ANIM_OPEN 4

/* Further than it can come before it is level with the bro */
#define WALK_ENDLESS 0xFFFFF

#define WALK_ENDLESS_BACK 0x80000000

/* ==========================================================================
 * Spawners and the path of an enemy
 * ========================================================================== */

/* Brings the hidden enemy `spawned` out on top of the spawner; 0 if it is in use already. */
static u32 spawner_show_at(Enemy *spawned, FieldObj *spawner)
{
    if (spawned->active || spawned->afterBattle != 0)
        return 0;

    spawned->set_visible(1);
    spawned->set_active(1);
    spawned->place(spawner->posX, spawner->posY + ONE_PIXEL, spawner->posZ + spawner->zOffset + ONE_CELL, 1,
                   0);
    return 1;
}

/* The fastest an accelerating move gets, to the right or down (not checked for the other two sides) */
#define ACCEL_MOVE_MAX_SPEED (6 * ONE_PIXEL)

/* Flags at the start of a hit box record */
#define HIT_BOX_IN_TILES 1

#define HIT_BOX_RELATIVE 2 /* to the object's position */

static void enemy_path_start_move(Room *room, Enemy *enemy, EnemySteps *steps);
static void enemy_path_move(Room *room, Enemy *enemy, EnemySteps *steps);
static void laser_snifit_align(Room *room, Enemy *enemy, EnemySteps *steps);

static void enemy_pick_path_point(FieldObj *enemy);
static void enemy_pick_turn_move(FieldObj *enemy);
static void enemy_start_move_forward(FieldObj *enemy);
static void enemy_try_start_hop(FieldObj *enemy);
static void enemy_hop_step(FieldObj *enemy);
static void enemy_circle_step(FieldObj *enemy);

static void beanie_get_up(Room *room, Enemy *enemy, EnemySteps *steps);
static void enemy_spawner_open(Room *room, Enemy *enemy);
static void enemy_pick_speed(FieldObj *enemy);
static void enemy_load_area(FieldObj *enemy, s16 index);
static void enemy_load_path(FieldObj *enemy, s16 index);
static u32 hop_height(u32 frames, s32 dist, u32 height, u32 speed);

/* Sends the enemy to the next point of its path with one of its four speeds; with every move it changes the
 * way round the path. At the path's end it wraps, bounces or stops, as path.mode says. */
static void enemy_path_start_move_reversing(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjAiParams *params = &ai->params;
    u16 pick;
    u32 seed;

    /* one of the four speeds is picked at random */
    enemy->sprite->animSpeed = enemy->animSpeed =
        params->wander.animSpeed[pick = rand_below(4, mt19937_next())];
    enemy->moveSpeed = params->wander.speed[pick];
    ai->index = pick;

    /* every move flips the direction along the path */
    params->path.backward ^= 1;

    /* forward to the next point (random paths may also go back) */
    if ((params->path.backward == 0 && params->path.random == 0) ||
        (params->path.random && (seed = mt19937_next(), rand_below(10000, seed) < 5000)))
    {
        /* the end of the path: the mode says what comes next */
        if (++params->path.next == params->path.count)
        {
            switch (params->path.mode)
            {
            case PATH_WRAPS:
                params->path.next = 0;
                break;

            case PATH_TURNS:
                params->path.backward = 1;
                params->path.next -= 2;
                break;

            case PATH_ENDS:
                params->path.next = params->path.count - 1;
                break;
            }
        }
    }
    else if (--params->path.next < 0)
    {
        switch (params->path.mode)
        {
        case PATH_WRAPS:
            params->path.next = params->path.count - 1;
            break;

        case PATH_TURNS:
            params->path.backward = 0;
            params->path.next += 2;
            break;

        case PATH_ENDS:
            params->path.next = 0;
            params->path.random = 0;
            break;
        }
    }

    /* the point that the move goes to */
    params->path.cur = params->path.next;
    ai->vecX = params->path.x[params->path.cur];
    ai->vecY = params->path.y[params->path.cur];
    ai->floorHeight = (enemy->posZ + enemy->zOffset) / ONE_PIXEL;

    /* the straight move to the point starts, and its first frame runs */
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, ai->vecX * ONE_PIXEL, ai->vecY * ONE_PIXEL);
    enemy_straight_move_step(enemy);
    steps->now = enemy_path_move;
}

/* ==========================================================================
 * Unused behaviours 0 to 7: wander, path, hop, circle
 * ========================================================================== */

/* Wandering in hops. Once the move is over the enemy waits one of its four times and goes on with
 * steps->next; with no wait it goes on at once. */
static void enemy_wander_hop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 done = 0;

    if (enemy_check_move(room, enemy) == true)
        enemy_walk_step(enemy);
    else
        done = enemy->ai.hopHeight == 0;

    if (enemy->jumpRuns)
        enemy_hop_step(enemy);
    else
        done |= enemy->ai.hopHeight;

    if (done != 0)
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];

        if (enemy->ai.waitTimer != 0)
        {
            enemy->set_state(enemy->ai.params.wander.waitState);
            steps->now = enemy_wait;
        }
        else
        {
            steps->now = steps->next;
        }
    }
}

/* Behaviour 0, unused: wanders. */
void enemy_mode_wander(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_random_move;
    enemy->ai.steps.next = enemy_start_random_move;
    enemy->ai.state(room, enemy);
}

/* Behaviour 1, unused: walks along a path. */
void enemy_mode_path(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move;
    enemy->ai.steps.next = enemy_path_start_move;
    enemy->ai.state(room, enemy);
}

/* Behaviour 2, unused: walks along a path and turns round with every move. */
void enemy_mode_path_reversing(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move_reversing;
    enemy->ai.steps.next = enemy_path_start_move_reversing;
    enemy->ai.state(room, enemy);
}

/* Behaviour 3, unused: wanders in hops. */
void enemy_mode_wander_hop(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_wander_hop;
    enemy->ai.steps.next = enemy_start_wander_hop;
    enemy->ai.steps.afterWait = enemy_end_wait;
    enemy->ai.state(room, enemy);
}

/* Behaviour 4, unused: hops and turns by 90 degrees after each hop. */
void enemy_mode_turn_hop(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_run_hopping;
    enemy->ai.steps.now = enemy_start_turn_hop;
    enemy->ai.steps.next = enemy_start_turn_hop;
    enemy->ai.steps.afterWait = enemy_start_turn_hop;
    enemy->ai.state(room, enemy);
}

/* Behaviour 5, unused: circles round a point. */
void enemy_mode_circle(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_circle;
    enemy->ai.state(room, enemy);
}

/* Behaviour 6, unused: wanders around a room entry. */
void enemy_mode_wander_around(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_move_around;
    enemy->ai.steps.next = enemy_start_move_around;
    enemy->ai.state(room, enemy);
}

/* Behaviour 7, unused: hops around a room entry. */
void enemy_mode_hop_around(Room *room, Enemy *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_hop_around;
    enemy->ai.steps.next = enemy_start_hop_around;
    enemy->ai.steps.afterWait = enemy_end_wait;
    enemy->ai.state(room, enemy);
}

void enemy_mode_spawner(Room *room, Enemy *enemy)
{
    enemy_spawner_open(room, enemy);
}

/* ==========================================================================
 * Waiting, paths and hops of the wander steps
 * ========================================================================== */

/* Runs the current step of an enemy that bobs up and down, if arcStep is set. */
void enemy_run_bobbing(Room *room, Enemy *enemy)
{
    EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->arcStep != 0)
        enemy_bob_step(enemy);
}

/* Starts a move to a random side of its home. */
void enemy_start_random_move(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, SIDE_ANY);
    enemy_start_walk(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Waits one of the four times, or goes on at once if that is 0 */
static void enemy_start_wait(Enemy *enemy, EnemySteps *steps)
{
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];

    if (enemy->ai.waitTimer != 0)
    {
        steps->now = enemy_wait;
        enemy->ai.steps.afterWait = steps->next;
    }
    else
    {
        steps->now = steps->next;
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
    }
}

/* Wandering. Once the move is over the enemy waits one of its four times, then starts the next one. */
void enemy_wander_move(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
        enemy_walk_step(enemy);
    else
    {
        enemy_start_wait(enemy, steps);
    }
}

/* Starts the way to the next point of the path. */
static void enemy_path_start_move(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_pick_path_point(enemy);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_straight_move_step(enemy);
    steps->now = enemy_path_move;
}

/* Walks to the next point of the path, then waits one of the four times and goes on with
 * ai.steps.afterWait. */
static void enemy_path_move(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
        enemy_straight_move_step(enemy);
    else
    {
        enemy_start_wait(enemy, steps);
    }
}

/* Starts a hop to a random side of its home. */
void enemy_start_wander_hop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, SIDE_ANY);
    enemy_start_walk(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    enemy_hop_step(enemy);
    steps->now = enemy_wander_hop;
}

/* Follows on a wait: puts the state from before it back and runs steps->next at once. */
void enemy_end_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->stateChanged)
        enemy->undo_override_0();

    steps->next(room, enemy, steps);
}

/* Runs the current step of an enemy that hops. */
void enemy_run_hopping(Room *room, Enemy *enemy)
{
    EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->jumpRuns)
        enemy_hop_step(enemy);
}

/* Starts a hop at right angles to the last one. */
void enemy_start_turn_hop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_pick_turn_move(enemy);
    enemy_start_move_forward(enemy);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    steps->now = enemy_turn_hop;
}

/* Hopping with a turn after each move. Once the move is over the enemy waits one of its four times and goes
 * on with steps->next. */
void enemy_turn_hop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
    {
        enemy_walk_step(enemy);
        if (!enemy->jumpRuns)
            enemy_try_start_hop(enemy);
    }
    else
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
        steps->now = enemy->ai.waitTimer == 0 ? steps->next : enemy_wait;
    }
}

/* Circles, facing the way it goes. */
void enemy_circle(Room *room, Enemy *enemy)
{
    enemy_circle_step(enemy);
    u16 dir =
        ((enemy->posX - enemy->prev.posX) | (enemy->posY - enemy->prev.posY)) != 0
            ? ((vector_angle(enemy->posX - enemy->prev.posX, enemy->posY - enemy->prev.posY) + 0x1000) >>
               13) &
                  7
            : -1;
    if (dir != enemy->dir)
        enemy->set_dir(dir);

    enemy->speedX = 1; /* so that it counts as moving */
}

/* Starts a move within the home that moves along with the room entry linkIndex. */
void enemy_start_move_around(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    enemy_pick_move_around(enemy, room->entry_or_bro(wander->linkIndex));
    enemy_start_walk(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Starts a hop within the home that moves along with the room entry linkIndex. */
void enemy_start_hop_around(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    enemy_pick_move_around(enemy, room->entry_or_bro(wander->linkIndex));
    enemy_start_walk(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    steps->now = enemy_wander_hop;
}

/* ==========================================================================
 * The start of the laser and the beanie's rest
 * ========================================================================== */

/* Starts walking along the axis across its facing until it is level with the active bro; if it is already,
 * goes straight on to steps->next. */
void laser_snifit_start_align(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    u8 broIndex;

    if (!room->find_able_bro(&broIndex))
        broIndex = room->leader;
    FieldObj *bro = *(room->entries + broIndex);

    switch (gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8])
    {
    case DIR4_UP:
    case DIR4_DOWN:
        if (enemy->posX > bro->posX)
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, WALK_ENDLESS_BACK, 0); /* left */
        }
        else if (enemy->posX < bro->posX)
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, WALK_ENDLESS, 0); /* right */
        }
        else
        {
            ai->busy = 0;
            ai->ready = 1;
            steps->now = steps->next;
            return;
        }

        break;

    case DIR4_RIGHT:
    default:
        if (enemy->posY > bro->posY)
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, 0, WALK_ENDLESS_BACK); /* up */
        }
        else if (enemy->posY >= bro->posY)
        {
            ai->busy = 0;
            ai->ready = 1;
            steps->now = steps->next;
            return;
        }
        else
        {
            enemy_start_walk(enemy, MOVE_RELATIVE, 0, WALK_ENDLESS); /* down */
        }

        break;
    }

    enemy_walk_step(enemy);
    steps->now = laser_snifit_align;
    ai->busy = 1;
    ai->ready = 0;
}

/* Lies down after its dash for one of the four waits, then gets up (beanie_get_up). */
void beanie_start_rest(Room *room, Enemy *enemy, EnemySteps *steps)
{
    Sprite *sprite = enemy->sprite;
    u32 flipX = sprite->flipX;

    enemy->set_state(OBJ_STATE_PLAY);
    enemy->save_anim(0);
    enemy->set_dir_anim(sprite->anim + BEANIE_ANIM_LIE, 0);
    sprite->flipX = flipX;
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];

    if (enemy->ai.waitTimer != 0)
    {
        steps->now = enemy_wait_then_run;
        enemy->ai.steps.afterWait = beanie_get_up;
        enemy->ai.busy = 1;
        enemy->ai.ready = 0;
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        enemy->ai.thread.flags &= ~FIELD_SCRIPT_BEHAVE;
    }
}

/* Picks the speeds of the chase and waits one of the four times before it, facing the bro it has seen. */
void enemy_start_notice(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_pick_speed(enemy);
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;

    if (enemy->ai.waitTimer != 0)
    {
        steps->now = enemy_wait;
        enemy->ai.steps.afterWait = steps->next;
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        enemy->ai.thread.flags &= ~FIELD_SCRIPT_BEHAVE;
    }
}

/* ==========================================================================
 * Spiny wanderers and the run and dash steps
 * ========================================================================== */

/* Behaviour 8: a Spiny that only wanders. */
void spiny_wanderer_start(Room *room, Enemy *enemy)
{
    enemy->moveStopsAtObjs = 1;
    spiny_wanderer_enter(room, enemy);
}

/* Behaviour 9: a Spiny that walks along a path. */
void spiny_walker_start(Room *room, Enemy *enemy)
{
    enemy->moveStopsAtObjs = 0;
    spiny_walker_enter(room, enemy);
}

/* Loads the wandering parameters and starts to wander. */
void spiny_wanderer_enter(Room *room, Enemy *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area(enemy, 0);
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (enemy->arcStep != 0)
        enemy_bob_step(enemy);
}

/* Starts the next move of a wandering enemy, more often towards the bro (enemy_pick_dir_to_bro). */
void enemy_start_wander_move(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, enemy_pick_dir_to_bro(room, enemy));
    enemy_start_walk(enemy, MOVE_RELATIVE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Loads the path and starts walking it. */
void spiny_walker_enter(Room *room, Enemy *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_path(enemy, 0);
    enemy_mode_path(room, enemy);
}

/* Runs the current step until it is done, then changes to ai.nextState. */
void enemy_run_until_ready(Room *room, Enemy *enemy)
{
    EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);

    if (!enemy->ai.busy)
    {
        if (enemy->ai.ready & 1)
            enemy->ai.state = enemy->ai.nextState;
    }
}

/* Dashes until the move is over, then goes on with steps->next. */
void enemy_dash(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == true)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        steps->now = steps->next;
    }
}

/* Starts a dash at the active bro, or at the leader if none is active. */
void enemy_start_dash(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 broIndex;

    if (!room->find_able_bro(&broIndex))
        broIndex = room->leader;

    FieldObj *bro = *(room->entries + broIndex);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, bro->posX, bro->posY);
    enemy_straight_move_step(enemy);
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    enemy->ai.bit3 = 0;
    enemy->ai.bit2 = 0;
    steps->now = enemy_dash;
}

/* Puts the state from before the rest back and goes on with steps->next. */
static void beanie_get_up(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->stateChanged)
        enemy->undo_override_0();

    steps->now = steps->next;
}

/* Goes on with steps->next. */
void enemy_next_handler(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->ai.ready = 1;
    enemy->ai.busy = 0;
    steps->now = steps->next;
}

/* ==========================================================================
 * Laser Snifit: walking level with the bro
 * ========================================================================== */

/* Walks until it is level with the active bro on the axis across its facing. When less than a step is left
 * the move is cut short to end exactly there. */
static void laser_snifit_align(Room *room, Enemy *enemy, EnemySteps *steps)
{
    /* the move goes on: one step, then a look at the bro */
    if (enemy_check_move(room, enemy) == true)
    {
        s32 step;
        s32 broPos;
        u8 broIndex;

        enemy_walk_step(enemy);

        /* no able bro: it lines up with the leader */
        if (!room->find_able_bro(&broIndex))
            broIndex = room->leader;
        FieldObj *bro = *(room->entries + broIndex);

        switch (gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8])
        {
        case DIR4_UP:
        case DIR4_DOWN:
            /* walking along x: wait until it has reached or passed the hero */
            if (enemy->moveStepX >= 0)
            {
                s32 pos = enemy->posX;

                broPos = bro->posX;
                if (pos < broPos)
                    return;

                step = enemy->moveStepX;
            }
            else
            {
                s32 pos = enemy->posX;

                broPos = bro->posX;
                if (pos >= broPos)
                    return;

                step = -enemy->moveStepX;
            }

            /* the bro is within one step: the enemy stops exactly level with him */
            if (enemy->prev.posX - step < broPos && enemy->prev.posX + step > broPos)
                enemy->moveDestX = broPos;
            else
                enemy->moveDestX = enemy->prev.posX - enemy->moveStepX;

            enemy->posX = enemy->moveDestX;
            enemy->moveDestY = enemy->posY;
            break;

        case DIR4_RIGHT:
        default:
            /* walking along y */
            if (enemy->moveStepY >= 0)
            {
                s32 pos = enemy->posY;

                broPos = bro->posY;
                if (pos < broPos)
                    return;

                step = enemy->moveStepY;
            }
            else
            {
                s32 pos = enemy->posY;

                broPos = bro->posY;
                if (pos >= broPos)
                    return;

                step = -enemy->moveStepY;
            }

            if (enemy->prev.posY - step < broPos && enemy->prev.posY + step > broPos)
                enemy->moveDestY = broPos;
            else
                enemy->moveDestY = enemy->prev.posY - enemy->moveStepY;

            enemy->moveDestX = enemy->posX;
            enemy->posY = enemy->moveDestY;
            break;
        }
    }
    else
    {
        enemy_next_handler(room, enemy, steps);
    }
}

/* Heads straight back to where the dash started, at one of the four speeds. */
void beanie_start_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u16 mood;

    enemy->ai.vecX = enemy->ai.moveFromX;
    enemy->ai.vecY = enemy->ai.moveFromY;
    enemy->sprite->animSpeed = enemy->animSpeed = wander->animSpeed[mood = rand_below(4, mt19937_next())];
    enemy->moveSpeed = wander->speed[mood];
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, enemy->ai.vecX * ONE_PIXEL, enemy->ai.vecY * ONE_PIXEL);
    enemy_straight_move_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;

    steps->now = enemy_dash;
}

/* Unused enemy that brings out others: at the end of its animation the first free one of the two room
 * entries after it appears on top of it, then it waits 120 frames. */
static void enemy_spawner_spawn(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;

    if (enemy->sprite->animDone)
    {
        enemy->undo_override_0();
        ai->state = enemy_spawner_open;
        if (!spawner_show_at(*(room->enemies + enemy->index + 1), enemy))
            spawner_show_at(*(room->enemies + enemy->index + 2), enemy);

        ai->waitTimer = 120;
    }
}

/* ==========================================================================
 * Picking the next move of wandering enemies
 * ========================================================================== */

/* Picks the next move of a wandering enemy: speed, length and direction into ai.vecX/vecY. side 0-3 is that
 * side of its home; a larger value picks one of the sides where the move still fits. */
void enemy_pick_wander_move(FieldObj *enemy, u16 side)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    s32 x = enemy->posX / ONE_PIXEL;
    s32 y = enemy->posY / ONE_PIXEL;
    s16 length = wander->length[rand_below(2, mt19937_next())];

    /* no side given: one of the sides that are open */
    if (side > SIDE_RIGHT)
    {
        u32 openSides[4];
        s16 margin = (wander->edgeMargin & 1) * length;

        side = 0;
        if (y - margin > wander->areaTop)
            openSides[side++] = SIDE_UP;
        if (y + margin < wander->areaBottom)
            openSides[side++] = SIDE_DOWN;

        if (x - margin > wander->areaLeft)
            openSides[side++] = SIDE_LEFT;
        if (x + margin < wander->areaRight)
            openSides[side++] = SIDE_RIGHT;
        if (side == 0)
            return;

        side = openSides[rand_below(side, mt19937_next())];
    }

    /* only the coordinate on the axis of the move is kept */
    x *= side >> 1;
    if (side >> 1)
        y = 0;

    switch (side)
    {
    case SIDE_UP:
        /* up: the full length, or only up to the edge of the area */
        if (y - length < wander->areaTop)
            y = wander->areaTop - y;
        else
            y = -length;

        break;

    case SIDE_DOWN:
        if (y + length > wander->areaBottom)
            y = wander->areaBottom - y;
        else
            y = length;

        break;

    case SIDE_LEFT:
        if (x - length < wander->areaLeft)
            x = wander->areaLeft - x;
        else
            x = -length;

        break;

    case SIDE_RIGHT:
        if (x + length > wander->areaRight)
            x = wander->areaRight - x;
        else
            x = length;

        break;
    }

    /* a random speed and animation speed for the new move */
    enemy->sprite->animSpeed = enemy->animSpeed = wander->animSpeed[side = rand_below(4, mt19937_next())];
    enemy->moveSpeed = wander->speed[side];
    ai->index = side;
    ai->vecX = x;
    ai->vecY = y;
    ai->floorHeight = 0;
}

/* Picks one of the four speeds and steps on to the next point of the enemy's path. The path's end follows
 * path.mode. */
static void enemy_pick_path_point(FieldObj *enemy)
{
    FieldObjAiParams *params = &enemy->ai.params;
    u16 pick;
    u32 seed;

    /* one of the four speeds, at random */
    enemy->sprite->animSpeed = enemy->animSpeed =
        params->wander.animSpeed[pick = rand_below(4, mt19937_next())];
    enemy->moveSpeed = params->wander.speed[pick];
    enemy->ai.index = pick;
    params->path.next = params->path.cur;

    /* the target point, and its height as the floor */
    enemy->ai.vecX = params->path.x[params->path.cur];
    enemy->ai.vecY = params->path.y[params->path.cur];
    enemy->ai.floorHeight = (enemy->posZ + enemy->zOffset) / ONE_PIXEL;
    enemy->ai.ready = 0;

    /* forward to the next point, or back again at random */
    if ((params->path.backward == 0 && params->path.random == 0) ||
        (params->path.random && (seed = mt19937_next(), rand_below(10000, seed) < 5000)))
    {
        /* the path's end: the mode says what comes next */
        if (++params->path.cur == params->path.count)
        {
            switch (params->path.mode)
            {
            case PATH_WRAPS:
                params->path.cur = 0;
                break;

            case PATH_TURNS:
                params->path.backward = 1;
                params->path.cur -= 2;
                break;

            case PATH_ENDS:
                params->path.cur = params->path.count - 1;
                enemy->ai.ready = 1;
                break;
            }
        }
    }
    else if (--params->path.cur < 0)
    {
        switch (params->path.mode)
        {
        case PATH_WRAPS:
            params->path.cur = params->path.count - 1;
            break;

        case PATH_TURNS:
            params->path.backward = 0;
            params->path.cur += 2;
            break;

        case PATH_ENDS:
            params->path.cur = 0;
            params->path.random = 0;
            break;
        }
    }
}

/* Picks the next move of an enemy that turns by 90 degrees each time: up or down after a sideways move, else
 * left or right, for a random length but not out of its home. */
static void enemy_pick_turn_move(FieldObj *enemy)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u8 turns[2];
    u16 pick;

    enemy->ai.moveFrames = wander->length[rand_below(2, mt19937_next())] * ONE_PIXEL;
    enemy->animSpeed = enemy->sprite->animSpeed = wander->animSpeed[pick = rand_below(4, mt19937_next())];
    enemy->moveSpeed = wander->speed[pick];
    enemy->ai.index = pick;

    if (enemy->dir & 2) /* to the right or left */
    {
        turns[0] = DIR8_UP;
        turns[1] = DIR8_DOWN;
    }
    else
    {
        turns[0] = DIR8_RIGHT;
        turns[1] = DIR8_LEFT;
    }

    enemy->set_dir(turns[rand_below(2, mt19937_next())]);
    enemy->moveDestX = enemy->posX;
    enemy->moveDestY = enemy->posY;

    switch (enemy->dir)
    {
    case DIR8_UP:
        enemy->moveDestY = wander->areaTop * ONE_PIXEL;
        break;
    case DIR8_RIGHT:
        enemy->moveDestX = wander->areaRight * ONE_PIXEL;
        break;
    case DIR8_DOWN:
        enemy->moveDestY = wander->areaBottom * ONE_PIXEL;
        break;
    case DIR8_LEFT:
        enemy->moveDestX = wander->areaLeft * ONE_PIXEL;
        break;
    }
}

/* As enemy_pick_wander_move, but the home lies around `center`. */
void enemy_pick_move_around(FieldObj *enemy, FieldObj *center)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    s32 x = enemy->posX / ONE_PIXEL;
    s32 y = enemy->posY / ONE_PIXEL;
    s16 top = center->posY / ONE_PIXEL - wander->areaTop;
    s16 bottom = wander->areaBottom + center->posY / ONE_PIXEL;
    s16 left = center->posX / ONE_PIXEL - wander->areaLeft;
    s16 right = wander->areaRight + center->posX / ONE_PIXEL;
    s16 length = wander->length[rand_below(2, mt19937_next())];
    s16 margin = (wander->edgeMargin & 1) * length;
    u16 side = 0;
    u32 openSides[4];

    /* the sides that are open: the move stays in the area around the centre */
    if (y - margin > top)
        openSides[side++] = SIDE_UP;
    if (y + margin < bottom)
        openSides[side++] = SIDE_DOWN;

    if (x - margin > left)
        openSides[side++] = SIDE_LEFT;
    if (x + margin < right)
        openSides[side++] = SIDE_RIGHT;
    if (side == 0)
        return;

    /* one open side, at random */
    side = openSides[rand_below(side, mt19937_next())];
    x *= side >> 1;
    if (side >> 1)
        y = 0;

    switch (side)
    {
    case SIDE_UP:
        if (y - length < top)
            y = top - y;
        else
            y = -length;

        break;

    case SIDE_DOWN:
        if (y + length > bottom)
            y = bottom - y;
        else
            y = length;

        break;

    case SIDE_LEFT:
        if (x - length < left)
            x = left - x;
        else
            x = -length;

        break;

    case SIDE_RIGHT:
        if (x + length > right)
            x = right - x;
        else
            x = length;

        break;
    }

    /* one of the four speeds, at random */
    enemy->sprite->animSpeed = enemy->animSpeed = wander->animSpeed[side = rand_below(4, mt19937_next())];
    enemy->moveSpeed = wander->speed[side];
    ai->index = side;
    ai->vecX = x;
    ai->vecY = y;
    ai->floorHeight = 0;
}

/* Picks the spot where the Sworm comes up next: at one of the four radii around `center`, in one of eight
 * sectors with their own chances. */
void sworm_pick_spot(FieldObj *enemy, FieldObj *center)
{
    FieldObjAiParams *params;
    s32 number; /* the sum of the weights, one drawn from it, then the angle */
    s16 mood;
    Sprite *sprite;
    FieldObjAi *ai = &enemy->ai;

    params = &ai->params;
    s16 *sectorWeights = ai->params.orbit.sectorWeights;
    s16 *weight = sectorWeights;

    s16 sector = 8;
    number = 0;
    do
    {
        number += *weight++;
    } while (--sector > 0);

    sector = 0;

    number = rand_below(number, mt19937_next());
    s32 sectorWeight = *sectorWeights;
    while (number > sectorWeight)
    {
        number -= sectorWeight;
        sectorWeights++;
        sector++;
        sectorWeight = *sectorWeights;
    }

    number = (u8)((sector - 2) * 32 + center->heading + rand_below(32, mt19937_next()) - 16);
    s32 radiusX = params->orbit.radii[rand_below(4, mt19937_next())] << 4;
    s32 radiusY = radiusX;
    ai->vecX = center->posX / ONE_PIXEL + (gCosineTable[number & 0xFF] * radiusX) / SINE_ONE;
    ai->vecY = center->posY / ONE_PIXEL + (gSineTable[number & 0xFF] * radiusY) / SINE_ONE;
    ai->floorHeight = enemy->posZ / ONE_PIXEL;

    mood = ai->index = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    sprite->animSpeed = enemy->animSpeed = params->wander.animSpeed[mood];
    s32 speed = params->wander.speed[mood];
    enemy->moveSpeed = speed << 4;
}

/* ==========================================================================
 * Starting walks, straight moves and throws
 * ========================================================================== */

/* Starts a walk with moveSpeed on each axis to (targetX, targetY), relative to the enemy if mode is 1. An
 * axis stops when it has arrived, so the enemy goes diagonally first and then straight. */
void enemy_start_walk(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    FieldObjAi *ai = &enemy->ai;

    ai->moveFromX = enemy->posX / ONE_PIXEL;
    ai->moveFromY = enemy->posY / ONE_PIXEL;
    ai->moveFromZ = (enemy->posZ + enemy->zOffset) / ONE_PIXEL;

    /* relative: the target is counted from where the enemy stands */
    if (mode == MOVE_RELATIVE)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }

    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveDestX = targetX;
    enemy->moveDestY = targetY;

    /* each axis moves at moveSpeed towards the target, or not at all when it is there */
    enemy->moveStepX = enemy->speedX = targetX > enemy->posX   ? enemy->moveSpeed
                                       : targetX < enemy->posX ? -enemy->moveSpeed
                                                               : 0;
    enemy->moveStepY = enemy->speedY = targetY > enemy->posY   ? enemy->moveSpeed
                                       : targetY < enemy->posY ? -enemy->moveSpeed
                                                               : 0;

    enemy->moveTime = 0;

    /* the heading is the direction of the walk, or none when the enemy stands still */
    enemy->heading = (enemy->moveStepX | enemy->moveStepY) != 0
                         ? (vector_angle(enemy->moveStepX, enemy->moveStepY) + 16) >> 8
                         : NO_HEADING;

    ai->moveFrames = gSqrt((enemy->moveDestX - enemy->moveStartX) * (enemy->moveDestX - enemy->moveStartX) +
                           (enemy->moveDestY - enemy->moveStartY) * (enemy->moveDestY - enemy->moveStartY));
    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a move in a straight line to (targetX, targetY), relative to the enemy if mode is 1;
 * enemy_straight_move_step runs it. */
void enemy_start_straight_move(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    FieldObjAi *ai = &enemy->ai;

    ai->moveFromX = enemy->posX / ONE_PIXEL;
    ai->moveFromY = enemy->posY / ONE_PIXEL;
    ai->moveFromZ = (enemy->posZ + enemy->zOffset) / ONE_PIXEL;

    if (mode == MOVE_RELATIVE)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }

    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveDestX = targetX;
    enemy->moveDestY = targetY;
    enemy->moveStepX = enemy->speedX = (targetX - enemy->posX) / 4;
    enemy->moveStepY = enemy->speedY = (targetY - enemy->posY) / 4;

    /* the way was divided by 4 so that its square fits */
    s32 quarterLength = gSqrt(enemy->speedX * enemy->speedX + enemy->speedY * enemy->speedY);
    enemy->moveDuration = DIV(quarterLength, enemy->moveSpeed) * 4;
    ai->moveFrames = quarterLength * 4;

    enemy->moveTime = 0;
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a throw to (targetX, targetY), relative to the enemy if mode is 1: it slows down so that it stops
 * at the target and then comes back the same way (enemy_boomerang_step). */
void enemy_start_boomerang(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    enemy->ai.moveFromX = enemy->posX / ONE_PIXEL;
    enemy->ai.moveFromY = enemy->posY / ONE_PIXEL;
    enemy->ai.moveFromZ = (enemy->posZ + enemy->zOffset) / ONE_PIXEL;

    if (mode == MOVE_RELATIVE)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }

    enemy->moveDestX = enemy->posX;
    enemy->moveDestY = enemy->posY;
    enemy->moveStartX = targetX;
    enemy->moveStartY = targetY;

    s32 dist = gSqrt((targetX - enemy->posX) * ((targetX - enemy->posX) / 4) / 4 +
                     (targetY - enemy->posY) * ((targetY - enemy->posY) / 4) / 4);

    enemy->moveStepX = enemy->moveSpeed;
    enemy->speedX = enemy->moveSpeed;
    s32 divisor = enemy->moveSpeed + dist * 8;
    enemy->gravity = -DIV(-enemy->moveSpeed * enemy->moveSpeed + divisor / 2, divisor);

    if (enemy->gravity == 0)
        enemy->gravity = 1;

    enemy->moveTime = 0;
    enemy->ai.thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a move towards (targetX, targetY) that gets faster on the way (enemy_accel_move_step); moveStartX/Y
 * hold the speed reached so far. */
void enemy_start_accel_move(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    FieldObjAi *ai = &enemy->ai;

    ai->moveFromX = enemy->posX / ONE_PIXEL;
    ai->moveFromY = enemy->posY / ONE_PIXEL;
    ai->moveFromZ = (enemy->posZ + enemy->zOffset) / ONE_PIXEL;

    if (mode == MOVE_RELATIVE)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }

    /* the speed starts at zero and builds up on the way */
    enemy->moveStartX = 0;
    enemy->moveStartY = 0;
    enemy->moveDestX = targetX;
    enemy->moveDestY = targetY;

    /* each axis gains moveSpeed a frame towards the target; an axis that is there stays at zero */
    enemy->moveStepX = enemy->speedX = targetX > enemy->posX   ? enemy->moveSpeed
                                       : targetX < enemy->posX ? -enemy->moveSpeed
                                                               : (enemy->moveStartX = 0);
    enemy->moveStepY = enemy->speedY = targetY > enemy->posY   ? enemy->moveSpeed
                                       : targetY < enemy->posY ? -enemy->moveSpeed
                                                               : (enemy->moveStartY = 0);

    enemy->moveTime = 0;
    enemy->heading = (enemy->moveStepX | enemy->moveStepY) != 0
                         ? (vector_angle(enemy->moveStepX, enemy->moveStepY) + 16) >> 8
                         : NO_HEADING;

    ai->moveFrames = gSqrt((enemy->moveDestX - enemy->posX) * (enemy->moveDestX - enemy->posX) +
                           (enemy->moveDestY - enemy->posY) * (enemy->moveDestY - enemy->posY));
    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a walk with moveSpeed in the direction the enemy faces. */
static void enemy_start_move_forward(FieldObj *enemy)
{
    switch (enemy->dir)
    {
    case DIR8_UP:
        enemy->moveStepX = 0;
        enemy->moveStepY = -enemy->moveSpeed;
        break;

    case DIR8_UP_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = -enemy->moveSpeed;
        break;

    case DIR8_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = 0;
        break;

    case DIR8_DOWN_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = enemy->moveSpeed;
        break;

    case DIR8_DOWN:
        enemy->moveStepX = 0;
        enemy->moveStepY = enemy->moveSpeed;
        break;

    case DIR8_DOWN_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = enemy->moveSpeed;
        break;

    case DIR8_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = 0;
        break;

    case DIR8_UP_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = -enemy->moveSpeed;
        break;
    }

    /* the speed is the step of one frame */
    enemy->speedX = enemy->moveStepX;
    enemy->speedY = enemy->moveStepY;
    enemy->moveTime = 0;

    /* the move is marked as running for the enemy's thread */
    enemy->ai.thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Makes the enemy hop along with its move if its speed has a hop height and it is on the ground. */
static void enemy_try_start_hop(FieldObj *enemy)
{
    u16 hopHeight = enemy->ai.params.wander.hopHeight[enemy->ai.index];

    if (enemy->jumpFrame == -1)
    {
        if (hopHeight != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->ai.hopHeight = hopHeight;
            enemy->ai.moveLength = enemy->ai.moveFrames;

            enemy->jumpStartZ = enemy->posZ + enemy->zOffset;
            enemy->jumpStartOffset = enemy->zOffset;
            enemy->jumpSpeed = enemy->moveSpeed;
            enemy->jumpFrame = 0;
            enemy->jumpRuns = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* Makes the enemy jump with the jump speed and gravity of its walking speed, unless it is in the air
 * already. */
void enemy_try_start_jump(FieldObj *enemy)
{
    s16 jumpSpeed = enemy->ai.params.wander.jumpSpeed[enemy->ai.index];
    s16 gravity = enemy->ai.params.wander.jumpGravity[enemy->ai.index];

    if (enemy->jumpFrame == -1)
    {
        if ((jumpSpeed | gravity) != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->jumpStartZ = enemy->posZ + enemy->zOffset;
            enemy->jumpStartOffset = enemy->zOffset;
            enemy->jumpSpeed = enemy->speedZ = jumpSpeed;
            enemy->gravity = gravity;
            enemy->jumpFrame = 0;
            enemy->jumpRuns = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* Unused: as enemy_try_start_hop, for an arc from floorHeight that lasts as long as the move. */
void enemy_try_start_swoop(FieldObj *enemy)
{
    if (enemy->jumpFrame == -1)
    {
        if (enemy->ai.moveFrames != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->ai.hopHeight = (enemy->posZ + enemy->zOffset) / ONE_PIXEL - enemy->ai.floorHeight;
            enemy->ai.moveLength = enemy->ai.moveFrames * 2;

            enemy->jumpStartZ = enemy->ai.floorHeight * ONE_PIXEL;
            enemy->jumpStartOffset = 0;
            enemy->jumpSpeed = enemy->moveSpeed / 2;
            enemy->jumpFrame = enemy->ai.moveLength / (enemy->jumpSpeed * 8);
            enemy->jumpRuns = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* One frame of a walk. An axis that has reached its target stops there. */
void enemy_walk_step(FieldObj *enemy)
{
    if (!enemy->disabled)
    {
        enemy->posX += enemy->moveStepX;
        enemy->posY += enemy->moveStepY;
        enemy->moveTime++;

        s32 stepX = enemy->moveStepX;
        if ((stepX > 0 && enemy->posX + ONE_PIXEL > enemy->moveDestX) ||
            (stepX < 0 && enemy->posX - ONE_PIXEL < enemy->moveDestX) || stepX == 0)
        {
            enemy->posX = enemy->moveDestX;
        }

        s32 stepY = enemy->moveStepY;
        if ((stepY > 0 && enemy->posY + ONE_PIXEL > enemy->moveDestY) ||
            (stepY < 0 && enemy->posY - ONE_PIXEL < enemy->moveDestY) || stepY == 0)
        {
            enemy->posY = enemy->moveDestY;
        }
    }
}

/* One frame of a straight move: the enemy stands at the elapsed part of the way, so it ends exactly at the
 * target. */
void enemy_straight_move_step(FieldObj *enemy)
{
    if (!enemy->disabled)
    {
        if (++enemy->moveTime >= enemy->moveDuration)
        {
            /* arrived */
            enemy->posX = enemy->moveDestX;
            enemy->posY = enemy->moveDestY;
        }
        else
        {
            enemy->posX =
                (DIV(enemy->moveTime * enemy->moveStepX, enemy->moveDuration) * 4) + enemy->moveStartX;
            enemy->posY =
                (DIV(enemy->moveTime * enemy->moveStepY, enemy->moveDuration) * 4) + enemy->moveStartY;
        }
    }
}

/* One frame of a throw (enemy_start_boomerang): out until the speed is used up, then back faster and faster
 * until it has the speed of the start again. */
void enemy_boomerang_step(FieldObj *enemy)
{
    if (!enemy->disabled)
    {
        enemy->moveTime++;

        /* one step along the line from the start (moveDestX, moveDestY) to the target (moveStartX,
         * moveStartY) */
        s32 dx = (enemy->moveStartX - enemy->moveDestX) / 4;
        s32 dy = (enemy->moveStartY - enemy->moveDestY) / 4;
        if ((dx | dy) != 0)
        {
            s32 len = gSqrt(dx * dx + dy * dy);

            enemy->posX += DIV(dx * enemy->moveStepX, len);
            enemy->posY += DIV(dy * enemy->moveStepX, len);
        }

        enemy->moveStepX -= enemy->gravity;

        if (enemy->moveStepX <= 0)
        {
            enemy->stoppedByTiles = 0;

            if (-enemy->moveStepX >= enemy->moveSpeed)
            {
                enemy->posX = enemy->moveDestX;
                enemy->posY = enemy->moveDestY;
            }
        }
    }
}

/* One frame of an accelerating move; an axis that has reached its target stops there. */
void enemy_accel_move_step(FieldObj *enemy)
{
    /* a disabled enemy does not move */
    if (!enemy->disabled)
    {
        enemy->posX += enemy->moveStartX;
        enemy->posY += enemy->moveStartY;
        enemy->speedX = enemy->moveStartX;
        enemy->speedY = enemy->moveStartY;

        /* the speed grows each frame, up to the maximum */
        enemy->moveStartX += enemy->moveStepX;
        enemy->moveStartY += enemy->moveStepY;

        if (enemy->moveStartX > ACCEL_MOVE_MAX_SPEED)
            enemy->moveStartX = ACCEL_MOVE_MAX_SPEED;
        if (enemy->moveStartY > ACCEL_MOVE_MAX_SPEED)
            enemy->moveStartY = ACCEL_MOVE_MAX_SPEED;

        enemy->moveTime++;

        s32 speedX = enemy->moveStartX;

        /* an axis lands exactly on its target when the next step would pass it, or when it has stopped */
        if ((speedX > 0 && enemy->posX + ONE_PIXEL > enemy->moveDestX) ||
            (speedX < 0 && enemy->posX - ONE_PIXEL < enemy->moveDestX) || speedX == 0)
        {
            enemy->posX = enemy->moveDestX;
        }

        s32 speedY = enemy->moveStartY;
        if ((speedY > 0 && enemy->posY + ONE_PIXEL > enemy->moveDestY) ||
            (speedY < 0 && enemy->posY - ONE_PIXEL < enemy->moveDestY) || speedY == 0)
        {
            enemy->posY = enemy->moveDestY;
        }
    }
}

/* One frame of a hop: the height above the ground follows the parabola until the enemy is down again. */
static void enemy_hop_step(FieldObj *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    const void *params = ai->tables[AI_PARAMS];

    if (enemy->jumpFrame != -1)
    {
        enemy->jumpFrame++;
        enemy->zOffset = hop_height(enemy->jumpFrame, ai->moveLength, ai->hopHeight, enemy->jumpSpeed) +
                         enemy->jumpStartZ - enemy->posZ;

        if (enemy->zOffset <= 0)
        {
            enemy->zOffset = 0;
            enemy->jumpFrame = -1;
            enemy->jumpRuns = 0;
        }
    }
}

/* One frame of circling round (moveStartX, moveStartY) on an ellipse with the radii moveDestX and moveDestY,
 * at the height moveStartOffset (all in pixels). */
static void enemy_circle_step(FieldObj *enemy)
{
    enemy->posX =
        (enemy->moveDestX * gCosineTable[enemy->arcPos & 0xFF]) / 64 + enemy->moveStartX * ONE_PIXEL;
    enemy->posY = (enemy->moveDestY * gSineTable[enemy->arcPos & 0xFF]) / 64 + enemy->moveStartY * ONE_PIXEL;
    enemy->zOffset = enemy->moveStartOffset * ONE_PIXEL - enemy->posZ;
    enemy->arcPos = (enemy->arcPos + enemy->arcStep) & 0xFF;
    enemy->speedX = enemy->posX - enemy->prev.posX;
    enemy->speedY = enemy->posY - enemy->prev.posY;
}

/* ==========================================================================
 * Choosing a side towards the bro, and wander data
 * ========================================================================== */

/* Picks the side (enum Side) for the next move: with stepChance[0] percent towards the bro sideways, with
 * stepChance[1] percent up or down; SIDE_ANY if neither comes up or the area ends there. */
u32 enemy_pick_dir_to_bro(Room *room, Enemy *enemy)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    /* no chance at all: any side */
    if ((wander->stepChance[0] | wander->stepChance[1]) == 0)
        return SIDE_ANY;

    FieldObj *bro = room->entry_or_bro(ROOM_ACTIVE_BRO);
    s32 x = enemy->posX / ONE_PIXEL;
    s32 y = enemy->posY / ONE_PIXEL;
    u8 keepsClear = wander->edgeMargin & 1;
    s16 margin = wander->length[0] * keepsClear;

    /* no bro to look at: any side */
    if (bro == NULL)
        return SIDE_ANY;

    /* one roll in percent: the sideways chance first, then the vertical one */
    s16 roll = rand_below(100, mt19937_next());
    if (wander->stepChance[0] > roll)
    {
        /* the bro is to the left: a move left, if the area has room */
        if (enemy->posX >= bro->posX)
        {
            if (x - margin <= wander->areaLeft)
                return SIDE_ANY;

            return SIDE_LEFT;
        }

        /* the bro is to the right: a move right, if there is room */
        if (x + margin >= wander->areaRight)
            return SIDE_ANY;

        return SIDE_RIGHT;
    }

    /* the roll is now for the vertical chance */
    roll -= wander->stepChance[0];
    if (wander->stepChance[1] <= roll)
        return SIDE_ANY;

    /* the bro is above: a move up, if the area has room */
    if (enemy->posY >= bro->posY)
    {
        if (y - margin <= wander->areaTop)
            return SIDE_ANY;

        return SIDE_UP;
    }

    if (margin + y >= wander->areaBottom)
        return SIDE_ANY;

    return SIDE_DOWN;
}

/* Loads the wandering parameters at `index` of the enemy's record into ai.params. The first word says which
 * of the groups follow (enum WanderGroup). */
void enemy_load_wander(Enemy *enemy, s16 index)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u16 *src = enemy->ai.tables[AI_PARAMS] + index * 2;
    s16 groups = *src++;

    /* four waits, then four speeds; each group is optional */
    if (groups & WANDER_WAIT)
    {
        for (s16 i = 0; i <= 3; i++)
            wander->wait[i] = *src++;
    }

    if (groups & WANDER_SPEED)
    {
        for (s16 i = 0; i <= 3; i++)
            wander->speed[i] = *src++;
    }

    /* an animation speed is either a small number or a byte shifted left by four */
    if (groups & WANDER_ANIM_SPEED)
    {
        s8 *cursor = (s8 *)src;

        for (s16 i = 0; i <= 3; i++, cursor++)
            wander->animSpeed[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *cursor << 4;

        src = (u16 *)cursor;
    }

    if (groups & WANDER_JUMP_SPEED)
    {
        for (s16 i = 0; i <= 3; i++)
            wander->jumpSpeed[i] = *src++;
    }

    if (groups & WANDER_JUMP_GRAVITY)
    {
        for (s16 i = 0; i <= 3; i++)
            wander->jumpGravity[i] = *src++;
    }

    s8 *cursor = (s8 *)src;

    /* the lengths are bytes, shifted left by four */
    if (groups & WANDER_LENGTH)
    {
        wander->length[0] = *cursor << 4;
        cursor++;
        wander->length[1] = *cursor << 4;
        cursor++;
    }

    /* the chances in percent: sideways, then up or down */
    if (groups & WANDER_CHANCE)
    {
        wander->stepChance[0] = cursor[0];
        wander->stepChance[1] = cursor[1];
    }

    if (groups & WANDER_SPIKED)
        enemy->spiked = (groups >> 12) & 0xF;
}

/* The same for PackedWanderParams, whose speeds are one byte each. */
void enemy_load_packed_wander(Enemy *enemy, s16 index)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u16 *src = enemy->ai.tables[AI_PARAMS] + index * 2;
    s16 groups = *src++;

    /* each bit of groups says which part of the data follows, in this order */
    if (groups & WANDER_WAIT)
    {
        for (s16 i = 0; i <= 3; i++)
            wander->wait[i] = *src++;
    }

    s8 *cursor = (s8 *)src;

    /* a speed byte with the 0x40 bit set is a small value, else it is a large one */
    if (groups & WANDER_SPEED)
    {
        for (s16 i = 0; i <= 3; i++, cursor++)
            wander->speed[i] = (*cursor & 0x40) ? (*cursor & 0xF) << 4 : *cursor << 8;
    }

    if (groups & WANDER_ANIM_SPEED)
    {
        for (s16 i = 0; i <= 3; i++, cursor++)
            wander->animSpeed[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *cursor << 4;
    }

    if (groups & WANDER_LENGTH)
    {
        wander->length[0] = *cursor << 4;
        cursor++;
        wander->length[1] = *cursor << 4;
        cursor++;
    }

    /* the two chances of a step, one byte each */
    if (groups & WANDER_CHANCE)
    {
        wander->stepChance[0] = cursor[0];
        wander->stepChance[1] = cursor[1];
    }

    if (groups & WANDER_SPIKED)
        enemy->spiked = (groups >> 12) & 0xF;
}

/* Loads the enemy's home from its sensor. The first word says whether it is in tiles (bit 0) and relative to
 * where the enemy stands (bit 1). */
static void enemy_load_area(FieldObj *enemy, s16 index)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s16 *record = enemy->ai.tables[AI_SENSOR] + index * 2;
    s16 *edge = record + 1;
    u8 *flags = (u8 *)record;

    s32 left = *edge++;
    wander->areaLeft = (*flags & HIT_BOX_IN_TILES ? left << 4 : left) + (*flags & HIT_BOX_IN_TILES ? 8 : 0);
    s32 top = *edge++;
    wander->areaTop = (*flags & HIT_BOX_IN_TILES ? top << 4 : top) + (*flags & HIT_BOX_IN_TILES ? 8 : 0);

    s32 right = *edge++;
    wander->areaRight =
        (*flags & HIT_BOX_IN_TILES ? right << 4 : right) + (*flags & HIT_BOX_IN_TILES ? 8 : 0);

    s32 bottom = *edge;
    wander->areaBottom =
        (*flags & HIT_BOX_IN_TILES ? bottom << 4 : bottom) + (*flags & HIT_BOX_IN_TILES ? 8 : 0);
    wander->areaLeft += (*flags & HIT_BOX_RELATIVE ? enemy->posX / ONE_PIXEL : 0);
    wander->areaTop += (*flags & HIT_BOX_RELATIVE ? enemy->posY / ONE_PIXEL : 0);
    wander->areaRight += (*flags & HIT_BOX_RELATIVE ? enemy->posX / ONE_PIXEL : 0);
    wander->areaBottom += (*flags & HIT_BOX_RELATIVE ? enemy->posY / ONE_PIXEL : 0);
}

/* Loads the enemy's path from its sensor: mode, flag, number of points and the points. */
static void enemy_load_path(FieldObj *enemy, s16 index)
{
    FieldObjPath *path = &enemy->ai.params.path;
    u8 *params = enemy->ai.tables[AI_SENSOR] + index * 2;
    u16 *point = (u16 *)&params[2];
    s16 count;

    path->mode = *params++;
    path->random = *params;
    s16 *x = path->x;
    s16 *y = path->y;

    path->count = count = *point++;
    path->next = 0;
    path->cur = 0;
    path->backward = 0;

    do
    {
        *x++ = *point++;
        *y++ = *point++;
    } while (--count > 0);
}

/* Loads where the Sworm may come up: hold times, radii and the chances of the eight sectors. */
void sworm_load_orbit(FieldObj *enemy, s16 index)
{
    FieldObjOrbit *orbit = &enemy->ai.params.orbit;
    u16 *holdTime = enemy->ai.tables[AI_PARAMS] + index * 2;
    s8 *bytes = (s8 *)(holdTime + 4);

    for (s16 i = 0; i < 4; i++, bytes++)
    {
        orbit->holdTimes[i] = *holdTime++;
        orbit->radii[i] = bytes[0];
        orbit->sectorWeights[i] = bytes[4];
        orbit->sectorWeights[i + 4] = bytes[8];
    }
}

/* ==========================================================================
 * Checking whether a move has ended, and loading data
 * ========================================================================== */

/* Whether the enemy's move still goes on (1) or has ended (0): it has arrived, or something blocked it. */
bool enemy_check_move(Room *room, FieldObj *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    s32 blocked = 0;

    /* no move running: nothing to check */
    if (!(ai->thread.flags & FIELD_SCRIPT_ENEMY_MOVES))
        return false;

    /* arrived: the move ends */
    if (enemy->posX == enemy->moveDestX && enemy->posY == enemy->moveDestY)
    {
        enemy->end_move();
        ai->thread.flags ^= FIELD_SCRIPT_ENEMY_MOVES;
        return false;
    }

    /* the bits of the check start at zero */
    ai->bit2 = 0;
    ai->bit3 = 0;
    ai->bit4 = 0;
    ai->bit5 = 0;

    if (enemy->objSides)
    {
        /* Something is in the way. Meant is probably to go on into an enemy with some bit set, but this takes
         * the room for an array of objects, so the byte is some other one of the room. */
        if (enemy->type != FIELD_OBJ_ENEMY || (enemy->touchedIndex & 0xFE) != 0 ||
            !(((Bro *)room)[enemy->touchedIndex].attachedSave.filler2 & 8))
        {
            /* nothing has moved: the enemy stops here */
            if (!(enemy->moved & OBJ_MOVED_XY) && !(enemy->moved & OBJ_MOVED_UP_DOWN))
            {
                enemy->speedY = 0;
                enemy->speedX = 0;

                /* it stops at what is in the way; the move counts down */
                if (enemy->moveStopsAtObjs)
                {
                    if (enemy->moveTime != 0)
                        enemy->moveTime--;

                    enemy->jumpFrame = -1;
                    enemy->jumpRuns = 0;
                    return false;
                }
            }

            /* blocked by an object; the move goes on if it still has time */
            blocked |= 1;
        }
    }

    /* the same for the tiles: the move stops or is blocked */
    if ((enemy->tileSides & OBJ_SIDES_X) || (enemy->tileSides & OBJ_SIDES_Y))
    {
        if (!(enemy->moved & OBJ_MOVED_UP_DOWN))
        {
            enemy->speedY = 0;
            enemy->speedX = 0;

            if (enemy->moveStopsAtTiles)
            {
                if (enemy->moveTime != 0)
                    enemy->moveTime--;

                enemy->jumpFrame = -1;
                enemy->jumpRuns = 0;
                return false;
            }
        }

        blocked |= 1;
    }

    /* blocked: its time runs down; otherwise it moves at its step again */
    if (blocked && enemy->moveTime != 0)
    {
        enemy->moveTime--;
    }
    else
    {
        enemy->speedX = enemy->moveStepX;
        enemy->speedY = enemy->moveStepY;
    }

    return true;
}

/* Whether an enemy at (x, y, z) would stand on Luigi while he is buried in the ground. (The last test mixes
 * pixels with the 24.8 depth of the enemy, so it never fails.) */
bool enemy_on_buried_luigi(Room *room, FieldObj *enemy, u32 x, u32 y, u32 z)
{
    s32 luigiX, luigiY, luigiZ;
    s32 pixelX = x, pixelY = y, pixelZ = z;
    s32 luigiWidth, luigiDepth, halfWidth, left;

    luigiX = room->entries[1]->posX / ONE_PIXEL;
    luigiY = room->entries[1]->posY / ONE_PIXEL;
    luigiZ = room->entries[1]->posZ / ONE_PIXEL;
    luigiWidth = room->entries[1]->tileBoxWidth >> 8;
    luigiDepth = room->entries[1]->tileBoxDepth >> 8;

    /* the enemy's position is brought down to whole pixels as well */
    pixelX /= 256;
    pixelY /= 256;
    pixelZ /= 256;

    /* the test only applies during the underground pair move */
    if (room->pairMove != PAIR_MOVE_UNDERGROUND)
        return false;
    if (!room->entries[1]->active)
        return false;
    if (luigiZ != pixelZ)
        return false;

    /* Luigi's box, with a margin of 2 pixels on each side, is the one to compare with */
    u16 luigiHalfWidth = luigiWidth >> 1;
    left = luigiX - luigiHalfWidth - 2;
    halfWidth = enemy->tileBoxWidth >> 9;
    if (left > pixelX + halfWidth)
        return false;
    if (luigiX + luigiHalfWidth + 2 < pixelX - halfWidth)
        return false;

    if (luigiY - luigiDepth - 2 > pixelY)
        return false;
    if (luigiY + 2 < pixelY - enemy->tileBoxDepth)
        return false;

    return true;
}

/* Opens the spawner (enemy_spawner_spawn). */
static void enemy_spawner_open(Room *room, Enemy *enemy)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    room->entry_or_bro(wander->linkIndex);
    enemy->set_state(OBJ_STATE_PLAY);
    enemy->save_anim(0);
    enemy->set_dir_anim((enemy->dir >> 1) + SPAWNER_ANIM_OPEN, 0);
    enemy->set_anim_speed(16);
    enemy->ai.state = enemy_spawner_spawn;
}

void enemy_noop_3(void) {}

/* One frame of a jump, until the enemy is on the ground again. */
void enemy_jump_step(FieldObj *enemy)
{
    if (enemy->jumpFrame != -1)
    {
        enemy->zOffset += enemy->speedZ;
        enemy->speedZ -= enemy->gravity;
        enemy->jumpFrame++;

        if (enemy->zOffset <= 0)
        {
            enemy->zOffset = 0;
            enemy->jumpFrame = -1;
            enemy->jumpRuns = 0;
        }
    }
}

/* One frame of bobbing up and down on a sine. */
void enemy_bob_step(FieldObj *enemy)
{
    enemy->zOffset += gSineTable[enemy->arcPos & 0xFF] / 128;
    enemy->arcPos = (((enemy->arcStep * enemy->animSpeed) + 8) / 16 + enemy->arcPos) & 0xFF;
}

/* Counts down the wait before the bone flies; then the bone's next step comes up. */
void dry_bones_wait_throw(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *body = enemy->body;

    if (--body->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = body->ai.steps.afterWait;
    }
}

/* Unused: as dry_bones_wait_throw, but the next step runs at once. */
void dry_bones_wait_then_run(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *body = enemy->body;
    FieldObjAi *ai = &body->ai;

    ai->waitTimer--;

    if (enemy->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = ai->steps.afterWait;
        steps->now(room, enemy, steps);
    }
}

void enemy_noop_2(void) {}

void enemy_noop_1(void) {}

/* Picks one of the four walking speeds with its animation speed. */
static void enemy_pick_speed(FieldObj *enemy)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u16 pick;

    enemy->sprite->animSpeed = enemy->animSpeed = wander->animSpeed[pick = rand_below(4, mt19937_next())];
    enemy->moveSpeed = wander->speed[pick];
}

/* Loads only the four wait times. */
void enemy_load_waits(FieldObj *enemy, s16 index)
{
    u16 *wait = enemy->ai.tables[AI_PARAMS] + index * 2;

    for (s16 i = 0; i < 4; i++, wait++)
        enemy->ai.params.wander.wait[i] = *wait;
}

/* Loads the enemy's home from its sensor: the tiles at its corners. The edges go through the middle of these
 * tiles. */
void enemy_load_area_tiles(FieldObj *enemy, s16 index)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s16 *edge = enemy->ai.tables[AI_SENSOR] + index * 2;

    wander->areaLeft = edge[0] * 16 + 8;
    edge++;
    wander->areaTop = edge[0] * 16 + 8;
    edge++;
    wander->areaRight = edge[0] * 16 + 8;
    wander->areaBottom = edge[1] * 16 + 8;
}

/* Loads the enemy's home from four bytes of its record: the tiles at its corners. */
void enemy_load_area_bytes(FieldObj *enemy, s16 index)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *edge = enemy->ai.tables[AI_PARAMS] + index * 2;

    wander->areaLeft = edge[0] * 16 + 8;
    edge++;
    wander->areaTop = edge[0] * 16 + 8;
    edge++;
    wander->areaRight = edge[0] * 16 + 8;
    wander->areaBottom = edge[1] * 16 + 8;
}

/* Loads the time between two looks for a bro. */
void enemy_load_timer(FieldObj *enemy, s16 index)
{
    enemy->ai.timer = ((u16 *)enemy->ai.tables[AI_PARAMS])[index];
}

/* Loads the start and the speed of the bobbing. */
void enemy_load_bob(FieldObj *enemy, s16 index)
{
    s16 *bob = enemy->ai.tables[AI_PARAMS] + index * 2;

    enemy->arcPos = bob[0];
    enemy->arcStep = bob[1];
}

/* The room entry at index; for an index behind the last one (ROOM_ACTIVE_BRO) the active bro, NULL if there
 * is none. */
FieldObj *Room::entry_or_bro(u16 index)
{
    u8 active;

    if (index < entryCount)
        return *(entries + index);
    if (!find_able_bro(&active))
        return NULL;

    return *(entries + active);
}

/* Height of a hop after `frames` frames: a parabola as wide as the hop's length and `height` high. */
static u32 hop_height(u32 frames, s32 dist, u32 height, u32 speed)
{
    dist /= 8;
    frames *= speed;
    frames -= dist;
    return (DIV(-height * frames * frames, dist * dist) + height) * ONE_PIXEL;
}
