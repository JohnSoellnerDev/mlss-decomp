#ifndef GUARD_STRUCT_SLOT_ENTRY_H
#define GUARD_STRUCT_SLOT_ENTRY_H

#include "global.h"

/* One sprite slot of the owner's aux slot table (claim_table_slot, update_slot_bounds). */
struct SlotEntry
{
    struct SlotObj *obj;
    u16 baseX; /* screen position the script asked for */
    u16 baseY;
    u16 offsetX; /* added to it: the followed entity's position, or 0 */
    u16 offsetY;
    u8 objIndex;
    u8 lifetime;
    u8 follow;
    u8 inUse;
    s16 off10;
    u16 unk12;
    u8 filler14[0x2C - 0x14];
    u16 v2C;
    u8 filler2E[0x3C - 0x2E];
};

#endif // GUARD_STRUCT_SLOT_ENTRY_H
