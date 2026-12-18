#ifndef GUARD_FIELD_PAIR_AB_STEP_H
#define GUARD_FIELD_PAIR_AB_STEP_H

#include "global.h"

struct Room;

/* Pair starts for states 0x59 and 0x65 and the B-part step for states 0x59 to 0x6A. */

void pair_ab_jump_start(struct Room *obj);
void pair_b_jump_to_a_65(struct Room *obj);
void pair_ab_step_59_6a(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_AB_STEP_H */
