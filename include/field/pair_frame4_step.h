#ifndef GUARD_FIELD_PAIR_FRAME4_STEP_H
#define GUARD_FIELD_PAIR_FRAME4_STEP_H

#include "global.h"

struct Room;

/* Frame-4 step of the pair and the start of its state 0x3B. */

void bros_step_spin_jump(struct Room *obj);
void bros_start_bury(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_FRAME4_STEP_H */
