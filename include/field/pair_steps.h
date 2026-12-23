#ifndef GUARD_FIELD_PAIR_STEPS_H
#define GUARD_FIELD_PAIR_STEPS_H

#include "global.h"

struct Room;
struct FieldObj;

/* The update of the bros while they do something together, with the high jump, the water that Mario drinks
 * and spits, and the start of the spin jump. */

void bros_update(struct Room *room);
void bros_end_pair_move(struct Room *room, u32 miniOnly, u32 unstick);
void bros_check_buttons(struct Room *room);
void bro_resolve_room_contacts(struct Room *room, struct FieldObj *bro);
void bros_start_high_jump(struct Room *room);
void bros_step_high_jump(struct Room *room);
void bros_start_spray(struct Room *room);
void bros_start_spit(struct Room *room);
void bros_start_spit_out(struct Room *room);
void bro_start_spit_out(struct Room *room, struct FieldObj *bro);
u32 bros_shot_state(struct Room *room);
void bros_step_water(struct Room *room);
void bros_start_spin_jump(struct Room *room);
void bros_spin_onto_peg(struct Room *room);
void bros_spin_into_whirl(struct Room *room);

#endif /* GUARD_FIELD_PAIR_STEPS_H */
