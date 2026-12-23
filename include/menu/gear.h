#ifndef GUARD_MENU_GEAR_H
#define GUARD_MENU_GEAR_H

#include "global.h"

bool gear_equip(u8 slotKind, u8 item, u8 member, u8 probeOnly);
u8 gear_list_fill(u8 kind, u8 *out, u8 skipWorn);
u8 gear_first_bonus_stat(u8 kind, u8 idx);
u8 gear_second_bonus_stat(u8 slot, u8 bro);
s32 points_restored(s32 points, s32 maxPoints, s32 amount);

#endif /* GUARD_MENU_GEAR_H */
