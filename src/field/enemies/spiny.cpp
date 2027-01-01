/* The Spiny on the map. */

#include "global.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/spiny.h"
#include "field/obj_state.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/room.h"

class Room;
class FieldObj;

#define SPINY_ANIM_SPIN 4 /* drawn in its shell; 0 to 3: walks, one for each side */

static void spiny_chase(Room *room, Enemy *enemy);
static void spiny_enter_wander(Room *room, Enemy *enemy);
static void spiny_enter_chase(Room *room, Enemy *enemy);
static void spiny_dash(Room *room, Enemy *enemy);

/* Wanders until the active bro is in its sight. */
static void spiny_wander(Room *room, Enemy *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (room->find_able_bro(&broIndex))
    {
        s16 box[BOX_SIZE];
        FieldObj *bro = *(room->entries + broIndex);
        const SpinyParams *params = enemy->ai.tables[AI_PARAMS];

        box[BOX_LEFT] = params->sight.left * 16;
        box[BOX_AHEAD] = params->sight.ahead * 16;
        box[BOX_ABOVE] = params->sight.above * 16;
        box[BOX_RIGHT] = params->sight.right * 16;
        box[BOX_BEHIND] = params->sight.behind * 16;
        box[BOX_BELOW] = params->sight.below * 16;

        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            enemy->ai.state = spiny_enter_chase;
            enemy->ai.nextState = spiny_chase;
        }
    }
}

/* Turns to the bro. Once ready it dashes if they are close enough (attack), else it goes back to
 * wandering. */
static void spiny_chase(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    EnemySteps *steps = &ai->steps;
    u8 broIndex;

    /* the current step runs first; the attack is only checked once the Spiny is ready */
    steps->now(room, enemy, steps);
    if (!ai->ready)
        return;

    if (room->find_able_bro(&broIndex))
    {
        s16 box[BOX_SIZE];
        FieldObj *bro = *(room->entries + broIndex);
        const SpinyParams *params = ai->tables[AI_PARAMS];
        const s8 *edge = &params->attack.left;

        /* the attack box is read from the params: six edges, in tiles */
        box[BOX_LEFT] = *edge * 16;
        edge++;
        box[BOX_AHEAD] = *edge * 16;
        edge++;
        box[BOX_ABOVE] = *edge * 16;

        edge++;
        box[BOX_RIGHT] = *edge * 16;
        edge++;
        box[BOX_BEHIND] = *edge * 16;
        edge++;
        box[BOX_BELOW] = *edge * 16;

        /* the bro is in sight of the attack box: the dash starts */
        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            ai->state = spiny_dash;
            ai->nextState = spiny_enter_wander;
            steps->now = enemy_start_dash;
            ai->steps.next = enemy_start_dash;
            return;
        }
    }

    ai->state = spiny_enter_wander;
}

/* Behaviour 25: a Spiny that dashes at the bros. */
void spiny_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    spiny_enter_wander(room, enemy);
}

static void spiny_enter_wander(Room *room, Enemy *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->ai.state = spiny_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    spiny_wander(room, enemy);
}

/* Loads the parameters of the chase and changes to ai.nextState. */
static void spiny_enter_chase(Room *room, Enemy *enemy)
{
    enemy_load_wander(enemy, SPINY_CHASE);
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->set_dir_anim(SPINY_ANIM_SPIN, 0);
    enemy->ai.state(room, enemy);
}

/* Dashes until the move is over or something stops it. */
static void spiny_dash(Room *room, Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.ready || (enemy->ai.bit2 & enemy->ai.bit3))
        enemy->ai.state = enemy->ai.nextState;
}
