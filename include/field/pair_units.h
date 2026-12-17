#ifndef GUARD_FIELD_PAIR_UNITS_H
#define GUARD_FIELD_PAIR_UNITS_H

#include "global.h"

struct PairObj;
struct PairSub;

/* Pair unit setup: scripted poses, unit jumps and moves, and release of a unit's OAM blocks. */

void pair_sub_load_record(struct PairObj *owner, struct PairSub *unit);
void setup_sub_unit(struct PairObj *obj, struct PairSub *brother);
void set_unit_table_flags(struct PairObj *obj, struct PairSub *unit);
void setup_unit_move(struct PairObj *obj, struct PairSub *unit);
void setup_pair_move_58(struct PairObj *obj);
void init_sub_unit_table(struct PairObj *obj, struct PairSub *unit);
void release_unit(struct PairObj *obj, struct PairSub *unit);

#endif /* GUARD_FIELD_PAIR_UNITS_H */
