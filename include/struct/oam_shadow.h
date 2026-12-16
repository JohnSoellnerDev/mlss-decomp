#ifndef GUARD_STRUCT_OAM_SHADOW_H
#define GUARD_STRUCT_OAM_SHADOW_H

#include "global.h"

/* One entry of the OAM shadow at gSys + 0x80 (only the byte holding the priority is named). */
struct OamShadow
{
    u8 filler0[0x5 - 0x0];
    u8 tileHi : 2;
    u8 priority : 2;
    u8 palette : 4;
    u8 filler6[0x8 - 0x6];
};

#endif // GUARD_STRUCT_OAM_SHADOW_H
