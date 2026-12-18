#ifndef GUARD_STRUCT_MENU_PARENT_H
#define GUARD_STRUCT_MENU_PARENT_H

#include "global.h"

/* MenuParent.flags208 as bits */
struct MenuParentFlags208Bits
{
    u8 flags208_0 : 2;
    u8 side : 1; /* page side the menu was opened on: the bro in front (0 Mario, 1 Luigi) */
    u8 flags208_3 : 1;
    u8 sameArea : 1; /* with bit6: a bro is missing (shop.c) */
    u8 flags208_5 : 1;
    u8 bit6 : 1;
    u8 flags208_7 : 1;
} __attribute__((packed));

union MenuParentFlags208Byte
{
    u8 byte;
    struct MenuParentFlags208Bits bits;
} __attribute__((packed));

/* The parent of the menu window: flags at +0x208 */
struct MenuParent
{
    u8 filler0[0x208 - 0x0];
    union MenuParentFlags208Byte flags208; /* shop.c tests bits 2, 4 and 6 on the whole byte */
};

#endif // GUARD_STRUCT_MENU_PARENT_H
