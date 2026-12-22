#ifndef GUARD_FIELD_PAIR_UNITS_H
#define GUARD_FIELD_PAIR_UNITS_H

#include "global.h"

struct Room;
struct FieldObj;

/* Pair unit setup: scripted poses, unit jumps and moves, and release of a unit's OAM blocks. */

void pair_sub_load_record(struct Room *owner, struct FieldObj *unit);
void setup_sub_unit(struct Room *obj, struct FieldObj *brother);
void set_unit_table_flags(struct Room *obj, struct FieldObj *unit);
void setup_unit_move(struct Room *obj, struct FieldObj *unit);
void setup_pair_move_58(struct Room *obj);
void init_sub_unit_table(struct Room *obj, struct FieldObj *unit);
void release_unit(struct Room *obj, struct FieldObj *unit);

#endif /* GUARD_FIELD_PAIR_UNITS_H */
