#ifndef GUARD_STRUCT_MENU_ITEM_ENTRY_H
#define GUARD_STRUCT_MENU_ITEM_ENTRY_H

#include "global.h"

/* A 16-byte gItemTable entry: per language, its texts (name, description) at +0xC. */
struct MenuItemEntry
{
    u8 filler0;
    u8 tile1; /* its icon among the shop's tiles */
    u8 tile2; /* its icon among the bag's tiles */
    u8 index3;
    u8 filler4[0xA - 0x4];
    u16 amountA;
    u8 ***names;
};

#endif // GUARD_STRUCT_MENU_ITEM_ENTRY_H
