#ifndef GUARD_FIELD_PAIR_FRAME4_STEP_H
#define GUARD_FIELD_PAIR_FRAME4_STEP_H

#include "global.h"

struct PairObj;

/* Frame-4 step of the pair and the start of its state 0x3B. */

void pair_frame4_step(struct PairObj *obj);
void pair_start_state_3b(struct PairObj *obj);

#endif /* GUARD_FIELD_PAIR_FRAME4_STEP_H */
