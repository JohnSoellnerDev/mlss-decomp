#ifndef GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H
#define GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void glurp_start(struct Room *room, struct Enemy *enemy);

void enemy_mode_42_noop(void);

void ice_snifit_start_standing(struct Room *room, struct Enemy *enemy);
void ice_snifit_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H */
