#ifndef GUARD_FIELD_PAIR_STATE_4D_64_H
#define GUARD_FIELD_PAIR_STATE_4D_64_H

#include "global.h"

struct Room;

/* Firebrand or Thunderhand on a brother in a barrel or on mini Mario: it is charged and let go but does
 * nothing. */

void bros_start_hand_no_effect(struct Room *room);
void bros_step_hand_no_effect(struct Room *room);

#endif /* GUARD_FIELD_PAIR_STATE_4D_64_H */
