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

struct Room;
struct FieldObj;

#define SPINY_ANIM_SPIN 4 /* drawn in its shell; 0 to 3: walks, one for each side */

static void spiny_chase(struct Room *room, struct Enemy *enemy);
static void spiny_enter_wander(struct Room *room, struct Enemy *enemy);
static void spiny_enter_chase(struct Room *room, struct Enemy *enemy);
static void spiny_dash(struct Room *room, struct Enemy *enemy);

/* Wanders until the active bro is in its sight. */
static void spiny_wander(struct Room *room, struct Enemy *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (room->find_able_bro(&broIndex))
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = *(room->entries + broIndex);
        const struct SpinyParams *params = enemy->ai.rec;

        box[BOX_LEFT] = CELL_PIXELS(params->sight.left);
        box[BOX_AHEAD] = CELL_PIXELS(params->sight.ahead);
        box[BOX_ABOVE] = CELL_PIXELS(params->sight.above);
        box[BOX_RIGHT] = CELL_PIXELS(params->sight.right);
        box[BOX_BEHIND] = CELL_PIXELS(params->sight.behind);
        box[BOX_BELOW] = CELL_PIXELS(params->sight.below);

        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            enemy->ai.state = spiny_enter_chase;
            enemy->ai.nextState = spiny_chase;
        }
    }
}

/* Turns to the bro. Once ready it dashes if they are close enough (attack), else it goes back to
 * wandering. */
static void spiny_chase(struct Room *room, struct Enemy *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct EnemySteps *steps = &enemy->ai.steps;
    u8 broIndex;

    steps->now(room, enemy, steps);
    if (!enemy->ai.ready)
        return;

    if (room->find_able_bro(&broIndex))
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = *(room->entries + broIndex);
        const s8 *edge = &((const struct SpinyParams *)enemy->ai.rec)->attack.left;

        box[BOX_LEFT] = CELL_PIXELS(*edge);
        edge++;
        box[BOX_AHEAD] = CELL_PIXELS(*edge);
        edge++;
        box[BOX_ABOVE] = CELL_PIXELS(*edge);
        edge++;
        box[BOX_RIGHT] = CELL_PIXELS(*edge);
        edge++;
        box[BOX_BEHIND] = CELL_PIXELS(*edge);
        edge++;
        box[BOX_BELOW] = CELL_PIXELS(*edge);

        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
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

/* Behaviour 25: a Spiny that dashes at the bros. */
void spiny_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    spiny_enter_wander(room, enemy);
}

static void spiny_enter_wander(struct Room *room, struct Enemy *enemy)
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
static void spiny_enter_chase(struct Room *room, struct Enemy *enemy)
{
    enemy_load_wander(enemy, OFFSET_OF(struct SpinyParams, chaseGroups) / 2);
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->set_dir_anim(SPINY_ANIM_SPIN, 0);
    enemy->ai.state(room, enemy);
}

/* Dashes until the move is over or something stops it. */
static void spiny_dash(struct Room *room, struct Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.ready || (enemy->ai.bit2 & enemy->ai.bit3))
        enemy->ai.state = enemy->ai.nextState;
}
