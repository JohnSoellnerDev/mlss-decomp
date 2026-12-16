#ifndef GUARD_STRUCT_BG_REQ_BITS_H
#define GUARD_STRUCT_BG_REQ_BITS_H

#include "global.h"

/* DISPCNT in the buffered I/O copy (gBgRequestPtr). */
struct BgReqBits
{
    u8 filler0;
    u8 low5 : 5;
    u8 win0On : 1; /* DISPCNT_WIN0_ON */
    u8 rest : 2;
};

#endif // GUARD_STRUCT_BG_REQ_BITS_H
