/* An object on the map that wanders about. */

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "field/obj.h"
#include "field/overlay_obj.h"
#include "math/mt19937.h"
#include "script/script_vars.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"

static void wanderer_run(struct Room *room, struct Enemy *enemy);
static void wanderer_walk(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);

/* Goes off into a random free direction, for one of two times and at one of four speeds. */
static void wanderer_pick_way(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 distance = wander->length[rand_below(2, mt19937_next())];
    s16 speed = wander->speed[rand_below(4, mt19937_next())];

    enemy_wander_straight(enemy, distance, speed);
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    enemy->state = OBJ_STATE_TURN_WALK;
    steps->now = wanderer_walk;
}

void wanderer_start_2(struct Room *room, struct Enemy *enemy)
{
    wanderer_start(room, enemy);
}

/* A character that wanders about. */
void wanderer_start(struct Room *room, struct Enemy *enemy)
{
    enemy_load_wander_raw(enemy);
    enemy->ai.state = wanderer_run;
    enemy->ai.steps.now = wanderer_pick_way;
}

/* Runs the character's state. */
static void wanderer_run(struct Room *room, struct Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}

/* Walks. At the end of the way it waits for one of four times and picks the next one; near the bros it only
 * walks on the spot. */
static void wanderer_walk(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    u8 moving = enemy_move_step_4(enemy);

    if (enemy_bros_in_reach(room, enemy, 0) != 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
    }
    else if (moving == 0)
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
        enemy->speedY = moving;
        enemy->speedX = moving;
        steps->now = enemy_wait;
        steps->afterWait = wanderer_pick_way;
    }
}
