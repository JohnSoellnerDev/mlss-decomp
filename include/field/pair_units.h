#ifndef GUARD_FIELD_PAIR_UNITS_H
#define GUARD_FIELD_PAIR_UNITS_H

#include "global.h"

struct Room;
struct FieldObj;

/* Pair unit setup: scripted poses, unit jumps and moves, and release of a unit's OAM blocks. */

void bro_step_regrow(struct Room *owner, struct FieldObj *unit);
void bro_dig_out_for_battle(struct Room *obj, struct FieldObj *brother);
void bro_regrow_for_battle(struct Room *obj, struct FieldObj *unit);
void bro_break_barrel_for_battle(struct Room *obj, struct FieldObj *unit);
void bros_break_barrel_for_battle(struct Room *obj);
void bro_spit_out_for_battle(struct Room *obj, struct FieldObj *unit);
void bro_drop_technique(struct Room *obj, struct FieldObj *unit);

#endif /* GUARD_FIELD_PAIR_UNITS_H */
