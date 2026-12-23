#ifndef GUARD_FIELD_BROS_BROS_PAIR_MOVE_H
#define GUARD_FIELD_BROS_BROS_PAIR_MOVE_H

#include "global.h"

struct FieldObj;
struct Room;

void bros_update(struct Room *room);
void bros_end_pair_move(struct Room *room, u32 miniOnly, u32 unstick);
void bros_check_buttons(struct Room *room);
void bro_resolve_room_contacts(struct Room *room, struct FieldObj *bro);

#endif /* GUARD_FIELD_BROS_BROS_PAIR_MOVE_H */
