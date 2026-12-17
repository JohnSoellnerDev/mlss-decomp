#ifndef GUARD_FIELD_PAIR_STATE_4D_64_H
#define GUARD_FIELD_PAIR_STATE_4D_64_H

#include "global.h"

struct PairObj;

/* Pair starts for states 0x61 and 0x4D and the timed join of B onto A. */

void init_sub_pair(struct PairObj *obj);
void pair_b_state_4d_64_step(struct PairObj *pair);

#endif /* GUARD_FIELD_PAIR_STATE_4D_64_H */
