#ifndef GUARD_FIELD_PAIR_AB_STEP_H
#define GUARD_FIELD_PAIR_AB_STEP_H

#include "global.h"

struct Room;

/* Mini Mario: Luigi shrinks him with the hammer, he grows again, and Luigi jumps on him. */

void bros_start_resize(struct Room *room);
void bros_start_mini_jump(struct Room *room);
void bros_step_mini(struct Room *room);

#endif /* GUARD_FIELD_PAIR_AB_STEP_H */
