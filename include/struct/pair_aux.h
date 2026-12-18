#ifndef GUARD_STRUCT_PAIR_AUX_H
#define GUARD_STRUCT_PAIR_AUX_H

#include "global.h"

/* The helper sprite attached to a part (PairSub.attached36C). */
struct PairAux
{
    u8 filler0[0x12 - 0x0];
    u8 flags12;
    u8 filler13[0x16 - 0x13];
    u16 kind16;
    u8 filler18[0x21 - 0x18];
    u8 unk21;
};

#endif // GUARD_STRUCT_PAIR_AUX_H
