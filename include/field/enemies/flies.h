#ifndef GUARD_FIELD_ENEMIES_FLIES_H
#define GUARD_FIELD_ENEMIES_FLIES_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void super_fly_start(struct Room *room, struct Enemy *enemy);
void fighter_fly_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_FLIES_H */
