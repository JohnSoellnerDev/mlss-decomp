#ifndef GUARD_FIELD_PAIR_AB_STEP_H
#define GUARD_FIELD_PAIR_AB_STEP_H

#include "global.h"

struct Room;

/* Pair starts for states 0x59 and 0x65 and the B-part step for states 0x59 to 0x6A. */

void bros_start_resize(struct Room *obj);
void bros_start_mini_jump(struct Room *obj);
void bros_step_mini(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_AB_STEP_H */
