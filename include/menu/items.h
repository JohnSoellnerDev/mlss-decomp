#ifndef GUARD_MENU_ITEMS_H
#define GUARD_MENU_ITEMS_H

#include "global.h"

u16 drop_roll(u16 index, u8 blockKind, u8 bro);
u8 item_list_fill(u8 *out, u8 mask, u8 bag);
u32 item_find_target(u8 id);
bool item_apply(u8 id, u8 target, u8 stat);

/* What a hit block drops: one of two rewards, each a kind and an amount */
struct DropRoll
{
    u32 chance  : 2; /* of the first one, 0-3 */
    u32 item1   : 4;
    u32 amount1 : 7;
    u32 item2   : 4;
    u32 amount2 : 7;
};

extern DropRoll gDropRollTable[];

#endif /* GUARD_MENU_ITEMS_H */
