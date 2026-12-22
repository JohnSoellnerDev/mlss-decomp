#ifndef GUARD_FIELD_PAIR_MOVES_H
#define GUARD_FIELD_PAIR_MOVES_H

#include "global.h"

struct Room;
struct FieldObj;

/* Luigi under the ground and in a barrel: getting in and out, and what Mario does meanwhile. */

void bro_dig_out(struct Room *obj, struct FieldObj *sub);
void bros_start_buried_jump(struct Room *obj);
void bros_step_bury(struct Room *obj);
void bro_enter_barrel(struct Room *obj, struct FieldObj *sub);
void bro_break_barrel(struct Room *pair, struct FieldObj *part);
void bros_start_barrel_hammer(struct Room *obj);
void bros_start_barrel_mount(struct Room *obj);
void bros_step_barrel(struct Room *obj);
void bros_start_barrel_dismount(struct Room *obj);
void bros_step_barrel_ride(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_MOVES_H */
