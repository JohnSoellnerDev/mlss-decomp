#ifndef GUARD_FIELD_PAIR_STATE_80_8F_H
#define GUARD_FIELD_PAIR_STATE_80_8F_H

#include "global.h"

struct Room;

/* Pair starts for states 0x80 and 0x88 and the B-part ramp steps for states 0x80 to 0x8F. */

void pair_state_80_start(struct Room *obj);
void pair_b_state_80_8f(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_STATE_80_8F_H */
