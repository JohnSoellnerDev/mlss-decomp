#ifndef GUARD_FIELD_BROS_BROS_UPDATE_H
#define GUARD_FIELD_BROS_BROS_UPDATE_H

#include "global.h"

struct FieldObj;
struct Room;

void bros_set_pair_move(struct Room *room, u32 mode, u32 unstick);
void back_bro_update_slowdown(struct Room *room);
void bros_update_exhausted(struct Room *room);
void bros_step_walking(struct Room *room);
void bro_step_collisions(struct Room *room, struct FieldObj *bro);

#endif /* GUARD_FIELD_BROS_BROS_UPDATE_H */
