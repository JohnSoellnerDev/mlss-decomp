#ifndef GUARD_FIELD_PAIR_STEPS_H
#define GUARD_FIELD_PAIR_STEPS_H

#include "global.h"

struct Room;
struct FieldObj;

/* The update of the bros while they do something together, with the high jump, the water that Mario drinks
 * and spits, and the start of the spin jump. */

void bros_update(struct Room *obj);
void bros_end_pair_move(struct Room *pair, u32 phase, u32 snapStuck);
void bros_check_buttons(struct Room *obj);
void bro_resolve_room_contacts(struct Room *obj, struct FieldObj *sub);
void bros_start_high_jump(struct Room *obj);
void bros_step_high_jump(struct Room *obj);
void bros_start_spray(struct Room *obj);
void bros_start_spit(struct Room *obj);
void bros_start_spit_out(struct Room *obj);
void bro_start_spit_out(struct Room *pair, struct FieldObj *sub);
u32 bros_shot_state(struct Room *pair);
void bros_step_water(struct Room *obj);
void bros_start_spin_jump(struct Room *obj);
void bros_spin_onto_peg(struct Room *obj);
void bros_spin_into_whirl(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_STEPS_H */
