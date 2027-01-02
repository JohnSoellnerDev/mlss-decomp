#ifndef GUARD_MINIGAME_CART_COMMON_H
#define GUARD_MINIGAME_CART_COMMON_H

#include "global.h"
#include "minigame/cart_obj.h"
#include "minigame/tile_ring.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/vec.h"

/* The black bars that close the picture: 8.8 heights */
#define BARS_CLOSED (SCREEN_HEIGHT / 2 * ONE_PIXEL) /* they meet in the middle */
#define BARS_SPEED  (2 * ONE_PIXEL)

#define BLDCNT_DARKEN_ALL (BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN)
#define BLDY_BLACK        0x1F

extern const u8 gCartTiles[];

extern const u8 gCartLevel0MapA[]; /* packed map of the first level: Mario's ground */
extern const u8 gCartLevel0MapB[]; /* Luigi's ground */
extern const u16 gCartPalette[];
extern const u8 gCartPaletteBright[];
extern const u8 gCartDarknessMap[];

#endif /* GUARD_MINIGAME_CART_COMMON_H */
