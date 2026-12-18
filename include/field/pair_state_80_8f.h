#ifndef GUARD_FIELD_PAIR_STATE_80_8F_H
#define GUARD_FIELD_PAIR_STATE_80_8F_H

#include "global.h"

struct PairObj;

/* Pair starts for states 0x80 and 0x88 and the B-part ramp steps for states 0x80 to 0x8F. */

void pair_state_80_start(struct PairObj *obj);
void pair_b_state_80_8f(struct PairObj *obj);

#endif /* GUARD_FIELD_PAIR_STATE_80_8F_H */
