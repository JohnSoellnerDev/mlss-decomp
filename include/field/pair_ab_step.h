#ifndef GUARD_FIELD_PAIR_AB_STEP_H
#define GUARD_FIELD_PAIR_AB_STEP_H

#include "global.h"

struct Room;

/* Mini Mario: Luigi shrinks him with the hammer, he grows again, and Luigi jumps on him. */

void bros_start_resize(struct Room *obj);
void bros_start_mini_jump(struct Room *obj);
void bros_step_mini(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_AB_STEP_H */
