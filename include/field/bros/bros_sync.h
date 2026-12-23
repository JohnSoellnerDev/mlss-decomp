#ifndef GUARD_FIELD_BROS_BROS_SYNC_H
#define GUARD_FIELD_BROS_BROS_SYNC_H

#include "global.h"

struct Room;

void bros_start_sync(struct Room *room);
void bros_step_sync(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_SYNC_H */
