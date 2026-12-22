#ifndef GUARD_FIELD_PAIR_STATE_90_9F_H
#define GUARD_FIELD_PAIR_STATE_90_9F_H

#include "global.h"

struct Room;

/* Pair linked-part setup and the B-part sequence for states 0x90 to 0x9F. */

void bros_start_burn(struct Room *obj);
void bros_start_zap(struct Room *obj);
void bros_step_burn(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_STATE_90_9F_H */
