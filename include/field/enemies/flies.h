#ifndef GUARD_FIELD_ENEMIES_FLIES_H
#define GUARD_FIELD_ENEMIES_FLIES_H

#include "global.h"

class Enemy;
struct EnemySteps;
class FieldObj;
class Room;

void super_fly_start(Room *room, Enemy *enemy);
void fighter_fly_start(Room *room, Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_FLIES_H */
