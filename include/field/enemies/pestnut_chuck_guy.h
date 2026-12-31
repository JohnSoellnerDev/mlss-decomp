#ifndef GUARD_FIELD_ENEMIES_PESTNUT_CHUCK_GUY_H
#define GUARD_FIELD_ENEMIES_PESTNUT_CHUCK_GUY_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void chuck_guy_start(struct Room *room, struct Enemy *enemy);

void pestnut_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_PESTNUT_CHUCK_GUY_H */
