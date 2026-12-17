#ifndef GUARD_MENU_ITEM_USE_H
#define GUARD_MENU_ITEM_USE_H

#include "global.h"

/* Item drops and item lists, and choosing the bro an item is used on and applying it. */

u32 drop_roll(u16 index, u8 blockKind, u8 bro);
u8 build_menu_list(u8 *out, u8 mask, u8 mode);
u32 text_block_state(void);
u32 text_block_busy(void);
u32 text_slot_status(u8 id);
u32 text_slot_set(u8 id, u8 target, u8 stat);

#endif /* GUARD_MENU_ITEM_USE_H */
