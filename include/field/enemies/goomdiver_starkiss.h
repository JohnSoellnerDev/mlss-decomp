#ifndef GUARD_FIELD_ENEMIES_GOOMDIVER_STARKISS_H
#define GUARD_FIELD_ENEMIES_GOOMDIVER_STARKISS_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void goomdiver_start(struct Room *room, struct Enemy *enemy);

void starkiss_start(struct Room *room, struct Enemy *enemy);

void cheep_cheep_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_GOOMDIVER_STARKISS_H */
