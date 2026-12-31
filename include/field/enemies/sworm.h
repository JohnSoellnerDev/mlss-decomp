#ifndef GUARD_FIELD_ENEMIES_SWORM_H
#define GUARD_FIELD_ENEMIES_SWORM_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void hoverer_look(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
void sworm_start(struct Room *room, struct Enemy *enemy);
void hoverer_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_SWORM_H */
