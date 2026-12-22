#ifndef GUARD_FIELD_PAIR_STATE_80_8F_H
#define GUARD_FIELD_PAIR_STATE_80_8F_H

#include "global.h"

struct Room;

/* Pair starts for states 0x80 and 0x88 and the B-part ramp steps for states 0x80 to 0x8F. */

void bros_start_squash(struct Room *obj);
void bros_step_squash(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_STATE_80_8F_H */
