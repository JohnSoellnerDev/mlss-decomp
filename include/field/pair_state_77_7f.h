#ifndef GUARD_FIELD_PAIR_STATE_77_7F_H
#define GUARD_FIELD_PAIR_STATE_77_7F_H

#include "global.h"

struct Room;

/* Pair start for state 0x77 and the push and carry states 0x77 to 0x7F. */

void bros_start_sync(struct Room *obj);
void bros_step_sync(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_STATE_77_7F_H */
