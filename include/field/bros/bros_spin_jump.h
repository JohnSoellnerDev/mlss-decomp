#ifndef GUARD_FIELD_BROS_BROS_SPIN_JUMP_H
#define GUARD_FIELD_BROS_BROS_SPIN_JUMP_H

#include "global.h"

struct Room;

void bros_start_spin_jump(struct Room *room);
void bros_spin_onto_peg(struct Room *room);
void bros_spin_into_whirl(struct Room *room);

void bros_step_spin_jump(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_SPIN_JUMP_H */
