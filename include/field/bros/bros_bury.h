#ifndef GUARD_FIELD_BROS_BROS_BURY_H
#define GUARD_FIELD_BROS_BROS_BURY_H

#include "global.h"

struct FieldObj;
struct Room;

void bros_start_bury(struct Room *room);

void bro_dig_out(struct Room *room, struct FieldObj *bro);
void bros_start_buried_jump(struct Room *room);
void bros_step_bury(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_BURY_H */
