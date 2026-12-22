#ifndef GUARD_STRUCT_SLOT_ENTRY_H
#define GUARD_STRUCT_SLOT_ENTRY_H

#include "global.h"
#include "struct/sprite.h"

/* One sprite shown over a text box (claim_table_slot, update_slot_bounds). */
struct SlotEntry
{
    struct Sprite *obj;
    u16 baseX; /* screen position the script asked for */
    u16 baseY;
    u16 offsetX; /* added to it: the followed entity's position, or 0 */
    u16 offsetY;
    u8 objIndex; /* the slot object (0-11) the sprite follows while `follow` is set */
    u8 lifetime; /* frames left, 0: until cleared */
    u8 follow;
    u8 inUse;
};

#define SLOT_TABLE_COUNT 4

/* The sprites a script shows over its text box */
struct SlotTable
{
    struct SlotEntry *entries; /* SLOT_TABLE_COUNT of them */
};

#endif // GUARD_STRUCT_SLOT_ENTRY_H
