#ifndef GUARD_FIELD_PAIR_MOVES_H
#define GUARD_FIELD_PAIR_MOVES_H

#include "global.h"

struct Room;
struct FieldObj;

/* Pair move starts for states 0x3B to 0x51, the pair jump step and the B-part climb states. */

void pair_sub_jump_state_3e(struct Room *obj, struct FieldObj *sub);
void pair_b_jump_onto_a_40(struct Room *obj);
void pair_state_step(struct Room *obj);
void pair_switch_active_part(struct Room *obj, struct FieldObj *sub);
void pair_part_start_move(struct Room *pair, struct FieldObj *part);
void set_sub_pair_state_49(struct Room *obj);
void pair_b_jump_onto_a_51(struct Room *obj);
void pair_state_a_49_4c(struct Room *obj);
void pair_b_hop_off_a_56(struct Room *obj);
void pair_b_state_step(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_MOVES_H */
