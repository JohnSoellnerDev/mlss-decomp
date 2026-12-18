#ifndef GUARD_STRUCT_CELL_ATTR_H
#define GUARD_STRUCT_CELL_ATTR_H

#include "global.h"

/* The map cell under a part (PairSub.attr224). */
struct CellAttr
{
    u8 lo7 : 7;
    u8 b7 : 1;
    u32 n8 : 4;
    u32 n12 : 4;
    u32 n16 : 4;
    u32 n20 : 4;
    u32 hi : 8;
};

#endif // GUARD_STRUCT_CELL_ATTR_H
