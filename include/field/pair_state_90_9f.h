#ifndef GUARD_FIELD_PAIR_STATE_90_9F_H
#define GUARD_FIELD_PAIR_STATE_90_9F_H

#include "global.h"

struct Room;

/* Pair linked-part setup and the B-part sequence for states 0x90 to 0x9F. */

void pair_state_90_start(struct Room *obj);
void pair_start_linked_parts(struct Room *obj);
void pair_b_state_90_9f_step(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_STATE_90_9F_H */
