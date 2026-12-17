#ifndef GUARD_FIELD_PAIR_STEPS_H
#define GUARD_FIELD_PAIR_STEPS_H

#include "global.h"

struct PairObj;
struct PairSub;

/* Pair state starts for jump, lift, slot and climb states, with the pair tick and its layer helpers. */

void obj_pair_tick(struct PairObj *obj);
void pair_kind8_step(struct PairObj *pair, u32 phase, u32 snapStuck);
void update_sub_pair_layers(struct PairObj *obj);
void pair_call_entry_routine(struct PairObj *obj, struct PairSub *sub);
void pair_start_state_10(struct PairObj *obj);
void pair_b_state_10_1c(struct PairObj *obj);
void pair_start_state_2e(struct PairObj *obj);
void pair_start_state_37(struct PairObj *obj);
void pair_start_state_3a(struct PairObj *obj);
void pair_sub_state_3a(struct PairObj *pair, struct PairSub *sub);
u32 pair_slot_kind(struct PairObj *pair);
void pair_state_2e_3a(struct PairObj *obj);
void pair_start_state_1d(struct PairObj *obj);
void pair_start_state_27(struct PairObj *obj);
void pair_start_state_2a(struct PairObj *obj);

#endif /* GUARD_FIELD_PAIR_STEPS_H */
