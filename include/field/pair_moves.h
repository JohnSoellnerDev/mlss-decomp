#ifndef GUARD_FIELD_PAIR_MOVES_H
#define GUARD_FIELD_PAIR_MOVES_H

#include "global.h"

struct PairObj;
struct PairPart;
struct PairSub;

/* Pair move starts for states 0x3B to 0x51, the pair jump step and the B-part climb states. */

void sub_08033BAC(struct PairObj *obj, struct PairSub *sub);
void sub_08033E44(struct PairObj *obj);
void pair_state_step(struct PairObj *obj);
void sub_08034710(struct PairObj *obj, struct PairPart *sub);
void sub_08034884(struct PairObj *pair, struct PairPart *part);
void set_sub_pair_state_49(struct PairObj *obj);
void sub_08034A70(struct PairObj *obj);
void pair_state_a_49_4c(struct PairObj *obj);
void sub_08034FFC(struct PairObj *obj);
void pair_b_state_step(struct PairObj *obj);

#endif /* GUARD_FIELD_PAIR_MOVES_H */
