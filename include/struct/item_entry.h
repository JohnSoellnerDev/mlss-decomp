#ifndef GUARD_STRUCT_ITEM_ENTRY_H
#define GUARD_STRUCT_ITEM_ENTRY_H

#include "global.h"

/* A 16-byte gItemTable entry: per language, its texts (name, description) at +0xC. */
struct ItemEntry
{
    u8 kind;     /* what using it does (enum ItemKind in menu/item_use.c) */
    u8 tile1;    /* its icon among the shop's tiles */
    u8 icon;     /* its icon among the bag's tiles */
    u8 index3;
    u8 flags4;   /* bit 0: usable here */
    u8 b5;
    u8 filler6[0x8 - 0x6];
    u16 amount;  /* how much it restores or raises, or ITEM_AMOUNT_QUARTER/HALF/FULL for restoring items */
    u16 amountA;
    u8 ***names;
};

#endif // GUARD_STRUCT_ITEM_ENTRY_H
