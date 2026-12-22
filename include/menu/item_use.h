#ifndef GUARD_MENU_ITEM_USE_H
#define GUARD_MENU_ITEM_USE_H

#include "global.h"

/* Item drops and item lists, and choosing the bro an item is used on and applying it. */

u32 drop_roll(u16 index, u8 blockKind, u8 bro);
u8 item_list_fill(u8 *out, u8 mask, u8 mode);
u32 bro_needing_hp(void);
u32 bro_needing_bp(void);
u32 item_find_target(u8 id);
u8 item_apply(u8 id, u8 target, u8 stat);

#endif /* GUARD_MENU_ITEM_USE_H */
