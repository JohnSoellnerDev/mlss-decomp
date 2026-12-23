#ifndef GUARD_FIELD_BROS_BROS_WATER_H
#define GUARD_FIELD_BROS_BROS_WATER_H

#include "global.h"

struct FieldObj;
struct Room;

void bros_start_spray(struct Room *room);
void bros_start_spit(struct Room *room);
void bros_start_spit_out(struct Room *room);
void bro_start_spit_out(struct Room *room, struct FieldObj *bro);
u32 bros_shot_state(struct Room *room);
void bros_step_water(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_WATER_H */
