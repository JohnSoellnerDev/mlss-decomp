#ifndef GUARD_STRUCT_ITEM_ENTRY_H
#define GUARD_STRUCT_ITEM_ENTRY_H

#include "global.h"

enum ItemKind
{
    ITEM_KIND_HEAL_HP = 1,
    ITEM_KIND_CURE = 2, /* ends every status */
    ITEM_KIND_REVIVE = 3, /* only on a bro with 0 HP */
    ITEM_KIND_RAISE_MAX_HP = 4,
    ITEM_KIND_RAISE_DEF = 5,
    ITEM_KIND_RAISE_STACHE = 6,
    ITEM_KIND_RAISE_MAX_BP = 7,
    ITEM_KIND_RAISE_POW = 8,
    ITEM_KIND_RAISE_SPEED = 9,
    ITEM_KIND_RAISE_CHOSEN = 10, /* raises the stat the player picks (kind 4 + stat) */
    ITEM_KIND_HEAL_BP = 11,
    ITEM_KIND_HEAL_HP_BP = 12,
    ITEM_KIND_BOOST_A = 13, /* raises a stat for a while in battle (anim_set_motion_a, */
    ITEM_KIND_BOOST_B = 14  /* anim_set_motion_b) */
};

/* ItemEntry.amount: a part of the bro's maximum, rounded up, instead of points (menu_cursor_pos) */
#define ITEM_AMOUNT_QUARTER 0xFFFD
#define ITEM_AMOUNT_HALF 0xFFFE
#define ITEM_AMOUNT_FULL 0xFFFF

/* A 16-byte gItemTable entry: per language, its texts (name, description) at +0xC. */
struct ItemEntry
{
    u8 kind;     /* enum ItemKind */
    u8 tile1;    /* its icon among the shop's tiles */
    u8 icon;     /* its icon among the bag's tiles */
    u8 index3;
    u8 flags4;   /* bit 0: usable here */
    u8 forBoth;  /* both bros get it */
    u8 filler6[0x8 - 0x6];
    u16 amount;  /* how much it restores or raises, or ITEM_AMOUNT_QUARTER, ... */
    u16 amountA;
    u8 ***names;
};

#endif // GUARD_STRUCT_ITEM_ENTRY_H
