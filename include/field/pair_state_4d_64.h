#ifndef GUARD_FIELD_PAIR_STATE_4D_64_H
#define GUARD_FIELD_PAIR_STATE_4D_64_H

#include "global.h"

struct Room;

/* Pair starts for states 0x61 and 0x4D and the timed join of B onto A. */

void bros_start_hand_no_effect(struct Room *obj);
void bros_step_hand_no_effect(struct Room *pair);

#endif /* GUARD_FIELD_PAIR_STATE_4D_64_H */
