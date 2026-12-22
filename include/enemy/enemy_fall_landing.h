#ifndef GUARD_ENEMY_ENEMY_FALL_LANDING_H
#define GUARD_ENEMY_ENEMY_FALL_LANDING_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct Room;

/* Enemy lunge and fall states: the fall that ends in a landing, the hop to a partner and the per-frame
 * draw flags. */

void blooper_start_rise(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void blooper_rise_and_sink(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void blooper_start_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void blooper_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void drifter_run_unused(struct Room *room, struct FieldObj *enemy);
void drifter_check_reach(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void drifter_start_sink_unused(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void drifter_sink_unused(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void drifter_start_chase_unused(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void drifter_run(struct Room *room, struct FieldObj *enemy);
void drifter_start_sink(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);

#endif /* GUARD_ENEMY_ENEMY_FALL_LANDING_H */
