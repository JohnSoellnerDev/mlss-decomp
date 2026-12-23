#ifndef GUARD_FIELD_BROS_BROS_SURF_H
#define GUARD_FIELD_BROS_BROS_SURF_H

#include "global.h"

struct Room;

void bros_start_surf(struct Room *room);
void bros_ready_surf(struct Room *room);
void bros_surf_into_whirlpool(struct Room *room, u8 leavesRoom);
void bros_end_surf(struct Room *room);
void bros_step_surf(struct Room *room);

void bros_stop_surf(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_SURF_H */
