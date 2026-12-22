#ifndef GUARD_ENEMY_ENEMY_FALL_LANDING_H
#define GUARD_ENEMY_ENEMY_FALL_LANDING_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct EnemySteps;
struct Room;

/* The Blooper and the enemy that drifts, with their copies of the move helpers of enemy_motion.c. */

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
