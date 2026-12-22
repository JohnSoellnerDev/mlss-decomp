#ifndef GUARD_STRUCT_STATUS_ROW_H
#define GUARD_STRUCT_STATUS_ROW_H

#include "global.h"

/* One entry (24 bytes) of the table World.brosAttackRows points to (gStatusRowA / gStatusRowB). */
struct StatusRow
{
    u8 filler0[0xC - 0x0];
    u32 **text; /* per language: the entry's text block (text[lang][1] is its name) */
    u8 costEarly; /* cost at level 0-1 */
    u8 cost; /* compared with the bro's BP */
    u8 filler12[0x18 - 0x12];
};

#endif // GUARD_STRUCT_STATUS_ROW_H
