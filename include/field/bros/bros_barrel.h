#ifndef GUARD_FIELD_BROS_BROS_BARREL_H
#define GUARD_FIELD_BROS_BROS_BARREL_H

#include "global.h"

struct FieldObj;
struct Room;

void bro_enter_barrel(struct Room *room, struct FieldObj *bro);
void bro_break_barrel(struct Room *room, struct FieldObj *bro);
void bros_start_barrel_hammer(struct Room *room);
void bros_start_barrel_mount(struct Room *room);
void bros_step_barrel(struct Room *room);
void bros_start_barrel_dismount(struct Room *room);
void bros_step_barrel_ride(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_BARREL_H */
