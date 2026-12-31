#ifndef GUARD_FIELD_ENEMIES_BLOOPER_SAND_CHEEP_H
#define GUARD_FIELD_ENEMIES_BLOOPER_SAND_CHEEP_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"

struct Room;

/* How high the drifters rise while they wander, and how fast they go up and sideways */
#define DRIFTER_HEIGHT       (108 * ONE_PIXEL)
#define DRIFTER_WANDER_SPEED 0x200

void blooper_chase(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
void drifter_run_unused(struct Room *room, struct Enemy *enemy);

void buried_fish_chase_unused(struct Room *room, struct Enemy *enemy);

void buried_fish_start(struct Room *room, struct Enemy *enemy);

void hidden_blooper_start(struct Room *room, struct Enemy *enemy);

void drifter_start(struct Room *room, struct Enemy *enemy);

void blooper_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_BLOOPER_SAND_CHEEP_H */
