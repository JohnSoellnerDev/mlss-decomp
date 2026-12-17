#ifndef GUARD_STRUCT_ACTION_ENTRY_H
#define GUARD_STRUCT_ACTION_ENTRY_H

#include "global.h"

/* The item row of the action being used (World.curEntry). */
struct ActionEntry
{
    u8 type;   // ITEM_TYPE_*
    u8 filler1;
    u8 kind;
    u8 filler3[0x05 - 0x03];
    u8 switchByte;
    u8 filler6[0x08 - 0x06];
    u16 menuKind; // amount: points, or one of AMOUNT_* (see menu_cursor_pos)
};

#endif // GUARD_STRUCT_ACTION_ENTRY_H
