#ifndef GUARD_FIELD_PAIR_MOVES_H
#define GUARD_FIELD_PAIR_MOVES_H

#include "global.h"

struct Room;
struct FieldObj;

/* Luigi under the ground and in a barrel: getting in and out, and what Mario does meanwhile. */

void bro_dig_out(struct Room *room, struct FieldObj *bro);
void bros_start_buried_jump(struct Room *room);
void bros_step_bury(struct Room *room);
void bro_enter_barrel(struct Room *room, struct FieldObj *bro);
void bro_break_barrel(struct Room *room, struct FieldObj *bro);
void bros_start_barrel_hammer(struct Room *room);
void bros_start_barrel_mount(struct Room *room);
void bros_step_barrel(struct Room *room);
void bros_start_barrel_dismount(struct Room *room);
void bros_step_barrel_ride(struct Room *room);

#endif /* GUARD_FIELD_PAIR_MOVES_H */
