#ifndef GUARD_FIELD_BROS_BROS_BURN_H
#define GUARD_FIELD_BROS_BROS_BURN_H

#include "global.h"

struct Room;

void bros_start_burn(struct Room *room);
void bros_start_zap(struct Room *room);
void bros_step_burn(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_BURN_H */
