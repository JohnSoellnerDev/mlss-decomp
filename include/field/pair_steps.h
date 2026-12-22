#ifndef GUARD_FIELD_PAIR_STEPS_H
#define GUARD_FIELD_PAIR_STEPS_H

#include "global.h"

struct Room;
struct FieldObj;

/* Pair state starts for jump, lift, slot and climb states, with the pair tick and its layer helpers. */

void obj_pair_tick(struct Room *obj);
void pair_kind8_step(struct Room *pair, u32 phase, u32 snapStuck);
void update_sub_pair_layers(struct Room *obj);
void pair_call_entry_routine(struct Room *obj, struct FieldObj *sub);
void pair_start_state_10(struct Room *obj);
void pair_b_state_10_1c(struct Room *obj);
void pair_start_state_2e(struct Room *obj);
void pair_start_state_37(struct Room *obj);
void pair_start_state_3a(struct Room *obj);
void pair_sub_state_3a(struct Room *pair, struct FieldObj *sub);
u32 pair_slot_kind(struct Room *pair);
void pair_state_2e_3a(struct Room *obj);
void pair_start_state_1d(struct Room *obj);
void pair_start_state_27(struct Room *obj);
void pair_start_state_2a(struct Room *obj);

#endif /* GUARD_FIELD_PAIR_STEPS_H */
