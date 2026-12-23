#ifndef GUARD_MINIGAME_OLD_CART_BANNERS_H
#define GUARD_MINIGAME_OLD_CART_BANNERS_H

#include "global.h"

struct OldCartCounter;
struct OldCartEndBanner;
struct OldCartFinalBanner;
struct OldCartPopBanner;
struct OldCartTitle;

struct OldCartCounter *old_cart_counter_init(struct OldCartCounter *counter);
void old_cart_counter_update(struct OldCartCounter *counter);
struct OldCartPopBanner *old_cart_pop_banner_init(struct OldCartPopBanner *banner);
s32 old_cart_pop_banner_update(struct OldCartPopBanner *banner);
struct OldCartTitle *old_cart_title_init(struct OldCartTitle *banner);
s32 old_cart_title_update(struct OldCartTitle *banner);
struct OldCartEndBanner *old_cart_end_banner_init(struct OldCartEndBanner *banner);
s32 old_cart_end_banner_update(struct OldCartEndBanner *banner);
struct OldCartFinalBanner *old_cart_final_banner_init(struct OldCartFinalBanner *banner);
s32 old_cart_final_banner_update(struct OldCartFinalBanner *banner);

#endif /* GUARD_MINIGAME_OLD_CART_BANNERS_H */
