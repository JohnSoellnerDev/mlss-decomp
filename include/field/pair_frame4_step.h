#ifndef GUARD_FIELD_PAIR_FRAME4_STEP_H
#define GUARD_FIELD_PAIR_FRAME4_STEP_H

#include "global.h"

struct Room;

/* Frame-4 step of the pair and the start of its state 0x3B. */

void pair_frame4_step(struct Room *obj);
void pair_start_state_3b(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_FRAME4_STEP_H */
