#ifndef GUARD_MARIO_BROS_FIELD_SETUP_H
#define GUARD_MARIO_BROS_FIELD_SETUP_H

#include "global.h"

struct MbSceneRecord;

extern const u16 gMeterPlaces[4]; /* of the coins of every player, as index into the tilemap of BG0 */

/* The picture behind the field of a battle for every MbFieldStyle: which blocks, and the tiles of the
 * blocks */
extern const u8 gBackPipesLayout[8 * 8];
extern const u16 gBackPipesBlocks[4][4][4];
extern const u8 gBackLavaLayout[8 * 8];
extern const u16 gBackLavaBlocks[4][4][4];
extern const u8 gBackCastleLayout[8 * 8];
extern const u16 gBackCastleBlocks[4][4][4];
extern const u8 gBackSnowLayout[8 * 8];
extern const u16 gBackSnowBlocks[4][4][4];

extern const u16 gBattleBgPalette[0x100];
extern const u16 gBattleObjPalette[0x100];

void mb_draw_coin_meters(void);
void mb_draw_back_picture(u8 style);
void mb_place_coins(const u8 *coins);
void mb_field_setup(const struct MbSceneRecord *scene);

#endif /* GUARD_MARIO_BROS_FIELD_SETUP_H */
