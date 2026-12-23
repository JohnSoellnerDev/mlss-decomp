#ifndef GUARD_FIELD_BROS_BROS_MINI_H
#define GUARD_FIELD_BROS_BROS_MINI_H

#include "global.h"

struct Room;

void bros_start_resize(struct Room *room);
void bros_start_mini_jump(struct Room *room);
void bros_step_mini(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_MINI_H */
