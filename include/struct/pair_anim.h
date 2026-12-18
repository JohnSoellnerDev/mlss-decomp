#ifndef GUARD_STRUCT_PAIR_ANIM_H
#define GUARD_STRUCT_PAIR_ANIM_H

#include "global.h"

struct PairAnim
{
    u8 filler0[0x10 - 0x0];
    struct PairAnimSrc *src10;
};

#endif // GUARD_STRUCT_PAIR_ANIM_H
