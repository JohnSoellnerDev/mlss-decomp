#ifndef GUARD_MINIGAME_CART_DIAMONDS_H
#define GUARD_MINIGAME_CART_DIAMONDS_H

#include "global.h"

struct CartObj;
struct TileRing;

u32 cart_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3, u8 msg);
u32 cart_late_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_MINIGAME_CART_DIAMONDS_H */
