#ifndef GUARD_FIELD_PAIR_SETUP_H
#define GUARD_FIELD_PAIR_SETUP_H

#include "global.h"

struct Room;

/* Surfing on Luigi. */

void bros_start_surf(struct Room *obj);
void bros_ready_surf(struct Room *obj);
void bros_surf_into_whirlpool(struct Room *obj, u8 leavesRoom);
void bros_end_surf(struct Room *obj);
void bros_step_surf(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_SETUP_H */
