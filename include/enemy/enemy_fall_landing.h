#ifndef GUARD_ENEMY_ENEMY_FALL_LANDING_H
#define GUARD_ENEMY_ENEMY_FALL_LANDING_H

#include "global.h"
#include "struct/map_units.h"
#include "struct/vtable.h"

struct FieldObj;
struct EnemySteps;
struct Room;

/* The Blooper and the enemy that drifts, with their copies of the move helpers of enemy_motion.c. */

/* How high the drifters rise while they wander, and how fast they go up and sideways */
#define DRIFTER_HEIGHT PIXELS(108)
#define DRIFTER_WANDER_SPEED 0x200

#define DRIFTER_START_MOVE(obj)             \
    do                                      \
    {                                       \
        (obj)->state = OBJ_STATE_TURN_PLAY; \
        (obj)->ai.ready = 0;                \
        (obj)->ai.busy = 1;                 \
    } while (0)

void blooper_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void blooper_rise_and_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void blooper_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_run_unused(struct Room *room, struct FieldObj *enemy);
void drifter_check_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_run(struct Room *room, struct FieldObj *enemy);
void drifter_start_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

#endif /* GUARD_ENEMY_ENEMY_FALL_LANDING_H */
