#ifndef GUARD_FIELD_PAIR_SETUP_H
#define GUARD_FIELD_PAIR_SETUP_H

#include "global.h"

struct PairObj;

/* Reset, frame shift and target probe for the pair's sub-parts, and the A1/B2 state step. */

void reset_sub_pair(struct PairObj *obj);
void shift_sub_pair_frames(struct PairObj *obj);
void probe_sub_pair_target(struct PairObj *obj, u8 flag);
void clear_sub_pair(struct PairObj *obj);
void pair_state_a1_b2_step(struct PairObj *obj);

#endif /* GUARD_FIELD_PAIR_SETUP_H */
