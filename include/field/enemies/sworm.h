#ifndef GUARD_FIELD_ENEMIES_SWORM_H
#define GUARD_FIELD_ENEMIES_SWORM_H

#include "global.h"

class Enemy;
struct EnemySteps;
class FieldObj;
class Room;

void hoverer_look(Room *room, Enemy *enemy, EnemySteps *steps);
void sworm_start(Room *room, Enemy *enemy);
void hoverer_start(Room *room, Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_SWORM_H */
