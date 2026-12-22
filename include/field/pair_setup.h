#ifndef GUARD_FIELD_PAIR_SETUP_H
#define GUARD_FIELD_PAIR_SETUP_H

#include "global.h"

struct Room;

/* Reset, frame shift and target probe for the pair's sub-parts, and the A1/B2 state step. */

void bros_start_surf(struct Room *obj);
void bros_ready_surf(struct Room *obj);
void bros_surf_into_whirlpool(struct Room *obj, u8 flag);
void bros_end_surf(struct Room *obj);
void bros_step_surf(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_SETUP_H */
