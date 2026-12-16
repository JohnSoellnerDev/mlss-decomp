#ifndef GUARD_STRUCT_ITEM_ENTRY_H
#define GUARD_STRUCT_ITEM_ENTRY_H

#include "global.h"

/* A 16-byte gItemTable entry: per language, its texts (name, description) at +0xC. */
struct ItemEntry
{
    u8 kind;
    u8 unk1;
    u8 icon;
    u8 filler3;
    u8 flags4; /* bit 0: usable here */
    u8 filler5[0xC - 0x5];
    u8 ***names;
};

#endif // GUARD_STRUCT_ITEM_ENTRY_H
