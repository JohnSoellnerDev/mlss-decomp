#ifndef GUARD_SYSTEM_PARTY_H
#define GUARD_SYSTEM_PARTY_H

#include "global.h"

void party_init(void);
u32 party_give(u8 kind, u8 id, u8 amount);
void party_update_stats(u8 bro);
void clear_on_b_button(u8 *flag);

/* The goods of the four kinds of shops. An entry < 0 starts the goods of the next stage of the story; in a
 * gear shop bit 7 marks a badge. */
extern s16 gCastleItemShopGoods[];
extern s16 gCastleGearShopGoods[];
extern s16 gFungitownItemShopGoods[];
extern s16 gFungitownGearShopGoods[];

extern u8 gPriceRateStache[];
extern u8 gPriceRateStart[];
extern s32 gPriceRateLimits[][5];
extern s32 gPriceRateSteps[][5];

#endif /* GUARD_SYSTEM_PARTY_H */
