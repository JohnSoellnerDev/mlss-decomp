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

/* Wanders until the active bro is in its sight. */
void spiny_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    if (room_find_able_bro(room, &broIndex))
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

/* Turns to the bro. Once ready it dashes if they are close enough (attack), else it goes back to
 * wandering. */
void spiny_chase(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct EnemySteps *steps = &enemy->ai.steps;
    u8 broIndex;

    steps->now(room, enemy, steps);
    if (!enemy->ai.ready)
        return;

    if (room_find_able_bro(room, &broIndex))
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = room_entry(room, broIndex);
        const s8 *edge = &ENEMY_PARAMS(&enemy->ai, SpinyParams)->attack.left;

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
    if (enemy->ai.ready || (AI_STOPPED_X(&enemy->ai) & AI_STOPPED_Y(&enemy->ai)))
        enemy->ai.state = enemy->ai.nextState;
}

/* Loads the parameters of the chase and changes to ai.nextState. */
void spiny_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, PARAM_INDEX(struct SpinyParams, chaseGroups));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, SPINY_ANIM_SPIN, 0);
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
