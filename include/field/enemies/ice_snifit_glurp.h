#ifndef GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H
#define GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H

#include "global.h"

class Enemy;
struct EnemySteps;
class FieldObj;
class Room;

void glurp_start(Room *room, Enemy *enemy);

void enemy_mode_42_noop(Room *room, Enemy *enemy);

void ice_snifit_start_standing(Room *room, Enemy *enemy);
void ice_snifit_start(Room *room, Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H */
