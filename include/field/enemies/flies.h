#ifndef GUARD_FIELD_ENEMIES_FLIES_H
#define GUARD_FIELD_ENEMIES_FLIES_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void fly_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void super_fly_wander(struct Room *room, struct FieldObj *enemy);
void super_fly_chase(struct Room *room, struct FieldObj *enemy);
void super_fly_enter_chase(struct Room *room, struct FieldObj *enemy);
void super_fly_enter_wander(struct Room *room, struct FieldObj *enemy);
void super_fly_start(struct Room *room, struct FieldObj *enemy);
void fly_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void fighter_fly_start(struct Room *room, struct FieldObj *enemy);
void super_fly_start_chase_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void fighter_fly_enter_wander(struct Room *room, struct FieldObj *enemy);

#endif /* GUARD_FIELD_ENEMIES_FLIES_H */
